/**
 * AgentBridge minimal Arduino example.
 *
 * Works on any Arduino-compatible board with a hardware Serial port.
 * Exposes device.ping, led.on, led.off, and system.uptime.
 *
 * Wiring: none — uses the built-in LED on pin LED_BUILTIN.
 *
 * Flash, then connect AgentBridge on the same serial port:
 *   agentbridge adapter probe <PORT>
 */

#include <Arduino.h>
#include <AgentBridge.h>

AgentBridge ab;

void setup() {
    Serial.begin(115200);
    pinMode(LED_BUILTIN, OUTPUT);

    ab.begin({
        .device_id        = "arduino.001",
        .device_type      = "arduino",
        .label            = "My Arduino",
        .firmware         = "agentbridge-minimal",
        .firmware_version = "1.0.0",
        .hardware_model   = "Arduino",
    });

    ab.capability("device.ping", "Return a liveness response.", "safe",
        [](JsonObjectConst, JsonObject out) {
            out["pong"]      = true;
            out["uptime_ms"] = millis();
            return true;
        });

    ab.capability("system.uptime", "Return milliseconds since boot.", "safe",
        [](JsonObjectConst, JsonObject out) {
            out["uptime_ms"] = millis();
            return true;
        });

    ab.capability("led.on", "Turn on the built-in LED.", "safe",
        [](JsonObjectConst, JsonObject out) {
            digitalWrite(LED_BUILTIN, HIGH);
            out["state"] = "on";
            return true;
        });

    ab.capability("led.off", "Turn off the built-in LED.", "safe",
        [](JsonObjectConst, JsonObject out) {
            digitalWrite(LED_BUILTIN, LOW);
            out["state"] = "off";
            return true;
        });

    ab.capability("led.set", "Set LED to a given state.", "safe",
        [](JsonObjectConst input, JsonObject out) {
            bool on = input["on"] | false;
            digitalWrite(LED_BUILTIN, on ? HIGH : LOW);
            out["state"] = on ? "on" : "off";
            return true;
        });
}

void loop() {
    ab.loop();
}
