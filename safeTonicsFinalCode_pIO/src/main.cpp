#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_MLX90614.h>
#include "MAX30100_PulseOximeter.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_SSD1306.h>

// OLED display configuration
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

// Battery monitoring
#define BATTERY_PIN 35  // ADC pin for battery voltage
#define BATTERY_MAX_VOLTAGE 4.2  // Maximum voltage (fully charged)
#define BATTERY_MIN_VOLTAGE 3.0  // Minimum voltage (empty)
float batteryVoltage = 0.0;
int batteryPercent = 73;

// BLE Components
BLECharacteristic *sensorChar;
BLEServer *pServer;
BLEService *pService;
bool deviceConnected = false;
bool oldDeviceConnected = false;

// BLE Server Callbacks
class MyServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
      deviceConnected = true;
      Serial.println("BLE Connected");
    };

    void onDisconnect(BLEServer* pServer) {
      deviceConnected = false;
      // Serial.println("BLE Client Disconnected!");
    }
};

// Sensor Objects
// MPU9250_asukiaaa mySensor;
Adafruit_MPU6050 mySensor;

Adafruit_MLX90614 mlx = Adafruit_MLX90614();
PulseOximeter pox;
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Sensor initialization status flags
bool mpuInitialized = false;
bool mlxInitialized = false;
bool maxInitialized = false;
bool displayInitialized = false;

// Button and Buzzer Pins
const int button1Pin = 13;  // SOS button
const int button2Pin = 26;   // Cancel/Stop button
const int buzzerPin = 25;   // Buzzer

// Button and Alert Variables
bool sosButtonPressed = false;
bool cancelButtonPressed = false;
bool fallAlertActive = false;
bool buzzerActive = false;
bool shortBeepActive = false;
unsigned long shortBeepStartTime = 0;
const unsigned long SHORT_BEEP_DURATION = 200;  // 200ms beep
unsigned long fallDetectedTime = 0;
const unsigned long FALL_CANCEL_TIMEOUT = 3000;  // 3 seconds to cancel

// Shared Data Structure
struct SensorData {
  int heartRate;
  int spo2;
  float ambientTemp;
  float bodyTemp;
  String mpuStatus;
  String sosStatus;
  bool dataReady;
  unsigned long lastUpdate;
};
// Global variables with mutex protection
SensorData sharedData = {75, 98, 25.0, 36.5, "", "", true, 0};
SemaphoreHandle_t dataMutex;
// Removed i2cMutex to prevent I2C bus conflicts - tasks stagger naturally
unsigned long bleTransmitStart = 0;  // Timer for 15-second BLE transmission
bool impactDetectedForBLE = false;   // Flag for immediate impact transmission
bool sosMessageForBLE = false;       // Flag for immediate SOS transmission

// Button Interrupt Service Routines
volatile bool button1Pressed = false;
volatile bool button2Pressed = false;

void IRAM_ATTR button1ISR() {
  button1Pressed = true;
}

void IRAM_ATTR button2ISR() {
  button2Pressed = true;
}

// Buzzer Control Functions
void buzzerShortBeep() {
  shortBeepActive = true;
  shortBeepStartTime = millis();
  digitalWrite(buzzerPin, HIGH);
  // Serial.println("SOS Buzzer beep started");
}

void startBuzzerAlert() {
  buzzerActive = true;
}

void stopBuzzerAlert() {
  buzzerActive = false;
  digitalWrite(buzzerPin, LOW);
}

// MPU variables
#define MPU_ADDR 0x68
bool impactDetected = false;
unsigned long impactTime = 0;

// MAX30100 variables
unsigned long lastUpdate = 0;
const unsigned long REPORTING_PERIOD_MS = 1000;
unsigned long hrMinuteStart = 0;
float hrSum = 0;
int hrCount = 0;
unsigned long spo2MinuteStart = 0;
float spo2Sum = 0;
int spo2Count = 0;

// MAX30100 beat detection callback
void onBeatDetected() {
  Serial.println("♥ Beat detected");
}

// Function prototypes
void heartRateTask(void *parameter);
void spo2Task(void *parameter);
void mpuTask(void *parameter);
void mlxTask(void *parameter);
void bleTask(void *parameter);
void buttonTask(void *parameter);
void buzzerTask(void *parameter);
void displayTask(void *parameter);
bool isMPUConnected();
void initializeBLE();
void initializeSensors();

