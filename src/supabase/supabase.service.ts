import { Injectable, InternalServerErrorException, Logger } from '@nestjs/common';
import { ConfigService } from '@nestjs/config';
import { createClient, SupabaseClient } from '@supabase/supabase-js';

@Injectable()
export class SupabaseService {
  private readonly logger = new Logger(SupabaseService.name);
  private client: SupabaseClient | null = null;

  constructor(private readonly configService: ConfigService) {
    const url = this.configService.get<string>('SUPABASE_URL');
    const key = this.configService.get<string>('SUPABASE_SERVICE_ROLE_KEY');

    if (
      !url ||
      !key ||
      url.includes('PROJECT_REF_KAMU') ||
      key.includes('ISI_SERVICE_ROLE_KEY')
    ) {
      this.logger.warn(
        'SUPABASE_URL atau SUPABASE_SERVICE_ROLE_KEY di file .env belum diisi!',
      );
      return;
    }

    this.client = createClient(url, key, {
      auth: { persistSession: false },
    });
  }

  getClient(): SupabaseClient {
    if (!this.client) {
      throw new InternalServerErrorException(
        'Konfigurasi Supabase di file .env belum lengkap. Isi SUPABASE_URL dan SUPABASE_SERVICE_ROLE_KEY lalu restart server.',
      );
    }
    return this.client;
  }
}
