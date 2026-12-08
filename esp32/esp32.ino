#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "DHT.h"

// ================= 1. PENGATURAN WIFI, SUPABASE & IDENTITAS RAK =================
const char* ssid              = "NAMA_WIFI_KAMU";       // Wajib Wi-Fi 2.4 GHz berinternet
const char* password          = "PASSWORD_WIFI_KAMU";

const char* SUPABASE_URL      = "https://PROJECT_REF_KAMU.supabase.co";
const char* SUPABASE_ANON_KEY = "ISI_SUPABASE_ANON_KEY_KAMU";
const char* DEVICE_KEY        = "ISI_API_KEY_ESP32_INI"; // 1 key per ESP32

const bool aktifKirimDatabase = true;

// ================= 2. CUSTOM SENSOR BERSAMA (OPSIONAL PER ESP32) =================
const bool PAKAI_DHT = true;   // Ubah false jika ESP32 ini tidak memasang DHT22
const bool PAKAI_LDR = true;   // Ubah false jika ESP32 ini tidak memasang LDR

const int PIN_DHT = 4;         // Pin DATA sensor DHT22
const int PIN_LDR = 35;        // Pin AO sensor LDR (ADC1)

#define DHTTYPE DHT22
DHT dht(PIN_DHT, DHTTYPE);

// ================= 3. CUSTOM JUMLAH TINGKAT / BARIS TANAMAN =================
struct ZonaTanaman {
  int zoneIndex;          // Nomor urut tingkat: 1, 2, 3, ...
  const char* nama;       // Nama default saat auto-register di Supabase
  int pinSoil;            // Pin ADC1 sensor Soil Moisture: 34, 32, 33, 36, 39
  int pinRelay;           // Pin digital Relay Pompa: 26, 27, 25, 14, 13
  int soilAdcKering;      // Kalibrasi ADC sensor Soil 0% (kering di udara)
  int soilAdcBasah;       // Kalibrasi ADC sensor Soil 100% (celup air batas garis)

  // State internal (otomatis terisi program & disinkronkan dari Web):
  int soilAdcMentah;
  int soilPersen;
  int soilBatasNyala;
  int soilBatasMati;
  bool modeManual;
  bool pompaManual;
  bool pompaStatusNyala;

  ZonaTanaman(int idx, const char* nm, int pSoil, int pRelay, int adcKering, int adcBasah)
    : zoneIndex(idx),
      nama(nm),
      pinSoil(pSoil),
      pinRelay(pRelay),
      soilAdcKering(adcKering),
      soilAdcBasah(adcBasah),
      soilAdcMentah(0),
      soilPersen(0),
      soilBatasNyala(30),
      soilBatasMati(60),
      modeManual(false),
      pompaManual(false),
      pompaStatusNyala(false) {}
};

// Cukup tambah / hapus baris di bawah ini sesuai jumlah tingkat pada ESP32 ini!
ZonaTanaman daftarTingkat[] = {
  // { zoneIndex, nama,        pinSoil, pinRelay, soilAdcKering, soilAdcBasah }
  { 1,           "Tingkat 1", 34,      26,       3200,          1400 },
  { 2,           "Tingkat 2", 32,      27,       3200,          1400 },
  // { 3,        "Tingkat 3", 33,      25,       3200,          1400 },
  // { 4,        "Tingkat 4", 36,      14,       3200,          1400 },
};

const int JUMLAH_TINGKAT = sizeof(daftarTingkat) / sizeof(daftarTingkat[0]);

// Default Active LOW; tukar LOW/HIGH jika modul relay bekerja terbalik
const int RELAY_NYALA = LOW;
const int RELAY_MATI  = HIGH;

// ================= 4. VARIABEL SENSOR BERSAMA & TIMER =================
int ldrCahaya        = 0;
float dhtSuhu        = 0.0;
float dhtKelembaban  = 0.0;
bool dhtValid        = false;

unsigned long waktuBacaTerakhir  = 0;
unsigned long waktuKirimTerakhir = 0;

