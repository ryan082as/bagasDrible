import {
  Body,
  Controller,
  Get,
  HttpCode,
  HttpStatus,
  Post,
  Query,
} from '@nestjs/common';
import { CreateMonitoringDto } from './dto/create-monitoring.dto';
import { MonitoringService } from './monitoring.service';

@Controller('monitoring')
export class MonitoringController {
  constructor(private readonly monitoringService: MonitoringService) {}

  @Post()
  @HttpCode(HttpStatus.CREATED)
  async create(@Body() body: CreateMonitoringDto) {
    const saved = await this.monitoringService.create(body);

    return {
      status: 'sukses',
      pesan: 'Data sensor berhasil disimpan',
      data: saved,
    };
  }

  @Get()
  async findAll(@Query('limit') limit?: string) {
    const rows = await this.monitoringService.findAll(
      limit ? Number(limit) : 50,
    );

    return {
      status: 'sukses',
      data: rows,
    };
  }

  @Get('latest')
  async findLatest() {
    const latest = await this.monitoringService.findLatest();

    return {
      status: 'sukses',
      data: latest,
    };
  }
}
