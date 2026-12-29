
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <math.h>
#include "MSP.h"
#include "Hardware.h"

// ==================================================
// CESSNA 182 - G1000 COCKPIT
// COCKPIT v1.2 - LIVE / STARTUP SCREEN
// ==================================================

TFT_eSPI tft = TFT_eSPI();
#include "EIS.h"
TFT_eSprite pfd = TFT_eSprite(&tft);

// Rozdzielczosc
const int W = 128;
const int H = 128;
const int CX = 64;
const int CY = 64;

// Kolorystyka
const uint16_t SKY    = 0x13B6;
const uint16_t GROUND = 0x8284;
const uint16_t TAPE   = 0x2187;
const uint16_t WHITE  = TFT_WHITE;
const uint16_t BLACK  = TFT_BLACK;
const uint16_t YELLOW = TFT_YELLOW;
const uint16_t CYAN   = TFT_CYAN;

// Tryb pracy kokpitu
const bool DEMO_MODE = false;

// Diagnostyka wydajnosci
constexpr bool FPS_DEBUG = true;

// Minimalna predkosc dla wskazania GPS TRK
constexpr float GPS_TRACK_MIN_SPEED = 3.0f;

// Kanal gazu - wewnetrzne mapowanie INAV
const uint8_t THROTTLE_CHANNEL = 3;

// Zakres sygnalu gazu
const uint16_t THROTTLE_MIN = 1000;
const uint16_t THROTTLE_MAX = 2000;

// Przeliczanie gazu na procenty
float getThrottlePercent() {

  if (getRCLinkState() != RC_LINK_OK || !mspRCValid() ||
      flight.channelCount <= THROTTLE_CHANNEL) {

    return -1.0f;
  }

  float throttle = flight.channels[THROTTLE_CHANNEL];

  // Kontrola poprawnosci sygnalu RC
if (throttle < 800.0f || throttle > 2200.0f) {
  return -1.0f;
}

  float percent =
    (throttle - THROTTLE_MIN) * 100.0f /
    (THROTTLE_MAX - THROTTLE_MIN);

  return constrain(percent, 0.0f, 100.0f);
}

// Dane lotu
float roll = 0;
float pitch = 0;
int speed = 65;
int altitude = 0;
int track = 90;

// Odswiezanie
unsigned long lastFrame = 0;
const unsigned long FRAME_MS = 40;

// Ekran powitalny - wylacznie animacja czasu, bez blokowania MSP.
constexpr bool STARTUP_SCREEN_ENABLED = true;
constexpr unsigned long STARTUP_SCREEN_MS = 2000;
unsigned long startupStarted = 0;
bool startupActive = false;
void pushDisplays();

// ==================================================
// LINIA OBRACANA WRAZ Z HORYZONTEM
// ==================================================

void horizonLine(float x1, float y1,
                 float x2, float y2,
                 uint16_t color) {

  float angle = -roll * DEG_TO_RAD;
  float c = cosf(angle);
  float s = sinf(angle);

  y1 += pitch * 1.6f;
  y2 += pitch * 1.6f;

  int ax = CX + x1 * c - y1 * s;
  int ay = CY + x1 * s + y1 * c;

  int bx = CX + x2 * c - y2 * s;
  int by = CY + x2 * s + y2 * c;

  pfd.drawLine(ax, ay, bx, by, color);
}

// ==================================================
// SZTUCZNY HORYZONT
// ==================================================

void drawHorizon() {

  float angle = roll * DEG_TO_RAD;
  float c = cosf(angle);
  float s = sinf(angle);

  for (int y = 14; y < 108; y++) {

    for (int x = 0; x < W; x++) {

      float localY =
        (x - CX) * s +
        (y - CY) * c -
        pitch * 1.6f;

      uint16_t color =
        localY < 0 ? SKY : GROUND;

      pfd.drawPixel(x, y, color);
    }
  }

  // Glowna linia horyzontu
  horizonLine(-180, 0, 180, 0, WHITE);

  // Skala pochylenia
  for (int deg = -40; deg <= 40; deg += 5) {

    if (deg == 0) continue;

    float y = -deg * 1.6f;
    int length = (deg % 10 == 0) ? 17 : 8;

    horizonLine(-length, y,
                 length, y, WHITE);
  }
}

