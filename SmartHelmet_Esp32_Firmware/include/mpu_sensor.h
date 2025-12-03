#ifndef MPU_SENSOR_H
#define MPU_SENSOR_H

#include <Arduino.h>
#include <MPU9250_asukiaaa.h>

// MPU Sensor Object
extern MPU9250_asukiaaa mySensor;

// MPU Variables
#define MPU_ADDR 0x68
extern bool impactDetected;
extern unsigned long impactTime;

// MPU Functions
void initializeMPUSensor();
bool isMPUConnected();
void mpuTask(void *parameter);

#endif