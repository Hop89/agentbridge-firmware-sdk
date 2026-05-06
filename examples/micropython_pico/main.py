"""
AgentBridge MicroPython example — Raspberry Pi Pico.

Copy agentbridge.py from micropython/ to the Pico alongside this file,
then run or set as main.py.

Flash with:
    mpremote cp ../../micropython/agentbridge.py :agentbridge.py
    mpremote cp main.py :main.py
    mpremote reset
"""

from agentbridge import AgentBridge
from machine import Pin
import time

led = Pin(25, Pin.OUT)  # Built-in LED on Pico (GPIO 25)

ab = AgentBridge(
    device_id        = "pico.001",
    device_type      = "rp2040",
    label            = "Raspberry Pi Pico",
    firmware         = "micropython",
    firmware_version = "1.0.0",
    hardware_model   = "RP2040",
)


@ab.capability("device.ping", "Return a liveness response.", "safe")
def ping(input):
    return {"pong": True, "uptime_ms": time.ticks_ms()}


@ab.capability("system.uptime", "Return milliseconds since boot.", "safe")
def uptime(input):
    return {"uptime_ms": time.ticks_ms()}


@ab.capability("led.on", "Turn on the built-in LED.", "safe")
def led_on(input):
    led.on()
    return {"state": "on"}


@ab.capability("led.off", "Turn off the built-in LED.", "safe")
def led_off(input):
    led.off()
    return {"state": "off"}


@ab.capability("led.set", "Set the built-in LED to a given state.", "safe")
def led_set(input):
    on = input.get("on", False)
    led.value(1 if on else 0)
    return {"state": "on" if on else "off"}


ab.run()
