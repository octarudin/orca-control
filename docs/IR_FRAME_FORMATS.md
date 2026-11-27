# Dokumentasi frame IR

Dokumen ini menjelaskan frame yang **benar-benar dibentuk oleh implementasi
saat ini**, bukan spesifikasi resmi dari produsen. Sumber acuannya adalah
encoder di direktori `protocols/`.

## Konvensi

- Semua durasi menggunakan mikrodetik (`us`).
- Waveform selalu dimulai dengan `MARK`, kemudian bergantian
  `MARK, SPACE, MARK, SPACE, ...`.
- `MARK` dimodulasi pada carrier protokol dengan duty cycle 50%.
- Semua byte data dikirim berurutan dari indeks terendah.
- Semua bit di dalam byte dikirim **LSB-first** (bit 0 lebih dahulu).
- Notasi `B[n]` berarti byte payload pada indeks `n`, dimulai dari nol.
- `~x` berarti komplemen 8-bit dari `x`.
- Byte atau bit yang tidak diubah maupun dibaca oleh implementasi ditandai
  `tetap/reserved`. Maknanya sengaja tidak ditebak.

## Ringkasan

| Protokol | Carrier | Payload logis | Jumlah durasi maksimum |
|---|---:|---:|---:|
| General AR-JE6 | 38 kHz | 15 byte state atau 6 byte command | 244 |
| Daikin64 R04089036296A | 38 kHz | 8 byte / 64 bit | 138 |
| Daikin152 ARC480A33 | 38 kHz | 19 byte / 152 bit | 320 |
| Panasonic AC32 A75C2656 | 37 kHz | 32 bit state atau 16 bit swing | 272 |
| Panasonic AC216 A75C3623 | 37 kHz | 27 byte / 216 bit, 2 section | 439 |
| Sharp RG10B | 38 kHz | 6 byte / 48 bit per packet | 299 (3 packet) |

## General AR-JE6

Implementasi ini berasal dari capture remote General AR-JE6 untuk unit
General ASG7ASCCW. Formatnya termasuk keluarga Fujitsu, tetapi payload
dibentuk secara eksplisit dari capture dan tidak bergantung pada preset model
remote Fujitsu tertentu.

### Bentuk waveform

```text
Header
  MARK 3324, SPACE 1574

Data, LSB-first
  bit 0 = MARK 448, SPACE 390
  bit 1 = MARK 448, SPACE 1182

Penutup
  MARK 448, SPACE 8100
```

Carrier 38 kHz dengan duty cycle 50%. Frame state 15 byte menghasilkan 244
durasi, sedangkan command pendek 6 byte menghasilkan 100 durasi. Tidak ada
pengulangan otomatis.

### Frame state 15 byte

```text
14 63 00 10 10 FC 08 30 TT MM FF 00 00 00 CC
```

| Byte | Bit | Isi |
|---:|---:|---|
| 0..7 | 7..0 | Prefix tetap `14 63 00 10 10 FC 08 30` |
| 8 | 7..4 | Suhu: `C - 16`, sehingga 16..30 C menjadi `0x0..0xE` |
| 8 | 3 | Flag khusus mode AUTO; `1` untuk AUTO |
| 8 | 2..1 | Tetap `0` |
| 8 | 0 | One-shot power-on: `1` hanya ketika mengirim perintah ON |
| 9 | 7..0 | Mode: auto `0`, cool `1`, dry `2`, fan `3` |
| 10 | 7..0 | Fan: auto `0`, high `1`, medium `2`, low `3`, quiet `4` |
| 11..13 | 7..0 | Tetap `0` |
| 14 | 7..0 | Checksum |

Checksum membuat jumlah seluruh 15 byte sama dengan `0x9B` secara modulo
256:

```text
B[14] = (0x9B - sum(B[0..13])) & 0xFF
```

Contoh ON, cool, 19 C, fan high:

```text
14 63 00 10 10 FC 08 30 31 01 01 00 00 00 9D
```

Contoh update state yang sama tanpa pulsa ON:

```text
14 63 00 10 10 FC 08 30 30 01 01 00 00 00 9E
```

Bit power pada byte 8 bukan status power permanen. OFF selalu memakai frame
pendek. Profil controller menyimpan status power lokal dan menghapus command
one-shot setelah transmisi berhasil.

### Frame command pendek 6 byte

