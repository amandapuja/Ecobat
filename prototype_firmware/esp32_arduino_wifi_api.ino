/*
 * ======================================================================================
 * ECOBAT Smart AI BMS - ESP32 / Arduino WiFi Cloud REST API Client
 * ======================================================================================
 * Cara Pakai:
 * 1. Ganti WIFI_SSID dan WIFI_PASS dengan hotspot / WiFi Anda.
 * 2. Upload ke ESP32 atau Arduino Uno R4 WiFi menggunakan Arduino IDE.
 * 3. ESP32 akan langsung mengirim data sensor ke:
 *    POST https://ecobat-nine.vercel.app/api/telemetry
 * 4. Website akan langsung otomatis membaca data baterai dari jarak jauh tanpa kabel!
 * ======================================================================================
 */

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// Konfigurasi WiFi
const char* WIFI_SSID = "NAMA_WIFI_ANDA";
const char* WIFI_PASS = "PASSWORD_WIFI_ANDA";

// Endpoint API Website ECOBAT
const char* API_URL = "https://ecobat-nine.vercel.app/api/telemetry";

// State Telemetri
float pack_voltage = 350.2;
float pack_current = -45.1;
float pack_temp = 29.4;
float soc = 64.5;
bool contactor_closed = true;
bool estop_active = false;
int cooling_fan_pwm = 35;

unsigned long last_http_post = 0;
const unsigned long POST_INTERVAL_MS = 2000; // Kirim data tiap 2 detik

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n[ECOBAT] Menghubungkan ke WiFi...");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n[ECOBAT] WiFi Terhubung!");
  Serial.print("[ECOBAT] IP Address: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  if (WiFi.status() == WL_CONNECTED && (millis() - last_http_post >= POST_INTERVAL_MS)) {
    last_http_post = millis();

    // Dinamika simulasi demo
    if (contactor_closed && !estop_active) {
      pack_current = -42.0 + (random(-15, 15) / 10.0);
      pack_temp = 29.0 + (cooling_fan_pwm > 50 ? -0.4 : 0.6);
      soc = max(5.0f, soc - 0.03f);
    } else {
      pack_current = 0.0;
    }
    pack_voltage = 310.0 + (soc / 100.0) * 70.0;

    // Buat Payload JSON
    String jsonPayload = "{";
    jsonPayload += "\"source\":\"ESP32_WIFI\",";
    jsonPayload += "\"voltage\":" + String(pack_voltage, 1) + ",";
    jsonPayload += "\"current\":" + String(pack_current, 1) + ",";
    jsonPayload += "\"temperature\":" + String(pack_temp, 1) + ",";
    jsonPayload += "\"soc\":" + String(soc, 1) + ",";
    jsonPayload += "\"contactor\":\"" + String(contactor_closed ? "CLOSED" : "OPEN") + "\",";
    jsonPayload += "\"fan_pwm\":" + String(cooling_fan_pwm) + ",";
    jsonPayload += "\"estop\":" + String(estop_active ? "true" : "false") + ",";
    jsonPayload += "\"cells\":[";
    float base_v = pack_voltage / 96.0;
    for (int i = 0; i < 16; i++) {
      float cv = base_v + (random(-8, 8) / 1000.0);
      jsonPayload += String(cv, 3);
      if (i < 15) jsonPayload += ",";
    }
    jsonPayload += "]}";

    // Kirim HTTP POST via WiFi
    WiFiClientSecure client;
    client.setInsecure(); // Mengabaikan validasi SSL certificate untuk mikrokontroler
    HTTPClient http;

    if (http.begin(client, API_URL)) {
      http.addHeader("Content-Type", "application/json");
      int httpCode = http.POST(jsonPayload);

      if (httpCode > 0) {
        String response = http.getString();
        Serial.print("[HTTP ");
        Serial.print(httpCode);
        Serial.print("] Respon Website: ");
        Serial.println(response);

        // Ekstraksi perintah balik dari website (Kipas, Kontaktor, Estop)
        if (response.indexOf("\"fan_pwm\":") >= 0) {
          int idx = response.indexOf("\"fan_pwm\":") + 10;
          cooling_fan_pwm = response.substring(idx, idx + 3).toInt();
        }
        if (response.indexOf("\"contactor\":\"OPEN\"") >= 0) {
          contactor_closed = false;
        } else if (response.indexOf("\"contactor\":\"CLOSED\"") >= 0) {
          contactor_closed = true;
        }
        if (response.indexOf("\"estop\":true") >= 0) {
          estop_active = true;
          contactor_closed = false;
        }
      } else {
        Serial.printf("[HTTP ERROR] %s\n", http.errorToString(httpCode).c_str());
      }
      http.end();
    }
  }
}

