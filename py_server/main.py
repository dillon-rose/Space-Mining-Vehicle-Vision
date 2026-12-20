'''
main.py  -  THE "EYES" OF THE SYSTEM (the detector)
====================================================

What this script does, in plain English
---------------------------------------
1. It repeatedly asks the camera that sits on the dump truck for a single photo
   (the camera is a tiny Wi-Fi computer called an ESP32 that acts like a mini
   website; visiting "http://<camera address>/capture" returns one JPEG photo).
2. It hands that photo to our trained AI model (a "YOLO" object detector) which
   draws invisible boxes around anything it thinks is part of the toy excavator.
   The model knows two kinds of things ("classes"):
       - excavator_arm        -> the moving arm/bucket of the excavator
       - excavator_main_body  -> the cab + tracks (the body) of the excavator
3. For each class it keeps only the single most confident box.
4. It works out where the middle of each box is, and decides whether the
   excavator is to the left of, to the right of, or in the centre of the photo.
5. It prints ONE line of text per photo in a format called JSON (a standard way
   of writing structured data as text). Nothing else is printed to the normal
   output, so another program can read these lines.

Why does it only print text and not show a window?
--------------------------------------------------
Running the AI model needs a powerful computer (ideally with an NVIDIA graphics
card / GPU). The computer that talks to the dump truck over Bluetooth might be a
laptop. So the work is split in two:
    main.py    (heavy AI work, can run on a powerful desktop)
       |  text lines (JSON)
       v
    receive.py (shows the picture and drives the truck, runs on the laptop)
The two are connected with a "pipe" ( | ) on the command line, e.g.
    python main.py | python receive.py
See receive.py and the README for the two-computer version that uses SSH.

Example of one printed line (spaced out here to make it readable):
    {"excavator_main_body": {"confidence": 0.91,
                             "bbox": [0.61, 0.40, 0.80, 0.62],
                             "center_mass": [0.705, 0.51],
                             "move_x": "left"}}
All numbers that describe positions are "normalized": 0.0 means the left/top
edge of the photo and 1.0 means the right/bottom edge, whatever the photo size.

Usage (all arguments are optional and must be given in this order):
    python main.py [camera_url] [padding] [model_path]
    e.g. python main.py http://10.0.0.193/capture
'''

# ----------------------------------------------------------------------------
# Imports: pull in ready-made tools (libraries) that this script relies on.
# ----------------------------------------------------------------------------
import sys                               # access to command-line arguments and the error/output streams
import cv2                               # OpenCV: a library for reading and manipulating images
import numpy as np                       # NumPy: fast number arrays (an image is just a big array of numbers)
import json                              # turns Python data into JSON text (the format we print)
from urllib.request import urlopen       # downloads a web address, used to fetch a photo from the camera
from ultralytics import YOLO             # the YOLO AI object-detection library

# ----------------------------------------------------------------------------
# Settings (constants). Change these if your setup is different.
# ----------------------------------------------------------------------------

# Web address that returns ONE photo from the ESP32 camera. The numbers are the
# camera's IP address on the Wi-Fi network; the camera prints its address to the
# Arduino "Serial Monitor" when it boots. It must end in "/capture".
STREAM_URL = "http://10.0.0.193/capture"

# Location of the trained AI model file ("weights"). This file is produced by
# train.py and is NOT stored in git (it is too big), so you must either train a
# model yourself or copy the "best.pt" file into this exact folder.
# The path is relative to the py_server folder, so run this script from there.
MODEL_PATH = "../runs/detect/Custom_Model/excavator_detector_v3/weights/best.pt"

# PADDING decides how wide the "centre zone" of the photo is. It is a fraction
# of the photo's width measured from the exact middle (0.5). With 0.09, anything
# whose centre lies between 0.41 and 0.59 of the width counts as "center", so the
# truck does not twitch back and forth when the excavator is roughly ahead.
# Sensible range: 0 (no dead zone) to 0.5 (whole picture is "center").
PADDING = 0.09

# Names of the classes the model was trained on, in the same order as the
# "names" list inside the dataset's data.yaml file. The model reports a class
# as a number (0 or 1); this list turns that number back into a name.
categories = ["excavator_arm", "excavator_main_body"]


def get_img(url):
    '''
    Download one photo from the camera and turn it into an image OpenCV can use.

    The camera sends back the raw bytes of a JPEG file. We:
      1. read all the bytes,
      2. wrap them in a NumPy array of unsigned 8-bit numbers ("uint8"),
      3. ask OpenCV to decode (decompress) the JPEG into a grid of pixels.
    The "-1" means "keep the image exactly as stored" (colour channels etc.).
    '''
    img_resp = urlopen(url)
    imgnp = np.asarray(bytearray(img_resp.read()), dtype="uint8")
    return cv2.imdecode(imgnp, -1)


