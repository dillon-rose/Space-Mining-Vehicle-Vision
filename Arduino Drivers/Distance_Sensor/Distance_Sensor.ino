/******************************************************************************
Distance_Sensor.ino  -  LASER DISTANCE SENSOR TEST (a building block)
=====================================================================

Tests the VL53L1X "time-of-flight" (ToF) distance sensor on its own. The
sensor sends out a pulse of invisible infrared laser light and measures how
long it takes to bounce back. Light travels at a known speed, so the time
tells it the distance (it works up to roughly 4 metres).

What this program does: measures the distance over and over and prints it,
e.g. "Distance: 412 mm", in the Arduino IDE's Serial Monitor (set it to
115200 baud). Wave your hand in front of the sensor to see the number change.

This code is based on the example that comes with Adafruit's VL53L1X library
(install "Adafruit_VL53L1X" from Tools > Manage Libraries). The same setup
code was later copied into Dump_Truck/Dump_Truck.ino.

Wiring: sensor SDA -> ESP32 pin 23, SCL -> pin 22, plus power (VIN) and ground.
******************************************************************************/

#include "Adafruit_VL53L1X.h"

// The sensor has two optional extra wires (an interrupt pin and a shutdown
// pin). We don't use them, so they are set to -1 ("not connected").
#define IRQ_PIN -1
#define XSHUT_PIN -1

// Create the object that represents the sensor.
Adafruit_VL53L1X vl53 = Adafruit_VL53L1X(XSHUT_PIN, IRQ_PIN);

// setup() runs once at power-on.
void setup() {
  // Start the USB serial connection and wait until it is ready.
  Serial.begin(115200);
  while (!Serial) delay(10);

  Serial.println(F("Adafruit VL53L1X sensor demo"));

  // Start the I2C two-wire bus on pins 23 (SDA, data) and 22 (SCL, clock).
  Wire.begin(23, 22);
  // Connect to the sensor at its I2C address 0x29. If it doesn't answer,
  // print the error and stop here forever (check the wiring).
  if (! vl53.begin(0x29, &Wire)) {
    Serial.print(F("Error on init of VL sensor: "));
    Serial.println(vl53.vl_status);
    while (1)       delay(10);
  }
  Serial.println(F("VL53L1X sensor OK!"));

  // Print the sensor's ID number as a sanity check.
  Serial.print(F("Sensor ID: 0x"));
  Serial.println(vl53.sensorID(), HEX);

  // Start continuous measuring. Stop here forever if it fails.
  if (! vl53.startRanging()) {
    Serial.print(F("Couldn't start ranging: "));
    Serial.println(vl53.vl_status);
    while (1)       delay(10);
  }
  Serial.println(F("Ranging started"));

  // How long each measurement takes. Longer = more accurate but slower.
  // Valid timing budgets: 15, 20, 33, 50, 100, 200 and 500ms!
  vl53.setTimingBudget(50);
  Serial.print(F("Timing budget (ms): "));
  Serial.println(vl53.getTimingBudget());

  /*
  // Unused options from the library's example (left disabled):
  vl.VL53L1X_SetDistanceThreshold(100, 300, 3, 1);
  vl.VL53L1X_SetInterruptPolarity(0);
  */
}

// loop() runs over and over, forever.
void loop() {
  int16_t distance;

  // Is a new measurement ready yet?
  if (vl53.dataReady()) {
    // new measurement for the taking!
    distance = vl53.distance();
    if (distance == -1) {
      // something went wrong! Print the error code and try again next loop.
      Serial.print(F("Couldn't get distance: "));
      Serial.println(vl53.vl_status);
      return;
    }
    // Print the distance in millimetres.
    Serial.print(F("Distance: "));
    Serial.print(distance);
    Serial.println(" mm");

    // data is read out, time for another reading!
    vl53.clearInterrupt();
  }
}
