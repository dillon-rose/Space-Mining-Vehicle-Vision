/******************************************************************************
Bluetooth.ino  -  BLUETOOTH "ECHO" TEST (a building block, not the final code)
==============================================================================

The "Arduino Drivers" folder holds three small test programs that were used
to get each piece of the dump truck working ON ITS OWN before everything was
combined into Dump_Truck/Dump_Truck.ino:
    Bluetooth/        <- this file: can the laptop talk to the ESP32?
    Distance_Sensor/  can the ESP32 read the laser distance sensor?
    Motors/           can the ESP32 spin the motors?

What this program does: it turns the ESP32 into a Bluetooth device called
"ESP32_BT". Whatever text the laptop sends, it prints to the USB Serial
Monitor and sends straight back (an "echo"). Use it together with
send_bluetooth.py in this folder. If what you type comes back to you, the
Bluetooth link works.
******************************************************************************/

#include <BluetoothSerial.h>   // comes with the ESP32 board package

// The Bluetooth serial object - a "wireless cable" to the laptop.
BluetoothSerial SerialBT;

// setup() runs once at power-on.
void setup() {
  // Start the USB serial connection so messages show in the Serial Monitor.
  Serial.begin(115200);

  // Start Bluetooth with device name
  SerialBT.begin("ESP32_BT");
  Serial.println("Bluetooth Started. Waiting for connection...");
}

// loop() runs over and over, forever.
void loop() {
  // Check if data is available over Bluetooth
  if (SerialBT.available()) {
    // Read the text up to the newline character that ends each message.
    String received = SerialBT.readStringUntil('\n');

    // Show it on the USB Serial Monitor.
    Serial.print("Received: ");
    Serial.println(received);

    // Send the same text back to the laptop (the "echo").
    SerialBT.println(received);
  }
}
