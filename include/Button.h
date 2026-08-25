#ifndef BUTTON_H
#define BUTTON_H

#include <Arduino.h>

namespace Button
{
    void begin();

    void update();

    // Returns true once when button is held strictly > 5 seconds
    bool isLongPressDetected();

    // Returns current physical button state
    bool isCurrentlyPressed();
}

#endif