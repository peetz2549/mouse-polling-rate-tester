# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.1.0] - 2026-12-06

### Added
- **Batch Raw Input Capture (`GetRawInputBuffer`):** Drains queued `WM_INPUT` mouse packets in batches to prevent Windows message queue overflow at 4,000–8,000 Hz.
- **Sub-Interval Timestamp Interpolation:** Evenly distributes microsecond-precision QPC timestamps across multi-packet batches for more accurate interval and jitter (SD) calculations.
- **Batch Telemetry in Footer:** Displays peak batch size (`Max Batch`) and version number (`v1.1.0`) in the status bar.
- Added `CHANGELOG.md` to track release history.

### Changed
- Updated `WM_INPUT` handler to call `DefWindowProcW` after processing for proper Win32 system cleanup.
- Updated Inno Setup script to `v1.1.0` while preserving the original `AppId` for seamless in-place upgrades over `v1.0.0`.
- Updated `README.md` with architecture comparison (`WM_MOUSEMOVE` vs `GetRawInputData` vs `GetRawInputBuffer`).

## [1.0.0] - 2026-12-01

### Added
- Initial release of Mouse Polling Rate Tester for Windows (C++17 + Win32 Raw Input API).
- Real-time measurement of Current, Peak, Average polling rates (Hz / ms), and Interval Jitter (SD).
- Double-buffered, DPI-aware native Win32 UI.
- Inno Setup installer and uninstaller script (`installer/installer.iss`).
