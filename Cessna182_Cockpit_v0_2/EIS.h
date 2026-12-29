
#ifndef CESSNA_EIS_H
#define CESSNA_EIS_H

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <math.h>

// ==================================================
// CESSNA 182 - G1000 COCKPIT
// EIS v0.1
// ==================================================

TFT_eSprite eis = TFT_eSprite(&tft);

// Kolorystyka EIS
const uint16_t EIS_GREEN  = 0x47AE;
const uint16_t EIS_YELLOW = 0xFEA0;
const uint16_t EIS_RED    = 0xF986;
const uint16_t EIS_GRAY   = 0x632C;
const uint16_t EIS_BLACK  = TFT_BLACK;
const uint16_t EIS_WHITE  = TFT_WHITE;

// Parametry silnikowe
float eisThrottle = 0.0f;
float eisManifold = 10.0f;
float eisFuelFlow = 1.5f;
float eisOilPress = 30.0f;
float eisFuelQty  = 48.0f;
float eisBattery  = 16.8f;

// ==================================================
// PLYNNA ZMIANA WARTOSCI
// ==================================================

float eisSmooth(float current, float target,
                float dt, float tau) {

  return current +
    (target - current) *
    (1.0f - expf(-dt / tau));
}

// ==================================================
// AKTUALIZACJA PARAMETROW
// ==================================================

void updateEIS(float throttle, float battery,
               float dt,
               bool rcValid = true,
               bool batteryValid = true) {

  // ==================================
  // PARAMETRY ZALEZNE OD GAZU
  // ==================================

  if (rcValid) {

    eisThrottle = constrain(
      throttle, 0.0f, 100.0f
    );

    float gas = eisThrottle / 100.0f;

    float targetManifold = 10.0f + gas * 20.0f;
    float targetFuelFlow = 1.5f + gas * 17.4f;
    float targetOilPress = 30.0f + gas * 50.0f;

    eisManifold = eisSmooth(
      eisManifold, targetManifold, dt, 0.18f
    );

    eisFuelFlow = eisSmooth(
      eisFuelFlow, targetFuelFlow, dt, 0.65f
    );

    eisOilPress = eisSmooth(
      eisOilPress, targetOilPress, dt, 2.0f
    );
  }

  // ==================================
  // PARAMETRY ZALEZNE OD NAPIECIA
  // ==================================

  if (batteryValid) {

    eisBattery = battery;

    float targetFuelQty = constrain(
      (battery - 13.2f) / 3.6f,
      0.0f, 1.0f
    ) * 48.0f;

    eisFuelQty = eisSmooth(
      eisFuelQty, targetFuelQty, dt, 15.0f
    );
  }
}

// ==================================================
// RYSOWANIE LUKU WSKAZNIKA
// ==================================================

void eisArc(int cx, int cy, int radius,
            int startAngle, int endAngle,
            int thickness, uint16_t color) {

  for (int a = startAngle; a <= endAngle; a++) {

    float rad = a * DEG_TO_RAD;

    for (int r = radius - thickness + 1;
         r <= radius; r++) {

      int x = cx + r * sinf(rad);
      int y = cy - r * cosf(rad);

      eis.drawPixel(x, y, color);
    }
  }
}

// ==================================================
// OKRAGLY WSKAZNIK
// ==================================================

void eisGauge(int cx, const char* label,
              float value, float minValue,
              float maxValue) {

  const int cy = 43;
  const int radius = 23;

  eis.setTextDatum(MC_DATUM);
  eis.setTextColor(EIS_WHITE, EIS_BLACK);
  eis.drawString(label, cx, 19, 1);

  // Kolorowe zakresy
  eisArc(cx, cy, radius, -120, -65,
         2, EIS_GRAY);

  eisArc(cx, cy, radius, -65, 75,
         3, EIS_GREEN);

  eisArc(cx, cy, radius, 75, 95,
         3, EIS_YELLOW);

  eisArc(cx, cy, radius, 95, 120,
         3, EIS_RED);

  // Podzialka
  for (int a = -120; a <= 120; a += 30) {

    float rad = a * DEG_TO_RAD;

    int x1 = cx + 19 * sinf(rad);
    int y1 = cy - 19 * cosf(rad);

    int x2 = cx + 22 * sinf(rad);
    int y2 = cy - 22 * cosf(rad);

    eis.drawLine(x1, y1, x2, y2, EIS_WHITE);
  }

  // Wskazowka
  float position = constrain(
    (value - minValue) / (maxValue - minValue),
    0.0f, 1.0f
  );

  float angle =
    (-120.0f + position * 240.0f) * DEG_TO_RAD;

  int nx = cx + 17 * sinf(angle);
  int ny = cy - 17 * cosf(angle);

  eis.drawLine(cx, cy, nx, ny, EIS_WHITE);
  eis.fillCircle(cx, cy, 2, EIS_WHITE);

  // Wartosc cyfrowa
  eis.fillRect(cx - 17, 50, 34, 13, EIS_BLACK);

  eis.setTextColor(EIS_GREEN, EIS_BLACK);
  eis.drawFloat(value, 1, cx, 57, 2);
}

// ==================================================
// WSKAZNIK POZIOMY
// ==================================================

