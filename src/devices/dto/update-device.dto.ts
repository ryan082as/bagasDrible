export class UpdateDeviceDto {
  name?: string;
  location?: string;
  mode?: 'AUTO' | 'MANUAL';
  pompa_manual?: boolean;
  batas_nyala?: number;
  batas_mati?: number;
}
