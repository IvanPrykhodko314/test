#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "esp_camera.h"
#include "img_converters.h"
#include "camera_pins.h"

// Optional station Wi-Fi. Leave empty to use the built-in access point.
const char *STA_SSID = "ASUS_24";
const char *STA_PASSWORD = "15031979Olga";

const char *AP_SSID = "ESP32-S3-CAM";
const char *AP_PASSWORD = "12345678";
const char *HTTP_AUTH_USER = "cam";
const char *HTTP_AUTH_PASSWORD = "1234";

// Set to true when you want the direct fallback network at http://192.168.4.1.
// Keep it false while checking access through the home router.
constexpr bool ENABLE_DIRECT_AP = false;
constexpr bool USE_NATIVE_JPEG_CAMERA = false;
constexpr uint16_t HTTP_PORT = 8080;
constexpr uint8_t SOFTWARE_JPEG_QUALITY = 82;
constexpr uint16_t STREAM_DELAY_MS = 150;
constexpr uint32_t CAMERA_IDLE_STOP_MS = 30000;

WebServer server(HTTP_PORT);
String cameraStatus = "standby";
String cameraPixelFormat = "RGB565/QVGA with software JPEG, camera warm";
bool cameraReady = false;
unsigned long lastHeartbeatMs = 0;
unsigned long lastCameraUseMs = 0;

static bool requireAuth() {
  if (server.authenticate(HTTP_AUTH_USER, HTTP_AUTH_PASSWORD)) {
    return true;
  }

  server.requestAuthentication(BASIC_AUTH, "ESP32-S3-CAM", "Authentication required");
  return false;
}

static camera_config_t makeCameraConfig() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = CAMERA_PIN_Y2;
  config.pin_d1 = CAMERA_PIN_Y3;
  config.pin_d2 = CAMERA_PIN_Y4;
  config.pin_d3 = CAMERA_PIN_Y5;
  config.pin_d4 = CAMERA_PIN_Y6;
  config.pin_d5 = CAMERA_PIN_Y7;
  config.pin_d6 = CAMERA_PIN_Y8;
  config.pin_d7 = CAMERA_PIN_Y9;
  config.pin_xclk = CAMERA_PIN_XCLK;
  config.pin_pclk = CAMERA_PIN_PCLK;
  config.pin_vsync = CAMERA_PIN_VSYNC;
  config.pin_href = CAMERA_PIN_HREF;
  config.pin_sccb_sda = CAMERA_PIN_SIOD;
  config.pin_sccb_scl = CAMERA_PIN_SIOC;
  config.pin_pwdn = CAMERA_PIN_PWDN;
  config.pin_reset = CAMERA_PIN_RESET;
  config.xclk_freq_hz = USE_NATIVE_JPEG_CAMERA ? 20000000 : 10000000;
  config.pixel_format = USE_NATIVE_JPEG_CAMERA ? PIXFORMAT_JPEG : PIXFORMAT_RGB565;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

  if (psramFound()) {
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = USE_NATIVE_JPEG_CAMERA ? 14 : 15;
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_PSRAM;
  } else {
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 15;
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_DRAM;
  }

  return config;
}

static bool initCamera() {
  if (cameraReady) {
    return true;
  }

  Serial.println("Camera starting");
  camera_config_t config = makeCameraConfig();
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    char buffer[96];
    snprintf(buffer, sizeof(buffer), "Camera init failed: 0x%04x", err);
    cameraStatus = buffer;
    cameraReady = false;
    Serial.println(cameraStatus);
    return false;
  }

  sensor_t *sensor = esp_camera_sensor_get();
  if (sensor) {
    sensor->set_framesize(sensor, FRAMESIZE_QVGA);
    if (USE_NATIVE_JPEG_CAMERA) {
      sensor->set_quality(sensor, 14);
    }
    sensor->set_brightness(sensor, 0);
    sensor->set_contrast(sensor, 0);
    sensor->set_saturation(sensor, 0);
  }

  cameraStatus = "ok";
  cameraReady = true;
  lastCameraUseMs = millis();
  Serial.println("Camera initialized");
  return true;
}

static void stopCamera() {
  if (!cameraReady) {
    return;
  }

  esp_camera_deinit();
  cameraReady = false;
  lastCameraUseMs = 0;
  cameraStatus = "standby";
  Serial.println("Camera stopped");
}

