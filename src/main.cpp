#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "config.h"
#include "epd4in01f.h"
#include "web_ui.h"

WebServer server(80);
Preferences preferences;
SemaphoreHandle_t fsMutex;
SemaphoreHandle_t statusMutex;
File uploadFile;
bool uploadOk = false;
bool uploadOwnsMutex = false;
String statusMessage = "Starting…";
volatile uint32_t slideSeconds = DEFAULT_SLIDE_SECONDS;

String jsonString(const String &value) {
  String result = "\"";
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (c == '"' || c == '\\') result += '\\';
    if (c == '\n') {
      result += "\\n";
    } else {
      result += c;
    }
  }
  result += '"';
  return result;
}

void setStatus(const String &message) {
  xSemaphoreTake(statusMutex, portMAX_DELAY);
  statusMessage = message;
  xSemaphoreGive(statusMutex);
  Serial.println(message);
}

String getStatus() {
  xSemaphoreTake(statusMutex, portMAX_DELAY);
  const String copy = statusMessage;
  xSemaphoreGive(statusMutex);
  return copy;
}

String safeFilename(const String &source) {
  String result;
  result.reserve(52);
  for (size_t i = 0; i < source.length() && result.length() < 48; ++i) {
    const char c = source[i];
    if (isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.') {
      result += c;
    } else if (c == ' ') {
      result += '_';
    }
  }
  if (!result.endsWith(".bin")) result = "";
  return result;
}

size_t imageCount() {
  size_t count = 0;
  File root = LittleFS.open("/");
  File file = root.openNextFile();
  while (file) {
    const String name = file.name();
    if (!file.isDirectory() && name.endsWith(".bin") && file.size() == EPD_FRAME_BYTES) {
      ++count;
    }
    file = root.openNextFile();
  }
  return count;
}

String imageAt(size_t wanted) {
  size_t index = 0;
  File root = LittleFS.open("/");
  File file = root.openNextFile();
  while (file) {
    const String name = file.name();
    if (!file.isDirectory() && name.endsWith(".bin") && file.size() == EPD_FRAME_BYTES) {
      if (index == wanted) return name.startsWith("/") ? name : "/" + name;
      ++index;
    }
    file = root.openNextFile();
  }
  return "";
}

void slideshowTask(void *) {
  Epd4in01f display;
  size_t index = 0;

  while (!display.begin()) {
    setStatus("Display initialization failed; retrying in 10 seconds.");
    delay(10000);
  }
  setStatus("Display ready; waiting for an image.");

  for (;;) {
    xSemaphoreTake(fsMutex, portMAX_DELAY);
    const size_t count = imageCount();
    if (count == 0) {
      xSemaphoreGive(fsMutex);
      setStatus("No slides uploaded. Open 192.168.4.1 to add one.");
      delay(2000);
      continue;
    }

    index %= count;
    const String path = imageAt(index);
    File frame = LittleFS.open(path, "r");
    setStatus("Sending " + path.substring(1) + " to the display…");
    const bool sent = display.sendFrame(frame);
    frame.close();
    xSemaphoreGive(fsMutex);

    if (!sent) {
      setStatus("Could not read " + path.substring(1) + ".");
      delay(3000);
      continue;
    }

    setStatus("Refreshing " + path.substring(1) + " (about 30 seconds)…");
    if (!display.refresh()) {
      setStatus("Display refresh timed out; reinitializing.");
      display.begin();
      delay(3000);
      continue;
    }

    ++index;
    setStatus("Showing " + path.substring(1) + "; next slide in " +
              String(slideSeconds) + " seconds.");
    delay(slideSeconds * 1000UL);
  }
}

