#include "mpu_sensor.h"
#include "sensor_data.h"
#include "buttons.h"
#include "buzzer.h"
#include <Wire.h>

// MPU Sensor Object
MPU9250_asukiaaa mySensor;

// MPU Variables
bool impactDetected = false;
unsigned long impactTime = 0;

void initializeMPUSensor() {
    mySensor.beginAccel();
    mySensor.beginGyro();
    mySensor.beginMag();
    Serial.println("MPU9250 initialized successfully!");
}

bool isMPUConnected() {
    Wire.beginTransmission(MPU_ADDR);
    return (Wire.endTransmission() == 0);
}

void mpuTask(void *parameter) {
    vTaskDelay(300 / portTICK_PERIOD_MS); // Stagger task start
    
    while(1) {
        bool mpuConnected = false;
        float ax = 0, ay = 0, az = 0;
        
        // Read MPU sensor with I2C mutex
        if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            Wire.setClock(400000);
            mpuConnected = isMPUConnected();
            
            if (mpuConnected) {
                mySensor.accelUpdate();
                ax = mySensor.accelX();
                ay = mySensor.accelY();
                az = mySensor.accelZ();
            }
            xSemaphoreGive(i2cMutex);
        }
        
        if (!mpuConnected) {
            Serial.println("ERROR: MPU9250 not detected!");
            vTaskDelay(1000 / portTICK_PERIOD_MS);
            continue;
        }
        
        float g = sqrt(ax*ax + ay*ay + az*az);
        
        String impactMsg = "";
        
        // Impact detection (>2.5g)
        if (!impactDetected && g > 2.5) {
            impactDetected = true;
            impactTime = millis();
            fallDetectedTime = millis(); // Start 3-second cancel window
            fallAlertActive = true;
            impactMsg = "Impact detected";
            
            Serial.println("IMPACT! G:" + String(g));
            
            // Start buzzer immediately
            startBuzzerAlert();
        }
        
        // Check if 3 seconds passed without cancel - then send BLE ONCE
        if (fallAlertActive && (millis() - fallDetectedTime >= FALL_CANCEL_TIMEOUT)) {
            if (!impactDetectedForBLE) { // Only set once
                impactDetectedForBLE = true;
                fallAlertActive = false; // Stop the alert cycle immediately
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
        
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}