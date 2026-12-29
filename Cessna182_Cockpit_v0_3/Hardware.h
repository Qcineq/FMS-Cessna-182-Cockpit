
#ifndef CESSNA_HARDWARE_H
#define CESSNA_HARDWARE_H

#include <Arduino.h>

// Wspolna magistrala SPI
constexpr int PIN_TFT_SCLK = 7;
constexpr int PIN_TFT_MOSI = 9;
constexpr int PIN_TFT_DC   = 4;
constexpr int PIN_TFT_RST  = 5;

// Wybor wyswietlaczy
constexpr int PIN_PFD_CS = 1;
constexpr int PIN_EIS_CS = 2;

// Podswietlenie - jeszcze niepodlaczone
constexpr int PIN_TFT_BLK = 6;

// Komunikacja MSP
constexpr int PIN_MSP_RX = 44;
constexpr int PIN_MSP_TX = 43;
constexpr uint32_t MSP_BAUD = 115200;

// Parametry wyswietlaczy
constexpr uint16_t DISPLAY_WIDTH  = 128;
constexpr uint16_t DISPLAY_HEIGHT = 128;

// Blokada uruchomienia
constexpr bool HARDWARE_CONFIGURED = true;

#endif
