"""
send_bluetooth.py (Dump_Truck version)  -  MANUAL REMOTE CONTROL & TEST TOOL
============================================================================

A stand-alone tool for driving and testing the dump truck by hand from a
computer, without any camera or AI. Useful for checking that the Bluetooth
link, the motors and the distance sensor all work before running the full
system.

It has three modes:

  1. Type mode (default)
       python send_bluetooth.py --port COM4
     Type a command (e.g. w, a, s, d, t) and press Enter. The truck's reply,
     if any, is printed. Type /quit to exit.

  2. Drive mode (like a video game)
       python send_bluetooth.py --port COM4 --drive
     HOLD w / a / s / d to drive forward / turn left / reverse / turn right,
     hold t to read the distance sensor. Press Esc to quit.
     Commands are re-sent over and over while a key is held; the truck stops
     automatically 0.2 s after the last command arrives.

  3. Stress test
       python send_bluetooth.py --port COM4 --stress-test
     Fires 100 "forward" commands then 100 "reverse" commands as fast as
     ~45 per second, to check the link keeps up. MAKE SURE THE TRUCK HAS ROOM!

Needs the "pyserial" and "keyboard" libraries (pip install pyserial keyboard).
The COM port is the one Windows created when you paired with "ESP32_BT".
"""

import argparse                          # reads the --port / --drive style options
import sys                               # print errors and exit codes
import time                              # pauses

import keyboard                          # checks whether a keyboard key is currently held down
import serial                            # pyserial: read/write the Bluetooth COM port
from serial import SerialException       # error raised when a port can't be opened
from serial.tools import list_ports      # lists available COM ports

# Keys checked in drive mode: w/a/s/d = drive, t = distance reading.
DRIVE_KEYS = ("w", "a", "s", "d", "t")
# Pause between sends in drive mode: 1/30 of a second (about 30 sends per
# second). (An older comment said 45 Hz; the value actually used is 30 Hz.)
DRIVE_INTERVAL = 1.0 / 30


def parse_args() -> argparse.Namespace:
	"""Describe the command-line options this tool accepts and read them."""
	parser = argparse.ArgumentParser(
		description="Send newline-delimited messages to an ESP32 over Bluetooth serial."
	)
	parser.add_argument("--port", required=True, help="COM port, for example COM11")
	parser.add_argument("--baud", type=int, default=115200, help="Baud rate")
	parser.add_argument("--timeout", type=float, default=0.25, help="Read timeout in seconds")
	parser.add_argument("--message", default="MESSAGE", help="One message to send. Newline is added automatically.")  # (accepted but not currently used)
	parser.add_argument("--stress-test", action="store_true", help="Run stress test: send 100 'w's then 100 's's in quick succession.")
	parser.add_argument("--drive", action="store_true", help="Drive mode: hold w/a/s/d/t to send commands at 30 Hz. Press Esc to quit.")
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
	"""Open the port, run the chosen mode, and return 0 (success) or 1 (error)."""
	args = parse_args()

	try:
		# "with" opens the port and guarantees it is closed again at the end.
		with serial.Serial(args.port, args.baud, timeout=args.timeout) as ser:
			time.sleep(2)  # Give the Bluetooth link time to settle after opening.

			# ---------------- Mode 2: drive mode -----------------------------
			if args.drive:
				print("Drive mode active. Hold w/a/s/d/t to send commands. Press Esc to quit.")
				try:
					# Keep going until Esc is pressed.
					while not keyboard.is_pressed("esc"):
						sent = False
						# Check each drive key in order; send the first one held.
						for key in DRIVE_KEYS:
							if keyboard.is_pressed(key):
								ser.write((key + "\n").encode("utf-8"))
								# Read and show whatever the truck replied.
								# (The current truck firmware only replies to
								# "t", so for w/a/s/d this waits the full
								# 0.25 s timeout and prints an empty reply ''.
								# That wait means a held key is really re-sent
								# only ~3-4 times per second, so the truck may
								# move in short bursts - its 0.2 s auto-brake
								# can kick in between sends.)
								if key == "t":
									r1 = ser.readline().decode("utf-8", errors="replace").strip()
									r2 = ser.readline().decode("utf-8", errors="replace").strip()
									print(f"ESP32: {r1!r}  {r2!r}")
								else:
									r1 = ser.readline().decode("utf-8", errors="replace").strip()
									print(f"ESP32: {r1!r}")
								sent = True
								break  # only one key per interval
						# Wait a moment before checking the keys again.
						# (Both branches currently wait the same amount.)
						if not sent:
							time.sleep(DRIVE_INTERVAL)
						else:
							time.sleep(DRIVE_INTERVAL)
				except KeyboardInterrupt:
					# Ctrl+C also exits cleanly.
					pass
				print("Drive mode exited.")
				return 0

			# ---------------- Mode 3: stress test ----------------------------
			if args.stress_test:
				interval = 1.0 / 45  # about 45 commands per second
				print("Sending 100 w's")
				for _ in range(100):
					ser.write(b"w\n")
					time.sleep(interval)
				print("Sending 100 s's")
				for _ in range(100):
					ser.write(b"s\n")
					time.sleep(interval)
				print("Stress test complete.")
				return 0

			# ---------------- Mode 1: type mode (default) --------------------
			print("Connected. Type messages and press Enter. Type /quit to exit.")
			while True:
				# Wait for the user to type a line.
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

				# Send the command (with the newline the truck expects)...
				ser.write((message + "\n").encode("utf-8"))
				# ...and print the reply, if one arrives before the timeout.
				response = ser.readline().decode("utf-8", errors="replace").strip()
				if response == "t":
					# Older firmware echoed the command first; skip the echo.
					print("ESP32 received: t")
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


# Run main() when started directly, and pass its 0/1 result back to the
# operating system as the program's exit code.
if __name__ == "__main__":
	raise SystemExit(main())
