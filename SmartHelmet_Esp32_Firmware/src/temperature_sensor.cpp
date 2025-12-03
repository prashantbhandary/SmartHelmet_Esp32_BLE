#include "temperature_sensor.h"
#include "sensor_data.h"
#include <Wire.h>

// Temperature Sensor Object
Adafruit_MLX90614 mlx = Adafruit_MLX90614();

void initializeTemperatureSensor() {
    // Initialize MLX90614 with multiple attempts
    bool mlxInitialized = false;
    for (int attempts = 0; attempts < 5; attempts++) {
        if (mlx.begin()) {
            mlxInitialized = true;
            Serial.println("MLX90614 initialized successfully!");
            break;
        }
        delay(500);
    }
    
    if (!mlxInitialized) {
        Serial.println("MLX90614 failed to initialize!");
    }
}

void mlxTask(void *parameter) {
    unsigned long mlxReadStart = millis(); // Timer for 60-second MLX reading
    vTaskDelay(500 / portTICK_PERIOD_MS); // Stagger task start
    
    while(1) {
        // Read MLX sensor only once every 60 seconds
        if (millis() - mlxReadStart >= 60000) {
            float ambientTemp = NAN, bodyTemp = NAN;
            if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                Wire.setClock(100000);
                ambientTemp = mlx.readAmbientTempC();
                bodyTemp = mlx.readObjectTempC();
                xSemaphoreGive(i2cMutex);
            }
            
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
            }
            
            mlxReadStart = millis(); // Reset 60-second timer
        }
        
        vTaskDelay(1000 / portTICK_PERIOD_MS); // Check every second but only read every 60 seconds
    }
}