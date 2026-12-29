# Cessna 182 — Dual-display RC cockpit

**FMS Cessna 182 · 1,500 mm wingspan · ESP32-S3 · INAV · MSP · ST7735**

A compact dual-instrument cockpit developed for the FMS 1500 mm Cessna 182. The system combines a live Primary Flight Display (PFD) with an Engine Indication System (EIS) that uses genuine battery telemetry and throttle-driven simulated engine instruments.

![Two instrument screens rendered from the v1.2 firmware](assets/cockpit-live.png)

*Host-rendered preview of the v1.2 drawing routines at 128 × 128 pixels per screen. Input telemetry is simulated; the font raster approximates TFT_eSPI.*

## 1. System architecture

The XIAO ESP32-S3 Plus is a **read-only MSP telemetry client**. Attitude estimation, satellite navigation, RC control and all flight-critical functions remain on the CoreWing flight controller. The cockpit does not transmit arming, RC override, navigation-control or configuration-write commands.

![Telemetry and display architecture](assets/dataflow.svg)

| Component | Specification / role |
| --- | --- |
| Airframe | FMS Cessna 182 PNP, 1,500 mm |
| Flight controller | CoreWing F405 WING MINI V2, STM32F405, INAV |
| Cockpit MCU | Seeed Studio XIAO ESP32-S3 Plus |
| LCD modules | 2 × 1.44-inch TFT, 128 × 128, ST7735, SPI; Kamami 583671 |
| GNSS | Matek M10-series serial GPS; exact module variant not yet recorded |
| RC system | RadioMaster TX15, RP1 ELRS receiver |
| Battery | One LiPo 4S flight pack; cockpit supplied by a regulated FC 5 V rail |
| Mechanical integration | Custom PETG printed panel, two LCD apertures |
| Firmware | Arduino C++, TFT_eSPI, MSP v1 and native MSP v2 |

INAV Configurator **9.1.1** was used during development; the precise FC firmware build must be recorded separately. The physical installation and the post-v0.7 firmware revisions have not yet completed full battery-powered acceptance testing.

## 2. Electrical design

### SCH-01 — Dual TFT SPI harness

![Detailed XIAO primary header and ST7735 connector net schematic](assets/spi-wiring.svg)

The primary XIAO header order is drawn in **front view with USB-C at the top**, using Seeed's published Plus pinout. Additional castellated GPIOs are omitted because the harness does not use them. Identically named nets are electrically common. TFT pins are numbered in the observed header order from the GND end, not as a manufacturer footprint drawing.

| TFT header | Function | Net | Wire colour | XIAO PFD | XIAO EIS |
| --- | --- | --- | --- | --- | --- |
| 1 · GND | Ground | `GND` | Black | GND | GND |
| 2 · VCC | Module supply | `+5V_CKPT` | Red | 5V / VUSB | 5V / VUSB |
| 3 · SCL | SPI clock | `SPI_SCK` | Yellow | D8 / GPIO7 | D8 / GPIO7 |
| 4 · SDA | SPI MOSI | `SPI_MOSI` | Green | D10 / GPIO9 | D10 / GPIO9 |
| 5 · RES | Active-low reset | `TFT_RST_N` | Blue | D4 / GPIO5 | D4 / GPIO5 |
| 6 · DC | Data / command select | `TFT_DC` | Orange | D3 / GPIO4 | D3 / GPIO4 |
| 7 · CS | Active-low chip select | `PFD_CS_N` / `EIS_CS_N` | White | D0 / GPIO1 | D1 / GPIO2 |
| 8 · BLK | Backlight control | NC | — | Not connected | Not connected |

Although the LCD labels are SCL and SDA, the interface is **SPI**, not I²C. The clock, MOSI, reset and data/command nets are shared. MISO (D9/GPIO8) is unused; both display CS signals are controlled explicitly in the sketch. The modules share the VUSB supply, but all MCU signals use the XIAO's 3.3 V logic.

