#include "ConfigManager.h"

#include <ArduinoJson.h>
#include <Preferences.h>

// =========================================================
// NVS
// =========================================================

Preferences preferences;

// NVS namespace

bool nvsInitialized = false;
String lastError = "";

#define NVS_NAMESPACE "node_config"

// NVS keys
#define KEY_GATEWAY_MAC "gateway_mac"
#define KEY_NODE_ID "node_id"
#define KEY_NODE_NAME "node_name"
#define KEY_NODE_LOCATION "node_location"
#define KEY_NODE_INTERVAL "interval"

namespace ConfigManager
{
    // =====================================================
    // BEGIN
    // =====================================================

    void begin()
    {
        Serial.println();
        Serial.println("================================");
        Serial.println("CONFIG MANAGER");
        Serial.println("================================");

        nvsInitialized =
            preferences.begin(
                NVS_NAMESPACE,
                false);

        if (nvsInitialized)
        {
            Serial.println(
                "[CONFIG] NVS initialized: PASS");
        }
        else
        {
            Serial.println(
                "[CONFIG] NVS initialized: FAIL");
        }
    }

    // =====================================================
    // VALIDATE MAC ADDRESS
    // =====================================================

    bool isValidMac(const String &mac)
    {
        // Expected format:
        //
        // XX:XX:XX:XX:XX:XX
        //
        // Length = 17

        if (mac.length() != 17)
        {
            return false;
        }

        // Check colon positions

        if (mac.charAt(2) != ':' ||
            mac.charAt(5) != ':' ||
            mac.charAt(8) != ':' ||
            mac.charAt(11) != ':' ||
            mac.charAt(14) != ':')
        {
            return false;
        }

        // Check hexadecimal characters

        for (int i = 0; i < mac.length(); i++)
        {
            if (i == 2 ||
                i == 5 ||
                i == 8 ||
                i == 11 ||
                i == 14)
            {
                continue;
            }

            char c = mac.charAt(i);

            bool isHex =
                (c >= '0' && c <= '9') ||
                (c >= 'A' && c <= 'F') ||
                (c >= 'a' && c <= 'f');

            if (!isHex)
            {
                return false;
            }
        }

        return true;
    }