static String htmlPage() {
  String staIp = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "not connected";
  String apIp = ENABLE_DIRECT_AP ? WiFi.softAPIP().toString() : "disabled";
  String html;
  html.reserve(3600);
  html += F("<!doctype html><html lang='uk'><head><meta charset='utf-8'>");
  html += F("<meta name='viewport' content='width=device-width,initial-scale=1'>");
  html += F("<title>ESP32-S3-CAM test</title>");
  html += F("<style>");
  html += F("body{margin:0;font-family:system-ui,-apple-system,Segoe UI,sans-serif;background:#101418;color:#eef3f8}");
  html += F("main{max-width:960px;margin:0 auto;padding:24px}.top{display:flex;gap:12px;align-items:center;justify-content:space-between;flex-wrap:wrap}");
  html += F("h1{font-size:28px;margin:0 0 6px}.muted{color:#9fb0bf}.status{padding:8px 12px;border:1px solid #32414d;border-radius:6px;background:#17202a}");
  html += F(".actions{display:flex;gap:10px;flex-wrap:wrap;margin:20px 0}button,a.btn{border:0;border-radius:6px;background:#35c2ff;color:#081018;padding:10px 14px;font-weight:700;text-decoration:none;cursor:pointer}");
  html += F("button.secondary,a.secondary{background:#273542;color:#e9f4ff}.viewer{background:#0a0d10;border:1px solid #29333d;border-radius:8px;min-height:260px;display:grid;place-items:center;overflow:hidden}");
  html += F("img{max-width:100%;height:auto;display:block}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:12px;margin-top:18px}");
  html += F("code{color:#97e3ff}.box{border:1px solid #29333d;border-radius:8px;padding:12px;background:#141b22}");
  html += F("</style></head><body><main>");
  html += F("<div class='top'><div><h1>ESP32-S3-CAM</h1><div class='muted'>Browser camera test</div></div>");
  html += F("<div class='status'>Camera: <code>");
  html += cameraStatus;
  html += F("</code></div></div>");
  html += F("<div class='actions'><button onclick='snap()'>Snapshot</button>");
  html += F("<button class='secondary' onclick='stream()'>Start stream</button>");
  html += F("<button class='secondary' onclick='stopView()'>Stop</button>");
  html += F("<a class='btn secondary' href='/health' target='_blank'>Health</a>");
  html += F("<a class='btn secondary' href='/capture' target='_blank'>Open JPEG</a></div>");
  html += F("<div class='viewer'><img id='view' alt='Press Snapshot or Start stream'></div>");
  html += F("<div class='grid'><div class='box'>Router IP: <code>");
  html += staIp;
  html += F("</code></div><div class='box'>Direct AP IP: <code>");
  html += apIp;
  html += F("</code></div><div class='box'>PSRAM: <code>");
  html += psramFound() ? "found" : "not found";
  html += F("</code></div><div class='box'>Pins: <code>");
  html += CAMERA_PINSET_NAME;
  html += F("</code></div><div class='box'>Format: <code>");
  html += cameraPixelFormat;
  html += F("</code></div></div>");
  html += F("<script>const img=document.getElementById('view');function snap(){img.src='/capture?cache='+Date.now()}function stream(){img.src='/stream?cache='+Date.now()}function stopView(){img.removeAttribute('src');img.alt='Stopped';fetch('/camera/stop').catch(()=>{})}</script>");
  html += F("</main></body></html>");
  return html;
}

static void handleRoot() {
  Serial.println("HTTP /");
  if (!requireAuth()) {
    return;
  }

  server.send(200, "text/html; charset=utf-8", htmlPage());
}

