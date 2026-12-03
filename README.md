# Backend NestJS + Supabase – Penyiram Tanaman IoT

## 1. Buat Tabel di Supabase
1. Buka dashboard proyek Supabase → menu **SQL Editor**.
2. Jalankan seluruh isi file `supabase/schema.sql`.
3. Buka **Project Settings → API**, lalu salin **Project URL** dan **service_role** key.

## 2. Konfigurasi `.env`
Buka file `.env` dan isi dengan kredensial Supabase kamu:
```env
PORT=8000
SUPABASE_URL=https://PROJECT_REF_KAMU.supabase.co
SUPABASE_SERVICE_ROLE_KEY=ISI_SERVICE_ROLE_KEY_DARI_SUPABASE
```

## 3. Instalasi & Jalankan Server
Di PowerShell / Terminal:
```bash
cd E:\ide\mobile\nest
npm install
npm run start:dev
```

## 4. Daftar Endpoint
- `POST /api/monitoring` — Menerima data JSON dari ESP32 & simpan ke Supabase (HTTP `201`).
- `GET /api/monitoring?limit=50` — Mengambil riwayat data terbaru (untuk web/mobile app).
- `GET /api/monitoring/latest` — Mengambil 1 data sensor paling baru.