| Command | Payload |
|---|---|
| Power off | `14 63 00 10 10 02` |
| Step vertikal (`SET`) | `14 63 00 10 10 6C` |
| Toggle swing vertikal (`SWING`) | `14 63 00 10 10 6D` |

Frame pendek tidak memakai checksum frame panjang. Posisi flap absolut tidak
dapat diketahui; `SET` hanya meminta satu langkah dan `SWING` hanya melakukan
toggle.

### Batas validasi capture

- Encoder menerima 16..30 C berdasarkan format protokol.
- Capture AR-JE6 yang tersedia memvalidasi langsung suhu 19..22 C.
- Mode yang didukung: auto, cool, dry, dan fan; heat tidak diaktifkan tanpa
  bukti capture.
- Ketika memilih dry melalui profile controller, fan dipindahkan ke auto
  sesuai capture yang tersedia.

## Daikin64 R04089036296A

### Bentuk waveform

```text
Leader x2
  MARK 9800, SPACE 9800
  MARK 9800, SPACE 9800

Header
  MARK 4600, SPACE 2500

Data: 8 byte, LSB-first
  bit 0 = MARK 350, SPACE 382
  bit 1 = MARK 350, SPACE 954

Penutup
  MARK 350, SPACE 20300
  MARK 4600, SPACE 100000
```

Totalnya selalu 138 durasi. Pasangan terakhir adalah trailing header/gap
yang memang ditambahkan encoder, bukan payload kedua.

### Layout payload

| Byte | Bit | Isi |
|---:|---:|---|
| 0 | 7..0 | Tetap/reserved; seed `0x16` |
| 1 | 3..0 | Mode: dry `0x1`, cool `0x2`, fan `0x4`, heat `0x8` |
| 1 | 7..4 | Fan: auto `0x1`, low `0x8`, medium `0x4`, high `0x2`, quiet `0x9`, turbo `0x3` |
| 2 | 7..0 | Tetap/reserved; seed `0x17` |
| 3 | 7..0 | Tetap/reserved; seed `0x00` |
| 4 | 7..0 | Tetap/reserved; seed `0x10` |
| 5 | 7..0 | Tetap/reserved; seed `0x10` |
| 6 | 7..0 | Suhu 16..30 dalam BCD (`16 C = 0x16`, `30 C = 0x30`) |
| 7 | 0 | Swing: `1` aktif |
| 7 | 1 | Sleep: `1` aktif |
| 7 | 2 | Tetap/reserved; seed `1` |
| 7 | 3 | Perintah power-toggle: `1` meminta toggle |
| 7 | 7..4 | Checksum 4-bit |

Checksum adalah jumlah seluruh nibble `B[0]..B[6]` ditambah nibble bawah
`B[7]`, lalu diambil modulo 16:

```text
checksum = (sum(high_nibble(B[0..6]))
          + sum(low_nibble(B[0..6]))
          + low_nibble(B[7])) & 0x0F
```

Hasilnya ditempatkan pada nibble atas `B[7]`. Profil controller menghapus
bit power-toggle setelah frame berhasil dikirim, agar perintah berikutnya
tidak men-toggle power lagi.

Contoh state awal:

```text
16 22 17 00 10 10 16 04
```

Artinya cool, fan high, 16 C, swing/sleep/toggle tidak aktif; bit reserved
`B[7].2` tetap aktif. Checksum-nya `0`.

## Daikin152 ARC480A33

### Bentuk waveform

```text
Leader: 5 bit nol tanpa header
  (MARK 433, SPACE 433) x5

Pemisah leader
  MARK 433, SPACE 25182

Header
  MARK 3492, SPACE 1718

Data: 19 byte, LSB-first
  bit 0 = MARK 433, SPACE 433
  bit 1 = MARK 433, SPACE 1529

Penutup
  MARK 433, SPACE 25182
```

Totalnya selalu 320 durasi.

### Layout payload

