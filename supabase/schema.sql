-- Jalankan query ini di Supabase Dashboard -> SQL Editor
-- untuk mereset (DROP) lalu membuat ulang tabel multi-device IoT.
-- PERHATIAN: DROP TABLE akan menghapus seluruh data lama.

DROP TABLE IF EXISTS public.monitorings CASCADE;
DROP TABLE IF EXISTS public.devices CASCADE;
DROP FUNCTION IF EXISTS public.set_updated_at();

-- 1. Tabel master perangkat (1 baris = 1 rangkaian ESP32/Arduino)
CREATE TABLE public.devices (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  code VARCHAR(50) NOT NULL UNIQUE,
  name VARCHAR(100) NOT NULL,
  location VARCHAR(100) NOT NULL DEFAULT '',
  api_key VARCHAR(64) NOT NULL UNIQUE,
  mode VARCHAR(10) NOT NULL DEFAULT 'AUTO'
    CHECK (mode IN ('AUTO', 'MANUAL')),
  pompa_manual BOOLEAN NOT NULL DEFAULT FALSE,
  batas_nyala INTEGER NOT NULL DEFAULT 30
    CHECK (batas_nyala >= 0 AND batas_nyala <= 100),
  batas_mati INTEGER NOT NULL DEFAULT 60
    CHECK (batas_mati >= 0 AND batas_mati <= 100),
  last_seen_at TIMESTAMPTZ NULL,
  created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  updated_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  CONSTRAINT chk_devices_batas_hysteresis CHECK (batas_nyala < batas_mati)
);

-- 2. Tabel riwayat data sensor per perangkat
CREATE TABLE public.monitorings (
  id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  device_id UUID NOT NULL REFERENCES public.devices(id) ON DELETE CASCADE,
  kelembaban_tanah INTEGER NOT NULL DEFAULT 0,
  suhu REAL NOT NULL DEFAULT 0,
  kelembaban_udara REAL NOT NULL DEFAULT 0,
  cahaya INTEGER NOT NULL DEFAULT 0,
  status_pompa VARCHAR(10) NOT NULL DEFAULT 'MATI',
  created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  updated_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- Index untuk query grafik per alat dan validasi x-device-key
CREATE INDEX idx_devices_api_key
  ON public.devices (api_key);

CREATE INDEX idx_monitorings_device_created_at
  ON public.monitorings (device_id, created_at DESC);

CREATE INDEX idx_monitorings_created_at
  ON public.monitorings (created_at DESC);

-- Trigger otomatis untuk kolom updated_at
CREATE FUNCTION public.set_updated_at()
RETURNS TRIGGER AS $$
BEGIN
  NEW.updated_at = NOW();
  RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_devices_updated_at
BEFORE UPDATE ON public.devices
FOR EACH ROW
EXECUTE FUNCTION public.set_updated_at();

CREATE TRIGGER trg_monitorings_updated_at
BEFORE UPDATE ON public.monitorings
FOR EACH ROW
EXECUTE FUNCTION public.set_updated_at();

-- Aktifkan RLS agar akses langsung publik dibatasi;
-- backend NestJS menggunakan service_role key sehingga tetap bisa membaca & menulis.
ALTER TABLE public.devices ENABLE ROW LEVEL SECURITY;
ALTER TABLE public.monitorings ENABLE ROW LEVEL SECURITY;

-- Contoh opsional membuat 1 alat awal manual (atau gunakan endpoint POST /api/devices dari web):
-- INSERT INTO public.devices (code, name, location, api_key)
-- VALUES ('ESP32-01', 'Pot Tanaman 1', 'Teras Depan', 'dev_contoh_ganti_dengan_kunci_acak_01');