// ==================================================
// SYMBOL SAMOLOTU
// ==================================================

void drawAircraft() {

  pfd.drawFastHLine(43, 64, 13, YELLOW);
  pfd.drawLine(55, 64, 59, 69, YELLOW);

  pfd.drawFastHLine(73, 64, 13, YELLOW);
  pfd.drawLine(73, 64, 69, 69, YELLOW);

  pfd.fillRect(62, 63, 5, 3, YELLOW);
}

// ==================================================
// SKALA PRZECHYLENIA
// ==================================================

void drawRollScale() {

  for (int a = -45; a <= 45; a++) {

    float r = a * DEG_TO_RAD;

    int x = 64 + 40 * sinf(r);
    int y = 57 - 40 * cosf(r);

    pfd.drawPixel(x, y, WHITE);
  }

  for (int a = -45; a <= 45; a += 15) {

    float r = a * DEG_TO_RAD;

    int x1 = 64 + 40 * sinf(r);
    int y1 = 57 - 40 * cosf(r);

    int x2 = 64 + 35 * sinf(r);
    int y2 = 57 - 35 * cosf(r);

    pfd.drawLine(x1, y1, x2, y2, WHITE);
  }

  float r = -roll * DEG_TO_RAD;

  int x = 64 + 31 * sinf(r);
  int y = 57 - 31 * cosf(r);

  pfd.fillTriangle(
    x, y - 4,
    x - 4, y + 3,
    x + 4, y + 3,
    WHITE
  );
}

// ==================================================
// PREDKOSC I WYSOKOSC
// ==================================================

void drawTape(int x, int value, bool left) {

  pfd.fillRect(x, 25, 24, 78, TAPE);

  pfd.setTextColor(WHITE, TAPE);
  pfd.setTextDatum(MC_DATUM);

  for (int d = -20; d <= 20; d += 10) {

    int y = 64 - d * 1.5;
    int number = value + d;

    // Predkosc nie moze byc ujemna, wysokosc wzgledna moze.
    if ((left && number >= 0) ||
        (!left && number >= -999 && number <= 9999)) {

      pfd.drawNumber(number, x + 12, y, 1);

      if (left) {
        pfd.drawFastHLine(x + 20, y, 4, WHITE);
      } else {
        pfd.drawFastHLine(x, y, 4, WHITE);
      }
    }
  }

  int bx = left ? 1 : 98;

  pfd.fillRect(bx, 55, 29, 18, BLACK);
  pfd.drawRect(bx, 55, 29, 18, WHITE);

  pfd.setTextColor(WHITE, BLACK);
  // Cztery znaki mieszcza sie w polu tylko mniejsza czcionka.
  pfd.drawNumber(value, bx + 14, 64,
                 (value < -99 || value > 999) ? 1 : 2);
}

// ==================================================
// KIERUNEK GPS
// ==================================================

