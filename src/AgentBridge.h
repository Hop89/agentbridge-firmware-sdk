#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <functional>
#include <vector>

#define AGENTBRIDGE_PROTOCOL_VERSION "1.0"

using AgentBridgeHandler = std::function<bool(JsonObjectConst input, JsonObject output)>;

struct AgentBridgeDeviceInfo {
    const char* device_id        = "";
    const char* device_type      = "";
    const char* label            = "";
    const char* firmware         = "";
    const char* firmware_version = "";
    const char* hardware_model   = "";
};

struct AgentBridgeCapability {
    const char*          name;
    const char*          description;
    const char*          permission_level;
    const char*          availability;       // "available", "unavailable", "addon_required", …
    AgentBridgeHandler   handler;
    const char*          error_detail_key;   // optional: included in error.details on unavailable execute
    const char*          error_detail_value;
};

class AgentBridge {
public:
    AgentBridge();

    // Call once in setup(). serial defaults to the hardware Serial port.
    void begin(const AgentBridgeDeviceInfo& info, Stream& serial = Serial);

    // Register an executable capability.
    // permission_level: "safe" | "restricted" | "dangerous"
    void capability(
        const char*        name,
        const char*        description,
        const char*        permission_level,
        AgentBridgeHandler handler
    );

    // Register a capability that is advertised for planning/policy but not yet
    // implemented, or that requires hardware not currently attached.
    // availability_reason is emitted verbatim in list_capabilities and used as
    // error.code when executed. Pass error_detail_key/value to attach a single
    // key/value pair to error.details (e.g. "addon", "cc1101").
    void unavailable(
        const char* name,
        const char* description,
        const char* permission_level,
        const char* availability_reason  = "unavailable",
        const char* error_detail_key     = nullptr,
        const char* error_detail_value   = nullptr
    );

    // Add an extra key/value pair to the hello_result metadata object.
    void meta(const char* key, const char* value);

    // Call from Arduino loop(). Reads one character at a time, dispatches when a
    // newline is received. Returns true if a complete protocol line was handled.
    bool loop();

    // Process a pre-assembled JSON line directly (useful for testing or UART bridging).
    bool handle(const String& line);

private:
    Stream*                                          _serial;
    AgentBridgeDeviceInfo                            _info;
    std::vector<AgentBridgeCapability>               _capabilities;
    std::vector<std::pair<const char*, const char*>> _meta;
    String                                           _lineBuffer;

    void _sendJson(JsonDocument& doc);
    void _sendResult(
        const char* requestId,
        const char* capability,
        bool        success,
        JsonObject  output,
        const char* errorCode    = nullptr,
        const char* errorMessage = nullptr
    );
    void _handleHello();
    void _handleListCapabilities();
    void _handleExecute(JsonDocument& request);
    const AgentBridgeCapability* _findCapability(const char* name) const;
};
