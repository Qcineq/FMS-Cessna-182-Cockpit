
#define USER_SETUP_INFO "Cessna182 Dual TFT"

#define ST7735_DRIVER

#define TFT_WIDTH  128
#define TFT_HEIGHT 128

#define ST7735_GREENTAB3
#define TFT_RGB_ORDER TFT_BGR

// Magistrala SPI
#define USE_HSPI_PORT

#define TFT_MOSI 9
#define TFT_SCLK 7
#define TFT_MISO -1

// Wspolne sygnaly sterujace
#define TFT_DC   4
#define TFT_RST  5

// CS sterowany programowo
#define TFT_CS  -1

// Czcionki
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8
#define LOAD_GFXFF
#define SMOOTH_FONT

// Czestotliwosc SPI
#define SPI_FREQUENCY 20000000

#define SUPPORT_TRANSACTIONS
