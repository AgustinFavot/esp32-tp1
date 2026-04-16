// ============================================================
//  LIBRERÍAS
// ============================================================
#include "DHT.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <Wire.h>


// ============================================================
//  CONFIGURACIÓN DE PANTALLA OLED
// ============================================================
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SH1106G display = Adafruit_SH1106G(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire);


// ============================================================
//  CONFIGURACIÓN DEL SENSOR DHT
// ============================================================
#define DHTTYPE DHT22
const int DHT_PIN = 33;
DHT dht(DHT_PIN, DHTTYPE);


// ============================================================
//  PINES
// ============================================================
const int PIN_POT        = 32;
const int PIN_ENC_PUSH   = 19;
const int PIN_TOUCH_MAS  = 27;
const int PIN_TOUCH_MENOS = 14;
const int PIN_LED_A      = 2;
const int PIN_LED_G      = 23;
const int SDA_PIN        = 21;
const int SCL_PIN        = 22;


// ============================================================
//  BOTÓN
// ============================================================
struct Button {
  const uint8_t PIN;
  uint32_t numberKeyPresses;
};

Button button1 = {PIN_ENC_PUSH, 1};


// ============================================================
//  VARIABLES GLOBALES
// ============================================================

// --- Debounce y touch ---
const unsigned long DEBOUNCE_MS    = 200;
const unsigned long INTERVALO_TOUCH = 300;
const int           TOUCH_UMBRAL   = 500;

// --- Rango de potencia válido (modificable por touch) ---
int minV = 0;
int maxV = 100;

// --- Potenciómetro ---
int adcValue = 0;

// --- Lectura no bloqueante del DHT ---
float temp = 0;
float hum  = 0;
unsigned long ultimaLecturaDHT = 0;
const unsigned long INTERVALO_DHT = 2000;

// --- Debounce touch ---
unsigned long ultimoTouch = 0;


// ============================================================
//  INTERRUPCIÓN — Botón de navegación de menú
// ============================================================
void IRAM_ATTR isr() {
  static uint32_t lastMillis = 0;
  if (millis() - lastMillis > DEBOUNCE_MS) {
    lastMillis = millis();
    button1.numberKeyPresses = (button1.numberKeyPresses % 4) + 1;
  }
}


// ============================================================
//  PANTALLA — Inicialización y encabezado
// ============================================================
void displayInit() {
  display.begin(0x3C, true);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(0, 0);
  display.display();
}

void mostrarEncabezado() {
  display.setCursor(0, 0);
  display.print("Modo ");
  display.print(button1.numberKeyPresses);
  display.print(" - ");
  switch (button1.numberKeyPresses) {
    case 1: display.println("Potencia");    break;
    case 2: display.println("Temp & Hum"); break;
    case 3: display.println("Limite Max"); break;
    case 4: display.println("Limite Min"); break;
  }
  display.drawFastHLine(0, 9, SCREEN_WIDTH, SH110X_WHITE);
  display.setCursor(0, 12);
}


// ============================================================
//  SETUP
// ============================================================
void setup() {
  Serial.begin(115200);

  pinMode(PIN_POT, INPUT);
  analogReadResolution(12);
  pinMode(PIN_LED_A, OUTPUT);
  pinMode(PIN_LED_G, OUTPUT);

  Wire.begin(SDA_PIN, SCL_PIN);
  dht.begin();
  displayInit();

  pinMode(button1.PIN, INPUT_PULLUP);
  attachInterrupt(button1.PIN, isr, FALLING);

  delay(500);
}


// ============================================================
//  LOOP PRINCIPAL
// ============================================================
void loop() {
  adcValue = analogRead(PIN_POT);

  validarLimites();

  display.clearDisplay();
  mostrarEncabezado();

  switch (button1.numberKeyPresses) {
    case 1: controlPotencia();     break;
    case 2: lecturaAmbiental();    break;
    case 3: ajustarLimiteMaximo(); break;
    case 4: ajustarLimiteMinimo(); break;
  }

  display.display();
  delay(100);
}


