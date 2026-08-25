#include "ESPNowNode.h"

#include <WiFi.h>
#include <esp_now.h>

#include "ConfigManager.h"
#include "Sensors.h"

// =========================================================
// NODE CONFIGURATION
// =========================================================

// ---------------------------------------------------------
// LED
// ---------------------------------------------------------

#define ESP_NOW_STATUS_LED 26

// =========================================================
// ESP-NOW TIMING
// =========================================================

#define LED_BLINK_INTERVAL 500UL

// #define CONNECTION_TIMEOUT 10000UL

// =========================================================
// ESP-NOW CONNECTION TIMING
// =========================================================

// Retry HELLO every 1 second if Gateway is not connected
const unsigned long HELLO_INTERVAL = 1000;

// Wait 3 seconds for HELLO_ACK
const unsigned long HELLO_TIMEOUT = 3000;

// Wait 3 seconds for DATA_ACK
const unsigned long DATA_ACK_TIMEOUT = 3000;

// =========================================================
// INTERNAL VARIABLES
// =========================================================

namespace
{
    bool espNowInitialized = false;
    bool waitingForDataAck = false;
    bool gatewayConnected = false;

    bool ackReceived = false;

    bool waitingForAck = false;

    bool sensorDataSending = false;

    bool configurationModeActive = false;

    bool ledState = false;

    uint8_t gatewayMac[6];

    unsigned long helloSentTime = 0;

    unsigned long lastHelloTime = 0;
    unsigned long dataSentTime = 0;

    unsigned long lastSensorTime = 0;

    unsigned long lastLedTime = 0;

    unsigned long lastConnectionAttempt = 0;

    unsigned long sensorIntervalMs = 5000;

    const unsigned long DATA_RETRY_INTERVAL = 3000;

    unsigned long lastDataRetryTime = 0;

}

// =========================================================
// MAC CONVERSION
// =========================================================

bool convertMacAddress(
    const String &macString,
    uint8_t *macAddress)
{
    if (macString.length() != 17)
    {
        return false;
    }

    int values[6];

    int result =
        sscanf(
            macString.c_str(),
            "%02X:%02X:%02X:%02X:%02X:%02X",
            &values[0],
            &values[1],
            &values[2],
            &values[3],
            &values[4],
            &values[5]);

    if (result != 6)
    {
        return false;
    }

    for (int i = 0; i < 6; i++)
    {
        gatewayMac[i] =
            (uint8_t)values[i];
    }

    return true;
}

// =========================================================
// PRINT MAC
// =========================================================

void printMac(
    const uint8_t *mac)
{
    char buffer[18];

    snprintf(
        buffer,
        sizeof(buffer),
        "%02x:%02x:%02x:%02x:%02x:%02x",
        mac[0],
        mac[1],
        mac[2],
        mac[3],
        mac[4],
        mac[5]);

    Serial.print(buffer);
}

// =========================================================
// CONNECTION LED
// =========================================================

void updateConnectionLED()
{
    // -----------------------------------------------------
    // Gateway connected
    // LED OFF
    // -----------------------------------------------------

    if (gatewayConnected)
    {
        digitalWrite(
            ESP_NOW_STATUS_LED,
            LOW);

        ledState = false;

        return;
    }

    // -----------------------------------------------------
    // Gateway disconnected
    // LED BLINK
    // -----------------------------------------------------

    unsigned long currentTime =
        millis();

    if (currentTime -
            lastLedTime >=
        LED_BLINK_INTERVAL)
    {
        lastLedTime =
            currentTime;

        ledState =
            !ledState;

        digitalWrite(
            ESP_NOW_STATUS_LED,
            ledState);
    }
}

// =========================================================
// SEND CALLBACK
// =========================================================

void onDataSent(
    const uint8_t *mac,
    esp_now_send_status_t status)
{
    Serial.print(
        "[ESP-NOW] Send status: ");

    if (status ==
        ESP_NOW_SEND_SUCCESS)
    {
        Serial.println(
            "PASS");
    }
    else
    {
        Serial.println(
            "FAIL");

        // ---------------------------------------------
        // Communication failed
        // ---------------------------------------------

        gatewayConnected = false;

        ackReceived = false;

        waitingForAck = false;

        Serial.println();

        Serial.println(
            "[ESP-NOW] Gateway communication lost");

        Serial.println(
            "[ESP-NOW] Gateway connection: FAIL");

        Serial.println(
            "[ESP-NOW] Starting reconnection...");

        Serial.println(
            "[ESP-NOW] Connection LED: BLINKING");
    }
}

