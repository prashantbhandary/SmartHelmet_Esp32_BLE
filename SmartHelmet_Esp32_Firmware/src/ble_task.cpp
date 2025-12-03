#include "ble_task.h"
#include "ble_utils.h"
#include "sensor_data.h"

void bleTask(void *parameter) {
    bleTransmitStart = millis(); // Initialize BLE timer
    
    while(1) {
        handleBLEConnection();
        
        bool shouldTransmit = false;
        bool isRegularTransmission = (millis() - bleTransmitStart >= 60000);
        bool isImpactTransmission = impactDetectedForBLE;
        bool isSOSTransmission = sosMessageForBLE;
        
        if (isRegularTransmission || isImpactTransmission || isSOSTransmission) {
            shouldTransmit = true;
            
            if (isRegularTransmission) {
                bleTransmitStart = millis(); // Reset 60-second timer
            }
            
            if (isImpactTransmission) {
                impactDetectedForBLE = false; // Reset IMMEDIATELY to prevent repeats
            }
            
            if (isSOSTransmission) {
                sosMessageForBLE = false; // Reset IMMEDIATELY to prevent repeats
            }
        }
        
        if (shouldTransmit) {
            // Read shared data
            SensorData localData;
            if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                localData = sharedData;
                xSemaphoreGive(dataMutex);
            }
            
            // Create JSON payload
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
            
            // Transmit BLE data
            transmitBLEData(payload);
            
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