#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include <Arduino.h>

// =========================================================
// NODE CONFIGURATION STRUCTURE
// =========================================================

struct NodeConfig
{
    String gatewayMac;
    String nodeId;
    String nodeName;
    String nodeLocation;
    uint32_t interval;
};

// =========================================================
// CONFIG MANAGER
// =========================================================

namespace ConfigManager
{
    // Initialize configuration manager
    void begin();

    // Parse and validate JSON
    bool parseJson(
        const String &json,
        NodeConfig &config);

    // Save configuration to NVS
    bool saveConfig(
        const NodeConfig &config);

    // Load configuration from NVS
    bool loadConfig(
        NodeConfig &config);

    // Check whether configuration exists
    bool hasConfig();

    // Print configuration
    void printConfig();

    // Validate Gateway MAC
    bool isValidMac(
        const String &mac);

    String getLastError();
}

#endif