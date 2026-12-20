"""
send_bluetooth.py (Arduino Drivers/Bluetooth version)  -  BLUETOOTH ECHO TEST
=============================================================================

The very first Bluetooth experiment, kept for testing. It pairs with
Bluetooth.ino (in this same folder), which simply repeats ("echoes") back
whatever it receives. If you type "hello" and see "ESP32 received: hello", the
Bluetooth link between the computer and the ESP32 works.

The improved version that can also drive the truck lives in
Dump_Truck/send_bluetooth.py.

How to use:
  1. Upload Bluetooth.ino to an ESP32.
  2. Pair the computer with the Bluetooth device "ESP32_BT".
  3. Find its COM port (Device Manager > Ports, or just run this with any port
     name - if it fails, it lists the ports that exist).
  4. python send_bluetooth.py --port COM11
  5. Type messages and press Enter. Type /quit to exit.

Needs the "pyserial" library (pip install pyserial).
"""

import argparse                          # reads the --port style options
import sys                               # print errors and exit codes
import time                              # pauses

import serial                            # pyserial: read/write the Bluetooth COM port
from serial import SerialException       # error raised when a port can't be opened
from serial.tools import list_ports      # lists available COM ports


def parse_args() -> argparse.Namespace:
	"""Describe the command-line options this tool accepts and read them."""
	parser = argparse.ArgumentParser(
		description="Send newline-delimited messages to an ESP32 over Bluetooth serial."
	)
	parser.add_argument("--port", required=True, help="COM port, for example COM11")
	parser.add_argument("--baud", type=int, default=115200, help="Baud rate")
	parser.add_argument("--timeout", type=float, default=1.0, help="Read timeout in seconds")
	# Accepted but not currently used (messages are typed interactively instead).
	parser.add_argument(
		"--message",
		default="LED_ON",
		help="One message to send. Newline is added automatically.",
	)
	return parser.parse_args()


def print_available_ports() -> None:
	"""List every COM port on this computer (shown when the chosen port fails)."""
	ports = list(list_ports.comports())
	if not ports:
		print("No serial ports detected.")
		return

	print("Available serial ports:")
	for p in ports:
		print(f"  {p.device}: {p.description}")


def main() -> int:
	"""Open the port, then send typed lines and print the echoes. Returns 0 or 1."""
	args = parse_args()

	try:
		# "with" opens the port and guarantees it is closed again at the end.
		with serial.Serial(args.port, args.baud, timeout=args.timeout) as ser:
			time.sleep(2)  # Give the Bluetooth link time to settle after opening.
			print("Connected. Type messages and press Enter. Type /quit to exit.")
			while True:
				# Wait for the user to type a line (Ctrl+C or Ctrl+Z also quit).
				try:
					message = input("> ").strip()
				except (EOFError, KeyboardInterrupt):
					print()
					break

				# Ignore empty lines; stop on /quit.
				if not message:
					continue
				if message == "/quit":
					break

				# Send the text plus a newline (the ESP32 reads up to the newline)...
				ser.write((message + "\n").encode("utf-8"))
				# ...then wait for the echoed reply and print it.
				response = ser.readline().decode("utf-8", errors="replace").strip()
				if response:
					print("ESP32 received:", response)
				else:
					print("No response received before timeout.")
		return 0
	except SerialException as error:
		# The port couldn't be opened: explain and list the ports that exist.
		print(f"Could not open {args.port}: {error}", file=sys.stderr)
		print_available_ports()
		return 1


# Run main() when started directly and pass its result back as the exit code.
if __name__ == "__main__":
	raise SystemExit(main())
