#ifndef BUZZER_H
#define BUZZER_H

#include <Arduino.h>

// Buzzer Pin
extern const int buzzerPin;

// Buzzer Variables
extern bool buzzerActive;
extern bool shortBeepActive;
extern unsigned long shortBeepStartTime;
extern const unsigned long SHORT_BEEP_DURATION;

// Buzzer Functions
void initializeBuzzer();
void buzzerShortBeep();
void startBuzzerAlert();
void stopBuzzerAlert();
void buzzerTask(void *parameter);

#endif