// =========================================================
// ESP-NOW RECEIVE CALLBACK - NODE
// Handles:
// HELLO_ACK
// DATA_ACK
// =========================================================

void onDataReceive(
    const uint8_t *mac,
    const uint8_t *data,
    int len)
{
    // =====================================================
    // VALIDATE RECEIVED DATA
    // =====================================================

    if (data == nullptr ||
        len <= 0)
    {
        return;
    }

    // =====================================================
    // CONVERT RECEIVED DATA TO STRING
    // =====================================================

    String message;

    message.reserve(
        len + 1);

    for (int i = 0;
         i < len;
         i++)
    {
        message +=
            (char)data[i];
    }

    // =====================================================
    // HELLO ACK
    // =====================================================

    if (message == "HELLO_ACK")
    {
        // -------------------------------------------------
        // HELLO successfully acknowledged
        // -------------------------------------------------

        waitingForAck =
            false;

        gatewayConnected =
            true;

        ackReceived =
            true;

        // -------------------------------------------------
        // Start sensor interval from successful connection
        // -------------------------------------------------

        lastSensorTime =
            millis();

        // -------------------------------------------------
        // LED OFF
        // -------------------------------------------------

        digitalWrite(
            ESP_NOW_STATUS_LED,
            LOW);

        Serial.println();
        Serial.println(
            "[ESP-NOW] HELLO_ACK received");

        Serial.println(
            "[ESP-NOW] Gateway connection: PASS");

        Serial.println(
            "[ESP-NOW] P2P communication: PASS");

        Serial.println(
            "[ESP-NOW] Connection LED: OFF");

        return;
    }

    // =====================================================
    // DATA ACK
    // =====================================================

    if (message == "DATA_ACK")
    {
        // -------------------------------------------------
        // Sensor data successfully received by Gateway
        // -------------------------------------------------

        waitingForDataAck =
            false;

        gatewayConnected =
            true;

        ackReceived =
            true;

        // -------------------------------------------------
        // IMPORTANT:
        // Restart configured sensor interval ONLY after
        // DATA_ACK is received.
        // -------------------------------------------------

        lastSensorTime =
            millis();

        // -------------------------------------------------
        // LED OFF
        // -------------------------------------------------

        digitalWrite(
            ESP_NOW_STATUS_LED,
            LOW);

        Serial.println();
        Serial.println(
            "[ESP-NOW] DATA_ACK received");

        Serial.println(
            "[ESP-NOW] Sensor data delivery: PASS");

        Serial.println(
            "[ESP-NOW] Gateway connection: PASS");

        Serial.println(
            "[ESP-NOW] Next transmission after configured interval");

        return;
    }

    // =====================================================
    // UNKNOWN MESSAGE
    // =====================================================

    Serial.print(
        "[ESP-NOW] Unknown response: ");

    Serial.println(
        message);
}