| Byte | Bit | Isi |
|---:|---:|---|
| 0..2 | 7..0 | Signature tetap `11 DA 27` |
| 3..4 | 7..0 | Tetap/reserved |
| 5 | 0 | Power: `1` on, `0` off |
| 5 | 6..4 | Mode: dry `2`, cool `3`, fan `6` |
| 5 | lainnya | Tetap/reserved |
| 6 | 7..0 | Suhu `C x 2` (`16 C = 0x20`); dry menggunakan sentinel `0xC0` |
| 7 | 7..0 | Tetap/reserved |
| 8 | 7..4 | Fan: level 1..5 memakai kode `3..7`, auto `0xA` |
| 8 | 3..0 | Swing: `0xF` aktif, `0x0` nonaktif |
| 9..12 | 7..0 | Tetap/reserved |
| 13 | 0 | Powerful: `1` aktif |
| 13 | lainnya | Tetap/reserved |
| 14..15 | 7..0 | Tetap/reserved |
| 16 | 6 | Mirror power-off: `1` off, `0` on |
| 16 | lainnya | Tetap/reserved |
| 17 | 7..0 | Tetap/reserved |
| 18 | 7..0 | Checksum |

Checksum adalah penjumlahan 8-bit seluruh byte `B[0]..B[17]`:

```text
B[18] = (B[0] + B[1] + ... + B[17]) & 0xFF
```

Seed yang dihasilkan `daikin_arc_init()` adalah:

```text
11 DA 27 00 00 31 30 00 40 00 00 00 00 00 00 C5 00 08 80
```

Pada seed tersebut kedua representasi power menunjukkan kondisi on.
`daikin_arc_set_power()` selalu memperbarui keduanya secara bersamaan.

## Panasonic AC32 A75C2656

Protokol ini mengirim state 32-bit sebagai dua section 16-bit. Tidak ada
checksum eksplisit; setiap byte diduplikasi di udara.

### Encoding satu block 16-bit

Untuk section `0xHHLL`, byte di udara adalah:

```text
LL LL HH HH
```

Setiap block dibentuk sebagai berikut:

```text
Header: MARK 3543, SPACE 3450
Data  : 4 byte, LSB-first
  bit 0 = MARK 920, SPACE 828
  bit 1 = MARK 920, SPACE 2575
```

Footer setelah sekelompok block:

```text
MARK 3543, SPACE 3450, MARK 920, SPACE 13946
```

### Perintah state

Urutan pengiriman:

```text
high16(raw) x2, footer, low16(raw) x2, footer
```

Totalnya 272 durasi. Layout nilai `raw`:

| Bit raw | Isi |
|---:|---|
| 15..0 | Tetap/reserved; seed `0x3690` |
| 19..16 | Suhu: `C - 15`, sehingga 16..30 C menjadi `0x1..0xF` |
| 23..20 | Fan: low `2`, medium `4`, high `6`, auto `0xF` |
| 26..24 | Mode: fan `1`, cool `2`, dry `3`, heat `4`, auto `6` |
| 27 | Inverse power-toggle: `0` meminta toggle, `1` tidak toggle |
| 31..28 | Tetap/reserved; seed `0` |

Nilai awal `raw = 0x0AF73690` menghasilkan section dan byte udara:

```text
section 0x0AF7 -> F7 F7 0A 0A  (dikirim 2 kali)
section 0x3690 -> 90 90 36 36  (dikirim 2 kali)
```

State ini adalah cool, fan auto, 22 C, tanpa power-toggle. Profil controller
mengembalikan bit toggle ke `1` setelah pengiriman.

### Perintah swing

Swing tidak mengirim state 32-bit. Satu kode 16-bit dikirim tiga kali,
kemudian footer; totalnya 202 durasi.

| Posisi | Kode section | Byte di udara per block |
|---|---:|---|
| Auto | `0x3080` | `80 80 30 30` |
| 1 | `0x32A1` | `A1 A1 32 32` |
| 2 | `0x32A2` | `A2 A2 32 32` |
| 3 | `0x32A3` | `A3 A3 32 32` |
| 4 | `0x32A4` | `A4 A4 32 32` |
| 5 | `0x32A5` | `A5 A5 32 32` |

## Panasonic AC216 A75C3623

Payload 27 byte dibagi menjadi dua section:

- Section 1: `B[0]..B[7]` (8 byte)
- Section 2: `B[8]..B[26]` (19 byte)

### Bentuk waveform

Setiap section memakai:

```text
Header: MARK 3456, SPACE 1728
Data, LSB-first:
  bit 0 = MARK 432, SPACE 432
  bit 1 = MARK 432, SPACE 1296
Stop: MARK 432
```

Setelah stop section 1 ditambahkan `SPACE 76200`, lalu section 2 dimulai.
Tidak ada gap tambahan setelah stop section 2. Totalnya 439 durasi.

