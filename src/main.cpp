#include "WebServer.h"
#include "WiFi.h"
#include "esp32cam.h"
#include <esp_system.h> // for esp_reset_reason()

const char* WIFI_SSID = "IOT-6220";
const char* WIFI_PASS = "6220M@cSelection";
const char* URL = "/stream";
const auto RESOLUTION = esp32cam::Resolution::find(400, 100);
const int FRAMERATE = 15;
constexpr int SERVER_PORT = 3000;

WebServer server(SERVER_PORT);

void handleStream() {
  static char head[128];
  WiFiClient client = server.client();

  server.sendContent("HTTP/1.1 200 OK\r\n"
                     "Content-Type: multipart/x-mixed-replace; "
                     "boundary=frame\r\n\r\n");

  // stats
  static unsigned long frames_sent = 0;
  static unsigned long total_send_us = 0;

  while (client.connected()) {
    unsigned long t_start = micros();               // start timestamp

    auto frame = esp32cam::capture();
    if (frame) {
      unsigned long t_captured = micros();          // after capture

      sprintf(head,
              "--frame\r\n"
              "Content-Type: image/jpeg\r\n"
              "Content-Length: %ul\r\n\r\n",
              frame->size());
      client.write(head, strlen(head));

      // write frame and trailing CRLF, measure time to send
      frame->writeTo(client);
      client.write("\r\n");

      unsigned long t_sent = micros();              // after send

      unsigned long capture_us = t_captured - t_start;
      unsigned long send_us = t_sent - t_captured;
      unsigned long total_us = t_sent - t_start;

      // accumulate stats
      frames_sent++;
      total_send_us += total_us;

      float total_ms = total_us / 1000.0f;
      float send_ms = send_us / 1000.0f;
      float capture_ms = capture_us / 1000.0f;
      float avg_ms = (frames_sent > 0) ? (total_send_us / (frames_sent * 1000.0f)) : 0.0f;
      float kb = frame->size() / 1024.0f;
      float throughput_kbps = (send_ms > 0.0f) ? (kb / (send_ms / 1000.0f)) : 0.0f;

      Serial.printf("Frame %lu: size=%.1fKB capture=%.2fms send=%.2fms total=%.2fms avg=%.2fms thr=%.0fKB/s\n",
                    frames_sent, kb, capture_ms, send_ms, total_ms, avg_ms, throughput_kbps);

      delay(1000 / FRAMERATE);
    } else {
      // no frame: small delay to avoid busy loop
      delay(10);
    }
  }
}

void initCamera() {
  using namespace esp32cam;
  Config cfg;

  // Manually set pins for Seeed XIAO ESP32S3 camera.
  // TODO: replace the placeholder values below with the correct GPIO numbers
  // for your exact Seeed XIAO ESP32S3 camera revision.
  Pins camPins;
  camPins.PWDN   = -1; // power down (or -1 if not used)
  camPins.RESET  = -1; // reset (or -1 if not used)
  camPins.XCLK   = 10;
  camPins.SDA    = 40; // changed from SIOD
  camPins.SCL    = 39; // changed from SIOC
  camPins.D7     = 48;
  camPins.D6     = 11;
  camPins.D5     = 12;
  camPins.D4     = 14;
  camPins.D3     = 16;
  camPins.D2     = 18;
  camPins.D1     = 17;
  camPins.D0     = 15;
  camPins.VSYNC  = 38;
  camPins.HREF   = 47;
  camPins.PCLK   = 13;

  cfg.setPins(camPins);
  cfg.setResolution(RESOLUTION);
  cfg.setBufferCount(2);
  cfg.setJpeg(80);
  Camera.begin(cfg);
  Serial.println("Camera initialized");
}

void initWifi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(100);
  }

  // Print IP address explicitly
  Serial.print("Connected, IP: ");
  Serial.println(WiFi.localIP());          // prints plain IP
  Serial.printf("Stream at: http://%s:%d%s\n",
                WiFi.localIP().toString().c_str(), SERVER_PORT, URL); // include port
}

void initServer() {
  server.on(URL, handleStream);
  server.begin();
}

void setup() {
  Serial.begin(115200);
  delay(2000); // allow monitor to attach and see boot messages

  // Print reset reason for diagnosis
  Serial.print("Reset reason: ");
  Serial.println((int)esp_reset_reason());

  initWifi();

  // Enable camera now that WiFi is working
  initCamera();
  initServer();
}

void loop() {
  server.handleClient();
}