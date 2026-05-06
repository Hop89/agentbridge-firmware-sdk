# AgentBridge Firmware Protocol Specification

**Version:** 1.0  
**Transport:** Newline-delimited JSON over serial (UART)

---

## Overview

AgentBridge uses a three-message request/response protocol over a serial connection.
Every message is a single JSON object terminated by a newline (`\n`). Carriage returns
(`\r`) are ignored. Messages are always host-initiated — the device never sends
unsolicited messages.

The protocol is intentionally minimal so it can run on any microcontroller with a UART
and a JSON library. No framing headers, length prefixes, or binary encoding are used.

---

## Transport

| Parameter | Value |
|---|---|
| Encoding | UTF-8 |
| Framing | Newline-delimited JSON (one object per line) |
| Default baud rate | 115200 |
| Flow control | None required |
| Direction | Host-initiated request / device response |

---

## Session Lifecycle

1. Host opens the serial port and waits for the port to settle (~2 s recommended).
2. Host sends `{"type":"hello"}`.
3. Device responds with `hello_result`.
4. Host sends `{"type":"list_capabilities"}` to discover available actions.
5. Host sends `{"type":"execute", ...}` to run capabilities.
6. Host closes the port when done.

---

## Message Types

### `hello` (host → device)

```json
{"type": "hello"}
```

### `hello_result` (device → host)

```json
{
  "type":        "hello_result",
  "device_id":   "mydevice.001",
  "device_type": "mydevice",
  "label":       "My Device",
  "transport":   "agentbridge_serial",
  "metadata": {
    "firmware":             "my-firmware",
    "firmware_version":     "1.0.0",
    "agentbridge_protocol": "1.0",
    "hardware_model":       "ESP32"
  }
}
```

| Field | Required | Description |
|---|---|---|
| `device_id` | Yes | Globally unique identifier for this device instance |
| `device_type` | Yes | Device family identifier (`esp32`, `cardputer`, `flipper_zero`, …) |
| `label` | Yes | Human-readable name |
| `transport` | Yes | Always `"agentbridge_serial"` for this protocol |
| `metadata.firmware` | Yes | Firmware name |
| `metadata.firmware_version` | Yes | Semantic version string |
| `metadata.agentbridge_protocol` | Yes | Protocol version (`"1.0"`) |
| `metadata.hardware_model` | Recommended | Hardware model string |

---

### `list_capabilities` (host → device)

```json
{"type": "list_capabilities"}
```

### `capabilities` (device → host)

```json
{
  "type": "capabilities",
  "capabilities": [
    {
      "name":             "device.ping",
      "description":      "Return a liveness response.",
      "permission_level": "safe",
      "availability":     "available",
      "input_schema":     {"type": "object"},
      "output_schema":    {"type": "object"}
    }
  ]
}
```

#### Capability descriptor fields

| Field | Required | Description |
|---|---|---|
| `name` | Yes | Dot-namespaced capability identifier, e.g. `wifi.scan` |
| `description` | Yes | One-sentence description of what the capability does |
| `permission_level` | Yes | `"safe"` \| `"restricted"` \| `"dangerous"` |
| `availability` | Recommended | `"available"` \| `"unavailable"`. Omitted values are treated as `available`. |
| `input_schema` | Recommended | JSON Schema object describing accepted input fields |
| `output_schema` | Recommended | JSON Schema object describing output fields |
| `tags` | Optional | Array of string tags for grouping |

#### Permission levels

| Level | Meaning |
|---|---|
| `safe` | Read-only, non-transmitting, no side effects outside the device |
| `restricted` | Passive scans, local network ops, read-only file access, configuration reads |
| `dangerous` | Active radio transmit, deauth, HID injection, destructive operations |

---

### `execute` (host → device)

```json
{
  "type":       "execute",
  "request_id": "abc123",
  "capability": "device.ping",
  "input":      {}
}
```

| Field | Required | Description |
|---|---|---|
| `request_id` | Recommended | Opaque string echoed in the result for correlation |
| `capability` | Yes | Capability name to execute |
| `input` | Optional | Input object; omit or send `{}` for capabilities with no inputs |

### `result` (device → host)

```json
{
  "type":       "result",
  "request_id": "abc123",
  "capability": "device.ping",
  "success":    true,
  "output": {
    "pong":      true,
    "uptime_ms": 12345
  }
}
```

On failure:

```json
{
  "type":       "result",
  "request_id": "abc123",
  "capability": "wifi.scan",
  "success":    false,
  "output":     {},
  "error": {
    "code":    "capability_not_implemented",
    "message": "Capability is listed for policy visibility but has no implementation."
  }
}
```

---

## Standard Error Codes

| Code | Meaning |
|---|---|
| `unsupported_message` | The `type` field is not recognized |
| `unsupported_capability` | The capability name is not registered on this device |
| `capability_not_implemented` | Capability is advertised but the firmware backend is not wired yet |
| `missing_input` | A required input field is absent |
| `invalid_input` | An input field has the wrong type or value |
| `execution_failed` | The capability handler returned false or threw an exception |

---

## Naming Conventions

Capability names use dot-separated namespaces:

```
<group>.<action>
<group>.<subgroup>.<action>
```

Examples: `device.ping`, `wifi.scan`, `wifi.deauth.target`, `files.sd.read`

Standard groups: `device`, `system`, `display`, `led`, `wifi`, `ble`, `rf`, `rfid`,
`nfc`, `ir`, `fm`, `gps`, `lora`, `nrf24`, `files`, `usb`, `audio`, `config`,
`network`, `espnow`, `script`, `clock`, `ibutton`

---

## Versioning

The protocol version is declared in `hello_result.metadata.agentbridge_protocol`.
Hosts should accept any `1.x` response. Breaking changes increment the major version.
Hosts that receive an unknown major version should warn the operator but may still
attempt communication using the `1.0` message set.
