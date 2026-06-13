#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>

// ===========================
// WiFi
// ===========================
const char* ssid = "Gratis";
const char* password = "12345678";

// ===========================
// Telegram
// ===========================
String BOTtoken = "8101901897:AAEfQpm7u04LOXkVjFN9T2oW127V2btn5iI";
String CHAT_ID = "7192971435";


WiFiClientSecure clientTCP;
UniversalTelegramBot bot(BOTtoken, clientTCP);

// ========================================
// FLASH LED
// ========================================
#define PIR_PIN 14
#define FLASH_LED 4

bool motionDetected = false;

// ===========================
// ESP32-CAM AI Thinker Pins
// ===========================
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5

#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// ===========================
// PIR Interrupt
// ===========================
void IRAM_ATTR detectsMovement() {
  motionDetected = true;
}

// ===========================
// Setup Camera
// ===========================
void configCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  // VGA cukup baik dan ringan
  config.frame_size = FRAMESIZE_VGA;
  config.jpeg_quality = 12;
  config.fb_count = 1;
  esp_err_t err = esp_camera_init(&config);

  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n", err);
    while (true);
  }

  Serial.println("Camera Ready");
}

// ===========================
// Send Photo Telegram
// ===========================
String sendPhotoTelegram() {

  camera_fb_t * fb = NULL;
  Serial.println("FLASH ON");
  digitalWrite(FLASH_LED, HIGH);

  // Beri waktu sensor kamera menyesuaikan exposure
  delay(500);

  // Buang frame lama
  camera_fb_t * fb_old = esp_camera_fb_get();
  if (fb_old) {
    esp_camera_fb_return(fb_old);
  }
  delay(200);
  Serial.println("CAPTURE REAL PHOTO");

  // Ambil frame baru yang sudah terkena flash
  fb = esp_camera_fb_get();
  Serial.println("FLASH OFF");
  digitalWrite(FLASH_LED, LOW);

  if (!fb) {
    Serial.println("Camera capture failed");
    return "Capture Failed";
  }

  String head =
      "--RandomNerdTutorials\r\n"
      "Content-Disposition: form-data; name=\"chat_id\";\r\n\r\n" +
      CHAT_ID +
      "\r\n--RandomNerdTutorials\r\n"
      "Content-Disposition: form-data; name=\"photo\"; filename=\"esp32cam.jpg\"\r\n"
      "Content-Type: image/jpeg\r\n\r\n";

  String tail = "\r\n--RandomNerdTutorials--\r\n";

  uint32_t imageLen = fb->len;
  uint32_t extraLen = head.length() + tail.length();
  uint32_t totalLen = imageLen + extraLen;

  clientTCP.setInsecure();

  if (!clientTCP.connect("api.telegram.org", 443)) {
    esp_camera_fb_return(fb);
    Serial.println("Telegram Connection Failed");
    return "Connection Failed";
  }

  String request =
      "POST /bot" + BOTtoken + "/sendPhoto HTTP/1.1\r\n";

  request += "Host: api.telegram.org\r\n";
  request += "Content-Length: " + String(totalLen) + "\r\n";
  request +=
      "Content-Type: multipart/form-data; boundary=RandomNerdTutorials\r\n\r\n";

  clientTCP.print(request);
  clientTCP.print(head);
  uint8_t * fbBuf = fb->buf;
  size_t fbLen = fb->len;

  for (size_t n = 0; n < fbLen; n += 1024) {
    if (n + 1024 < fbLen) {
      clientTCP.write(fbBuf, 1024);
      fbBuf += 1024;
    } else {
      size_t remainder = fbLen - n;
      clientTCP.write(fbBuf, remainder);
    }
  }
  clientTCP.print(tail);
  esp_camera_fb_return(fb);
  String response = "";
  unsigned long timeout = millis();
  while (clientTCP.connected() &&
         millis() - timeout < 10000) {
    while (clientTCP.available()) {
      char c = clientTCP.read();
      response += c;
    }
  }

  clientTCP.stop();
  Serial.println("Photo Sent");
  return response;
}

// ===========================
// Setup
// ===========================
void setup() {
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);
  pinMode(FLASH_LED, OUTPUT);
  digitalWrite(FLASH_LED, LOW);
  configCamera();
  WiFi.begin(ssid, password);
  Serial.print("Connecting WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.println("WiFi Connected");
  Serial.println(WiFi.localIP());

  attachInterrupt(
      digitalPinToInterrupt(PIR_PIN),
      detectsMovement,
      RISING);
  Serial.println("System Ready");
}

// ===========================
// Loop
// ===========================
void loop() {
  if (motionDetected) {
    motionDetected = false;
    Serial.println("================================");
    Serial.println("MOTION DETECTED");
    Serial.println("================================");
    sendPhotoTelegram();
    Serial.println("Anti Spam Delay 10 Seconds");
    delay(10000);
  }
}