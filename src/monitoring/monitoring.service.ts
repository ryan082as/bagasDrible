import { Injectable, InternalServerErrorException } from '@nestjs/common';
import { SupabaseService } from '../supabase/supabase.service';
import { CreateMonitoringDto } from './dto/create-monitoring.dto';

@Injectable()
export class MonitoringService {
  private readonly tableName = 'monitorings';

  constructor(private readonly supabaseService: SupabaseService) {}

  async create(dto: CreateMonitoringDto) {
    const payload = {
      kelembaban_tanah: Math.round(Number(dto.kelembaban_tanah ?? 0)) || 0,
      suhu: Number(dto.suhu ?? 0) || 0,
      kelembaban_udara: Number(dto.kelembaban_udara ?? 0) || 0,
      cahaya: Math.round(Number(dto.cahaya ?? 0)) || 0,
      status_pompa: String(dto.status_pompa ?? 'MATI')
        .trim()
        .toUpperCase()
        .slice(0, 10),
    };

    const { data, error } = await this.supabaseService
      .getClient()
      .from(this.tableName)
      .insert(payload)
      .select()
      .single();

    if (error) {
      throw new InternalServerErrorException(
        `Gagal menyimpan data ke Supabase: ${error.message}`,
      );
    }

    return data;
  }

  async findAll(limit = 50) {
    const safeLimit = Math.min(Math.max(Number(limit) || 50, 1), 200);

    const { data, error } = await this.supabaseService
      .getClient()
      .from(this.tableName)
      .select('*')
      .order('id', { ascending: false })
      .limit(safeLimit);

    if (error) {
      throw new InternalServerErrorException(
        `Gagal mengambil data dari Supabase: ${error.message}`,
      );
    }

    return data ?? [];
  }

  async findLatest() {
    const { data, error } = await this.supabaseService
      .getClient()
      .from(this.tableName)
      .select('*')
      .order('id', { ascending: false })
      .limit(1)
      .maybeSingle();

    if (error) {
      throw new InternalServerErrorException(
        `Gagal mengambil data terbaru dari Supabase: ${error.message}`,
      );
    }

    return data;
  }
}
