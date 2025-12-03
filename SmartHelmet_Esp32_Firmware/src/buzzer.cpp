#include "buzzer.h"

// Buzzer Pin
const int buzzerPin = 13;

// Buzzer Variables
bool buzzerActive = false;
bool shortBeepActive = false;
unsigned long shortBeepStartTime = 0;
const unsigned long SHORT_BEEP_DURATION = 200; // 200ms beep

void initializeBuzzer() {
    pinMode(buzzerPin, OUTPUT);
    digitalWrite(buzzerPin, LOW);
    
    // Test buzzer on startup
    Serial.println("Testing buzzer...");
    digitalWrite(buzzerPin, HIGH);
    delay(300);
    digitalWrite(buzzerPin, LOW);
    Serial.println("Buzzer test complete!");
}

void buzzerShortBeep() {
    shortBeepActive = true;
    shortBeepStartTime = millis();
    digitalWrite(buzzerPin, HIGH);
}

void startBuzzerAlert() {
    buzzerActive = true;
}

void stopBuzzerAlert() {
    buzzerActive = false;
    digitalWrite(buzzerPin, LOW);
}

void buzzerTask(void *parameter) {
    bool buzzerState = false;
    unsigned long lastToggle = 0;
    const unsigned long BUZZ_INTERVAL = 500; // 500ms on/off for continuous alert
    
    while(1) {
        // Handle short beep (SOS feedback)
        if (shortBeepActive) {
            if (millis() - shortBeepStartTime >= SHORT_BEEP_DURATION) {
                digitalWrite(buzzerPin, LOW);
                shortBeepActive = false;
            }
        }
        // Handle continuous buzzing for fall alert (only if no short beep)
        else if (buzzerActive) {
            if (millis() - lastToggle >= BUZZ_INTERVAL) {
                buzzerState = !buzzerState;
                digitalWrite(buzzerPin, buzzerState ? HIGH : LOW);
                lastToggle = millis();
            }
        } else {
            // Ensure buzzer is off when not active
            digitalWrite(buzzerPin, LOW);
            buzzerState = false;
        }
        
        vTaskDelay(10 / portTICK_PERIOD_MS); // Faster check for responsive beeping
    }
}