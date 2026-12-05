import {
  Injectable,
  InternalServerErrorException,
  UnauthorizedException,
} from '@nestjs/common';
import { SupabaseService } from '../supabase/supabase.service';
import { CreateMonitoringDto } from './dto/create-monitoring.dto';

@Injectable()
export class MonitoringService {
  private readonly devicesTable = 'devices';
  private readonly monitoringsTable = 'monitorings';

  constructor(private readonly supabaseService: SupabaseService) {}

  async create(deviceKey: string | undefined, dto: CreateMonitoringDto) {
    const trimmedKey = String(deviceKey ?? '').trim();
    if (!trimmedKey) {
      throw new UnauthorizedException(
        'Header x-device-key wajib disertakan oleh ESP32',
      );
    }

    const client = this.supabaseService.getClient();

    // 1. Verifikasi alat berdasarkan api_key
    const { data: device, error: deviceError } = await client
      .from(this.devicesTable)
      .select('id, code, name, mode, pompa_manual, batas_nyala, batas_mati')
      .eq('api_key', trimmedKey)
      .maybeSingle();

    if (deviceError) {
      throw new InternalServerErrorException(
        `Gagal memverifikasi perangkat: ${deviceError.message}`,
      );
    }

    if (!device) {
      throw new UnauthorizedException(
        'x-device-key tidak dikenali. Pastikan api_key sesuai dengan tabel devices.',
      );
    }

    // 2. Simpan pembacaan sensor ke tabel monitorings
    const payload = {
      device_id: device.id,
      kelembaban_tanah: Math.round(Number(dto.kelembaban_tanah ?? 0)) || 0,
      suhu: Number(dto.suhu ?? 0) || 0,
      kelembaban_udara: Number(dto.kelembaban_udara ?? 0) || 0,
      cahaya: Math.round(Number(dto.cahaya ?? 0)) || 0,
      status_pompa: String(dto.status_pompa ?? 'MATI')
        .trim()
        .toUpperCase()
        .slice(0, 10),
    };

    const { data: saved, error: insertError } = await client
      .from(this.monitoringsTable)
      .insert(payload)
      .select()
      .single();

    if (insertError) {
      throw new InternalServerErrorException(
        `Gagal menyimpan data ke Supabase: ${insertError.message}`,
      );
    }

    // 3. Perbarui last_seen_at agar status ONLINE/OFFLINE di web akurat
    await client
      .from(this.devicesTable)
      .update({ last_seen_at: new Date().toISOString() })
      .eq('id', device.id);

    // 4. Kembalikan data tersimpan + config terbaru untuk ESP32
    return {
      saved,
      config: {
        mode: device.mode,
        pompa_manual: device.pompa_manual,
        batas_nyala: device.batas_nyala,
        batas_mati: device.batas_mati,
      },
    };
  }

  async findAll(limit = 50, deviceId?: string) {
    const safeLimit = Math.min(Math.max(Number(limit) || 50, 1), 200);

    let query = this.supabaseService
      .getClient()
      .from(this.monitoringsTable)
      .select('*')
      .order('id', { ascending: false })
      .limit(safeLimit);

    if (deviceId?.trim()) {
      query = query.eq('device_id', deviceId.trim());
    }

    const { data, error } = await query;

    if (error) {
      throw new InternalServerErrorException(
        `Gagal mengambil data dari Supabase: ${error.message}`,
      );
    }

    return data ?? [];
  }

  async findLatest(deviceId?: string) {
    let query = this.supabaseService
      .getClient()
      .from(this.monitoringsTable)
      .select('*')
      .order('id', { ascending: false })
      .limit(1);

    if (deviceId?.trim()) {
      query = query.eq('device_id', deviceId.trim());
    }

    const { data, error } = await query.maybeSingle();

    if (error) {
      throw new InternalServerErrorException(
        `Gagal mengambil data terbaru dari Supabase: ${error.message}`,
      );
    }

    return data;
  }
}
