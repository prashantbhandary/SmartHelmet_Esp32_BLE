#ifndef SENSOR_DATA_H
#define SENSOR_DATA_H

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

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

// Global shared data and mutex
extern SensorData sharedData;
extern SemaphoreHandle_t dataMutex;
extern SemaphoreHandle_t i2cMutex;

// BLE transmission flags
extern unsigned long bleTransmitStart;
extern bool impactDetectedForBLE;
extern bool sosMessageForBLE;

// Initialize shared data
void initializeSharedData();

#endif