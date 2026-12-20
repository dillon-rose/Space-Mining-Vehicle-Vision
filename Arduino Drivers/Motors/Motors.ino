/******************************************************************************
Motors.ino  -  MOTOR TEST (a building block)
============================================

Tests the two drive motors and the TB6612FNG motor-driver board on their own.
It is based on SparkFun's example for their TB6612 library (the
SparkFun_TB6612.h / .cpp files in this folder).

What it does: runs a fixed routine over and over, printing each step to the
Serial Monitor (9600 baud):
   1. motor1 alone: forward 5 s, backward 5 s, brake, pause 1 s
   2. motor2 alone: forward 5 s, backward 5 s, brake, pause 1 s
   3. both forward 5 s
   4. both backward 5 s
   5. brake 5 s
   6. spin one way 5 s, spin the other way 5 s
   7. brake 5 s, then start again
Put the truck on a stand (wheels off the ground) before running this!

Speed values go from -255 (full speed backwards) to 255 (full speed
forwards); this test uses a gentle 50.

The pin numbers below are the same ones used in Dump_Truck/Dump_Truck.ino.
******************************************************************************/

#include <SparkFun_TB6612.h>

// Pins for all inputs, keep in mind the PWM defines must be on PWM pins
// (on the ESP32 almost every pin can do PWM).
// IN1/IN2 choose the direction, PWM sets the speed, STBY must be on for the
// driver to work. (The original SparkFun comment mentioned their "Redbot"
// robot; that doesn't apply here.)
#define AIN1 27
#define BIN1 15
#define AIN2 12
#define BIN2 32
#define PWMA 13
#define PWMB 14
#define STBY 33

// these constants are used to allow you to make your motor configuration
// line up with function names like forward.  Value can be 1 or -1
// (use -1 for a motor that spins the wrong way).
const int offsetA = 1;
const int offsetB = 1;

// Initializing motors.  The library will allow you to initialize as many
// motors as you have memory for.  If you are using functions like forward
// that take 2 motors as arguements you can either write new functions or
// call the function more than once.
Motor motor1 = Motor(AIN1, AIN2, PWMA, offsetA, STBY);
Motor motor2 = Motor(BIN1, BIN2, PWMB, offsetB, STBY);

// setup() runs once at power-on: start the USB serial link at 9600 baud.
void setup()
{
 Serial.begin(9600);
}


// loop() runs the test routine over and over, forever.
void loop()
{
   // --- Step 1: motor1 on its own ------------------------------------------
   //Use of the drive function which takes as arguements the speed
   //and optional duration (in milliseconds; 5000 = 5 seconds).  A negative
   //speed will cause it to go backwards.  Speed can be from -255 to 255.
   //Also use of the brake function which takes no arguements.
   Serial.println("Right Side Drive Test");
   Serial.println("Forward");
   motor1.drive(50,5000);
   Serial.println("Backward");
   motor1.drive(-50,5000);
   motor1.brake();
   delay(1000);

   // --- Step 2: motor2 on its own ------------------------------------------
   Serial.println("Left Side Drive Test");
   Serial.println("Forward");
   motor2.drive(50,5000);
   Serial.println("Backward");
   motor2.drive(-50,5000);
   motor2.brake();
   delay(1000);

   // --- Step 3: both motors forward ----------------------------------------
   //Use of the forward function, which takes as arguements two motors
   //and optionally a speed.  If a negative number is used for speed
   //it will go backwards
   Serial.println("Forward Drive Test");
   forward(motor1, motor2, 50);
   delay(5000);

   // --- Step 4: both motors backward ---------------------------------------
   //Use of the back function, which takes as arguments two motors
   //and optionally a speed.  Either a positive number or a negative
   //number for speed will cause it to go backwards
   Serial.println("Backward Drive Test");
   back(motor1, motor2, -50);
   delay(5000);

   // --- Step 5: stop -------------------------------------------------------
   //Use of the brake function which takes as arguments two motors.
   //Note that functions do not stop motors on their own.
   brake(motor1, motor2);
   delay(5000);

   // --- Step 6: spin on the spot, one way then the other -------------------
   //Use of the left and right functions which take as arguements two
   //motors and a speed.  This function turns both motors to move in
   //the appropriate direction.  For turning a single motor use drive.
   // Note: left()/right() expect the LEFT-side motor first. motor1 is the
   // right side (see the prints above), so here the "left" test actually
   // spins right and vice versa. Dump_Truck.ino passes motor2 first instead.
  Serial.println("Drive left test");
   left(motor1, motor2, 50);
   delay(5000);
   Serial.println("Drive right test");
   right(motor1, motor2, 50);
   delay(5000);

   // --- Step 7: stop, then the whole routine repeats -----------------------
   //Use of brake again.
   brake(motor1, motor2);
   delay(5000);

}
