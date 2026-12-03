# Firmware ESP32 – Penyiram & Pemantau Tanaman IoT

Firmware ESP32 (Arduino IDE) untuk membaca sensor lingkungan, mengendalikan pompa secara otomatis (*hysteresis*), dan mengirim data ke backend **NestJS online (HTTPS)** → **Supabase**.

## Kebutuhan Arduino IDE
- **Board:** `esp32` by Espressif Systems (`ESP32 Dev Module`)
- **Library:** `DHT sensor library` by Adafruit (beserta `Adafruit Unified Sensor`)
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
3. Sesuaikan `NILAI_KERING` dan `NILAI_BASAH` berdasarkan angka `(mentah: ...)` pada Serial Monitor.