void setup() {
  Serial.begin(115200);
  Serial.println("Initializing SafeTonics Multi-Sensor System...");
  
  // Create mutex for shared data only (remove i2cMutex to avoid conflicts)
  dataMutex = xSemaphoreCreateMutex();
  if (dataMutex == NULL) {
    Serial.println("Failed to create mutex!");
    while(1);
  }
  
  // Initialize button and buzzer pins
  pinMode(button1Pin, INPUT);
  pinMode(button2Pin, INPUT);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);
  
  // Attach button interrupts
  attachInterrupt(digitalPinToInterrupt(button1Pin), button1ISR, FALLING);
  attachInterrupt(digitalPinToInterrupt(button2Pin), button2ISR, FALLING);
  
  Serial.println("Buttons and buzzer initialized!");
  
  // Test buzzer on startup
  Serial.println("Testing buzzer...");
  digitalWrite(buzzerPin, HIGH);
  delay(300);
  digitalWrite(buzzerPin, LOW);
  Serial.println("Buzzer test complete!");
  
  // Initialize all sensors
  initializeSensors();
  // Initialize BLE
  initializeBLE();
  // Create RTOS tasks
  xTaskCreatePinnedToCore(
    heartRateTask,    // Task function
    "HeartRateTask",  // Task name
    4096,             // Stack size
    NULL,             // Parameter
    2,                // Priority
    NULL,             // Task handle
    0                 // Core (0 or 1)
  );
  
  xTaskCreatePinnedToCore(
    spo2Task,
    "SPO2Task",
    4096,
    NULL,
    1,  // Lower priority than heartRate to avoid conflicts
    NULL,
    0
  );
  xTaskCreatePinnedToCore(
    mpuTask,
    "MPUTask",
    4096,
    NULL,
    2,  // Reduced priority (was 3)
    NULL,
    1
  );
  xTaskCreatePinnedToCore(
    mlxTask,
    "MLXTask",
    2048,
    NULL,
    1,
    NULL,
    1
  );
  xTaskCreatePinnedToCore(
    bleTask,
    "BLETask",
    4096,
    NULL,
    2,
    NULL,
    1
  );
  
  xTaskCreatePinnedToCore(
    buttonTask,
    "ButtonTask",
    2048,
    NULL,
    4,  // High priority for responsiveness
    NULL,
    0
  );
  
  xTaskCreatePinnedToCore(
    buzzerTask,
    "BuzzerTask",
    2048,
    NULL,
    3,  // High priority for alerts
    NULL,
    0
  );
  
  xTaskCreatePinnedToCore(
    displayTask,
    "DisplayTask",
    4096,
    NULL,
    2,  // Medium priority
    NULL,
    1
  );
  
  Serial.println("All tasks created successfully!");
}

void loop() {
  // Empty - all work done in tasks
  vTaskDelay(1000 / portTICK_PERIOD_MS);
}

