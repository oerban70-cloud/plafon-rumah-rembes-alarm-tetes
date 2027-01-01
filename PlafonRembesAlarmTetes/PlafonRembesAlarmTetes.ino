/*
 * Video YouTube (Short): https://youtube.com/shorts/x2JGYHhUwn8
 * Video tutorial lengkap: https://www.youtube.com/watch?v=ubGFJsiCwq8
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */
// Plafon Rumah Rembes Saat Hujan? Alarm Tetes Bunyi Duluan!
// ESP32 + papan sensor tetes analog (YL-83) + buzzer + 3 LED
// + LCD I2C + tombol bisu (+ Telegram opsional).
//
// Cara kerja:
//  - Papan sensor dipasang mendatar di atas plafon pada titik
//    rawan rembes; kotak ESP32 di dinding dalam ruangan.
//  - AO sensor dibaca di GPIO34, dirata-rata, lalu dipetakan
//    jadi persen basah hasil kalibrasi (0 kering, 100 basah).
//  - Persen >= AMBANG_ALARM_PERSEN selama 3 detik berturut-
//    turut -> status ALARM: buzzer bunyi putus-putus, LED
//    merah menyala, LCD "ALARM REMBES", Telegram opsional
//    terkirim SEKALI tiap masuk status ini.
//  - Persen >= AMBANG_WASPADA_PERSEN -> WASPADA: LED kuning.
//  - Di bawah itu -> KERING: LED hijau.
//  - Tombol GPIO14 membisukan buzzer 30 menit (LED/LCD tetap).
//
// Wiring:
//  - Sensor tetes : VCC -> 3V3, GND -> GND, AO -> GPIO34
//  - Buzzer aktif 5V: + -> 5V (VIN), - -> kolektor 2N2222,
//    emitor 2N2222 -> GND, basis <- GPIO13 lewat resistor 1k
//  - LED merah/kuning/hijau: GPIO25/26/27, seri 220 ohm ke GND
//  - Tombol bisu  : GPIO14 ke GND (INPUT_PULLUP, aktif LOW)
//  - LCD I2C 0x27 : SDA -> GPIO21, SCL -> GPIO22, VCC -> 5V
//  - Daya         : adaptor USB 5V ke VIN + GND
//
// Kalibrasi: buka Serial Monitor 115200, catat ADC saat papan
// kering dan saat ditetesi air, sesuaikan ADC_KERING dan
// ADC_BASAH. Modul YL-83 umum: ADC turun saat makin basah.
//
// Library (Library Manager):
//  - LiquidCrystal_I2C 1.1.2
//  - UniversalTelegramBot 1.3.0 + ArduinoJson 6.21.5
//    (hanya bila USE_TELEGRAM 1; ArduinoJson wajib v6)
// Compile: arduino-cli compile --fqbn esp32:esp32:esp32
//   PlafonRembesAlarmTetes

enum StatusPlafon { KERING, WASPADA, ALARM };

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------- KONFIGURASI ----------
#define USE_TELEGRAM 0  // 1 = kirim Telegram, 0 = alarm lokal saja

#define PIN_SENSOR_TETES 34  // ADC1, input analog saja
#define PIN_BUZZER 13        // ke basis 2N2222 lewat 1k
#define PIN_LED_MERAH 25
#define PIN_LED_KUNING 26
#define PIN_LED_HIJAU 27
#define PIN_TOMBOL_BISU 14   // INPUT_PULLUP, tekan = LOW
#define PIN_I2C_SDA 21
#define PIN_I2C_SCL 22
#define ALAMAT_LCD 0x27
#define KOLOM_LCD 16
#define BARIS_LCD 2

// Kalibrasi ADC 12-bit (0..4095) papan sensor tetes.
#define ADC_KERING 3600  // papan kering total
#define ADC_BASAH 1200   // papan basah kena tetes
#define AMBANG_WASPADA_PERSEN 15
#define AMBANG_ALARM_PERSEN 35
#define AMBANG_TURUN_PERSEN 10  // histeresis: alarm lepas di bawah ini

#define JUMLAH_SAMPEL_RATA 8
#define JEDA_SAMPEL_MS 10
#define INTERVAL_BACA_MS 1000
#define KONFIRMASI_ALARM_DETIK 3
#define DURASI_BISU_MS (30UL * 60UL * 1000UL)  // bisu 30 menit
#define DURASI_BUNYI_MS 250
#define DURASI_DIAM_MS 250
#define TIMEOUT_WIFI_MS 20000

// Isi sendiri bila USE_TELEGRAM 1. Jangan commit token asli.
const char *WIFI_SSID = "";
const char *WIFI_PASS = "";
const char *BOT_TOKEN = "";
const char *CHAT_ID = "";

// ---------- TELEGRAM OPSIONAL ----------
#if USE_TELEGRAM
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

WiFiClientSecure telegramClient;
UniversalTelegramBot bot(BOT_TOKEN, telegramClient);

void sambungWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long mulai = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - mulai < TIMEOUT_WIFI_MS) {
    delay(250);
  }
}

void kirimTelegram(const String &pesan) {
  if (WiFi.status() != WL_CONNECTED) return;
  bot.sendMessage(CHAT_ID, pesan, "");
}
#else
void sambungWiFi() {}
void kirimTelegram(const String &) {}
#endif