void eisBar(int y, const char* label,
            float value, float maxValue) {

  const int x = 58;
  const int width = 46;

  eis.setTextDatum(ML_DATUM);
  eis.setTextColor(EIS_WHITE, EIS_BLACK);
  eis.drawString(label, 3, y, 1);

  eis.fillRect(x, y - 3, 8, 5, EIS_RED);

  eis.fillRect(x + 8, y - 3,
               7, 5, EIS_YELLOW);

  eis.fillRect(x + 15, y - 3,
               31, 5, EIS_GREEN);

  float position = constrain(
    value / maxValue, 0.0f, 1.0f
  );

  int px = x + position * (width - 1);

  eis.fillTriangle(
    px - 3, y - 8,
    px + 3, y - 8,
    px, y - 3,
    EIS_WHITE
  );

  eis.setTextDatum(MR_DATUM);
  eis.setTextColor(EIS_GREEN, EIS_BLACK);
  eis.drawNumber((int)roundf(value), 125, y, 1);
}

// ==================================================
// NAPIECIE AKUMULATORA
// ==================================================

void eisDrawBattery() {

  uint16_t color = EIS_GREEN;

  if (eisBattery <= 14.0f) {
    color = EIS_RED;
  } else if (eisBattery <= 14.8f) {
    color = EIS_YELLOW;
  }

  eis.setTextDatum(ML_DATUM);
  eis.setTextColor(EIS_WHITE, EIS_BLACK);
  eis.drawString("BAT VOLTS", 4, 105, 1);

  // Kolorowy pasek napiecia
  eis.fillRect(4, 114, 11, 6, EIS_RED);
  eis.fillRect(15, 114, 10, 6, EIS_YELLOW);
  eis.fillRect(25, 114, 27, 6, EIS_GREEN);

  float position = constrain(
    (eisBattery - 13.2f) / 3.6f,
    0.0f, 1.0f
  );

  int px = 4 + position * 47;

  eis.fillTriangle(
    px - 3, 109,
    px + 3, 109,
    px, 114,
    EIS_WHITE
  );

  // Cyfrowa wartosc napiecia
  char voltage[16];

  snprintf(voltage, sizeof(voltage),
           "%.1f V", eisBattery);

  eis.setTextDatum(MR_DATUM);
  eis.setTextColor(color, EIS_BLACK);
  eis.drawString(voltage, 124, 115, 2);
}

// ==================================================
// KOMPLETNA KLATKA EIS
// ==================================================

void drawEIS() {

  eis.fillSprite(EIS_BLACK);

  eis.setTextDatum(MC_DATUM);
  eis.setTextColor(EIS_WHITE, EIS_BLACK);
  eis.drawString("ENGINE SYSTEM", 64, 5, 1);

  eisGauge(33, "MAN IN HG",
           eisManifold, 10.0f, 30.0f);

  eisGauge(95, "FFLOW GPH",
           eisFuelFlow, 0.0f, 20.0f);

  eis.drawFastHLine(4, 65, 120, EIS_GRAY);

  eisBar(76, "OIL PRESS",
         eisOilPress, 100.0f);

  eisBar(92, "FUEL QTY",
         eisFuelQty, 48.0f);

  eis.drawFastHLine(4, 98, 120, EIS_GRAY);

  eisDrawBattery();

  // Wysylanie obrazu na drugi ekran
  // dodamy po konfiguracji SPI i CS.
}

// ==================================================
// INICJALIZACJA BUFORA EIS
// ==================================================

bool initEIS() {

  eis.setColorDepth(16);

  if (eis.createSprite(128, 128) == nullptr) {

    Serial.println("EIS: BLAD ALOKACJI PAMIECI");
    return false;
  }

  Serial.println("CESSNA 182 - EIS READY");

  return true;
}

// ==================================================
// OSTRZEZENIA EIS
// ==================================================

void drawEISWarnings(bool rcValid,
                     bool batteryValid) {

  // Brak aktualnych danych kanalow RC
  if (!rcValid) {

    eis.fillRect(3, 13, 60, 50, EIS_GRAY);
    eis.fillRect(65, 13, 60, 50, EIS_GRAY);

    eis.drawLine(5, 15, 61, 61, EIS_RED);
    eis.drawLine(61, 15, 5, 61, EIS_RED);

    eis.drawLine(67, 15, 123, 61, EIS_RED);
    eis.drawLine(123, 15, 67, 61, EIS_RED);

    eis.fillRect(32, 30, 64, 16, EIS_BLACK);

    eis.setTextDatum(MC_DATUM);
    eis.setTextColor(EIS_RED, EIS_BLACK);
    eis.drawString("NO RC DATA", 64, 38, 1);

    // Brak symulowanego cisnienia oleju
    eis.fillRect(55, 67, 73, 15, EIS_BLACK);

    eis.setTextDatum(MR_DATUM);
    eis.drawString("---", 125, 76, 2);
  }

  // Brak aktualnego napiecia akumulatora
  if (!batteryValid) {

    // Brak wskazania ilosci paliwa
    eis.fillRect(55, 83, 73, 14, EIS_BLACK);

    eis.setTextDatum(MR_DATUM);
    eis.setTextColor(EIS_RED, EIS_BLACK);
    eis.drawString("---", 125, 92, 2);

    // Brak wskazania napiecia
    eis.fillRect(0, 99, 128, 29, EIS_BLACK);

    eis.setTextDatum(ML_DATUM);
    eis.setTextColor(EIS_WHITE, EIS_BLACK);
    eis.drawString("BAT VOLTS", 4, 105, 1);

    eis.setTextDatum(MR_DATUM);
    eis.setTextColor(EIS_RED, EIS_BLACK);
    eis.drawString("--- V", 124, 117, 2);
  }
}

#endif
