
#ifndef CESSNA_MSP_H
#define CESSNA_MSP_H

#include <Arduino.h>

// ==================================================
// CESSNA 182 - G1000 COCKPIT
// MSP COMMUNICATION v0.6 (MSP V1 + V2, BATTERY INFO)
// ==================================================

// Identyfikatory komunikatow MSP
const uint8_t CMD_MSP_RC       = 105;
const uint8_t CMD_MSP_RAW_GPS  = 106;
const uint8_t CMD_MSP_ATTITUDE = 108;
const uint8_t CMD_MSP_ALTITUDE = 109;
const uint8_t CMD_MSP_BOXIDS   = 119;
const uint16_t CMD_MSP2_INAV_STATUS = 0x2000;
const uint16_t CMD_MSP2_INAV_ANALOG = 0x2002;
constexpr uint8_t BATTERY_CELLS = 4;
constexpr uint8_t INAV_BATTERY_NOT_PRESENT = 3;

// INAV runtime_config.h: armingFlags; ID 27: FAILSAFE (MSP_BOXIDS).
constexpr uint32_t INAV_ARMED = 1UL << 2;
constexpr uint32_t INAV_RC_LINK_DISABLED = 1UL << 18;
constexpr uint8_t INAV_FAILSAFE_BOX_ID = 27;

// Stale identyfikatory MSP_BOXIDS (nie pozycje bitow w masce!).
constexpr uint8_t INAV_MODE_ANGLE = 1;
constexpr uint8_t INAV_MODE_HORIZON = 2;
constexpr uint8_t INAV_MODE_ALT_HOLD = 3;
constexpr uint8_t INAV_MODE_HEADING_HOLD = 5;
constexpr uint8_t INAV_MODE_RTH = 10;
constexpr uint8_t INAV_MODE_POS_HOLD = 11;
constexpr uint8_t INAV_MODE_MANUAL = 12;
constexpr uint8_t INAV_MODE_WP = 28;
constexpr uint8_t INAV_MODE_GCS_NAV = 31;
constexpr uint8_t INAV_MODE_LAUNCH = 36;
constexpr uint8_t INAV_MODE_COURSE_HOLD = 45;
constexpr uint8_t INAV_MODE_CRUISE = 53;
constexpr uint8_t INAV_MODE_AUTO_LEVEL = 54;
constexpr uint8_t INAV_MODE_SOARING = 56;
constexpr uint16_t MSP_MAX_BOX_IDS = 255;

enum class CockpitFlightMode {
  Unknown, Other, Failsafe, Rth, Waypoint, Gcs, Launch, Loiter,
  Cruise, Course, AltHold, Manual, Horizon, Angle, AutoLevel,
  HeadingHold, Soaring, Acro
};

// Maska czujnikow w MSP2_INAV_STATUS (packSensorStatus).
constexpr uint16_t INAV_SENSOR_BARO = 1U << 1;
constexpr uint16_t INAV_SENSOR_GPS = 1U << 3;
constexpr uint16_t INAV_SENSOR_HW_FAILURE = 1U << 15;
constexpr uint32_t INAV_SENSORS_CALIBRATING = 1UL << 9;
constexpr uint8_t INAV_GPS_FIX_2D = 1;
constexpr uint8_t INAV_GPS_FIX_3D = 2;

enum RcLinkState {
  RC_LINK_UNKNOWN,
  RC_LINK_OK,
  RC_LINK_LOST,
  RC_LINK_FAILSAFE
};

// ==================================================
// STRUKTURA DANYCH LOTU
// ==================================================

struct FlightData {

  float roll = 0.0f;
  float pitch = 0.0f;

  float gpsSpeed = 0.0f;
  float gpsAltitude = 0.0f;
  float gpsTrack = 0.0f;

  bool gpsFix = false;
  uint8_t gpsFixType = 0;

  // Wysokosc wzgledna z estymatora INAV, nie surowe GPS MSL.
  float relativeAltitude = 0.0f;
  bool altitudeReceived = false;
  unsigned long lastAltitude = 0;
  uint8_t satellites = 0;

  float batteryVoltage = 0.0f;
  uint8_t batteryCellCount = 0;
  uint8_t batteryState = INAV_BATTERY_NOT_PRESENT;
  bool batteryPackConfirmed = false;

