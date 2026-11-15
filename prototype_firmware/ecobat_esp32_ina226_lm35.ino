/*
 * ======================================================================================
 * ECOBAT Smart AI BMS - ESP32 Firmware (INA226 + LM35 + Cloud API REST & Web Serial)
 * ======================================================================================
 * Fitur:
 * 1. Membaca Tegangan & Arus Baterai 4S via sensor presisi INA226 (I2C SDA=21, SCL=22).
 * 2. Membaca Suhu Baterai via sensor LM35 (Pin D34) dengan analogReadMilliVolts() akurat.
 * 3. Menghitung SoC (State of Charge %) Baterai 4S (12.0V - 16.8V).
 * 4. Mengirim data otomatis ke Website ECOBAT via:
 *    - Cloud API REST (WiFi) : POST https://ecobat-nine.vercel.app/api/telemetry
 *    - Web Serial API (USB)  : Serial Monitor 115200 bps (Dashboard Prototype Hub)
 * ======================================================================================
 */

#include <Wire.h>
#include <INA226_WE.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// ==========================================
// 1. PENGATURAN WIFI (Ganti dengan WiFi Anda)
// ==========================================
const char* WIFI_SSID = "NAMA_WIFI_ANDA";     // Ganti dengan SSID WiFi / Hotspot HP
const char* WIFI_PASS = "PASSWORD_WIFI_ANDA"; // Ganti dengan Password WiFi Anda

// Alamat API Website ECOBAT
const char* API_URL = "https://ecobat-nine.vercel.app/api/telemetry";

// ==========================================
// 2. PIN & SENSOR
// ==========================================
#define I2C_ADDRESS 0x40 // Alamat default INA226
const int PIN_LM35  = 34;  // Pin analog LM35 (D34)

INA226_WE ina226 = INA226_WE(I2C_ADDRESS);

// Interval Pengiriman Data ke Website
unsigned long lastSendTime = 0;
const unsigned long SEND_INTERVAL_MS = 2000; // Kirim tiap 2 detik

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n==========================================");
  Serial.println("  ECOBAT Smart AI BMS - ESP32 Gateway");
  Serial.println("==========================================");

  // Inisialisasi I2C (SDA=21, SCL=22)
  Wire.begin(21, 22);

  // Inisialisasi INA226
  if (!ina226.init()) {
    Serial.println("❌ Gagal terhubung ke INA226! Periksa kabel SDA, SCL, VCC, GND.");
    while (1) {
      delay(500);
    }
  }

  // Konfigurasi INA226
  ina226.setAverage(INA226_AVERAGE_16);
  ina226.setConversionTime(INA226_CONV_TIME_1100);
  ina226.setResistorRange(0.1, 0.8); // Resistor Shunt 0.1 Ohm (R100)

  Serial.println("✅ Sensor INA226 Terhubung Normal!");

  // Koneksi WiFi ke Internet
  Serial.print("📡 Menghubungkan ke WiFi [");
  Serial.print(WIFI_SSID);
  Serial.println("]...");
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  int timeout = 0;
  while (WiFi.status() != WL_CONNECTED && timeout < 20) {
    delay(500);
    Serial.print(".");
    timeout++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ WiFi Berhasil Terhubung!");
    Serial.print("📶 IP Address ESP32: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\n⚠️ WiFi belum terhubung. ESP32 tetap berjalan via mode USB Serial!");
  }

  Serial.println("🚀 Sistem Monitoring Baterai 4S & Suhu Siap!");
  Serial.println("------------------------------------------");
}

void loop() {
  // Jalankan pembacaan & pengiriman setiap interval waktu
  if (millis() - lastSendTime >= SEND_INTERVAL_MS) {
    lastSendTime = millis();

    // ----------------------------------------------------
    // 1. BACA SENSOR TEGANGAN & ARUS (INA226)
    // ----------------------------------------------------
    ina226.readAndClearFlags();
    float teganganBaterai = ina226.getBusVoltage_V();
    float arusBaterai     = ina226.getCurrent_mA() / 1000.0; // Konversi mA ke A

    // ----------------------------------------------------
    // 2. BACA SENSOR SUHU (LM35 via D34)
    // ----------------------------------------------------
    float totalMilliVolt = 0;
    const int jumlahSampel = 20;
    for (int i = 0; i < jumlahSampel; i++) {
      totalMilliVolt += analogReadMilliVolts(PIN_LM35);
      delay(2);
    }
    float rataRataMilliVolt = totalMilliVolt / jumlahSampel;
    // Karakteristik LM35: 10 mV = 1°C
    float suhuCelcius = rataRataMilliVolt / 10.0;

    // ----------------------------------------------------
    // 3. HITUNG STATE OF CHARGE (SoC %) BATERAI 4S
    // ----------------------------------------------------
    // Baterai Li-ion 4S: Kosong = 12.0V (3.0V/sel), Penuh = 16.8V (4.2V/sel)
    float soc = constrain(((teganganBaterai - 12.0) / (16.8 - 12.0)) * 100.0, 0.0, 100.0);

    // Tegangan per sel individual (4S)
    float cellV = teganganBaterai / 4.0;

    // ----------------------------------------------------
    // 4. SUSUN JSON TELEMETRI UNTUK WEBSITE ECOBAT
    // ----------------------------------------------------
    String jsonPayload = "{";
    jsonPayload += "\"source\":\"ESP32_INA226_HW\",";
    jsonPayload += "\"voltage\":" + String(teganganBaterai, 2) + ",";
    jsonPayload += "\"current\":" + String(arusBaterai, 2) + ",";
    jsonPayload += "\"temperature\":" + String(suhuCelcius, 1) + ",";
    jsonPayload += "\"soc\":" + String(soc, 1) + ",";
    jsonPayload += "\"contactor\":\"CLOSED\",";
    jsonPayload += "\"fan_pwm\":35,";
    jsonPayload += "\"estop\":false,";
    // Mengirim 4 nilai sel baterai (4S)
    jsonPayload += "\"cells\":[";
    for (int i = 0; i < 4; i++) {
      jsonPayload += String(cellV, 3);
      if (i < 3) jsonPayload += ",";
    }
    jsonPayload += "]}";

    // ----------------------------------------------------
    // 5. TAMPILKAN KE SERIAL MONITOR (Kompatibel Web Serial USB)
    // ----------------------------------------------------
    Serial.println(jsonPayload);

    // ----------------------------------------------------
    // 6. KIRIM KE WEBSITE ECOBAT VIA CLOUD REST API
    // ----------------------------------------------------
    if (WiFi.status() == WL_CONNECTED) {
      WiFiClientSecure client;
      client.setInsecure(); // Mengabaikan verifikasi SSL untuk mikrokontroler
      HTTPClient http;

      if (http.begin(client, API_URL)) {
        http.addHeader("Content-Type", "application/json");
        int httpCode = http.POST(jsonPayload);

        if (httpCode > 0) {
          String response = http.getString();
          Serial.print("🌐 [API WEBSITE OK ");
          Serial.print(httpCode);
          Serial.print("] Respon: ");
          Serial.println(response);
        } else {
          Serial.print("⚠️ [HTTP Gagal] Error: ");
          Serial.println(http.errorToString(httpCode).c_str());
        }
        http.end();
      }
    }
  }
}