At initialization, both LCDs are selected for the common ST7735 setup. During normal operation, each frame is transferred with only the target LCD selected. The EIS framebuffer is reversed in RGB565 memory before transmission to compensate for the panel's physical 180° mounting orientation.

### SCH-02 — FC interface and power distribution

![Electrical diagram of the UART4 and power nets](assets/power-uart.svg)

| CoreWing connection | Direction | XIAO connection | Description |
| --- | :---: | --- | --- |
| TX4 | FC → MCU | D7 / GPIO44 (RX) | MSP response data |
| RX4 | MCU → FC | D6 / GPIO43 (TX) | MSP request data |
| GND | — | GND | Common reference |
| Regulated pad marked 5V | FC → MCU | 5V / VUSB | Cockpit supply and TFT VCC rail |

UART parameters: **115200 bit/s, 8N1**, using `HardwareSerial(1)` on the ESP32-S3 with explicitly assigned RX and TX GPIOs. The FC pads are identified by their silkscreen signal names; SCH-02 is a module-level schematic, not an unverified CoreWing PCB layout.

**Power integration:** both LCD VCC wires are attached to VUSB. The current build uses a soldered FC 5 V feed; a removable power connection (J1) is planned for servicing. The diode shown in the separate recommendation is **not confirmed as installed**. Seeed recommends a series diode from the external regulated source to XIAO 5 V. Part selection depends on measured load, forward voltage drop and thermal margin. The LCD modules are rated for VCC = 3.3–5.0 V; confirm the actual rail voltage and available FC BEC current under load.

The external FC-to-XIAO 5 V connection must be open before USB is attached, because VUSB is also the USB power rail. The exact FC BEC output associated with the selected pad and the cockpit's total current consumption are still to be measured; the schematic does not assign an unverified current rating or voltage tolerance to that pad.

## 3. Firmware architecture

The sketch is structured into four source files:

| File | Responsibility |
| --- | --- |
| `Cessna182_Cockpit_v1_2.ino` | PFD geometry, startup sequence, UART/SPI initialization, render loop, diagnostics |
| `Hardware.h` | GPIO assignments, display geometry, UART parameters, hardware enable |
| `MSP.h` | MSP polling, framing, checksums, decoding, freshness validation, mode and RC state |
| `EIS.h` | Engine indication rendering, simulated values, battery validation interface and low-voltage annunciation |

Two independent 16-bit RGB565 sprites are allocated, each 128 × 128 pixels:

```
128 × 128 × 2 bytes = 32 KiB / framebuffer
2 framebuffers      = 64 KiB pixel storage
```

This excludes library and application overhead. Target render cadence is 40 ms per frame (25 FPS), while telemetry queries and reception run independently of the display animation and rendering decisions. Past hardware observations were approximately 25 FPS; timing for v1.2 on the final installation is not yet measured.

### 3.1 MSP polling and validation

The parser handles standard MSP v1 frames (XOR checksum) and native MSP v2 frames (CRC-8/DVB-S2). It accepts successful responses, rejects invalid checksums and enforces a 100 ms inter-byte parser timeout. Polling frequencies below are nominal scheduling targets, not a guarantee of effective FC update rate.

| Request | Command | Protocol | Poll target | Freshness requirement |
| --- | ---: | --- | ---: | --- |
| MSP_ATTITUDE | 108 | v1 | 25 Hz | < 500 ms |
| MSP_RC | 105 | v1 | 20 Hz | < 500 ms |
| MSP_ALTITUDE | 109 | v1 | 10 Hz | < 500 ms, plus FC sensor status |
| MSP_RAW_GPS | 106 | v1 | 5 Hz | < 1,500 ms, valid fix for GS |
| MSP2_INAV_STATUS | 0x2000 | v2 | 5 Hz | < 1,000 ms |
| MSP_BOXIDS | 119 | v1 | Startup; every 1 s until received, then every 5 s | < 7,000 ms |
| MSP2_INAV_ANALOG | 0x2002 | v2 | 2 Hz | < 2,000 ms |

