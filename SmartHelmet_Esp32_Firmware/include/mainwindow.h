#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <Arduino.h>

/**
 * Smart Helmet Device Multi-Sensor System
 * 
 * This is the main header file for the Smart Helmet Device project.
 * The system is designed with a modular architecture for better
 * code organization, maintainability, and readability.
 * 
 * File Structure:
 * ├── src/
 * │   ├── main.cpp              - Main application entry point
 * │   ├── ble_utils.cpp         - BLE communication utilities
 * │   ├── ble_task.cpp          - BLE transmission task
 * │   ├── sensor_data.cpp       - Shared data management
 * │   ├── buttons.cpp           - Button handling and interrupts
 * │   ├── buzzer.cpp            - Buzzer control and alerts
 * │   ├── heartrate_sensor.cpp  - Heart rate monitoring
 * │   ├── spo2_sensor.cpp       - Blood oxygen monitoring
 * │   ├── mpu_sensor.cpp        - Accelerometer/fall detection
 * │   └── temperature_sensor.cpp- Temperature monitoring
 * └── include/
 *     ├── mainwindow.h          - This header file
 *     ├── ble_utils.h           - BLE utilities header
 *     ├── ble_task.h            - BLE task header
 *     ├── sensor_data.h         - Shared data structures
 *     ├── buttons.h             - Button control header
 *     ├── buzzer.h              - Buzzer control header
 *     ├── heartrate_sensor.h    - Heart rate sensor header
 *     ├── spo2_sensor.h         - SPO2 sensor header
 *     ├── mpu_sensor.h          - MPU sensor header
 *     └── temperature_sensor.h  - Temperature sensor header
 * 
 * Benefits of this modular structure:
 * - Improved code readability and organization
 * - Easier debugging and maintenance
 * - Better separation of concerns
 * - Simplified testing of individual modules
 * - Reduced compilation time for changes
 * - Easier collaboration between developers
 */

// Version information
#define SMART_HELMET_VERSION "2.0.0"
#define SMART_HELMET_BUILD_DATE __DATE__
#define SMART_HELMET_BUILD_TIME __TIME__

// System configuration
#define SYSTEM_NAME "Smart-Helmet-Device01"
#define SYSTEM_ID 1

// Debug configuration
#ifdef DEBUG
    #define DEBUG_PRINT(x) Serial.print(x)
    #define DEBUG_PRINTLN(x) Serial.println(x)
#else
    #define DEBUG_PRINT(x)
    #define DEBUG_PRINTLN(x)
#endif

#endif // MAINWINDOW_H