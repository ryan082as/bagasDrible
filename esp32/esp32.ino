#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "DHT.h"

// ================= 1. PENGATURAN WIFI & SERVER ONLINE =================
const char* ssid      = "NAMA_WIFI_KAMU";       // Wajib Wi-Fi 2.4 GHz
const char* password  = "PASSWORD_WIFI_KAMU";

// Ganti dengan URL online NestJS (wajib pakai https:// dan akhiran /api/monitoring)
const char* serverURL = "https://DOMAIN-NESTJS-KAMU.com/api/monitoring";

// false = tes sensor offline | true = kirim data ke NestJS online
const bool aktifKirimDatabase = true;

// ================= 2. PEMETAAN PIN =================
const int PIN_TANAH = 34;   // Capacitive Soil Moisture (ADC1)
const int PIN_LDR   = 35;   // Sensor LDR pin AO (ADC1)
const int PIN_DHT   = 4;    // Sensor DHT22 pin DATA
const int PIN_RELAY = 26;   // Relay 1 Channel 5V pin IN

#define DHTTYPE DHT22
DHT dht(PIN_DHT, DHTTYPE);

// ================= 3. KALIBRASI & LOGIKA POMPA =================
// Sesuaikan dua angka ini dari nilai "(mentah: ...)" di Serial Monitor
const int NILAI_KERING = 3200; // 0% (kering di udara)
const int NILAI_BASAH  = 1400; // 100% (celup air sampai batas garis putih)

const int BATAS_NYALA = 30;    // Pompa NYALA jika tanah < 30%
const int BATAS_MATI  = 60;    // Pompa MATI jika tanah >= 60%

// Default Active LOW; tukar LOW/HIGH jika relay bekerja terbalik
const int POMPA_NYALA = LOW;
const int POMPA_MATI  = HIGH;

// ================= 4. VARIABEL DATA & TIMER =================
int mentahTanah       = 0;
int kelembabanTanah   = 0;
int nilaiCahaya       = 0;
float suhuUdara       = 0.0;
float kelembabanUdara = 0.0;
bool statusPompaNyala = false;

unsigned long waktuBacaTerakhir  = 0;
unsigned long waktuKirimTerakhir = 0;

const unsigned long INTERVAL_BACA  = 2000;  // Baca sensor tiap 2 detik
const unsigned long INTERVAL_KIRIM = 10000; // Kirim ke server tiap 10 detik

void setup() {
  Serial.begin(115200);

  digitalWrite(PIN_RELAY, POMPA_MATI);
  pinMode(PIN_RELAY, OUTPUT);

  analogSetAttenuation(ADC_11db);

  // Jika modul LDR 3-pin (hanya DO), hapus tanda "//" di bawah:
  // pinMode(PIN_LDR, INPUT);

  dht.begin();

  if (aktifKirimDatabase) {
    hubungkanWiFi();
  }
}

void loop() {
  unsigned long sekarang = millis();

  if (sekarang - waktuBacaTerakhir >= INTERVAL_BACA) {
    waktuBacaTerakhir = sekarang;

    bacaSemuaSensor();
    kontrolPompaOtomatis();
    tampilkanKeSerial();
  }

  if (aktifKirimDatabase && (sekarang - waktuKirimTerakhir >= INTERVAL_KIRIM)) {
    waktuKirimTerakhir = sekarang;
    kirimDataKeDatabase();
  }
}

void bacaSemuaSensor() {
  mentahTanah = analogRead(PIN_TANAH);
  kelembabanTanah = map(mentahTanah, NILAI_KERING, NILAI_BASAH, 0, 100);
  kelembabanTanah = constrain(kelembabanTanah, 0, 100);

  // Jika modul LDR 3-pin (DO), ganti analogRead menjadi digitalRead
  nilaiCahaya = analogRead(PIN_LDR);

  float bacaSuhu   = dht.readTemperature();
  float bacaLembab = dht.readHumidity();

  if (!isnan(bacaSuhu) && !isnan(bacaLembab)) {
    suhuUdara       = bacaSuhu;
    kelembabanUdara = bacaLembab;
  } else {
    Serial.println("[Peringatan] Gagal membaca DHT22, cek kabel DATA.");
  }
}

void kontrolPompaOtomatis() {
  if (!statusPompaNyala && kelembabanTanah < BATAS_NYALA) {
    digitalWrite(PIN_RELAY, POMPA_NYALA);
    statusPompaNyala = true;
  } else if (statusPompaNyala && kelembabanTanah >= BATAS_MATI) {
    digitalWrite(PIN_RELAY, POMPA_MATI);
    statusPompaNyala = false;
  }
}

void tampilkanKeSerial() {
  Serial.println("----------------------------------------");
  Serial.print("Tanah  : "); Serial.print(kelembabanTanah);
  Serial.print(" % (mentah: "); Serial.print(mentahTanah); Serial.println(")");
  Serial.print("Suhu   : "); Serial.print(suhuUdara, 1); Serial.println(" C");
  Serial.print("Udara  : "); Serial.print(kelembabanUdara, 1); Serial.println(" %");
  Serial.print("Cahaya : "); Serial.println(nilaiCahaya);
  Serial.print("Pompa  : "); Serial.println(statusPompaNyala ? "NYALA" : "MATI");
}

void hubungkanWiFi() {
  WiFi.begin(ssid, password);
  Serial.print("Menyambungkan ke Wi-Fi");

  int percobaan = 0;
  while (WiFi.status() != WL_CONNECTED && percobaan < 20) {
    delay(500);
    Serial.print(".");
    percobaan++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi Terhubung! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nWi-Fi gagal terhubung, sistem tetap berjalan secara offline.");
  }
}

void kirimDataKeDatabase() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi terputus, mencoba menyambung ulang...");
    WiFi.reconnect();
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setTimeout(8000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  if (!http.begin(client, serverURL)) {
    Serial.println("Gagal inisialisasi koneksi HTTPS.");
    return;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("Accept", "application/json");

  String statusTeks = statusPompaNyala ? "NYALA" : "MATI";

  String payload = "{";
  payload += "\"kelembaban_tanah\":" + String(kelembabanTanah) + ",";
  payload += "\"suhu\":" + String(suhuUdara, 1) + ",";
  payload += "\"kelembaban_udara\":" + String(kelembabanUdara, 1) + ",";
  payload += "\"cahaya\":" + String(nilaiCahaya) + ",";
  payload += "\"status_pompa\":\"" + statusTeks + "\"";
  payload += "}";

  int kodeRespon = http.POST(payload);
  if (kodeRespon > 0) {
    Serial.print("Data terkirim! Kode respon: ");
    Serial.println(kodeRespon);
    if (kodeRespon != 200 && kodeRespon != 201) {
      Serial.println("Isi respon: " + http.getString());
    }
  } else {
    Serial.print("Gagal kirim data, kode error: ");
    Serial.println(http.errorToString(kodeRespon));
  }

  http.end();
}