  uint16_t channels[32] = {0};
  uint8_t channelCount = 0;

  bool attitudeReceived = false;
  bool gpsReceived = false;
  bool batteryReceived = false;
  bool rcReceived = false;

  unsigned long lastAttitude = 0;
  unsigned long lastGPS = 0;
  unsigned long lastBattery = 0;
  unsigned long lastRC = 0;

  uint32_t armingFlags = 0;
  uint16_t sensorStatus = 0;
  bool statusReceived = false;
  unsigned long lastStatus = 0;

  // Indeks w masce trybow zalezy od listy MSP_BOXIDS, nie od ID trybu.
  int16_t failsafeBoxIndex = -1;
  bool boxIdsReceived = false;
  unsigned long lastBoxIds = 0;
  bool failsafeModeKnown = false;
  bool failsafeModeActive = false;

  uint16_t boxCount = 0;
  uint8_t boxIds[MSP_MAX_BOX_IDS] = {0};
  uint8_t boxModeMask[(MSP_MAX_BOX_IDS + 7) / 8] = {0};
  bool flightModeMaskKnown = false;
};

FlightData flight;

// Port komunikacyjny
HardwareSerial mspSerial(1);

// ==================================================
// ODCZYT DANYCH LITTLE ENDIAN
// ==================================================

uint16_t mspReadU16(const uint8_t* data) {

  return (uint16_t)data[0] |
         ((uint16_t)data[1] << 8);
}

int16_t mspReadI16(const uint8_t* data) {

  return (int16_t)mspReadU16(data);
}

int32_t mspReadI32(const uint8_t* data) {
  uint32_t raw = (uint32_t)mspReadU16(data) |
                 ((uint32_t)mspReadU16(data + 2) << 16);
  return (int32_t)raw;
}

// ==================================================
// INICJALIZACJA UART
// ==================================================

void initMSP(int rxPin, int txPin,
             uint32_t baudRate = 115200) {

  mspSerial.begin(
    baudRate,
    SERIAL_8N1,
    rxPin,
    txPin
  );

  Serial.println("MSP UART READY");
}

// ==================================================
// WYSLANIE ZAPYTANIA MSP V1
// ==================================================

void mspRequest(uint8_t command) {

  uint8_t packet[6] = {
    '$',
    'M',
    '<',
    0,
    command,
    command
  };

  mspSerial.write(packet, sizeof(packet));
}

// MSP V2 native: CRC8 DVB-S2 (poly 0xD5), od flags do konca payloadu.
uint8_t mspCRC8(uint8_t crc, uint8_t value) {
  crc ^= value;
  for (uint8_t bit = 0; bit < 8; bit++) {
    crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5)
                       : (uint8_t)(crc << 1);
  }
  return crc;
}

void mspRequestV2(uint16_t command) {
  uint8_t packet[9] = {
    '$', 'X', '<', 0,
    (uint8_t)command, (uint8_t)(command >> 8),
    0, 0, 0
  };
  for (uint8_t i = 3; i < 8; i++) {
    packet[8] = mspCRC8(packet[8], packet[i]);
  }
  mspSerial.write(packet, sizeof(packet));
}

// ==================================================
// DEKODOWANIE ODEBRANYCH DANYCH
// ==================================================