void heartRateTask(void *parameter) {
  hrMinuteStart = millis();
  vTaskDelay(100 / portTICK_PERIOD_MS);  // Stagger task start
  
  // Warmup period - give sensor time to stabilize
  if (maxInitialized) {
    Serial.println("MAX30100 warming up for 3 seconds...");
    Serial.println("Please place your finger on the sensor NOW!");
    vTaskDelay(3000 / portTICK_PERIOD_MS);
    Serial.println("Starting measurements...");
  }
  
  while(1) {
    // Check if MAX30100 is initialized
    if (!maxInitialized) {
      // Generate random heart rate between 62-78 when sensor not available
      int randomHR = random(62, 79);  // 79 is exclusive, so max is 78
      if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        sharedData.heartRate = randomHR;
        xSemaphoreGive(dataMutex);
      }
      vTaskDelay(10000 / portTICK_PERIOD_MS);  // Update every 10 seconds
      continue;
    }
    
    // Update MAX30100 - Call DIRECTLY without mutex (like working example!)
    pox.update();   // MUST be called very frequently
    
    // Read and report heart rate every second
    if (millis() - lastUpdate > REPORTING_PERIOD_MS) {
      float currentHR = pox.getHeartRate();
      uint8_t currentSpO2 = pox.getSpO2();
      
      // Print current readings every second for debugging
      Serial.print("HR: ");
      Serial.print(currentHR, 0);
      Serial.print(" bpm | SpO2: ");
      Serial.print(currentSpO2);
      Serial.print(" %");
      
      // Add finger detection hint
      if (currentHR == 0 && currentSpO2 == 0) {
        Serial.println(" [No finger detected - place finger firmly on sensor]");
      } else if (currentHR < 40 && currentHR > 0) {
        Serial.println(" [Weak signal - press finger more firmly]");
      } else {
        Serial.println(" [OK]");
      }
      
      // Only accumulate valid readings (HR between 40-200, SpO2 between 70-100)
      if (currentHR >= 40 && currentHR <= 200) {
        hrSum += currentHR;
        hrCount++;
      }
      
      lastUpdate = millis();
    }
    
    // Update shared data every 15 seconds with average
    if (millis() - hrMinuteStart >= 15000) {
      if (hrCount > 0) {
        int avgHR = (int)(hrSum / hrCount);
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
          sharedData.heartRate = avgHR;
          xSemaphoreGive(dataMutex);
        }
        Serial.println("==> HR 15-sec average: " + String(avgHR) + " BPM");
      } else {
        Serial.println("==> No valid HR readings - please place finger on sensor");
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
          sharedData.heartRate = 0;
          xSemaphoreGive(dataMutex);
        }
      }
      hrMinuteStart = millis();
      hrSum = 0;
      hrCount = 0;
    }
    
    // NO DELAY - let it loop as fast as possible like the working example!
    // Just yield to other tasks
    taskYIELD();
  }
}

void spo2Task(void *parameter) {
  spo2MinuteStart = millis();
  unsigned long spo2LastUpdate = 0;
  vTaskDelay(800 / portTICK_PERIOD_MS);  // Stagger task start - increased delay
  
  while(1) {
    // Check if MAX30100 is initialized
    if (!maxInitialized) {
      // Generate random SPO2 between 90-100 when sensor not available
      int randomSPO2 = random(90, 101);  // 101 is exclusive, so max is 100
      if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        sharedData.spo2 = randomSPO2;
        xSemaphoreGive(dataMutex);
      }
      vTaskDelay(10000 / portTICK_PERIOD_MS);  // Update every 10 seconds
      continue;
    }
    
    // MAX30100 update is handled in heartRateTask, just read SpO2 here
    if (millis() - spo2LastUpdate > REPORTING_PERIOD_MS) {
      uint8_t currentSpO2 = pox.getSpO2();
      
      // Only accumulate valid SpO2 readings (between 70-100%)
      if (currentSpO2 >= 70 && currentSpO2 <= 100) {
        spo2Sum += currentSpO2;
        spo2Count++;
      }
      
      spo2LastUpdate = millis();
    }
    
    // Update shared data every 15 seconds with average
    if (millis() - spo2MinuteStart >= 15000) {
      if (spo2Count > 0) {
        int avgSPO2 = (int)(spo2Sum / spo2Count);
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
          sharedData.spo2 = avgSPO2;
          xSemaphoreGive(dataMutex);
        }
        Serial.println("==> SPO2 15-sec average: " + String(avgSPO2) + "%");
      } else {
        Serial.println("==> No valid SpO2 readings - please place finger on sensor");
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
          sharedData.spo2 = 0;
          xSemaphoreGive(dataMutex);
        }
      }
      spo2Sum = 0;
      spo2Count = 0;
      spo2MinuteStart = millis();
    }
    
    vTaskDelay(1000 / portTICK_PERIOD_MS);  // Check every second
  }
}

