# Changelog

Firmware release history for the [Cessna 182 dual-display RC cockpit](README.md). Each entry describes the changes introduced relative to the preceding archived source snapshot. Releases are listed in reverse chronological version order.

The archive contains eleven firmware snapshots. Version v0.6 is not part of the archive; the v0.7 entry therefore describes the changes relative to v0.5.

## [v1.2](Cessna182_Cockpit_v1_2/) — Power-on sequence

### Added

- Dedicated startup screens for the PFD and EIS, with instrument-specific graphics, aircraft identification and firmware version.
- Two-second animated progress bar with live MSP reception status: `WAITING FOR FC`, `FC DATA RECEIVED` or `DEMO MODE`.
- Configurable startup screen through `STARTUP_SCREEN_ENABLED` and `STARTUP_SCREEN_MS`.

### Changed

- MSP communication starts before the first startup frame. Telemetry reception and state updates continue during the animation without a blocking delay.
- The regular instruments take precedence when a fresh FC status indicates an armed aircraft or active failsafe.
- The startup progress bar represents elapsed animation time, not a flight-readiness test.

## [v1.1](Cessna182_Cockpit_v1_1/) — Battery telemetry and low-voltage annunciation

### Added

- Native MSP v2 battery telemetry using `MSP2_INAV_ANALOG` (0x2002), including detected cell count, battery state and pack voltage at 0.01 V resolution.
- Four-cell pack validation: initial confirmation requires a detected 4S battery, present battery state and a plausible 12–18 V reading. The confirmation persists during subsequent undervoltage readings while the pack remains valid.
- Red `LOW BATTERY` annunciation after the average cell voltage remains at or below 3.50 V for two seconds. The alarm clears at or above 3.60 V or when battery data becomes invalid.
- Independent battery validity annunciations: `NO BAT DATA`, `NO BATTERY` and `CHECK BAT 4S`.
- Serial reporting of raw pack voltage, detected cell count, battery state, average cell voltage and low-battery alarm state.

### Changed

- Replaced the legacy MSP v1 `MSP_ANALOG` request with the native INAV v2 analog request; polling remains at 2 Hz.
- Centralized the cell-count and warning thresholds in named constants. The EIS displays the arithmetic cell average, not the voltage of an individual cell.
- Adjusted the demo discharge profile so it exercises the low-voltage annunciation.

### Fixed

- Suppressed misleading cell-voltage indications from a missing or unconfirmed battery, including possible ADC readings when the FC is USB-powered.
- Kept battery warnings independent of RC link and throttle-dependent engine indications.

## [v1.0](Cessna182_Cockpit_v1_0/) — Active flight-mode display

### Added

- Flight-mode annunciator in the upper centre of the PFD, between ground speed and altitude.
- Dynamic decoding of active INAV modes using the full ordered `MSP_BOXIDS` list and the bitmask in `MSP2_INAV_STATUS`.
- Support for MANUAL, ACRO, ANGLE, HORIZON, AUTO LEVEL, SOARING, ALT HOLD, HDG HOLD, COURSE, CRUISE, LOITER, NAV LAUNCH, NAV WP, GCS NAV, RTH and FAILSAFE.
- Colour-coded mode indications and serial reporting of the resolved mode and active permanent box IDs.

### Changed

- Extended the existing failsafe-specific BOXIDS lookup into a general mode resolver. Failsafe and navigation modes take precedence over basic stabilization modes.
- Invalidated the cached mode state when the ordered BOXIDS map changes.
- Required a complete, fresh status bitmask before resolving a flight mode.

### Fixed

- Unknown modes and incomplete telemetry are represented explicitly instead of being inferred from transmitter switch positions or assumed to be ACRO.
- Auxiliary mode boxes are excluded from primary flight-mode resolution.

## [v0.9](Cessna182_Cockpit_v0_9/) — GPS acquisition and track indication

### Added

- Context-dependent GPS status area on the PFD: `GPS SEARCH`, `GPS 2D`, `GPS FIX` and `NO GPS DATA`.
- Satellite-count indication when the track display is unavailable.
- Separate helpers for GPS frame freshness and valid 3D fix.

### Changed

- Track is displayed only with fresh 3D GPS fix and ground speed above 3 km/h; otherwise the lower centre of the PFD shows acquisition status and satellite count.
- Serial diagnostics distinguish 2D fix, 3D fix, fresh data without a fix and missing GPS data.

### Fixed

- Loss of GPS fix is no longer conflated with a loss of MSP GPS responses.

## [v0.8](Cessna182_Cockpit_v0_8/) — Relative altitude

### Added

- `MSP_ALTITUDE` (109) polling at 10 Hz, decoding the signed 32-bit estimated altitude from centimetres to metres.
- Independent altitude validity checks based on fresh altitude and FC status, sensor availability, hardware-failure flags and calibration state.
- Serial diagnostics for both GPS altitude above mean sea level and INAV relative altitude.

### Changed

- Replaced the PFD's raw GPS altitude with the INAV-estimated altitude relative to the FC's zero reference.
- Added the `REL` label and support for negative relative altitude values.
- Adapted the altitude tape and numeric box to signed and four-digit values.

### Fixed

- The relative-altitude indication is no longer automatically hidden when GPS fix is lost. A valid barometric estimator can retain it.
- Altitude and GPS ground-speed data now have separate missing-data indications.

## [v0.7](Cessna182_Cockpit_v0_7/) — RC link and failsafe status

### Added