// =========================================================
// BEGIN
// =========================================================
bool ESPNowNode::begin()
{
    Serial.println();
    Serial.println(
        "================================");

    Serial.println(
        "ESP-NOW NODE");

    Serial.println(
        "================================");

    // =====================================================
    // LED
    // =====================================================

    pinMode(
        ESP_NOW_STATUS_LED,
        OUTPUT);

    digitalWrite(
        ESP_NOW_STATUS_LED,
        LOW);

    // =====================================================
    // LOAD CONFIGURATION
    // =====================================================

    if (!ConfigManager::hasConfig())
    {
        Serial.println(
            "[ESP-NOW] No Gateway configuration");

        return false;
    }

    NodeConfig config;

    if (!ConfigManager::loadConfig(config))
    {
        Serial.println(
            "[ESP-NOW] Configuration load: FAIL");

        return false;
    }

    // =====================================================
    // LOAD SENSOR INTERVAL
    // =====================================================

    // Minimum interval = 5 seconds

    if (config.interval < 5)
    {
        config.interval = 5;
    }

    // -----------------------------------------------------
    // Convert seconds to milliseconds
    // -----------------------------------------------------

    sensorIntervalMs =
        config.interval * 1000UL;

    // Serial.print(
    //     "[ESP-NOW] Sensor interval: ");

    // Serial.print(
    //     config.interval);

    // Serial.println(
    //     " seconds");

    // =====================================================
    // GATEWAY MAC
    // =====================================================

    Serial.print(
        "[ESP-NOW] Gateway MAC: ");

    Serial.println(
        config.gatewayMac);

    // =====================================================
    // CONVERT GATEWAY MAC
    // =====================================================

    if (!convertMacAddress(
            config.gatewayMac,
            gatewayMac))
    {
        Serial.println(
            "[ESP-NOW] Gateway MAC invalid");

        return false;
    }

    // =====================================================
    // WI-FI STATION MODE
    // =====================================================

    WiFi.mode(
        WIFI_STA);

    delay(100);

    // =====================================================
    // NODE MAC
    // =====================================================

    Serial.print(
        "[ESP-NOW] Node MAC: ");

    Serial.println(
        WiFi.macAddress());

    Serial.println("______________________________________________________");
    
    // =====================================================
    // ESP-NOW INITIALIZATION
    // =====================================================

    if (esp_now_init() != ESP_OK)
    {
        Serial.println(
            "[ESP-NOW] Initialization: FAIL");

        return false;
    }

    // =====================================================
    // REGISTER CALLBACKS
    // =====================================================

    esp_now_register_send_cb(
        onDataSent);

    esp_now_register_recv_cb(
        onDataReceive);

    // =====================================================
    // GATEWAY PEER
    // =====================================================

    esp_now_peer_info_t peerInfo = {};

    memcpy(
        peerInfo.peer_addr,
        gatewayMac,
        6);

    peerInfo.channel =
        0;

    peerInfo.encrypt =
        false;

    // =====================================================
    // CHECK GATEWAY PEER
    // =====================================================

    if (esp_now_is_peer_exist(
            gatewayMac))
    {
        Serial.println(
            "[ESP-NOW] Gateway peer already exists");
    }
    else
    {
        esp_err_t result =
            esp_now_add_peer(
                &peerInfo);

        if (result != ESP_OK)
        {
            Serial.print(
                "[ESP-NOW] Gateway peer add: FAIL");

            Serial.print(
                " | Error: ");

            Serial.println(
                result);

            return false;
        }

        Serial.println(
            "[ESP-NOW] Gateway peer add: PASS");
    }

    // =====================================================
    // INITIALIZE ESP-NOW STATE
    // =====================================================

    espNowInitialized =
        true;

    gatewayConnected =
        false;

    ackReceived =
        false;

    // -----------------------------------------------------
    // Waiting for HELLO_ACK
    // -----------------------------------------------------

    waitingForAck =
        false;

    // -----------------------------------------------------
    // No DATA_ACK waiting yet
    // -----------------------------------------------------

    waitingForDataAck =
        false;

    // =====================================================
    // INITIALIZE TIMERS
    // =====================================================

    unsigned long now =
        millis();

    // -----------------------------------------------------
    // HELLO CONNECTION TIMER
    // -----------------------------------------------------
    // Force first HELLO immediately.
    // -----------------------------------------------------

    lastConnectionAttempt =
        now -
        HELLO_INTERVAL;

    // -----------------------------------------------------
    // Sensor timer
    // -----------------------------------------------------
    // It starts only after HELLO_ACK.
    // -----------------------------------------------------

    lastSensorTime =
        now;

    // -----------------------------------------------------
    // DATA retry timer
    // -----------------------------------------------------

    lastDataRetryTime =
        now;

    // =====================================================
    // STATUS
    // =====================================================

    Serial.println(
        "[ESP-NOW] Initialization: PASS");

    // Serial.println(
    //     "[ESP-NOW] Gateway connection: WAITING");

    // Serial.println(
    //     "[ESP-NOW] Sending HELLO...");

    return true;
}

// =========================================================
// SEND SENSOR DATA
// JSON -> HEX -> ESP-NOW
// =========================================================

// =========================================================
// SEND SENSOR DATA
// JSON -> HEX -> ESP-NOW
// =========================================================

