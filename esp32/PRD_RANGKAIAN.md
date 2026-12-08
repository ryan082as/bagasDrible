# PRD Rangkaian Hardware – Sistem Penyiram Rak Tanaman Bertingkat IoT (Modular)

**Nama Proyek:** Sistem Penyiram & Pemantau Rak Tanaman Bertingkat Otomatis Berbasis IoT  
**Mikrokontroler:** ESP32 DevKit  
**Arsitektur Sistem:** Multi-ESP32 (HTTPS RPC) → Supabase (PostgreSQL + Realtime) ↔ 1 Web App  
**Firmware Terkait:** `esp32/esp32.ino`

---

## 1. Tujuan & Konsep Modular
Dokumen ini menjadi panduan teknis perakitan perangkat keras (*hardware*) untuk sistem penyiram tanaman bertingkat modular:
- **1 Web App** dapat memantau dan mengontrol **banyak unit ESP32** (`devices`).
- **Setiap ESP32** bebas memiliki **jumlah tingkat/baris berbeda** (`zones`: 1 hingga 4 tingkat dengan sensor Soil Moisture & pompa masing-masing) serta sensor lingkungan bersama (**DHT22** dan **LDR**) yang opsional.

---

## 2. Daftar Komponen (*Bill of Materials* / BOM)

### A. Komponen Inti (Per 1 Unit ESP32 / 1 Rak)
| No | Komponen | Jumlah | Spesifikasi / Catatan |
| :---: | :--- | :---: | :--- |
| 1 | **ESP32 DevKit** | 1 unit | Wi-Fi 2.4 GHz bawaan, catu daya USB 5V |
| 2 | **Sensor DHT22 (Modul 3-pin)** | 0–1 unit | Opsional (`PAKAI_DHT`), membaca `dht_suhu` (°C) & `dht_kelembaban` (%) |
| 3 | **Sensor LDR (Modul 4-pin)** | 0–1 unit | Opsional (`PAKAI_LDR`), membaca `ldr_cahaya` (ADC `0–4095`) |
| 4 | **Capacitive Soil Moisture Sensor** | 1–4 unit | 1 sensor per tingkat rak (anti-karat, output analog `AOUT`) |
| 5 | **Modul Relay 5V (1CH / 2CH / 4CH)** | 1 unit | Sesuaikan jumlah channel dengan jumlah tingkat/pompa |
| 6 | **Pompa Air Mini DC + Selang** | 1–4 set | 1 pompa per tingkat (disarankan **12V** untuk rak tinggi > 1 meter) |
| 7 | **Adaptor Eksternal Pompa** | 1 unit | Daya terpisah dari ESP32 (misal **12V 2A–3A** atau **5V 2A** sesuai pompa) |

### B. Media Perakitan & Pendukung
- **Breadboard** / **ESP32 Expansion Board** & **Kabel Jumper**
- **Konektor JST / Terminal Block** *(opsional, agar tiap tingkat bisa colok-cabut / plug & play)*
- **Kabel USB Data** (bukan kabel charger biasa)
- **Kotak Proyek Plastik** (bukan logam agar Wi-Fi lancar), isolasi listrik, lem tembak / *heat shrink*, tangki air, dan rak pot tanaman

---

## 3. Pemetaan Pin ESP32 (Multi-Tingkat)

### A. Sensor Bersama (Opsional)
| Sensor | Pin Komponen | Pin ESP32 | Catatan |
| :--- | :--- | :---: | :--- |
| **Rel Daya Sensor** | Jalur `(+)` / `(-)` | `3V3` / `GND` | Suplai 3.3V untuk semua sensor |
| **DHT22** | `VCC` / `GND` / `DATA` | `3V3` / `GND` / **GPIO 4** | Set `PAKAI_DHT = false` jika tidak dipasang |
| **LDR (AO)** | `VCC` / `GND` / `AO` | `3V3` / `GND` / **GPIO 35** | Pin ADC1; set `PAKAI_LDR = false` jika tidak dipasang |

### B. Modul Per Tingkat (`daftarTingkat[]`)
| Tingkat | Sensor Soil (`AOUT` – ADC1) | Channel Relay (`IN` – Digital) | Status Default di `esp32.ino` |
| :--- | :---: | :---: | :--- |
| **Tingkat 1** | **GPIO 34** | **GPIO 26** (`IN1`) | Aktif |
| **Tingkat 2** | **GPIO 32** | **GPIO 27** (`IN2`) | Aktif |
| **Tingkat 3** | **GPIO 33** | **GPIO 25** (`IN3`) | Opsional (buka komentar) |
| **Tingkat 4** | **GPIO 36 (VP)** | **GPIO 14** (`IN4`) | Opsional (buka komentar) |

