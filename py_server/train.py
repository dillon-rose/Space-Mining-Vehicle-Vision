'''
train.py  -  TEACHES (TRAINS) THE AI MODEL TO SPOT THE EXCAVATOR
================================================================

What "training" means, in plain English
---------------------------------------
We start from a YOLO model that has already learned to recognise everyday
objects from millions of internet photos (a "pretrained" or "base" model).
We then show it our own labelled photos of the toy excavator over and over.
Each full pass through all the photos is called an "epoch". After every epoch
the model is quizzed on photos it has NOT trained on (the "validation" set) to
measure how well it is really doing. This re-use of earlier knowledge is called
"transfer learning" and is why a few hundred photos are enough.

What you get at the end
-----------------------
A folder  runs/detect/Custom_Model/<name>/  containing:
  * weights/best.pt  - the model from the epoch that scored best (main.py uses this)
  * weights/last.pt  - the model from the final epoch
  * results.png, confusion_matrix.png, ... - graphs showing how training went
    (explained in the README, section "Reading the training graphs").
Run this from the repository's top folder, or the results end up in a
"runs" folder wherever you started it.

Requirements
------------
A computer with an NVIDIA graphics card (GPU) and the CUDA version of PyTorch
installed. Training on a normal processor (CPU) would take days.

Usage (all optional, in this order):
    python train.py [base_model] [dataset_yaml] [epochs]
'''

import sys                               # command-line arguments
from ultralytics import YOLO             # the YOLO library (also handles training)

# The pretrained model to start from. "yolo26" is the YOLO version; the letter
# is the size: n (nano, small and fast) ... x (extra-large, slowest, most
# accurate). The library downloads the file automatically the first time.
BASE_MODEL = "yolo26x.pt"
# The dataset's description file. It lists where the train / validation / test
# images are and the class names. CHANGE THIS to where your dataset lives.
DATASET_PATH = "E:/Classes/spaceMining/finalProject/datasets/Custom/data.yaml"
# The maximum number of passes over the training photos.
EPOCHS = 300


def train(yml_path, epochs, base_model):
    # Load the pretrained base model as the starting point.
    model = YOLO(base_model)

    # Start training. The meaning of each setting:
    results = model.train(
        data=yml_path,                 # which dataset to learn from
        epochs=epochs,                 # maximum number of passes over the data
        patience=25,                   # stop early if 25 epochs pass with no improvement
        imgsz=640,                     # photos are resized to 640 pixels wide for training
        device=0,                      # use the first GPU (graphics card)
        project="Custom_Model",        # results go in runs/detect/Custom_Model/...
        name="excavator_detector_v3")  # ...in a sub-folder with this name
                                       # (rename this for each new training run,
                                       #  or the library adds a number to it)


def main():
    # Optional arguments: base model, dataset file, number of epochs.
    # NOTE: the first line checks "> 2" instead of "> 1", so a custom base model
    # is only used if you ALSO give a dataset path. See "Known limitations".
    model = sys.argv[1] if len(sys.argv) > 2 else BASE_MODEL
    yml_path = sys.argv[2] if len(sys.argv) > 2 else DATASET_PATH
    epochs = int(sys.argv[3]) if len(sys.argv) > 3 else EPOCHS

    train(yml_path, epochs, model)

# Only run main() when this file is started directly.
if __name__ == '__main__':
    main()
