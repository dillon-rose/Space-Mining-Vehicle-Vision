/******************************************************************************
board_config.h  -  "WHICH CAMERA BOARD ARE WE USING?"
======================================================
Espressif's camera example supports many different camera boards, and each
one wires the camera to different pins. Exactly ONE line below must be
"switched on" (not starting with //) - the one for your board. For this
project that is CAMERA_MODEL_XIAO_ESP32S3 (the Seeed Studio XIAO ESP32S3
Sense). The chosen name is then used by camera_pins.h to look up the
correct pin numbers.
******************************************************************************/

// Include guard: makes sure this file is only read once per build.
#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

//
// WARNING!!! PSRAM IC required for UXGA resolution and high JPEG quality
//            Ensure ESP32 Wrover Module or other board with PSRAM is selected
//            Partial images will be transmitted if image exceeds buffer size
//
//            You must select partition scheme from the board menu that has at least 3MB APP space.
//            (PSRAM = an extra memory chip. The XIAO ESP32S3 Sense has one:
//             set Tools > PSRAM to "OPI PSRAM" in the Arduino IDE.)

// ===================
// Select camera model
// (remove the "//" in front of exactly one line; the rest stay commented out)
// ===================
//#define CAMERA_MODEL_WROVER_KIT // Has PSRAM
// #define CAMERA_MODEL_ESP_EYE  // Has PSRAM
//#define CAMERA_MODEL_ESP32S3_EYE // Has PSRAM
//#define CAMERA_MODEL_M5STACK_PSRAM // Has PSRAM
//#define CAMERA_MODEL_M5STACK_V2_PSRAM // M5Camera version B Has PSRAM
//#define CAMERA_MODEL_M5STACK_WIDE // Has PSRAM
//#define CAMERA_MODEL_M5STACK_ESP32CAM // No PSRAM
//#define CAMERA_MODEL_M5STACK_UNITCAM // No PSRAM
//#define CAMERA_MODEL_M5STACK_CAMS3_UNIT  // Has PSRAM
//#define CAMERA_MODEL_AI_THINKER // Has PSRAM
//#define CAMERA_MODEL_TTGO_T_JOURNAL // No PSRAM
#define CAMERA_MODEL_XIAO_ESP32S3 // Has PSRAM   <-- THE ONE THIS PROJECT USES
// ** Espressif Internal Boards **
//#define CAMERA_MODEL_ESP32_CAM_BOARD
//#define CAMERA_MODEL_ESP32S2_CAM_BOARD
//#define CAMERA_MODEL_ESP32S3_CAM_LCD
//#define CAMERA_MODEL_DFRobot_FireBeetle2_ESP32S3 // Has PSRAM
//#define CAMERA_MODEL_DFRobot_Romeo_ESP32S3 // Has PSRAM

// Now load the pin numbers for the model chosen above.
#include "camera_pins.h"

#endif  // BOARD_CONFIG_H
