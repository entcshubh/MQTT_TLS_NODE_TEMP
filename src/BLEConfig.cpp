#include "BLEConfig.h"

#include <NimBLEDevice.h>

// =========================================================
// CONFIGURATION LED
// =========================================================

#define CONFIG_LED_PIN 26

#define LED_BLINK_INTERVAL 200

// =========================================================
// BLE CONFIGURATION
// =========================================================

#define BLE_DEVICE_NAME "NODE_CONFIG"

#define SERVICE_UUID \
    "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"

#define CHARACTERISTIC_UUID_RX \
    "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"

#define CHARACTERISTIC_UUID_TX \
    "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

namespace BLEConfig
{
    // =====================================================
    // BLE OBJECTS
    // =====================================================

    NimBLEServer *pServer = nullptr;

    NimBLECharacteristic *pRxCharacteristic = nullptr;
    NimBLECharacteristic *pTxCharacteristic = nullptr;

    // =====================================================
    // BLE STATE
    // =====================================================

    bool bleStarted = false;
    bool deviceConnected = false;

    // -----------------------------------------------------
    // New data flag
    // -----------------------------------------------------

    bool newDataAvailable = false;

    // -----------------------------------------------------
    // Received data
    // -----------------------------------------------------

    String rxBuffer = "";
    String receivedData = "";

    // LED
    bool ledState = false;
    unsigned long lastLedBlink = 0;

    // =====================================================
    // SERVER CALLBACKS
    // =====================================================

    class ServerCallbacks : public NimBLEServerCallbacks
    {
    public:
        void onConnect(
            NimBLEServer *server,
            NimBLEConnInfo &connInfo) override
        {
            deviceConnected = true;

            Serial.println();
            Serial.println("================================");
            Serial.println("[BLE] DEVICE CONNECTED");
            Serial.println("================================");
        }

        void onDisconnect(
            NimBLEServer *server,
            NimBLEConnInfo &connInfo,
            int reason) override
        {
            deviceConnected = false;

            Serial.println();
            Serial.println("[BLE] DEVICE DISCONNECTED");

            Serial.print("[BLE] Disconnect reason: ");
            Serial.println(reason);

            NimBLEDevice::startAdvertising();

            Serial.println("[BLE] Advertising restarted");
        }
    };

    // =========================================================
    // RX CALLBACKS
    // =========================================================

    class RXCallbacks : public NimBLECharacteristicCallbacks
    {
    public:
        void onWrite(
            NimBLECharacteristic *characteristic,
            NimBLEConnInfo &connInfo) override
        {
            std::string value =
                characteristic->getValue();

            if (value.empty())
            {
                return;
            }

            String chunk =
                String(value.c_str());

            Serial.println();
            Serial.println("[BLE] RX CHUNK:");
            Serial.println(chunk);

            // =================================================
            // ADD TO RX BUFFER
            // =================================================

            rxBuffer += chunk;

            // =================================================
            // FIND JSON START/END
            // =================================================

            int startIndex =
                rxBuffer.indexOf('{');

            int endIndex =
                rxBuffer.lastIndexOf('}');

            // =================================================
            // COMPLETE JSON FOUND
            // =================================================

            if (startIndex >= 0 &&
                endIndex > startIndex)
            {
                receivedData =
                    rxBuffer.substring(
                        startIndex,
                        endIndex + 1);

                // Clear RX buffer
                rxBuffer = "";

                // Mark complete data
                newDataAvailable = true;

                Serial.println();
                Serial.println("================================");
                Serial.println("[BLE] COMPLETE JSON RECEIVED");
                Serial.println("================================");

                Serial.println(
                    receivedData);

                Serial.println(
                    "================================");
            }
        }
    };

    // =====================================================
    // BEGIN BLE
    // =====================================================

