# PRD Rangkaian Hardware – Sistem Penyiram & Pemantau Tanaman Otomatis IoT

**Nama Proyek:** Sistem Penyiram & Pemantau Tanaman Otomatis Berbasis IoT  
**Mikrokontroler:** ESP32 DevKit  
**Arsitektur Sistem:** ESP32 (HTTPS) → Backend NestJS Online → Database Supabase (PostgreSQL)  
**Firmware Terkait:** `esp32/esp32.ino`

---

## 1. Tujuan & Gambaran Umum
Dokumen ini menjadi panduan teknis perakitan perangkat keras (*hardware*), pemetaan pin, distribusi daya, susunan fisik, serta prosedur pengujian untuk alat penyiram dan pemantau tanaman otomatis berbasis ESP32.

Sistem membaca **4 parameter lingkungan** (kelembaban tanah, intensitas cahaya, suhu udara, dan kelembaban udara), mengendalikan **pompa air mini** secara otomatis melalui modul relay, dan mengirimkan data pemantauan ke server **NestJS online** untuk disimpan di **Supabase**.

---

## 2. Daftar Komponen (*Bill of Materials* / BOM)

### A. Komponen Utama
| No | Komponen | Jumlah | Spesifikasi / Catatan |
| :---: | :--- | :---: | :--- |
| 1 | **ESP32 DevKit** | 1 unit | Wi-Fi 2.4 GHz bawaan, catu daya USB 5V |
| 2 | **Capacitive Soil Moisture Sensor** | 1 unit | Tipe kapasitif (v1.2 / v2.0, anti-karat), output analog (`AOUT`) |
| 3 | **Sensor LDR (Modul)** | 1 unit | Disarankan modul 4-pin (`AO` & `DO`); modul 3-pin (`DO`) tetap didukung |
| 4 | **Sensor DHT22 (Modul 3-pin)** | 1 unit | Pembaca suhu (°C) dan kelembaban udara (%), digital 1-Wire |
| 5 | **Relay 1 Channel 5V** | 1 unit | Saklar pemisah antara sinyal kontrol ESP32 dan daya pompa |
| 6 | **Pompa Air Mini (5V / 12V) + Selang** | 1 set | Aktuator penyiram tanaman (pompa celup/mini DC) |
| 7 | **Adaptor / Baterai Eksternal (5V / 12V)** | 1 unit | Sumber daya **khusus pompa**, tegangannya wajib cocok dengan pompa |

### B. Media Perakitan & Pendukung
- **Breadboard** (atau **ESP32 Expansion Board**) & **Kabel Jumper** (*Male-to-Male*, *Male-to-Female*, *Female-to-Female*)
- **Kabel USB Data** (Micro-USB / Type-C sesuai tipe ESP32 — wajib bisa transfer data)
- **Kotak Proyek Plastik** (pelindung rangkaian dari air, bukan berbahan logam agar sinyal Wi-Fi tidak terhalang)
- **Alat Bantu:** Obeng minus kecil (untuk terminal baut relay), isolasi listrik, lem tembak / *heat shrink*, wadah tangki air, dan pot tanaman

---

## 3. Spesifikasi Input & Output ESP32

### A. Input Hardware (Sensor → ESP32)
| Sensor | Pin ESP32 | Tipe Sinyal | Rentang / Output Pembacaan |
| :--- | :---: | :--- | :--- |
| Capacitive Soil Moisture | **GPIO 34** | Analog (ADC1) | Nilai mentah `0–4095` → dipetakan ke **`0–100%`** |
| Sensor LDR | **GPIO 35** | Analog (ADC1) / Digital | **`0–4095`** (jika pakai `AO`) atau `0`/`1` (jika 3-pin `DO`) |
| Sensor DHT22 | **GPIO 4** | Digital (1-Wire) | Suhu udara (**°C**) & kelembaban udara (**%**) |

> **Catatan pemilihan pin:** `GPIO 34` dan `GPIO 35` berada pada blok **ADC1**, sehingga pembacaan analog tetap akurat dan tidak bentrok saat Wi-Fi ESP32 aktif.