void handleUploadData() {
  HTTPUpload &upload = server.upload();

  if (upload.status == UPLOAD_FILE_START) {
    xSemaphoreTake(fsMutex, portMAX_DELAY);
    uploadOwnsMutex = true;
    const String name = safeFilename(upload.filename);
    uploadOk = false;
    if (name.isEmpty()) return;

    LittleFS.remove("/.upload");
    uploadFile = LittleFS.open("/.upload", "w");
    uploadOk = static_cast<bool>(uploadFile);
    if (uploadOk) uploadFile.setTimeout(5);
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (uploadOk && uploadFile.write(upload.buf, upload.currentSize) != upload.currentSize) {
      uploadOk = false;
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (uploadFile) uploadFile.close();
    const String name = safeFilename(upload.filename);
    uploadOk = uploadOk && upload.totalSize == EPD_FRAME_BYTES && !name.isEmpty();
    if (uploadOk) {
      LittleFS.remove("/" + name);
      uploadOk = LittleFS.rename("/.upload", "/" + name);
    } else {
      LittleFS.remove("/.upload");
    }
    if (uploadOwnsMutex) {
      xSemaphoreGive(fsMutex);
      uploadOwnsMutex = false;
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (uploadFile) uploadFile.close();
    LittleFS.remove("/.upload");
    uploadOk = false;
    if (uploadOwnsMutex) {
      xSemaphoreGive(fsMutex);
      uploadOwnsMutex = false;
    }
  }
}

void setupRoutes() {
  server.on("/", HTTP_GET, [] {
    server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
  });

  server.on("/api/status", HTTP_GET, [] {
    const String response = "{\"message\":" + jsonString(getStatus()) +
                            ",\"interval\":" + String(slideSeconds) + "}";
    server.send(200, "application/json", response);
  });

  server.on("/api/files", HTTP_GET, [] {
    String response = "[";
    xSemaphoreTake(fsMutex, portMAX_DELAY);
    File root = LittleFS.open("/");
    File file = root.openNextFile();
    bool first = true;
    while (file) {
      String name = file.name();
      if (!file.isDirectory() && name.endsWith(".bin") && file.size() == EPD_FRAME_BYTES) {
        if (name.startsWith("/")) name.remove(0, 1);
        if (!first) response += ',';
        response += jsonString(name);
        first = false;
      }
      file = root.openNextFile();
    }
    xSemaphoreGive(fsMutex);
    response += ']';
    server.send(200, "application/json", response);
  });

  server.on(
      "/upload", HTTP_POST,
      [] {
        server.send(uploadOk ? 200 : 400, "text/plain",
                    uploadOk ? "Upload complete." : "Upload failed: file must be exactly 128,000 bytes.");
      },
      handleUploadData);

  server.on("/delete", HTTP_POST, [] {
    const String name = safeFilename(server.arg("name"));
    if (name.isEmpty()) {
      server.send(400, "text/plain", "Invalid filename.");
      return;
    }
    xSemaphoreTake(fsMutex, portMAX_DELAY);
    const bool removed = LittleFS.remove("/" + name);
    xSemaphoreGive(fsMutex);
    server.send(removed ? 200 : 404, "text/plain", removed ? "Deleted." : "File not found.");
  });

  server.on("/interval", HTTP_POST, [] {
    const uint32_t seconds = server.arg("seconds").toInt();
    if (seconds < MIN_SLIDE_SECONDS || seconds > MAX_SLIDE_SECONDS) {
      server.send(400, "text/plain", "Interval must be between 45 and 86400 seconds.");
      return;
    }
    slideSeconds = seconds;
    preferences.putUInt("interval", seconds);
    server.send(200, "text/plain", "Saved.");
  });

  server.onNotFound([] { server.send(404, "text/plain", "Not found."); });
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  fsMutex = xSemaphoreCreateMutex();
  statusMutex = xSemaphoreCreateMutex();
  if (!fsMutex || !statusMutex) {
    Serial.println("Could not create synchronization objects.");
    abort();
  }

  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount failed.");
    abort();
  }

  preferences.begin("slideshow", false);
  slideSeconds = preferences.getUInt("interval", DEFAULT_SLIDE_SECONDS);
  if (slideSeconds < MIN_SLIDE_SECONDS || slideSeconds > MAX_SLIDE_SECONDS) {
    slideSeconds = DEFAULT_SLIDE_SECONDS;
  }

  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(AP_SSID, AP_PASSWORD)) {
    Serial.println("Could not start Wi-Fi access point.");
    abort();
  }

  setupRoutes();
  server.begin();
  Serial.printf("Connect to %s, password %s, then open http://%s/\n", AP_SSID,
                AP_PASSWORD, WiFi.softAPIP().toString().c_str());

  xTaskCreate(slideshowTask, "slideshow", 8192, nullptr, 1, nullptr);
}

void loop() {
  server.handleClient();
  delay(2);
}
