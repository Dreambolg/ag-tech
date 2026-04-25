#define BLYNK_TEMPLATE_ID "TMPL2uH2evCBg"
#define BLYNK_TEMPLATE_NAME "pinocho"
#define BLYNK_AUTH_TOKEN "IH_g-f_6Dvz_mueQHYLMMXjWIKNiffXV"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include "Adafruit_SHT31.h"

// --- Credenciales y Hardware ---
char ssid[] = "Megacable_2.4G_FC1E"; 
char pass[] = "qcHETCHe";

Adafruit_SHT31 sht30 = Adafruit_SHT31();
BlynkTimer timer;

const int pinSuelo = 34; 
const int pinBomba = 25; 

// Variables Globales (Umbrales de la Conciencia)
int porcActual = 0;
float tempActual = 0, humActual = 0;
int umbralMin = 30; // Dinámico via V4
int umbralMax = 65; // Dinámico via V5
bool shtOnline = false;

// --- SINCRONIZACIÓN BLYNK ---

// Control Manual de Bomba
BLYNK_WRITE(V3) {
  int val = param.asInt();
  digitalWrite(pinBomba, (val == 1) ? LOW : HIGH); // Lógica Relevador Inverso
  Serial.print(">>> ACCIÓN MANUAL: Bomba "); Serial.println(val == 1 ? "ON" : "OFF");
}

// Sliders de Umbrales (Aquí reside tu poder de calibración)
BLYNK_WRITE(V4) { umbralMin = param.asInt(); }
BLYNK_WRITE(V5) { umbralMax = param.asInt(); }

// Al conectar, recuperar los umbrales guardados en la nube
BLYNK_CONNECTED() {
  Blynk.syncVirtual(V4, V5);
  Serial.println("Sincronía con Azure completada: Umbrales restaurados.");
}

// --- NÚCLEO DE PROCESAMIENTO ---

void procesarHardware() {
  // 1. Suelo
  int raw = analogRead(pinSuelo);
  porcActual = map(raw, 3300, 1400, 0, 100);
  porcActual = constrain(porcActual, 0, 100);

  // 2. SHT30 (Aire) con manejo de errores
  tempActual = sht30.readTemperature();
  humActual = sht30.readHumidity();
  shtOnline = !isnan(tempActual);

  // 3. Histéresis de Riego (Usando tus variables de Slider)
  int estadoBomba = digitalRead(pinBomba);
  if (porcActual < umbralMin && estadoBomba == HIGH) {
    digitalWrite(pinBomba, LOW); // Enciende riego
    if(Blynk.connected()) Blynk.virtualWrite(V3, 1);
  } else if (porcActual > umbralMax && estadoBomba == LOW) {
    digitalWrite(pinBomba, HIGH); // Apaga riego
    if(Blynk.connected()) Blynk.virtualWrite(V3, 0);
  }

  // --- SERIAL MONITOR (Diagnóstico Noel Villarreal) ---
  Serial.print("[PINOCHO] Suelo: "); Serial.print(porcActual);
  Serial.print("% [Set: "); Serial.print(umbralMin); 
  Serial.print("-"); Serial.print(umbralMax); Serial.print("] | ");
  
  if (shtOnline) {
    Serial.print("T: "); Serial.print(tempActual, 1); Serial.print("C | H: "); Serial.print(humActual, 0); Serial.print("% | ");
  } else {
    Serial.print("SHT30: ERROR | ");
  }

  Serial.print("Bomba: "); Serial.print(digitalRead(pinBomba) == LOW ? "ON" : "OFF");
  Serial.print(" | WiFi: "); Serial.print(WiFi.RSSI()); Serial.println("dBm");

  // Envío a Blynk si hay conexión
  if (Blynk.connected()) {
    Blynk.virtualWrite(V0, porcActual);
    if (shtOnline) {
      Blynk.virtualWrite(V1, tempActual);
      Blynk.virtualWrite(V2, humActual);
    }
  }
}

// Gestión Agresiva de Red (Escudo anti-Megacable)
void gestionarRed() {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.begin(ssid, pass);
  } else if (!Blynk.connected()) {
    Blynk.connect();
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500); // Buffer de estabilización mental
  Serial.println("\nINICIANDO SISTEMA PINOCHO v11.5 - BAREBONES MODE");

  pinMode(pinBomba, OUTPUT);
  digitalWrite(pinBomba, HIGH); // Garantizar bomba apagada al inicio

  Wire.begin();
  if (!sht30.begin(0x44)) Serial.println("CRÍTICO: Sensor SHT30 no detectado. Revisa cableado SDA/SCL.");

  WiFi.begin(ssid, pass);
  Blynk.config(BLYNK_AUTH_TOKEN);

  // Temporizadores ajustados
  timer.setInterval(2500L, procesarHardware); // Procesa todo cada 2.5 seg
  timer.setInterval(12000L, gestionarRed);    // Chequeo de red cada 12 seg
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.run();
  }
  timer.run();
}