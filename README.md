# Backend NestJS + Supabase – Penyiram Tanaman IoT (Multi-Device)

Backend terpusat untuk menghubungkan **1 Web Dashboard** dengan **banyak rangkaian ESP32/Arduino**, lengkap dengan status Online/Offline, kontrol pompa manual, dan pengaturan batas penyiraman dari web.

## 1. Buat Tabel di Supabase
1. Buka dashboard proyek Supabase → menu **SQL Editor**.
2. Jalankan seluruh isi file `supabase/schema.sql` *(melakukan `DROP` lalu `CREATE` tabel `devices` dan `monitorings`)*.
3. Buka **Project Settings → API**, lalu salin **Project URL** dan **service_role** key.

## 2. Konfigurasi `.env`
Buka file `.env` dan isi dengan kredensial Supabase kamu:
```env
PORT=8000
SUPABASE_URL=https://PROJECT_REF_KAMU.supabase.co
SUPABASE_SERVICE_ROLE_KEY=ISI_SERVICE_ROLE_KEY_DARI_SUPABASE
```

## 3. Instalasi & Jalankan Server
```bash
cd E:\ide\mobile\nest
npm install
npm run start:dev
```

## 4. Daftar Endpoint API

### A. Untuk Web Dashboard (Manajemen Banyak Alat)
- `POST /api/devices` — Daftarkan rangkaian ESP32 baru (menghasilkan `api_key` unik).
  ```json
  { "name": "Pot Cabai Teras", "location": "Halaman Depan", "batas_nyala": 30, "batas_mati": 60 }
  ```
- `GET /api/devices` — Ambil semua alat + status `is_online` + pembacaan sensor terakhir (`latest_monitoring`).
- `GET /api/devices/:id` — Ambil detail 1 alat.
- `PATCH /api/devices/:id` — Ubah nama, lokasi, batas siram, atau kontrol pompa manual:
  ```json
  { "mode": "MANUAL", "pompa_manual": true }
  ```
  atau ubah batas otomatis:
  ```json
  { "mode": "AUTO", "batas_nyala": 35, "batas_mati": 65 }
  ```
- `POST /api/devices/:id/regenerate-key` — Buat ulang `api_key` alat.
- `DELETE /api/devices/:id` — Hapus alat beserta seluruh riwayat sensornya.
- `GET /api/devices/:id/monitorings?limit=50` — Riwayat data sensor khusus 1 alat untuk grafik & tabel.

### B. Untuk ESP32
- `POST /api/monitoring` *(wajib header `x-device-key: <api_key>`)* — Simpan data sensor, perbarui `last_seen_at`, dan kembalikan `config` terbaru (`mode`, `pompa_manual`, `batas_nyala`, `batas_mati`) untuk diterapkan ESP32.
- `GET /api/monitoring?device_id=<uuid>&limit=50` — Ambil riwayat sensor (filter `device_id` opsional).
- `GET /api/monitoring/latest?device_id=<uuid>` — Ambil 1 data sensor paling baru.