void mspDecode(uint16_t command,
               const uint8_t* data,
               uint16_t length) {

  unsigned long now = millis();

  switch (command) {

    case CMD_MSP_BOXIDS:
      if (length > 0 && length <= MSP_MAX_BOX_IDS) {
        bool mapChanged = !flight.boxIdsReceived || length != flight.boxCount;
        int16_t index = -1;
        for (uint16_t i = 0; i < length; i++) {
          if (flight.boxIds[i] != data[i]) mapChanged = true;
          flight.boxIds[i] = data[i];
          if (data[i] == INAV_FAILSAFE_BOX_ID) index = (int16_t)i;
        }
        if (mapChanged || index != flight.failsafeBoxIndex) {
          flight.failsafeModeKnown = false;
          flight.flightModeMaskKnown = false;
        }
        flight.boxCount = length;
        flight.failsafeBoxIndex = index;
        flight.boxIdsReceived = true;
        flight.lastBoxIds = now;
      }
      break;

    case CMD_MSP2_INAV_STATUS:
      // cycleTime, i2cErrorCount, sensors, load (4 x U16),
      // profile (U8), armingFlags (U32 LE), nastepnie maska trybow.
      if (length >= 13) {
        flight.sensorStatus = mspReadU16(data + 4);
        flight.armingFlags = (uint32_t)mspReadU16(data + 9) |
                            ((uint32_t)mspReadU16(data + 11) << 16);
        flight.statusReceived = true;
        flight.lastStatus = now;
        flight.failsafeModeKnown = false;
        flight.failsafeModeActive = false;
        flight.flightModeMaskKnown = false;

        // Bity w MSP2_INAV_STATUS od offsetu 13 w kolejnosci MSP_BOXIDS.
        // Akceptujemy mape tylko, gdy odpowiedz obejmuje wszystkie jej bity.
        if (flight.boxIdsReceived &&
            now - flight.lastBoxIds < 7000 &&
            flight.boxCount > 0) {
          uint16_t maskBytes = (flight.boxCount + 7) / 8;
          if (length >= 13 + maskBytes) {
            for (uint16_t i = 0; i < maskBytes; i++) {
              flight.boxModeMask[i] = data[13 + i];
            }
            flight.flightModeMaskKnown = true;
          }
        }

        if (flight.boxIdsReceived &&
            now - flight.lastBoxIds < 7000 &&
            flight.failsafeBoxIndex >= 0) {
          uint16_t offset = 13 + flight.failsafeBoxIndex / 8;
          if (offset < length) {
            flight.failsafeModeActive =
              (data[offset] & (1U << (flight.failsafeBoxIndex % 8))) != 0;
            flight.failsafeModeKnown = true;
          }
        }
      }
      break;

    // Przechylenie i pochylenie
    case CMD_MSP_ATTITUDE:

      if (length >= 6) {

        flight.roll =
          mspReadI16(data) / 10.0f;

        flight.pitch =
          mspReadI16(data + 2) / 10.0f;

        flight.lastAttitude = now;
        flight.attitudeReceived = true;
      }

      break;

    // Wysokosc wzgledna wyznaczana przez INAV.
    // MSP_ALTITUDE: I32 estAlt (cm), I16 vario (cm/s),
    // dalsze pola zaleza od wersji FC.
    case CMD_MSP_ALTITUDE:
      if (length >= 6) {
        flight.relativeAltitude = mspReadI32(data) / 100.0f;
        flight.altitudeReceived = true;
        flight.lastAltitude = now;
      }
      break;

    // Dane GPS
    case CMD_MSP_RAW_GPS:

      if (length >= 16) {

        flight.gpsFixType = data[0];
        flight.gpsFix = data[0] != 0;
        flight.satellites = data[1];

        flight.gpsAltitude =
          mspReadI16(data + 10);

        // cm/s na km/h
        flight.gpsSpeed =
          mspReadU16(data + 12) * 0.036f;

        flight.gpsTrack =
          mspReadU16(data + 14) / 10.0f;

        flight.lastGPS = now;
        flight.gpsReceived = true;
      }

      break;

    // MSP2_INAV_ANALOG: flagi baterii, U16 napiecia w 0.01 V.
    // Pelna odpowiedz INAV ma co najmniej 24 bajty.
    case CMD_MSP2_INAV_ANALOG:
      if (length >= 24) {
        if (!flight.batteryReceived || now - flight.lastBattery >= 2000) {
          flight.batteryPackConfirmed = false;
        }
        flight.batteryState = (data[0] >> 2) & 0x03;
        flight.batteryCellCount = data[0] >> 4;
        flight.batteryVoltage = mspReadU16(data + 1) / 100.0f;
        flight.lastBattery = now;
        flight.batteryReceived = true;

        // Przy zasilaniu USB odczyt ADC moze byc pozorny.
        // Poczatkowo wymagamy rozpoznanego 4S z wiarygodnym napieciem.
        // Po potwierdzeniu nie ukrywamy spadku napiecia ponizej 12 V.
        if (flight.batteryState == INAV_BATTERY_NOT_PRESENT ||
            flight.batteryCellCount != BATTERY_CELLS ||
            flight.batteryVoltage <= 0.0f ||
            flight.batteryVoltage > 18.0f) {
          flight.batteryPackConfirmed = false;
        } else if (flight.batteryVoltage >= 12.0f) {
          flight.batteryPackConfirmed = true;
        }
      }
      break;

    // Kanaly odbiornika RC
    case CMD_MSP_RC:

      if (length >= 2 && length % 2 == 0) {

        flight.channelCount =
          min((int)(length / 2), 32);

        for (int i = 0;
             i < flight.channelCount; i++) {

          flight.channels[i] =
            mspReadU16(data + i * 2);
        }

        flight.lastRC = now;
        flight.rcReceived = true;
      }

      break;
  }
}