void drawTrack() {

  pfd.fillRect(30, 108, 68, 20, BLACK);
  pfd.drawRect(30, 108, 68, 20, TAPE);

  pfd.setTextDatum(MC_DATUM);
  pfd.setTextColor(CYAN, BLACK);

  // TRK wyswietlamy tylko przy poprawnym 3D FIX i ruchu.
  // W przeciwnym razie dolne pole sluzy jako diagnostyka GPS.
  bool showTrack = DEMO_MODE
    ? speed > GPS_TRACK_MIN_SPEED
    : mspGPSFix3DValid() && flight.gpsSpeed > GPS_TRACK_MIN_SPEED;

  if (!showTrack) {
    if (DEMO_MODE) {
      pfd.drawString("TRK ---", 64, 104, 1);
      return;
    }

    bool fresh = mspGPSDataFresh();
    const char* gpsStatus;
    uint16_t statusColor;

    if (!fresh) {
      gpsStatus = "NO GPS DATA";
      statusColor = TFT_RED;
    } else if (flight.gpsFixType == INAV_GPS_FIX_3D) {
      gpsStatus = "GPS FIX";
      statusColor = EIS_GREEN;
    } else if (flight.gpsFixType == INAV_GPS_FIX_2D) {
      gpsStatus = "GPS 2D";
      statusColor = YELLOW;
    } else {
      gpsStatus = "GPS SEARCH";
      statusColor = YELLOW;
    }

    char sats[16];
    if (fresh) {
      snprintf(sats, sizeof(sats), "SAT: %02u",
               (unsigned int)flight.satellites);
    } else {
      snprintf(sats, sizeof(sats), "SAT: --");
    }

    // Dwa wiersze czcionki 1 (6 px/znak) w istniejacym polu 68x20.
    pfd.setTextColor(statusColor, BLACK);
    pfd.drawString(gpsStatus, 64, 113, 1);
    pfd.setTextColor(WHITE, BLACK);
    pfd.drawString(sats, 64, 122, 1);
    return;
  }

  char buf[16];

  snprintf(buf, sizeof(buf),
           "TRK %03d", track);

  pfd.drawString(buf, 64, 104, 1);

  pfd.setTextColor(WHITE, BLACK);

  snprintf(buf, sizeof(buf),
           "%03d", (track + 330) % 360);

  pfd.drawString(buf, 41, 120, 1);

  snprintf(buf, sizeof(buf),
           "%03d", (track + 30) % 360);

  pfd.drawString(buf, 87, 120, 1);

  const char* directions[] = {
    "N", "NE", "E", "SE",
    "S", "SW", "W", "NW"
  };

  int index = ((track + 22) / 45) % 8;

  pfd.drawString(directions[index], 64, 120, 1);

  pfd.fillTriangle(
    60, 109,
    68, 109,
    64, 113,
    YELLOW
  );
}

// ==================================================
// KOMPLETNA KLATKA PFD
// ==================================================


// ==================================================
// OSTRZEZENIA PFD
// ==================================================

void drawPFDWarnings() {

  // W trybie DEMO nie pokazujemy bledow MSP
  if (DEMO_MODE) return;

  // Brak aktualnych danych IMU
  if (!mspAttitudeValid()) {

    pfd.fillRect(30, 14, 68, 89, TAPE);

    pfd.drawLine(31, 15, 96, 101, TFT_RED);
    pfd.drawLine(96, 15, 31, 101, TFT_RED);

    pfd.fillRect(31, 53, 66, 19, BLACK);

    pfd.setTextDatum(MC_DATUM);
    pfd.setTextColor(TFT_RED, BLACK);
    pfd.drawString("NO DATA", 64, 63, 1);
  }

  // GPS odpowiada tylko za predkosc i kierunek.
  if (!mspGPSValid()) {

    pfd.fillRect(1, 25, 29, 78, TAPE);
    pfd.drawLine(2, 26, 28, 101, TFT_RED);
    pfd.drawLine(28, 26, 2, 101, TFT_RED);


    // Status GPS oraz liczba satelitow sa rysowane przez drawTrack().
  }

  // Wysokosc pochodzi niezaleznie z estymatora INAV.
  // Nie chowamy jej, jesli GPS zgubil fix, ale barometr jest dostepny.
  if (!mspAltitudeValid()) {
    pfd.fillRect(98, 25, 30, 78, TAPE);
    pfd.drawLine(99, 26, 126, 101, TFT_RED);
    pfd.drawLine(126, 26, 99, 101, TFT_RED);
    pfd.fillRect(98, 55, 29, 18, BLACK);
    pfd.drawRect(98, 55, 29, 18, TFT_RED);
    pfd.setTextDatum(MC_DATUM);
    pfd.setTextColor(TFT_RED, BLACK);
    pfd.drawString("---", 112, 64, 2);
  }
}

// Pasek trybu lotu w wolnym miejscu na gorze PFD (miedzy GS i ALT).
void drawFlightMode() {
  CockpitFlightMode mode = DEMO_MODE
    ? CockpitFlightMode::Angle : mspCurrentFlightMode();

  uint16_t color = EIS_GREEN;
  switch (mode) {
    case CockpitFlightMode::Failsafe:
      color = TFT_RED;
      break;
    case CockpitFlightMode::Unknown:
    case CockpitFlightMode::Other:
      color = YELLOW;
      break;
    case CockpitFlightMode::Manual:
    case CockpitFlightMode::Acro:
      color = WHITE;
      break;
    default:
      break;
  }

  pfd.setTextDatum(MC_DATUM);
  pfd.setTextColor(color, BLACK);
  pfd.drawString(mspFlightModeText(mode), 64, 7, 1);
}

