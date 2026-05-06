# AgentBridge Firmware SDK

Make any microcontroller discoverable and controllable by AI agents.

AgentBridge defines a simple three-message protocol over serial. This SDK implements
that protocol for Arduino-compatible devices (C++) and MicroPython/CircuitPython boards.
Once your device speaks the protocol, the AgentBridge host runtime can discover it,
enumerate its capabilities, and route agent tool calls to it automatically.

## What you write

```cpp
// Arduino / ESP32 / RP2040 (C++)
#include <AgentBridge.h>

AgentBridge ab;

void setup() {
    Serial.begin(115200);

    ab.begin({
        .device_id        = "mydevice.001",
        .device_type      = "mydevice",
        .label            = "My Device",
        .firmware         = "my-firmware",
        .firmware_version = "1.0.0",
        .hardware_model   = "ESP32",
    });

    ab.capability("device.ping", "Liveness check.", "safe",
        [](JsonObjectConst, JsonObject out) {
            out["pong"]      = true;
            out["uptime_ms"] = millis();
            return true;
        });

    ab.capability("led.set", "Set the built-in LED.", "safe",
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
```

```python
# MicroPython / CircuitPython
from agentbridge import AgentBridge
from machine import Pin

led = Pin(25, Pin.OUT)

ab = AgentBridge(
    device_id="pico.001", device_type="rp2040",
    label="My Pico", firmware="micropython", firmware_version="1.0.0"
)

@ab.capability("device.ping", "Liveness check.", "safe")
def ping(input):
    return {"pong": True}

@ab.capability("led.set", "Set the LED.", "safe")
def led_set(input):
    led.value(1 if input.get("on") else 0)
    return {"state": "on" if input.get("on") else "off"}

ab.run()
```

That's it. The SDK handles the protocol framing, JSON parsing, and response
formatting. You register capabilities and write handlers.

## Installation

**PlatformIO** — add to `lib_deps` in `platformio.ini`:
```ini
lib_deps =
    https://github.com/Hop89/agentbridge-firmware-sdk
    bblanchon/ArduinoJson@^7.0.0
```

**Arduino IDE** — download the ZIP and install via *Sketch → Include Library → Add .ZIP Library*.

**MicroPython** — copy `micropython/agentbridge.py` to your device alongside `main.py`:
```bash
mpremote cp micropython/agentbridge.py :agentbridge.py
```

## API Reference

### C++ (`AgentBridge`)

```cpp
void begin(AgentBridgeDeviceInfo info, Stream& serial = Serial)
```
Initialise the agent with device identity. Call once in `setup()`.

```cpp
void capability(name, description, permission_level, handler)
```
Register an executable capability. `handler` signature: `bool(JsonObjectConst input, JsonObject output)`.
Return `true` on success, `false` on failure.

```cpp
void unavailable(name, description, permission_level)
```
Register a capability that is advertised for planning/policy but returns
`capability_not_implemented` when executed.

```cpp
void meta(key, value)
```
Add an extra string field to the `hello_result` metadata object.

```cpp
bool loop()
```
Call from Arduino `loop()`. Reads one character at a time, dispatches when a newline arrives.

```cpp
bool handle(const String& line)
```
Process a pre-assembled JSON line directly (useful for bridging or testing).

### Python (`AgentBridge`)

Same surface area. `capability(name, description, permission_level)` is a decorator.
`run()` is a blocking loop. Pass `uart=machine.UART(...)` to use hardware UART instead of `sys.stdin/stdout`.

## Permission Levels

| Level | Use for |
|---|---|
| `safe` | Read-only, no side effects outside the device (sensors, display text, LED) |
| `restricted` | Passive scans, local network ops, file reads, configuration |
| `dangerous` | Active transmit, HID injection, destructive operations |

The AgentBridge host runtime gates execution against the operator's chosen trust level.
Capabilities above the trust level are blocked before they reach your handler.

## Protocol

The full protocol specification is in [`protocol/SPEC.md`](protocol/SPEC.md).

Three message types, JSON over serial, newline-delimited:

| Host sends | Device responds |
|---|---|
| `{"type":"hello"}` | `hello_result` with device identity |
| `{"type":"list_capabilities"}` | `capabilities` array |
| `{"type":"execute","capability":"...","input":{}}` | `result` with success/output/error |

## Examples

- [`examples/arduino_minimal/`](examples/arduino_minimal/) — LED control on any Arduino/ESP32/RP2040
- [`examples/micropython_pico/`](examples/micropython_pico/) — LED control on Raspberry Pi Pico

## Repository layout

```
src/
  AgentBridge.h       C++ header
  AgentBridge.cpp     C++ implementation
micropython/
  agentbridge.py      MicroPython / CircuitPython module
protocol/
  SPEC.md             Formal protocol specification
examples/
  arduino_minimal/    Minimal Arduino example with PlatformIO config
  micropython_pico/   MicroPython example for Raspberry Pi Pico
library.json          PlatformIO library manifest
library.properties    Arduino IDE library manifest
```

## Related

- [AgentBridge](https://github.com/Hop89/AgentBridge) — host runtime, GUI, and agent integrations
- [agentbridge-devices](https://github.com/Hop89/agentbridge-devices) — official device adapters