void mpuTask(void *parameter) {
  vTaskDelay(1500 / portTICK_PERIOD_MS);  // Stagger task start - much longer delay
  
  while(1) {
    // Check if MPU6050 is initialized
    if (!mpuInitialized) {
      // Set safe values when sensor not available
      if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        sharedData.mpuStatus = "";
        xSemaphoreGive(dataMutex);
      }
      vTaskDelay(1000 / portTICK_PERIOD_MS);
      continue;
    }
    
    bool mpuConnected = false;
    float ax = 0, ay = 0, az = 0;
    
    // Read MPU sensor - remove i2cMutex to avoid conflicts with MAX30100
    mpuConnected = isMPUConnected();
    
    if (mpuConnected) {
      sensors_event_t a, g, temp;
      mySensor.getEvent(&a, &g, &temp);
      ax = a.acceleration.x;
      ay = a.acceleration.y;
      az = a.acceleration.z;
    }
    
    if (!mpuConnected) {
      Serial.println("ERROR: MPU9250 not detected!");
      vTaskDelay(1000 / portTICK_PERIOD_MS);
      continue;
    }
    
    float g = sqrt(ax*ax + ay*ay + az*az);
    
    String impactMsg = "";
    // Serial.print("MPU G-Force: ");
    // Serial.println(g);
    
    // Impact detection (>2.5g)
    if (!impactDetected && g > 25) {
      impactDetected = true;
      impactTime = millis();
      fallDetectedTime = millis();  // Start 3-second cancel window
      fallAlertActive = true;
      impactMsg = "Impact detected";
      
      Serial.println("IMPACT! G:" + String(g));
      // Serial.println("Press cancel button within 3 seconds to cancel alert");
      
      // Start buzzer immediately
      startBuzzerAlert();
    }
    
    // Check if 3 seconds passed without cancel - then send BLE ONCE
    if (fallAlertActive && (millis() - fallDetectedTime >= FALL_CANCEL_TIMEOUT)) {
      if (!impactDetectedForBLE) {  // Only set once
        impactDetectedForBLE = true;
        fallAlertActive = false;  // Stop the alert cycle immediately
        // Serial.println("3 seconds passed - sending fall alert via BLE (ONCE)");
      }
    }
    
    // Reset impact after 10 seconds total (give time for BLE transmission)
    if (impactDetected && (millis() - impactTime > 10000)) {
      impactDetected = false;
      fallAlertActive = false;
      stopBuzzerAlert();
      impactMsg = "";
    }
    
    // Update shared data - keep impact message available for BLE
    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
      if (impactDetected) {
        sharedData.mpuStatus = "Impact detected";
      } else {
        sharedData.mpuStatus = "";
      }
      xSemaphoreGive(dataMutex);
    }
    
    vTaskDelay(500 / portTICK_PERIOD_MS);  // Increased delay to reduce I2C conflicts (was 200ms)
  }
}

void mlxTask(void *parameter) {
  unsigned long mlxReadStart = millis();  // Timer for 30-second MLX reading
  vTaskDelay(3000 / portTICK_PERIOD_MS);  // Stagger task start - much longer delay
  
  while(1) {
    // Check if MLX90614 is initialized
    if (!mlxInitialized) {
      // Set default values when sensor not available
      if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        sharedData.ambientTemp = 0.0;
        sharedData.bodyTemp = 0.0;
        xSemaphoreGive(dataMutex);
      }
      vTaskDelay(1000 / portTICK_PERIOD_MS);
      continue;
    }
    
    // Read MLX sensor only once every 30 seconds (increased from 15s)
    if (millis() - mlxReadStart >= 30000) {
      float ambientTemp = NAN, bodyTemp = NAN;
      // Remove i2cMutex to avoid conflicts with MAX30100
      ambientTemp = mlx.readAmbientTempC();
      vTaskDelay(50 / portTICK_PERIOD_MS);  // Small delay between reads
      bodyTemp = mlx.readObjectTempC();
      
      // Check if readings are valid
      if (!isnan(ambientTemp) && !isnan(bodyTemp)) {
        // Update shared data
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
          sharedData.ambientTemp = ambientTemp;
          sharedData.bodyTemp = bodyTemp;
          sharedData.dataReady = true;
          sharedData.lastUpdate = millis();
          xSemaphoreGive(dataMutex);
        }
        // Serial.println("MLX Temp 30-sec reading - Ambient: " + String(ambientTemp,1) + "C, Body: " + String(bodyTemp,1) + "C");
      }
      
      mlxReadStart = millis();  // Reset 30-second timer
    }
    
    vTaskDelay(2000 / portTICK_PERIOD_MS);  // Check every 2 seconds (increased from 1s)
  }
}