### B. Output Hardware (ESP32 → Aktuator)
| Aktuator | Pin ESP32 | Tipe Sinyal | Logika Kerja |
| :--- | :---: | :--- | :--- |
| Relay 1CH 5V → Pompa Air | **GPIO 26** | Digital Output | **NYALA (`LOW`)** saat tanah `< 30%`, **MATI (`HIGH`)** saat tanah `>= 60%` |

### C. Output Data (Software & Jaringan)
- **Serial Monitor (`115200` baud):** Mencetak hasil pembacaan sensor (termasuk nilai mentah tanah untuk kalibrasi) dan status pompa setiap **2 detik**.
- **HTTPS `POST /api/monitoring`:** Mengirim paket JSON ke server NestJS online setiap **10 detik**:
  ```json
  {
    "kelembaban_tanah": 45,
    "suhu": 29.4,
    "kelembaban_udara": 68.2,
    "cahaya": 1420,
    "status_pompa": "NYALA"
  }
  ```

---

## 4. Arsitektur Rangkaian & Pemetaan Pin

### A. Peta Koneksi Pin-ke-Pin
| Komponen | Pin Komponen | Terhubung Ke | Keterangan |
| :--- | :--- | :--- | :--- |
| **Rel Daya Breadboard** | Jalur Merah `(+)` | Pin **`3V3`** ESP32 | Jalur tegangan 3.3V khusus semua sensor |
| | Jalur Biru `(-)` | Pin **`GND`** ESP32 | Jalur ground bersama (ESP32, sensor, sisi kontrol relay) |
| **Capacitive Soil Moisture** | `VCC` / `GND` / `AOUT` | Rel `(+)` / Rel `(-)` / **GPIO 34** | Pastikan `VCC` dan `GND` tidak terbalik |
| **Sensor LDR (Modul)** | `VCC` / `GND` / `AO` *(atau `DO`)* | Rel `(+)` / Rel `(-)` / **GPIO 35** | Gunakan `AO` untuk pembacaan analog |
| **Sensor DHT22 (Modul)** | `VCC` / `GND` / `DATA` | Rel `(+)` / Rel `(-)` / **GPIO 4** | Selalu baca label di PCB (urutan pin tiap merek bisa berbeda) |
| **Relay 1CH 5V** *(Kontrol)* | `VCC` / `GND` / `IN` | **`VIN (5V)`** ESP32 / Rel `(-)` / **GPIO 26** | Koil relay 5V wajib disuplai dari `VIN (5V)`, bukan `3V3` |
| **Relay 1CH 5V** *(Beban)* | `COM` | `(+)` Adaptor/Baterai Pompa | Jalur daya terpisah dari ESP32 |
| | `NO` | `(+)` Kabel Merah Pompa | Pompa mati secara default saat sistem mati |
| | `NC` | *(Kosongkan)* | Tidak digunakan |
| **Pompa Air Mini** | `(-)` Kabel Hitam | `(-)` Adaptor/Baterai Pompa | Sambung langsung, bungkus dengan isolasi listrik |

### B. Skema Visual Rangkaian
```text
                       [ REL DAYA BREADBOARD ]
                 Jalur (+) = 3V3 ESP32   |   Jalur (-) = GND ESP32
                        │                       │
      ┌─────────────────┼───────────────────────┼─────────────────┐
      │                 │                       │                 │
┌─────▼─────┐     ┌─────▼─────┐           ┌─────▼─────┐     ┌─────▼─────┐
│  Sensor   │     │  Sensor   │           │  Sensor   │     │   ESP32   │
│   Tanah   │     │    LDR    │           │   DHT22   │     │  DevKit   │
│ (VCC/GND) │     │ (VCC/GND) │           │ (VCC/GND) │     │ (USB 5V)  │
└─────┬─────┘     └─────┬─────┘           └─────┬─────┘     └─┬─┬─┬─┬─┬─┘
      │ AOUT            │ AO / DO               │ DATA        │ │ │ │ │
      └─────────────────┼───────────────────────┼─────────────┘ │ │ │ │
                        │                       │  GPIO 34 ◄────┘ │ │ │
                        └───────────────────────┼─ GPIO 35 ◄──────┘ │ │
                                                └─ GPIO 4  ◄────────┘ │
                                                                      │
                                                   GPIO 26 ───────────┼──► IN  ┐
                                                   VIN (5V) ──────────┼──► VCC │ [ RELAY 1CH 5V ]
                                                   GND ───────────────┴──► GND ┘  (Sisi Kontrol)
                                                                           ═══
                                                                           COM ◄── (+) Adaptor/Baterai Pompa
                                                                           NO  ──► (+) Kabel Merah Pompa
                                                                           NC      (Kosongkan)
                                                                                    │
                                                                                    ▼
                                                                           (-) Kabel Hitam Pompa ──► (-) Adaptor/Baterai Pompa
```

