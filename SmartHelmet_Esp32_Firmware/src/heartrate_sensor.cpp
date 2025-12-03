#include "heartrate_sensor.h"
#include "sensor_data.h"
#include <Wire.h>

// Heart Rate Sensor Object
MAX30105 particleSensor;

// Heart Rate Variables
const byte RATE_SIZE = 4;
byte rates[RATE_SIZE];
byte rateSpot = 0;
long lastBeat = 0;
float beatsPerMinute;
int beatAvg;
unsigned long hrMinuteStart = 0;
float hrSum = 0;
int hrCount = 0;
const long FINGER_THRESHOLD = 30000;

void initializeHeartRateSensor() {
    Wire.setClock(400000); // 400kHz for MAX30105
    if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
        Serial.println("MAX30105 was not found. Please check wiring/power.");
        while (1);
    }
    particleSensor.setup();
    particleSensor.setPulseAmplitudeRed(0x0A);
    particleSensor.setPulseAmplitudeGreen(0);
    Serial.println("MAX30105 initialized successfully!");
}

void heartRateTask(void *parameter) {
    hrMinuteStart = millis();
    vTaskDelay(100 / portTICK_PERIOD_MS); // Stagger task start
    
    while(1) {
        // Read heart rate sensor with I2C mutex
        long irValue = 0;
        if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            Wire.setClock(400000);
            irValue = particleSensor.getIR();
            xSemaphoreGive(i2cMutex);
        }
        
        bool fingerPresent = (irValue > FINGER_THRESHOLD);
        
        if (!fingerPresent) {
            // Send 0 when finger not detected and reset data
            if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                sharedData.heartRate = 0;
                xSemaphoreGive(dataMutex);
            }
            hrSum = 0;
            hrCount = 0;
            lastBeat = millis();
        } else {
            if (checkForBeat(irValue) == true) {
                long delta = millis() - lastBeat;
                lastBeat = millis();
                
                beatsPerMinute = 60 / (delta / 1000.0);
                
                if (beatsPerMinute > 20 && beatsPerMinute < 255) {
                    rates[rateSpot++] = (byte)beatsPerMinute;
                    rateSpot %= RATE_SIZE;
                    
                    beatAvg = 0;
                    for (byte x = 0; x < RATE_SIZE; x++)
                        beatAvg += rates[x];
                    beatAvg /= RATE_SIZE;
                    
                    hrSum += beatsPerMinute;
                    hrCount++;
                }
            }
        }
        
        // Only update shared data every 60 seconds with average
        if (millis() - hrMinuteStart >= 60000) {
            if (hrCount > 0) {
                int avgHR = hrSum / hrCount;
                if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                    sharedData.heartRate = avgHR;
                    xSemaphoreGive(dataMutex);
                }
            }
            hrMinuteStart = millis();
            hrSum = 0;
            hrCount = 0;
        }
        
        vTaskDelay(50 / portTICK_PERIOD_MS);
    }
}