void drawPFD() {

  pfd.fillSprite(BLACK);

  drawHorizon();

  // Maskowanie gornej i dolnej czesci
  pfd.fillRect(0, 0, 128, 14, BLACK);
  pfd.fillRect(0, 108, 128, 20, BLACK);

  drawRollScale();
  drawAircraft();

  drawTape(3, speed, true);
  drawTape(101, altitude, false);

  pfd.setTextDatum(MC_DATUM);
  pfd.setTextColor(CYAN, BLACK);

  pfd.drawString("GS", 15, 7, 1);
  pfd.drawString("ALT m", 111, 7, 1);
  pfd.drawString("km/h", 15, 110, 1);
  pfd.drawString("REL", 112, 110, 1);

  drawFlightMode();
  drawTrack();

  // Ostrzezenia o braku danych
  drawPFDWarnings();

  // Wyslanie gotowej klatki na ekran
  // pfd.pushSprite(0, 0);
}

// ==================================================
// SYMULACJA LOTU
// ==================================================

void updateDemo() {

  float t = millis() / 1000.0f;

  roll = 30.0f * sinf(t * 0.45f);
  pitch = 10.0f * sinf(t * 0.28f);

  speed = 65 + 15 * sinf(t * 0.15f);
  altitude = 120 + 40 * sinf(t * 0.10f);

  track = (90 + (int)(t * 3)) % 360;
}

// ==================================================
// EKRANY POWITALNE (128 x 128)
// ==================================================

void drawStartupBase(TFT_eSprite& sprite, const char* title,
                     unsigned long elapsed) {
  constexpr uint16_t STARTUP_MUTED = 0x94B2;
  sprite.fillSprite(BLACK);
  sprite.setTextDatum(MC_DATUM);
  sprite.setTextColor(WHITE, BLACK);
  sprite.drawString("CESSNA 182", 64, 13, 2);

  sprite.setTextColor(WHITE, BLACK);
  sprite.drawString(title, 64, 75, 1);

  // To status odbioru danych, a nie potwierdzenie gotowosci do lotu.
  const char* status = DEMO_MODE ? "DEMO MODE" :
    (mspStatusValid() ? "FC DATA RECEIVED" : "WAITING FOR FC");
  sprite.setTextColor(DEMO_MODE || mspStatusValid() ? CYAN : STARTUP_MUTED,
                      BLACK);
  sprite.drawString(status, 64, 91, 1);

  // Pasek pokazuje uplyw czasu animacji, nie wynik autotestu.
  sprite.drawRect(13, 101, 102, 7, STARTUP_MUTED);
  unsigned long limited = elapsed < STARTUP_SCREEN_MS ?
                          elapsed : STARTUP_SCREEN_MS;
  int width = (int)(100UL * limited / STARTUP_SCREEN_MS);
  if (width > 0) sprite.fillRect(14, 102, width, 5, CYAN);

  sprite.setTextColor(STARTUP_MUTED, BLACK);
  sprite.drawString("COCKPIT v1.2", 64, 119, 1);
}

void drawStartup(unsigned long elapsed) {
  drawStartupBase(pfd, "FLIGHT DISPLAY", elapsed);

  // Stylizowany sztuczny horyzont - symbol, nie odczyt danych lotu.
  pfd.fillRect(30, 30, 68, 17, SKY);
  pfd.fillRect(30, 47, 68, 17, GROUND);
  pfd.drawRect(30, 30, 68, 34, CYAN);
  pfd.drawFastHLine(31, 47, 66, WHITE);
  pfd.drawFastHLine(54, 39, 20, WHITE);
  pfd.drawFastHLine(54, 55, 20, WHITE);
  pfd.drawFastHLine(40, 45, 16, YELLOW);
  pfd.drawFastHLine(72, 45, 16, YELLOW);
  pfd.drawLine(55, 45, 55, 50, YELLOW);
  pfd.drawLine(72, 45, 72, 50, YELLOW);
  pfd.fillCircle(64, 47, 2, YELLOW);

  drawStartupBase(eis, "ENGINE SYSTEM", elapsed);

  // Dwa uproszczone wskazniki silnikowe. Bez fikcyjnych danych liczbowych.
  for (int cx = 43; cx <= 85; cx += 42) {
    eisArc(cx, 49, 16, -115, 65, 2, EIS_GREEN);
    eisArc(cx, 49, 16, 66, 94, 2, EIS_YELLOW);
    eisArc(cx, 49, 16, 95, 115, 2, EIS_RED);
    eis.drawLine(cx, 49, cx + 7, 39, WHITE);
    eis.fillCircle(cx, 49, 2, WHITE);
    eis.drawFastHLine(cx - 8, 63, 17, CYAN);
  }
}

