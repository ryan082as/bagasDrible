# Firmware ESP32 Modular – Rak Tanaman Bertingkat IoT (Langsung ke Supabase)

Firmware ESP32 (Arduino IDE) modular untuk **1 ESP32 menangani 1 hingga 5 tingkat/baris tanaman** (sensor Soil Moisture & Relay Pompa masing-masing), dengan sensor bersama **DHT22** & **LDR** opsional, terhubung **langsung ke Supabase (HTTPS RPC)** tanpa server backend.

## Kebutuhan Arduino IDE
- **Board:** `esp32` by Espressif Systems (`ESP32 Dev Module`)
- **Library Wajib:**
  1. `DHT sensor library` by Adafruit (beserta `Adafruit Unified Sensor`)
  2. `ArduinoJson` by Benoit Blanchon *(versi 7.x)*
- **Serial Monitor:** Baud rate `115200`

## Pemetaan Pin Modular
| Komponen | Pin ESP32 | Keterangan |
| :--- | :---: | :--- |
| **DHT22** *(bersama, opsional)* | **GPIO 4** | Set `PAKAI_DHT = false` jika tidak dipasang |
| **LDR** *(bersama, opsional)* | **GPIO 35** | ADC1 — set `PAKAI_LDR = false` jika tidak dipasang |
| **Tingkat 1** (Soil #1 / Relay #1) | **GPIO 34** / **GPIO 26** | Aktif default |
| **Tingkat 2** (Soil #2 / Relay #2) | **GPIO 32** / **GPIO 27** | Aktif default |
| **Tingkat 3** (Soil #3 / Relay #3) | **GPIO 33** / **GPIO 25** | Opsional (buka komentar di `daftarTingkat[]`) |
| **Tingkat 4** (Soil #4 / Relay #4) | **GPIO 36** / **GPIO 14** | Opsional (buka komentar di `daftarTingkat[]`) |

## Konfigurasi Sebelum Upload
Buka `esp32.ino` lalu sesuaikan:
1. `ssid` & `password` Wi-Fi **2.4 GHz** yang memiliki koneksi internet.
2. `SUPABASE_URL` & `SUPABASE_ANON_KEY` dari **Supabase Dashboard → Project Settings → API**.
3. `DEVICE_KEY` dengan `api_key` unik milik ESP32 ini dari tabel `devices` di Supabase.
4. Sesuaikan `PAKAI_DHT`, `PAKAI_LDR`, jumlah baris di `daftarTingkat[]`, serta `soilAdcKering` & `soilAdcBasah` tiap sensor dari angka `(ADC: ...)` pada Serial Monitor.
