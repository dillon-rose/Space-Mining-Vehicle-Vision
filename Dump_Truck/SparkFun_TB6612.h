/******************************************************************************
SparkFun_TB6612.h  -  THE "MENU" OF THE MOTOR-DRIVER HELPER LIBRARY
====================================================================
Original library: Michelle @ SparkFun Electronics, 8/20/16
https://github.com/sparkfun/SparkFun_TB6612FNG_Arduino_Library
(This copy is unchanged apart from the explanatory comments.)

WHAT IS A ".h" FILE?
  A "header" file lists what a library offers (its functions and their
  inputs) without the details of how they work. The details live in the
  matching ".cpp" file (SparkFun_TB6612.cpp). Any program that writes
  #include <SparkFun_TB6612.h> can then use everything listed here.

WHAT IS THE TB6612FNG?
  A small chip ("motor driver" / "dual H-bridge") that sits between the
  ESP32 and the motors. The ESP32's pins can only supply a tiny trickle of
  electricity - far too little to spin a motor - so the ESP32 sends small
  control signals to the TB6612, and the TB6612 switches the big battery
  current to the motors. One chip controls two motors (channels A and B).
  For each motor it needs three control wires:
     IN1 + IN2 : direction   (IN1 on & IN2 off = one way, the reverse = the
                              other way, both on = brake)
     PWM       : speed       (a rapidly flickering on/off signal; more "on"
                              time = faster)
  plus one shared STBY (standby) wire that must be on for the chip to work.

This copy of the library is used by Dump_Truck.ino and by
Arduino Drivers/Motors/Motors.ino (each folder has its own identical copy
because the Arduino IDE only looks inside the sketch's own folder).
******************************************************************************/


// "Include guard": if this file is accidentally included twice, the second
// copy is skipped (everything up to #endif at the bottom is only read once).
#ifndef SPARKFUN_TB6612_h
#define SPARKFUN_TB6612_h

// Basic Arduino definitions (HIGH, LOW, pinMode, ...).
#include <Arduino.h>

//used in some functions so you don't have to send a speed
// (255 is the maximum = full speed)
#define DEFAULTSPEED 255



// ----------------------------------------------------------------------------
// The Motor "class": a blueprint describing one motor. Each motor in a
// program (motor1, motor2, ...) is an object made from this blueprint and
// remembers which pins it is wired to.
// ----------------------------------------------------------------------------
class Motor
{
  // "public" = things any program can use.
  public:
    // Constructor. Mainly sets up pins.
    // In1pin/In2pin = direction pins, PWMpin = speed pin,
    // offset = 1 or -1 (use -1 to flip a motor that spins the wrong way),
    // STBYpin = the driver chip's standby pin.
    Motor(int In1pin, int In2pin, int PWMpin, int offset, int STBYpin);

    // Drive in direction given by sign, at speed given by magnitude of the
	//parameter. (e.g. 100 = forward at 100/255, -100 = backward at 100/255)
    void drive(int speed);

	// drive(), but with a delay(duration): keeps going for "duration"
	// milliseconds before the program continues. (It does NOT stop the motor
	// afterwards - call brake() for that.)
    void drive(int speed, int duration);

	//currently not implemented
    //void stop();           // Stop motors, but allow them to coast to a halt.
    //void coast();          // Stop motors, but allow them to coast to a halt.

	//Stops motor by setting both input pins high
    void brake();

	//set the chip to standby mode.  The drive function takes it out of standby
	//(forward, back, left, and right all call drive)
	void standby();

  // "private" = internal details only the Motor itself uses.
  private:
    //variables for the 2 inputs, PWM input, Offset value, and the Standby pin
	int In1, In2, PWM, Offset,Standby;

	//private functions that spin the motor CC and CCW
	// (one direction and the other)
	void fwd(int speed);
	void rev(int speed);


};

// ----------------------------------------------------------------------------
// Helper functions that control TWO motors at once (one per side of a
// vehicle). Several have two versions: with and without a speed value.
// ----------------------------------------------------------------------------

//Takes 2 motors and goes forward, if it does not go forward adjust offset
//values until it does.  These will also take a negative number and go backwards
//There is also an optional speed input, if speed is not used, the function will
//use the DEFAULTSPEED constant.
void forward(Motor motor1, Motor motor2, int speed);
void forward(Motor motor1, Motor motor2);

//Similar to forward, will take 2 motors and go backwards.  This will take either
//a positive or negative number and will go backwards either way.  Once again the
//speed input is optional and will use DEFAULTSPEED if it is not defined.
void back(Motor motor1, Motor motor2, int speed);
void back(Motor motor1, Motor motor2);

//Left and right take 2 motors, and it is important the order they are sent.
//The left motor should be on the left side of the bot.  These functions
//also take a speed value (which is halved internally - see the .cpp file).
//They spin the two sides in opposite directions so the vehicle turns on
//the spot, like a tank.
void left(Motor left, Motor right, int speed);
void right(Motor left, Motor right, int speed);

//This function takes 2 motors and and brakes them
void brake(Motor motor1, Motor motor2);










// End of the include guard started at the top of the file.
#endif
