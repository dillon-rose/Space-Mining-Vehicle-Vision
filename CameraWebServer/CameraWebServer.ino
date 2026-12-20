/******************************************************************************
CameraWebServer.ino  -  THE PROGRAM THAT RUNS ON THE CAMERA
============================================================

The camera on the dump truck is a tiny Wi-Fi computer with a camera attached:
a "Seeed Studio XIAO ESP32S3 Sense" board. This program (firmware) is uploaded
to it with the Arduino IDE. When switched on, it:
  1. switches on and configures the camera chip,
  2. joins the Wi-Fi network named below,
  3. starts a tiny web server (a mini website), and
  4. prints its address to the Serial Monitor, e.g.
         Camera Ready! Use 'http://10.0.0.193' to connect
From then on, any computer on the same Wi-Fi network can get pictures from it:
   http://<address>/          a control web page with a live view and
                              sliders for resolution, brightness, etc.
   http://<address>/capture   ONE photo (JPEG). This is what our Python
                              scripts (main.py, receive.py, collect.py) use.
   http://<address>:81/stream a continuous live video stream (note the :81)
(The web-server details live in app_httpd.cpp.)

This is Espressif's standard "CameraWebServer" example (Espressif makes the
ESP32 chip; it ships with the ESP32 board package under File > Examples >
ESP32 > Camera). The project's only changes are choosing the XIAO ESP32S3
camera in board_config.h and entering Wi-Fi details below.

Arduino IDE settings for the XIAO ESP32S3 Sense (Tools menu):
   Board:            "XIAO_ESP32S3"
   PSRAM:            "OPI PSRAM"   (PSRAM = extra memory needed for big photos)
   Partition Scheme: one with at least 3 MB for the app (e.g. "Huge APP");
                     the partitions.csv file in this folder is such a layout.
******************************************************************************/

#include <Arduino.h>
#include "esp_camera.h"   // Espressif's camera driver
#include <WiFi.h>         // Wi-Fi support

// ===========================
// Select camera model in board_config.h
// (it also pulls in camera_pins.h, which says which chip pin is wired to
//  which camera wire for that model)
// ===========================
#include "board_config.h"

// ===========================
// Enter your WiFi credentials
// The camera joins this network. The computer running the Python scripts
// must be on the SAME network. During the project a phone hotspot was used
// so the system could be taken anywhere. Replace both values with your own
// network name (ssid) and password, then re-upload.
// ===========================
const char *ssid = "Samsung Galaxy S7 edge 9862";
const char *password = "Irispup123";

// These two functions are written in app_httpd.cpp; declaring them here lets
// this file call them.
void startCameraServer();
void setupLedFlash();

