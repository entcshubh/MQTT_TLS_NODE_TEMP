#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>

namespace Sensors
{
    // Initialize all sensors
    bool begin();

    // Update/read all sensors
    void update();

    // AHT20 values
    float getTemperature();
    float getHumidity();

    // Check whether AHT20 is working
    bool isAHT20Available();
}

#endif