- Native MSP v2 request and response support with CRC-8/DVB-S2 validation, alongside the existing MSP v1 XOR parser.
- `MSP2_INAV_STATUS` (0x2000) polling at 5 Hz and periodic `MSP_BOXIDS` mapping for failsafe detection.
- Distinct EIS annunciations for actual RC link loss (`RC LINK LOST`), failsafe (`FAILSAFE`), unavailable link status (`NO RC STATUS`) and invalid RC channel data (`NO RC DATA`).
- Diagnostics for link state, INAV arming flags and failsafe-mode status.

### Changed

- Throttle-dependent simulated engine indications require healthy RC link status and fresh channel data.
- The MSP receiver uses a shared v1/v2 state machine, 16-bit command and payload-length handling, checksum validation and a 100 ms inter-byte timeout.

### Fixed

- Continued reception of MSP RC channel frames is no longer treated as proof of a functioning radio link.
- Missing status, invalid RC channel data and active failsafe are handled separately; battery telemetry retains its independent validity path.

## [v0.5](Cessna182_Cockpit_v0_5/) — Live telemetry and display orientation

### Changed

- Switched the default firmware operating mode from demonstration inputs to live MSP telemetry (`DEMO_MODE = false`).

### Fixed

- Corrected the EIS orientation for its inverted mounting by reversing the complete 128 × 128 RGB565 framebuffer before transfer. The PFD orientation remains unchanged.
- Inverted the sign of received pitch for the artificial-horizon rendering while preserving the original roll sign.

## [v0.4](Cessna182_Cockpit_v0_4/) — Cell-voltage display

### Changed

- Replaced `BAT VOLTS` with `CELL VOLTS` on the EIS, calculated as total 4S pack voltage divided by four.
- Increased displayed voltage precision from one to two decimal places.
- Defined the cell-average colour thresholds: red at or below 3.50 V, yellow above 3.50 V through 3.70 V, green above 3.70 V.

### Removed

- Remaining CH10 display-switch constants, state and serial diagnostics following the v0.3 removal of the remote display-blanking function.
- Unused TFT backlight GPIO definition. Both screen BLK inputs remain unconnected in the project wiring.

## [v0.3](Cessna182_Cockpit_v0_3/) — Display configuration and simplified render loop

### Added

- Archived the working TFT_eSPI hardware configuration in the release's `TFT_eSPI_CONFIG` directory:
  - `User_Setup.h`: ST7735_GREENTAB3, 128 × 128 pixels, BGR colour order, 20 MHz SPI and manual chip selection.
  - `ST7735_Rotation.h`: ST7735 rotation/address-offset table, including a column start of 3 and row start of 2 for the cockpit's rotation 1.
- Preserved both headers as part of the reproducible display setup.

### Changed

- Simplified the render loop to draw both instruments on every display frame, with independent EIS telemetry warnings in live mode.

### Removed

- CH10-controlled display blanking and related ON/OFF status output.

## [v0.2](Cessna182_Cockpit_v0_2/) — Physical display integration

### Added

- Defined the XIAO ESP32-S3 Plus hardware GPIO assignments: SPI SCK 7, MOSI 9, DC 4, RESET 5, PFD CS 1, EIS CS 2 and MSP RX/TX 44/43.
- Common initialization of both ST7735 modules and independent software-controlled chip selection for framebuffer transfer.
- FPS diagnostics on the serial console at two-second intervals, controlled by `FPS_DEBUG`.
- Plausibility validation for roll (−180° to +180°), pitch (−90° to +90°), pack voltage (>0 V through 18 V) and RC input pulse widths (800–2200 µs).

### Changed

- Enabled the hardware configuration and activated EIS framebuffer transmission alongside PFD transmission.
- Selected TFT_eSPI rotation 1 for the common display driver.
- Consolidated GPS track gating around `GPS_TRACK_MIN_SPEED` (3 km/h), using the unrounded live GPS speed for the threshold.
- Renamed the RC warning from `RC LOST` to `NO RC DATA` to reflect the available MSP channel-data information rather than an inferred radio-link failure.

### Fixed

- Invalid CH10 pulse widths default to visible displays rather than unintentionally blanking the instrument panel.
- Corrected EIS warning-area clearing to avoid residual simulated gauge values.

## [v0.1](Cessna182_Cockpit_v0_1/) — Initial firmware architecture

### Added

- Initial four-file Arduino C++ architecture: main cockpit sketch, EIS rendering, hardware configuration and MSP communication.
- 128 × 128 RGB565 PFD and EIS framebuffers with a 40 ms frame interval (25 FPS target).
- PFD geometry: artificial horizon, pitch ladder, roll scale, aircraft symbol, GPS ground-speed and altitude tapes, track indication and missing-data overlays.
- EIS geometry: manifold pressure, fuel flow, oil pressure and fuel quantity simulated from throttle or battery voltage, plus pack-voltage indication. Exponential smoothing gives the simulated parameters distinct response times.
- Demonstration mode with animated attitude, navigation data, throttle and battery discharge.
- Read-only MSP v1 telemetry client with attitude, RC, GPS and battery decoding, cyclic polling, XOR checksum validation and per-signal freshness checks.
- Throttle-channel normalization and serial MSP diagnostics.
- CH10-based display blanking logic and a hardware-configuration guard.

The initial snapshot includes both instrument renderers but retains placeholder hardware pins and a disabled EIS transfer until the hardware integration in v0.2.

---

See the [main README](README.md) for the architecture, electrical schematics, display configuration and operational reference.
