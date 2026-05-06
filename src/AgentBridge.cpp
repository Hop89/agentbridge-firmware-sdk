#include "AgentBridge.h"

AgentBridge::AgentBridge() : _serial(nullptr) {}

void AgentBridge::begin(const AgentBridgeDeviceInfo& info, Stream& serial) {
    _info   = info;
    _serial = &serial;
}

void AgentBridge::capability(
    const char*        name,
    const char*        description,
    const char*        permission_level,
    AgentBridgeHandler handler
) {
    _capabilities.push_back({name, description, permission_level, true, handler});
}

void AgentBridge::unavailable(
    const char* name,
    const char* description,
    const char* permission_level
) {
    _capabilities.push_back({name, description, permission_level, false, nullptr});
}

void AgentBridge::meta(const char* key, const char* value) {
    _meta.push_back({key, value});
}

bool AgentBridge::loop() {
    if (!_serial || !_serial->available()) return false;

    char c = static_cast<char>(_serial->read());
    if (c == '\n') {
        String line = _lineBuffer;
        _lineBuffer = "";
        return handle(line);
    }
    if (c != '\r') {
        _lineBuffer += c;
    }
    return false;
}

bool AgentBridge::handle(const String& line) {
    String trimmed = line;
    trimmed.trim();
    if (!trimmed.startsWith("{")) return false;

    JsonDocument request;
    if (deserializeJson(request, trimmed) != DeserializationError::Ok) return false;

    const char* type = request["type"] | "";

    if (strcmp(type, "hello") == 0) {
        _handleHello();
        return true;
    }
    if (strcmp(type, "list_capabilities") == 0) {
        _handleListCapabilities();
        return true;
    }
    if (strcmp(type, "execute") == 0) {
        _handleExecute(request);
        return true;
    }

    JsonDocument errDoc;
    JsonObject out = errDoc.to<JsonObject>();
    _sendResult(
        request["request_id"] | "", nullptr, false, out,
        "unsupported_message", "Message type is not supported."
    );
    return true;
}

void AgentBridge::_sendJson(JsonDocument& doc) {
    serializeJson(doc, *_serial);
    _serial->println();
}

void AgentBridge::_sendResult(
    const char* requestId,
    const char* capName,
    bool        success,
    JsonObject  output,
    const char* errorCode,
    const char* errorMessage
) {
    JsonDocument doc;
    doc["type"]       = "result";
    doc["request_id"] = requestId ? requestId : "";
    doc["success"]    = success;
    if (capName) doc["capability"] = capName;
    if (!output.isNull()) doc["output"].set(output);
    if (!success && errorCode) {
        JsonObject err  = doc["error"].to<JsonObject>();
        err["code"]    = errorCode;
        err["message"] = errorMessage ? errorMessage : errorCode;
    }
    _sendJson(doc);
}

void AgentBridge::_handleHello() {
    JsonDocument doc;
    doc["type"]        = "hello_result";
    doc["device_id"]   = _info.device_id;
    doc["device_type"] = _info.device_type;
    doc["label"]       = _info.label;
    doc["transport"]   = "agentbridge_serial";

    JsonObject metadata                    = doc["metadata"].to<JsonObject>();
    metadata["firmware"]                   = _info.firmware;
    metadata["firmware_version"]           = _info.firmware_version;
    metadata["agentbridge_protocol"]       = AGENTBRIDGE_PROTOCOL_VERSION;
    metadata["hardware_model"]             = _info.hardware_model;
    for (const auto& kv : _meta) {
        metadata[kv.first] = kv.second;
    }

    _sendJson(doc);
}

void AgentBridge::_handleListCapabilities() {
    JsonDocument doc;
    doc["type"] = "capabilities";
    JsonArray caps = doc["capabilities"].to<JsonArray>();

    for (const auto& cap : _capabilities) {
        JsonObject item             = caps.add<JsonObject>();
        item["name"]               = cap.name;
        item["description"]        = cap.description;
        item["permission_level"]   = cap.permission_level;
        item["availability"]       = cap.available ? "available" : "unavailable";
        item["input_schema"]["type"]  = "object";
        item["output_schema"]["type"] = "object";
    }

    _sendJson(doc);
}

void AgentBridge::_handleExecute(JsonDocument& request) {
    const char* requestId = request["request_id"] | "";
    const char* capName   = request["capability"]  | "";

    JsonObjectConst input = request["input"].is<JsonObject>()
        ? request["input"].as<JsonObjectConst>()
        : JsonObjectConst();

    JsonDocument outputDoc;
    JsonObject   output = outputDoc.to<JsonObject>();

    const AgentBridgeCapability* cap = _findCapability(capName);

    if (!cap) {
        _sendResult(requestId, capName, false, output,
                    "unsupported_capability", "Capability is not registered on this device.");
        return;
    }

    if (!cap->available || !cap->handler) {
        _sendResult(requestId, capName, false, output,
                    "capability_not_implemented",
                    "Capability is listed for policy visibility but has no implementation.");
        return;
    }

    bool ok = false;
    ok = cap->handler(input, output);
    _sendResult(
        requestId, capName, ok, output,
        ok ? nullptr : "execution_failed",
        ok ? nullptr : "Capability handler returned false."
    );
}

const AgentBridgeCapability* AgentBridge::_findCapability(const char* name) const {
    for (const auto& cap : _capabilities) {
        if (strcmp(cap.name, name) == 0) return &cap;
    }
    return nullptr;
}
