#ifndef BLE_CONFIG_H
#define BLE_CONFIG_H

#include <Arduino.h>

namespace BLEConfig
{
    void begin();

    void update();

    void stop();

    bool isConnected();

    bool hasNewData();

    String getData();

    void clearData();

    // Send response to connected BLE device
    void sendMessage(const String &message);
}

#endif