bool ESPNowNode::sendSensorData()
{
    // =====================================================
    // LOAD CONFIGURATION
    // =====================================================

    NodeConfig config;

    if (!ConfigManager::loadConfig(config))
    {
        Serial.println(
            "[ESP-NOW] Configuration load: FAIL");

        return false;
    }

    // =====================================================
    // READ SENSOR
    // =====================================================

    Sensors::update();

    if (!Sensors::isAHT20Available())
    {
        Serial.println(
            "[ESP-NOW] AHT20: NOT AVAILABLE");

        return false;
    }

    float temperature =
        Sensors::getTemperature();

    float humidity =
        Sensors::getHumidity();

    // =====================================================
    // NODE MAC
    // =====================================================

    String nodeMac =
        WiFi.macAddress();

    nodeMac.toLowerCase();

    // =====================================================
    // CREATE REDUCED JSON
    // =====================================================

    String json;

    json.reserve(150);

    json = "{";

    json += "\"NN\":\"";
    json += config.nodeName;
    json += "\",";

    json += "\"u1\":";
    json += String(
        temperature,
        2);

    json += ",";

    json += "\"u2\":";
    json += String(
        humidity,
        2);

    json += ",";

    json += "\"NL\":\"";
    json += config.nodeLocation;
    json += "\",";

    json += "\"NM\":\"";
    json += nodeMac;
    json += "\"";

    json += "}";

    // =====================================================
    // PRINT JSON
    // =====================================================

    Serial.println();
    Serial.println(
        "================================");

    Serial.println(
        "NODE SENSOR JSON");

    Serial.println(
        "================================");

    Serial.println(
        json);

    Serial.println(
        "================================");

    // =====================================================
    // CONVERT JSON TO HEX
    // =====================================================

    String hexData;

    hexData.reserve(
        json.length() * 2);

    for (size_t i = 0;
         i < json.length();
         i++)
    {
        uint8_t value =
            (uint8_t)json[i];

        char buffer[3];

        snprintf(
            buffer,
            sizeof(buffer),
            "%02X",
            value);

        hexData +=
            buffer;
    }

    // =====================================================
    // PRINT HEX
    // =====================================================

    Serial.println();
    Serial.println(
        "HEX DATA:");

    Serial.println(
        hexData);

    Serial.print(
        "Payload Length: ");

    Serial.println(
        hexData.length());

    // =====================================================
    // SEND HEX DATA
    // =====================================================

    Serial.println(
        "[ESP-NOW] Sending HEX payload...");

    esp_err_t result =
        esp_now_send(
            gatewayMac,
            (const uint8_t *)hexData.c_str(),
            hexData.length());

    // =====================================================
    // SEND REQUEST RESULT
    // =====================================================

    if (result == ESP_OK)
    {
        // -------------------------------------------------
        // Packet accepted by ESP-NOW
        // -------------------------------------------------

        waitingForDataAck =
            true;

        dataSentTime =
            millis();

        Serial.println(
            "[ESP-NOW] Data send request: PASS");

        Serial.println(
            "[ESP-NOW] Waiting for DATA_ACK...");

        return true;
    }

    // =====================================================
    // SEND REQUEST FAILED
    // =====================================================

    Serial.print(
        "[ESP-NOW] Data send request: FAIL");

    Serial.print(
        " | Error: ");

    Serial.println(
        result);

    waitingForDataAck =
        false;

    gatewayConnected =
        false;

    ackReceived =
        false;

    return false;
}