// ==================================================
// ODBIOR PAKIETOW MSP V1 I V2
// ==================================================

void mspReceive() {
  // Wspolny parser MSP V1 i natywnego V2 (tylko odpowiedzi).
  enum ParseState {
    WAIT_DOLLAR, WAIT_PROTOCOL, WAIT_DIRECTION,
    V1_LENGTH, V1_COMMAND,
    V2_FLAGS, V2_COMMAND_LOW, V2_COMMAND_HIGH,
    V2_LENGTH_LOW, V2_LENGTH_HIGH,
    READ_PAYLOAD, READ_CHECKSUM
  };
  static ParseState state = WAIT_DOLLAR;
  static bool v2 = false;
  static bool success = false;
  static uint16_t length = 0;
  static uint16_t command = 0;
  static uint8_t checksum = 0;
  static uint8_t payload[255];
  static uint16_t index = 0;
  static unsigned long lastByte = 0;

  while (mspSerial.available()) {
    unsigned long now = millis();
    if (now - lastByte > 100) state = WAIT_DOLLAR;
    lastByte = now;
    uint8_t b = mspSerial.read();

    switch (state) {
      case WAIT_DOLLAR:
        if (b == '$') state = WAIT_PROTOCOL;
        break;
      case WAIT_PROTOCOL:
        if (b == 'M' || b == 'X') {
          v2 = b == 'X';
          state = WAIT_DIRECTION;
        } else if (b != '$') {
          state = WAIT_DOLLAR;
        }
        break;
      case WAIT_DIRECTION:
        if (b == '>' || b == '!') {
          success = b == '>';
          checksum = 0;
          index = 0;
          length = 0;
          state = v2 ? V2_FLAGS : V1_LENGTH;
        } else {
          state = (b == '$') ? WAIT_PROTOCOL : WAIT_DOLLAR;
        }
        break;
      case V1_LENGTH:
        length = b;
        checksum = b;
        state = V1_COMMAND;
        break;
      case V1_COMMAND:
        command = b;
        checksum ^= b;
        state = length ? READ_PAYLOAD : READ_CHECKSUM;
        break;
      case V2_FLAGS:
        checksum = mspCRC8(0, b);
        state = V2_COMMAND_LOW;
        break;
      case V2_COMMAND_LOW:
        command = b;
        checksum = mspCRC8(checksum, b);
        state = V2_COMMAND_HIGH;
        break;
      case V2_COMMAND_HIGH:
        command |= (uint16_t)b << 8;
        checksum = mspCRC8(checksum, b);
        state = V2_LENGTH_LOW;
        break;
      case V2_LENGTH_LOW:
        length = b;
        checksum = mspCRC8(checksum, b);
        state = V2_LENGTH_HIGH;
        break;
      case V2_LENGTH_HIGH:
        length |= (uint16_t)b << 8;
        checksum = mspCRC8(checksum, b);
        state = length > sizeof(payload) ? WAIT_DOLLAR :
                length ? READ_PAYLOAD : READ_CHECKSUM;
        break;
      case READ_PAYLOAD:
        payload[index++] = b;
        checksum = v2 ? mspCRC8(checksum, b) : (uint8_t)(checksum ^ b);
        if (index >= length) state = READ_CHECKSUM;
        break;
      case READ_CHECKSUM:
        if (success && checksum == b) {
          // Akceptujemy tylko znane natywne odpowiedzi V2 i ramki V1.
          if ((v2 && (command == CMD_MSP2_INAV_STATUS ||
                      command == CMD_MSP2_INAV_ANALOG)) || !v2) {
            mspDecode(command, payload, length);
          }
        }
        state = WAIT_DOLLAR;
        break;
    }
  }
}

