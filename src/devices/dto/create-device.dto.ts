export class CreateDeviceDto {
  name: string;
  code?: string;
  location?: string;
  batas_nyala?: number;
  batas_mati?: number;
}
