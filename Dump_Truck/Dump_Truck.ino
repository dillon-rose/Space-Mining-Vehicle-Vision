/******************************************************************************
Dump_Truck.ino  -  THE PROGRAM THAT RUNS ON THE DUMP TRUCK ITSELF
==================================================================

This is "firmware": a program uploaded (using the Arduino IDE) onto the small
computer inside the dump truck - an ESP32 microcontroller board. It runs
automatically every time the truck is switched on.

Its job is simple: listen for one-letter commands arriving over Bluetooth
from the laptop, and act on them.

  Command | What the truck does
  --------+---------------------------------------------------------------
    "w"   | drive forward  (both sides forward, speed 50 out of 255)
    "s"   | drive backward (both sides backward, speed 50 out of 255)
    "a"   | spin left on the spot  (sides turn in opposite directions)
    "d"   | spin right on the spot (sides turn in opposite directions)
    "t"   | measure the distance to whatever is in front of the truck and
          | send the answer back, in millimetres, e.g. "412"
    "p"   | (disabled) tip the dump bed and lower it again - the motor broke

SAFETY: every movement continues until 200 milliseconds (0.2 s) pass without
any new command; then the motors brake automatically. So if the laptop
crashes, the Bluetooth link drops or the excavator leaves the picture, the
truck stops by itself instead of driving away.

Hardware connected to this ESP32 (see the README for wiring tables):
  * Two TB6612FNG motor-driver boards. A motor driver is a "power switch"
    that lets the tiny ESP32 control big, power-hungry motors.
      - Driver 1, channel A -> motor1 (one side of the truck)
      - Driver 1, channel B -> motor2 (the other side of the truck)
      - Driver 2, channel A -> motor3 (the dump-bed tipping motor)
  * A VL53L1X "time-of-flight" distance sensor. It fires an invisible laser
    pulse and times how long the reflection takes to come back.

Libraries needed (Arduino IDE > Tools > Manage Libraries):
  * "Adafruit_VL53L1X" by Adafruit
  * SparkFun_TB6612 is already included in this folder
  * BluetoothSerial comes with the ESP32 board package (the board must be a
    classic ESP32 - the S2/S3/C3 chips do not have classic Bluetooth)
******************************************************************************/

#include <SparkFun_TB6612.h>    // motor-driver helper code (the .h/.cpp files in this folder)
#include <BluetoothSerial.h>    // lets the ESP32 act as a Bluetooth "serial port"
#include <Adafruit_VL53L1X.h>   // talks to the laser distance sensor

// ----------------------------------------------------------------------------
// Motor driver pins
// "#define NAME number" just gives a pin number a readable name. Each number is
// a GPIO pin (a numbered metal leg on the ESP32 board) that a wire from the
// motor driver is connected to.
//   xIN1 / xIN2 : two "direction" wires per motor. Which one is on decides
//                 whether the motor spins forwards or backwards.
//   PWMx        : the "speed" wire. PWM (pulse-width modulation) switches the
//                 power on and off thousands of times a second; the longer it
//                 is on each time, the faster the motor spins.
//   STBY        : the "standby" wire. It must be on (HIGH) for the driver to
//                 work at all. Driver 1 uses STBY, driver 2 uses STBYC.
// A = motor1, B = motor2, C = motor3.
// ----------------------------------------------------------------------------
#define AIN1 27
#define BIN1 15
#define CIN1 19
#define AIN2 12
#define BIN2 32
#define CIN2 18
#define PWMA 13
#define PWMB 14
#define PWMC 5
#define STBY 33
#define STBYC 21

// ----------------------------------------------------------------------------
// Motor direction fix-ups (must be 1 or -1).
// If a motor was wired "backwards" and spins the wrong way, change its value
// to -1 instead of re-soldering wires.
// ----------------------------------------------------------------------------
const int offsetA = 1;
const int offsetB = 1;
const int offsetC = 1;
// Speed for the dump-bed motor (only used by the disabled "p" command).
// Speeds range from -255 (full reverse) to 255 (full forward).
int cSpeed = 150;

// ----------------------------------------------------------------------------
// Create one "Motor" object per motor, telling it which pins it uses.
// ----------------------------------------------------------------------------
Motor motor1 = Motor(AIN1, AIN2, PWMA, offsetA, STBY);
Motor motor2 = Motor(BIN1, BIN2, PWMB, offsetB, STBY);
Motor motor3 = Motor(CIN1, CIN2, PWMC, offsetC, STBYC);

// Create distance (time of flight) sensor object
Adafruit_VL53L1X vl53 = Adafruit_VL53L1X();

// Create the Bluetooth serial object (our "wireless cable" to the laptop)
BluetoothSerial SerialBT;

// ----------------------------------------------------------------------------
// Variables for the safety auto-brake timer.
//   curr_time  : the time right now (milliseconds since the ESP32 started)
//   prev_time  : the time the last command arrived
//   time_flag  : true while the motors might be moving and still need braking
//                (stops us from sending "brake" over and over)
// ----------------------------------------------------------------------------
unsigned long curr_time, prev_time;
bool time_flag = false;

