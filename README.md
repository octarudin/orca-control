# ORCA Control

**Online Remote Control for Air Conditioners**

ORCA menyatukan perintah kendali AC lintas merek dalam satu antarmuka. Firmware ESP32 berbasis ESP-IDF ini menerjemahkan perintah seperti mengubah suhu, mode, kecepatan kipas, atau swing menjadi frame inframerah (IR) sesuai profil yang dipilih. ESP32 mengirimkan frame melalui periferal RMT dan menyimpan konfigurasi terakhir secara lokal di NVS.

Versi ini dikendalikan lewat konsol serial USB/UART dan menggunakan satu profil aktif per build. Akses online, kendali beberapa unit secara terpusat, dan pemantauan kondisi aktual AC adalah arah pengembangan. Perintah `STATUS` menampilkan state lokal firmware.

## Wiring pemancar IR

Contoh rangkaian untuk ESP32 dengan transistor NPN 2N2222 atau PN2222A, LED IR 940 nm, dan suplai 5 V. GPIO4 aktif tinggi dan mengendalikan transistor. Gunakan ground yang sama untuk ESP32 dan suplai 5 V.

```text
+5 V ── 220 Ω ── anoda LED IR → katoda ── kolektor NPN
GPIO4 ── 1 kΩ ───────────────────────── basis NPN
GND ESP32 ───────────────────────────── emitor NPN ── GND suplai 5 V
```

Periksa pinout transistor dan polaritas LED pada datasheet komponen. Hubungkan USB ESP32 ke komputer untuk flash dan akses konsol serial. Jika perlu memakai pin output lain, ubah `IR_GPIO` di [`main/main.c`](main/main.c).

## Dukungan AC

Kompatibilitas mengikuti **protokol remote**, sehingga model lain dari merek yang sama perlu diperiksa secara terpisah.

| Merek | Remote atau protokol IR | Profil firmware |
| --- | --- | --- |
| General | AR-JE6, berdasarkan rekaman sinyal untuk unit ASG7ASCCW | `AC_PROFILE_GENERAL_ARJE6` (default) |
| Daikin | R04089036296A (Daikin64) | `AC_PROFILE_DAIKIN64_R040` |
| Daikin | ARC480A33 (Daikin152) | `AC_PROFILE_DAIKIN_ARC480A33` |
| Panasonic | A75C2656 (AC32) | `AC_PROFILE_PANASONIC_AC32` |
| Panasonic | A75C3623 (AC216) | `AC_PROFILE_PANASONIC_AC216` |
| Sharp | RG10B | `AC_PROFILE_SHARP_RG10B` |

Tabel mencantumkan profil yang sudah diimplementasikan. Untuk batas pengujian dan rincian frame, lihat [dokumentasi protokol IR](docs/IR_FRAME_FORMATS.md). Pilih profil di [`main/main.c`](main/main.c), lalu build dan flash ulang. Ketik `HELP` untuk melihat perintah yang tersedia pada profil itu.

## Build dan penggunaan

Jalankan dari terminal ESP-IDF 5.5.4 dengan ESP32 terhubung melalui USB. Ganti `COM3` dengan port board Anda.

```sh
idf.py set-target esp32
idf.py build
idf.py -p COM3 flash monitor
```

Konsol berjalan pada **115200 baud**. Jika terminal monitor tidak mengirim teks, keluar dengan `Ctrl+]` dan buka port yang sama di terminal serial dengan konfigurasi **115200 8N1**. Contoh perintah untuk General AR-JE6:

```text
HELP
ON
COOL
TEMP 22
STATUS
OFF
```

## Struktur proyek

```text
.
├── CMakeLists.txt  Konfigurasi build ESP-IDF
├── main/          Titik masuk firmware, pemilihan profil, dan GPIO IR
├── common/        Pengendali AC, pemancar IR, penyimpanan NVS, dan konsol UART
├── protocols/     Encoder dan profil untuk setiap protokol remote
├── docs/          Format frame IR dan catatan validasi
└── tests/         Uji encoder General AR-JE6 di komputer
```
