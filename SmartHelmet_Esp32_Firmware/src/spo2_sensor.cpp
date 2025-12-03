#include "spo2_sensor.h"
#include "sensor_data.h"
#include "heartrate_sensor.h"
#include <Wire.h>

// SPO2 Variables
uint32_t irBuffer[SPO2_BUFFER_SIZE];
uint32_t redBuffer[SPO2_BUFFER_SIZE];
int32_t spo2Value;
int8_t validSPO2;
int32_t heartRateFromSPO2;
int8_t validHR;
unsigned long spo2MinuteStart = 0;
int spo2Sum = 0;
int spo2Count = 0;
byte spo2BufferIdx = 0;

void spo2Task(void *parameter) {
    spo2MinuteStart = millis();
    vTaskDelay(200 / portTICK_PERIOD_MS); // Stagger task start
    
    while(1) {
        // Read SPO2 sensor with I2C mutex
        uint32_t irVal = 0, redVal = 0;
        if (xSemaphoreTake(i2cMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            Wire.setClock(400000);
            irVal = particleSensor.getIR();
            redVal = particleSensor.getRed();
            particleSensor.nextSample();
            xSemaphoreGive(i2cMutex);
        }
        
        bool fingerPresent = (irVal > SPO2_FINGER_THRESHOLD);
        
        if (!fingerPresent) {
            // Send 0 when finger not detected and reset buffer
            if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                sharedData.spo2 = 0;
                xSemaphoreGive(dataMutex);
            }
            spo2BufferIdx = 0;
        } else {
            redBuffer[spo2BufferIdx] = redVal;
            irBuffer[spo2BufferIdx] = irVal;
            spo2BufferIdx++;
            
            if (spo2BufferIdx >= SPO2_BUFFER_SIZE) {
                maxim_heart_rate_and_oxygen_saturation(irBuffer, SPO2_BUFFER_SIZE,
                                                       redBuffer,
                                                       &spo2Value, &validSPO2,
                                                       &heartRateFromSPO2, &validHR);
                
                if (validSPO2 && spo2Value > 70 && spo2Value <= 100) {
                    spo2Sum += spo2Value;
                    spo2Count++;
                }
                spo2BufferIdx = 0;
            }
        }
        
        // Only update shared data every 60 seconds with average
        if (millis() - spo2MinuteStart >= 60000) {
            if (spo2Count > 0) {
                int avgSPO2 = spo2Sum / spo2Count;
                if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                    sharedData.spo2 = avgSPO2;
                    xSemaphoreGive(dataMutex);
                }
            }
            spo2Sum = 0;
            spo2Count = 0;
            spo2MinuteStart = millis();
        }
        
        vTaskDelay(50 / portTICK_PERIOD_MS);
    }
}