const unsigned long INTERVAL_BACA  = 2000;  // Baca sensor & cek pompa tiap 2 detik
const unsigned long INTERVAL_KIRIM = 10000; // Kirim semua tingkat ke Supabase tiap 10 detik

void setup() {
  Serial.begin(115200);

  // Matikan semua relay di awal agar pompa tidak menyala sendiri saat boot
  for (int i = 0; i < JUMLAH_TINGKAT; i++) {
    digitalWrite(daftarTingkat[i].pinRelay, RELAY_MATI);
    pinMode(daftarTingkat[i].pinRelay, OUTPUT);
  }

  analogSetAttenuation(ADC_11db);

  if (PAKAI_DHT) {
    dht.begin();
  }

  if (aktifKirimDatabase) {
    hubungkanWiFi();
  }
}

void loop() {
  unsigned long sekarang = millis();

  if (sekarang - waktuBacaTerakhir >= INTERVAL_BACA) {
    waktuBacaTerakhir = sekarang;

    bacaSemuaSensor();
    kontrolSemuaPompa();
    tampilkanKeSerial();
  }

  if (aktifKirimDatabase && (sekarang - waktuKirimTerakhir >= INTERVAL_KIRIM)) {
    waktuKirimTerakhir = sekarang;
    kirimDataKeSupabase();
  }
}

void bacaSemuaSensor() {
  // 1. Baca sensor Soil Moisture setiap tingkat
  for (int i = 0; i < JUMLAH_TINGKAT; i++) {
    ZonaTanaman& z = daftarTingkat[i];
    int mentah = analogRead(z.pinSoil);
    int persen = map(mentah, z.soilAdcKering, z.soilAdcBasah, 0, 100);
    z.soilAdcMentah = mentah;
    z.soilPersen    = constrain(persen, 0, 100);
  }

  // 2. Baca sensor LDR bersama (jika dipasang)
  if (PAKAI_LDR) {
    ldrCahaya = analogRead(PIN_LDR);
  }

  // 3. Baca sensor DHT22 bersama (jika dipasang)
  if (PAKAI_DHT) {
    float bacaSuhu   = dht.readTemperature();
    float bacaLembab = dht.readHumidity();

    if (!isnan(bacaSuhu) && !isnan(bacaLembab)) {
      dhtSuhu       = bacaSuhu;
      dhtKelembaban = bacaLembab;
      dhtValid      = true;
    } else {
      Serial.println("[Peringatan] Gagal membaca DHT22, cek kabel DATA.");
    }
  }
}

void kontrolSemuaPompa() {
  for (int i = 0; i < JUMLAH_TINGKAT; i++) {
    ZonaTanaman& z = daftarTingkat[i];

    if (z.modeManual) {
      digitalWrite(z.pinRelay, z.pompaManual ? RELAY_NYALA : RELAY_MATI);
      z.pompaStatusNyala = z.pompaManual;
      continue;
    }

    // Mode AUTO (Hysteresis independen per tingkat)
    if (!z.pompaStatusNyala && z.soilPersen < z.soilBatasNyala) {
      digitalWrite(z.pinRelay, RELAY_NYALA);
      z.pompaStatusNyala = true;
    } else if (z.pompaStatusNyala && z.soilPersen >= z.soilBatasMati) {
      digitalWrite(z.pinRelay, RELAY_MATI);
      z.pompaStatusNyala = false;
    }
  }
}

