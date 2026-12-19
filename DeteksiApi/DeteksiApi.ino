
/*
  Sistem Deteksi Kebakaran IoT (3 level: AMAN / WASPADA / BAHAYA)
  ESP32 + Flame Sensor + MQ-2 (asap) + Relay (Kipas) + Buzzer + Telegram
  Library: UniversalTelegramBot (Brian Lough), ArduinoJson

  Konsep level:
   AMAN    : tidak ada asap, tidak ada api
   WASPADA : asap melewati ambang, belum ada api
             buzzer putus-putus, kipas buang asap
   BAHAYA  : api terdeteksi (dengan/tanpa asap)
             buzzer menyala terus, kipas aktif
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include "secrets.h"

// ====== PIN ======
const int PIN_FLAME  = 34;
const int PIN_MQ2    = 35;
const int PIN_RELAY  = 26;
const int PIN_BUZZER = 15;

// ====== PENGATURAN ======
const bool RELAY_ACTIVE_LOW = true;

const int ASAP_ON  = 1500;
const int ASAP_OFF = 1200;

const unsigned long WARMUP_MS = 60000;
const unsigned long NOTIF_INTERVAL = 15000;
const unsigned long POLL_INTERVAL = 1500;

enum Level {
  AMAN,
  WASPADA,
  BAHAYA
};

// ====== KONEKSI TELEGRAM ======
WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);

// ====== VARIABEL SISTEM ======
Level levelSekarang = AMAN;

bool asapTinggi = false;
bool kipasAuto = true;
bool buzzerMute = false;

int nilaiAsap = 0;

unsigned long lastNotif = 0;
unsigned long lastPoll = 0;
unsigned long lastBeep = 0;
unsigned long lastLog = 0;

bool beepState = false;

// ====== KENDALI PERANGKAT ======
void setKipas(bool on) {
  digitalWrite(PIN_RELAY, RELAY_ACTIVE_LOW ? !on : on);
}

void setBuzzer(bool on) {
  digitalWrite(PIN_BUZZER, (on && !buzzerMute) ? HIGH : LOW);
}

// ====== MENGIRIM TELEGRAM ======
void kirim(const String& pesan) {
  bot.sendMessage(CHAT_ID, pesan, "");
}

// ====== NAMA KONDISI ======
String namaLevel(Level l) {
  if (l == BAHAYA) {
    return "BAHAYA";
  }

  if (l == WASPADA) {
    return "WASPADA";
  }

  return "AMAN";
}

// ====== MEMBACA SENSOR ASAP ======
int bacaAsap() {
  long total = 0;

  for (int i = 0; i < 10; i++) {
    total += analogRead(PIN_MQ2);
    delay(2);
  }

  return total / 10;
}

// ====== MEMPROSES PESAN TELEGRAM ======
void handlePesan(int jumlah) {
  for (int i = 0; i < jumlah; i++) {

    if (String(bot.messages[i].chat_id) != CHAT_ID) {
      continue;
    }

    String teks = bot.messages[i].text;

    if (teks == "/start") {
      kirim(
        "Perintah:\n"
        "/status - cek kondisi\n"
        "/kipas_on - kipas ON (manual)\n"
        "/kipas_off - kipas OFF (manual)\n"
        "/auto - mode otomatis\n"
        "/mute - matikan suara buzzer\n"
        "/unmute - nyalakan suara buzzer"
      );
    }

    else if (teks == "/status") {
      kirim(
        "Level: " + namaLevel(levelSekarang) +
        "\nNilai asap: " + String(nilaiAsap) +
        "\nApi: " +
        (digitalRead(PIN_FLAME) == LOW ? "TERDETEKSI" : "tidak ada") +
        "\nMode kipas: " +
        (kipasAuto ? "otomatis" : "manual") +
        "\nBuzzer: " +
        (buzzerMute ? "mute" : "aktif")
      );
    }

    else if (teks == "/kipas_on") {
      kipasAuto = false;
      setKipas(true);
      kirim("Kipas ON (manual)");
    }

    else if (teks == "/kipas_off") {
      kipasAuto = false;
      setKipas(false);
      kirim("Kipas OFF (manual)");
    }

    else if (teks == "/auto") {
      kipasAuto = true;
      kirim("Mode kipas otomatis aktif");
    }

    else if (teks == "/mute") {
      buzzerMute = true;
      setBuzzer(false);
      kirim("Buzzer di-mute");
    }

    else if (teks == "/unmute") {
      buzzerMute = false;
      kirim("Buzzer aktif kembali");
    }
  }
}

// ====== INISIALISASI ======
void setup() {
  Serial.begin(115200);

  pinMode(PIN_FLAME, INPUT);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  analogSetPinAttenuation(PIN_MQ2, ADC_11db);

  setKipas(false);
  setBuzzer(false);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  client.setInsecure();

  Serial.print("Menghubungkan WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi terhubung");

  kirim(
    "Sistem deteksi kebakaran ONLINE. "
    "Sensor asap pemanasan 60 detik. "
    "Ketik /start untuk perintah."
  );
}

// ====== PROGRAM UTAMA ======
void loop() {
  unsigned long now = millis();

  // --- Baca sensor ---
  nilaiAsap = bacaAsap();

  bool warmup = (now < WARMUP_MS);

  if (!warmup) {
    if (nilaiAsap >= ASAP_ON) {
      asapTinggi = true;
    }

    if (nilaiAsap <= ASAP_OFF) {
      asapTinggi = false;
    }
  }

  bool api = (digitalRead(PIN_FLAME) == LOW);

  // --- Tentukan level ---
  Level baru = AMAN;

  if (api) {
    baru = BAHAYA;
  }
  else if (asapTinggi) {
    baru = WASPADA;
  }

  // --- Notifikasi perubahan kondisi ---
  if (baru != levelSekarang) {

    if (baru == BAHAYA) {
      kirim(
        "BAHAYA! Api terdeteksi!\n"
        "Nilai asap: " + String(nilaiAsap) +
        "\nBuzzer & kipas aktif."
      );
    }

    else if (baru == WASPADA) {
      kirim(
        "WASPADA: asap terdeteksi (nilai " +
        String(nilaiAsap) +
        "). Belum ada api. Kipas buang asap aktif."
      );
    }

    else {
      kirim("Kondisi kembali AMAN.");
    }

    lastNotif = now;
  }

  // --- Pengingat berkala saat BAHAYA ---
  else if (baru == BAHAYA &&
           now - lastNotif > NOTIF_INTERVAL) {

    kirim("MASIH BAHAYA! Api masih terdeteksi.");
    lastNotif = now;
  }

  levelSekarang = baru;

  // --- Kendali buzzer ---
  if (levelSekarang == BAHAYA) {
    setBuzzer(true);
  }

  else if (levelSekarang == WASPADA) {
    if (now - lastBeep > (beepState ? 200UL : 800UL)) {
      beepState = !beepState;
      lastBeep = now;
    }

    setBuzzer(beepState);
  }

  else {
    setBuzzer(false);
    beepState = false;
  }

  // --- Kendali kipas ---
  if (kipasAuto) {
    setKipas(levelSekarang != AMAN);
  }

  // --- Monitoring Serial ---
  if (now - lastLog > 1000) {
    Serial.printf(
      "Asap=%d | Api=%d | Level=%s%s\n",
      nilaiAsap,
      api,
      namaLevel(levelSekarang).c_str(),
      warmup ? " (pemanasan)" : ""
    );

    lastLog = now;
  }

  // --- Memeriksa pesan Telegram ---
  if (now - lastPoll > POLL_INTERVAL) {

    int n = 0;

    if (WiFi.status() == WL_CONNECTED) {
      n = bot.getUpdates(bot.last_message_received + 1);
    }

    while (n) {
      handlePesan(n);

      n = bot.getUpdates(
        bot.last_message_received + 1
      );
    }

    lastPoll = millis();
  }
}
