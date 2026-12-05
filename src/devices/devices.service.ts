import {
  BadRequestException,
  ConflictException,
  Injectable,
  InternalServerErrorException,
  NotFoundException,
} from '@nestjs/common';
import { randomBytes } from 'crypto';
import { SupabaseService } from '../supabase/supabase.service';
import { CreateDeviceDto } from './dto/create-device.dto';
import { UpdateDeviceDto } from './dto/update-device.dto';

const ONLINE_THRESHOLD_MS = 35_000;

@Injectable()
export class DevicesService {
  private readonly devicesTable = 'devices';
  private readonly monitoringsTable = 'monitorings';

  constructor(private readonly supabaseService: SupabaseService) {}

  private isOnline(lastSeenAt: string | null): boolean {
    if (!lastSeenAt) return false;
    const diff = Date.now() - new Date(lastSeenAt).getTime();
    return diff >= 0 && diff <= ONLINE_THRESHOLD_MS;
  }

  private generateApiKey(): string {
    return `dev_${randomBytes(24).toString('hex')}`;
  }

  private generateCode(): string {
    return `ESP32-${randomBytes(3).toString('hex').toUpperCase()}`;
  }

  private validateThresholds(batasNyala: number, batasMati: number) {
    if (
      !Number.isInteger(batasNyala) ||
      !Number.isInteger(batasMati) ||
      batasNyala < 0 ||
      batasNyala > 100 ||
      batasMati < 0 ||
      batasMati > 100
    ) {
      throw new BadRequestException(
        'batas_nyala dan batas_mati harus berupa bilangan bulat 0–100',
      );
    }

    if (batasNyala >= batasMati) {
      throw new BadRequestException(
        'batas_nyala harus lebih kecil dari batas_mati (contoh: 30 dan 60)',
      );
    }
  }

  async create(dto: CreateDeviceDto) {
    const name = String(dto.name ?? '').trim();
    if (!name) {
      throw new BadRequestException('Nama alat (name) wajib diisi');
    }

    const code = dto.code?.trim() ? dto.code.trim().slice(0, 50) : this.generateCode();
    const location = String(dto.location ?? '').trim().slice(0, 100);
    const batasNyala = dto.batas_nyala !== undefined ? Math.round(Number(dto.batas_nyala)) : 30;
    const batasMati = dto.batas_mati !== undefined ? Math.round(Number(dto.batas_mati)) : 60;

    this.validateThresholds(batasNyala, batasMati);

    const payload = {
      code,
      name: name.slice(0, 100),
      location,
      api_key: this.generateApiKey(),
      mode: 'AUTO',
      pompa_manual: false,
      batas_nyala: batasNyala,
      batas_mati: batasMati,
    };

    const { data, error } = await this.supabaseService
      .getClient()
      .from(this.devicesTable)
      .insert(payload)
      .select()
      .single();

    if (error) {
      if (error.code === '23505') {
        throw new ConflictException(`Kode alat "${code}" sudah digunakan`);
      }
      throw new InternalServerErrorException(
        `Gagal mendaftarkan alat ke Supabase: ${error.message}`,
      );
    }

    return {
      ...data,
      is_online: false,
      latest_monitoring: null,
    };
  }

  async findAll() {
    const client = this.supabaseService.getClient();

    const { data: devices, error } = await client
      .from(this.devicesTable)
      .select('*')
      .order('created_at', { ascending: true });

    if (error) {
      throw new InternalServerErrorException(
        `Gagal mengambil daftar alat: ${error.message}`,
      );
    }

    const list = devices ?? [];

    const enriched = await Promise.all(
      list.map(async (device) => {
        const { data: latest } = await client
          .from(this.monitoringsTable)
          .select('*')
          .eq('device_id', device.id)
          .order('id', { ascending: false })
          .limit(1)
          .maybeSingle();

        return {
          ...device,
          is_online: this.isOnline(device.last_seen_at),
          latest_monitoring: latest ?? null,
        };
      }),
    );

    return enriched;
  }