The mode display uses the actual `MSP_BOXIDS` order to resolve bits in the INAV mode mask. Permanent mode IDs are not treated as bit indices. Stale or incomplete maps result in an unknown mode rather than a guessed active mode.

### 3.2 PFD

| Indication | Source / transformation |
| --- | --- |
| Roll | Signed MSP attitude value / 10, degrees |
| Pitch | Signed MSP attitude value / 10, degrees; display sign reversed following physical orientation test |
| GS | GPS ground speed in cm/s × 0.036 → km/h |
| ALT REL | Signed estimated Z position in cm / 100 → m, relative to INAV's zero reference |
| TRK | GPS course over ground in decidegrees / 10, normalized to 0–359° |
| GPS status | Fix type and satellite count; track shown only with fresh 3D fix and GS > 3 km/h |
| Flight mode | INAV status + dynamic BOXIDS map, with navigation/failsafe modes taking priority |

Ground speed is not IAS. TRK is the direction of motion, not heading at standstill. Relative altitude is not GNSS altitude above mean sea level or terrain clearance. The altitude–validity check requires a fresh FC status, no sensor hardware failure or calibration flag, and either a reported barometer or a fresh 3D GPS fix; the FC's estimator remains authoritative.

When the relevant telemetry becomes invalid, the instrument region is crossed out or replaced with a missing-data indication. The altitude path is independent of the GPS speed/track path.

### 3.3 EIS

Only the battery voltage is a genuine engine-page measurement. The throttle position is a real RC value, but the other gauges are intentionally **simulated** to preserve the appearance of a piston-engine panel. No current, RPM, oil-pressure or real fuel sensor is connected to the EIS.

With normalized throttle `g = throttlePercent / 100`, clamped to 0–1:

| Gauge | Target value | Smoothing time constant |
| --- | --- | ---: |
| MAN IN HG | 10 + 20g | 0.18 s |
| FFLOW GPH | 1.5 + 17.4g | 0.65 s |
| OIL PRESS | 30 + 50g | 2.0 s |
| FUEL QTY | 48 × clamp((Vpack − 13.2) / 3.6, 0, 1) | 15.0 s |
| CELL VOLTS | Vpack / 4 | Direct measurement from FC |

Smoothing is an exponential first-order response:

```text
value_next = value + (target - value) * (1 - exp(-dt / tau))
```

Throttle is obtained from channel index 3 (zero-based) of the MSP RC array. Nominal 1000–2000 µs endpoints map to 0–100%; the code rejects values outside the plausibility range 800–2200 µs.

### 3.4 Battery state and annunciations

The native `MSP2_INAV_ANALOG` response provides voltage in centivolts, battery state and detected cell count. The dashboard is configured for a single **4S** pack; it displays **average** cell voltage, not the minimum individual cell voltage.

| Mean cell voltage | Equivalent total (4S) | Indication |
| --- | --- | --- |
| > 3.70 V | > 14.80 V | Green |
| > 3.50 to 3.70 V | > 14.00 to 14.80 V | Yellow |
| ≤ 3.50 V | ≤ 14.00 V | Red; `LOW BATTERY` after 2 seconds |

The low-voltage alarm has hysteresis: it clears when the average reaches 3.60 V (14.40 V total), or battery telemetry becomes invalid. Initial pack confirmation requires a reported four-cell pack, present battery state and a plausible 12–18 V reading. The upper limit is a software validation bound, **not** a battery charge specification. Lower values are retained after a pack has been confirmed.

`NO BAT DATA`, `NO BATTERY` and `CHECK BAT 4S` distinguish stale data, FC-reported absence and an unconfirmed 4S pack. RC link loss / failsafe and battery warnings operate independently; the EIS does not control the motor or change INAV's battery protection.

![Host-rendered fault indications with independent RC loss, GPS and battery state](assets/cockpit-alert.png)

### 3.5 Power-on sequence

![Host-rendered boot screen](assets/cockpit-start.png)

The startup artwork is drawn for up to 2,000 ms after display and MSP initialization. The progress bar is elapsed time, not a completed self-test. MSP parsing and telemetry-state updates continue during the startup frame sequence. If an armed FC or active failsafe is detected, the regular instrument display takes precedence.

