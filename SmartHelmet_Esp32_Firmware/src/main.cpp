#include <Arduino.h>
#include <Wire.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Include all module headers
#include "sensor_data.h"
#include "ble_utils.h"
#include "ble_task.h"
#include "buttons.h"
#include "buzzer.h"
#include "heartrate_sensor.h"
#include "spo2_sensor.h"
#include "mpu_sensor.h"
#include "temperature_sensor.h"

// Function prototypes
void initializeSensors();

void setup() {
    Serial.begin(115200);
    Serial.println("Initializing Smart Helmet Device Multi-Sensor System...");
    initializeSharedData();
    initializeButtons();
    initializeBuzzer();
    initializeSensors();
    initializeBLE();
    
    // Create RTOS tasks
    xTaskCreatePinnedToCore(
        heartRateTask,
        "HeartRateTask",
        4096,
        NULL,
        2,
        NULL,
        0
    );
    
    xTaskCreatePinnedToCore(
        spo2Task,
        "SPO2Task",
        4096,
        NULL,
        2,
        NULL,
        0
    );
    
    xTaskCreatePinnedToCore(
        mpuTask,
        "MPUTask",
        4096,
        NULL,
        3, // Higher priority for safety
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
        1,
        NULL,
        1
    );
    
    xTaskCreatePinnedToCore(
        buttonTask,
        "ButtonTask",
        2048,
        NULL,
        4, // High priority for responsiveness
        NULL,
        0
    );
    
    xTaskCreatePinnedToCore(
        buzzerTask,
        "BuzzerTask",
        2048,
        NULL,
        3, // High priority for alerts
        NULL,
        0
    );
    
    Serial.println("All tasks created successfully!");
}

void loop() {
    // Empty - all work done in tasks
    vTaskDelay(1000 / portTICK_PERIOD_MS);
}

void initializeSensors() {
    // Initialize I2C with slower speed for MLX90614 compatibility
    Wire.begin(21, 22); // SDA, SCL for ESP32
    Wire.setClock(100000); // 100kHz for better MLX90614 compatibility
    
    Serial.println("Initializing sensors...");
    
    // Initialize each sensor module
    initializeTemperatureSensor();
    initializeHeartRateSensor();
    initializeMPUSensor();
    
    Serial.println("All sensors initialization completed!");
}

