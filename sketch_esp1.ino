#include <WiFi.h>

const char* ap_ssid = "ESP_Security_Net";
const char* ap_pass = "12345678"; // Must be at least 8 characters

void setup() {
  Serial.begin(115200);
  
  // Start Soft-AP mode (default IP is 192.168.4.1)
  WiFi.softAP(ap_ssid, ap_pass);
  
  Serial.println("Transmitter Active!");
  Serial.print("AP IP address: ");
  Serial.println(WiFi.softAPIP());
}

void loop() {
  // Nothing needed here; the Wi-Fi radio broadcasts automatically
}