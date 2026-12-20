'''
collect.py  -  TAKES THE PHOTOS USED TO TEACH THE AI
====================================================

Before an AI model can recognise an excavator, it has to be shown hundreds of
example photos in which a person has drawn boxes around the excavator. This
script gathers those raw photos.

What it does, in plain English
------------------------------
Forever (until you press Ctrl+C):
  1. download one photo from the ESP32 camera mounted on the dump truck,
  2. save it as a temporary .jpg file named  frame_<number>_<time>.jpg
     (<time> is the "Unix timestamp": seconds since 1 Jan 1970, which makes
     every file name unique),
  3. copy it over the network with "scp" (secure copy, part of SSH) to the
     desktop computer that stores the dataset,
  4. delete the temporary copy,
  5. wait a short moment (SLEEP_TIME) and repeat.

While it runs, move the dump truck and excavator around - different angles,
distances, rooms and lighting - so the photos are varied. Varied photos make a
smarter model. The photos then get labelled on Roboflow (see the README section
"The dataset").

Before you run it, change remote_path inside store_frame() to a computer and
folder YOU can reach, or change store_frame() to just keep the files locally.

Usage:
    python collect.py [camera_url] [sleep_seconds]
'''

import sys                               # command-line arguments
import time                              # current time (for file names) and pausing
import cv2                               # OpenCV: decode and save images
import numpy as np                       # number arrays (images)
from urllib.request import urlopen       # download a photo from the camera
import subprocess                        # run another program (scp) from Python
import os                                # file operations (deleting the temporary file)

# Address that returns one photo from the camera (see main.py).
STREAM_URL = "http://10.0.0.193/capture"
# Seconds to wait between photos (0.3 s = roughly 3 photos per second,
# plus however long the download and copy take).
SLEEP_TIME = 0.3

# Folder where each photo is saved briefly before being copied away.
# "." means "the folder you are running the script from".
TEMP_FOLDER = "."


def store_frame(frame, count):
    '''
    This function should store the given frame wherever you want it.
    For us, we have a desktop with a lot of storage, so we are SCPing it to
    that machine, which is located on the LAN (local network) where this
    script runs.
    '''
    # Build a unique file name and save the photo into the temporary folder.
    file_name = f'frame_{count}_{int(time.time())}.jpg'
    file_path = f'{TEMP_FOLDER}/{file_name}'
    cv2.imwrite(file_path, frame)
    print ("Storing", file_name)

    # Where to copy the photo: <user>@<computer IP>:<folder on that computer>.
    # This points at the "unlabeled" folder of the dataset on our desktop.
    # CHANGE THIS for your own setup.
    remote_path = r"Dillon@10.0.0.132:E:\Classes\spaceMining\finalProject\datasets\Custom\unlabeled"

    # Run the command "scp <local file> <remote path>" and capture its output.
    # (SSH keys should be set up so scp doesn't ask for a password every time.)
    result = subprocess.run(["scp", file_path, remote_path], capture_output=True, text=True)
    if result.returncode == 0:
        # A return code of 0 means the program finished without errors.
        print("Transfer successful!")
    else:
        print(f"Failed to transfer. Error: {result.stderr}")

    # Remove the temporary local copy so this computer's disk doesn't fill up.
    try:
        os.remove(file_path)
    except OSError as e:
        print(f"Error deleting Temp file: {e}")


def capture_display(url, sleep_time):
    '''
    The collection loop: download -> store -> wait, forever.
    "count" numbers the photos 1, 2, 3, ... for the file names.
    '''
    count = 1
    while True:
        # Download one JPEG from the camera and decode it into pixels
        # (same steps as get_img() in main.py).
        img_resp = urlopen(url)
        imgnp = np.asarray(bytearray(img_resp.read()), dtype="uint8")
        frame = cv2.imdecode(imgnp, -1)

        store_frame(frame, count)
        count += 1
        # Pause before taking the next photo.
        time.sleep(sleep_time)


def main():
    # Optional arguments: camera address, then seconds between photos.
    url = sys.argv[1] if len(sys.argv) > 1 else STREAM_URL
    # NOTE: int() only accepts whole numbers (e.g. "1" or "2"); a value such as
    # "0.5" will crash. Edit SLEEP_TIME above for fractions of a second.
    sleep_time = int(sys.argv[2]) if len(sys.argv) > 2 else SLEEP_TIME

    capture_display(url, sleep_time)

# Only run main() when this file is started directly.
if __name__ == '__main__':
    main()
