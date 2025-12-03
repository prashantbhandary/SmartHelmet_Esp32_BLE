#ifndef TEMPERATURE_SENSOR_H
#define TEMPERATURE_SENSOR_H

#include <Arduino.h>
#include <Adafruit_MLX90614.h>

// Temperature Sensor Object
extern Adafruit_MLX90614 mlx;

// Temperature Functions
void initializeTemperatureSensor();
void mlxTask(void *parameter);

#endif