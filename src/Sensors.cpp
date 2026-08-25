#include "Sensors.h"

#include <Wire.h>
#include <Adafruit_AHTX0.h>


#define SDA_PIN 21
#define SCL_PIN 22


namespace Sensors
{
    // ---------------------------------------------------------
    // Sensor objects
    // ---------------------------------------------------------

    Adafruit_AHTX0 aht20;

    // ---------------------------------------------------------
    // Sensor data
    // ---------------------------------------------------------

    float temperature = 0.0f;
    float humidity = 0.0f;

    bool aht20Available = false;

    // ---------------------------------------------------------
    // Initialize sensors
    // ---------------------------------------------------------

    bool begin()
    {
        Serial.println();
        Serial.println("================================");
        Serial.println("Initializing Sensors");
        Serial.println("================================");

        // Start I2C
        Wire.begin(SDA_PIN, SCL_PIN);

        // Initialize AHT20
        if (!aht20.begin())
        {
            Serial.println("[AHT20] NOT FOUND");
            aht20Available = false;
            return false;
        }

        Serial.println("[AHT20] Initialized successfully");

        aht20Available = true;

        return true;
    }

    // ---------------------------------------------------------
    // Read/update all sensors
    // ---------------------------------------------------------

    void update()
    {
        // -----------------------------
        // AHT20
        // -----------------------------

        if (aht20Available)
        {
            sensors_event_t humidityEvent;
            sensors_event_t temperatureEvent;

            aht20.getEvent(&humidityEvent, &temperatureEvent);

            temperature = temperatureEvent.temperature;
            humidity = humidityEvent.relative_humidity;
        }

        // -----------------------------------------------------
        // Future sensors can be added here
        // -----------------------------------------------------
        //
        // Example:
        //
        // readBME280();
        // readBMP280();
        // readSHT31();
        //
        // But main.cpp will not need to change.
        // -----------------------------------------------------
    }

    // ---------------------------------------------------------
    // Get temperature
    // ---------------------------------------------------------

    float getTemperature()
    {
        return temperature;
    }

    // ---------------------------------------------------------
    // Get humidity
    // ---------------------------------------------------------

    float getHumidity()
    {
        return humidity;
    }

    // ---------------------------------------------------------
    // AHT20 status
    // ---------------------------------------------------------

    bool isAHT20Available()
    {
        return aht20Available;
    }
}