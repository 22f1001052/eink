#include "epd4in01f.h"

#include "config.h"

namespace {
SPIClass epdSpi(FSPI);
constexpr uint32_t SPI_HZ = 2000000;
}

void Epd4in01f::command(uint8_t value) {
  digitalWrite(EPD_DC_PIN, LOW);
  digitalWrite(EPD_CS_PIN, LOW);
  epdSpi.transfer(value);
  digitalWrite(EPD_CS_PIN, HIGH);
}

void Epd4in01f::data(uint8_t value) {
  digitalWrite(EPD_DC_PIN, HIGH);
  digitalWrite(EPD_CS_PIN, LOW);
  epdSpi.transfer(value);
  digitalWrite(EPD_CS_PIN, HIGH);
}

bool Epd4in01f::waitBusy(bool level, uint32_t timeoutMs) {
  const uint32_t started = millis();
  while (digitalRead(EPD_BUSY_PIN) != level) {
    if (millis() - started >= timeoutMs) {
      return false;
    }
    delay(10); // Feed the watchdog and let the web server task run.
  }
  return true;
}

void Epd4in01f::reset() {
  digitalWrite(EPD_RST_PIN, HIGH);
  delay(200);
  digitalWrite(EPD_RST_PIN, LOW);
  delay(1);
  digitalWrite(EPD_RST_PIN, HIGH);
  delay(200);
}

bool Epd4in01f::begin() {
  pinMode(EPD_CS_PIN, OUTPUT);
  pinMode(EPD_DC_PIN, OUTPUT);
  pinMode(EPD_RST_PIN, OUTPUT);
  pinMode(EPD_BUSY_PIN, INPUT);
  digitalWrite(EPD_CS_PIN, HIGH);

  epdSpi.begin(EPD_SCK_PIN, -1, EPD_MOSI_PIN, EPD_CS_PIN);
  epdSpi.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));

  reset();
  if (!waitBusy(HIGH, 10000)) {
    return false;
  }

  // Waveshare 4.01" (F), 640x400, seven-color initialization sequence.
  command(0x00);
  data(0x2F);
  data(0x00);
  command(0x01);
  data(0x37);
  data(0x00);
  data(0x05);
  data(0x05);
  command(0x03);
  data(0x00);
  command(0x06);
  data(0xC7);
  data(0xC7);
  data(0x1D);
  command(0x41);
  data(0x00);
  command(0x50);
  data(0x37);
  command(0x60);
  data(0x22);
  command(0x61);
  data(0x02);
  data(0x80);
  data(0x01);
  data(0x90);
  command(0xE3);
  data(0xAA);
  return true;
}

bool Epd4in01f::sendFrame(fs::File &file) {
  if (!file || file.size() != EPD_FRAME_BYTES) {
    return false;
  }

  command(0x61);
  data(0x02);
  data(0x80);
  data(0x01);
  data(0x90);
  command(0x10);

  uint8_t buffer[1024];
  size_t remaining = EPD_FRAME_BYTES;
  while (remaining > 0) {
    const size_t requested = min(remaining, sizeof(buffer));
    const size_t count = file.read(buffer, requested);
    if (count != requested) {
      return false;
    }
    digitalWrite(EPD_DC_PIN, HIGH);
    digitalWrite(EPD_CS_PIN, LOW);
    epdSpi.writeBytes(buffer, count);
    digitalWrite(EPD_CS_PIN, HIGH);
    remaining -= count;
    delay(0);
  }
  return true;
}

bool Epd4in01f::refresh() {
  command(0x04);
  if (!waitBusy(HIGH, 10000)) {
    return false;
  }
  command(0x12);
  if (!waitBusy(HIGH, 120000)) {
    return false;
  }
  command(0x02);
  if (!waitBusy(LOW, 10000)) {
    return false;
  }
  delay(200);
  return true;
}
