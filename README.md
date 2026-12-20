# Space Mining Vehicle Vision

**A toy dump truck that uses a camera and AI to find a toy excavator and keep turning to face it, with no human driving it.**

This was a final project for a space-mining class. On the Moon or Mars, haul trucks would have to find and work with excavators on their own, because remote-controlling them from Earth involves long delays. This project is a small-scale version of that idea: a remote-control dump truck was given a camera, a "brain" and an AI model so it can track an excavator by itself.

This README is the project's full documentation. It assumes **no** knowledge of programming or electronics. Technical words are explained the first time they appear, and the [Glossary](#12-glossary) at the end collects all of them.

> **About the diagrams:** the flowcharts are written in a format called *Mermaid*. GitHub draws them automatically. Some other viewers show them as plain text instead, so every diagram is also explained in words.

---

## Table of contents

1. [The big picture (start here)](#1-the-big-picture-start-here)
2. [The hardware: the physical parts](#2-the-hardware-the-physical-parts)
3. [The software: what every file does](#3-the-software-what-every-file-does)
4. [How everything works together (technical)](#4-how-everything-works-together-technical)
5. [The AI model](#5-the-ai-model)
6. [The dataset (the `datasets` folder you don't have)](#6-the-dataset-the-datasets-folder-you-dont-have)
7. [Workflows: the order things were done in](#7-workflows-the-order-things-were-done-in)
8. [How to run everything, step by step](#8-how-to-run-everything-step-by-step)
9. [Settings cheat sheet](#9-settings-cheat-sheet)
10. [Troubleshooting](#10-troubleshooting)
11. [Known limitations and quirks](#11-known-limitations-and-quirks)
12. [Glossary](#12-glossary)
13. [Project history and credits](#13-project-history-and-credits)

---

## 1. The big picture (start here)

### 1.1 What it does, as a story

1. A person drives a **toy excavator** around the floor.
2. A small **camera** sits on the front of a **toy dump truck** and keeps taking pictures. It sends them over Wi-Fi.
3. A **computer** receives each picture and runs an **AI model**. The AI model was taught to recognise the excavator, so it can answer: "Is the excavator in this picture? If so, where?"
4. If the excavator is **left of centre**, the computer sends a "turn left" message to the truck over **Bluetooth**. If it is **right of centre**, it sends "turn right". If it is roughly in the middle, it sends nothing.
5. The truck's own small computer receives the message and spins its motors to turn. If no new message arrives within 0.2 seconds, the truck stops by itself.
6. This repeats over and over, so the truck keeps swinging round to face the excavator wherever it goes.
7. The computer also shows a window with the camera picture. The detected parts of the excavator are drawn as boxes on it. About twice a second, the computer also asks the truck how far away the object in front of it is. The truck measures this with a small laser sensor.

### 1.2 The four pieces

| Piece | What it is | Its job |
|---|---|---|
| **Excavator** | A toy excavator, driven by a person | The target. It has no electronics from this project. |
| **Camera** | A thumb-sized Wi-Fi computer with a camera (Seeed Studio *XIAO ESP32S3 Sense*), mounted on the truck | Takes a picture whenever it is asked and sends it over Wi-Fi |
| **Dump truck** | A toy truck fitted with a small computer (an *ESP32* board), motor controllers and a laser distance sensor | Turns left or right when told to, measures distance when asked, and stops automatically |
| **AI server** (computer 1) | A powerful desktop PC with a graphics card, running [`main.py`](py_server/main.py) | Runs the AI on each picture and reports where the excavator is. It never talks to the truck directly. |
| **Laptop** (computer 2) | A normal laptop with Bluetooth, sitting near the truck, running [`receive.py`](py_server/receive.py) | **The middleman.** It passes the camera's pictures to the AI server, turns the server's answers into steering commands for the truck, and shows the picture on screen. |

*(Both programs can also run on one single computer. See [Section 4.5](#45-one-computer-or-two).)*

### 1.3 The big-picture diagram

```mermaid
flowchart LR
    EX["Toy excavator<br/>(the target)"]

    subgraph TRUCK["DUMP TRUCK (on the floor)"]
        CAM["Camera<br/>XIAO ESP32S3 Sense"]
        ESP["Truck brain<br/>ESP32 board"]
        MOT["Motors<br/>(left side, right side)"]
        TOF["Laser distance sensor<br/>VL53L1X"]
    end

    subgraph LAPTOP["COMPUTER 2: LAPTOP (near the truck)<br/>the middleman"]
        RECV["receive.py<br/>turns answers into<br/>steering commands,<br/>shows the picture"]
    end

    subgraph SERVER["COMPUTER 1: AI SERVER (desktop PC with GPU)<br/>can be anywhere on the internet"]
        MAIN["main.py<br/>AI detector"]
    end

    EX -. "seen by" .-> CAM
    CAM -- "1 pictures<br/>(Wi-Fi)" --> LAPTOP
    LAPTOP == "2 pictures passed on<br/>(SSH over the internet)" ==> MAIN
    MAIN == "3 where is the excavator?<br/>(text, back over SSH)" ==> RECV
    RECV -- "4 turn left / right<br/>(Bluetooth)" --> ESP
    ESP -- "distance reply<br/>(Bluetooth)" --> RECV
    ESP --> MOT
    TOF --> ESP
```

**In words:** there are **two separate computers**, and the truck only ever talks to one of them.

1. The camera on the truck sends pictures over Wi-Fi to the **laptop** sitting near the truck.
2. The laptop passes those pictures over the internet (an *SSH* connection) to the **AI server**, a powerful desktop PC that may be in a different room or building.
3. On the AI server, `main.py` runs the AI and sends back a short text note saying where the excavator is.
4. On the laptop, `receive.py` reads that note and turns it into a one-letter Bluetooth command ("turn left" / "turn right") for the truck's brain (the ESP32). It also shows the picture on screen.

So `receive.py` is a **middleman (proxy)**. The AI server never talks to the truck and the truck never talks to the AI server; everything goes through the laptop. The ESP32 drives the motors, and also reads the laser distance sensor and replies with the distance when the laptop asks.

*Why split it like this?* The AI needs a powerful graphics card, which a desktop has. Bluetooth only reaches a few metres, so the truck needs a computer close by, which the laptop is. If one computer has both a good graphics card and Bluetooth, both programs can run on it, and the "SSH" step disappears (see [Section 4.5](#45-one-computer-or-two)).

If you only read one more thing, read [Section 4.2](#42-one-trip-round-the-loop-step-by-step), which walks through one full cycle.

---

## 2. The hardware: the physical parts

### 2.1 The dump truck

The truck's original remote-control electronics were replaced with these parts:

| Part | What it is, in plain words | Role |
|---|---|---|
| **ESP32 development board** (a "classic" ESP32, *not* an S2/S3/C3, because those can't do this kind of Bluetooth) | A small, cheap computer on a circuit board. It runs a single program (called *firmware*) from the moment it gets power. | The truck's brain. It runs [`Dump_Truck/Dump_Truck.ino`](Dump_Truck/Dump_Truck.ino). |
| **2 × TB6612FNG motor-driver boards** | The ESP32's pins can only give out a tiny trickle of electricity, far too little to turn a motor. A motor driver is an electronic switch: the ESP32 sends it small control signals, and it passes the battery's power to the motors. Each board can control two motors. | Driver 1 runs the left-side and right-side drive motors. Driver 2 runs the dump-bed motor. |
| **Drive motors (left side and right side)** | The truck's existing motors | The truck steers like a tank. To turn, the two sides spin in opposite directions. |
| **Dump-bed motor** | Tips the truck's bed | **Broke during the project.** The code for it is still there but switched off. |
| **VL53L1X time-of-flight sensor** | A tiny laser rangefinder. It fires a pulse of invisible infrared light and times how long the reflection takes to come back. Range is about 4 m. | Measures the distance to whatever is in front of the truck. |
| **Battery** | The truck's power source | Powers the motors (through the drivers) and the electronics |

#### Wiring (taken from the pin numbers in the code)

A **GPIO pin** is one of the numbered metal connection points on the ESP32 board. Each line below means "a wire runs from this pin on the motor driver or sensor to this GPIO number on the ESP32".

**Motor driver 1 (drive motors)**

| Motor-driver pin | ESP32 GPIO | Meaning |
|---|---|---|
| AIN1 | 27 | Direction wire 1 for motor A (`motor1`, the **right** side) |
| AIN2 | 12 | Direction wire 2 for motor A |
| PWMA | 13 | Speed wire for motor A |
| BIN1 | 15 | Direction wire 1 for motor B (`motor2`, the **left** side) |
| BIN2 | 32 | Direction wire 2 for motor B |
| PWMB | 14 | Speed wire for motor B |
| STBY | 33 | "Standby" (on/off) wire for this driver. It must be on for the driver to work. |

**Motor driver 2 (dump-bed motor, called "C" in the code)**

| Motor-driver pin | ESP32 GPIO |
|---|---|
| IN1 | 19 |
| IN2 | 18 |
| PWM | 5 |
| STBY | 21 |

**Distance sensor**

| Sensor pin | ESP32 GPIO | Meaning |
|---|---|---|
| SDA | 23 | Data wire of the *I2C* connection, a two-wire "language" that chips use to talk to each other |
| SCL | 22 | Clock wire of the I2C connection |
| VIN / GND | 3.3 V / GND | Power and ground |

**Power wiring** isn't recorded in the code. For a TB6612FNG, the standard hookup is:
- **VM** goes to the motor battery.
- **VCC** goes to the ESP32's 3.3 V.
- All the **GND** (ground) pins are connected together.
- Each motor's two wires go to **AO1/AO2** (or **BO1/BO2**).

#### How the ESP32 controls a motor

Each motor uses three control wires:
- The two **direction** wires (IN1, IN2):
  - IN1 on and IN2 off: the motor spins one way.
  - IN1 off and IN2 on: the motor spins the other way.
  - Both on: brake.
- The **speed** wire (PWM, *pulse-width modulation*). It switches the power on and off thousands of times a second. The bigger the share of "on" time, the faster the motor. In the code, speed is a number from 0 (stopped) to 255 (full speed).
  - Driving forward and back uses speed **50**, about 20% power.
  - Turning uses **45** on each side, about 18% power.

#### Top view of the truck

```
                FRONT
        +---------------------+
        |  [CAMERA]  [LASER]  |   camera = XIAO ESP32S3 Sense (Wi-Fi)
        |                     |   laser  = VL53L1X distance sensor
  LEFT  |   ESP32 + 2 motor   |  RIGHT
 tracks |   drivers +battery  |  tracks
(motor2)|                     | (motor1)
        |     [ dump bed ]    |   dump bed = motor3 (broken)
        +---------------------+
                REAR
   Turn left  = left side backward, right side forward
   Turn right = left side forward,  right side backward
```

(The layout is a sketch. The exact positions of the parts on the real truck weren't recorded.)

### 2.2 The camera

- **Board:** Seeed Studio **XIAO ESP32S3 Sense**. This is a tiny ESP32-S3 board with a plug-in camera (OV2640 type) and extra memory (*PSRAM*), which it needs to hold large pictures.
- **Firmware:** [`CameraWebServer/`](CameraWebServer/). This is Espressif's standard example program (Espressif makes the ESP32 chips), set up for this board.
- **How it works:** at power-on it joins a Wi-Fi network and becomes a tiny **web server**: a mini website that other devices on the same network can visit. Visiting `http://<camera address>/capture` returns one fresh photo. That is how all the Python programs get their pictures.
- **Power:** it has its own USB-C power input, separate from the truck's ESP32. For example, a small USB power bank works.
- **Mounting:** it was mounted low on the truck, looking forward. All the training photos have a floor-level view.

### 2.3 The excavator

A toy excavator. Nothing was added to it. The AI was trained to recognise two parts of it:
- its **arm**: the boom, stick and bucket;
- its **main body**: the cab and tracks.

### 2.4 The computer(s)

- **Running the AI** (`main.py`) works best on a PC with an **NVIDIA graphics card (GPU)**. A GPU can do the huge number of calculations an AI model needs much faster than a normal processor. Training a new model really requires one.
- **Driving the truck** (`receive.py`) needs a computer with **Bluetooth** that can be paired with the truck. During the project a Windows laptop was used.
- In the project these were **two different computers**: a GPU desktop as the "AI server" and a laptop as the middleman next to the truck. They can also be the **same computer**. Both setups are explained in [Section 4.5](#45-one-computer-or-two).

---

## 3. The software: what every file does

### 3.1 Folder map

```
Space-Mining-Vehicle-Vision/
|
|-- README.md                 <- this document
|-- requirements.txt          <- list of Python add-on libraries to install (same as py_server/requirements.txt)
|-- .gitignore                <- tells git which files NOT to save (big/generated files)
|
|-- py_server/                <- PYTHON PROGRAMS that run on the computer(s)
|   |-- main.py               <- the AI detector: picture in, "where is the excavator" text out
|   |-- receive.py            <- reads main.py's text, shows the picture, steers the truck
|   |-- dump_truck.py         <- helper that sends commands to the truck over Bluetooth
|   |-- collect.py            <- takes training photos from the camera
|   |-- train.py              <- trains (teaches) the AI model
|   |-- requirements.txt      <- list of Python libraries to install
|   `-- __pycache__/          <- automatically generated by Python; ignore it
|
|-- Dump_Truck/               <- FIRMWARE for the truck's ESP32 (open in Arduino IDE)
|   |-- Dump_Truck.ino        <- the truck's program: obey w/a/s/d/t commands, auto-brake
|   |-- SparkFun_TB6612.h/.cpp<- ready-made helper code for the motor-driver chips
|   `-- send_bluetooth.py     <- manual remote control / test tool (keyboard driving)
|
|-- CameraWebServer/          <- FIRMWARE for the camera (open in Arduino IDE)
|   |-- CameraWebServer.ino   <- starts the camera, joins Wi-Fi, starts the web server
|   |-- app_httpd.cpp         <- the web server: /capture, /stream, control page, ...
|   |-- board_config.h        <- picks the camera board model (XIAO ESP32S3)
|   |-- camera_pins.h         <- pin lookup table for many camera boards
|   |-- camera_index.h        <- the control web page, compressed and stored as numbers
|   |-- partitions.csv        <- how the camera's storage is divided up
|   `-- ci.yml                <- Espressif's test settings (not used by this project)
|
|-- Arduino Drivers/          <- SMALL TEST PROGRAMS used to get each part working alone
|   |-- Bluetooth/            <- Bluetooth "echo" test (+ its Python partner script)
|   |-- Distance_Sensor/      <- laser distance sensor test
|   `-- Motors/               <- motor test routine (+ copy of the motor helper code)
|
`-- runs/detect/Custom_Model/ <- RESULTS OF TRAINING THE AI (graphs and sample pictures)
    |-- excavator_detector_v1/
    |-- excavator_detector_v2/
    `-- excavator_detector_v3/   <- the version main.py uses
```

**Two kinds of code live here:**
- **Python** (`.py` files) runs on the **computers**. You start it by typing commands in a terminal.
- **Arduino C++** (`.ino`, `.cpp`, `.h` files) is **firmware** for the ESP32 boards. You open it in the free **Arduino IDE** program and *upload* (copy) it onto a board over a USB cable. After that, the board runs it every time it gets power, with no computer needed.

Every code file starts with a long comment explaining it, and every section of code has its own comment. You can open any file and read along.

### 3.2 Python programs (`py_server/`)

| File | Runs on | In one sentence | Input | Output |
|---|---|---|---|---|
| [`main.py`](py_server/main.py) | the AI computer | Fetches pictures, runs the AI, prints where the excavator is | Photos from the camera | One line of JSON text per photo (see [4.3](#43-the-messages-passed-between-the-pieces)) |
| [`receive.py`](py_server/receive.py) | the Bluetooth computer | Reads `main.py`'s output, draws boxes, steers the truck, prints the distance | `main.py`'s text (through a "pipe") plus photos from the camera | Bluetooth commands to the truck, and an on-screen window |
| [`dump_truck.py`](py_server/dump_truck.py) | (used by `receive.py`) | A small "remote control" class: open the Bluetooth port, send a command, read the reply | Command letters | Bytes over Bluetooth |
| [`collect.py`](py_server/collect.py) | any computer on the Wi-Fi | Takes a photo every ~0.3 s and copies it to the dataset folder | Photos from the camera | `.jpg` files |
| [`train.py`](py_server/train.py) | a computer with an NVIDIA GPU | Teaches the AI to recognise the excavator from the labelled photos | The dataset | A trained model file (`best.pt`) and graphs |

### 3.3 Truck firmware (`Dump_Truck/`)

[`Dump_Truck.ino`](Dump_Truck/Dump_Truck.ino) is the program on the truck's ESP32.
- **At power-on**, it:
  - starts Bluetooth under the name **`ESP32_BT`**,
  - starts the distance sensor, with a narrow viewing cone and 50 ms per measurement.
- **Then, forever**, it:
  - waits for one-letter commands and obeys them (full table in [4.3](#43-the-messages-passed-between-the-pieces)),
  - if 200 ms go by with no new command, it **brakes** the drive motors. This is a safety feature.

If several commands pile up, it skips straight to the newest one, so it never falls behind.

[`SparkFun_TB6612.h`/`.cpp`](Dump_Truck/SparkFun_TB6612.h) is a free helper library from SparkFun. It turns "drive this motor at speed 50" into the right on/off signals on the right pins. It provides `forward`, `back`, `left`, `right` and `brake`.

[`send_bluetooth.py`](Dump_Truck/send_bluetooth.py) is a manual test tool for the truck. It has three modes:
- type commands one at a time,
- hold W/A/S/D on the keyboard to drive it like a video game,
- a "stress test" that sends lots of commands quickly.

### 3.4 Camera firmware (`CameraWebServer/`)

[`CameraWebServer.ino`](CameraWebServer/CameraWebServer.ino):
- configures the camera,
- joins the Wi-Fi network named inside it,
- starts the web server,
- prints the camera's address, e.g. `Camera Ready! Use 'http://10.0.0.193' to connect`.

[`app_httpd.cpp`](CameraWebServer/app_httpd.cpp) is the web server. Its addresses are:

| Address | What you get | Used by |
|---|---|---|
| `http://<camera>/` | Control page: live view plus sliders for resolution, brightness, etc. | A person, in a web browser |
| `http://<camera>/capture` | **One JPEG photo** | `main.py`, `receive.py`, `collect.py` |
| `http://<camera>:81/stream` | Continuous live video | The control page's "Start Stream" button |
| `/status`, `/control`, `/bmp`, `/xclk`, `/reg`, `/greg`, `/pll`, `/resolution` | Settings and expert controls | The control page; not used by this project |

The other files in this folder are configuration and data for the example. Each one explains itself at the top.

### 3.5 Test programs (`Arduino Drivers/`)

Before everything was combined, each part was tested on its own:

| Folder | Test | How to tell it works |
|---|---|---|
| `Bluetooth/` | `Bluetooth.ino` echoes back whatever it receives. Its partner `send_bluetooth.py` lets you type messages. | What you type comes back to you |
| `Distance_Sensor/` | `Distance_Sensor.ino` prints distances to the Serial Monitor | Numbers change as you move your hand |
| `Motors/` | `Motors.ino` runs a fixed forward/back/turn routine. **Lift the wheels off the ground first.** | Motors move as the printed messages say |

The working code from these tests was then copied into `Dump_Truck.ino`.

### 3.6 Training results (`runs/`)

Each time the AI is trained, the training library creates a folder of graphs and example pictures. See [Section 5.5](#55-reading-the-training-graphs). The trained model files themselves (`weights/best.pt`) are **not** stored in git because they are large. See [8.2 step C](#c-get-the-trained-ai-model-file).

---

## 4. How everything works together (technical)

### 4.1 Architecture: who talks to whom, and how

There are four communication channels:

| Channel | Between | Technology | Direction |
|---|---|---|---|
| **A** | Camera → laptop (and, through the laptop, the AI server) | **Wi-Fi / HTTP.** A program "visits" `http://<camera>/capture`, like loading a web page, and receives a JPEG. The AI server can't reach the camera itself, so its requests are relayed by the laptop through an SSH *tunnel*. | Camera answers requests |
| **B** | `main.py` (AI server) → `receive.py` (laptop) | **SSH + a pipe (`\|`) of text lines.** Everything `main.py` prints on the server travels back over the SSH connection and becomes `receive.py`'s input. On a single computer it is just a pipe. | One way |
| **C** | `receive.py` ↔ truck | **Bluetooth "serial port".** Once the truck is paired, Windows gives it a pretend cable port called a *COM port* (e.g. `COM4`). Text written to it arrives at the truck. | Both ways |
| **D** | Truck ESP32 → motors and sensor | Wires: PWM and direction signals to the motor drivers, I2C to the sensor | Both ways |

```mermaid
flowchart LR
    subgraph SERVER["COMPUTER 1: AI SERVER (GPU desktop)"]
        M["main.py<br/>1 fetch photo<br/>2 YOLO AI model<br/>3 best box per class<br/>4 left / center / right<br/>5 print one JSON line"]
        P8080["port 8080<br/>(tunnel entrance)"]
        M -- "GET /capture" --> P8080
    end

    subgraph LAPTOP["COMPUTER 2: LAPTOP = the middleman (proxy)"]
        SSH["ssh client<br/>relays photos to the server,<br/>brings JSON back"]
        R["receive.py<br/>1 read JSON line<br/>2 fetch photo + draw boxes<br/>3 steer (a / d)<br/>4 every 0.5 s ask distance (t)<br/>5 show window"]
        DT["dump_truck.py<br/>DumpTruck class<br/>(Bluetooth COM port)"]
        SSH -- "B: JSON lines via pipe" --> R
        R --> DT
    end

    subgraph CAMERA["CAMERA (XIAO ESP32S3), on the truck"]
        WS["Web server<br/>/capture handler"]
    end

    subgraph TRUCK["DUMP TRUCK ESP32 - Dump_Truck firmware"]
        FW["Command loop<br/>+ 200 ms auto-brake"]
        MD1["Motor driver 1<br/>left + right motors"]
        MD2["Motor driver 2<br/>dump bed (disabled)"]
        S["VL53L1X distance sensor"]
        FW -- "D" --> MD1
        FW -. "D" .-> MD2
        S -- "D: I2C" --> FW
    end

    P8080 == "A: photo request through<br/>SSH reverse tunnel" ==> SSH
    SSH -- "A: forwarded to camera" --> WS
    M == "B: printed JSON<br/>back over SSH" ==> SSH
    WS -- "A: HTTP GET /capture, JPEG" --> R
    DT -- "C: Bluetooth 'a' 'd' 't'" --> FW
    FW -- "C: Bluetooth distance in mm" --> DT
```

Notice that **every arrow touching the truck or the camera starts or ends on the laptop.** The AI server is completely cut off from the truck's hardware. It only ever sees photos that the laptop relays to it, and it only ever answers the laptop. That's what makes the laptop (with `receive.py` and the SSH connection) the middleman.

### 4.2 One trip round the loop, step by step

This cycle repeats as fast as the computers can manage. That's usually a few times per second, depending mostly on how fast the AI server is. The diagram shows the two-computer setup that was used. On a single computer, the "SSH link" steps simply disappear.

```mermaid
sequenceDiagram
    box AI server (computer 1)
    participant M as main.py
    end
    box Laptop (computer 2) - the middleman
    participant S as SSH link
    participant R as receive.py
    end
    box Dump truck
    participant C as Camera
    participant T as Truck ESP32
    end
    M->>S: GET /capture (through the tunnel)
    S->>C: GET /capture (passed on)
    C-->>S: JPEG photo
    S-->>M: JPEG photo (passed back)
    Note over M: AI finds boxes (ignores any below 50% sure)<br/>keeps the best box per class<br/>works out left / center / right
    M->>S: one JSON line (printed)
    S->>R: JSON line (pipe)
    R->>C: GET /capture
    C-->>R: JPEG photo (for display)
    Note over R: draw boxes + centre dots
    alt body is right of centre
        R->>T: "d"  (turn right)
    else body is left of centre
        R->>T: "a"  (turn left)
    else centred
        Note over R: send nothing
    end
    Note over T: spin motors (45/255 each side)<br/>brake if nothing new for 200 ms
    opt at least 0.5 s since the last distance request
        R->>T: "t"
        T-->>R: "412" (millimetres)
        Note over R: prints "TOF: 412"
    end
    Note over R: show "Receiver View" window
```

In words:

1. **`main.py` (on the AI server) asks the camera for a photo.** It visits `/capture`. The server can't reach the camera directly, so the request goes through the SSH tunnel to the laptop, which passes it on to the camera. The JPEG comes back the same way.
2. **The AI looks at the photo.** The YOLO model returns boxes, each with a class (*arm* or *main body*) and a *confidence* (how sure it is, from 0 to 1). Boxes below 0.5 confidence are thrown away.
3. **If nothing was found,** `main.py` prints nothing and goes back to step 1. The truck, getting no commands, brakes after 0.2 s.
4. **The best box for each class is kept.** That's the one with the highest confidence.
5. **The centre of each box is calculated.** The horizontal centre is compared with the middle of the picture (see [4.4](#44-the-steering-decision)), giving `left`, `right` or `center`.
6. **`main.py` prints one line of JSON** describing what it found. That printed line travels back over the SSH connection to the laptop.
7. **`receive.py` (on the laptop) reads that line.** It had been waiting for it. From here on, everything happens on the laptop and the truck; the AI server is already working on the next photo.
8. **`receive.py` fetches its own photo** from the camera and draws the boxes and centre dots on it.
9. **Steering:** if the excavator's **main body** is off-centre, `receive.py` sends `a` (turn left) or `d` (turn right) to the truck. The arm is drawn on screen but not used for steering, because it swings around a lot.
10. **The truck turns** by spinning its two sides in opposite directions. It keeps turning until 200 ms pass without a new command, then brakes. In practice the truck turns in **small nudges**, re-checking the picture each time. This makes it hard for it to overshoot wildly.
11. **Distance:** if at least 0.5 s have passed since the last time, `receive.py` sends `t`. The truck replies with the laser-measured distance in millimetres, and `receive.py` prints it as `TOF: 412`. *(The distance is only shown, not used for driving; see [11](#11-known-limitations-and-quirks).)*
12. **The annotated picture is shown** in the "Receiver View" window. Pressing **q** in that window quits.

### 4.3 The messages passed between the pieces

#### `main.py` → `receive.py`: one JSON line per photo

*JSON* is a standard way of writing structured information as text. Here is an example, spread over several lines to make it easier to read. The real message is all on one line.

```json
{
  "excavator_arm":       {"confidence": 0.8731, "bbox": [0.52, 0.31, 0.70, 0.55], "center_mass": [0.61, 0.43], "move_x": "left"},
  "excavator_main_body": {"confidence": 0.9412, "bbox": [0.55, 0.45, 0.78, 0.66], "center_mass": [0.665, 0.555], "move_x": "left"}
}
```

| Field | Meaning |
|---|---|
| `confidence` | How sure the AI is, from 0 to 1, rounded to 4 decimal places |
| `bbox` | The box's corners as `[left, top, right, bottom]` |
| `center_mass` | The box's centre point as `[x, y]` |
| `move_x` | Which way the excavator would need to **slide in the picture** to be centred: `"left"`, `"right"` or `"center"` |

All positions are **normalized**: 0.0 means the left (or top) edge of the picture and 1.0 means the right (or bottom) edge. This works whatever the picture size. A class that wasn't seen is simply missing from the message.

#### `receive.py` ↔ truck: one-letter Bluetooth commands

Every command is a letter followed by a "newline" (end-of-line) character.

| Command | Truck action | Reply | Sent by |
|---|---|---|---|
| `w` | Drive forward (speed 50/255) | none | `send_bluetooth.py` (manual) |
| `s` | Drive backward (speed 50/255) | none | `send_bluetooth.py` (manual) |
| `a` | Spin left (45/255 per side) | none | `receive.py` (automatic), `send_bluetooth.py` |
| `d` | Spin right (45/255 per side) | none | `receive.py` (automatic), `send_bluetooth.py` |
| `t` | Measure distance | The distance in mm, e.g. `412`. No reply if the sensor had no fresh reading. | `receive.py` every 0.5 s, `send_bluetooth.py` |
| `p` | *(Disabled; the motor broke.)* Would tip the dump bed for 2.75 s and lower it again | none | nobody |

Motor movements last until 200 ms pass with no new command.

### 4.4 The steering decision

`main.py` compares the horizontal centre of the box (`cx`, from 0 to 1) with the middle of the picture (0.5). The **`PADDING`** setting is 0.09, which creates a "dead zone" in the middle. Inside it, the truck doesn't react, so it doesn't twitch back and forth.

```
 picture, seen from the truck's camera
 0.0                 0.41      0.5      0.59                 1.0
 |--------------------|---------|---------|--------------------|
 |  excavator is LEFT |      CENTER       | excavator is RIGHT |
 |  move_x = "right"  |  move_x="center"  |  move_x = "left"   |
 |  send "a"          |  send nothing     |  send "d"          |
 |  truck turns LEFT  |  truck stops      |  truck turns RIGHT |
```

`move_x` describes which way the excavator has to *move in the picture* to reach the centre, **not** which way the truck turns. That's why "left" leads to a right turn. When the truck turns right, things in the picture slide left.

### 4.5 One computer or two

#### Two computers (the setup that was used)

A powerful **AI server** (a desktop with a GPU) runs `main.py`. A **laptop** next to the truck runs `receive.py` and acts as the middleman. You type **one command, on the laptop**, and it starts both halves:

```
ssh -R 8080:<camera IP>:80 <user>@<desktop IP> "<path to desktop's venv python.exe> <path to main.py> http://localhost:8080/capture" | python receive.py
```

Reading that command left to right:

| Part | Runs on | What it does |
|---|---|---|
| `ssh ... <user>@<desktop IP>` | laptop | Logs in to the AI server over the internet |
| `-R 8080:<camera IP>:80` | laptop | Opens a **reverse tunnel**: anything the server sends to its own port 8080 is carried back to the laptop and handed to the camera |
| `"...python.exe ...main.py http://localhost:8080/capture"` | **AI server** | Starts the AI, telling it to fetch photos from port 8080 (that is, through the tunnel) |
| `\| python receive.py` | laptop | Takes everything `main.py` prints (it arrives back over SSH) and feeds it to `receive.py` |

```mermaid
flowchart LR
    subgraph SERVER["COMPUTER 1: AI SERVER (GPU desktop, anywhere on the internet)"]
        MAIN["main.py<br/>fetches http://localhost:8080/capture"]
        P8080["port 8080<br/>(tunnel entrance)"]
        MAIN --> P8080
    end

    subgraph LAPTOP["COMPUTER 2: LAPTOP (near the truck, on the camera's Wi-Fi, has Bluetooth)<br/>THE MIDDLEMAN"]
        SSHC["ssh client<br/>(the tunnel's far end)"]
        RECV["receive.py"]
        SSHC -- "pipe" --> RECV
    end

    subgraph TRUCK["DUMP TRUCK"]
        CAM["Camera<br/>web server, port 80"]
        ESP["Truck ESP32"]
    end

    P8080 == "photo requests and photos<br/>(inside the SSH connection)" ==> SSHC
    SSHC -- "forwarded over Wi-Fi" --> CAM
    MAIN == "printed JSON lines<br/>(inside the SSH connection)" ==> SSHC
    RECV -- "its own photos, for display" --> CAM
    RECV -- "Bluetooth a / d / t" --> ESP
```

How this works:
- **SSH** is a secure way to log in to another computer and run a command there. Here it starts `main.py` on the AI server.
- `main.py`'s printed output comes back through the SSH connection and is piped into `receive.py` on the laptop.
- The AI server usually can't reach the camera directly, because the camera is on the laptop's local Wi-Fi. The **reverse tunnel** solves this: when `main.py` visits `http://localhost:8080`, the request travels back through SSH to the laptop, and the laptop passes it on to the camera.
- So the laptop is a two-way **proxy**: photos go *out* through it to the server, and AI answers come *back* through it and are turned into truck commands by `receive.py`.
- The AI server must accept SSH logins. Either set up *port forwarding* on its router, or use a free VPN tool such as **Tailscale** so you don't need to open anything to the internet.

#### One computer

If one computer has both Bluetooth and (ideally) an NVIDIA GPU, it can run both programs. There's no SSH and no tunnel; `main.py` talks to the camera directly:

```
python main.py | python receive.py
```

The `|` symbol is a **pipe**: it feeds everything `main.py` prints into `receive.py`. `receive.py` does exactly the same job as before; it just gets its input from a program on the same machine instead of from across the internet.

---

## 5. The AI model

### 5.1 What "object detection" and "YOLO" mean

An **object detector** is an AI program that takes a picture and returns a list of **bounding boxes**: rectangles around each thing it recognises. Each box comes with a **class** (what it thinks the thing is) and a **confidence** (how sure it is, from 0 to 1).

**YOLO** ("You Only Look Once") is a popular, fast family of object detectors. This project uses **YOLO26** through a Python library called **Ultralytics**. YOLO26 comes in sizes from *n* (nano: small and fast) to *x* (extra-large: slower but more accurate).

A model learns from examples. You show it hundreds of photos in which a person has already drawn the correct boxes. It gradually adjusts millions of internal numbers (its **weights**) until its own boxes match the human ones. The finished weights are saved in a file ending in **`.pt`**. `main.py` loads that file.

### 5.2 What this model recognises

| Class number | Class name | What it covers |
|---|---|---|
| 0 | `excavator_arm` | The arm: boom, stick and bucket |
| 1 | `excavator_main_body` | The cab and tracks |

The main body is used for steering because it stays in the same place relative to the excavator, while the arm swings around.

### 5.3 How it was trained

1. **Collect photos** with the camera on the truck (`collect.py`). See [6](#6-the-dataset-the-datasets-folder-you-dont-have).
2. **Label them**: draw boxes around the arm and body in each photo. This was done on the website **Roboflow**.
3. **Train** with `train.py`. Training doesn't start from zero. It starts from a YOLO26 model that already understands everyday objects from millions of internet photos, and teaches it this one new task. This is called **transfer learning**, and it's why a few hundred photos were enough.
4. Training works in **epochs**. One epoch is one full pass over all the training photos. After each epoch, the model is tested on **validation** photos it never trains on. The best-scoring version is saved as `best.pt`.
5. **Early stopping:** if 25 epochs pass with no improvement, training stops early (the `patience=25` setting).

### 5.4 The training runs

| Run | Starting model | Picture size | Epochs run | Best epoch | Precision | Recall | mAP50 | mAP50-95 | Notes |
|---|---|---|---|---|---|---|---|---|---|
| `excavator_detector` (not in git) | yolo26n | 1280 | — | — | — | — | — | — | First try, on an earlier, smaller version of the dataset |
| `excavator_detector_v1` | yolo26n (nano) | 1280 | 100 | 64 | 0.96 | 0.87 | 0.95 | 0.62 | |
| `excavator_detector_v2` | yolo26n (nano) | 1280 | 100 | 88 | 0.96 | 0.93 | 0.96 | 0.66 | |
| **`excavator_detector_v3`** | **yolo26x (extra-large)** | **640** | 75 (stopped early) | 50 | 0.93 | 0.90 | 0.93 | 0.63 | **The model `main.py` uses** |

The scores come from each run's `results.csv`, at its best epoch. They are explained in the next section. All three runs used batch size 16 and the library's default settings otherwise. The exact settings for each run are saved in its `args.yaml`.

An earlier experiment also tried training a general-purpose detector on the huge public **Objects365** dataset. It was stopped after 2 epochs (about 10 hours) at a low score of mAP50 0.15, and wasn't used. See [6.8](#68-the-objects365-folder-an-abandoned-experiment).

### 5.5 Reading the training graphs

Each `runs/detect/Custom_Model/<run>/` folder contains the following files.

**`val_batch*_pred.jpg`**: the model's guesses on validation photos. **`val_batch*_labels.jpg`** shows the human-drawn correct answers for the same photos. Compare the two.

![Model v3 predictions on validation photos](runs/detect/Custom_Model/excavator_detector_v3/val_batch0_pred.jpg)

*Above: v3's detections on validation photos taken from the truck's camera. Dark blue boxes are "excavator_arm" and light blue boxes are "excavator_main_body". The number on each box is the confidence.*

**`results.png`**: how the scores changed over the epochs.
- **loss** graphs (`box_loss`, `cls_loss`, `dfl_loss`) measure how wrong the model is. They should go **down**.
- **metrics** graphs should go **up**.

![Training curves for v3](runs/detect/Custom_Model/excavator_detector_v3/results.png)

The scores mean:
- **Precision:** of all the boxes the model drew, the fraction that were correct. 0.93 means 93 out of 100 boxes were real excavator parts.
- **Recall:** of all the real excavator parts in the photos, the fraction the model found. 0.90 means it found 90 out of 100.
- **mAP50** ("mean average precision at 50% overlap"): an overall score from 0 to 1 that combines precision and recall. A guess counts as correct if its box overlaps the true box by at least 50%. Higher is better.
- **mAP50-95:** the same, but averaged over stricter overlap requirements, from 50% up to 95%. It rewards boxes that are drawn very precisely. It is always lower than mAP50.

**`confusion_matrix_normalized.png`**: how often each true thing (columns) was predicted as each thing (rows).

![Normalized confusion matrix for v3](runs/detect/Custom_Model/excavator_detector_v3/confusion_matrix_normalized.png)

For v3:
- 90% of real arms and 95% of real bodies were found correctly.
- The "background" row shows what was missed: 10% of arms and 5% of bodies.
- The "background" column covers false alarms, where the model saw something that wasn't there. 79% of those false alarms were labelled "arm". The arm is the harder class.

The other files are:
- `labels.jpg`: where the boxes are in the dataset, and how big they are.
- `BoxP_curve`, `BoxR_curve`, `BoxPR_curve`, `BoxF1_curve`: how precision and recall trade off at different confidence thresholds.
- `train_batch*.jpg`: examples of the (augmented) training photos.

---

## 6. The dataset (the `datasets` folder you don't have)

The photos used to train the AI were kept in a folder called `datasets`, **next to** this project folder, not inside it:

```
finalProject/
|-- Space-Mining-Vehicle-Vision/   <- this project
`-- datasets/                      <- the photos (NOT included; several GB)
    |-- Custom/                    <- the excavator dataset (the one that matters)
    `-- Objects365/                <- abandoned experiment (not needed)
```

It wasn't handed over because it is very large, and git is set to ignore it (see `.gitignore`). This section describes it fully so you can download or rebuild it.

> **Easiest option:** the labelled dataset was published on Roboflow Universe under a **CC BY 4.0** licence (free to use with credit):
> https://universe.roboflow.com/dillons-workspace-dhgej/space_mining_vehicle_vision/dataset/4
> Choose "YOLO26" (or YOLOv8; the format is the same) when downloading. If that link stops working, follow [6.7](#67-how-to-recreate-the-dataset-from-scratch).

### 6.1 `datasets/Custom` folder layout

```
datasets/Custom/
|-- data.yaml                  <- the dataset's description file (read by train.py)
|-- README.dataset.txt         <- licence/credit note from Roboflow
|-- README.roboflow.txt        <- export details from Roboflow (summarised below)
|-- train/                     <- photos the AI LEARNS from
|   |-- images/   (1005 .jpg)
|   |-- labels/   (1005 .txt, one per image, same name)
|   `-- labels.cache           <- speed-up file auto-created by the training library
|-- valid/                     <- photos used to GRADE the AI after each epoch
|   |-- images/   (83 .jpg)
|   |-- labels/   (83 .txt)
|   `-- labels.cache
|-- test/                      <- photos held back for a FINAL check
|   |-- images/   (10 .jpg)
|   `-- labels/   (10 .txt)
`-- unlabeled/
    `-- added/    (564 .jpg)   <- the raw photos from collect.py, moved here once
                                  they had been uploaded to Roboflow
```

### 6.2 The photos

- **Source:** the truck-mounted XIAO ESP32S3 camera, captured with `collect.py`.
- **Size:** 1280 × 1024 pixels (*SXGA*), JPEG. This means the camera's resolution was raised from its start-up default of 320 × 240 using the camera's control page before collecting. Use the same resolution when running the system, so the AI sees what it was trained on.
- **Viewpoint:** floor level, looking forward from the truck.
- **Places:** indoor rooms of a house, with carpet and hard floors and furniture, people and clutter in the background. The excavator appears at many distances and angles, sometimes partly hidden or at the edge of the picture.
- **When:** two collection sessions, on 18 April 2026 (282 photos) and 23 April 2026 (280 photos).
- **Raw file names:** `frame_<count>_<unix time>.jpg`, e.g. `frame_100_1776967611.jpg`. *Unix time* is the number of seconds since 1 January 1970, which makes every name unique.
- **After Roboflow:** names look like `frame_100_1776967611_jpg.rf.3b7e925bf2b7383516e64667e9c3d16b.jpg`. The original name is followed by a random code, because one photo can produce several augmented copies (see 6.5).

### 6.3 The labels (one `.txt` file per photo)

Each photo has a text file with the same name in the matching `labels` folder. Each line describes **one box**:

```
<class number> <centre x> <centre y> <width> <height>
```

All four numbers are fractions of the photo's width or height (0 to 1). Example (a real file from the dataset):

```
1 0.4915856481481482 0.798755787037037 0.35041666666666665 0.3501157407407409
0 0.2183130787037037 0.7733109085648149 0.36253472222222227 0.4180410879629628
```

- Line 1: a **main body** (class 1). Its centre is 49% of the way across and 80% of the way down. It is 35% of the photo wide and 35% tall.
- Line 2: an **arm** (class 0). Its centre is 22% across and 77% down. It is 36% wide and 42% tall.

A photo with no excavator in it has an empty label file. There are 3 of these in `train`.

### 6.4 `data.yaml`

This small file tells the training library where everything is and what the classes are called. It contained:

```yaml
train: E:/Classes/spaceMining/finalProject/datasets/Custom/train/images
val: E:/Classes/spaceMining/finalProject/datasets/Custom/valid/images
test: E:/Classes/spaceMining/finalProject/datasets/Custom/test/images

nc: 2
names: ['excavator_arm', 'excavator_main_body']

roboflow:
  workspace: dillons-workspace-dhgej
  project: space_mining_vehicle_vision
  version: 4
  license: CC BY 4.0
  url: https://universe.roboflow.com/dillons-workspace-dhgej/space_mining_vehicle_vision/dataset/4
```

- `nc` is the number of classes.
- `names` must stay in this order. Class 0 is the arm and class 1 is the body, and `main.py`/`receive.py` rely on that.
- **Change the three paths** to wherever your copy lives. Full paths are safest.

### 6.5 Numbers and processing (Roboflow "version 4", exported 25 April 2026)

| Split | Original photos | Photos in folder | Arm boxes | Body boxes |
|---|---|---|---|---|
| train | 335 | 1005 (= 335 × 3) | 906 | 996 |
| valid | 83 | 83 | 68 | 83 |
| test | 10 | 10 | 10 | 10 |
| **total** | **428** | **1098** | | |

So 428 of the 564 collected photos were labelled and used. That is roughly a 78% / 19% / 2% split.

- **Pre-processing (all photos):** "auto-orient", which straightens photos using their rotation information.
- **Augmentation (training photos only):** each training photo was turned into **3 versions** with random changes, so the AI learns not to depend on the exact camera angle:
  - random rotation between −15° and +15°,
  - random shear (slant) between −10° and +10°, horizontally and vertically.

  Validation and test photos are not augmented, so they give a fair grade.

### 6.6 The labelling rules used

- **`excavator_arm`:** one box around the whole arm: boom, stick and bucket.
- **`excavator_main_body`:** one box around the cab and tracks.
- The two boxes may overlap.
- Label the excavator even when it is far away, partly hidden, or cut off by the edge of the photo.

### 6.7 How to recreate the dataset from scratch

1. **Set up the camera** on the truck and set its resolution to **SXGA (1280×1024)** on its control page (see [8.3](#83-every-time-you-run-it)).
2. **Edit `collect.py`:** change `remote_path` to a folder on a computer you can reach with `scp`. Or change the function so it simply keeps the photos where they are.
3. **Run** `python collect.py http://<camera IP>/capture`. Then move the truck and excavator around: different rooms, distances, angles, lighting, and with the arm in different positions. Aim for 500+ photos. Press **Ctrl + C** to stop.
4. **Create a free Roboflow account** and a new "Object Detection" project with two classes, `excavator_arm` and `excavator_main_body`, created in that order.
5. **Upload** the photos and **draw boxes** following the rules in 6.6. Skip blurry or useless photos.
6. **Generate a version:**
   - split about 80% train / 15–20% valid / a few test,
   - pre-processing: auto-orient,
   - augmentation: 3 outputs per training photo, with rotation ±15° and shear ±10° horizontal/vertical.
7. **Export** in **YOLO26** (or YOLOv8) format as a zip file. Unzip it into `datasets/Custom` and fix the three paths in `data.yaml`.
8. Optionally move the uploaded raw photos into `unlabeled/added/`, so you can tell which ones have already been uploaded.

*Without Roboflow:* any labelling tool that can export "YOLO" format text files works, for example the free **Label Studio** or **CVAT**. Build the folder structure from 6.1 by hand and write `data.yaml` yourself.

### 6.8 The `Objects365` folder (an abandoned experiment)

`datasets/Objects365` held the public **Objects365** dataset: about 2 million photos of 365 everyday object types. The local copy was about 3.6 million files, including label files and two large JSON annotation files (`zhiyuan_objv2_train.json`, `zhiyuan_objv2_val.json`).

A general detector (yolo26n, 640 px) was trained on it for 2 epochs, which took about 10 hours. It reached only mAP50 0.15, so the experiment was dropped in favour of the custom dataset. **It isn't needed to run or rebuild anything in this project.** If you ever want it, the Ultralytics library can download it automatically using its built-in `Objects365.yaml`.

---

## 7. Workflows: the order things were done in

```mermaid
flowchart TD
    A["1. Build the hardware<br/>truck + drivers + sensor + camera"] --> B["2. Test each part alone<br/>Arduino Drivers/*"]
    B --> C["3. Upload firmware<br/>CameraWebServer + Dump_Truck"]
    C --> D["4. Collect photos<br/>collect.py"]
    D --> E["5. Label photos<br/>Roboflow"]
    E --> F["6. Train the AI<br/>train.py"]
    F --> G{"Good enough?<br/>check runs/ graphs"}
    G -- "no: more/better photos<br/>or a bigger model" --> D
    G -- yes --> H["7. Run the system<br/>main.py | receive.py"]
    H --> I["8. Tune settings<br/>e.g. PADDING, speeds"]
    I --> H
```

| # | Workflow | Main tools | Result |
|---|---|---|---|
| 1 | Build the hardware | Soldering iron, wires | A truck with an ESP32, motor drivers and a sensor, plus a camera |
| 2 | Test each part | `Arduino Drivers/*` | Confidence that Bluetooth, motors and the sensor each work |
| 3 | Upload firmware | Arduino IDE | Camera on Wi-Fi; truck obeying Bluetooth commands |
| 4 | Collect photos | `collect.py` | Hundreds of raw photos |
| 5 | Label | Roboflow | The dataset described in [Section 6](#6-the-dataset-the-datasets-folder-you-dont-have) |
| 6 | Train | `train.py` | `best.pt` plus graphs in `runs/` |
| 7 | Run | `main.py \| receive.py` | The truck tracks the excavator |
| 8 | Manual testing (any time) | `Dump_Truck/send_bluetooth.py` | Drive the truck by keyboard, or check the sensor |

Step-by-step instructions for each workflow are in [Section 8](#8-how-to-run-everything-step-by-step).

---

## 8. How to run everything, step by step

### 8.1 What you need

**Hardware:** the truck and camera described in [Section 2](#2-the-hardware-the-physical-parts), two USB cables (for uploading firmware), a Wi-Fi network (a phone hotspot works), and a Windows computer with Bluetooth. An NVIDIA GPU is strongly recommended for the AI.

**Software (all free):**
- **Python 3.11 or newer** (python.org). The project was run with 3.11 and 3.13. When installing on Windows, tick **"Add Python to PATH"**.
- **Arduino IDE 2** (arduino.cc), to upload firmware.
- **Git**, optional, to download the project.

### 8.2 One-time setup

#### A. Upload the firmware (Arduino IDE)

1. Install the Arduino IDE.
2. Add ESP32 support:
   1. Go to **File > Preferences > Additional boards manager URLs** and add `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
   2. Go to **Tools > Board > Boards Manager**, search **esp32**, and install **"esp32 by Espressif Systems"** (version 3.x).
3. Install the sensor library: **Tools > Manage Libraries**, search **Adafruit VL53L1X**, and install it. Accept its dependencies.
4. **Camera:**
   1. Open `CameraWebServer/CameraWebServer.ino`.
   2. Change `ssid` and `password` to your Wi-Fi network's name and password.
   3. Under **Tools**, choose Board **XIAO_ESP32S3**, PSRAM **OPI PSRAM**, and a Partition Scheme with at least 3 MB for the app (e.g. "Huge APP").
   4. Plug in the camera by USB, choose its **Port**, and click **Upload** (the → arrow button).
5. **Truck:**
   1. Open `Dump_Truck/Dump_Truck.ino`.
   2. Choose Board **ESP32 Dev Module** (or whichever classic ESP32 board you have), plug it in, choose its Port, and click **Upload**.
   3. If it complains that it can't find `SparkFun_TB6612.h`, also install **"SparkFun TB6612FNG Motor Driver Library"** from Manage Libraries.
6. Open **Tools > Serial Monitor**, set to **115200 baud**, and press the board's reset button. You should see:
   - for the camera: `WiFi connected` and then `Camera Ready! Use 'http://...'`. **Write that address down.**
   - for the truck: `Bluetooth Started...`, `VL53L1X sensor OK!` and `Ranging started`.

#### B. Set up Python

Open a terminal (on Windows, search for **PowerShell**) and run these commands one at a time. Lines starting with `#` are explanations; don't type them.

```powershell
# go into the project's Python folder (adjust the path to where you put the project)
cd path\to\Space-Mining-Vehicle-Vision\py_server

# create a "virtual environment": a private Python installation just for this project
python -m venv .venv

# switch it on (PowerShell). The first line is needed only once per computer.
Set-ExecutionPolicy -ExecutionPolicy RemoteSigned -Scope CurrentUser
.venv\Scripts\Activate.ps1
#   Command Prompt instead:  .venv\Scripts\activate.bat
#   Git Bash instead:        source .venv/Scripts/activate
# Your prompt now starts with (.venv). Repeat the Activate step every time you open a new terminal.
```

Then install the libraries. **Choose one option:**

- **Option 1: computer with an NVIDIA GPU** (exact versions the project used):
  ```powershell
  pip install -r requirements.txt --extra-index-url https://download.pytorch.org/whl/cu130
  ```
  Check that the GPU is detected. This should print `True`:
  ```powershell
  python -c "import torch; print(torch.cuda.is_available())"
  ```
  If it prints `False`, or the install fails, go to https://pytorch.org/get-started/locally/. Select *Stable, Windows, Pip, Python* and the newest *CUDA*, and run the command it shows. Then repeat the line above.

- **Option 2: any computer, no GPU** (simpler; the AI runs on the main processor, which is slower):
  ```powershell
  pip install torch torchvision
  pip install ultralytics opencv-python pyserial keyboard
  ```

#### C. Get the trained AI model file

`main.py` needs `runs/detect/Custom_Model/excavator_detector_v3/weights/best.pt`. That file is **not in git** because it's too large. Either:
- ask the original team for it and copy it into that folder (create the `weights` folder if needed), or
- train your own (see [8.5](#85-train-a-new-ai-model)) and point `MODEL_PATH` in `main.py` at the new `best.pt`.

#### D. Pair the truck over Bluetooth

1. Switch on the truck.
2. In Windows, go to **Settings > Bluetooth & devices > Add device > Bluetooth** and pick **ESP32_BT**.
3. Find its COM port. Go to **Settings > Bluetooth & devices > More Bluetooth settings > COM Ports** tab and use the **Outgoing** port for ESP32_BT, e.g. `COM4`.
   - Alternatively, just run `receive.py` or `send_bluetooth.py` with a guessed port. If the port is wrong, they print a list of the ports that exist.

#### E. Put your addresses into the code

| File | Line to change | Change it to |
|---|---|---|
| `py_server/main.py` | `STREAM_URL = "http://10.0.0.193/capture"` | Your camera's address + `/capture` |
| `py_server/receive.py` | `STREAM_URL = ...` | The same |
| `py_server/receive.py` | `dump = DumpTruck(port="COM4")` | Your COM port from step D |

You can also give the camera address on the command line instead of editing the files (see below).

### 8.3 Every time you run it

1. **Switch on** the camera and the truck. Wait about 10 seconds for the camera to join Wi-Fi.
2. **Open the camera's control page** in a web browser (`http://<camera IP>/`). Set **Resolution** to **SXGA (1280x1024)**, the size the AI was trained on. *The camera goes back to 320×240 every time it restarts, so do this each time.*
3. **Check the camera:** visiting `http://<camera IP>/capture` in the browser should show one photo.
4. **Open a terminal**, go into `py_server` and activate the virtual environment (see 8.2 B).
5. **Run:**
   ```powershell
   python main.py | python receive.py
   ```
   Or, with addresses given on the command line instead of edited into the files:
   ```powershell
   python main.py http://<camera IP>/capture | python receive.py http://<camera IP>/capture
   ```
6. Wait for `Loading model...` and `Connected to COM4...`. A window called **Receiver View** opens once the excavator is first seen. Put the excavator in front of the truck and drive it around. The truck turns to follow it, and the terminal prints `TOF: <distance in mm>`.
7. **To stop:** click the Receiver View window and press **q**, then press **Ctrl + C** in the terminal to stop `main.py`.

**Two-computer version:** set up Python and the model on the desktop (8.2 B and C). Make sure you can `ssh` into it from the laptop. Then run this on the laptop, from `py_server` with its venv active:

```powershell
ssh -R 8080:<camera IP>:80 <user>@<desktop IP> "C:/path/on/desktop/py_server/.venv/Scripts/python.exe C:/path/on/desktop/py_server/main.py http://localhost:8080/capture" | python receive.py http://<camera IP>/capture
```

`main.py` looks for the model at a path relative to the folder it is started from, and over SSH that folder is usually your home folder. So on the desktop, set `MODEL_PATH` in `main.py` to the **full** path of `best.pt`, e.g. `C:/path/on/desktop/runs/detect/Custom_Model/excavator_detector_v3/weights/best.pt`.

### 8.4 Collect new training photos

1. Do steps 1–2 of 8.3 (camera on, resolution SXGA).
2. Edit `remote_path` in `py_server/collect.py` (see [6.7](#67-how-to-recreate-the-dataset-from-scratch)).
3. Run:
   ```powershell
   python collect.py http://<camera IP>/capture
   ```
4. Move things around. Press **Ctrl + C** to stop.

### 8.5 Train a new AI model

1. Get the dataset ([Section 6](#6-the-dataset-the-datasets-folder-you-dont-have)) and fix the paths in its `data.yaml`.
2. Open `py_server/train.py`:
   - set `DATASET_PATH` to your `data.yaml`,
   - change `name="excavator_detector_v3"` to a new name, e.g. `excavator_detector_v4`.
3. From the **top folder** of the project, with the venv active, run:
   ```powershell
   python py_server/train.py
   ```
   The starting model (`yolo26x.pt`) downloads automatically. Expect this to take from tens of minutes to a few hours on a good GPU. Each v1–v3 run took roughly 20–25 minutes on the team's GPU.
4. When it finishes, look at the graphs in `runs/detect/Custom_Model/<your name>/` (see [5.5](#55-reading-the-training-graphs)). Then point `MODEL_PATH` in `main.py` at `runs/detect/Custom_Model/<your name>/weights/best.pt`.

### 8.6 Drive or test the truck by hand

From the `Dump_Truck` folder, with a Python environment that has `pyserial` and `keyboard`:

```powershell
python send_bluetooth.py --port COM4            # type commands: w, a, s, d, t
python send_bluetooth.py --port COM4 --drive    # hold W/A/S/D to drive, T for distance, Esc to quit
python send_bluetooth.py --port COM4 --stress-test   # 100 forwards then 100 backwards: give it room!
```

---

## 9. Settings cheat sheet

| Setting | File | Default | What changing it does |
|---|---|---|---|
| `STREAM_URL` | `main.py`, `receive.py`, `collect.py` | `http://10.0.0.193/capture` | Which camera to use |
| `MODEL_PATH` | `main.py` | `../runs/.../excavator_detector_v3/weights/best.pt` | Which trained AI model to use |
| `PADDING` | `main.py` | `0.09` | Width of the "centre" dead zone. Bigger = calmer but less precise. Smaller = more twitchy. |
| `conf=0.5` | `main.py` (`model(img, conf=0.5, ...)`) | 0.5 | Minimum AI confidence. Higher = fewer false alarms but more misses. |
| `port="COM4"` | `receive.py` | `COM4` | The truck's Bluetooth COM port |
| `0.5` (seconds) | `receive.py` (`>= 0.5`) | 0.5 s | How often the distance is requested |
| `ssid` / `password` | `CameraWebServer.ino` | the team's hotspot | The Wi-Fi network the camera joins |
| `200` (ms) | `Dump_Truck.ino` (`> 200`) | 200 ms | How long the truck keeps moving after the last command |
| `50` / `90` | `Dump_Truck.ino` (`forward(..., 50)`, `left(..., 90)`) | 50 / 90 | Drive speed / turn speed. The turn value is halved, so 90 means 45 per side. The maximum is 255. |
| `"ESP32_BT"` | `Dump_Truck.ino` | `ESP32_BT` | The truck's Bluetooth name |
| `SLEEP_TIME` | `collect.py` | 0.3 s | Gap between training photos |
| `remote_path` | `collect.py` | the team's desktop | Where training photos are copied |
| `BASE_MODEL`, `DATASET_PATH`, `EPOCHS`, `patience`, `imgsz`, `name` | `train.py` | `yolo26x.pt`, team path, 300, 25, 640, `excavator_detector_v3` | Training choices (see the comments in the file) |

Firmware settings (`.ino` files) only take effect after you **upload again** from the Arduino IDE.

---

## 10. Troubleshooting

| Symptom | Likely cause and fix |
|---|---|
| Camera Serial Monitor shows dots forever after `WiFi connecting` | Wrong Wi-Fi name or password, or the network is 5 GHz only. The ESP32 needs a **2.4 GHz** network. |
| `Camera init failed with error 0x...` | The camera ribbon cable is loose, the wrong board is selected in `board_config.h`, or PSRAM isn't enabled in the Tools menu. |
| Truck Serial Monitor shows `Error on init of VL sensor` and nothing else happens | The distance sensor isn't wired or powered correctly (SDA→23, SCL→22). The truck **won't run at all** until the sensor works. |
| Python: `ModuleNotFoundError: No module named 'serial'` (or `cv2`, `ultralytics`, `keyboard`) | The virtual environment isn't activated, or the libraries weren't installed. Activate it and redo 8.2 B. |
| `Could not open COM4` and a list of ports | Wrong COM port, the truck is off, or it isn't paired. Use the *outgoing* ESP32_BT port from the list. |
| `urllib.error.URLError` / timed out | The computer can't reach the camera. Check the address, and that the computer is on the **same Wi-Fi** as the camera. |
| `FileNotFoundError` / `No such file` mentioning `best.pt` | The model file is missing. See 8.2 C. Also make sure you started `main.py` from inside `py_server`. |
| `ValueError: invalid literal for int()` | You passed a decimal number as the padding (`main.py`) or sleep time (`collect.py`). Edit the value in the file instead (see 11). |
| The Receiver View window doesn't appear or freezes | `main.py` only prints when it sees the excavator, so the window waits until the excavator is in view. Check that the camera resolution is SXGA and the excavator is visible. |
| The truck turns the wrong way | Swap `"a"` and `"d"` in `receive.py`, or set a motor's offset to `-1` in `Dump_Truck.ino`. |
| The truck only twitches or stutters | Expected behaviour: it moves in short nudges between pictures. A faster AI computer makes it smoother. |
| `TOF: None` | The sensor had no fresh reading when asked. This is harmless now and then. If it happens constantly, check the sensor. |
| `torch.cuda.is_available()` prints `False` | The CPU-only version of PyTorch is installed, or the NVIDIA driver is old. Reinstall from pytorch.org (8.2 B) or update the graphics driver. |

---

## 11. Known limitations and quirks

These are honest notes about the project as it was handed over. Nothing below stops the main demo from working, but it's useful to know.

1. **The truck only turns; it doesn't drive towards the excavator.** The distance sensor is read and printed (`TOF:`), but the code never uses it to drive forward or back. Adding "drive forward with `w` if the distance is more than X mm" in `receive.py` would be the natural next step.
2. **The dump bed doesn't work.** Its motor broke. The `p` command is commented out in `Dump_Truck.ino`.
3. **The trained model isn't in the repository.** `.gitignore` excludes `runs/detect/`, which includes the `weights` folders. See 8.2 C.
4. **Command-line number bugs:**
   - In `main.py`, a padding given on the command line is read with `int()`, so `0.09` crashes.
   - `collect.py` has the same problem with its sleep time.
   - In `train.py`, a custom base model is only used if you *also* give a dataset path (it checks `len(sys.argv) > 2` instead of `> 1`).

   Workaround for all three: edit the values at the top of the files. Each spot has a comment in the code.
5. **`pyserial` was missing from `requirements.txt`.** It has now been added; `receive.py` needs it.
6. **Two separate photos per cycle.** `main.py` analyses one photo, and `receive.py` downloads a second one to draw on. If things move fast, the boxes can look slightly out of place. The steering itself uses the analysed photo.
7. **No excavator → no screen update.** `main.py` prints nothing when nothing is detected, so `receive.py` keeps waiting and the window freezes until the excavator reappears. The truck still stops safely thanks to its auto-brake.
8. **The distance request can pause the loop.** `receive.py` waits up to 1 second for a distance reply. If the sensor has nothing ready, the loop stalls briefly.
9. **Misleading leftover text:** `main.py` prints "Press 'q' in the display window to quit", but `main.py` has no window. Press **q** in `receive.py`'s window, or **Ctrl + C** in the terminal.
10. **`move_x` naming:** `"left"` means the excavator is *right* of centre (it needs to slide left in the picture). See [4.4](#44-the-steering-decision).
11. **The camera resolution resets** to 320×240 on every restart. Set it to SXGA on the control page each time (8.3 step 2).
12. **Manual drive mode is slower than it looks.** `send_bluetooth.py --drive` waits 0.25 s for a reply after each `w/a/s/d`, but the truck doesn't send one. So held keys are only re-sent about 3–4 times per second, and the truck can stutter.
13. **Hard-coded, machine-specific values:**
    - IP addresses,
    - the `COM4` port,
    - the `scp` destination in `collect.py`,
    - the dataset path in `train.py` and `data.yaml`,
    - the Wi-Fi name and **password** in `CameraWebServer.ino`.

    Change them for your setup. Don't publish a real Wi-Fi password.

---

## 12. Glossary

| Term | Meaning |
|---|---|
| **AI model** | A program that has learned a task from examples instead of being given step-by-step rules |
| **Arduino IDE** | A free program for writing firmware and uploading it to small boards such as the ESP32 |
| **Augmentation** | Creating extra training photos by slightly rotating or slanting existing ones |
| **Baud rate** | The speed of a serial connection, in bits per second (115200 here) |
| **Bounding box (bbox)** | A rectangle drawn around a detected object |
| **Bluetooth serial / SPP** | Using Bluetooth as if it were a cable that carries text back and forth |
| **Class** | A category the AI can recognise (here: arm and main body) |
| **COM port** | Windows' name for a serial connection, such as `COM4`. A paired Bluetooth device gets one. |
| **Confidence** | How sure the AI is about a detection, from 0 to 1 |
| **CUDA / GPU** | A **GPU** is a graphics card; NVIDIA's **CUDA** lets AI software use it to do calculations very fast |
| **Dataset** | The collection of labelled photos used to train the AI |
| **Epoch** | One full pass of training over every training photo |
| **ESP32** | A cheap, small computer chip with Wi-Fi and Bluetooth, used on both the truck and the camera |
| **Firmware** | A program stored on and run by a small device, starting automatically at power-on |
| **GPIO pin** | A numbered connection point on a chip board that can send or read electrical signals |
| **H-bridge / motor driver** | A chip that lets a small control signal switch a motor's power on, off or in reverse |
| **HTTP / web server** | The language of the web. A web server answers requests for addresses such as `/capture`. |
| **I2C** | A two-wire (data + clock) way for chips to talk to each other |
| **IP address** | A device's number on a network, e.g. `10.0.0.193` |
| **JPEG** | A common compressed photo format |
| **JSON** | A standard text format for structured data, e.g. `{"confidence": 0.9}` |
| **Label (labelling)** | The human-drawn boxes that tell the AI the right answers during training |
| **mAP, precision, recall** | Scores for how good a detector is (see [5.5](#55-reading-the-training-graphs)) |
| **Normalized coordinates** | Positions given as a fraction (0–1) of the picture's width or height |
| **Pipe (`\|`)** | A command-line symbol that feeds one program's output into another program |
| **PSRAM** | An extra memory chip; the camera needs it for large pictures |
| **PWM** | Pulse-width modulation: flicking power on and off very fast to control motor speed |
| **Python** | The programming language used for the computer-side programs |
| **Roboflow** | A website for labelling photos and exporting datasets |
| **SSH / scp** | **SSH** securely runs commands on another computer; **scp** securely copies files to one |
| **Serial Monitor** | The Arduino IDE window that shows text sent by a board over USB |
| **stdout / stdin / stderr** | A program's normal output, its input, and its separate error-message output |
| **Time-of-flight (ToF) sensor** | A sensor that measures distance by timing a light pulse's round trip |
| **Transfer learning** | Starting training from a model that already knows general things, instead of from scratch |
| **Tunnel (reverse SSH)** | Sending network traffic through an SSH connection, so one computer can reach a device on another computer's network |
| **Ultralytics** | The Python library that provides the YOLO models and training |
| **Validation set** | Photos kept out of training and used to grade the model |
| **Virtual environment (venv)** | A private, self-contained Python installation for one project |
| **Weights (`.pt` file)** | The learned numbers that make up a trained AI model |
| **YOLO** | "You Only Look Once", a fast family of object-detection AI models |

---

## 13. Project history and credits

Taken from the git history:

| Date (2026) | Milestone |
|---|---|
| 17 Apr | Project started |
| 18 Apr | `collect.py` written. First photo-collection session (282 photos). |
| 23 Apr | Second photo-collection session (280 photos) |
| 25 Apr | Dataset version 4 exported from Roboflow. Models v1–v3 trained. `main.py` gains normalized coordinates and left/right/center logic. `receive.py` created. |
| 26 Apr | Arduino test programs and the full dump-truck firmware added |
| 27 Apr | Auto-brake added to the truck. Keyboard drive mode added. `DumpTruck` class added so `receive.py` can steer the truck. |
| 29–30 Apr | Final changes; the centre "padding" was increased to 0.09 |

**Team (git authors):** Dillon Rose ("Pickle" / "DaPickle") and Nadeem Huang.

**Third-party code included:**
- Espressif's *CameraWebServer* example (Apache 2.0 licence)
- SparkFun's *TB6612FNG* Arduino library
- Code based on Adafruit's *VL53L1X* library example

The dataset is published on Roboflow Universe under CC BY 4.0.