static void handleHealth() {
  Serial.println("HTTP /health");
  if (!requireAuth()) {
    return;
  }

  String json = "{";
  json += "\"camera\":\"" + cameraStatus + "\",";
  json += "\"camera_ready\":" + String(cameraReady ? "true" : "false") + ",";
  json += "\"sta_ip\":\"" + String(WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "not connected") + "\",";
  json += "\"ap_ip\":\"" + String(ENABLE_DIRECT_AP ? WiFi.softAPIP().toString() : "disabled") + "\",";
  json += "\"psram\":" + String(psramFound() ? "true" : "false") + ",";
  json += "\"format\":\"" + cameraPixelFormat + "\",";
  json += "\"pinset\":\"" + String(CAMERA_PINSET_NAME) + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

static bool frameToJpeg(camera_fb_t *fb, uint8_t **jpgBuffer, size_t *jpgLength, bool *mustFree) {
  if (fb->format == PIXFORMAT_JPEG) {
    *jpgBuffer = fb->buf;
    *jpgLength = fb->len;
    *mustFree = false;
    return true;
  }

  *jpgBuffer = nullptr;
  *jpgLength = 0;
  *mustFree = true;

  return frame2jpg(fb, SOFTWARE_JPEG_QUALITY, jpgBuffer, jpgLength);
}

static void sendJpeg(const uint8_t *jpgBuffer, size_t jpgLength) {
  WiFiClient client = server.client();
  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: image/jpeg");
  client.println("Cache-Control: no-store");
  client.printf("Content-Length: %u\r\n\r\n", static_cast<unsigned>(jpgLength));
  client.write(jpgBuffer, jpgLength);
}

static void handlePins() {
  if (!requireAuth()) {
    return;
  }

  String text;
  text.reserve(512);
  text += "Pinset: " CAMERA_PINSET_NAME "\n";
  text += "PWDN=" + String(CAMERA_PIN_PWDN) + "\n";
  text += "RESET=" + String(CAMERA_PIN_RESET) + "\n";
  text += "XCLK=" + String(CAMERA_PIN_XCLK) + "\n";
  text += "SIOD=" + String(CAMERA_PIN_SIOD) + "\n";
  text += "SIOC=" + String(CAMERA_PIN_SIOC) + "\n";
  text += "Y2=" + String(CAMERA_PIN_Y2) + "\n";
  text += "Y3=" + String(CAMERA_PIN_Y3) + "\n";
  text += "Y4=" + String(CAMERA_PIN_Y4) + "\n";
  text += "Y5=" + String(CAMERA_PIN_Y5) + "\n";
  text += "Y6=" + String(CAMERA_PIN_Y6) + "\n";
  text += "Y7=" + String(CAMERA_PIN_Y7) + "\n";
  text += "Y8=" + String(CAMERA_PIN_Y8) + "\n";
  text += "Y9=" + String(CAMERA_PIN_Y9) + "\n";
  text += "VSYNC=" + String(CAMERA_PIN_VSYNC) + "\n";
  text += "HREF=" + String(CAMERA_PIN_HREF) + "\n";
  text += "PCLK=" + String(CAMERA_PIN_PCLK) + "\n";
  server.send(200, "text/plain; charset=utf-8", text);
}

static void handleCapture() {
  uint32_t startedAt = millis();
  Serial.println("HTTP /capture");
  if (!requireAuth()) {
    return;
  }

  if (!initCamera()) {
    server.send(503, "text/plain", cameraStatus);
    return;
  }

  camera_fb_t *fb = esp_camera_fb_get();
  lastCameraUseMs = millis();
  if (!fb) {
    stopCamera();
    server.send(500, "text/plain", "Camera capture failed");
    return;
  }

  uint8_t *jpgBuffer = nullptr;
  size_t jpgLength = 0;
  bool mustFree = false;

  if (!frameToJpeg(fb, &jpgBuffer, &jpgLength, &mustFree)) {
    esp_camera_fb_return(fb);
    stopCamera();
    server.send(500, "text/plain", "JPEG conversion failed");
    return;
  }

  sendJpeg(jpgBuffer, jpgLength);

  if (mustFree) {
    free(jpgBuffer);
  }
  esp_camera_fb_return(fb);

  Serial.printf("Capture served in %lu ms, jpg=%u bytes\n",
                static_cast<unsigned long>(millis() - startedAt),
                static_cast<unsigned>(jpgLength));
}

static void handleStream() {
  Serial.println("HTTP /stream");
  if (!requireAuth()) {
    return;
  }

  if (!initCamera()) {
    server.send(503, "text/plain", cameraStatus);
    return;
  }

  WiFiClient client = server.client();
  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: multipart/x-mixed-replace; boundary=frame");
  client.println("Cache-Control: no-store");
  client.println();

  while (client.connected()) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
      break;
    }

    uint8_t *jpgBuffer = nullptr;
    size_t jpgLength = 0;
    bool mustFree = false;

    if (!frameToJpeg(fb, &jpgBuffer, &jpgLength, &mustFree)) {
    esp_camera_fb_return(fb);
    lastCameraUseMs = millis();
    break;
  }

    client.println("--frame");
    client.println("Content-Type: image/jpeg");
    client.printf("Content-Length: %u\r\n\r\n", static_cast<unsigned>(jpgLength));
    client.write(jpgBuffer, jpgLength);
    client.println();

    if (mustFree) {
      free(jpgBuffer);
    }
    esp_camera_fb_return(fb);
    lastCameraUseMs = millis();

    delay(STREAM_DELAY_MS);
    yield();
  }

  stopCamera();
}

