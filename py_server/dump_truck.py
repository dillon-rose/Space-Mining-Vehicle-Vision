'''
dump_truck.py  -  A SMALL "REMOTE CONTROL" FOR THE DUMP TRUCK
=============================================================

The dump truck has an ESP32 microcontroller (a tiny computer) with Bluetooth.
After you pair the truck ("ESP32_BT") with a Windows computer, Windows creates
a "virtual serial port" (named something like COM4). Anything a program writes
to that COM port is sent over Bluetooth to the truck, and anything the truck
sends back can be read from the same port - just like an old-fashioned cable.

This file wraps that connection in a class called DumpTruck so other scripts
(receive.py) can simply do:
    truck = DumpTruck(port="COM4")
    truck.send_message("a", expect_response=False)   # turn left
    distance = truck.send_message("t")               # ask for distance (mm)

The single-letter commands the truck understands are listed in
Dump_Truck/Dump_Truck.ino and in the README.

This file needs the "pyserial" library (pip install pyserial).
'''

import time                               # used to wait while the connection settles
import sys                                # used to print errors to the error stream
import serial                             # pyserial: read/write serial (COM) ports
from serial import SerialException        # the error pyserial raises if a port can't be opened
from serial.tools import list_ports       # lists every COM port on this computer


class DumpTruck:
    '''
    This DumpTruck class is used to send commands to drive the dump truck.
    '''

    def __init__(self, port: str = "COM11", baud: int = 115200, timeout: float = 1.0):
        '''
        Open the Bluetooth serial connection.

        port    - the COM port Windows gave the paired truck (e.g. "COM4").
        baud    - the communication speed in bits per second. For Bluetooth
                  virtual ports the value doesn't really matter, but it must be
                  a valid number; 115200 matches the ESP32 code.
        timeout - how many seconds to wait for a reply before giving up.
        '''
        # Start with "no connection" so send_message can detect a failure later.
        self.ser = None
        try:
            # Try to open the port.
            self.ser = serial.Serial(port, baud, timeout=timeout)
            time.sleep(2)  # Give the Bluetooth link 2 seconds to settle after opening.
            print(f"Connected to {port} at {baud} baud rate")
        except SerialException as error:
            # The port is wrong, busy, or the truck is off/out of range.
            # Explain the problem and list the ports that DO exist to help.
            print(f"Could not open {port}: {error}", file=sys.stderr)
            DumpTruck.print_available_ports()

    def print_available_ports() -> None:
        '''
        Print every serial/COM port on this computer with a description.
        A paired Bluetooth device usually shows up as
        "Standard Serial over Bluetooth link (COMx)". Windows creates two of
        these per device; the "outgoing" one is the one to use.
        (Called as DumpTruck.print_available_ports(), without an object.)
        '''
        ports = list(list_ports.comports())
        if not ports:
            print("No serial ports detected.")
            return

        print("Available serial ports:")
        for p in ports:
            print(f"  {p.device}: {p.description}")

    def send_message(self, message: str, expect_response: bool = True) -> str:
        '''
        Send one command to the truck and (optionally) wait for its reply.

        message         - the command text, e.g. "a", "d", "w", "s" or "t".
        expect_response - True: wait for one line of reply and return it.
                          False: send and return immediately (used for
                          steering, where speed matters and no reply is sent).
        Returns the reply as text, or None if there was no reply/connection.
        '''
        # Refuse to send if the port never opened or was closed.
        if self.ser is None or not self.ser.is_open:
            print("Tried to send message to closed serial port", file=sys.stderr)
            return None

        # Every command ends with a newline ("\n") - that's how the truck knows
        # the command is complete. Text must be converted ("encoded") into
        # bytes before it can be sent.
        self.ser.write((message + "\n").encode("utf-8"))

        if not expect_response:
            return None

        # Read one line of reply (waits up to "timeout" seconds), turn the bytes
        # back into text and strip spaces/newlines from the ends.
        response = self.ser.readline().decode("utf-8", errors="replace").strip()
        if response == "t":
            # Leftover from an earlier "echo" version of the truck firmware,
            # which repeated every command back before answering. If the first
            # line is just our own "t" echoed back, read the next line, which
            # is the real answer.
            print("ESP32 received: t")
            response = self.ser.readline().decode("utf-8", errors="replace").strip()

        if response:
            return response
        else:
            # Nothing arrived in time (for "t" this means the distance sensor
            # had no fresh reading ready).
            print("No response received before timeout.", file=sys.stderr)
            return None
