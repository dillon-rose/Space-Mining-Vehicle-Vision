/******************************************************************************
SparkFun_TB6612.cpp  -  HOW THE MOTOR-DRIVER HELPER LIBRARY WORKS
==================================================================
Original library: Michelle @ SparkFun Electronics, 8/20/16
https://github.com/sparkfun/SparkFun_TB6612FNG_Arduino_Library
(This copy is unchanged apart from the explanatory comments.)

This file contains the actual instructions behind each function listed in
SparkFun_TB6612.h. Read the header file first for an explanation of what the
TB6612FNG motor-driver chip is and how its IN1 / IN2 / PWM / STBY wires work.

Quick reference used throughout this file:
   digitalWrite(pin, HIGH/LOW)  -> switch a pin fully on or off
   analogWrite(pin, 0..255)     -> send a PWM "speed" signal (0 = off,
                                   255 = always on / full speed)
   pinMode(pin, OUTPUT)         -> declare that a pin sends signals out
   delay(ms)                    -> wait this many milliseconds
******************************************************************************/

#include "SparkFun_TB6612.h"
#include <Arduino.h>

// ----------------------------------------------------------------------------
// Constructor: runs when a Motor object is created. It stores which pins the
// motor uses and sets every one of them up as an output.
// ----------------------------------------------------------------------------
Motor::Motor(int In1pin, int In2pin, int PWMpin, int offset, int STBYpin)
{
  In1 = In1pin;
  In2 = In2pin;
  PWM = PWMpin;
  Standby = STBYpin;
  Offset = offset;

  pinMode(In1, OUTPUT);
  pinMode(In2, OUTPUT);
  pinMode(PWM, OUTPUT);
  pinMode(Standby, OUTPUT);
}

// ----------------------------------------------------------------------------
// drive(speed): wake the driver chip, then spin forward (positive speed) or
// backward (negative speed). Multiplying by Offset (1 or -1) flips the
// direction for motors that were wired the other way round.
// ----------------------------------------------------------------------------
void Motor::drive(int speed)
{
  digitalWrite(Standby, HIGH);
  speed = speed * Offset;
  if (speed>=0) fwd(speed);
  else rev(-speed);
}
// drive(speed, duration): same as above, then wait "duration" milliseconds.
// The motor keeps running afterwards until something else changes it.
void Motor::drive(int speed, int duration)
{
  drive(speed);
  delay(duration);
}

// ----------------------------------------------------------------------------
// fwd / rev: the low-level direction switches.
//   IN1 on + IN2 off = one direction, IN1 off + IN2 on = the other direction,
//   and the PWM pin sets how fast.
// ----------------------------------------------------------------------------
void Motor::fwd(int speed)
{
   digitalWrite(In1, HIGH);
   digitalWrite(In2, LOW);
   analogWrite(PWM, speed);

}

void Motor::rev(int speed)
{
   digitalWrite(In1, LOW);
   digitalWrite(In2, HIGH);
   analogWrite(PWM, speed);
}

// ----------------------------------------------------------------------------
// brake: both direction pins on and speed 0. This "short brake" makes the
// motor resist turning, so the vehicle stops quickly instead of rolling.
// ----------------------------------------------------------------------------
void Motor::brake()
{
   digitalWrite(In1, HIGH);
   digitalWrite(In2, HIGH);
   analogWrite(PWM,0);
}

// standby: put the whole driver chip to sleep (both of its motors stop).
// The next call to drive() wakes it up again.
void Motor::standby()
{
   digitalWrite(Standby, LOW);
}

// ----------------------------------------------------------------------------
// Two-motor helpers
// ----------------------------------------------------------------------------

// forward: both motors at the same speed (negative speed = backwards).
void forward(Motor motor1, Motor motor2, int speed)
{
	motor1.drive(speed);
	motor2.drive(speed);
}
// forward with no speed given: full speed (DEFAULTSPEED = 255).
void forward(Motor motor1, Motor motor2)
{
	motor1.drive(DEFAULTSPEED);
	motor2.drive(DEFAULTSPEED);
}


// back: both motors backwards. abs() removes any minus sign first, so a
// positive or negative speed both mean "backwards".
void back(Motor motor1, Motor motor2, int speed)
{
	int temp = abs(speed);
	motor1.drive(-temp);
	motor2.drive(-temp);
}
// back with no speed given: full speed backwards.
void back(Motor motor1, Motor motor2)
{
	motor1.drive(-DEFAULTSPEED);
	motor2.drive(-DEFAULTSPEED);
}
// left: spin on the spot to the left - left side backwards, right side
// forwards, each at HALF the requested speed (speed 90 -> 45 per side).
void left(Motor left, Motor right, int speed)
{
	int temp = abs(speed)/2;
	left.drive(-temp);
	right.drive(temp);

}


// right: the mirror image - left side forwards, right side backwards,
// each at half the requested speed.
void right(Motor left, Motor right, int speed)
{
	int temp = abs(speed)/2;
	left.drive(temp);
	right.drive(-temp);

}
// brake: brake both motors.
void brake(Motor motor1, Motor motor2)
{
	motor1.brake();
	motor2.brake();
}
