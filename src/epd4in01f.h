#pragma once

#include <Arduino.h>
#include <FS.h>
#include <SPI.h>

class Epd4in01f {
 public:
  bool begin();
  bool sendFrame(fs::File &file);
  bool refresh();

 private:
  void reset();
  void command(uint8_t value);
  void data(uint8_t value);
  bool waitBusy(bool level, uint32_t timeoutMs);
};