    // =====================================================
    // PARSE JSON
    // =====================================================
    bool parseJson(
        const String &json,
        NodeConfig &config)
    {
        // =====================================================
        // RESET ERROR
        // =====================================================

        lastError = "";

        // =====================================================
        // PARSE JSON
        // =====================================================

        JsonDocument doc;

        DeserializationError error =
            deserializeJson(doc, json);

        if (error)
        {
            lastError = "INVALID_JSON";

            Serial.println();
            Serial.println(
                "[CONFIG] JSON parsing FAILED");

            Serial.print(
                "[CONFIG] Error: ");

            Serial.println(
                error.c_str());

            return false;
        }

        Serial.println(
            "[CONFIG] JSON syntax: VALID");

        // =====================================================
        // VALIDATE REQUIRED DATA
        //
        // Sequence/order is NOT checked.
        // =====================================================

        bool valid = true;

        String missingFields = "";

        // =====================================================
        // gateway_mac
        // =====================================================

        if (!doc["gateway_mac"].is<const char *>())
        {
            Serial.println(
                "[CONFIG] MISSING: gateway_mac");

            missingFields += "gateway_mac,";
            valid = false;
        }
        else
        {
            config.gatewayMac =
                doc["gateway_mac"].as<String>();

            if (config.gatewayMac.length() == 0)
            {
                Serial.println(
                    "[CONFIG] EMPTY: gateway_mac");

                missingFields += "gateway_mac,";
                valid = false;
            }
        }

        // =====================================================
        // node_id
        // =====================================================

        if (!doc["node_id"].is<const char *>())
        {
            Serial.println(
                "[CONFIG] MISSING: node_id");

            missingFields += "node_id,";
            valid = false;
        }
        else
        {
            config.nodeId =
                doc["node_id"].as<String>();

            if (config.nodeId.length() == 0)
            {
                Serial.println(
                    "[CONFIG] EMPTY: node_id");

                missingFields += "node_id,";
                valid = false;
            }
        }

        // =====================================================
        // node_name
        // =====================================================

        if (!doc["node_name"].is<const char *>())
        {
            Serial.println(
                "[CONFIG] MISSING: node_name");

            missingFields += "node_name,";
            valid = false;
        }
        else
        {
            config.nodeName =
                doc["node_name"].as<String>();

            if (config.nodeName.length() == 0)
            {
                Serial.println(
                    "[CONFIG] EMPTY: node_name");

                missingFields += "node_name,";
                valid = false;
            }
        }

        // =====================================================
        // node_location
        // =====================================================

        if (!doc["node_location"].is<const char *>())
        {
            Serial.println(
                "[CONFIG] MISSING: node_location");

            missingFields += "node_location,";
            valid = false;
        }
        else
        {
            config.nodeLocation =
                doc["node_location"].as<String>();

            if (config.nodeLocation.length() == 0)
            {
                Serial.println(
                    "[CONFIG] EMPTY: node_location");

                missingFields += "node_location,";
                valid = false;
            }
        }

        // =====================================================
        // INTERVAL
        // =====================================================

        // =====================================================
        // INTERVAL
        // =====================================================

        if (!doc["interval"].is<unsigned long>() &&
            !doc["interval"].is<int>())
        {
            Serial.println(
                "[CONFIG] MISSING: interval");

            missingFields += "interval,";
            valid = false;
        }
        else
        {
            uint32_t interval =
                doc["interval"].as<uint32_t>();

            // -------------------------------------------------
            // Minimum interval = 5 seconds
            // -------------------------------------------------

            if (interval < 5)
            {
                interval = 5;

                Serial.println(
                    "[CONFIG] Interval adjusted to 5 seconds");
            }

            config.interval = interval;

            Serial.print(
                "[CONFIG] Interval: ");

            Serial.print(
                config.interval);

            Serial.println(
                " seconds");
        }

        // =====================================================
        // HANDLE MISSING DATA
        // =====================================================

        if (!valid)
        {
            if (missingFields.endsWith(","))
            {
                missingFields.remove(
                    missingFields.length() - 1);
            }

            lastError =
                "MISSING: " + missingFields;

            Serial.println();
            Serial.println(
                "[CONFIG] Configuration INVALID");

            Serial.print(
                "[CONFIG] ");

            Serial.println(
                lastError);

            return false;
        }

        // =====================================================
        // VALIDATE GATEWAY MAC
        // =====================================================

        if (!isValidMac(config.gatewayMac))
        {
            lastError =
                "INVALID: gateway_mac";

            Serial.println();
            Serial.println(
                "[CONFIG] INVALID: gateway_mac");

            Serial.print(
                "[CONFIG] Received: ");

            Serial.println(
                config.gatewayMac);

            return false;
        }

        // =====================================================
        // CONFIGURATION VALID
        // =====================================================

        Serial.println();
        Serial.println(
            "[CONFIG] Configuration VALID");

        Serial.print(
            "Gateway MAC   : ");

        Serial.println(
            config.gatewayMac);

        Serial.print(
            "Node ID       : ");

        Serial.println(
            config.nodeId);

        Serial.print(
            "Node Name     : ");

        Serial.println(
            config.nodeName);

        Serial.print(
            "Node Location : ");

        Serial.println(
            config.nodeLocation);

            Serial.print(
            "Send Interval : ");

        Serial.println(
            config.interval);

        return true;
    }

    // =====================================================
    // SAVE CONFIGURATION
    // =====================================================

