#include <Arduino.h>

#include "Sensors.h"
#include "Button.h"
#include "BLEConfig.h"
#include "ConfigManager.h"
#include "ESPNowNode.h"

// =========================================================
// SYSTEM STATE
// =========================================================

enum class SystemState
{
    NORMAL,
    CONFIGURATION
};

SystemState systemState = SystemState::NORMAL;

// =========================================================
// SETUP
// =========================================================

void setup()
{
    Serial.begin(115200);

    delay(1000);

    Serial.println();
    Serial.println("================================");
    Serial.println("ESP32 NODE");
    Serial.println("================================");

    // -----------------------------------------------------
    // Initialize Configuration Manager / NVS
    // -----------------------------------------------------

    ConfigManager::begin();

    // -----------------------------------------------------
    // Initialize sensors
    // -----------------------------------------------------

    if (Sensors::begin())
    {
        Serial.println(
            "Sensor initialization: PASS");
    }
    else
    {
        Serial.println(
            "Sensor initialization: FAIL");
    }

    // -----------------------------------------------------
    // Initialize button
    // -----------------------------------------------------

    Button::begin();

    // -----------------------------------------------------
    // Check saved configuration
    // -----------------------------------------------------

    if (ConfigManager::hasConfig())
    {
        Serial.println();
        Serial.println(
            "[CONFIG] Saved configuration found");

        ConfigManager::printConfig();

        // -------------------------------------------------
        // Initialize ESP-NOW
        // -------------------------------------------------

        if (ESPNowNode::begin())
        {
            Serial.println(
                "[ESP-NOW] Node ready");
        }
        else
        {
            Serial.println(
                "[ESP-NOW] Node initialization failed");
        }
    }
    else
    {
        Serial.println();
        Serial.println(
            "[CONFIG] No saved configuration");
    }

    // -----------------------------------------------------
    // System ready
    // -----------------------------------------------------

    Serial.println();
    Serial.println("System ready");
    Serial.println("Mode: NORMAL");
}
// =========================================================
// NORMAL MODE
// =========================================================

void normalMode()
{
    // -----------------------------------------------------
    // Sensor reading and transmission are handled by
    // ESPNowNode according to configured interval.
    // -----------------------------------------------------
}

void configurationMode()
{
    static bool bleInitialized = false;

    // =====================================================
    // START BLE
    // =====================================================

    if (!bleInitialized)
    {
        BLEConfig::begin();

        bleInitialized = true;
    }

    // =====================================================
    // UPDATE BLE
    // =====================================================

    BLEConfig::update();

    // =====================================================
    // CHECK NEW JSON
    // =====================================================

    if (BLEConfig::hasNewData())
    {
        String jsonData =
            BLEConfig::getData();

        Serial.println();
        Serial.println("================================");
        Serial.println("CONFIGURATION RECEIVED");
        Serial.println("================================");

        Serial.println(jsonData);

        Serial.println("================================");

        // -------------------------------------------------
        // Parse JSON
        // -------------------------------------------------

        NodeConfig newConfig;

        bool valid =
            ConfigManager::parseJson(
                jsonData,
                newConfig);

        // -------------------------------------------------
        // Get error before clearing data
        // -------------------------------------------------

        String configError =
            ConfigManager::getLastError();

        // -------------------------------------------------
        // Clear BLE received data
        // -------------------------------------------------

        BLEConfig::clearData();

        // =================================================
        // VALID CONFIGURATION
        // =================================================

        if (valid)
        {
            Serial.println();
            Serial.println(
                "[CONFIG] JSON validation: PASS");

            // ---------------------------------------------
            // Save configuration
            // ---------------------------------------------

            if (ConfigManager::saveConfig(
                    newConfig))
            {
                Serial.println(
                    "[CONFIG] NVS save: PASS");

                // -------------------------------------------------
                // Show saved interval
                // -------------------------------------------------

                Serial.print(
                    "[CONFIG] New data interval: ");

                Serial.print(
                    newConfig.interval);

                Serial.println(
                    " seconds");

                // -------------------------------------------------
                // Send response to mobile
                // -------------------------------------------------

                BLEConfig::sendMessage(
                    "CONFIG_SAVED");

                delay(200);

                // -------------------------------------------------
                // Stop BLE
                // -------------------------------------------------

                BLEConfig::stop();

                bleInitialized = false;

                // -------------------------------------------------
                // Exit configuration mode
                // -------------------------------------------------

                ESPNowNode::setConfigurationMode(
                    false);

                ESPNowNode::reloadConfiguration();
                // -------------------------------------------------
                // IMPORTANT:
                // Reload the new configuration
                // -------------------------------------------------

                Serial.println(
                    "[SYSTEM] Returning to NORMAL mode");

                systemState =
                    SystemState::NORMAL;
            }
            else
            {
                Serial.println(
                    "[CONFIG] NVS save: FAIL");

                BLEConfig::sendMessage(
                    "CONFIG_SAVE_FAILED");
            }
        }

        // =================================================
        // INVALID CONFIGURATION
        // =================================================

        else
        {
            Serial.println();
            Serial.println(
                "[CONFIG] JSON validation: FAIL");

            Serial.print(
                "[CONFIG] Error: ");

            Serial.println(
                configError);

            // ---------------------------------------------
            // Send error to mobile
            // ---------------------------------------------

            BLEConfig::sendMessage(
                configError);

            Serial.println(
                "[CONFIG] Waiting for new configuration...");
        }
    }
}

// =========================================================
// MAIN LOOP
// =========================================================

void loop()
{

    // =====================================================
    // ESP-NOW
    // =====================================================

    ESPNowNode::update();

    // =====================================================
    // NORMAL MODE
    // =====================================================

    if (systemState == SystemState::NORMAL)
    {
        Button::update();

        if (Button::isLongPressDetected())
        {
            Serial.println();
            Serial.println(
                "================================");

            Serial.println(
                "ENTERING CONFIGURATION MODE");

            Serial.println(
                "================================");

            // -----------------------------------------------------
            // Stop ESP-NOW data transmission
            // -----------------------------------------------------

            ESPNowNode::setConfigurationMode(
                true);

            // -----------------------------------------------------
            // Change system state
            // -----------------------------------------------------

            systemState =
                SystemState::CONFIGURATION;

            Serial.println(
                "[SYSTEM] Normal tasks stopped");

            Serial.println(
                "[SYSTEM] ESP-NOW transmission stopped");

            Serial.println(
                "[SYSTEM] Starting BLE...");
        }

        normalMode();
    }

    // =====================================================
    // CONFIGURATION MODE
    // =====================================================

    else if (
        systemState ==
        SystemState::CONFIGURATION)
    {
        configurationMode();
    }
}