### C. Aturan Isolasi Daya (Keselamatan Rangkaian)
1. **Jangan mengambil daya pompa dari ESP32** (`3V3` atau `VIN`). Lonjakan arus motor DC pompa dapat menyebabkan ESP32 *brownout* (restart terus-menerus) atau merusak regulator tegangan.
2. **Jangan menghubungkan jalur `3V3` dengan `VIN (5V)`** maupun ke `GND`.
3. **Pastikan polaritas `VCC`/`GND` semua sensor benar** sebelum menyambungkan kabel USB ke ESP32.

---

## 5. Desain Susunan Fisik (3 Zona)

```text
   ┌───────────────────────────┐
   │  ZONA 1: KOTAK PLASTIK    │  <-- Posisi LEBIH TINGGI dari pot & tangki
   │  [ESP32 + Breadboard +    │      Lubang keluar-masuk kabel di sisi bawah
   │   Relay]                  │
   └──────────┬────────────────┘
              │
       ┌──────┴──────┐  ZONA 2 (Luar kotak, area kering):
       │ DHT22 & LDR │  • DHT22 di luar kotak (bebas panas ESP32)
       └─────────────┘  • LDR menghadap cahaya (tidak terhalang daun)
              │
   ┌──────────▼──────────┐         ┌──────────────────┐
   │  ZONA 3: POT TANAM  │◄──selang│  TANGKI AIR      │
   │  • Sensor Tanah     │         │  • Pompa celup   │
   │    (atas garis putih│         │    di dalam air  │
   │     dilapis lem)    │         └──────────────────┘
   │  • Ujung selang     │  * Ujung selang di pot wajib LEBIH TINGGI
   │    menyamping dari  │    dari permukaan air tangki (anti-sifon)
   │    sensor tanah     │
   └─────────────────────┘
```

### Rincian Tiap Zona
1. **Zona 1 – Kotak Kontrol (Kering):**
   - ESP32, breadboard, dan modul relay dimasukkan ke dalam **kotak plastik** (bukan logam agar Wi-Fi lancar).
   - Posisikan kotak **lebih tinggi** dari pot tanaman dan tangki air.
   - Buat lubang kabel di bagian **bawah** kotak agar tetesan air tidak mengalir mengikuti kabel ke dalam kotak.
2. **Zona 2 – Sensor Udara & Cahaya:**
   - **DHT22** dipasang di luar kotak kontrol agar pembacaan suhu tidak terpengaruh panas dari ESP32/relay.
   - **LDR** diarahkan ke sumber cahaya ruangan/matahari tanpa tertutup daun.
3. **Zona 3 – Zona Basah (Pot & Tangki Air):**
   - Lindungi komponen elektronik di **atas garis putih** sensor tanah dengan lem tembak atau *heat shrink*.
   - Tancapkan sensor tanah agak **menyamping** dari titik jatuhnya air selang agar pembacaan kelembaban merata.
   - Pastikan ujung selang keluar di pot berada **lebih tinggi daripada permukaan air di tangki** untuk mencegah **efek sifon** (air terus tersedot keluar meski pompa sudah mati).

---

## 6. Logika Kontrol & Parameter Operasional
- **Pewaktuan Non-Blocking:** Menggunakan `millis()` (baca sensor setiap `2000 ms`, kirim HTTPS setiap `10000 ms`).
- **Hysteresis Pompa:**
  - Kelembaban tanah `< 30%` → Pompa **MENYALA**.
  - Kelembaban tanah `>= 60%` → Pompa **MATI**.
  - Rentang `30%–59%` mempertahankan status terakhir agar relay tidak cepat rusak karena menyala-mati berulang kali (*chattering*).
