-- Jalankan query ini di Supabase Dashboard -> SQL Editor
-- untuk mereset (DROP) lalu membuat ulang database IoT Multi-ESP32 & Multi-Tingkat (Supabase-Only).
-- PERHATIAN: DROP TABLE akan menghapus seluruh data lama.

DROP FUNCTION IF EXISTS public.ingest_rack_monitoring(TEXT, REAL, REAL, INTEGER, JSONB, JSONB);
DROP FUNCTION IF EXISTS public.ingest_monitoring(TEXT, INTEGER, REAL, REAL, INTEGER, VARCHAR);
DROP TABLE IF EXISTS public.monitorings CASCADE;
DROP TABLE IF EXISTS public.zones CASCADE;
DROP TABLE IF EXISTS public.devices CASCADE;
DROP FUNCTION IF EXISTS public.set_updated_at();

-- 1. Tabel master ESP32 / Rak Tanaman (1 baris = 1 unit ESP32)
CREATE TABLE public.devices (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  code VARCHAR(50) NOT NULL UNIQUE
    DEFAULT ('ESP32-' || UPPER(SUBSTR(REPLACE(gen_random_uuid()::TEXT, '-', ''), 1, 6))),
  name VARCHAR(100) NOT NULL,
  location VARCHAR(100) NOT NULL DEFAULT '',
  api_key VARCHAR(64) NOT NULL UNIQUE
    DEFAULT ('dev_' || REPLACE(gen_random_uuid()::TEXT, '-', '')),
  has_dht BOOLEAN NOT NULL DEFAULT FALSE,
  has_ldr BOOLEAN NOT NULL DEFAULT FALSE,
  last_seen_at TIMESTAMPTZ NULL,
  created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  updated_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- 2. Tabel tingkat / baris tanaman per ESP32 (tiap ESP32 bebas 1..N tingkat)
CREATE TABLE public.zones (
  id UUID PRIMARY KEY DEFAULT gen_random_uuid(),
  device_id UUID NOT NULL REFERENCES public.devices(id) ON DELETE CASCADE,
  zone_index INTEGER NOT NULL CHECK (zone_index >= 1),
  name VARCHAR(100) NOT NULL,
  mode VARCHAR(10) NOT NULL DEFAULT 'AUTO'
    CHECK (mode IN ('AUTO', 'MANUAL')),
  pompa_manual BOOLEAN NOT NULL DEFAULT FALSE,
  soil_batas_nyala INTEGER NOT NULL DEFAULT 30
    CHECK (soil_batas_nyala >= 0 AND soil_batas_nyala <= 100),
  soil_batas_mati INTEGER NOT NULL DEFAULT 60
    CHECK (soil_batas_mati >= 0 AND soil_batas_mati <= 100),
  created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  updated_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  UNIQUE (device_id, zone_index),
  CONSTRAINT chk_zones_soil_hysteresis CHECK (soil_batas_nyala < soil_batas_mati)
);

-- 3. Tabel riwayat pembacaan sensor per tingkat
CREATE TABLE public.monitorings (
  id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  device_id UUID NOT NULL REFERENCES public.devices(id) ON DELETE CASCADE,
  zone_id UUID NOT NULL REFERENCES public.zones(id) ON DELETE CASCADE,
  soil_kelembaban INTEGER NOT NULL DEFAULT 0,
  dht_suhu REAL NULL,
  dht_kelembaban REAL NULL,
  ldr_cahaya INTEGER NULL,
  pompa_status VARCHAR(10) NOT NULL DEFAULT 'MATI',
  extra_sensors JSONB NOT NULL DEFAULT '{}'::JSONB,
  created_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- Index performa
CREATE INDEX idx_devices_api_key ON public.devices (api_key);
CREATE INDEX idx_zones_device_id ON public.zones (device_id, zone_index);
CREATE INDEX idx_monitorings_zone_created_at ON public.monitorings (zone_id, created_at DESC);
CREATE INDEX idx_monitorings_device_created_at ON public.monitorings (device_id, created_at DESC);

-- Trigger updated_at
CREATE FUNCTION public.set_updated_at()
RETURNS TRIGGER AS $$
BEGIN
  NEW.updated_at = NOW();
  RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_devices_updated_at
BEFORE UPDATE ON public.devices
FOR EACH ROW EXECUTE FUNCTION public.set_updated_at();

CREATE TRIGGER trg_zones_updated_at
BEFORE UPDATE ON public.zones
FOR EACH ROW EXECUTE FUNCTION public.set_updated_at();

-- 4. Fungsi RPC 1x POST dari ESP32 untuk semua tingkat sekaligus
CREATE FUNCTION public.ingest_rack_monitoring(
  p_api_key TEXT,
  p_dht_suhu REAL DEFAULT NULL,
  p_dht_kelembaban REAL DEFAULT NULL,
  p_ldr_cahaya INTEGER DEFAULT NULL,
  p_zones JSONB DEFAULT '[]'::JSONB,
  p_extra_sensors JSONB DEFAULT '{}'::JSONB
)
RETURNS JSONB
LANGUAGE plpgsql
SECURITY DEFINER
SET search_path = public
AS $$
DECLARE
  v_device public.devices%ROWTYPE;
  v_zone public.zones%ROWTYPE;
  v_item JSONB;
  v_zone_index INTEGER;
  v_zone_name VARCHAR(100);
  v_soil INTEGER;
  v_pompa VARCHAR(10);
  v_configs JSONB := '[]'::JSONB;
BEGIN
  -- 1. Verifikasi api_key ESP32
  SELECT * INTO v_device
  FROM public.devices
  WHERE api_key = TRIM(COALESCE(p_api_key, ''));

  IF NOT FOUND THEN
    RAISE EXCEPTION 'API key perangkat tidak valid atau belum terdaftar'
      USING ERRCODE = '28000';
  END IF;

  -- 2. Update status online & deteksi otomatis apakah ESP32 memasang DHT / LDR
  UPDATE public.devices
  SET
    last_seen_at = NOW(),
    has_dht = (p_dht_suhu IS NOT NULL OR p_dht_kelembaban IS NOT NULL),
    has_ldr = (p_ldr_cahaya IS NOT NULL)
  WHERE id = v_device.id;

  -- 3. Loop setiap tingkat yang dikirim ESP32 (bebas 1..N tingkat)
  FOR v_item IN SELECT * FROM jsonb_array_elements(COALESCE(p_zones, '[]'::JSONB))
  LOOP
    v_zone_index := (v_item->>'zone_index')::INTEGER;
    IF v_zone_index IS NULL OR v_zone_index < 1 THEN
      CONTINUE;
    END IF;

    v_zone_name := COALESCE(NULLIF(TRIM(v_item->>'nama'), ''), 'Tingkat ' || v_zone_index);
    v_soil      := COALESCE((v_item->>'soil_kelembaban')::INTEGER, 0);
    v_pompa     := LEFT(UPPER(TRIM(COALESCE(v_item->>'pompa_status', 'MATI'))), 10);

    -- Auto-register tingkat jika belum ada (tidak menimpa nama custom dari Web)
    INSERT INTO public.zones (device_id, zone_index, name)
    VALUES (v_device.id, v_zone_index, LEFT(v_zone_name, 100))
    ON CONFLICT (device_id, zone_index) DO NOTHING;

    SELECT * INTO v_zone
    FROM public.zones
    WHERE device_id = v_device.id AND zone_index = v_zone_index;

    INSERT INTO public.monitorings (
      device_id,
      zone_id,
      soil_kelembaban,
      dht_suhu,
      dht_kelembaban,
      ldr_cahaya,
      pompa_status,
      extra_sensors
    )
    VALUES (
      v_device.id,
      v_zone.id,
      v_soil,
      p_dht_suhu,
      p_dht_kelembaban,
      p_ldr_cahaya,
      v_pompa,
      COALESCE(v_item->'extra_sensors', p_extra_sensors, '{}'::JSONB)
    );

    -- Kumpulkan config terbaru tiap tingkat untuk dikirim balik ke ESP32
    v_configs := v_configs || jsonb_build_array(
      jsonb_build_object(
        'zone_index', v_zone.zone_index,
        'mode', v_zone.mode,
        'pompa_manual', v_zone.pompa_manual,
        'soil_batas_nyala', v_zone.soil_batas_nyala,
        'soil_batas_mati', v_zone.soil_batas_mati
      )
    );
  END LOOP;

  RETURN jsonb_build_object(
    'status', 'sukses',
    'device_id', v_device.id,
    'zones_config', v_configs
  );
END;
$$;

GRANT EXECUTE ON FUNCTION public.ingest_rack_monitoring(
  TEXT, REAL, REAL, INTEGER, JSONB, JSONB
) TO anon, authenticated;

-- 5. RLS Policy untuk Web App (@supabase/supabase-js)
--    Catatan: Jika nanti menambahkan login Supabase Auth, ubah "TO anon, authenticated" menjadi "TO authenticated".
ALTER TABLE public.devices ENABLE ROW LEVEL SECURITY;
ALTER TABLE public.zones ENABLE ROW LEVEL SECURITY;
ALTER TABLE public.monitorings ENABLE ROW LEVEL SECURITY;

CREATE POLICY "web_manage_devices" ON public.devices
  FOR ALL TO anon, authenticated USING (TRUE) WITH CHECK (TRUE);

CREATE POLICY "web_manage_zones" ON public.zones
  FOR ALL TO anon, authenticated USING (TRUE) WITH CHECK (TRUE);

CREATE POLICY "web_read_monitorings" ON public.monitorings
  FOR SELECT TO anon, authenticated USING (TRUE);

-- 6. Aktifkan Realtime
DO $$
BEGIN
  IF NOT EXISTS (
    SELECT 1 FROM pg_publication_tables
    WHERE pubname = 'supabase_realtime' AND schemaname = 'public' AND tablename = 'devices'
  ) THEN
    ALTER PUBLICATION supabase_realtime ADD TABLE public.devices;
  END IF;

  IF NOT EXISTS (
    SELECT 1 FROM pg_publication_tables
    WHERE pubname = 'supabase_realtime' AND schemaname = 'public' AND tablename = 'zones'
  ) THEN
    ALTER PUBLICATION supabase_realtime ADD TABLE public.zones;
  END IF;

  IF NOT EXISTS (
    SELECT 1 FROM pg_publication_tables
    WHERE pubname = 'supabase_realtime' AND schemaname = 'public' AND tablename = 'monitorings'
  ) THEN
    ALTER PUBLICATION supabase_realtime ADD TABLE public.monitorings;
  END IF;
END $$;

-- Contoh opsional membuat 1 rak awal manual (code & api_key otomatis dibuat Supabase):
-- INSERT INTO public.devices (name, location)
-- VALUES ('Rak Tanaman Utama', 'Teras Depan')
-- RETURNING id, code, name, api_key;