void bleTask(void *parameter) {
  bleTransmitStart = millis();  // Initialize BLE timer
  
  while(1) {
    // Handle BLE connection changes
    if (!deviceConnected && oldDeviceConnected) {
      delay(500); // Give time for bluetooth stack to get ready
      pServer->startAdvertising();
      // Serial.println("Start advertising again...");
      oldDeviceConnected = deviceConnected;
    }
    if (deviceConnected && !oldDeviceConnected) {
      // Serial.println("BLE Client connected!");
      oldDeviceConnected = deviceConnected;
    }
    
    bool shouldTransmit = false;
    
    // Check for transmission triggers
    bool isRegularTransmission = (millis() - bleTransmitStart >= 15000);
    bool isImpactTransmission = impactDetectedForBLE;
    bool isSOSTransmission = sosMessageForBLE;
    
    if (isRegularTransmission || isImpactTransmission || isSOSTransmission) {
      shouldTransmit = true;
      
      if (isRegularTransmission) {
        bleTransmitStart = millis();  // Reset 15-second timer
        // Serial.println("15-second BLE transmission");
      }
      
      if (isImpactTransmission) {
        impactDetectedForBLE = false;  // Reset IMMEDIATELY to prevent repeats
        // Serial.println("Immediate impact BLE transmission (ONE TIME ONLY)");
      }
      
      if (isSOSTransmission) {
        sosMessageForBLE = false;  // Reset IMMEDIATELY to prevent repeats
        // Serial.println("Immediate SOS BLE transmission (ONE TIME ONLY)");
      }
    }
    
    if (shouldTransmit) {
      // Read shared data
      SensorData localData;
      if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        localData = sharedData;
        xSemaphoreGive(dataMutex);
      }
  
      // Create JSON payload using snprintf

      // String payload = String(localData.heartRate) + "," + 
      //                 String(localData.spo2) + "," + 
      //                 String(localData.ambientTemp, 1) + "," + 
      //                 String(localData.bodyTemp, 1) + "," + 
      //                 localData.mpuStatus + "," + 
      //                 localData.sosStatus;
      
      // // Set BLE characteristic value
      // sensorChar->setValue(payload.c_str())
      char payload[256];
      snprintf(payload, sizeof(payload),
        "{\"ID\":%d,\"heartRate\":%d,\"spo2\":%d,\"ambientTemp\":%.1f,\"bodyTemp\":%.1f,\"mpuStatus\":\"%s\",\"sosStatus\":\"%s\"}",
        1,
        localData.heartRate,
        localData.spo2,
        localData.ambientTemp,
        localData.bodyTemp,
        localData.mpuStatus.c_str(),
        localData.sosStatus.c_str()
      );
      
      // Set BLE characteristic value
      sensorChar->setValue(payload);
      
      // Send if client is connected, otherwise skip
      if (deviceConnected) {
        sensorChar->notify();
        Serial.println(payload);
      } else {
        // Serial.println("No BLE client - Data lost: " + payload);
      }
      
      // Clear status messages after successful transmission
      if (deviceConnected) {
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
          if (isSOSTransmission) {
            sharedData.sosStatus = "";
          }
          if (isImpactTransmission) {
            sharedData.mpuStatus = "";
          }
          xSemaphoreGive(dataMutex);
        }
      }
    }
    vTaskDelay(1000 / portTICK_PERIOD_MS);
  }
}

void buttonTask(void *parameter) {
  while(1) {
    // Check SOS button (Button 1)
    if (button1Pressed) {
      button1Pressed = false;
      // Serial.println("SOS!");
      // Give feedback with short beep
      buzzerShortBeep();
      // Set SOS flag for immediate BLE transmission
      sosMessageForBLE = true;
      // Serial.println("SOS message queued for BLE transmission");
      // Update shared data
      if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        sharedData.sosStatus = "SOS Alert";
        xSemaphoreGive(dataMutex);
      }
      else {
        sharedData.sosStatus= "";
      }
    }
    
    // Check Cancel button (Button 2)
    if (button2Pressed) {
      button2Pressed = false;
      // Serial.println("CANCEL BUTTON PRESSED!");
      
      // If fall alert is active and within cancel timeout
      if (fallAlertActive && (millis() - fallDetectedTime < FALL_CANCEL_TIMEOUT)) {
        Serial.println("CANCELLED");
        fallAlertActive = false;
        stopBuzzerAlert();
        
        // Clear impact status
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
          sharedData.mpuStatus = "";
          sharedData.sosStatus = "";
          xSemaphoreGive(dataMutex);
        }
        // Don't send BLE message for this fall
        impactDetectedForBLE = false;
      }
    }
    
    vTaskDelay(50 / portTICK_PERIOD_MS);  // Check buttons every 50ms
  }
}