- **Tahan Offline (*Offline-Resilient*):** Bila koneksi Wi-Fi atau server NestJS terputus, pembacaan sensor dan penyiraman otomatis tetap berjalan normal.

---

## 7. Urutan Perakitan & Daftar Periksa Pengujian (*Testing Checklist*)

### Tahap A – Perakitan & Tes Kering (Tanpa Pompa)
- [ ] Rakit jalur `3V3`/`GND`, ketiga sensor, dan sisi kontrol relay (`VIN`, `GND`, `GPIO 26`) tanpa menyambungkan pompa.
- [ ] Periksa ulang polaritas `VCC`/`GND` semua sensor sebelum mencolok kabel USB.
- [ ] Upload `esp32/esp32.ino` dengan `aktifKirimDatabase = false` (library wajib: `DHT sensor library` by Adafruit).
- [ ] Buka Serial Monitor (`115200` baud) dan pastikan data **Tanah, Suhu, Udara, Cahaya** tampil normal tiap 2 detik.

### Tahap B – Kalibrasi Sensor Tanah & Tes Relay
- [ ] Catat angka `(mentah: ...)` saat sensor tanah kering di udara → masukkan ke `NILAI_KERING`.
- [ ] Celupkan sensor tanah ke air **hanya sampai batas garis putih**, catat angkanya → masukkan ke `NILAI_BASAH`.
- [ ] Upload ulang kode dan uji respons relay:
  - Kering (`< 30%`) → lampu indikator relay menyala & terdengar bunyi *"klik"*.
  - Basah (`>= 60%`) → relay mati.
  - *(Jika terbalik, tukar nilai `POMPA_NYALA` dan `POMPA_MATI` antara `LOW` dan `HIGH`.)*

### Tahap C – Pemasangan Pompa & Pengemasan Fisik
- [ ] Cabut USB ESP32 & adaptor pompa, lalu sambungkan terminal `COM`/`NO` relay, kabel pompa, dan adaptor eksternal.
- [ ] Masukkan pompa ke wadah air, pasang selang, lalu uji penyiraman otomatis.
- [ ] Susun komponen ke 3 zona fisik dan pastikan tidak ada kebocoran atau efek sifon.

### Tahap D – Integrasi Online (NestJS + Supabase)
- [ ] Isi `ssid`, `password` (Wi-Fi 2.4 GHz berinternet), `serverURL` HTTPS NestJS, dan ubah `aktifKirimDatabase = true`.
- [ ] Upload ulang dan pastikan Serial Monitor menampilkan `Wi-Fi Terhubung!` serta `Data terkirim! Kode respon: 201`.
- [ ] Verifikasi data baru masuk di tabel `monitorings` pada dashboard Supabase.

---

## 8. Troubleshooting Singkat
| Gejala | Kemungkinan Penyebab | Solusi |
| :--- | :--- | :--- |
| Port `COM` tidak muncul di Arduino IDE | Kabel USB khusus cas / driver belum terinstal | Ganti kabel USB **data**, instal driver **CP2102** atau **CH340** |
| Muncul `Gagal membaca DHT22` | Kabel `DATA` longgar atau urutan pin `VCC/GND` salah | Cek ulang label pin pada PCB DHT22 dan sambungan ke `GPIO 4` |
| Relay bekerja terbalik (kering mati, basah nyala) | Modul relay bertipe *Active HIGH* | Tukar `POMPA_NYALA = HIGH` dan `POMPA_MATI = LOW` di `esp32.ino` |
| Relay menyala terus tidak mau mati | Logika 3.3V ESP32 belum cukup memutus optocoupler relay 5V | Uji jumper trigger H/L pada relay, atau ganti relay support trigger 3.3V |
| ESP32 restart saat pompa menyala | Pompa mengambil daya dari ESP32 / gangguan induktif | Pastikan adaptor pompa terpisah 100% dari catu daya ESP32 |
| Air tetap menetes saat pompa mati | Efek sifon | Naikkan posisi ujung selang di pot lebih tinggi dari permukaan air tangki |