// Nie zaslaniamy przyrzadow po restarcie ESP w uzbrojonym modelu.
// Niezaleznie od telemetrii animacja konczy sie po dwoch sekundach.
bool showStartupScreen(unsigned long now) {
  if (!startupActive) return false;
  if (now - startupStarted >= STARTUP_SCREEN_MS ||
      (!DEMO_MODE && mspStatusValid() &&
       ((flight.armingFlags & INAV_ARMED) ||
        getRCLinkState() == RC_LINK_FAILSAFE))) {
    startupActive = false;
    return false;
  }
  return true;
}

// ==================================================
// SETUP
// ==================================================

// ==================================================
// INICJALIZACJA KOMUNIKACJI MSP
// ==================================================

void setupMSPCommunication() {

  if (DEMO_MODE) {

    Serial.println("MODE: DEMO");
    Serial.println("MSP: DISABLED");

    return;
  }

  if (!HARDWARE_CONFIGURED ||
      PIN_MSP_RX < 0 ||
      PIN_MSP_TX < 0 ||
      PIN_MSP_RX == PIN_MSP_TX) {

    Serial.println("ERROR: MSP CONFIGURATION");

    return;
  }

  initMSP(
    PIN_MSP_RX,
    PIN_MSP_TX,
    MSP_BAUD
  );

  Serial.println("COCKPIT v1.2");
  Serial.println("MODE: LIVE");
  Serial.println("MSP: UART INITIALIZED");
}


void initDisplayPins() {
  digitalWrite(PIN_PFD_CS, HIGH);
  digitalWrite(PIN_EIS_CS, HIGH);

  pinMode(PIN_PFD_CS, OUTPUT);
  pinMode(PIN_EIS_CS, OUTPUT);
}


void setup() {

  Serial.begin(115200);

  // Kontrola konfiguracji sprzetowej
if (!HARDWARE_CONFIGURED) {

  while (true) {

    Serial.println(
      "ERROR: HARDWARE NOT CONFIGURED"
    );

    delay(2000);
  }
}

 
initDisplayPins();

// Wybierz oba wyswietlacze
digitalWrite(PIN_PFD_CS, LOW);
digitalWrite(PIN_EIS_CS, LOW);

// Wspolna inicjalizacja
tft.init();
tft.setRotation(1);

// Zwolnij oba wyswietlacze
digitalWrite(PIN_PFD_CS, HIGH);
digitalWrite(PIN_EIS_CS, HIGH);


  pfd.setColorDepth(16);

  if (pfd.createSprite(W, H) == nullptr) {

    Serial.println("PFD: BLAD ALOKACJI PAMIECI");

    while (true) {
      delay(1000);
    }
  }

  Serial.println("CESSNA 182 - PFD READY");
  if (!initEIS()) {
  while (true) {
    delay(1000);
  }
}

// Uruchomienie komunikacji MSP przed animacja.
setupMSPCommunication();

startupStarted = millis();
lastFrame = startupStarted;
startupActive = STARTUP_SCREEN_ENABLED;
if (startupActive) {
  drawStartup(0);
  pushDisplays();
}

}

// ==================================================
// LOOP
// ==================================================


