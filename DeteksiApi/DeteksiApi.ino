
/*
  Sistem Deteksi Kebakaran IoT
  ESP32 + Flame Sensor + MQ-2
  Relay (Kipas) + Buzzer + Telegram

  Level kondisi:
  AMAN    : tidak ada asap dan api
  WASPADA : asap terdeteksi, belum ada api
  BAHAYA  : api terdeteksi
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include "secrets.h"

// ====== KONEKSI TELEGRAM ======
WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);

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
unsigned long lastPoll = 0;
unsigned long lastBeep = 0;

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

// ====== NAMA KONDISI ======
String namaLevel(Level level) {
  if (level == AMAN) {
    return "AMAN";
  }
  else if (level == WASPADA) {
    return "WASPADA";
  }

  return "BAHAYA";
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
  if (kipasAuto) {
    setKipas(levelSekarang != AMAN);
  }

  if (levelSekarang == BAHAYA) {
    beepState = true;
    setBuzzer(true);
  }
  else if (levelSekarang == WASPADA) {
    if (millis() - lastBeep >= 500) {
      lastBeep = millis();
      beepState = !beepState;
    }

    setBuzzer(beepState);
  }
  else {
    beepState = false;
    setBuzzer(false);
  }
}

// ====== MENGIRIM PESAN TELEGRAM ======
void kirimTelegram(String pesan) {
  if (WiFi.status() == WL_CONNECTED) {
    bot.sendMessage(CHAT_ID, pesan, "");
  }
}

// ====== MENAMPILKAN STATUS SISTEM ======
String buatPesanStatus() {
  String pesan = "STATUS SISTEM DETEKSI KEBAKARAN\n\n";

  pesan += "Kondisi: ";
  pesan += namaLevel(levelSekarang);

  pesan += "\nNilai asap: ";
  pesan += String(nilaiAsap);

  pesan += "\nKipas: ";
  if (kipasAuto) {
    pesan += "Mode otomatis";
  }
  else {
    pesan += "Mode manual";
  }

  pesan += "\nBuzzer: ";
  pesan += buzzerMute ? "Mute" : "Aktif";

  return pesan;
}

// ====== MEMPROSES PERINTAH TELEGRAM ======
void handleNewMessages(int jumlahPesan) {
  for (int i = 0; i < jumlahPesan; i++) {

    // Hanya menerima perintah dari pemilik Chat ID
    if (bot.messages[i].chat_id != String(CHAT_ID)) {
      continue;
    }

    String pesan = bot.messages[i].text;
    String jawaban = "";

    if (pesan == "/start") {
      jawaban =
        "SISTEM DETEKSI KEBAKARAN\n\n"
        "Daftar perintah:\n"
        "/status - Cek kondisi sistem\n"
        "/kipas_on - Nyalakan kipas\n"
        "/kipas_off - Matikan kipas\n"
        "/auto - Aktifkan mode otomatis\n"
        "/mute - Matikan suara buzzer\n"
        "/unmute - Aktifkan suara buzzer";
    }

    else if (pesan == "/status") {
      jawaban = buatPesanStatus();
    }

    else if (pesan == "/kipas_on") {
      kipasAuto = false;
      setKipas(true);
      jawaban = "Kipas dinyalakan secara manual.";
    }

    else if (pesan == "/kipas_off") {
      kipasAuto = false;
      setKipas(false);
      jawaban = "Kipas dimatikan secara manual.";
    }

    else if (pesan == "/auto") {
      kipasAuto = true;
      kontrolPerangkat();
      jawaban = "Mode kipas otomatis diaktifkan.";
    }

    else if (pesan == "/mute") {
      buzzerMute = true;
      setBuzzer(false);
      jawaban = "Buzzer berhasil dimatikan suaranya.";
    }

    else if (pesan == "/unmute") {
      buzzerMute = false;
      kontrolPerangkat();
      jawaban = "Suara buzzer diaktifkan kembali.";
    }

    else {
      jawaban = "Perintah tidak dikenal. Ketik /start untuk melihat daftar perintah.";
    }

    bot.sendMessage(CHAT_ID, jawaban, "");
  }
}

// ====== KONEKSI WIFI ======
void koneksiWiFi() {
  Serial.print("Menghubungkan ke WiFi");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi berhasil terhubung.");
  Serial.print("IP ESP32: ");
  Serial.println(WiFi.localIP());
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

  koneksiWiFi();

  client.setInsecure();

  kirimTelegram(
    "Sistem Deteksi Kebakaran berhasil terhubung ke WiFi."
  );
}

// ====== PROGRAM UTAMA ======
void loop() {
  if (millis() - waktuMulai < WARMUP_MS) {
    Serial.println("Sensor MQ-2 sedang pemanasan...");
    delay(1000);
    return;
  }

  levelSekarang = deteksiKondisi();

  kontrolPerangkat();

  Serial.print("Nilai Asap: ");
  Serial.print(nilaiAsap);

  Serial.print(" | Kondisi: ");
  Serial.println(namaLevel(levelSekarang));

  // Memeriksa pesan Telegram secara berkala
  if (WiFi.status() == WL_CONNECTED &&
      millis() - lastPoll >= POLL_INTERVAL) {

    lastPoll = millis();

    int jumlahPesan = bot.getUpdates(
      bot.last_message_received + 1
    );

    while (jumlahPesan > 0) {
      handleNewMessages(jumlahPesan);

      jumlahPesan = bot.getUpdates(
        bot.last_message_received + 1
      );
    }
  }

  delay(500);
}
