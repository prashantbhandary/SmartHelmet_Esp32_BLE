
/*
Arduino-MAX30100 oximetry / heart rate integrated sensor library
Copyright (C) 2017  OXullo Intersecans <x@brainrapers.org>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// This example can be used to test connectivity and operation of the sensor
// check the README file on the repo's root for a troubleshooting guide in case
// any of the tests running fail
#include <Arduino.h>
#include <Wire.h>
#include "MAX30100_PulseOximeter.h"

#define REPORTING_PERIOD_MS 1000

PulseOximeter pox;
uint32_t tsLastReport = 0;

void onBeatDetected() {
    Serial.println("♥ Beat detected");
}

void setup() {
    Serial.begin(115200);

    Wire.begin();
    Wire.setClock(100000);

    if (!pox.begin()) {
        Serial.println("MAX30100 not detected");
        for (;;);
    }

    pox.setIRLedCurrent(MAX30100_LED_CURR_7_6MA);
    pox.setOnBeatDetectedCallback(onBeatDetected);

    Serial.println("Sensor ready");
}

void loop() {
    pox.update();   // MUST be called very frequently

    if (millis() - tsLastReport > REPORTING_PERIOD_MS) {
        Serial.print("HR: ");
        Serial.print(pox.getHeartRate());
        Serial.print(" bpm | SpO2: ");
        Serial.print(pox.getSpO2());
        Serial.println(" %");

        tsLastReport = millis();
    }
}