static void handleCameraStop() {
  Serial.println("HTTP /camera/stop");
  if (!requireAuth()) {
    return;
  }

  stopCamera();
  server.send(200, "text/plain", "Camera stopped");
}

static void handleNotFound() {
  if (!requireAuth()) {
    return;
  }

  server.send(404, "text/plain", "Not found");
}

static void startWiFi() {
  WiFi.mode(ENABLE_DIRECT_AP ? WIFI_AP_STA : WIFI_STA);
  WiFi.setSleep(false);

  if (ENABLE_DIRECT_AP) {
    bool apStarted = WiFi.softAP(AP_SSID, AP_PASSWORD);
    Serial.print("Access point: ");
    Serial.println(apStarted ? AP_SSID : "failed");
    Serial.print("AP password: ");
    Serial.println(AP_PASSWORD);
    Serial.print("Direct AP URL: http://");
    Serial.print(WiFi.softAPIP());
    Serial.print(":");
    Serial.println(HTTP_PORT);
  } else {
    Serial.println("Direct AP disabled. Router-only Wi-Fi mode.");
  }

  if (strlen(STA_SSID) > 0) {
    Serial.printf("Connecting to Wi-Fi SSID: %s\n", STA_SSID);
    WiFi.begin(STA_SSID, STA_PASSWORD);

    for (uint8_t i = 0; i < 30 && WiFi.status() != WL_CONNECTED; i++) {
      delay(500);
      Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
      Serial.print("Router Wi-Fi connected. Try http://");
      Serial.print(WiFi.localIP());
      Serial.print(":");
      Serial.println(HTTP_PORT);
      return;
    }

    Serial.println("Router Wi-Fi connection failed.");
  }

  if (!ENABLE_DIRECT_AP) {
    Serial.println("Starting fallback direct AP because router Wi-Fi failed.");
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    Serial.print("Fallback AP URL: http://");
    Serial.print(WiFi.softAPIP());
    Serial.print(":");
    Serial.println(HTTP_PORT);
  }
}

static void startServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/health", HTTP_GET, handleHealth);
  server.on("/pins", HTTP_GET, handlePins);
  server.on("/capture", HTTP_GET, handleCapture);
  server.on("/stream", HTTP_GET, handleStream);
  server.on("/camera/stop", HTTP_GET, handleCameraStop);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.print("HTTP server started on port ");
  Serial.println(HTTP_PORT);
  Serial.println("Camera is standby. It will start only on /capture or /stream.");
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("ESP32-S3-CAM browser test");
  Serial.print("Camera pinset: ");
  Serial.println(CAMERA_PINSET_NAME);
  Serial.print("PSRAM: ");
  Serial.println(psramFound() ? "found" : "not found");

  startWiFi();
  startServer();
}

void loop() {
  server.handleClient();

  unsigned long now = millis();
  if (cameraReady && lastCameraUseMs > 0 && now - lastCameraUseMs >= CAMERA_IDLE_STOP_MS) {
    Serial.println("Camera idle timeout");
    stopCamera();
  }

  if (now - lastHeartbeatMs >= 5000) {
    lastHeartbeatMs = now;
    String staIp = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "not connected";
    String apIp = ENABLE_DIRECT_AP || WiFi.getMode() == WIFI_AP ? WiFi.softAPIP().toString() : "disabled";
    Serial.printf("Alive sta=%s ap=%s heap=%u camera=%s\n", staIp.c_str(), apIp.c_str(), ESP.getFreeHeap(), cameraStatus.c_str());
  }

  delay(2);
}
