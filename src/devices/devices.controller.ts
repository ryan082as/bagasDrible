import {
  Body,
  Controller,
  Delete,
  Get,
  HttpCode,
  HttpStatus,
  Param,
  Patch,
  Post,
  Query,
} from '@nestjs/common';
import { DevicesService } from './devices.service';
import { CreateDeviceDto } from './dto/create-device.dto';
import { UpdateDeviceDto } from './dto/update-device.dto';

@Controller('devices')
export class DevicesController {
  constructor(private readonly devicesService: DevicesService) {}

  @Post()
  @HttpCode(HttpStatus.CREATED)
  async create(@Body() body: CreateDeviceDto) {
    const device = await this.devicesService.create(body);
    return {
      status: 'sukses',
      pesan: 'Alat berhasil didaftarkan. Salin api_key ke kode ESP32.',
      data: device,
    };
  }

  @Get()
  async findAll() {
    const devices = await this.devicesService.findAll();
    return {
      status: 'sukses',
      data: devices,
    };
  }

  @Get(':id')
  async findOne(@Param('id') id: string) {
    const device = await this.devicesService.findOne(id);
    return {
      status: 'sukses',
      data: device,
    };
  }

  @Patch(':id')
  async update(@Param('id') id: string, @Body() body: UpdateDeviceDto) {
    const device = await this.devicesService.update(id, body);
    return {
      status: 'sukses',
      pesan: 'Pengaturan alat berhasil diperbarui',
      data: device,
    };
  }

  @Post(':id/regenerate-key')
  async regenerateKey(@Param('id') id: string) {
    const device = await this.devicesService.regenerateKey(id);
    return {
      status: 'sukses',
      pesan: 'API key baru berhasil dibuat. Perbarui DEVICE_KEY di ESP32.',
      data: device,
    };
  }

  @Delete(':id')
  async remove(@Param('id') id: string) {
    const result = await this.devicesService.remove(id);
    return {
      status: 'sukses',
      pesan: 'Alat beserta riwayat sensornya berhasil dihapus',
      data: result,
    };
  }

  @Get(':id/monitorings')
  async findMonitorings(
    @Param('id') id: string,
    @Query('limit') limit?: string,
  ) {
    const rows = await this.devicesService.findMonitorings(
      id,
      limit ? Number(limit) : 50,
    );
    return {
      status: 'sukses',
      data: rows,
    };
  }
}