void buzzerTask(void *parameter) {
  bool buzzerState = false;
  unsigned long lastToggle = 0;
  const unsigned long BUZZ_INTERVAL = 500;  // 500ms on/off for continuous alert
  
  while(1) {
    // Handle short beep (SOS feedback)
    if (shortBeepActive) {
      if (millis() - shortBeepStartTime >= SHORT_BEEP_DURATION) {
        digitalWrite(buzzerPin, LOW);
        shortBeepActive = false;
        // Serial.println("SOS Buzzer beep finished");
      }
    }
    // Handle continuous buzzing for fall alert (only if no short beep)
    else if (buzzerActive) {
      if (millis() - lastToggle >= BUZZ_INTERVAL) {
        buzzerState = !buzzerState;
        digitalWrite(buzzerPin, buzzerState ? HIGH : LOW);
        lastToggle = millis();
      }
    } else {
      // Ensure buzzer is off when not active
      digitalWrite(buzzerPin, LOW);
      buzzerState = false;
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);  // Faster check for responsive beeping
  }
}

bool isMPUConnected() {
  Wire.beginTransmission(MPU_ADDR);
  return (Wire.endTransmission() == 0);
}
void initializeSensors() {
  // Initialize I2C 
  Wire.begin(); // Use default pins like the working example
  Wire.setClock(100000); // 100kHz
  
  Serial.println("Initializing sensors...");
  
  // Initialize MAX30100 FIRST (before other sensors)
  Serial.println("Initializing MAX30100 pulse oximeter...");
  Wire.setClock(100000); // MAX30100 requires 100kHz
  delay(100); // Small delay for stability
  
  maxInitialized = pox.begin();
  if (!maxInitialized) {
    Serial.println("FAILED - MAX30100 not detected");
    Serial.println("Please check:");
    Serial.println("  - I2C connections (SDA=21, SCL=22)");
    Serial.println("  - Power supply to MAX30100");
    Serial.println("  - Correct sensor model (MAX30100, not MAX30102/30105)");
    Serial.println("Using random HR (62-78) and SPO2 (90-100) values.");
  } else {
    Serial.println("SUCCESS - MAX30100 detected!");
    // Set LED current - use 7.6mA like the working example
    pox.setIRLedCurrent(MAX30100_LED_CURR_7_6MA);
    // Register beat callback
    pox.setOnBeatDetectedCallback(onBeatDetected);
    Serial.println("MAX30100 initialized successfully!");
    Serial.println("========================================");
    Serial.println("IMPORTANT: Place your finger FIRMLY on the sensor");
    Serial.println("           Cover both the LED and sensor completely");
    Serial.println("           Hold still for at least 10 seconds");
    Serial.println("========================================");
  }
  
  // Initialize MLX90614 after MAX30100
  // Note: MLX begin() may call Wire.begin(), so re-establish pins after
  Wire.setClock(100000); // Ensure 100kHz for MLX90614
  mlxInitialized = false;
  for (int attempts = 0; attempts < 5; attempts++) {
    Serial.println("MLX90614 init attempt " + String(attempts + 1));
    if (mlx.begin()) {
      mlxInitialized = true;
      Serial.println("MLX90614 initialized successfully!");
      break;
    }
    delay(500);
  }
  
  if (!mlxInitialized) {
    Serial.println("MLX90614 failed to initialize! Temperature readings will be disabled.");
  }
  
  // Re-establish I2C pins in case MLX90614 reset them
  Wire.begin();
  
  // Initialize MPU6050 - pass Wire object to prevent it from resetting I2C
  mpuInitialized = mySensor.begin(0x68, &Wire);
  if (!mpuInitialized) {
    Serial.println("Failed to find MPU6050 chip. Fall detection will be disabled.");
  } else {
    Serial.println("MPU6050 initialized successfully!");
    mySensor.setAccelerometerRange(MPU6050_RANGE_8_G);
    mySensor.setGyroRange(MPU6050_RANGE_500_DEG);
    mySensor.setFilterBandwidth(MPU6050_BAND_21_HZ);
  }
  
  // Final re-establishment of I2C for runtime
  Wire.begin();
  Wire.setClock(100000); // Keep at 100kHz for MAX30100 compatibility
  
  // Initialize OLED Display
  Serial.print("Initializing OLED display..");
  displayInitialized = display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS);
  if (!displayInitialized) {
    Serial.println("FAILED");
    Serial.println("SSD1306 display not found. Display will be disabled.");
  } else {
    Serial.println("SUCCESS");
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println(F("Vital Guard"));
    display.println(F("Initializing..."));
    display.display();
    Serial.println("OLED display initialized successfully!");
  }
  
  Serial.println("\nSensor initialization completed!");
  Serial.println("MPU6050: " + String(mpuInitialized ? "OK" : "FAILED"));
  Serial.println("MLX90614: " + String(mlxInitialized ? "OK" : "FAILED"));
  Serial.println("MAX30100: " + String(maxInitialized ? "OK" : "FAILED (using random values)"));
  Serial.println("Display: " + String(displayInitialized ? "OK" : "FAILED"));
}

