#pragma once

#include <Arduino.h>

/*
  Camera pin presets.

  The board in the photo is marked "ESP32-S3-CAM HW-679 Mod.1". Public pinout
  documentation for this exact board is sparse, so the default HW679 preset uses
  the most common ESP32-S3 + OV2640 wiring used by several small S3-CAM modules.

  If Serial Monitor prints "Camera init failed", edit only this file and try a
  different preset or enter the GPIOs printed/supplied by your seller.
*/

#if defined(CAMERA_MODEL_HW679)

#define CAMERA_PIN_PWDN -1
#define CAMERA_PIN_RESET -1
#define CAMERA_PIN_XCLK 15
#define CAMERA_PIN_SIOD 4
#define CAMERA_PIN_SIOC 5

#define CAMERA_PIN_Y9 16
#define CAMERA_PIN_Y8 17
#define CAMERA_PIN_Y7 18
#define CAMERA_PIN_Y6 12
#define CAMERA_PIN_Y5 10
#define CAMERA_PIN_Y4 8
#define CAMERA_PIN_Y3 9
#define CAMERA_PIN_Y2 11
#define CAMERA_PIN_VSYNC 6
#define CAMERA_PIN_HREF 7
#define CAMERA_PIN_PCLK 13

#define CAMERA_PINSET_NAME "HW-679 candidate / common ESP32-S3 OV2640"

#elif defined(CAMERA_MODEL_S3_CAM_LCD)

#define CAMERA_PIN_PWDN -1
#define CAMERA_PIN_RESET -1
#define CAMERA_PIN_XCLK 40
#define CAMERA_PIN_SIOD 17
#define CAMERA_PIN_SIOC 18

#define CAMERA_PIN_Y9 39
#define CAMERA_PIN_Y8 41
#define CAMERA_PIN_Y7 42
#define CAMERA_PIN_Y6 12
#define CAMERA_PIN_Y5 3
#define CAMERA_PIN_Y4 14
#define CAMERA_PIN_Y3 47
#define CAMERA_PIN_Y2 13
#define CAMERA_PIN_VSYNC 21
#define CAMERA_PIN_HREF 38
#define CAMERA_PIN_PCLK 45

#define CAMERA_PINSET_NAME "ESP32-S3-CAM-LCD style candidate"

#else

#error "Select a camera preset in platformio.ini build_flags, e.g. -DCAMERA_MODEL_HW679"

#endif