void printMSPDiagnostics() {

  static unsigned long lastPrint = 0;

  unsigned long now = millis();

  if (now - lastPrint < 1000) return;

  lastPrint = now;

  Serial.println();
  Serial.println("===== MSP DIAGNOSTICS =====");

  // Dane sztucznego horyzontu
  if (mspAttitudeValid()) {

    Serial.println("IMU: OK");
    Serial.printf("ROLL: %.1f deg\n", flight.roll);
    Serial.printf("PITCH: %.1f deg\n", flight.pitch);

  } else {

    Serial.println("IMU: NO DATA");
  }

  // Dane GPS
  if (mspGPSValid()) {

    Serial.println(mspGPSFix3DValid() ? "GPS: 3D FIX" : "GPS: 2D FIX");

    Serial.printf("SATELLITES: %u\n",
                  flight.satellites);

    Serial.printf("GS: %.1f km/h\n",
                  flight.gpsSpeed);

    Serial.printf("GPS ALT MSL: %.1f m\n",
                  flight.gpsAltitude);

    if (mspGPSFix3DValid() && flight.gpsSpeed > GPS_TRACK_MIN_SPEED) {

      Serial.printf("TRK: %.1f deg\n",
                    flight.gpsTrack);

    } else {

      Serial.println("TRK: ---");
    }

  } else if (mspGPSDataFresh()) {

    Serial.println("GPS: NO FIX");
    Serial.printf("SATELLITES: %u\n", (unsigned int)flight.satellites);
  } else {

    Serial.println("GPS: NO DATA");
  }

  // Wysokosc z estymatora INAV, wzgledem jego punktu zerowego.
  if (mspAltitudeValid()) {
    Serial.printf("ALT REL: %.2f m\n", flight.relativeAltitude);
  } else {
    Serial.println("ALT REL: NO DATA");
  }

  // Napiecie i stan akumulatora (MSP2_INAV_ANALOG).
  if (mspBatteryDataFresh()) {
    Serial.printf("BATTERY RAW: %.2f V, CELLS: %u, STATE: %u\n",
                  flight.batteryVoltage,
                  (unsigned)flight.batteryCellCount,
                  (unsigned)flight.batteryState);
  }
  if (mspBatteryValid()) {
    Serial.printf("BATTERY: %.2f V, CELL AVG: %.2f V\n",
                  flight.batteryVoltage,
                  flight.batteryVoltage / BATTERY_CELLS);
    Serial.printf("LOW BATTERY: %s\n", eisLowBatteryAlert ? "ON" : "OFF");
  } else {
    Serial.printf("BATTERY: %s\n", mspBatteryWarningText());
  }

  // Osobny stan lacza radiowego i aktualnosc ramek kanalow.
  Serial.printf("RC LINK: %s\n", rcLinkStateText(getRCLinkState()));
  if (mspStatusValid()) {
    Serial.printf("INAV STATUS FLAGS: 0x%08lX\n", (unsigned long)flight.armingFlags);
    Serial.printf("FAILSAFE MODE: %s\n",
                  flight.failsafeModeKnown ?
                    (flight.failsafeModeActive ? "ON" : "OFF") : "UNKNOWN");
  } else {
    Serial.println("INAV STATUS: NO DATA");
  }

  Serial.printf("FLIGHT MODE: %s\n", mspFlightModeText(mspCurrentFlightMode()));
  if (mspFlightModesValid()) {
    Serial.printf("ACTIVE BOX IDS:");
    for (uint16_t i = 0; i < flight.boxCount; i++) {
      if (mspModeActiveAt(i)) {
        Serial.printf(" %u", (unsigned int)flight.boxIds[i]);
      }
    }
    Serial.println();
  }

  // Dane kanalow RC
  if (mspRCValid()) {

    Serial.println("RC CHANNEL DATA: OK");

    Serial.printf("CHANNELS: %u\n",
                  flight.channelCount);

    float throttle = getThrottlePercent();

    if (throttle >= 0.0f) {

      Serial.printf("THROTTLE: %.1f %%\n",
                    throttle);

    } else {

      Serial.println("THROTTLE: NO DATA");
    }


  } else {

    Serial.println("RC CHANNEL DATA: NO DATA");
  }

  Serial.println("===========================");
}

// ==================================================
// PRZESYLANIE OBRAZU NA WYSWIETLACZE
// ==================================================