> **Catatan ADC1:** Seluruh pin Soil (`34, 32, 33, 36`) dan LDR (`35`) berada di blok **ADC1** agar tidak bentrok dengan Wi-Fi ESP32.

---

## 4. Skema Rangkaian Daya Pompa Paralel (Contoh 2 Tingkat)
```text
 [ESP32]
   VIN (5V) ───────────► VCC ┐
   GND ────────────────► GND │ [ MODUL RELAY 2CH / 4CH 5V ]
   GPIO 26 ────────────► IN1 │ (Sisi Kontrol)
   GPIO 27 ────────────► IN2 ┘
                         ═════
 (+) Adaptor Pompa ──┬──► COM1 ──[NO1]──► (+) Pompa Tingkat 1 ──┐
                     └──► COM2 ──[NO2]──► (+) Pompa Tingkat 2 ──┼──► (-) Adaptor Pompa
                                                                └──► (Kabel hitam semua pompa digabung)
```

**Aturan Keselamatan Daya:**
1. **Daya pompa wajib terpisah** dari pin `3V3` / `VIN` ESP32.
2. Pastikan arus adaptor mencukupi jika beberapa pompa menyala bersamaan (disarankan minimal **2A–3A**).
3. Pastikan polaritas `VCC` & `GND` setiap sensor dicek ulang sebelum menyalakan USB.

---

## 5. Desain Susunan Fisik Rak Bertingkat (Anti-Air & Anti-Sifon)
```text
   ┌─────────────────────────────────┐
   │  KOTAK PLASTIK (KERING)         │  <-- Taruh di samping/atas rak, lubang kabel di bawah
   │  [ESP32 + Relay + Breadboard]   │
   └─────────────────────────────────┘
         │  DHT22 (luar kotak) & LDR (menghadap cahaya)
   ┌─────┴───────────────────────────┐
   │  TINGKAT 2: Pot + Soil #2       │◄── Selang Pompa #2
   ├─────────────────────────────────┤
   │  TINGKAT 1: Pot + Soil #1       │◄── Selang Pompa #1
   └─────────────────────────────────┘
                                         ┌──────────────────┐
                                         │ TANGKI AIR       │  <-- Taruh di PALING BAWAH (lantai)
                                         │ (Pompa #1 & #2)  │      agar semua ujung selang lebih tinggi
                                         └──────────────────┘      dari permukaan air (anti-sifon)
```

- Lapisi bagian atas garis putih setiap sensor Soil Moisture dengan lem tembak / *heat shrink*.
- Tancapkan sensor Soil sedikit menyamping dari titik jatuh air selang agar pembacaan merata.

---

## 6. Logika Kontrol & Pengujian
- **Independen per tingkat:** Setiap tingkat memiliki `soilBatasNyala` (default `30%`), `soilBatasMati` (default `60%`), `mode` (`AUTO`/`MANUAL`), dan `pompaManual` sendiri yang dapat diubah dari Web App.
- **Kalibrasi per sensor Soil:** Catat angka `(ADC: ...)` pada Serial Monitor (`115200`) untuk masing-masing tingkat saat kering di udara (`soilAdcKering`) dan saat dicelup air sampai garis putih (`soilAdcBasah`).
- **Daftar Uji Singkat:**
  - [ ] Tes kering tanpa pompa (`aktifKirimDatabase = false`) — pastikan pembacaan semua sensor tampil di Serial Monitor.
  - [ ] Kalibrasi `soilAdcKering` & `soilAdcBasah` untuk setiap sensor Soil.
  - [ ] Tes relay tiap tingkat (pastikan tidak terbalik; tukar `RELAY_NYALA`/`RELAY_MATI` jika perlu).
  - [ ] Pasang pompa dengan adaptor eksternal dan uji penyiraman tiap tingkat.
  - [ ] Isi `SUPABASE_URL`, `SUPABASE_ANON_KEY`, `DEVICE_KEY`, ubah `aktifKirimDatabase = true`, pastikan Serial Monitor menampilkan `Kode respon: 200` dan tingkat muncul otomatis di tabel `zones` & `monitorings` Supabase.