    void begin()
    {
        if (bleStarted)
        {
            return;
        }

        pinMode(CONFIG_LED_PIN, OUTPUT);

        digitalWrite(CONFIG_LED_PIN, LOW);

        ledState = false;
        lastLedBlink = millis();

        Serial.println();
        Serial.println("================================");
        Serial.println("STARTING BLE CONFIGURATION");
        Serial.println("================================");

        // -------------------------------------------------
        // Reset data
        // -------------------------------------------------

        receivedData = "";
        rxBuffer = "";
        newDataAvailable = false;

        // -------------------------------------------------
        // Initialize NimBLE
        // -------------------------------------------------

        NimBLEDevice::init(BLE_DEVICE_NAME);

        Serial.println("[BLE] NimBLE initialized");

        // -------------------------------------------------
        // Create server
        // -------------------------------------------------

        pServer =
            NimBLEDevice::createServer();

        pServer->setCallbacks(
            new ServerCallbacks());

        // Automatically advertise after disconnect
        pServer->advertiseOnDisconnect(true);

        Serial.println("[BLE] Server created");

        // -------------------------------------------------
        // Create service
        // -------------------------------------------------

        NimBLEService *pService =
            pServer->createService(
                SERVICE_UUID);

        Serial.println("[BLE] Service created");

        // -------------------------------------------------
        // RX characteristic
        // -------------------------------------------------

        pRxCharacteristic =
            pService->createCharacteristic(
                CHARACTERISTIC_UUID_RX,
                NIMBLE_PROPERTY::WRITE |
                    NIMBLE_PROPERTY::WRITE_NR);

        pRxCharacteristic->setCallbacks(
            new RXCallbacks());

        // -------------------------------------------------
        // TX characteristic
        // -------------------------------------------------

        pTxCharacteristic =
            pService->createCharacteristic(
                CHARACTERISTIC_UUID_TX,
                NIMBLE_PROPERTY::NOTIFY);

        // -------------------------------------------------
        // Start service
        // -------------------------------------------------

        pService->start();

        Serial.println("[BLE] Service started");

        // -------------------------------------------------
        // Advertising
        // -------------------------------------------------

        NimBLEAdvertising *pAdvertising =
            NimBLEDevice::getAdvertising();

        pAdvertising->setName(
            BLE_DEVICE_NAME);

        pAdvertising->addServiceUUID(
            SERVICE_UUID);

        pAdvertising->enableScanResponse(
            true);

        // -------------------------------------------------
        // Start advertising
        // -------------------------------------------------

        NimBLEDevice::startAdvertising();

        bleStarted = true;

        Serial.println();
        Serial.println("================================");
        Serial.println("BLE READY");
        Serial.println("================================");

        Serial.print("BLE Name: ");
        Serial.println(BLE_DEVICE_NAME);

        Serial.println("Waiting for configuration device...");
    }

    // =====================================================
    // UPDATE
    // =====================================================

    void update()
    {
        if (!bleStarted)
        {
            return;
        }

        // =====================================================
        // CONFIGURATION LED BLINK
        // =====================================================

        unsigned long currentTime = millis();

        if (currentTime - lastLedBlink >= LED_BLINK_INTERVAL)
        {
            lastLedBlink = currentTime;

            ledState = !ledState;

            digitalWrite(
                CONFIG_LED_PIN,
                ledState ? HIGH : LOW);
        }
    }

    // =====================================================
    // STOP BLE
    // =====================================================

    void stop()
    {
        if (!bleStarted)
        {
            return;
        }

        Serial.println("[BLE] Stopping BLE...");

        NimBLEDevice::stopAdvertising();

        delay(100);

        NimBLEDevice::deinit(true);

        pServer = nullptr;
        pRxCharacteristic = nullptr;
        pTxCharacteristic = nullptr;

        deviceConnected = false;
        bleStarted = false;

        newDataAvailable = false;
        receivedData = "";

        digitalWrite(CONFIG_LED_PIN, LOW);
        ledState = false;

        Serial.println("[BLE] BLE stopped");
    }

    // =========================================================
    // CONNECTION STATUS
    // =========================================================

    bool isConnected()
    {
        return deviceConnected;
    }

    // =========================================================
    // NEW DATA CHECK
    // =========================================================

    bool hasNewData()
    {
        return newDataAvailable;
    }

    // =========================================================
    // GET DATA
    // =========================================================

    String getData()
    {
        return receivedData;
    }

    // =========================================================
    // CLEAR DATA
    // =========================================================

    void clearData()
    {
        newDataAvailable = false;
        receivedData = "";
        rxBuffer = "";
    }

    // =========================================================
    // SEND MESSAGE TO BLE DEVICE
    // =========================================================

    void sendMessage(const String &message)
    {
        if (!bleStarted)
        {
            Serial.println(
                "[BLE] Cannot send message - BLE not started");

            return;
        }

        if (!deviceConnected)
        {
            Serial.println(
                "[BLE] Cannot send message - device not connected");

            return;
        }

        if (pTxCharacteristic == nullptr)
        {
            Serial.println(
                "[BLE] TX characteristic not available");

            return;
        }

        pTxCharacteristic->setValue(
            message.c_str());

        pTxCharacteristic->notify();

        Serial.print("[BLE] TX: ");
        Serial.println(message);
    }

} // namespace BLEConfig