## 4. Build and configuration

### Software dependencies

- Arduino IDE on Windows; ESP32 board support by Espressif Systems. A prior hardware upload log recorded ESP32 core 4.0.0.
- XIAO ESP32-S3 Plus board profile, where present; preserve the previously verified ESP32-S3 profile and USB settings. The exact historical board menu selection is not recorded.
- TFT_eSPI by Bodmer, configured for ST7735 and 128 × 128 pixel displays.
- INAV Configurator and a compatible INAV MSP implementation.

The v1.2 snapshot contains the four project source files listed above. Keep the .ino filename and its parent sketch directory consistent when opening any historical snapshot in Arduino IDE.

### TFT_eSPI hardware profile and ST7735 address offsets

The [TFT_eSPI_Patch](TFT_eSPI_Patch/) directory archives the two headers supplied from the working development installation. They are **library-level files**, not additional Arduino sketch tabs.

| Repository file | Destination relative to the installed `TFT_eSPI/` directory |
| --- | --- |
| [User_Setup.h](TFT_eSPI_Patch/User_Setup.h) | `User_Setup.h` |
| [ST7735_Rotation.h](TFT_eSPI_Patch/TFT_Drivers/ST7735_Rotation.h) | `TFT_Drivers/ST7735_Rotation.h` |

Install TFT_eSPI, retain a copy of the original library directory, then apply the archived files to the paths above. For a standard Arduino IDE sketchbook on Windows the library is normally under `Documents/Arduino/libraries/TFT_eSPI/` (use the actual sketchbook path if different). Verify that `User_Setup_Select.h` selects the root `User_Setup.h` rather than another setup header. Rebuild the sketch after changing the library files.

The archived setup defines:

| Setting | Value |
| --- | --- |
| Setup identifier | Cessna182 Dual TFT |
| Driver / panel variant | `ST7735_DRIVER`, `ST7735_GREENTAB3` |
| Logical panel size | 128 × 128 |
| Colour order | `TFT_RGB_ORDER TFT_BGR` |
| SPI host selection | `USE_HSPI_PORT` |
| SPI frequency | 20 MHz (configured) |
| GPIO (SCK / MOSI / MISO) | 7 / 9 / −1 |
| GPIO (DC / RST / CS) | 4 / 5 / −1 (CS handled by firmware) |
| Font support | GLCD, Font 2/4/6/7/8, GFXFF, smooth fonts |
| SPI transactions | Enabled |

The ST7735 controller has addressable display memory beyond the panel's visible 128 × 128 area. Its column and row origin must be selected consistently with the controller orientation. The archived driver uses the following offsets for `INITR_GREENTAB3`:

| TFT_eSPI rotation | Column offset (`colstart`) | Row offset (`rowstart`) |
| ---: | ---: | ---: |
| 0 | 2 | 3 |
| **1 — used by cockpit** | **3** | **2** |
| 2 | 2 | 1 |
| 3 | 1 | 2 |

The firmware calls `tft.setRotation(1)` for the common display driver. The EIS mounting correction is handled separately by reversing its framebuffer in firmware; changing the driver's global rotation to correct only the EIS is not equivalent.

Incorrect panel initialization, logical dimensions or address offsets can cause a stable but shifted or clipped image. The BGR setting controls red/blue channel order independently of position. The supplied rotation header's GREENTAB3 offsets also agree with the currently published [upstream rotation table](https://github.com/Bodmer/TFT_eSPI/blob/master/TFT_Drivers/ST7735_Rotation.h); do not assume that a custom offset change is required on every TFT_eSPI release. The archive preserves the actual working file rather than claiming a verified diff against a specific historical release.

**Reproducibility status:** the setup and rotation files are now recorded exactly as supplied by the project owner. The installed TFT_eSPI version and any other local library modifications (including the initialization or definitions headers) have not been independently verified. Retain the complete working library directory, including its version and upstream licence notices, before upgrading. No new physical display test was performed for this documentation update.