// ============================================================
//  MODO 1 — Control de potencia del LED azul por potenciómetro
// ============================================================
void controlPotencia() {
  int potencia = map(adcValue, 0, 4095, 0, 100);
  analogWrite(PIN_LED_A, map(adcValue, 0, 4095, 0, 255));

  bool dentroDeRango = (potencia >= minV && potencia <= maxV);

  display.print("Potencia: "); display.print(potencia); display.println(" %");
  display.println();
  display.print("Rango: ["); display.print(minV);
  display.print(" — "); display.print(maxV); display.println(" %]");
  display.println();
  display.println(dentroDeRango ? "   [OK]  dentro" : "   [!!] fuera");
}


// ============================================================
//  MODO 2 — Lectura ambiental (temperatura y humedad)
// ============================================================
void lecturaAmbiental() {
  unsigned long ahora = millis();
  if (ahora - ultimaLecturaDHT >= INTERVALO_DHT) {
    ultimaLecturaDHT = ahora;
    temp = dht.readTemperature();
    hum  = dht.readHumidity();
  }

  display.println("Ambiente");
  display.print("Temp: "); display.print(temp); display.println(" C");
  display.print("Hum:  "); display.print(hum);  display.println(" %");
  display.print(millis() / 1000); display.println(" s");
}


// ============================================================
//  MODO 3 — Ajuste del límite superior (maxV) por touch
// ============================================================
void ajustarLimiteMaximo() {
  int val_mas   = touchRead(PIN_TOUCH_MAS);
  int val_menos = touchRead(PIN_TOUCH_MENOS);
  unsigned long ahora = millis();

  if (ahora - ultimoTouch >= INTERVALO_TOUCH) {
    if (val_mas < TOUCH_UMBRAL && maxV <= 90)              { maxV += 10; ultimoTouch = ahora; }
    if (val_menos < TOUCH_UMBRAL && maxV >= 10 && maxV > minV) { maxV -= 10; ultimoTouch = ahora; }
  }

  mostrarLimiteMaximo(val_menos, val_mas);
}


// ============================================================
//  MODO 4 — Ajuste del límite inferior (minV) por touch
// ============================================================
void ajustarLimiteMinimo() {
  int val_mas   = touchRead(PIN_TOUCH_MAS);
  int val_menos = touchRead(PIN_TOUCH_MENOS);
  unsigned long ahora = millis();

  if (ahora - ultimoTouch >= INTERVALO_TOUCH) {
    if (val_mas < TOUCH_UMBRAL && minV <= 90 && minV < maxV) { minV += 10; ultimoTouch = ahora; }
    if (val_menos < TOUCH_UMBRAL && minV >= 10)               { minV -= 10; ultimoTouch = ahora; }
  }

  mostrarLimiteMinimo(val_menos, val_mas);
}


// ============================================================
//  PANTALLA — Límite superior: valor editable + min como ref
// ============================================================
void mostrarLimiteMaximo(int val_menos, int val_mas) {
  display.print("Val-: "); display.print(val_menos);
  display.print("  Val+: "); display.println(val_mas);
  display.println();
  display.println("   [ Limite MAX ]");
  display.print("      "); display.print(maxV); display.println(" %");
  display.println();
  display.print("   (Min fijo: "); display.print(minV); display.println(" %)");
}

// ============================================================
//  PANTALLA — Límite inferior: valor editable + max como ref
// ============================================================
void mostrarLimiteMinimo(int val_menos, int val_mas) {
  display.print("Val-: "); display.print(val_menos);
  display.print("  Val+: "); display.println(val_mas);
  display.println();
  display.println("   [ Limite MIN ]");
  display.print("      "); display.print(minV); display.println(" %");
  display.println();
  display.print("   (Max fijo: "); display.print(maxV); display.println(" %)");
}

// ============================================================
//  VALIDACIÓN — LED verde si la potencia está fuera de rango
// ============================================================
void validarLimites() {
  int potencia = map(adcValue, 0, 4095, 0, 100);
  digitalWrite(PIN_LED_G, (potencia > maxV || potencia < minV) ? HIGH : LOW);
}
