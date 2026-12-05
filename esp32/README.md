# Firmware ESP32 – Penyiram & Pemantau Tanaman IoT (Multi-Device)

Firmware ESP32 (Arduino IDE) untuk membaca sensor lingkungan, mengendalikan pompa secara otomatis (*hysteresis*) maupun **manual dari web**, serta mendukung **banyak perangkat** yang terhubung ke 1 backend **NestJS online (HTTPS)** → **Supabase**.

## Kebutuhan Arduino IDE
- **Board:** `esp32` by Espressif Systems (`ESP32 Dev Module`)
- **Library Wajib:**
  1. `DHT sensor library` by Adafruit (beserta `Adafruit Unified Sensor`)
  2. `ArduinoJson` by Benoit Blanchon *(versi 7.x)*
- **Serial Monitor:** Baud rate `115200`

## Pemetaan Pin
| Komponen | Pin Komponen | Pin ESP32 / Jalur |
| :--- | :--- | :--- |
| Capacitive Soil Moisture | `VCC` / `GND` / `AOUT` | `3V3` / `GND` / **GPIO 34** |
| Sensor LDR | `VCC` / `GND` / `AO` | `3V3` / `GND` / **GPIO 35** |
| Sensor DHT22 | `VCC` / `GND` / `DATA` | `3V3` / `GND` / **GPIO 4** |
| Relay 1CH 5V (Kontrol) | `VCC` / `GND` / `IN` | **`VIN (5V)`** / `GND` / **GPIO 26** |
| Relay 1CH 5V (Beban) | `COM` / `NO` | `(+)` Adaptor Pompa / `(+)` Pompa |

## Konfigurasi Sebelum Upload
Buka `esp32.ino` lalu isi:
1. `ssid` & `password` Wi-Fi **2.4 GHz** yang memiliki koneksi internet.
2. `serverURL` dengan domain backend NestJS online (`https://<domain>/api/monitoring`).
3. `DEVICE_KEY` dengan `api_key` unik yang didapat saat mendaftarkan alat dari web (`POST /api/devices`).
4. Sesuaikan `NILAI_KERING` dan `NILAI_BASAH` berdasarkan angka `(mentah: ...)` pada Serial Monitor.

> **Cara kerja kontrol dari web:** Setiap kali ESP32 mengirim data (`POST /api/monitoring`), server membalas dengan objek `config` terbaru (`mode`, `pompa_manual`, `batas_nyala`, `batas_mati`). ESP32 otomatis menerapkan perubahan tersebut tanpa perlu upload ulang kode.
