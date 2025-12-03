#ifndef BUTTONS_H
#define BUTTONS_H

#include <Arduino.h>

// Button Pins
extern const int button1Pin; // SOS button
extern const int button2Pin; // Cancel/Stop button

// Button States
extern volatile bool button1Pressed;
extern volatile bool button2Pressed;

// Button and Alert Variables
extern bool sosButtonPressed;
extern bool cancelButtonPressed;
extern bool fallAlertActive;
extern unsigned long fallDetectedTime;
extern const unsigned long FALL_CANCEL_TIMEOUT;

// Button Interrupt Service Routines
void IRAM_ATTR button1ISR();
void IRAM_ATTR button2ISR();

// Button Functions
void initializeButtons();
void buttonTask(void *parameter);

#endif