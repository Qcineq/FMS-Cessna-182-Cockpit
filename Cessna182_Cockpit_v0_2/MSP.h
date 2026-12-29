
#ifndef CESSNA_MSP_H
#define CESSNA_MSP_H

#include <Arduino.h>

// ==================================================
// CESSNA 182 - G1000 COCKPIT
// MSP COMMUNICATION v0.1
// ==================================================

// Identyfikatory komunikatow MSP
const uint8_t CMD_MSP_RC       = 105;
const uint8_t CMD_MSP_RAW_GPS  = 106;
const uint8_t CMD_MSP_ATTITUDE = 108;
const uint8_t CMD_MSP_ANALOG   = 110;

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
  uint8_t satellites = 0;

  float batteryVoltage = 0.0f;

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

// ==================================================
// DEKODOWANIE ODEBRANYCH DANYCH
// ==================================================

void mspDecode(uint8_t command,
               const uint8_t* data,
               uint8_t length) {

  unsigned long now = millis();

  switch (command) {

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

    // Dane GPS
    case CMD_MSP_RAW_GPS:

      if (length >= 16) {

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

    // Napiecie akumulatora
    case CMD_MSP_ANALOG:

      if (length >= 7) {

        // Standardowe pole MSP v1: 0.1 V
        flight.batteryVoltage =
          data[0] / 10.0f;

        flight.lastBattery = now;
        flight.batteryReceived = true;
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
// ODBIOR PAKIETOW MSP V1
// ==================================================

void mspReceive() {

  static uint8_t state = 0;
  static uint8_t length = 0;
  static uint8_t command = 0;
  static uint8_t checksum = 0;

  static uint8_t payload[255];
  static uint16_t index = 0;

  static unsigned long lastByte = 0;

  while (mspSerial.available()) {

    unsigned long now = millis();

    // Reset niekompletnego pakietu
    if (now - lastByte > 100) {
      state = 0;
    }

    lastByte = now;

    uint8_t b = mspSerial.read();

    switch (state) {

      case 0:
        if (b == '$') state = 1;
        break;

      case 1:
        state = (b == 'M') ? 2 :
                (b == '$') ? 1 : 0;
        break;

      case 2:
        state = (b == '>') ? 3 : 0;
        break;

      case 3:
        length = b;
        checksum = b;
        index = 0;
        state = 4;
        break;

      case 4:
        command = b;
        checksum ^= b;
        state = (length == 0) ? 6 : 5;
        break;

      case 5:
        payload[index++] = b;
        checksum ^= b;

        if (index >= length) {
          state = 6;
        }
        break;

      case 6:

        if (checksum == b) {
          mspDecode(command, payload, length);
        }

        state = 0;
        break;

      default:
        state = 0;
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
  static unsigned long batteryTimer = 0;
  static unsigned long rcTimer = 0;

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

  // GPS: 5 Hz
  if (now - gpsTimer >= 200) {

    gpsTimer = now;
    mspRequest(CMD_MSP_RAW_GPS);
  }

  // Napiecie: 2 Hz
  if (now - batteryTimer >= 500) {

    batteryTimer = now;
    mspRequest(CMD_MSP_ANALOG);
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

bool mspGPSValid() {

  return flight.gpsReceived &&
         flight.gpsFix &&
         millis() - flight.lastGPS < 1500;
}

bool mspBatteryValid() {

  return flight.batteryReceived &&
         millis() - flight.lastBattery < 2000 &&
         flight.batteryVoltage > 0.0f &&
         flight.batteryVoltage <= 18.0f;
}

bool mspRCValid() {

  return flight.rcReceived &&
         millis() - flight.lastRC < 500;
}

#endif
