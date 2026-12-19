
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

// ====== OBJEK KONEKSI ======
WiFiClientSecure client;

// Bot akan diinisialisasi setelah konfigurasi
// kredensial lokal disiapkan.

// ====== VARIABEL SISTEM ======
Level levelSekarang = AMAN;

bool asapTinggi = false;
bool kipasAuto = true;
bool buzzerMute = false;
bool beepState = false;

int nilaiAsap = 0;

unsigned long lastNotif = 0;
unsigned long lastPoll = 0;
unsigned long lastBeep = 0;
unsigned long lastLog = 0;

// ====== INISIALISASI ======
void setup() {
  Serial.begin(115200);

  pinMode(PIN_FLAME, INPUT);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  analogSetPinAttenuation(PIN_MQ2, ADC_11db);

  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_RELAY, RELAY_ACTIVE_LOW ? HIGH : LOW);

  Serial.println("Sistem Deteksi Kebakaran IoT");
  Serial.println("Inisialisasi perangkat selesai.");
}

// ====== PROGRAM UTAMA ======
void loop() {
  // Fitur pembacaan sensor dan deteksi
  // akan ditambahkan pada tahap berikutnya.
}
