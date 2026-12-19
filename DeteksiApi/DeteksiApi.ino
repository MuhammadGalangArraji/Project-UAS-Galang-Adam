
/*
  Sistem Deteksi Kebakaran IoT
  ESP32 + Flame Sensor + MQ-2
  Relay (Kipas) + Buzzer + Telegram

  Tiga level kondisi:
  AMAN    : tidak ada asap dan api
  WASPADA : asap terdeteksi, belum ada api
  BAHAYA  : api terdeteksi
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>

// ====== KONFIGURASI WIFI DAN TELEGRAM ======
// Kredensial asli akan disimpan secara lokal,
// tidak dimasukkan ke repository publik.

// ====== PIN PERANGKAT ======
const int PIN_FLAME  = 34;
const int PIN_MQ2    = 35;
const int PIN_RELAY  = 26;
const int PIN_BUZZER = 15;

// ====== PENGATURAN SISTEM ======
const bool RELAY_ACTIVE_LOW = true;

const int ASAP_ON  = 1500;
const int ASAP_OFF = 1200;

const unsigned long WARMUP_MS = 60000;
const unsigned long NOTIF_INTERVAL = 15000;
const unsigned long POLL_INTERVAL = 1500;

// ====== LEVEL DETEKSI ======
enum Level {
  AMAN,
  WASPADA,
  BAHAYA
};

// ====== VARIABEL SISTEM ======
Level levelSekarang = AMAN;

bool asapTinggi = false;
bool kipasAuto = true;
bool buzzerMute = false;
bool beepState = false;

int nilaiAsap = 0;

unsigned long waktuMulai = 0;
unsigned long lastNotif = 0;
unsigned long lastPoll = 0;
unsigned long lastBeep = 0;
unsigned long lastLog = 0;

// ====== MEMBACA SENSOR ASAP ======
int bacaAsap() {
  long total = 0;

  for (int i = 0; i < 10; i++) {
    total += analogRead(PIN_MQ2);
    delay(2);
  }

  return total / 10;
}

// ====== MENENTUKAN LEVEL DETEKSI ======
Level deteksiKondisi() {
  bool apiTerdeteksi = (digitalRead(PIN_FLAME) == LOW);

  nilaiAsap = bacaAsap();

  if (nilaiAsap >= ASAP_ON) {
    asapTinggi = true;
  }
  else if (nilaiAsap <= ASAP_OFF) {
    asapTinggi = false;
  }

  if (apiTerdeteksi) {
    return BAHAYA;
  }

  if (asapTinggi) {
    return WASPADA;
  }

  return AMAN;
}

// ====== KENDALI KIPAS ======
void setKipas(bool on) {
  if (RELAY_ACTIVE_LOW) {
    digitalWrite(PIN_RELAY, on ? LOW : HIGH);
  }
  else {
    digitalWrite(PIN_RELAY, on ? HIGH : LOW);
  }
}

// ====== KENDALI BUZZER ======
void setBuzzer(bool on) {
  digitalWrite(PIN_BUZZER, (on && !buzzerMute) ? HIGH : LOW);
}

// ====== OTOMATISASI PERANGKAT ======
void kontrolPerangkat() {
  // Kipas otomatis menyala saat kondisi tidak AMAN
  if (kipasAuto) {
    setKipas(levelSekarang != AMAN);
  }

  // Buzzer menyala terus saat BAHAYA
  if (levelSekarang == BAHAYA) {
    beepState = true;
    setBuzzer(true);
  }

  // Buzzer berkala saat WASPADA
  else if (levelSekarang == WASPADA) {
    if (millis() - lastBeep >= 500) {
      lastBeep = millis();
      beepState = !beepState;
    }

    setBuzzer(beepState);
  }

  // Semua perangkat peringatan mati saat AMAN
  else {
    beepState = false;
    setBuzzer(false);
  }
}

// ====== INISIALISASI ======
void setup() {
  Serial.begin(115200);

  pinMode(PIN_FLAME, INPUT);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  analogSetPinAttenuation(PIN_MQ2, ADC_11db);

  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_RELAY, RELAY_ACTIVE_LOW ? HIGH : LOW);

  waktuMulai = millis();

  Serial.println("Sistem Deteksi Kebakaran IoT");
  Serial.println("Inisialisasi perangkat selesai.");
}

// ====== PROGRAM UTAMA ======
void loop() {
  if (millis() - waktuMulai < WARMUP_MS) {
    Serial.println("Sensor MQ-2 sedang pemanasan...");
    delay(1000);
    return;
  }

  levelSekarang = deteksiKondisi();

  // Mengendalikan kipas dan buzzer
  kontrolPerangkat();

  Serial.print("Nilai Asap: ");
  Serial.print(nilaiAsap);

  Serial.print(" | Kondisi: ");

  if (levelSekarang == AMAN) {
    Serial.println("AMAN");
  }
  else if (levelSekarang == WASPADA) {
    Serial.println("WASPADA");
  }
  else {
    Serial.println("BAHAYA");
  }

  delay(500);
}
