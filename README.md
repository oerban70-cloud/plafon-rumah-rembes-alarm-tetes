# Alarm Tetes Plafon Rembes — ESP32 + Sensor Tetes

Plafon rumah rembes saat hujan biasanya ketahuan setelah
noda cokelat membesar atau plafon jebol, padahal tetes
pertama sudah jatuh jauh sebelumnya di atas plafon. Alat
ini memasang papan sensor tetes di atas plafon pada titik
rawan, lalu membunyikan alarm di dalam ruangan sebelum
nodanya membesar.

Video YouTube (Short): https://youtube.com/shorts/x2JGYHhUwn8
Video tutorial lengkap: https://www.youtube.com/watch?v=ubGFJsiCwq8
Channel: Sagalana — https://www.youtube.com/@sagalana8347

## Cara kerja

- Papan sensor tetes analog (YL-83) dipasang mendatar di
  atas plafon pada titik rawan rembes yang sudah diketahui
  (bawah sambungan genteng, talang, atau bekas noda lama).
- Kabel tiga kawat turun ke kotak ESP32 di dinding dalam
  ruangan setinggi mata: LCD, buzzer, tiga LED, tombol bisu.
- AO sensor dibaca di GPIO34, dirata-rata, lalu dipetakan
  jadi persen basah hasil kalibrasi (0 kering, 100 basah).
- Persen basah melewati 35% selama 3 detik berturut-turut:
  buzzer bunyi putus-putus, LED merah menyala, LCD
  "ALARM REMBES". Telegram opsional mengirim pesan sekali
  ke HP pemilik tiap masuk status alarm.
- Waspada mulai 15% (LED kuning), kering di bawah 10%
  (LED hijau, histeresis). Tombol membisukan buzzer
  30 menit tanpa mematikan LED/LCD.

## Wiring

| Bagian | Pin ESP32 | Catatan |
|---|---|---|
| Sensor tetes VCC | 3V3 | papan YL-83 di atas plafon |
| Sensor tetes GND | GND | |
| Sensor tetes AO | GPIO34 | analog persen basah |
| Buzzer aktif 5V + | 5V (VIN) | - ke kolektor 2N2222 |
| Basis 2N2222 | GPIO13 | lewat resistor 1k, emitor GND |
| LED merah | GPIO25 | seri 220 ohm ke GND, alarm |
| LED kuning | GPIO26 | seri 220 ohm ke GND, waspada |
| LED hijau | GPIO27 | seri 220 ohm ke GND, kering |
| Tombol bisu | GPIO14 | ke GND, pull-up internal |
| LCD I2C SDA/SCL | GPIO21/GPIO22 | alamat 0x27, VCC 5V |
| Daya | VIN 5V | adaptor USB 5V PLN |

Skema lengkap: `schematic.png`.

## Kalibrasi

Buka Serial Monitor 115200, catat ADC saat papan kering
dan saat ditetesi air, lalu sesuaikan `ADC_KERING`
(awal 3600) dan `ADC_BASAH` (awal 1200) di sketch.
Modul YL-83 yang umum: ADC turun saat makin basah.
Uji tetesi air tiap awal musim hujan dan bersihkan papan
dari debu/karat berkala.

## Konfigurasi

Semua ambang dan pin ada sebagai konstanta bernama di
bagian atas sketch. Telegram opsional: ubah
`USE_TELEGRAM` menjadi 1 lalu isi `WIFI_SSID`, `WIFI_PASS`,
`BOT_TOKEN`, dan `CHAT_ID` sendiri. Jangan commit token
asli ke repo publik.

## Library

- LiquidCrystal_I2C 1.1.2 (`libraries/LiquidCrystal_I2C.zip`)
- UniversalTelegramBot 1.3.0 + ArduinoJson 6.21.5, hanya
  bila Telegram aktif (`libraries/`; ArduinoJson wajib v6)

## Verifikasi compile

Arduino-cli 1.6.0, ESP32 core 4.0.0, board esp32:esp32:esp32,
30 Des 2026:

- Alarm lokal (`USE_TELEGRAM 0`): sketch 322.753 byte
  (24% flash), RAM global 24.728 byte (7%).
- Telegram aktif (`USE_TELEGRAM 1`): sketch 1.094.465 byte
  (83% flash), RAM global 52.016 byte (15%).

## Batas jujur

- Hanya memantau titik tempat papan sensor dipasang,
  bukan seluruh atap. Rembes di titik lain tidak terdeteksi.
- Tidak memperbaiki genteng/talang; sumber bocor tetap
  harus diperbaiki sesudah alarm bunyi.
- Alarm lokal butuh penghuni mendengar; Telegram butuh
  WiFi + internet rumah hidup. Mati lampu = alat mati
  (belum ada baterai cadangan).
- Jauhkan kabel sensor dari instalasi listrik 220V.
- Belum tes fisik pada plafon tertentu; angka persen di
  video adalah contoh kalibrasi.

Lisensi MIT, lihat `LICENSE`.