### Layout payload

| Byte | Bit | Isi |
|---:|---:|---|
| 0..6 | 7..0 | Header/state tetap section 1 |
| 7 | 7..0 | Checksum section 1 |
| 8..12 | 7..0 | Header/state tetap section 2 |
| 13 | 0 | Power: `1` on, `0` off |
| 13 | 7..4 | Mode: auto `0x0`, dry `0x2`, cool `0x3` |
| 13 | lainnya | Tetap/reserved |
| 14 | 7..0 | Suhu `C x 2`; auto memakai sentinel `0xE0`; dry dipaksa `0x32` |
| 15 | 7..0 | Tetap/reserved |
| 16 | 7..4 | Fan: low `3`, medium `5`, high `7`, auto `0xA` |
| 16 | 3..0 | Swing: posisi `1..5`, auto `0xF` |
| 17..25 | 7..0 | Tetap/reserved |
| 26 | 7..0 | Checksum section 2 |

Checksum masing-masing section adalah jumlah 8-bit byte sebelumnya di
section tersebut:

```text
B[7]  = sum(B[0..6])  & 0xFF
B[26] = sum(B[8..25]) & 0xFF
```

State awal setelah `pa216_init()`:

```text
02 20 E0 04 00 00 00 06
02 20 E0 04 00 38 2E 80 7F 00 00 0E E0 00 00 81 00 00 DA
```

State tersebut power off, cool, 23 C, fan high, swing auto.

## Sharp RG10B

Satu packet berisi 6 byte. Setiap byte data diikuti komplemennya:

```text
B0, ~B0, B2, ~B2, B4, ~B4
```

### Bentuk satu packet

```text
Header: MARK 4400, SPACE 4400
Data: 6 byte, LSB-first
  bit 0 = MARK 560, SPACE 520
  bit 1 = MARK 560, SPACE 1600
Stop: MARK 560
```

Jika masih ada packet sesudahnya, encoder menambahkan `SPACE 5200`.
Satu packet tanpa gap memiliki 99 durasi.

### Packet state

`B0` selalu `0x4D`. Saat power off, packet state selalu:

```text
4D B2 DE 21 07 F8
```

Saat power on, `B2` menyimpan fan dan `B4` menyimpan mode/suhu:

| Field | Nilai |
|---|---|
| Fan auto | `B2 = 0xFD` |
| Fan low | `B2 = 0xF9` |
| Fan medium | `B2 = 0xFA` |
| Fan high | `B2 = 0xFC` |
| Cool | `B4 = temperature_lut[C - 17]` |
| Heat | `B4 = temperature_lut[C - 17] OR 0x30` |
| Auto | `B2 = 0xF8`, `B4 = 0x12` |
| Dry | `B2 = 0xF8`, `B4 = 0x22` |
| Fan-only | `B4 = 0x27` |

Lookup suhu 17..30 C:

| Suhu C | 17 | 18 | 19 | 20 | 21 | 22 | 23 | 24 | 25 | 26 | 27 | 28 | 29 | 30 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Kode | `0` | `8` | `C` | `4` | `6` | `E` | `A` | `2` | `3` | `B` | `9` | `1` | `5` | `D` |

### Urutan packet per perintah

| Perintah | Packet yang dikirim |
|---|---|
| State | state, state |
| Power off | packet off, packet off |
| Swing toggle | `4D B2 D6 29 07 F8`, diulang 2 kali |
| LED toggle | `AD 52 AF 50 A5 5A`, diulang 2 kali |
| Sleep on | `4D B2 07 F8 C0 3F`, lalu state, state |
| Sleep off | state, state |

Perintah dua packet menghasilkan 199 durasi. Sleep-on menghasilkan tiga
packet atau 299 durasi. Sleep-on ditolak ketika state power sedang off.
Setelah pengiriman melalui profil controller, command dikembalikan ke
`STATE` agar command sesaat tidak terkirim ulang.

## Catatan pemeliharaan

Jika timing, layout field, seed, atau jumlah pengulangan di encoder berubah,
dokumen ini juga harus diperbarui. Konstanta sumber berada di:

- `protocols/daikin64_r040.c`
- `protocols/daikin_arc480a33.c`
- `protocols/general_arje6.c`
- `protocols/panasonic_ac32.c`
- `protocols/panasonic_ac216.c`
- `protocols/sharp_rg10b.c`
