"""
AgentBridge firmware SDK — MicroPython / CircuitPython implementation.

Usage:
    from agentbridge import AgentBridge

    ab = AgentBridge(
        device_id="pico.001",
        device_type="rp2040",
        label="My Pico Device",
        firmware="micropython",
        firmware_version="1.0.0",
    )

    @ab.capability("device.ping", "Return a liveness response.", "safe")
    def ping(input):
        return {"pong": True}

    ab.run()
"""

import sys
import json

PROTOCOL_VERSION = "1.0"


class AgentBridge:
    def __init__(
        self,
        device_id,
        device_type,
        label,
        firmware,
        firmware_version,
        hardware_model="",
        uart=None,
    ):
        self._device_id        = device_id
        self._device_type      = device_type
        self._label            = label
        self._firmware         = firmware
        self._firmware_version = firmware_version
        self._hardware_model   = hardware_model
        self._uart             = uart   # machine.UART instance; None → sys.stdin/stdout
        self._capabilities     = {}     # name → capability dict
        self._meta             = {}     # extra hello metadata

    # ── Registration ──────────────────────────────────────────────────────────

    def capability(self, name, description, permission_level):
        """Decorator: register an executable capability."""
        def decorator(func):
            self._capabilities[name] = {
                "name":             name,
                "description":      description,
                "permission_level": permission_level,
                "available":        True,
                "handler":          func,
            }
            return func
        return decorator

    def unavailable(self, name, description, permission_level):
        """Register a capability listed for policy/planning but not executable."""
        self._capabilities[name] = {
            "name":             name,
            "description":      description,
            "permission_level": permission_level,
            "available":        False,
            "handler":          None,
        }

    def meta(self, key, value):
        """Add extra key/value to the hello_result metadata object."""
        self._meta[key] = value

    # ── Runtime ───────────────────────────────────────────────────────────────

    def run(self):
        """Blocking loop. Reads lines and dispatches protocol messages."""
        while True:
            try:
                line = self._readline()
                if line:
                    self.handle(line)
            except KeyboardInterrupt:
                break
            except Exception:
                pass

    def handle(self, line):
        """Process one JSON line. Returns True if the line was a protocol message."""
        line = line.strip()
        if not line.startswith("{"):
            return False
        try:
            msg = json.loads(line)
        except ValueError:
            return False

        msg_type = msg.get("type", "")
        if msg_type == "hello":
            self._handle_hello()
            return True
        if msg_type == "list_capabilities":
            self._handle_list_capabilities()
            return True
        if msg_type == "execute":
            self._handle_execute(msg)
            return True

        self._send_result(
            msg.get("request_id", ""), None, False, {},
            "unsupported_message", "Message type is not supported.",
        )
        return True

    # ── I/O ───────────────────────────────────────────────────────────────────

    def _readline(self):
        if self._uart:
            raw = self._uart.readline()
            return raw.decode("utf-8", "ignore") if raw else ""
        return sys.stdin.readline()

    def _writeline(self, text):
        if self._uart:
            self._uart.write((text + "\n").encode("utf-8"))
        else:
            sys.stdout.write(text + "\n")
            try:
                sys.stdout.flush()
            except AttributeError:
                pass

    def _send_json(self, obj):
        self._writeline(json.dumps(obj))

    def _send_result(self, request_id, capability, success, output,
                     error_code=None, error_message=None):
        msg = {
            "type":       "result",
            "request_id": request_id or "",
            "success":    success,
        }
        if capability:
            msg["capability"] = capability
        if output:
            msg["output"] = output
        if not success and error_code:
            msg["error"] = {"code": error_code, "message": error_message or error_code}
        self._send_json(msg)

    # ── Protocol handlers ─────────────────────────────────────────────────────

    def _handle_hello(self):
        metadata = {
            "firmware":             self._firmware,
            "firmware_version":     self._firmware_version,
            "agentbridge_protocol": PROTOCOL_VERSION,
            "hardware_model":       self._hardware_model,
        }
        metadata.update(self._meta)
        self._send_json({
            "type":        "hello_result",
            "device_id":   self._device_id,
            "device_type": self._device_type,
            "label":       self._label,
            "transport":   "agentbridge_serial",
            "metadata":    metadata,
        })

    def _handle_list_capabilities(self):
        caps = [
            {
                "name":             cap["name"],
                "description":      cap["description"],
                "permission_level": cap["permission_level"],
                "availability":     "available" if cap["available"] else "unavailable",
                "input_schema":     {"type": "object"},
                "output_schema":    {"type": "object"},
            }
            for cap in self._capabilities.values()
        ]
        self._send_json({"type": "capabilities", "capabilities": caps})

    def _handle_execute(self, msg):
        request_id = msg.get("request_id", "")
        cap_name   = msg.get("capability", "")
        input_data = msg.get("input", {})
        if not isinstance(input_data, dict):
            input_data = {}

        cap = self._capabilities.get(cap_name)
        if not cap:
            self._send_result(request_id, cap_name, False, {},
                              "unsupported_capability",
                              "Capability is not registered on this device.")
            return

        if not cap["available"] or not cap["handler"]:
            self._send_result(request_id, cap_name, False, {},
                              "capability_not_implemented",
                              "Capability is listed for policy visibility but has no implementation.")
            return

        try:
            result = cap["handler"](input_data)
            if isinstance(result, dict):
                self._send_result(request_id, cap_name, True, result)
            else:
                self._send_result(request_id, cap_name, bool(result), {})
        except Exception as exc:
            self._send_result(request_id, cap_name, False, {},
                              "execution_failed", str(exc))
