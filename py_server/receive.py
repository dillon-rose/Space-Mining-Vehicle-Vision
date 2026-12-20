'''
receive.py  -  THE "BRAIN + HANDS" OF THE SYSTEM (display and driving)
======================================================================

What this script does, in plain English
---------------------------------------
main.py (the detector) prints one line of JSON text for every photo it
analyses. This script reads those lines, one at a time, and for each one:
  1. downloads a fresh photo from the camera,
  2. draws the detected boxes and their centre points on the photo,
  3. if the excavator's BODY is left or right of centre, sends a one-letter
     steering command to the dump truck over Bluetooth:
         "a" = turn left,  "d" = turn right
     (these are the same keys a gamer uses: W A S D),
  4. about twice a second, sends "t" to ask the truck how far away the
     object in front of it is (its laser distance sensor) and prints the
     answer in millimetres,
  5. shows the annotated photo in a window called "Receiver View".
Press "q" while the window is selected to quit.

Why two scripts?
----------------
This design allows main.py to run on another computer (like a PC with a good
graphics card / GPU) and send its output to this script, which runs on the
laptop that is paired to the dump truck over Bluetooth.

Run (everything on one computer):
    python main.py | python receive.py
The "|" (pipe) feeds everything main.py prints into this script's input.

Run (main.py on another, more powerful computer):
    ssh -R 8080:IP_of_esp32_cam:80 username@host_ip "path/to/venv/.venv/Scripts/python.exe path/to/main/main.py http://localhost:8080/capture" | python receive.py

How that SSH command works:
  * "ssh" logs in to the powerful computer (host_ip) and runs main.py there.
  * main.py's printed output travels back through the SSH connection and is
    piped into receive.py on this laptop.
  * The powerful computer usually cannot reach the camera directly (the camera
    is on the laptop's local network). "-R 8080:IP_of_esp32_cam:80" creates a
    "reverse tunnel": when the remote computer opens its own port 8080
    (http://localhost:8080), the traffic is carried back through SSH to this
    laptop and forwarded to the camera's web server (port 80).
Prerequisites: the remote PC must accept SSH connections. Either set up port
forwarding on its router, or use a VPN tool like Tailscale so no ports need to
be opened to the internet.

Usage:
    python receive.py [camera_url]
'''

# ----------------------------------------------------------------------------
# Imports
# ----------------------------------------------------------------------------
import sys                               # read lines from the pipe (stdin) and command-line arguments
import json                              # turn JSON text back into Python data
import cv2                               # OpenCV: draw on images and show a window
import time                              # the clock, used to send the distance request every 0.5 s
from urllib.request import urlopen       # download a photo from the camera
import numpy as np                       # number arrays (images)
from dump_truck import DumpTruck         # our own helper that talks to the truck over Bluetooth

# ----------------------------------------------------------------------------
# Settings
# ----------------------------------------------------------------------------

# Address that returns one photo from the camera (see main.py for details).
STREAM_URL = "http://10.0.0.193/capture"

# Names of the classes the model was trained on, in the same order as the
# dataset's data.yaml file. categories[1] ("excavator_main_body") is the one
# used for steering.
categories = ["excavator_arm", "excavator_main_body"]

# Colour used to draw each class. OpenCV writes colours as (Blue, Green, Red),
# each 0-255, so (0,255,255) is yellow and (255,0,255) is magenta/pink.
colors = {
    "excavator_arm": (0,255,255),
    "excavator_main_body": (255,0,255)
}

# Short, human-friendly labels written next to each box on screen.
key_to_label = {
    "excavator_arm": "Arm",
    "excavator_main_body": "Body"
}


def get_img(url):
    '''
    Download one JPEG photo from the camera and decode it into pixels.
    (Identical to the function in main.py - see the explanation there.)
    '''
    img_resp = urlopen(url)
    imgnp = np.asarray(bytearray(img_resp.read()), dtype="uint8")
    return cv2.imdecode(imgnp, -1)


def draw_box(img, box, color, label):
    '''
    Draw a rectangle and a text label on the image.

    "box" holds normalized corners [x1, y1, x2, y2] between 0.0 and 1.0, so we
    first multiply by the real image width/height to get pixel positions.
    '''
    # img.shape is (height, width, colour_channels); we only need the first two.
    img_height, img_width = img.shape[:2]

    # Convert 0-1 fractions into pixel coordinates, then into whole numbers
    # (pixels can't be fractional).
    scaled_coords = [box[0] * img_width, box[1] * img_height, box[2] * img_width, box[3] * img_height]
    x1, y1, x2, y2 = [int(val) for val in scaled_coords]
    # Draw the rectangle from the top-left corner to the bottom-right corner.
    cv2.rectangle(img, (x1, y1), (x2, y2), color, thickness=1)

    # Write the label just above the top-left corner of the box.
    cv2.putText(img, label, (x1, y1 - 2), cv2.FONT_HERSHEY_SIMPLEX, 0.4, color)

    return img


