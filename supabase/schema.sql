-- Jalankan query ini di Supabase Dashboard -> SQL Editor
-- untuk mereset (DROP) lalu membuat ulang tabel monitoring tanaman IoT.
-- PERHATIAN: DROP TABLE akan menghapus seluruh data lama di tabel monitorings.

DROP TABLE IF EXISTS public.monitorings CASCADE;
DROP FUNCTION IF EXISTS public.set_updated_at();

CREATE TABLE public.monitorings (
  id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  kelembaban_tanah INTEGER NOT NULL DEFAULT 0,
  suhu REAL NOT NULL DEFAULT 0,
  kelembaban_udara REAL NOT NULL DEFAULT 0,
  cahaya INTEGER NOT NULL DEFAULT 0,
  status_pompa VARCHAR(10) NOT NULL DEFAULT 'MATI',
  created_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  updated_at TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

CREATE INDEX idx_monitorings_created_at
  ON public.monitorings (created_at DESC);

-- Trigger agar kolom updated_at ikut terbarui saat update
CREATE FUNCTION public.set_updated_at()
RETURNS TRIGGER AS $$
BEGIN
  NEW.updated_at = NOW();
  RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER trg_monitorings_updated_at
BEFORE UPDATE ON public.monitorings
FOR EACH ROW
EXECUTE FUNCTION public.set_updated_at();

-- Aktifkan RLS agar akses langsung publik dibatasi;
-- backend NestJS menggunakan service_role key sehingga tetap bisa membaca & menulis.
ALTER TABLE public.monitorings ENABLE ROW LEVEL SECURITY;
