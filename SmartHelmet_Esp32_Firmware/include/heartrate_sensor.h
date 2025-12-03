#ifndef HEARTRATE_SENSOR_H
#define HEARTRATE_SENSOR_H

#include <Arduino.h>
#include "MAX30105.h"
#include "heartRate.h"

// Heart Rate Sensor Object
extern MAX30105 particleSensor;

// Heart Rate Variables
extern const byte RATE_SIZE;
extern byte rates[];
extern byte rateSpot;
extern long lastBeat;
extern float beatsPerMinute;
extern int beatAvg;
extern unsigned long hrMinuteStart;
extern float hrSum;
extern int hrCount;
extern const long FINGER_THRESHOLD;

// Heart Rate Functions
void initializeHeartRateSensor();
void heartRateTask(void *parameter);

#endif