// ==================================================
// CYKLICZNE ZAPYTANIA DO INAV
// ==================================================

void mspUpdate() {

  static unsigned long attitudeTimer = 0;
  static unsigned long gpsTimer = 0;
  static unsigned long altitudeTimer = 0;
  static unsigned long batteryTimer = 0;
  static unsigned long rcTimer = 0;
  static unsigned long statusTimer = 0;
  static unsigned long boxIdsTimer = 0;
  static bool boxIdsRequested = false;

  unsigned long now = millis();

  mspReceive();

  // Horyzont: 25 Hz
  if (now - attitudeTimer >= 40) {

    attitudeTimer = now;
    mspRequest(CMD_MSP_ATTITUDE);
  }

  // Kanaly RC: 20 Hz
  if (now - rcTimer >= 50) {

    rcTimer = now;
    mspRequest(CMD_MSP_RC);
  }

  // Status INAV: 5 Hz. Zapytanie tylko do odczytu.
  if (now - statusTimer >= 200) {
    statusTimer = now;
    mspRequestV2(CMD_MSP2_INAV_STATUS);
  }

  // Mapa bitow trybow: przy starcie i okresowo (np. po restarcie FC).
  if (!boxIdsRequested ||
      now - boxIdsTimer >= (flight.boxIdsReceived ? 5000UL : 1000UL)) {
    boxIdsRequested = true;
    boxIdsTimer = now;
    mspRequest(CMD_MSP_BOXIDS);
  }

  // Wysokosc wzgledna: 10 Hz (tylko odczyt, jak w OSD).
  if (now - altitudeTimer >= 100) {
    altitudeTimer = now;
    mspRequest(CMD_MSP_ALTITUDE);
  }

  // GPS: 5 Hz
  if (now - gpsTimer >= 200) {

    gpsTimer = now;
    mspRequest(CMD_MSP_RAW_GPS);
  }

  // Napiecie: 2 Hz
  if (now - batteryTimer >= 500) {

    batteryTimer = now;
    mspRequestV2(CMD_MSP2_INAV_ANALOG);
  }
}

// ==================================================
// KONTROLA AKTUALNOSCI DANYCH
// ==================================================

bool mspAttitudeValid() {

  return flight.attitudeReceived &&
         millis() - flight.lastAttitude < 500 &&
         flight.roll >= -180.0f &&
         flight.roll <= 180.0f &&
         flight.pitch >= -90.0f &&
         flight.pitch <= 90.0f;
}

// Rozrozniamy brak ramek MSP od aktualnych ramek z GPS bez fixa.
bool mspGPSDataFresh() {
  return flight.gpsReceived &&
         millis() - flight.lastGPS < 1500;
}

bool mspGPSValid() {
  return mspGPSDataFresh() && flight.gpsFix;
}

bool mspGPSFix3DValid() {
  return mspGPSDataFresh() &&
         flight.gpsFixType == INAV_GPS_FIX_3D;
}

bool mspBatteryDataFresh() {
  return flight.batteryReceived && millis() - flight.lastBattery < 2000;
}

bool mspBatteryValid() {
  return mspBatteryDataFresh() &&
         flight.batteryPackConfirmed &&
         flight.batteryState != INAV_BATTERY_NOT_PRESENT &&
         flight.batteryCellCount == BATTERY_CELLS &&
         flight.batteryVoltage > 0.0f &&
         flight.batteryVoltage <= 18.0f;
}

// Nie wskazujemy napiecia na cele przy braku wiarygodnego pakietu 4S.
const char* mspBatteryWarningText() {
  if (!mspBatteryDataFresh()) return "NO BAT DATA";
  if (flight.batteryState == INAV_BATTERY_NOT_PRESENT) return "NO BATTERY";
  if (!mspBatteryValid()) return "CHECK BAT 4S";
  return nullptr;
}

bool mspRCValid() {

  return flight.rcReceived &&
         millis() - flight.lastRC < 500;
}

bool mspStatusValid() {
  return flight.statusReceived && millis() - flight.lastStatus < 1000;
}

