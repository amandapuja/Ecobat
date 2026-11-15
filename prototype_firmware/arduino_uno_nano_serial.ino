/*
 * ======================================================================================
 * ECOBAT Smart AI BMS - Arduino Uno / Nano / Mega (USB Serial Web API)
 * ======================================================================================
 * Cara Pakai:
 * 1. Upload sketch ini ke Arduino Uno/Nano/Mega via Arduino IDE (Baud Rate 115200).
 * 2. Colokkan kabel USB Arduino ke Laptop/PC.
 * 3. Buka website: https://ecobat-nine.vercel.app di browser Chrome atau Edge.
 * 4. Masuk ke menu "Prototype Hub (Serial/IoT)".
 * 5. Pilih Baud: 115200 bps, lalu klik tombol "🔌 Sambungkan Serial USB".
 * 6. Pilih Port COM Arduino Anda -> Dashboard langsung membaca sensor & sel 16S secara live!
 * ======================================================================================
 */

// Pin Konfigurasi (Sesuaikan dengan rangkaian Anda)
const int PIN_CONTACTOR_RELAY = 8;  // Relay Kontaktor Utama (High Voltage)
const int PIN_COOLING_FAN_PWM = 9;  // PWM Pin Kipas Pendingin (0 - 255)
const int PIN_VOLTAGE_ADC     = A0; // Sensor Tegangan Divider (Analog)
const int PIN_CURRENT_ADC     = A1; // Sensor Arus Hall Effect (ACS712 / ACS758)
const int PIN_TEMP_ADC        = A2; // Sensor Suhu (NTC Thermistor / LM35)
const int PIN_ESTOP_BUTTON    = 2;  // Tombol Emergency Stop (Pull-Up)

// State Variabel
float pack_voltage = 350.2;
float pack_current = -45.1;
float pack_temp = 29.4;
float soc = 64.5;
bool contactor_closed = true;
bool estop_active = false;
int fan_pwm_percent = 35; // 0 - 100%

unsigned long last_send_time = 0;
const unsigned long SEND_INTERVAL_MS = 1000; // Kirim tiap 1 detik

void setup() {
  Serial.begin(115200);
  
  pinMode(PIN_CONTACTOR_RELAY, OUTPUT);
  pinMode(PIN_COOLING_FAN_PWM, OUTPUT);
  pinMode(PIN_ESTOP_BUTTON, INPUT_PULLUP);

  // Status awal relay kontaktor
  digitalWrite(PIN_CONTACTOR_RELAY, HIGH);
  analogWrite(PIN_COOLING_FAN_PWM, map(fan_pwm_percent, 0, 100, 0, 255));

  // Tanda booting selesai
  Serial.println("{\"msg\":\"ECOBAT_ARDUINO_ONLINE\",\"baud\":115200,\"version\":\"1.0\"}");
}

// Fungsi membaca perintah dari Website ECOBAT
void parseCommand(String cmd) {
  if (cmd.indexOf("SET_CONTACTOR") >= 0) {
    if (cmd.indexOf("CLOSED") >= 0 || cmd.indexOf("true") >= 0) {
      contactor_closed = true;
      digitalWrite(PIN_CONTACTOR_RELAY, HIGH);
      Serial.println("{\"ack\":\"SET_CONTACTOR\",\"state\":\"CLOSED\"}");
    } else {
      contactor_closed = false;
      digitalWrite(PIN_CONTACTOR_RELAY, LOW);
      Serial.println("{\"ack\":\"SET_CONTACTOR\",\"state\":\"OPEN\"}");
    }
  } else if (cmd.indexOf("SET_FAN_PWM") >= 0) {
    int idx = cmd.indexOf("\"value\":");
    if (idx >= 0) {
      fan_pwm_percent = cmd.substring(idx + 8).toInt();
      fan_pwm_percent = constrain(fan_pwm_percent, 0, 100);
      analogWrite(PIN_COOLING_FAN_PWM, map(fan_pwm_percent, 0, 100, 0, 255));
      Serial.print("{\"ack\":\"SET_FAN_PWM\",\"pwm\":");
      Serial.print(fan_pwm_percent);
      Serial.println("}");
    }
  } else if (cmd.indexOf("TRIGGER_ESTOP") >= 0) {
    estop_active = true;
    contactor_closed = false;
    digitalWrite(PIN_CONTACTOR_RELAY, LOW);
    Serial.println("{\"ack\":\"ESTOP_ACTIVATED\",\"contactor\":\"OPEN\"}");
  } else if (cmd.indexOf("RESET_ESTOP") >= 0) {
    estop_active = false;
    contactor_closed = true;
    digitalWrite(PIN_CONTACTOR_RELAY, HIGH);
    Serial.println("{\"ack\":\"ESTOP_RESET\",\"contactor\":\"CLOSED\"}");
  }
}

void loop() {
  // 1. Terima Perintah Kontrol dari Website
  if (Serial.available()) {
    String incoming = Serial.readStringUntil('\n');
    incoming.trim();
    if (incoming.length() > 0) {
      parseCommand(incoming);
    }
  }

  // 2. Cek Tombol Emergency Stop Fisik
  if (digitalRead(PIN_ESTOP_BUTTON) == LOW && !estop_active) {
    estop_active = true;
    contactor_closed = false;
    digitalWrite(PIN_CONTACTOR_RELAY, LOW);
    Serial.println("{\"alert\":\"PHYSICAL_ESTOP_TRIPPED\"}");
  }

  // 3. Kirim Telemetri Sensor Baterai ke Dashboard (Format JSON 1 Baris)
  if (millis() - last_send_time >= SEND_INTERVAL_MS) {
    last_send_time = millis();

    // Baca sensor fisik atau gunakan nilai dinamis
    // pack_voltage = (analogRead(PIN_VOLTAGE_ADC) / 1023.0) * 400.0;
    // pack_current = ((analogRead(PIN_CURRENT_ADC) - 512) / 512.0) * 100.0;
    // pack_temp    = (analogRead(PIN_TEMP_ADC) / 1023.0) * 100.0;

    // Dinamika simulasi demo jika sensor belum terpasang
    if (contactor_closed && !estop_active) {
      pack_current = -42.0 + (random(-15, 15) / 10.0);
      pack_temp = 29.0 + (fan_pwm_percent > 50 ? -0.4 : 0.6);
      soc = max(5.0f, soc - 0.02f);
    } else {
      pack_current = 0.0;
    }
    pack_voltage = 310.0 + (soc / 100.0) * 70.0;

    // Kirim JSON Telemetry ke Serial
    Serial.print("{\"voltage\":");
    Serial.print(pack_voltage, 1);
    Serial.print(",\"current\":");
    Serial.print(pack_current, 1);
    Serial.print(",\"temperature\":");
    Serial.print(pack_temp, 1);
    Serial.print(",\"soc\":");
    Serial.print(soc, 1);
    Serial.print(",\"contactor\":");
    Serial.print(contactor_closed ? "\"CLOSED\"" : "\"OPEN\"");
    Serial.print(",\"fan_pwm\":");
    Serial.print(fan_pwm_percent);
    Serial.print(",\"estop\":");
    Serial.print(estop_active ? "true" : "false");
    
    // Array 16 Tegangan Sel Seri (16S)
    Serial.print(",\"cells\":[");
    float base_v = pack_voltage / 96.0;
    for (int i = 0; i < 16; i++) {
      float cv = base_v + (random(-8, 8) / 1000.0);
      Serial.print(cv, 3);
      if (i < 15) Serial.print(",");
    }
    Serial.println("]}");
  }
}

