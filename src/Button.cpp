#include "Button.h"

// =========================================================
// CONFIG BUTTON SETTINGS
// =========================================================

#define CONFIG_BUTTON_PIN 34

// Strictly MORE than 5 seconds
#define LONG_PRESS_TIME 5000UL

namespace Button
{
    // -----------------------------------------------------
    // Interrupt flags
    // -----------------------------------------------------

    volatile bool buttonChanged = false;

    // -----------------------------------------------------
    // Button state
    // -----------------------------------------------------

    bool buttonState = false;

    unsigned long pressStartTime = 0;

    bool longPressDetected = false;
    bool longPressHandled = false;

    // -----------------------------------------------------
    // Interrupt
    // -----------------------------------------------------

    void IRAM_ATTR buttonISR()
    {
        buttonChanged = true;
    }

    // -----------------------------------------------------
    // Initialize
    // -----------------------------------------------------

    void begin()
    {
        pinMode(CONFIG_BUTTON_PIN, INPUT);

        attachInterrupt(
            digitalPinToInterrupt(CONFIG_BUTTON_PIN),
            buttonISR,
            CHANGE
        );

        Serial.println("[BUTTON] Config button initialized");
        Serial.println("[BUTTON] GPIO: 34");
        Serial.println("[BUTTON] Long press: > 5 seconds");
    }

    // -----------------------------------------------------
    // Update button
    // -----------------------------------------------------

    void update()
    {
        // -------------------------------------------------
        // Check interrupt
        // -------------------------------------------------

        if (buttonChanged)
        {
            noInterrupts();
            buttonChanged = false;
            interrupts();

            bool currentState = digitalRead(CONFIG_BUTTON_PIN);

            // ---------------------------------------------
            // Button pressed
            // ---------------------------------------------

            if (currentState == HIGH && !buttonState)
            {
                buttonState = true;

                pressStartTime = millis();

                longPressHandled = false;

                Serial.println("[BUTTON] Pressed");
            }

            // ---------------------------------------------
            // Button released
            // ---------------------------------------------

            else if (currentState == LOW && buttonState)
            {
                unsigned long pressDuration =
                    millis() - pressStartTime;

                buttonState = false;

                Serial.print("[BUTTON] Released after ");
                Serial.print(pressDuration);
                Serial.println(" ms");

                if (pressDuration <= LONG_PRESS_TIME)
                {
                    Serial.println("[BUTTON] Short press");
                }
            }
        }

        // -------------------------------------------------
        // Check long press
        // -------------------------------------------------

        if (buttonState && !longPressHandled)
        {
            unsigned long elapsedTime =
                millis() - pressStartTime;

            // STRICTLY MORE THAN 5 SECONDS
            if (elapsedTime > LONG_PRESS_TIME)
            {
                longPressDetected = true;

                longPressHandled = true;

                Serial.println();
                Serial.println("[BUTTON] =========================");
                Serial.println("[BUTTON] LONG PRESS DETECTED");
                Serial.println("[BUTTON] Held MORE than 5 seconds");
                Serial.println("[BUTTON] =========================");
                Serial.println();
            }
        }
    }

    // -----------------------------------------------------
    // Long press event
    // -----------------------------------------------------

    bool isLongPressDetected()
    {
        if (longPressDetected)
        {
            longPressDetected = false;
            return true;
        }

        return false;
    }

    // -----------------------------------------------------
    // Current button state
    // -----------------------------------------------------

    bool isCurrentlyPressed()
    {
        return buttonState;
    }
}