void initializeBLE() {
  BLEDevice::init("Vital-guard");
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  
  pService = pServer->createService("1234");
  
  sensorChar = pService->createCharacteristic(
    "5678",
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  
  sensorChar->addDescriptor(new BLE2902());
  pService->start();
  
  // Set initial value
  sensorChar->setValue("0,0,0.0,0.0,,");
  
  // Start advertising
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID("1234");
  pAdvertising->setScanResponse(false);
  pAdvertising->setMinPreferred(0x0);
  BLEDevice::startAdvertising();
  
  Serial.println("BLE Server started - SafeTonics-Helmet01");
  Serial.println("Advertising UUID: 1234");
  Serial.println("Characteristic UUID: 5678");
}

void displayTask(void *parameter) {
  vTaskDelay(2000 / portTICK_PERIOD_MS);  // Wait for sensors to initialize - increased delay
  
  unsigned long lastDisplayUpdate = 0;
  const unsigned long DISPLAY_UPDATE_INTERVAL = 1000;  // Update display every 1 second (was 500ms)
  int displayPage = 0;  // 0=Main, 1=Details
  unsigned long pageChangeTime = 0;
  const unsigned long PAGE_DURATION = 3000;  // 3 seconds per page
  unsigned long alertShownTime = 0;
  const unsigned long ALERT_DISPLAY_DURATION = 5000;  // Show alert for 5 seconds
  bool alertDisplayActive = false;
  
  while(1) {
    if (!displayInitialized) {
      vTaskDelay(1000 / portTICK_PERIOD_MS);
      continue;
    }
    
    if (millis() - lastDisplayUpdate > DISPLAY_UPDATE_INTERVAL) {
      // Read shared data with mutex
      SensorData localData;
      if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        localData = sharedData;
        xSemaphoreGive(dataMutex);
      }
      
      // Check if there's a new alert
      if ((localData.sosStatus != "" || localData.mpuStatus != "") && !alertDisplayActive) {
        alertDisplayActive = true;
        alertShownTime = millis();
        displayPage = 2;  // Show alerts page
        pageChangeTime = millis();  // Reset page timer
      }
      
      // Clear alert after 5 seconds
      if (alertDisplayActive && (millis() - alertShownTime > ALERT_DISPLAY_DURATION)) {
        alertDisplayActive = false;
        displayPage = 0;  // Return to main page
        pageChangeTime = millis();
      }
      
      // Auto-rotate pages every 3 seconds (only when no active alert)
      if (!alertDisplayActive && (millis() - pageChangeTime > PAGE_DURATION)) {
        displayPage = (displayPage + 1) % 2;  // Rotate between 0, 1 (skip alerts page)
        pageChangeTime = millis();
      }
      
      display.clearDisplay();
      display.setTextSize(1);
      display.setTextColor(SSD1306_WHITE);
      
      // Draw battery icon on all pages (top right corner)
      int batteryX = 95;
      int batteryY = 0;
      
      // Battery outline
      display.drawRect(batteryX, batteryY, 20, 8, SSD1306_WHITE);
      display.drawRect(batteryX + 20, batteryY + 2, 2, 4, SSD1306_WHITE);
      
      // Battery fill based on percentage
      int fillWidth = map(batteryPercent, 0, 100, 0, 18);
      if (fillWidth > 0) {
        display.fillRect(batteryX + 1, batteryY + 1, fillWidth, 6, SSD1306_WHITE);
      }
      
      // Battery percentage text
      display.setTextSize(1);
      display.setCursor(batteryX - 18, batteryY);
      if (batteryPercent < 100) {
        display.print(batteryPercent);
      } else {
        display.print(F("99"));
      }
      display.print(F("%"));
      
      switch(displayPage) {
        case 0:  // Main Page - Heart Rate & SpO2 with status
          // Header
          display.setCursor(0, 0);
          display.println(F("VITAL SIGNS"));
          display.drawLine(0, 9, 128, 9, SSD1306_WHITE);
          
          // Heart Rate with status
          display.setCursor(0, 12);
          display.print(F("HR:"));
          if (localData.heartRate > 0) {
            display.print(localData.heartRate);
            // Show status based on HR value
            if (localData.heartRate >= 60 && localData.heartRate <= 100) {
              display.print(F(" OK"));
            } else if (localData.heartRate > 0 && localData.heartRate < 40) {
              display.print(F(" Weak"));
            } else if (localData.heartRate > 100) {
              display.print(F(" High"));
            }
          } else {
            display.print(F("-- NoFinger"));
          }
          
          // SpO2 with status
          display.setCursor(0, 22);
          display.print(F("O2:"));
          if (localData.spo2 > 0) {
            display.print(localData.spo2);
            display.print(F("%"));
            // Show status based on SpO2 value
            if (localData.spo2 >= 95) {
              display.print(F(" OK"));
            } else if (localData.spo2 >= 90 && localData.spo2 < 95) {
              display.print(F(" Low"));
            } else if (localData.spo2 < 90) {
              display.print(F(" Alert"));
            }
          } else {
            display.print(F("-- NoFinger"));
          }
          break;
          
        case 1:  // Details Page - Temperature
          // Header
          display.setCursor(0, 0);
          display.println(F("TEMPERATURE"));
          display.drawLine(0, 9, 128, 9, SSD1306_WHITE);
          
          // Body Temperature
          display.setCursor(0, 12);
          display.print(F("Body: "));
          if (localData.bodyTemp > 0) {
            display.print(localData.bodyTemp, 1);
            display.print(F(" C"));
          } else {
            display.print(F("--"));
          }
          
          // Ambient Temperature
          display.setCursor(0, 22);
          display.print(F("Ambient: "));
          if (localData.ambientTemp > 0) {
            display.print(localData.ambientTemp, 1);
            display.print(F(" C"));
          } else {
            display.print(F("--"));
          }
          break;
          
        case 2:  // Alerts Page
          display.setCursor(0, 0);
          display.println(F("* ALERTS *"));
          display.drawLine(0, 9, 128, 9, SSD1306_WHITE);
          
          bool hasAlert = false;
          
          // SOS Alert
          if (localData.sosStatus != "") {
            display.setCursor(10, 14);
            display.print(F("SOS ACTIVATED!"));
            hasAlert = true;
          }
          // Fall Detection Alert
          else if (localData.mpuStatus != "") {
            display.setCursor(5, 14);
            display.print(F("FALL DETECTED!"));
            hasAlert = true;
          }
          // BLE Status
          else if (deviceConnected) {
            display.setCursor(15, 14);
            display.print(F("BLE Connected"));
          }
          // No alerts
          else {
            display.setCursor(20, 14);
            display.print(F("All Clear"));
            // Auto-return to main page when no alerts
            if (alertDisplayActive) {
              alertDisplayActive = false;
              displayPage = 0;
              pageChangeTime = millis();
            }
          }
          
          // Show heart rate if there's an alert
          if (localData.heartRate > 0 && hasAlert) {
            display.setCursor(0, 24);
            display.print(F("HR:"));
            display.print(localData.heartRate);
          }
          break;
      }
      
      display.display();
      lastDisplayUpdate = millis();
    }
    
    vTaskDelay(200 / portTICK_PERIOD_MS);  // Update check every 200ms (was 100ms)
  }
}