void tampilkanKeSerial() {
  Serial.println("========================================");
  if (PAKAI_DHT && dhtValid) {
    Serial.print("DHT22  : "); Serial.print(dhtSuhu, 1); Serial.print(" C | ");
    Serial.print(dhtKelembaban, 1); Serial.println(" %");
  }
  if (PAKAI_LDR) {
    Serial.print("LDR    : "); Serial.println(ldrCahaya);
  }

  for (int i = 0; i < JUMLAH_TINGKAT; i++) {
    ZonaTanaman& z = daftarTingkat[i];
    Serial.print("["); Serial.print(z.nama); Serial.print("] ");
    Serial.print("Soil: "); Serial.print(z.soilPersen);
    Serial.print("% (ADC: "); Serial.print(z.soilAdcMentah); Serial.print(") | ");
    Serial.print("Mode: "); Serial.print(z.modeManual ? "MANUAL" : "AUTO");
    Serial.print(" | Pompa: "); Serial.println(z.pompaStatusNyala ? "NYALA" : "MATI");
  }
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
    Serial.println("\nWi-Fi gagal terhubung, sistem tetap berjalan offline.");
  }
}

void terapkanConfigDariServer(const String& bodyRespon) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, bodyRespon);

  if (err) {
    Serial.print("[Peringatan] Gagal parse JSON respon: ");
    Serial.println(err.c_str());
    return;
  }

  if (!doc["zones_config"].is<JsonArray>()) {
    return;
  }

  JsonArray configs = doc["zones_config"].as<JsonArray>();
  for (JsonObject cfg : configs) {
    int idx = cfg["zone_index"] | 0;

    for (int i = 0; i < JUMLAH_TINGKAT; i++) {
      if (daftarTingkat[i].zoneIndex != idx) continue;

      ZonaTanaman& z = daftarTingkat[i];
      const char* modeBaru = cfg["mode"] | "AUTO";
      z.modeManual  = (String(modeBaru) == "MANUAL");
      z.pompaManual = cfg["pompa_manual"] | false;

      int nyalaBaru = cfg["soil_batas_nyala"] | z.soilBatasNyala;
      int matiBaru  = cfg["soil_batas_mati"]  | z.soilBatasMati;

      if (nyalaBaru >= 0 && matiBaru <= 100 && nyalaBaru < matiBaru) {
        z.soilBatasNyala = nyalaBaru;
        z.soilBatasMati  = matiBaru;
      }
      break;
    }
  }

  kontrolSemuaPompa();
}

void kirimDataKeSupabase() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi terputus, mencoba menyambung ulang...");
    WiFi.reconnect();
    return;
  }

  String rpcURL = String(SUPABASE_URL) + "/rest/v1/rpc/ingest_rack_monitoring";

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setTimeout(8000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  if (!http.begin(client, rpcURL)) {
    Serial.println("Gagal inisialisasi koneksi HTTPS ke Supabase.");
    return;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("Accept", "application/json");
  http.addHeader("apikey", SUPABASE_ANON_KEY);
  http.addHeader("Authorization", String("Bearer ") + SUPABASE_ANON_KEY);

  JsonDocument reqDoc;
  reqDoc["p_api_key"] = DEVICE_KEY;

  if (PAKAI_DHT && dhtValid) {
    reqDoc["p_dht_suhu"]       = round(dhtSuhu * 10.0) / 10.0;
    reqDoc["p_dht_kelembaban"] = round(dhtKelembaban * 10.0) / 10.0;
  } else {
    reqDoc["p_dht_suhu"]       = nullptr;
    reqDoc["p_dht_kelembaban"] = nullptr;
  }

  if (PAKAI_LDR) {
    reqDoc["p_ldr_cahaya"] = ldrCahaya;
  } else {
    reqDoc["p_ldr_cahaya"] = nullptr;
  }

  JsonArray zonesArr = reqDoc["p_zones"].to<JsonArray>();
  for (int i = 0; i < JUMLAH_TINGKAT; i++) {
    ZonaTanaman& z = daftarTingkat[i];
    JsonObject obj = zonesArr.add<JsonObject>();
    obj["zone_index"]      = z.zoneIndex;
    obj["nama"]            = z.nama;
    obj["soil_kelembaban"] = z.soilPersen;
    obj["pompa_status"]    = z.pompaStatusNyala ? "NYALA" : "MATI";
  }

  String payload;
  serializeJson(reqDoc, payload);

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
    Serial.print("Gagal kirim data, error: ");
    Serial.println(http.errorToString(kodeRespon));
  }

  http.end();
}
