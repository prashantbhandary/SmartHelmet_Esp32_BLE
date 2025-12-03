#ifndef SPO2_SENSOR_H
#define SPO2_SENSOR_H

#include <Arduino.h>
#include "spo2_algorithm.h"

// SPO2 Variables
#define SPO2_BUFFER_SIZE 100
#define SPO2_FINGER_THRESHOLD 50000

extern uint32_t irBuffer[];
extern uint32_t redBuffer[];
extern int32_t spo2Value;
extern int8_t validSPO2;
extern int32_t heartRateFromSPO2;
extern int8_t validHR;
extern unsigned long spo2MinuteStart;
extern int spo2Sum;
extern int spo2Count;
extern byte spo2BufferIdx;

// SPO2 Functions
void spo2Task(void *parameter);

#endif