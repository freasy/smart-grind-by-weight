#!/usr/bin/env python3
"""Flashes the motor test jig over USB DFU. `pio run -t upload` calls it (platformio.ini).

A jig that already runs this firmware is sent the `dfu` console command first, so no
button has to be pressed. Otherwise the board must be in its ROM bootloader:
hold BOOT0, tap NRST, release BOOT0.

Usage: flash.py <path to dfu-util> <firmware.bin>
"""
import subprocess
import sys
import time

import serial
from serial.tools import list_ports

JIG_USB_ID = (0x0483, 0x5740)  # the firmware's serial port
BOOTLOADER_USB_ID = "0483:df11"
FLASH_ADDRESS = "0x08000000"
WAIT_SECONDS = 8


def jig_port():
    for port in list_ports.comports():
        if (port.vid, port.pid) == JIG_USB_ID:
            return port.device
    return None


def in_bootloader(dfu_util):
    listing = subprocess.run([dfu_util, "-l"], capture_output=True, text=True, check=False)
    return BOOTLOADER_USB_ID in listing.stdout


def wait_for(condition):
    deadline = time.monotonic() + WAIT_SECONDS
    while time.monotonic() < deadline:
        if condition():
            return True
        time.sleep(0.2)
    return False


def request_bootloader(port):
    print(f"Jig firmware found on {port}: sending `dfu`")
    try:
        with serial.Serial(port, 115200, timeout=1) as console:
            console.write(b"\rdfu\r")  # the first \r ends whatever was typed before
            console.flush()
            time.sleep(0.5)
    except (serial.SerialException, OSError):
        pass  # the port disappears when the board resets


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    dfu_util, firmware = sys.argv[1], sys.argv[2]

    if not in_bootloader(dfu_util):
        port = jig_port()
        if port:
            request_bootloader(port)
            wait_for(lambda: in_bootloader(dfu_util))
    if not in_bootloader(dfu_util):
        print(f"No board in bootloader mode ({BOOTLOADER_USB_ID}).")
        print("Hold BOOT0, tap NRST, release BOOT0, then start the upload again.")
        return 1

    download = subprocess.run(
        [dfu_util, "-d", BOOTLOADER_USB_ID, "-a", "0", "-s", f"{FLASH_ADDRESS}:leave", "-D", firmware],
        capture_output=True, text=True, check=False)
    # On "leave" the ST bootloader restarts the MCU without answering dfu-util's last
    # status request, so dfu-util reports an error after a complete download.
    if "File downloaded successfully" not in download.stdout:
        print(download.stdout)
        print(download.stderr)
        print("Flashing failed.")
        return 1
    print("Firmware written, board restarted.")

    if not wait_for(lambda: jig_port() is not None):
        print("The board did not come back as a serial port: the new firmware does not start.")
        return 1
    print(f"Jig console: {jig_port()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