// ============================================================================
// setup() runs ONCE, right after the truck is switched on or reset.
// ============================================================================
void setup() {
  // Start the USB serial connection (115200 bits per second) so messages can
  // be read in the Arduino IDE's Serial Monitor while plugged in by USB.
  Serial.begin(115200);
  // Start Bluetooth. The truck will appear as "ESP32_BT" when you search for
  // Bluetooth devices on the laptop.
  SerialBT.begin("ESP32_BT");
  Serial.println("Bluetooth Started. Waiting for connection...");

  // Start I2C - a two-wire "language" chips use to talk to each other.
  // The distance sensor's SDA (data) wire is on pin 23, SCL (clock) on pin 22.
  Wire.begin(23, 22);  // SDA, SCL
  // Connect to the distance sensor at its address 0x29 (its "house number"
  // on the I2C wires). If it doesn't answer, print the error and freeze here
  // forever (the "while (1)" loop never ends) - check the wiring and restart.
  if (!vl53.begin(0x29, &Wire)) {
    Serial.print(F("Error on init of VL sensor: "));
    Serial.println(vl53.vl_status);
    while (1) delay(10);
  }
  Serial.println(F("VL53L1X sensor OK!"));

  // Print the sensor's ID number (shown in hexadecimal) as a sanity check.
  Serial.print(F("Sensor ID: 0x"));
  Serial.println(vl53.sensorID(), HEX);

  // Tell the sensor to start measuring continuously. Freeze if it refuses.
  if (!vl53.startRanging()) {
    Serial.print(F("Couldn't start ranging: "));
    Serial.println(vl53.vl_status);
    while (1) delay(10);
  }
  Serial.println(F("Ranging started"));

  // How long the sensor spends on each measurement. Longer = more accurate
  // but slower. 50 ms gives up to ~20 readings per second.
  // Valid timing budgets: 15, 20, 33, 50, 100, 200 and 500ms
  vl53.setTimingBudget(50);
  Serial.print(F("Timing budget (ms): "));
  Serial.println(vl53.getTimingBudget());

  // Narrow the sensor's field of view. Its "eye" is a 16x16 grid of light
  // detectors; using only the middle 4x4 makes it look at a narrow cone
  // straight ahead, so it measures the thing in front rather than the floor
  // or walls off to the side.
  vl53.VL53L1X_SetROI(4, 4);
  /*
  // Unused options from the library's example (left disabled):
  vl.VL53L1X_SetDistanceThreshold(100, 300, 3, 1);
  vl.VL53L1X_SetInterruptPolarity(0);
  */

  // Start the auto-brake timer from "now".
  prev_time = millis();
}


// ============================================================================
// loop() runs over and over again, forever, thousands of times per second.
// ============================================================================
void loop() {
  // ---- Safety auto-brake --------------------------------------------------
  // If more than 200 ms have passed since the last command and we haven't
  // braked yet, stop the two drive motors.
  curr_time = millis();
  if (curr_time - prev_time > 200 && time_flag) {
    brake(motor1, motor2);
    time_flag = false;
  }

  // ---- Handle a new command, if one has arrived over Bluetooth -------------
  if (SerialBT.available()) {
    // Restart the auto-brake timer: a command just arrived.
    prev_time = millis();
    time_flag = true;

    // Read every command waiting in the queue, keeping only the LAST one.
    // If several commands piled up, we skip straight to the newest so the
    // truck never lags behind what the laptop wants. Each command ends with
    // a newline character ('\n').
    String received;
    while (SerialBT.available()) {
      received = SerialBT.readStringUntil('\n');
    }

    // Show the command in the Serial Monitor (handy for debugging over USB).
    Serial.print("Received: ");
    Serial.println(received);
    // SerialBT.println(received);   // (old behaviour: echo the command back)

    // ---- Act on the command ----
    // forward/back/left/right come from SparkFun_TB6612. The numbers are the
    // speed (out of 255). left/right halve their speed internally, so turning
    // uses 45 per side. For left()/right() the first motor named is treated as
    // the LEFT side of the truck, which is why motor2 comes first.
    if (received == "w") {
      forward(motor1, motor2, 50);
    } else if (received == "s") {
      back(motor1, motor2, 50);
    } else if (received == "a") {
      left(motor2, motor1, 90);
    } else if (received == "d") {
      right(motor2, motor1, 90);
    }
    // ---- "p": dump the load (DISABLED) ----
    // Would run the dump-bed motor one way for 2.75 s (tip the bed up), brake,
    // wait 0.25 s, then run it the other way for 2.75 s (lower it again).
    // Kept here for reference; remove the "//" to re-enable it.
    // // Motor broke, can no longer use this code :(
    // else if(received == "p") {
    //   cSpeed *= -1;
    //   motor3.drive(cSpeed, 2750);
    //   motor3.brake();
    //   delay(250);
    //   cSpeed *= -1;
    //   motor3.drive(cSpeed, 2750);
    //   motor3.brake();
    // }
    // ---- "t": measure distance and reply ----
    else if (received == "t") {
      int16_t distance;
      // Only reply if the sensor has a fresh measurement ready. If it
      // doesn't, nothing is sent back and the laptop's request times out
      // (receive.py then prints "TOF: None").
      if (vl53.dataReady()) {
        // new measurement for the taking!
        distance = vl53.distance();
        if (distance == -1) {
          // something went wrong! Report it over USB only and give up on
          // this request.
          Serial.print(F("Couldn't get distance: "));
          Serial.println(vl53.vl_status);
          //SerialBT.println(-1);
          return;
        }
        // Print it over USB, and send just the number over Bluetooth.
        Serial.print(F("Distance: "));
        Serial.print(distance);
        Serial.println(" mm");
        SerialBT.println(distance);

        // Tell the sensor we've read this value so it can take the next one.
        vl53.clearInterrupt();
      }
    }
  }
}
