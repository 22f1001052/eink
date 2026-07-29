#pragma once

#include <Arduino.h>

// ESP32-C3-DevKitM-1 wiring. Avoid GPIO 8/9 (boot strapping) and
// GPIO 18/19 (native USB) so uploading and recovery remain straightforward.
constexpr int EPD_SCK_PIN = 4;
constexpr int EPD_MOSI_PIN = 6;
constexpr int EPD_CS_PIN = 7;
constexpr int EPD_DC_PIN = 5;
constexpr int EPD_RST_PIN = 3;
constexpr int EPD_BUSY_PIN = 1;

constexpr char AP_SSID[] = "EInk-Slideshow";
constexpr char AP_PASSWORD[] = "EINK1234";

constexpr uint32_t DEFAULT_SLIDE_SECONDS = 120;
constexpr uint32_t MIN_SLIDE_SECONDS = 45; // A color refresh takes about 30 s.
constexpr uint32_t MAX_SLIDE_SECONDS = 86400;

constexpr size_t EPD_WIDTH = 640;
constexpr size_t EPD_HEIGHT = 400;
constexpr size_t EPD_FRAME_BYTES = EPD_WIDTH * EPD_HEIGHT / 2;
