#include "buttons.h"
#include "sensor_data.h"
#include "buzzer.h"

// Button Pins
const int button1Pin = 23; // SOS button
const int button2Pin = 4;  // Cancel/Stop button

// Button States
volatile bool button1Pressed = false;
volatile bool button2Pressed = false;

// Button and Alert Variables
bool sosButtonPressed = false;
bool cancelButtonPressed = false;
bool fallAlertActive = false;
unsigned long fallDetectedTime = 0;
const unsigned long FALL_CANCEL_TIMEOUT = 3000; // 3 seconds to cancel

void IRAM_ATTR button1ISR() {
    button1Pressed = true;
}

void IRAM_ATTR button2ISR() {
    button2Pressed = true;
}

void initializeButtons() {
    pinMode(button1Pin, INPUT);
    pinMode(button2Pin, INPUT);
    
    // Attach button interrupts
    attachInterrupt(digitalPinToInterrupt(button1Pin), button1ISR, FALLING);
    attachInterrupt(digitalPinToInterrupt(button2Pin), button2ISR, FALLING);
    
    Serial.println("Buttons initialized!");
}

void buttonTask(void *parameter) {
    while(1) {
        // Check SOS button (Button 1)
        if (button1Pressed) {
            button1Pressed = false;
            
            // Give feedback with short beep
            buzzerShortBeep();
            
            // Set SOS flag for immediate BLE transmission
            sosMessageForBLE = true;
            
            // Update shared data
            if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                sharedData.sosStatus = "SOS Alert";
                xSemaphoreGive(dataMutex);
            } else {
                sharedData.sosStatus = "";
            }
        }
        
        // Check Cancel button (Button 2)
        if (button2Pressed) {
            button2Pressed = false;
            
            // If fall alert is active and within cancel timeout
            if (fallAlertActive && (millis() - fallDetectedTime < FALL_CANCEL_TIMEOUT)) {
                Serial.println("CANCELLED");
                fallAlertActive = false;
                stopBuzzerAlert();
                
                // Clear impact status
                if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                    sharedData.mpuStatus = "";
                    sharedData.sosStatus = "";
                    xSemaphoreGive(dataMutex);
                }
                // Don't send BLE message for this fall
                impactDetectedForBLE = false;
            }
        }
        
        vTaskDelay(50 / portTICK_PERIOD_MS); // Check buttons every 50ms
    }
}