#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "DHT.h"

// ================= 1. PENGATURAN WIFI, SERVER & IDENTITAS ALAT =================
const char* ssid       = "NAMA_WIFI_KAMU";       // Wajib Wi-Fi 2.4 GHz berinternet
const char* password   = "PASSWORD_WIFI_KAMU";

// Ganti dengan URL online NestJS (wajib pakai https:// dan akhiran /api/monitoring)
const char* serverURL  = "https://DOMAIN-NESTJS-KAMU.com/api/monitoring";

// Salin api_key unik dari hasil pendaftaran alat di web (POST /api/devices)
const char* DEVICE_KEY = "ISI_API_KEY_ALAT_INI";

// false = tes sensor offline | true = kirim data & sinkron kontrol dari web
const bool aktifKirimDatabase = true;

// ================= 2. PEMETAAN PIN =================
const int PIN_TANAH = 34;   // Capacitive Soil Moisture (ADC1)
const int PIN_LDR   = 35;   // Sensor LDR pin AO (ADC1)
const int PIN_DHT   = 4;    // Sensor DHT22 pin DATA
const int PIN_RELAY = 26;   // Relay 1 Channel 5V pin IN

#define DHTTYPE DHT22
DHT dht(PIN_DHT, DHTTYPE);

// ================= 3. KALIBRASI & LOGIKA POMPA (BISA DIUBAH DARI WEB) =================
// Sesuaikan dua angka ini dari nilai "(mentah: ...)" di Serial Monitor
const int NILAI_KERING = 3200; // 0% (kering di udara)
const int NILAI_BASAH  = 1400; // 100% (celup air sampai batas garis putih)

// Nilai default saat offline; otomatis diperbarui dari respon NestJS/Web
int batasNyala   = 30;      // Pompa NYALA jika tanah < batasNyala (mode AUTO)
int batasMati    = 60;      // Pompa MATI jika tanah >= batasMati (mode AUTO)
bool modeManual  = false;   // false = AUTO, true = MANUAL dari web
bool pompaManual = false;   // true = NYALA, false = MATI (khusus saat modeManual = true)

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

const unsigned long INTERVAL_BACA  = 2000;  // Baca sensor & cek pompa tiap 2 detik
const unsigned long INTERVAL_KIRIM = 10000; // Kirim data & ambil config web tiap 10 detik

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
    kontrolPompa();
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

void kontrolPompa() {
  if (modeManual) {
    // Mode MANUAL: pompa sepenuhnya mengikuti tombol di web
    digitalWrite(PIN_RELAY, pompaManual ? POMPA_NYALA : POMPA_MATI);
    statusPompaNyala = pompaManual;
    return;
  }

  // Mode AUTO: hysteresis mengikuti batasNyala & batasMati (bisa diubah dari web)
  if (!statusPompaNyala && kelembabanTanah < batasNyala) {
    digitalWrite(PIN_RELAY, POMPA_NYALA);
    statusPompaNyala = true;
  } else if (statusPompaNyala && kelembabanTanah >= batasMati) {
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
  Serial.print("Mode   : ");
  if (modeManual) {
    Serial.println("MANUAL");
  } else {
    Serial.print("AUTO (nyala <"); Serial.print(batasNyala);
    Serial.print("%, mati >="); Serial.print(batasMati); Serial.println("%)");
  }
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

void terapkanConfigDariServer(const String& bodyRespon) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, bodyRespon);

  if (err) {
    Serial.print("[Peringatan] Gagal parse JSON config: ");
    Serial.println(err.c_str());
    return;
  }

  if (!doc["config"].is<JsonObject>()) {
    return;
  }

  JsonObject cfg = doc["config"];

  const char* modeBaru = cfg["mode"] | "AUTO";
  modeManual  = (String(modeBaru) == "MANUAL");
  pompaManual = cfg["pompa_manual"] | false;

  int nyalaBaru = cfg["batas_nyala"] | batasNyala;
  int matiBaru  = cfg["batas_mati"]  | batasMati;

  if (nyalaBaru >= 0 && matiBaru <= 100 && nyalaBaru < matiBaru) {
    batasNyala = nyalaBaru;
    batasMati  = matiBaru;
  }

  // Terapkan langsung agar perubahan mode/pompa manual bereaksi tanpa menunggu siklus 2 detik
  kontrolPompa();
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
  http.addHeader("x-device-key", DEVICE_KEY);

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
    String bodyRespon = http.getString();
    Serial.print("Data terkirim! Kode respon: ");
    Serial.println(kodeRespon);

    if (kodeRespon == 200 || kodeRespon == 201) {
      terapkanConfigDariServer(bodyRespon);
    } else {
      Serial.println("Isi respon: " + bodyRespon);
    }
  } else {
    Serial.print("Gagal kirim data, kode error: ");
    Serial.println(http.errorToString(kodeRespon));
  }

  http.end();
}
