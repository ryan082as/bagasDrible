# Sistem Penyiram Rak Tanaman Bertingkat IoT (Supabase-Only + Modular)

Arsitektur **tanpa server backend**: banyak unit ESP32 (dengan jumlah tingkat/sensor berbeda-beda) dan 1 Web App terhubung langsung ke **Supabase** (PostgreSQL + REST RPC + Realtime).

- **1 Web App → Banyak ESP32 (`devices`)**
- **1 ESP32 → Bebas 1–5 Tingkat/Baris Tanaman (`zones`)** dengan sensor Soil Moisture & pompa masing-masing
- **Sensor Lingkungan Opsional per ESP32:** DHT22 (`has_dht`) dan LDR (`has_ldr`)
- **Kontrol dari Web per Tingkat:** mode `AUTO`/`MANUAL`, tombol `pompa_manual`, serta `soil_batas_nyala` & `soil_batas_mati`

---

## 1. Setup Database di Supabase
1. Buka **Supabase Dashboard → SQL Editor**.
2. Jalankan seluruh isi [supabase/schema.sql](supabase/schema.sql) *(melakukan `DROP` lalu `CREATE` tabel `devices`, `zones`, `monitorings`, fungsi RPC `ingest_rack_monitoring`, RLS, dan Realtime)*.
3. Ambil **Project URL** dan **anon / public key** dari **Project Settings → API**.

---

## 2. Hubungkan ESP32 ke Supabase
1. Daftarkan 1 unit ESP32 dari Web App (atau jalankan query ini di SQL Editor):
   ```sql
   INSERT INTO public.devices (name, location)
   VALUES ('Rak Tanaman Utama', 'Teras Depan')
   RETURNING id, code, name, api_key;
   ```
2. Buka [esp32/esp32.ino](esp32/esp32.ino) di Arduino IDE (wajib instal library **`DHT sensor library` by Adafruit** dan **`ArduinoJson` by Benoit Blanchon v7**):
   - Isi `ssid`, `password`, `SUPABASE_URL`, `SUPABASE_ANON_KEY`, dan `DEVICE_KEY` (salin dari `api_key`).
   - Atur `PAKAI_DHT`, `PAKAI_LDR`, dan jumlah baris di `daftarTingkat[]`.
3. Upload dan cek Serial Monitor (`115200`) hingga muncul **`Data terkirim! Kode respon: 200`**. Semua tingkat otomatis terdaftar di tabel `zones`.

---

## 3. Contoh Koneksi di Web App (`@supabase/supabase-js`)

```bash
npm install @supabase/supabase-js
```

```js
import { createClient } from '@supabase/supabase-js';

const supabase = createClient(
  'https://PROJECT_REF_KAMU.supabase.co',
  'ISI_SUPABASE_ANON_KEY_KAMU',
);

// 1. Daftarkan ESP32/Rak baru (code & api_key dibuat otomatis oleh Supabase)
const { data: newDevice } = await supabase
  .from('devices')
  .insert({ name: 'Rak Tanaman Utama', location: 'Teras Depan' })
  .select()
  .single();

// 2. Ambil semua ESP32 beserta semua tingkatnya (otomatis beda-beda jumlahnya!)
const { data: devices } = await supabase
  .from('devices')
  .select('*, zones(*)')
  .order('created_at', { ascending: true });

// 3. Ubah nama, batas siram Soil, atau kontrol pompa manual untuk 1 tingkat
await supabase
  .from('zones')
  .update({
    name: 'Tingkat 1 - Cabai',
    mode: 'MANUAL',
    pompa_manual: true,
    soil_batas_nyala: 35,
    soil_batas_mati: 65,
  })
  .eq('id', zoneId);

// 4. Ambil 50 riwayat pembacaan sensor terbaru untuk 1 tingkat
const { data: history } = await supabase
  .from('monitorings')
  .select('*')
  .eq('zone_id', zoneId)
  .order('id', { ascending: false })
  .limit(50);

// 5. Subscribe Realtime agar Web otomatis update saat ESP32 kirim data
supabase
  .channel('iot-rack-realtime')
  .on(
    'postgres_changes',
    { event: 'INSERT', schema: 'public', table: 'monitorings' },
    (payload) => console.log('Data baru masuk:', payload.new),
  )
  .subscribe();
```
