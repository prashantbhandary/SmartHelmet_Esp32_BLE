#include "sensor_data.h"

// Global shared data and mutex
SensorData sharedData = {75, 98, 25.0, 36.5, "", "", true, 0};
SemaphoreHandle_t dataMutex;
SemaphoreHandle_t i2cMutex;

// BLE transmission flags
unsigned long bleTransmitStart = 0;
bool impactDetectedForBLE = false;
bool sosMessageForBLE = false;

void initializeSharedData() {
    // Create mutex for shared data and I2C
    dataMutex = xSemaphoreCreateMutex();
    i2cMutex = xSemaphoreCreateMutex();
    
    if (dataMutex == NULL || i2cMutex == NULL) {
        Serial.println("Failed to create mutex!");
        while(1);
    }
}