// ---------- STATUS ----------
LiquidCrystal_I2C lcd(ALAMAT_LCD, KOLOM_LCD, BARIS_LCD);
StatusPlafon statusSekarang = KERING;
int hitungAlarm = 0;
int persenTerakhir = 0;
unsigned long bacaTerakhir = 0;
unsigned long bisuSampai = 0;
unsigned long waktuBuzzer = 0;
bool buzzerMenyala = false;
bool tombolSebelumnya = HIGH;

// Baca AO sensor: rata-rata beberapa sampel anti-lonjakan.
int bacaAdcSensor() {
  long jumlah = 0;
  for (int i = 0; i < JUMLAH_SAMPEL_RATA; i++) {
    jumlah += analogRead(PIN_SENSOR_TETES);
    delay(JEDA_SAMPEL_MS);
  }
  return (int)(jumlah / JUMLAH_SAMPEL_RATA);
}

// Petakan ADC ke persen basah 0..100 (ADC turun = makin basah).
int adcKePersenBasah(int adc) {
  long persen = map(adc, ADC_KERING, ADC_BASAH, 0, 100);
  if (persen < 0) persen = 0;
  if (persen > 100) persen = 100;
  return (int)persen;
}

const char *namaStatus(StatusPlafon status) {
  if (status == ALARM) return "ALARM REMBES";
  if (status == WASPADA) return "WASPADA";
  return "KERING AMAN";
}

void tampilkanLcd(int persen, StatusPlafon status) {
  lcd.setCursor(0, 0);
  lcd.print("Plafon: ");
  lcd.print(persen);
  lcd.print("% basah  ");
  lcd.setCursor(0, 1);
  lcd.print(namaStatus(status));
  lcd.print("      ");
}

// LED + buzzer mengikuti status; non-blocking dengan millis().
void kendaliAlarm(StatusPlafon status) {
  unsigned long sekarang = millis();
  digitalWrite(PIN_LED_MERAH, status == ALARM ? HIGH : LOW);
  digitalWrite(PIN_LED_KUNING, status == WASPADA ? HIGH : LOW);
  digitalWrite(PIN_LED_HIJAU, status == KERING ? HIGH : LOW);

  bool bolehBunyi = (status == ALARM) && (sekarang >= bisuSampai);
  if (!bolehBunyi) {
    digitalWrite(PIN_BUZZER, LOW);
    buzzerMenyala = false;
    return;
  }
  unsigned long durasi = buzzerMenyala ? DURASI_BUNYI_MS : DURASI_DIAM_MS;
  if (sekarang - waktuBuzzer >= durasi) {
    waktuBuzzer = sekarang;
    buzzerMenyala = !buzzerMenyala;
    digitalWrite(PIN_BUZZER, buzzerMenyala ? HIGH : LOW);
  }
}

// Tombol bisu: tepi turun membisukan buzzer 30 menit.
void periksaTombol() {
  bool tombol = digitalRead(PIN_TOMBOL_BISU);
  if (tombolSebelumnya == HIGH && tombol == LOW) {
    bisuSampai = millis() + DURASI_BISU_MS;
    Serial.println("Buzzer dibisukan 30 menit.");
  }
  tombolSebelumnya = tombol;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_LED_KUNING, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  pinMode(PIN_TOMBOL_BISU, INPUT_PULLUP);
  digitalWrite(PIN_BUZZER, LOW);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Alarm Tetes");
  lcd.setCursor(0, 1);
  lcd.print("Plafon Rembes");

  sambungWiFi();
  Serial.println("Alarm tetes plafon siap. Kalibrasi ADC_KERING/ADC_BASAH.");
}

void loop() {
  periksaTombol();
  kendaliAlarm(statusSekarang);

  unsigned long sekarang = millis();
  if (sekarang - bacaTerakhir < INTERVAL_BACA_MS) return;
  bacaTerakhir = sekarang;

  int adc = bacaAdcSensor();
  persenTerakhir = adcKePersenBasah(adc);
  Serial.print("ADC=");
  Serial.print(adc);
  Serial.print(" persenBasah=");
  Serial.println(persenTerakhir);

  StatusPlafon statusBaru = statusSekarang;
  if (persenTerakhir >= AMBANG_ALARM_PERSEN) {
    hitungAlarm++;
    if (hitungAlarm >= KONFIRMASI_ALARM_DETIK) statusBaru = ALARM;
    else if (statusSekarang != ALARM) statusBaru = WASPADA;
  } else if (persenTerakhir >= AMBANG_WASPADA_PERSEN) {
    hitungAlarm = 0;
    if (statusSekarang != ALARM) statusBaru = WASPADA;
  } else if (persenTerakhir < AMBANG_TURUN_PERSEN) {
    hitungAlarm = 0;
    statusBaru = KERING;
  } else {
    hitungAlarm = 0;
    if (statusSekarang == KERING) statusBaru = WASPADA;
  }

  if (statusBaru != statusSekarang) {
    statusSekarang = statusBaru;
    Serial.print("Status: ");
    Serial.println(namaStatus(statusSekarang));
    if (statusSekarang == ALARM) {
      sambungWiFi();
      kirimTelegram("ALARM REMBES! Papan sensor di atas plafon basah " +
                    String(persenTerakhir) +
                    " persen. Periksa titik bocornya.");
    }
  }
  tampilkanLcd(persenTerakhir, statusSekarang);
}