void pushDisplays() {
  // Wyswietlacz PFD
  digitalWrite(PIN_EIS_CS, HIGH);
  digitalWrite(PIN_PFD_CS, LOW);

  pfd.pushSprite(0, 0);

  digitalWrite(PIN_PFD_CS, HIGH);

  // Obrot gotowej klatki EIS o 180 stopni (16-bit RGB565).
  // Nastepna klatka jest rysowana od nowa przez drawEIS().
  uint16_t* pixels = static_cast<uint16_t*>(eis.getPointer());
  constexpr size_t pixelCount = DISPLAY_WIDTH * DISPLAY_HEIGHT;
  for (size_t i = 0; i < pixelCount / 2; ++i) {
    const size_t j = pixelCount - 1 - i;
    const uint16_t tmp = pixels[i];
    pixels[i] = pixels[j];
    pixels[j] = tmp;
  }

  // Wyswietlacz EIS
  digitalWrite(PIN_EIS_CS, LOW);

  eis.pushSprite(0, 0);

  digitalWrite(PIN_EIS_CS, HIGH);
}


// ==================================================
// POMIAR WYDAJNOSCI - FPS
// ==================================================

void updateFPS() {

  static uint32_t frameCount = 0;
  static unsigned long lastReport = millis();

  frameCount++;

  unsigned long now = millis();
  unsigned long elapsed = now - lastReport;

  if (elapsed >= 2000) {

    float fps = frameCount * 1000.0f / elapsed;

    Serial.printf("DISPLAY FPS: %.1f\n", fps);

    frameCount = 0;
    lastReport = now;
  }
}

void loop() {

  // Obsluga komunikacji MSP w trybie LIVE
if (!DEMO_MODE &&
    HARDWARE_CONFIGURED &&
    PIN_MSP_RX >= 0 &&
    PIN_MSP_TX >= 0 &&
    PIN_MSP_RX != PIN_MSP_TX) {

  mspUpdate();
  printMSPDiagnostics();
}

  unsigned long now = millis();

  if (now - lastFrame >= FRAME_MS) {

    float dt = (now - lastFrame) / 1000.0f;
    lastFrame = now;

    float t = now / 1000.0f;

    if (DEMO_MODE) {

      // ==============================
      // TRYB DEMONSTRACYJNY
      // ==============================

      updateDemo();

      float demoThrottle =
        50.0f + 50.0f * sinf(t * 0.25f);

      float demoBattery =
        16.8f - fmodf(t, 180.0f) * 0.018f;

      updateEIS(
        demoThrottle,
        demoBattery,
        dt
      );

    } else {

      // ==============================
      // TRYB RZECZYWISTY
      // ==============================

      if (mspAttitudeValid()) {

        roll = flight.roll;
        pitch = -flight.pitch;
      }

      if (mspGPSValid()) {

        speed = roundf(flight.gpsSpeed);

        track =
          ((int)roundf(flight.gpsTrack) % 360
          + 360) % 360;
      }

      if (mspAltitudeValid()) {
        altitude = roundf(flight.relativeAltitude);
      }

      // Niezalezna aktualizacja EIS
float throttle = getThrottlePercent();

updateEIS(
  throttle,
  flight.batteryVoltage,
  dt,
  throttle >= 0.0f,
  mspBatteryValid()
);
    }
    
// Generowanie grafiki. Aktualizacja rzeczywistych danych powyzej
// dziala takze w trakcie ekranu powitalnego.
if (showStartupScreen(now)) {
  drawStartup(now - startupStarted);
} else {
  drawPFD();
  drawEIS();

if (!DEMO_MODE) {
  RcLinkState link = getRCLinkState();
  const char* rcWarning = nullptr;
  if (link == RC_LINK_LOST) rcWarning = "RC LINK LOST";
  else if (link == RC_LINK_FAILSAFE) rcWarning = "FAILSAFE";
  else if (link == RC_LINK_UNKNOWN) rcWarning = "NO RC STATUS";
  else if (getThrottlePercent() < 0.0f) rcWarning = "NO RC DATA";

  drawEISWarnings(rcWarning, mspBatteryWarningText());
}
}

// Przesylanie gotowych obrazow
pushDisplays();
if (FPS_DEBUG) {
  updateFPS();
}
  }
}