    bool saveConfig(
        const NodeConfig &config)
    {
        Serial.println();
        Serial.println("================================");
        Serial.println("SAVING CONFIGURATION");
        Serial.println("================================");

        // =====================================================
        // CHECK NVS
        // =====================================================

        if (!nvsInitialized)
        {
            Serial.println(
                "[CONFIG] ERROR: NVS is NOT initialized");

            return false;
        }

        Serial.println(
            "[CONFIG] NVS is ready");

        // =====================================================
        // TEST NVS WRITE
        // =====================================================

        Serial.println(
            "[CONFIG] Testing NVS write...");

        size_t testResult =
            preferences.putString(
                "test",
                "123");

        Serial.print(
            "[CONFIG] Test write result: ");

        Serial.println(
            testResult);

        if (testResult == 0)
        {
            Serial.println(
                "[CONFIG] TEST WRITE FAILED");

            return false;
        }

        Serial.println(
            "[CONFIG] Test write successful");

        // =====================================================
        // SAVE GATEWAY MAC
        // =====================================================

        Serial.println(
            "[CONFIG] Saving gateway_mac...");

        size_t result1 =
            preferences.putString(
                KEY_GATEWAY_MAC,
                config.gatewayMac);

        Serial.print(
            "[CONFIG] gateway_mac result: ");

        Serial.println(
            result1);

        if (result1 == 0)
        {
            Serial.println(
                "[CONFIG] gateway_mac SAVE FAILED");

            return false;
        }

        // =====================================================
        // SAVE NODE ID
        // =====================================================

        Serial.println(
            "[CONFIG] Saving node_id...");

        size_t result2 =
            preferences.putString(
                KEY_NODE_ID,
                config.nodeId);

        Serial.print(
            "[CONFIG] node_id result: ");

        Serial.println(
            result2);

        if (result2 == 0)
        {
            Serial.println(
                "[CONFIG] node_id SAVE FAILED");

            return false;
        }

        // =====================================================
        // SAVE NODE NAME
        // =====================================================

        Serial.println(
            "[CONFIG] Saving node_name...");

        size_t result3 =
            preferences.putString(
                KEY_NODE_NAME,
                config.nodeName);

        Serial.print(
            "[CONFIG] node_name result: ");

        Serial.println(
            result3);

        if (result3 == 0)
        {
            Serial.println(
                "[CONFIG] node_name SAVE FAILED");

            return false;
        }

        // =====================================================
        // SAVE NODE LOCATION
        // =====================================================

        Serial.println(
            "[CONFIG] Saving node_location...");

        size_t result4 =
            preferences.putString(
                KEY_NODE_LOCATION,
                config.nodeLocation);

        Serial.print(
            "[CONFIG] node_location result: ");

        Serial.println(
            result4);

        if (result4 == 0)
        {
            Serial.println(
                "[CONFIG] node_location SAVE FAILED");

            return false;
        }

        preferences.putUInt(
    KEY_NODE_INTERVAL,
    config.interval);

        // =====================================================
        // READ BACK
        // =====================================================

        Serial.println();
        Serial.println(
            "[CONFIG] Reading configuration from NVS...");

        String savedGatewayMac =
            preferences.getString(
                KEY_GATEWAY_MAC,
                "");

        String savedNodeId =
            preferences.getString(
                KEY_NODE_ID,
                "");

        String savedNodeName =
            preferences.getString(
                KEY_NODE_NAME,
                "");

        String savedNodeLocation =
            preferences.getString(
                KEY_NODE_LOCATION,
                "");

        uint32_t savedInterval =
            preferences.getUInt(
                KEY_NODE_INTERVAL,
                5);

        Serial.println();

        Serial.print(
            "Gateway MAC   : ");

        Serial.println(
            savedGatewayMac);

        Serial.print(
            "Node ID       : ");

        Serial.println(
            savedNodeId);

        Serial.print(
            "Node Name     : ");

        Serial.println(
            savedNodeName);

        Serial.print(
            "Node Location : ");

        Serial.println(
            savedNodeLocation);

        Serial.print(
            "Interval      : ");

        Serial.print(
            savedInterval);

        Serial.println(
            " seconds");

        // =====================================================
        // VERIFY
        // =====================================================

        if (savedGatewayMac != config.gatewayMac)
        {
            Serial.println(
                "[CONFIG] gateway_mac verification FAILED");

            return false;
        }

        if (savedNodeId != config.nodeId)
        {
            Serial.println(
                "[CONFIG] node_id verification FAILED");

            return false;
        }

        if (savedNodeName != config.nodeName)
        {
            Serial.println(
                "[CONFIG] node_name verification FAILED");

            return false;
        }

        if (savedNodeLocation != config.nodeLocation)
        {
            Serial.println(
                "[CONFIG] node_location verification FAILED");

            return false;
        }

        if (savedInterval != config.interval)
        {
            Serial.println(
                "[CONFIG] interval verification FAILED");

            return false;
        }

        // =====================================================
        // SUCCESS
        // =====================================================

        Serial.println();
        Serial.println(
            "================================");

        Serial.println(
            "[CONFIG] NVS SAVE SUCCESS");

        Serial.println(
            "================================");

        return true;
    }

