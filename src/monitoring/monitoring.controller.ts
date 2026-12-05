import {
  Body,
  Controller,
  Get,
  Headers,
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
  async create(
    @Headers('x-device-key') deviceKey: string | undefined,
    @Body() body: CreateMonitoringDto,
  ) {
    const result = await this.monitoringService.create(deviceKey, body);

    return {
      status: 'sukses',
      pesan: 'Data sensor berhasil disimpan',
      data: result.saved,
      config: result.config,
    };
  }

  @Get()
  async findAll(
    @Query('limit') limit?: string,
    @Query('device_id') deviceId?: string,
  ) {
    const rows = await this.monitoringService.findAll(
      limit ? Number(limit) : 50,
      deviceId,
    );

    return {
      status: 'sukses',
      data: rows,
    };
  }

  @Get('latest')
  async findLatest(@Query('device_id') deviceId?: string) {
    const latest = await this.monitoringService.findLatest(deviceId);

    return {
      status: 'sukses',
      data: latest,
    };
  }
}