// MSP_ALTITUDE nie zawiera osobnej flagi poprawnosci estymaty.
// Wymagamy swiezej ramki i statusu FC, zdrowych czujnikow oraz
// barometru lub swiezego GPS 3D. To kontrola danych, nie gwarancja
// dokladnosci estymatora. Zerowanie pozostaje po stronie INAV.
bool mspAltitudeValid() {
  if (!flight.altitudeReceived ||
      millis() - flight.lastAltitude >= 500 ||
      !mspStatusValid() ||
      (flight.sensorStatus & INAV_SENSOR_HW_FAILURE) ||
      (flight.armingFlags & INAV_SENSORS_CALIBRATING)) {
    return false;
  }

  bool baroPresent = (flight.sensorStatus & INAV_SENSOR_BARO) != 0;
  bool gps3D = (flight.sensorStatus & INAV_SENSOR_GPS) &&
               mspGPSFix3DValid();

  // Zakres wyswietlany na 29-pikselowym polu PFD.
  return (baroPresent || gps3D) &&
         flight.relativeAltitude >= -999.0f &&
         flight.relativeAltitude <= 9999.0f;
}

// Jeden status i jedna mapa trybow sa wspoldzielone z diagnostyka RC.
// Nie wnioskujemy trybu na podstawie polozenia przelacznika aparatury.
bool mspFlightModesValid() {
  return mspStatusValid() && flight.boxIdsReceived &&
         millis() - flight.lastBoxIds < 7000 &&
         flight.flightModeMaskKnown;
}

bool mspModeActiveAt(uint16_t index) {
  return index < flight.boxCount &&
    (flight.boxModeMask[index / 8] & (1U << (index % 8))) != 0;
}

bool mspModeActive(uint8_t permanentId) {
  if (!mspFlightModesValid()) return false;
  for (uint16_t i = 0; i < flight.boxCount; i++) {
    if (flight.boxIds[i] == permanentId) return mspModeActiveAt(i);
  }
  return false;
}

bool mspModeAvailable(uint8_t permanentId) {
  for (uint16_t i = 0; i < flight.boxCount; i++) {
    if (flight.boxIds[i] == permanentId) return true;
  }
  return false;
}

// Znane funkcje pomocnicze, ktore nie sa podstawowym trybem lotu.
// Nieznane aktywne ID nie jest automatycznie uznawane za ACRO.
bool mspIsAuxiliaryBox(uint8_t id) {
  switch (id) {
    case 0:  // ARM
    case 7:  // HEADADJ
    case 8:  // CAMSTAB
    case 13: // BEEPER
    case 15: // LEDS OFF
    case 16: // LIGHTS
    case 19: // OSD OFF
    case 20: // TELEMETRY
    case 21: // AUTOTUNE
    case 26: // BLACKBOX
    case 29: // AIR MODE
    case 30: // HOME RESET
    case 34: // FLAPERON
    case 35: // TURN ASSIST
    case 37: // SERVO AUTOTRIM
    case 39: case 40: case 41: // CAMERA
    case 42: case 43: case 44: // OSD ALT
    case 47: case 48: // USER
    case 49: // LOITER CHANGE
    case 51: // PREARM
    case 55: // WP PLANNER
      return true;
    default:
      return false;
  }
}