    // =====================================================
    // LOAD CONFIGURATION
    // =====================================================

    bool loadConfig(
        NodeConfig &config)
    {
        // -------------------------------------------------
        // Check whether Gateway MAC exists
        // -------------------------------------------------

        if (!preferences.isKey(
                KEY_GATEWAY_MAC))
        {
            return false;
        }

        // -------------------------------------------------
        // Read Gateway MAC
        // -------------------------------------------------

        config.gatewayMac =
            preferences.getString(
                KEY_GATEWAY_MAC,
                "");

        // -------------------------------------------------
        // Read Node ID
        // -------------------------------------------------

        config.nodeId =
            preferences.getString(
                KEY_NODE_ID,
                "");

        // -------------------------------------------------
        // Read Node Name
        // -------------------------------------------------

        config.nodeName =
            preferences.getString(
                KEY_NODE_NAME,
                "");

        // -------------------------------------------------
        // Read Node Location
        // -------------------------------------------------

        config.nodeLocation =
            preferences.getString(
                KEY_NODE_LOCATION,
                "");

        // -------------------------------------------------
        // Read Interval
        // -------------------------------------------------

        config.interval =
            preferences.getUInt(
                KEY_NODE_INTERVAL,
                5);

        if (config.interval < 5)
        {
            config.interval = 5;
        }

        // -------------------------------------------------
        // Check data
        // -------------------------------------------------

        if (config.gatewayMac.length() == 0 ||
            config.nodeId.length() == 0 ||
            config.nodeName.length() == 0 ||
            config.nodeLocation.length() == 0)
        {
            return false;
        }

        return true;
    }

    // =====================================================
    // CHECK CONFIGURATION
    // =====================================================

    bool hasConfig()
    {
        return (
            preferences.isKey(KEY_GATEWAY_MAC) &&
            preferences.isKey(KEY_NODE_ID) &&
            preferences.isKey(KEY_NODE_NAME) &&
            preferences.isKey(KEY_NODE_LOCATION) &&
            preferences.isKey(KEY_NODE_INTERVAL));
    }

    // =====================================================
    // PRINT CONFIGURATION
    // =====================================================

    void printConfig()
    {
        NodeConfig config;

        if (!loadConfig(config))
        {
            Serial.println(
                "[CONFIG] No saved configuration");

            return;
        }

        Serial.println();
        Serial.println("================================");
        Serial.println("SAVED CONFIGURATION");
        Serial.println("================================");

        Serial.print(
            "Gateway MAC   : ");

        Serial.println(
            config.gatewayMac);

        Serial.print(
            "Node ID       : ");

        Serial.println(
            config.nodeId);

        Serial.print(
            "Node Name     : ");

        Serial.println(
            config.nodeName);

        Serial.print(
            "Node Location : ");

        Serial.println(
            config.nodeLocation);

                    Serial.print(
            "Send Interval : ");

        Serial.println(
            config.interval);

        Serial.println(
            "================================");
    }

    // =====================================================
    // GET LAST ERROR
    // =====================================================

    String getLastError()
    {
        return lastError;
    }
}