def draw_center_mass(img, point, color, label=None):
    '''
    Draw a small dot at the centre of a box, optionally with a word next to it
    (we use the "move_x" word: left / right / center).
    '''
    img_height, img_width = img.shape[:2]
    x, y = point

    # Convert the normalized centre point into pixel coordinates.
    cx = int(x * img_width)
    cy = int(y * img_height)
    # A tiny filled-looking circle (radius 1 pixel, line thickness 2).
    cv2.circle(img, center=(cx, cy), radius=1, color=color, thickness=2)

    # Write the label next to the dot if one was given.
    if label is not None:
        cv2.putText(img, label, (cx, cy - 2), cv2.FONT_HERSHEY_SIMPLEX, 0.4, color)

    return img


def get_json():
    '''
    Read ONE line from standard input (the pipe coming from main.py) and turn
    the JSON text into a Python dictionary.

    readline() waits ("blocks") until a full line arrives, so this script
    naturally runs at the same pace as main.py. If the line is not valid JSON
    (for example, main.py crashed and printed an error), print it and stop.
    '''
    raw_input = sys.stdin.readline()
    try:
        data = json.loads(raw_input)

        return data
    except json.JSONDecodeError:
        print(f"Failed to parse: {raw_input}")
        exit(1)


def valid_payload (payload):
    '''
    Check that a detection contains every field we expect.
    (Helper kept for safety checks; it is not currently called by main().)
    '''
    keys = ["confidence", "bbox", "center_mass", "move_x"]
    for key in keys:
        if key not in payload:
            return False
    return True


def main():
    # Use the camera address from the command line if one was given.
    url = sys.argv[1] if len(sys.argv) > 1 else STREAM_URL

    # Open the Bluetooth connection to the dump truck. When the truck's ESP32
    # is paired with Windows, Windows creates a "virtual COM port" for it.
    # COM4 was the port number on our laptop - yours may differ. Check
    # Device Manager > Ports (COM & LPT), or read the list this prints if the
    # port can't be opened.
    dump = DumpTruck(port="COM4")

    # Remembers when we last asked the truck for a distance reading.
    last_t_time = 0.0

    # Repeat forever, once per line from main.py.
    while True:
        # 1) Wait for the next detection message from main.py.
        data = get_json()
        # 2) Grab a fresh photo to draw on. (This is a second photo, taken a
        #    split second after the one main.py analysed, so boxes can look
        #    very slightly out of place if things are moving quickly.)
        img = get_img (url)

        # 3) Handle each detected class ("excavator_arm", "excavator_main_body").
        for category in data:
            item = data[category]

            # Draw the box with a label such as "Body (conf: 0.91)".
            annotated_img = draw_box(
                img,
                item["bbox"],
                colors[category],
                f"{key_to_label[category]} (conf: {str(item['confidence'])})"
            )
            # Draw the centre dot labelled with left / right / center.
            annotated_img = draw_center_mass(
                annotated_img,
                item["center_mass"],
                colors[category],
                item["move_x"]
            )

            # 4) STEERING: only the main body is used to steer, because it is
            #    a steadier target than the arm, which swings around.
            #    "left"  = excavator is right of centre -> send "d" (turn right)
            #    "right" = excavator is left of centre  -> send "a" (turn left)
            #    "center"= do nothing; the truck stops on its own after 0.2 s.
            #    expect_response=False: don't wait for a reply (keeps it fast).
            if category == categories[1]:
                if item["move_x"] == "left":
                    dump.send_message("d", expect_response=False)
                elif item["move_x"] == "right":
                    dump.send_message("a", expect_response=False)

        # 5) DISTANCE: every 0.5 seconds, ask the truck for a reading from its
        #    time-of-flight laser sensor and print it (in millimetres).
        #    "TOF: None" means the sensor had no fresh reading ready.
        #    The distance is only displayed; it is not used for driving yet.
        current_time = time.time()
        if current_time - last_t_time >= 0.5:
            resp = dump.send_message("t")
            print ("TOF:", resp)
            last_t_time = current_time

        # 6) Show the annotated photo. waitKey(1) lets the window refresh and
        #    checks (for 1 millisecond) whether a key was pressed; "q" quits.
        cv2.imshow("Receiver View", annotated_img)
        if cv2.waitKey(1) == ord('q'):
            break

# Only run main() when this file is started directly.
if __name__ == "__main__":
    main()