// =========================================================
// UPDATE
// =========================================================
void ESPNowNode::update()
{
    // =====================================================
    // CONFIGURATION MODE
    // =====================================================

    if (configurationModeActive)
    {
        return;
    }

    // =====================================================
    // ESP-NOW INITIALIZATION CHECK
    // =====================================================

    if (!espNowInitialized)
    {
        return;
    }

    unsigned long currentTime =
        millis();

    // =====================================================
    // UPDATE CONNECTION LED
    // =====================================================

    updateConnectionLED();

    // =====================================================
    // WAITING FOR HELLO ACK
    // =====================================================

    if (waitingForAck)
    {
        if (currentTime -
                helloSentTime >=
            HELLO_TIMEOUT)
        {
            waitingForAck =
                false;

            gatewayConnected =
                false;

            ackReceived =
                false;

            Serial.println(
                "[ESP-NOW] HELLO ACK timeout");

            Serial.println(
                "[ESP-NOW] Gateway connection: FAIL");

            Serial.println(
                "[ESP-NOW] Retrying HELLO...");
        }

        return;
    }

    // =====================================================
    // GATEWAY NOT CONNECTED
    // =====================================================

    if (!gatewayConnected)
    {
        if (currentTime -
                lastConnectionAttempt >=
            HELLO_INTERVAL)
        {
            lastConnectionAttempt =
                currentTime;

            Serial.println();
            Serial.println(
                "[ESP-NOW] Sending HELLO...");

            // -------------------------------------------------
            // Make sure Gateway peer exists
            // -------------------------------------------------

            if (!esp_now_is_peer_exist(
                    gatewayMac))
            {
                esp_now_peer_info_t peerInfo = {};

                memcpy(
                    peerInfo.peer_addr,
                    gatewayMac,
                    6);

                peerInfo.channel =
                    0;

                peerInfo.encrypt =
                    false;

                esp_err_t result =
                    esp_now_add_peer(
                        &peerInfo);

                if (result != ESP_OK)
                {
                    Serial.print(
                        "[ESP-NOW] Gateway peer add: FAIL");

                    Serial.print(
                        " | Error: ");

                    Serial.println(
                        result);

                    return;
                }

                Serial.println(
                    "[ESP-NOW] Gateway peer added: PASS");
            }

            // -------------------------------------------------
            // Send HELLO
            // -------------------------------------------------

            sendHello();
        }

        return;
    }

    // =====================================================
    // WAITING FOR DATA ACK
    // =====================================================

    if (waitingForDataAck)
    {
        if (currentTime -
                dataSentTime >=
            DATA_ACK_TIMEOUT)
        {
            waitingForDataAck =
                false;

            gatewayConnected =
                false;

            ackReceived =
                false;

            // Retry DATA quickly
            lastDataRetryTime =
                currentTime;

            Serial.println(
                "[ESP-NOW] DATA ACK timeout");

            Serial.println(
                "[ESP-NOW] Gateway connection: FAIL");

            Serial.println(
                "[ESP-NOW] Retrying DATA...");
        }

        return;
    }

    // =====================================================
    // GATEWAY CONNECTED
    // =====================================================

    // =====================================================
    // GATEWAY CONNECTED
    // =====================================================

    if (gatewayConnected)
    {
        // -------------------------------------------------
        // Send DATA according to configured interval
        // -------------------------------------------------

        if (currentTime -
                lastSensorTime >=
            sensorIntervalMs)
        {
            Serial.println();
            Serial.println(
                "[ESP-NOW] Sensor interval reached");

            Serial.println(
                "[ESP-NOW] Sending sensor data...");

            bool result =
                sendSensorData();

            if (!result)
            {
                gatewayConnected =
                    false;

                ackReceived =
                    false;

                waitingForDataAck =
                    false;

                // Retry connection using HELLO
                lastConnectionAttempt =
                    currentTime -
                    HELLO_INTERVAL;

                Serial.println(
                    "[ESP-NOW] Sensor data send failed");

                Serial.println(
                    "[ESP-NOW] Gateway connection: FAIL");

                Serial.println(
                    "[ESP-NOW] Reconnecting...");
            }
        }
    }
}

// =========================================================
// SEND HELLO TO GATEWAY
// =========================================================

bool ESPNowNode::sendHello()
{
    // =====================================================
    // CHECK ESP-NOW INITIALIZATION
    // =====================================================

    if (!espNowInitialized)
    {
        return false;
    }

    // =====================================================
    // HELLO MESSAGE
    // =====================================================

    const char *hello =
        "HELLO";

    // =====================================================
    // SEND HELLO
    // =====================================================

    esp_err_t result =
        esp_now_send(
            gatewayMac,
            (const uint8_t *)hello,
            strlen(hello));

    // =====================================================
    // SEND REQUEST RESULT
    // =====================================================

    if (result == ESP_OK)
    {
        // -------------------------------------------------
        // Waiting for HELLO_ACK
        // -------------------------------------------------

        waitingForAck =
            true;

        helloSentTime =
            millis();

        Serial.println(
            "[ESP-NOW] HELLO send request: PASS");

        // Serial.println(
        //     "[ESP-NOW] Waiting for HELLO_ACK:");

        return true;
    }
    
    // =====================================================
    // SEND FAILED
    // =====================================================

    waitingForAck =
        false;

    gatewayConnected =
        false;

    ackReceived =
        false;

    Serial.print(
        "[ESP-NOW] HELLO send request: FAIL");

    Serial.print(
        " | Error: ");

    Serial.println(
        result);

    return false;
}

