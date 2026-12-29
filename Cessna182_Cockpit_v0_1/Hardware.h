
#ifndef CESSNA_HARDWARE_H
#define CESSNA_HARDWARE_H

#include <Arduino.h>

// ==================================================
// KONFIGURACJA SPRZETOWA KOKPITU CESSNA 182
// ==================================================

// Wspolna magistrala SPI
constexpr int PIN_TFT_SCLK = -1;
constexpr int PIN_TFT_MOSI = -1;

// Wspolne sygnaly wyswietlaczy
constexpr int PIN_TFT_DC  = -1;
constexpr int PIN_TFT_RST = -1;

// Niezalezny wybor wyswietlaczy
constexpr int PIN_PFD_CS = -1;
constexpr int PIN_EIS_CS = -1;

// Sterowanie podswietleniem
constexpr int PIN_TFT_BLK = -1;

// Komunikacja MSP z CoreWing
constexpr int PIN_MSP_RX = -1;
constexpr int PIN_MSP_TX = -1;

// Predkosc komunikacji MSP
constexpr uint32_t MSP_BAUD = 115200;

// Rozdzielczosc wyswietlaczy
constexpr uint16_t DISPLAY_WIDTH  = 128;
constexpr uint16_t DISPLAY_HEIGHT = 128;

// Status konfiguracji sprzetowej
constexpr bool HARDWARE_CONFIGURED = false;

#endif
