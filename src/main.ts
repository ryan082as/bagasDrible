import { NestFactory } from '@nestjs/core';
import { AppModule } from './app.module';

async function bootstrap() {
  const app = await NestFactory.create(AppModule);

  app.enableCors();
  app.setGlobalPrefix('api');

  const port = Number(process.env.PORT ?? 8000);
  await app.listen(port, '0.0.0.0');

  console.log(`Server NestJS berjalan di http://0.0.0.0:${port}`);
  console.log(`Endpoint ESP32: POST http://<IP_LAPTOP>:${port}/api/monitoring`);
}

bootstrap();