CockpitFlightMode mspCurrentFlightMode() {
  if (!mspFlightModesValid()) return CockpitFlightMode::Unknown;

  // Wyswietlamy dominujacy tryb: stan alarmowy i nawigacja
  // przed podstawowymi trybami stabilizacji.
  if (mspModeActive(INAV_FAILSAFE_BOX_ID)) return CockpitFlightMode::Failsafe;
  if (mspModeActive(INAV_MODE_RTH)) return CockpitFlightMode::Rth;
  if (mspModeActive(INAV_MODE_WP)) return CockpitFlightMode::Waypoint;
  if (mspModeActive(INAV_MODE_GCS_NAV)) return CockpitFlightMode::Gcs;
  if (mspModeActive(INAV_MODE_LAUNCH)) return CockpitFlightMode::Launch;
  if (mspModeActive(INAV_MODE_POS_HOLD)) return CockpitFlightMode::Loiter;
  if (mspModeActive(INAV_MODE_CRUISE) ||
      (mspModeActive(INAV_MODE_COURSE_HOLD) && mspModeActive(INAV_MODE_ALT_HOLD))) {
    return CockpitFlightMode::Cruise;
  }
  if (mspModeActive(INAV_MODE_COURSE_HOLD)) return CockpitFlightMode::Course;
  if (mspModeActive(INAV_MODE_ALT_HOLD)) return CockpitFlightMode::AltHold;
  if (mspModeActive(INAV_MODE_MANUAL)) return CockpitFlightMode::Manual;
  if (mspModeActive(INAV_MODE_SOARING)) return CockpitFlightMode::Soaring;
  if (mspModeActive(INAV_MODE_AUTO_LEVEL)) return CockpitFlightMode::AutoLevel;
  if (mspModeActive(INAV_MODE_HORIZON)) return CockpitFlightMode::Horizon;
  if (mspModeActive(INAV_MODE_ANGLE)) return CockpitFlightMode::Angle;
  if (mspModeActive(INAV_MODE_HEADING_HOLD)) return CockpitFlightMode::HeadingHold;

  for (uint16_t i = 0; i < flight.boxCount; i++) {
    if (mspModeActiveAt(i) && !mspIsAuxiliaryBox(flight.boxIds[i])) {
      return CockpitFlightMode::Other;
    }
  }

  // ACRO w INAV jest trybem domyslnym, bez osobnego BOX.
  if (mspModeAvailable(INAV_MODE_ANGLE) || mspModeAvailable(INAV_MODE_MANUAL)) {
    return CockpitFlightMode::Acro;
  }

  return CockpitFlightMode::Unknown;
}

const char* mspFlightModeText(CockpitFlightMode mode) {
  switch (mode) {
    case CockpitFlightMode::Failsafe: return "FAILSAFE";
    case CockpitFlightMode::Rth: return "RTH";
    case CockpitFlightMode::Waypoint: return "NAV WP";
    case CockpitFlightMode::Gcs: return "GCS NAV";
    case CockpitFlightMode::Launch: return "NAV LAUNCH";
    case CockpitFlightMode::Loiter: return "LOITER";
    case CockpitFlightMode::Cruise: return "CRUISE";
    case CockpitFlightMode::Course: return "COURSE";
    case CockpitFlightMode::AltHold: return "ALT HOLD";
    case CockpitFlightMode::Manual: return "MANUAL";
    case CockpitFlightMode::Soaring: return "SOARING";
    case CockpitFlightMode::AutoLevel: return "AUTO LEVEL";
    case CockpitFlightMode::Horizon: return "HORIZON";
    case CockpitFlightMode::Angle: return "ANGLE";
    case CockpitFlightMode::HeadingHold: return "HDG HOLD";
    case CockpitFlightMode::Acro: return "ACRO";
    case CockpitFlightMode::Other: return "OTHER MODE";
    default: return "MODE ---";
  }
}

RcLinkState getRCLinkState() {
  if (!mspStatusValid()) return RC_LINK_UNKNOWN;

  // Wyrazna informacja INAV o braku lacza (takze bez uzbrojenia).
  if (flight.armingFlags & INAV_RC_LINK_DISABLED) return RC_LINK_LOST;

  // Aktywny FAILSAFE moze rowniez wynikac z recznego wlaczenia trybu.
  // Dlatego nie nazywamy go jednoznacznie utrata sygnalu RC.
  bool modeKnown = flight.failsafeModeKnown && flight.boxIdsReceived &&
                   millis() - flight.lastBoxIds < 7000;
  if (modeKnown && flight.failsafeModeActive) return RC_LINK_FAILSAFE;

  // Flaga blokady armingu nie musi byc aktualizowana w locie.
  // Przy uzbrojonym FC wymagamy dodatkowo wiarygodnej maski trybow.
  if ((flight.armingFlags & INAV_ARMED) && !modeKnown) return RC_LINK_UNKNOWN;

  return RC_LINK_OK;
}

const char* rcLinkStateText(RcLinkState state) {
  switch (state) {
    case RC_LINK_OK: return "OK";
    case RC_LINK_LOST: return "LOST";
    case RC_LINK_FAILSAFE: return "FAILSAFE";
    default: return "NO STATUS";
  }
}

#endif