### INAV port configuration

- UART4: MSP, 115200 baud.
- GNSS and Serial RX: remain on their assigned FC ports; do not share the cockpit's UART4.
- The cockpit requires no MSP RC input or additional mixer configuration.
- Actual mode selection and failsafe behavior are configured on the FC, not the dashboard.

### Runtime constants (v1.2)

| Constant | Value |
| --- | --- |
| `DEMO_MODE` | `false` — live telemetry; `true` substitutes simulated inputs |
| `FRAME_MS` | 40 |
| `FPS_DEBUG` | `true` — serial output only |
| `STARTUP_SCREEN_ENABLED` | `true` |
| `STARTUP_SCREEN_MS` | 2000 |
| `GPS_TRACK_MIN_SPEED` | 3.0 km/h |
| `BATTERY_CELLS` | 4 |
| `EIS_BAT_LOW` / `EIS_BAT_CLEAR` | 3.50 V / 3.60 V per cell average |

The USB serial monitor runs at 115200 baud and reports telemetry validity, raw and converted measurements, RC state, flight modes, battery state and FPS. `DEMO_MODE` is suitable for testing the displays without a flight controller and can exercise the battery alarm without discharging the real LiPo. Production firmware must return to LIVE mode.

## 5. Development status and release history

The repository retains individual historical Arduino sketch folders instead of rewriting their contents. Known later milestones:

| Version | Verified scope of change |
| --- | --- |
| v0.7 | RC link status/failsafe detection independent of MSP RC channel freshness; explicit EIS fault indication and recovery, tested on hardware |
| v0.8 | Relative altitude from `MSP_ALTITUDE`, separately validated from GPS speed/track |
| v0.9 | GPS fix status, satellite count and conditional track display |
| v1.0 | Active flight-mode display using dynamic BOXIDS mapping and INAV status |
| v1.1 | Native MSP v2 battery telemetry, 4S validation, low-battery annunciation, debounce and hysteresis |
| v1.2 | Non-blocking, dual-display startup sequence with armed/failsafe bypass |

Earlier archived versions are retained; their exact changes should be established from the original source snapshots rather than inferred. A full history can be recorded in a separate changelog.

**Validation status:** the physical dual displays, corrected attitude orientation, UART communication, throttle response and RC link-loss/recovery were demonstrated during development. Later versions v0.8–v1.2 passed host-side C++ regression tests for parsing, frame freshness, mode mapping, GPS/altitude separation, battery validation, alarms and boot sequencing. These are software/mock tests, not verification of the final aircraft installation or an Arduino hardware build of v1.2. The images above are host renders, not photographs or flight test data.

## 6. Engineering references

- [FMS 1500 mm Cessna 182 PNP](https://www.fmshobby.com/products/fms-1500mm-cessna-182-pnp)
- [Seeed XIAO ESP32-S3 Series — Plus pin map and power input guidance](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/)
- [Seeed XIAO ESP32-S3 Plus product datasheet / pinout](https://files.seeedstudio.com/Bazaar/product_pdf/102010671.pdf)
- [ST7735 module, Kamami 583671 — header and electrical specifications](https://kamami.pl/en/tftips-displays/583671-module-with-tft-lcd-display-144-128x128-5906623461134.html)
- [CoreWing F405 WING MINI V2 — product specifications and manual](https://rcmaniak.pl/pl/p/Kontroler-CoreWing-F405-WING-MINI-V2-Fixed-Wing-Flight-Controller/6437)
- [TFT_eSPI library](https://github.com/Bodmer/TFT_eSPI)
- [INAV Configurator 9.1 — Ports](https://github.com/iNavFlight/iNavFlight.github.io/blob/master/versioned_docs/version-9.1.0/04-inav-configurator/ports-tab.mdx)
- [INAV firmware — MSP processing implementation](https://github.com/iNavFlight/inav/blob/master/src/main/fc/fc_msp.c)

This is a supplementary model-aircraft instrument display, not a primary flight safety or control system.