// ============================================================================
// setup() runs once at power-on.
// ============================================================================
void setup() {
  // Start the USB serial link so status messages appear in the Serial Monitor
  // (set it to 115200 baud). setDebugOutput adds extra system messages.
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  Serial.println();

  // ---- Describe the camera hardware to the camera driver -----------------
  // "config" is a form we fill in: which pins the camera is on, how fast to
  // run it, and what kind of pictures we want.
  camera_config_t config;
  // The camera needs a clock signal; these pick which internal timer makes it.
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  // The 8 data wires (D0-D7) the picture is sent over, one byte at a time.
  // The pin numbers come from camera_pins.h for the model chosen above.
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  // Timing wires: clock in (XCLK), pixel clock (PCLK), and the "new frame"
  // (VSYNC) and "new row" (HREF) signals.
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  // The two "settings" wires (SCCB, similar to I2C) used to configure the
  // camera chip (brightness, resolution, ...).
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  // Power-down and reset wires (-1 on boards that don't have them).
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  // Run the camera's clock at 20 MHz (20 million ticks per second).
  config.xclk_freq_hz = 20000000;
  // Reserve memory for the largest picture size: UXGA = 1600 x 1200 pixels.
  config.frame_size = FRAMESIZE_UXGA;
  // Have the camera itself compress pictures to JPEG (small files, fast to send).
  config.pixel_format = PIXFORMAT_JPEG;  // for streaming
  //config.pixel_format = PIXFORMAT_RGB565; // for face detection/recognition
  // Only take a new picture when the previous one has been used.
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  // Store pictures in PSRAM (the extra memory chip).
  config.fb_location = CAMERA_FB_IN_PSRAM;
  // JPEG quality: 0-63, LOWER number = BETTER quality (bigger file).
  config.jpeg_quality = 12;
  // How many picture "slots" (frame buffers) to keep in memory.
  config.fb_count = 1;

  // if PSRAM IC present, init with UXGA resolution and higher JPEG quality
  //                      for larger pre-allocated frame buffer.
  if (config.pixel_format == PIXFORMAT_JPEG) {
    if (psramFound()) {
      // Plenty of memory: better quality, two slots, and always hand out the
      // NEWEST picture (so photos are never stale - important for us).
      config.jpeg_quality = 10;
      config.fb_count = 2;
      config.grab_mode = CAMERA_GRAB_LATEST;
    } else {
      // Limit the frame size when PSRAM is not available
      // (SVGA = 800 x 600, stored in the chip's small built-in memory).
      config.frame_size = FRAMESIZE_SVGA;
      config.fb_location = CAMERA_FB_IN_DRAM;
    }
  } else {
    // Best option for face detection/recognition (not used by this project)
    config.frame_size = FRAMESIZE_240X240;
#if CONFIG_IDF_TARGET_ESP32S3
    config.fb_count = 2;
#endif
  }

  // Board-specific fix for the ESP-EYE board only (ignored for our XIAO).
#if defined(CAMERA_MODEL_ESP_EYE)
  pinMode(13, INPUT_PULLUP);
  pinMode(14, INPUT_PULLUP);
#endif

  // ---- Switch the camera on with the settings above ----------------------
  // If this fails (e.g. ribbon cable loose, wrong model selected), print the
  // error code and stop setting up.
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    return;
  }

  // ---- Fine-tune the picture -----------------------------------------------
  // "s" gives access to the camera sensor's adjustable settings.
  sensor_t *s = esp_camera_sensor_get();
  // initial sensors are flipped vertically and colors are a bit saturated
  // (only applies to the OV3660 camera chip)
  if (s->id.PID == OV3660_PID) {
    s->set_vflip(s, 1);        // flip it back
    s->set_brightness(s, 1);   // up the brightness just a bit
    s->set_saturation(s, -2);  // lower the saturation
  }
  // drop down frame size for higher initial frame rate
  // QVGA = 320 x 240 pixels. You can raise the resolution afterwards from the
  // control web page (http://<address>/). NOTE: the training photos for this
  // project were 1280 x 1024 (SXGA), so that is the size to pick there.
  if (config.pixel_format == PIXFORMAT_JPEG) {
    s->set_framesize(s, FRAMESIZE_QVGA);
  }

  // Mirror/flip fixes for specific other camera boards (ignored for the XIAO).
#if defined(CAMERA_MODEL_M5STACK_WIDE) || defined(CAMERA_MODEL_M5STACK_ESP32CAM)
  s->set_vflip(s, 1);
  s->set_hmirror(s, 1);
#endif

#if defined(CAMERA_MODEL_ESP32S3_EYE)
  s->set_vflip(s, 1);
#endif

// Setup LED FLash if LED pin is defined in camera_pins.h
// (the XIAO has no flash LED, so this is skipped)
#if defined(LED_GPIO_NUM)
  setupLedFlash();
#endif

  // ---- Join the Wi-Fi network ------------------------------------------------
  WiFi.begin(ssid, password);
  // Keep Wi-Fi fully awake (power saving would make pictures arrive slowly).
  WiFi.setSleep(false);

  // Wait, printing a dot every half second, until connected. If the dots go
  // on forever, the network name or password is wrong or out of range.
  Serial.print("WiFi connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.println("WiFi connected");

  // ---- Start the web server (see app_httpd.cpp) -----------------------------
  startCameraServer();

  // Print the address to use. Put this address into STREAM_URL in the Python
  // scripts, followed by /capture.
  Serial.print("Camera Ready! Use 'http://");
  Serial.print(WiFi.localIP());
  Serial.println("' to connect");
}

// ============================================================================
// loop() normally runs over and over. Here it has nothing to do.
// ============================================================================
void loop() {
  // Do nothing. Everything is done in another task by the web server
  // (the web server runs in the background on its own). Sleep 10 seconds.
  delay(10000);
}
