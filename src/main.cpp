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

  while (client.connected()) {
    auto frame = esp32cam::capture();
    if (frame) {
      sprintf(head,
              "--frame\r\n"
              "Content-Type: image/jpeg\r\n"
              "Content-Length: %ul\r\n\r\n",
              frame->size());
      client.write(head, strlen(head));
      frame->writeTo(client);
      client.write("\r\n");
      delay(1000 / FRAMERATE);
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