  async findOne(id: string) {
    const client = this.supabaseService.getClient();

    const { data: device, error } = await client
      .from(this.devicesTable)
      .select('*')
      .eq('id', id)
      .maybeSingle();

    if (error) {
      throw new BadRequestException(`ID alat tidak valid: ${error.message}`);
    }

    if (!device) {
      throw new NotFoundException(`Alat dengan ID "${id}" tidak ditemukan`);
    }

    const { data: latest } = await client
      .from(this.monitoringsTable)
      .select('*')
      .eq('device_id', device.id)
      .order('id', { ascending: false })
      .limit(1)
      .maybeSingle();

    return {
      ...device,
      is_online: this.isOnline(device.last_seen_at),
      latest_monitoring: latest ?? null,
    };
  }

  async update(id: string, dto: UpdateDeviceDto) {
    const existing = await this.findOne(id);

    const updates: Record<string, unknown> = {};

    if (dto.name !== undefined) {
      const name = String(dto.name).trim();
      if (!name) {
        throw new BadRequestException('Nama alat tidak boleh kosong');
      }
      updates.name = name.slice(0, 100);
    }

    if (dto.location !== undefined) {
      updates.location = String(dto.location).trim().slice(0, 100);
    }

    if (dto.mode !== undefined) {
      const mode = String(dto.mode).trim().toUpperCase();
      if (mode !== 'AUTO' && mode !== 'MANUAL') {
        throw new BadRequestException('mode harus bernilai "AUTO" atau "MANUAL"');
      }
      updates.mode = mode;
    }

    if (dto.pompa_manual !== undefined) {
      updates.pompa_manual = Boolean(dto.pompa_manual);
    }

    const nextBatasNyala =
      dto.batas_nyala !== undefined
        ? Math.round(Number(dto.batas_nyala))
        : existing.batas_nyala;
    const nextBatasMati =
      dto.batas_mati !== undefined
        ? Math.round(Number(dto.batas_mati))
        : existing.batas_mati;

    if (dto.batas_nyala !== undefined || dto.batas_mati !== undefined) {
      this.validateThresholds(nextBatasNyala, nextBatasMati);
      updates.batas_nyala = nextBatasNyala;
      updates.batas_mati = nextBatasMati;
    }

    if (Object.keys(updates).length === 0) {
      return existing;
    }

    const { data, error } = await this.supabaseService
      .getClient()
      .from(this.devicesTable)
      .update(updates)
      .eq('id', id)
      .select()
      .single();

    if (error) {
      throw new InternalServerErrorException(
        `Gagal memperbarui konfigurasi alat: ${error.message}`,
      );
    }

    return {
      ...data,
      is_online: this.isOnline(data.last_seen_at),
      latest_monitoring: existing.latest_monitoring,
    };
  }

  async regenerateKey(id: string) {
    const existing = await this.findOne(id);
    const newKey = this.generateApiKey();

    const { data, error } = await this.supabaseService
      .getClient()
      .from(this.devicesTable)
      .update({ api_key: newKey })
      .eq('id', id)
      .select()
      .single();

    if (error) {
      throw new InternalServerErrorException(
        `Gagal memperbarui api_key alat: ${error.message}`,
      );
    }

    return {
      ...data,
      is_online: this.isOnline(data.last_seen_at),
      latest_monitoring: existing.latest_monitoring,
    };
  }

  async remove(id: string) {
    await this.findOne(id);

    const { error } = await this.supabaseService
      .getClient()
      .from(this.devicesTable)
      .delete()
      .eq('id', id);

    if (error) {
      throw new InternalServerErrorException(
        `Gagal menghapus alat: ${error.message}`,
      );
    }

    return { deleted: true, id };
  }

  async findMonitorings(id: string, limit = 50) {
    await this.findOne(id);
    const safeLimit = Math.min(Math.max(Number(limit) || 50, 1), 500);

    const { data, error } = await this.supabaseService
      .getClient()
      .from(this.monitoringsTable)
      .select('*')
      .eq('device_id', id)
      .order('id', { ascending: false })
      .limit(safeLimit);

    if (error) {
      throw new InternalServerErrorException(
        `Gagal mengambil riwayat sensor alat: ${error.message}`,
      );
    }

    return data ?? [];
  }
}