def display_stream(url, model_path, padding):
    '''
    The main loop: fetch photo -> run AI -> pick best boxes -> print JSON. Forever.

    Note: status messages go to "stderr" (the error stream) on purpose. Only the
    JSON lines go to "stdout" (the normal output) so that receive.py, which reads
    stdout through the pipe, never receives anything that is not JSON.
    '''
    print("Loading model...", file=sys.stderr)
    # Load the trained AI model from disk into memory (takes a few seconds).
    model = YOLO(model_path)

    print(f"Stream URL : {url}", file=sys.stderr)
    print("Press 'q' in the display window to quit.\n", file=sys.stderr)

    # Loop forever (until the user presses Ctrl+C or the pipe is closed).
    while True:
        # --- Step 1: get the newest photo from the camera -------------------
        img = get_img(url)

        # --- Step 2: run the AI model on the photo --------------------------
        # conf=0.5 means "ignore any guess the model is less than 50% sure of".
        # verbose=False stops the library from printing its own messages.
        results = model(img, conf=0.5, verbose=False)
        # We sent one image, so we look at the first (and only) result.
        # ".boxes" is the list of everything that was detected.
        boxes = results[0].boxes

        # If nothing was detected, skip straight to the next photo. Nothing is
        # printed, so receive.py simply waits (and the truck's safety timer
        # stops its motors after 0.2 s of silence - see Dump_Truck.ino).
        if len(boxes) == 0:
            continue

        # --- Step 3: keep only the most confident box for each class --------
        # The model may find several boxes for the same class (for example, a
        # reflection might look like a second excavator). We only trust the one
        # it is most sure about. Start with "nothing found yet" (confidence 0).
        best_detections = {
            "excavator_arm": {"conf": 0.0, "bbox": None},
            "excavator_main_body": {"conf": 0.0, "bbox": None}
        }

        for box in boxes:
            # Which class is this box? (0 = arm, 1 = main body)
            category_index = int(box.cls[0].item())
            # Safety check: ignore any class number we don't know about.
            if category_index >= len(categories):
                continue

            category = categories[category_index]
            # How sure the model is about this box, from 0.0 to 1.0.
            conf = float(box.conf[0].item())

            # If we have already stored a more confident box for this class,
            # ignore this one.
            if best_detections[category]["conf"] > conf:
                continue

            # Otherwise this is the best so far: remember its confidence and
            # its corners. "xyxyn" = [left x, top y, right x, bottom y], each
            # normalized to the 0.0-1.0 range (see the top of this file).
            best_detections[category]["conf"] = conf
            best_detections[category]["bbox"] = [c for c in box.xyxyn[0].tolist()]

        # --- Step 4: work out where each object is and build the message ----
        payload = {}
        for key in best_detections:
            item = best_detections[key]
            # Skip classes that were not seen in this photo.
            if item["bbox"] is None:
                continue

            x1, y1, x2, y2 = item["bbox"]

            # The centre point of the box (halfway between its edges).
            # Called "center of mass" in this project.
            cx = (x1 + x2) / 2
            cy = (y1 + y2) / 2

            # Decide the horizontal position. "move_x" describes which way the
            # excavator needs to slide IN THE PICTURE to end up in the middle:
            #   - centre within +/- padding of 0.5  -> "center" (do nothing)
            #   - centre right of the middle (> 0.5) -> "left"  (it must slide
            #     left in the picture, i.e. the truck must turn RIGHT toward it)
            #   - centre left of the middle          -> "right" (truck turns LEFT)
            # receive.py converts these words into steering commands.
            if abs(cx - 0.5) <= padding:
                move_x = "center"
            elif cx > 0.5:
                move_x = "left"
            else:
                move_x = "right"

            # Package everything receive.py needs for this class.
            payload[key] = {
                "confidence": round(item["conf"], 4),   # rounded to 4 decimals
                "bbox": item["bbox"],                   # box corners (normalized)
                "center_mass": [cx, cy],                # box centre (normalized)
                "move_x": move_x                        # "left" / "right" / "center"
            }

        # --- Step 5: print the message as ONE line of JSON ------------------
        # flush=True pushes the line out immediately instead of letting it sit
        # in a buffer, so receive.py reacts without delay.
        print(json.dumps(payload), flush=True)


def main():
    '''
    Read the optional command-line arguments, falling back to the defaults
    above, then start the main loop.
      sys.argv[0] is the script name itself, so the first real argument is [1].
    '''
    url = sys.argv[1] if len(sys.argv) > 1 else STREAM_URL
    # NOTE: int() only accepts whole numbers, so passing a padding such as
    # "0.09" on the command line will crash. Change PADDING above instead
    # (or change int to float here). See "Known limitations" in the README.
    padding = int(sys.argv[2]) if len(sys.argv) > 2 else PADDING
    model_path = sys.argv[3] if len(sys.argv) > 3 else MODEL_PATH

    display_stream(url, model_path, padding)


# This standard Python line means: "only run main() when this file is started
# directly (python main.py), not when another file imports it".
if __name__ == "__main__":
    main()