// =========================================================
// GATEWAY CONNECTION STATUS
// =========================================================

bool ESPNowNode::isGatewayConnected()
{
    return gatewayConnected;
}

// =========================================================
// ACK STATUS
// =========================================================

bool ESPNowNode::isAckReceived()
{
    return ackReceived;
}

// =========================================================
// INITIALIZATION STATUS
// =========================================================

bool ESPNowNode::isInitialized()
{
    return espNowInitialized;
}

// =========================================================
// DISCONNECT GATEWAY
// =========================================================

void ESPNowNode::disconnectGateway()
{
    gatewayConnected = false;

    ackReceived = false;

    waitingForAck = false;

    Serial.println(
        "[ESP-NOW] Gateway connection: DISCONNECTED");
}

// =========================================================
// CONFIGURATION MODE CONTROL
// =========================================================

void ESPNowNode::setConfigurationMode(
    bool enabled)
{
    configurationModeActive =
        enabled;

    // =====================================================
    // ENTER CONFIGURATION MODE
    // =====================================================

    if (enabled)
    {
        Serial.println();
        Serial.println(
            "[ESP-NOW] Configuration mode active");

        Serial.println(
            "[ESP-NOW] Data transmission stopped");

        Serial.println(
            "[ESP-NOW] Connection retry stopped");

        // -------------------------------------------------
        // Stop connection state
        // -------------------------------------------------

        gatewayConnected = false;

        ackReceived = false;

        waitingForAck = false;

        // -------------------------------------------------
        // Turn LED OFF
        // -------------------------------------------------

        digitalWrite(
            ESP_NOW_STATUS_LED,
            LOW);

        ledState = false;
    }

    // =====================================================
    // EXIT CONFIGURATION MODE
    // =====================================================

    else
    {
        Serial.println();
        Serial.println(
            "[ESP-NOW] Configuration mode stopped");

        Serial.println(
            "[ESP-NOW] Resuming Gateway connection");

        // -------------------------------------------------
        // Reset connection timers
        // -------------------------------------------------

        lastHelloTime = 0;

        lastConnectionAttempt = 0;

        lastSensorTime = millis();

        gatewayConnected = false;

        ackReceived = false;

        waitingForAck = false;
    }
}

// =========================================================
// RELOAD CONFIGURATION
// =========================================================

void ESPNowNode::reloadConfiguration()
{
    NodeConfig config;

    // -----------------------------------------------------
    // Load latest configuration from NVS
    // -----------------------------------------------------

    if (!ConfigManager::loadConfig(config))
    {
        Serial.println(
            "[ESP-NOW] Configuration reload: FAIL");

        return;
    }

    // -----------------------------------------------------
    // Update sensor interval
    // -----------------------------------------------------

    sensorIntervalMs =
        config.interval * 1000UL;

    // -----------------------------------------------------
    // Restart sensor timer
    // -----------------------------------------------------

    lastSensorTime =
        millis();

    // -----------------------------------------------------
    // Print new configuration
    // -----------------------------------------------------

    Serial.println();
    Serial.println(
        "================================");

    Serial.println(
        "[ESP-NOW] CONFIGURATION RELOADED");

    Serial.println(
        "================================");

    Serial.print(
        "[ESP-NOW] Gateway MAC: ");

    Serial.println(
        config.gatewayMac);

    Serial.print(
        "[ESP-NOW] Node ID: ");

    Serial.println(
        config.nodeId);

    Serial.print(
        "[ESP-NOW] Node Name: ");

    Serial.println(
        config.nodeName);

    Serial.print(
        "[ESP-NOW] Node Location: ");

    Serial.println(
        config.nodeLocation);

    Serial.print(
        "[ESP-NOW] Data interval: ");

    Serial.print(
        config.interval);

    Serial.println(
        " seconds");

    Serial.println(
        "================================");
}