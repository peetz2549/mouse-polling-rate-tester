# Mouse Polling Rate Tester (Native Windows)

A lightweight, zero-dependency Windows desktop utility written in **C++17** and **Win32 Raw Input API (`GetRawInputBuffer`)** to accurately measure high-frequency mouse polling rates (**125 Hz – 8,000 Hz**), report intervals (ms), and interval jitter (standard deviation) without web browser or message-queue bottlenecks.

## Why Native `GetRawInputBuffer`?

Standard mouse testing approaches suffer from progressive bottlenecks as polling rates scale to 4,000–8,000 Hz:

| Method | Event Coalescing | Timestamp Precision | 1,000 Hz | 4,000–8,000 Hz |
| :--- | :--- | :--- | :---: | :---: |
| **Web Browser / `WM_MOUSEMOVE`** | Coalesced to display refresh rate (60–240 Hz) | Clamped (~0.1–1 ms) | Inaccurate | Fails |
| **`WM_INPUT` + `GetRawInputData`** | None (raw HID packets) | Microsecond (QPC) | Accurate | May drop packets under CPU load |
| **`WM_INPUT` + `GetRawInputBuffer` (v1.1.0)** | None (batch-drained raw HID packets) | Microsecond (QPC) | Accurate | High accuracy (MouseTester-grade) |

### Key Architecture Highlights

- **Batch Raw Input Draining (`GetRawInputBuffer`):** Processes the triggering `WM_INPUT` packet and immediately drains all queued raw mouse packets in a single aligned buffer, minimizing context switches and preventing message drops at 8,000 Hz (1 packet every 0.125 ms).
- **Hardware High-Resolution Timers (`QueryPerformanceCounter`):** Microsecond-level timestamping with sub-interval interpolation for multi-packet batches.
- **Decoupled UI Rendering:** Input capture executes immediately on arrival while the double-buffered GDI interface refreshes at a steady 20 FPS.

## Features

- **Current Polling Rate (Hz & ms):** 1-second sliding window calculation.
- **Peak Polling Rate (Hz & min ms):** Captures maximum sustained report rate (ignores initial startup spikes).
- **Average Polling Rate (Hz & avg ms):** Computed across active motion only (automatically excludes idle pauses).
- **Interval Jitter (SD in ms):** Online standard deviation calculated with Welford's algorithm, plus total sample count.
- **Batch Diagnostics:** Displays the maximum buffered batch size observed during the session.
- **Zero External Dependencies:** Pure Win32 API (`user32.lib`, `gdi32.lib`), producing a standalone executable under a few hundred KB.
- **DPI-Aware UI & Quick Reset:** Crisp text on scaled displays; press `R`, `Space`, or click **Reset** anytime.

## Project Structure

```text
mouse-polling-rate-tester/
├── .gitignore
├── CHANGELOG.md
├── LICENSE
├── README.md
├── src/
│   └── main.cpp
└── installer/
    └── installer.iss
```

## Prerequisites

- **Windows 10 / 11** (64-bit)
- **C++17 Compiler** (choose one):
  - **Visual Studio 2022** with the **Desktop development with C++** workload
  - **MinGW-w64 (`g++`)**
- **Inno Setup 6** *(optional, only required to build the Windows Installer/Uninstaller)*

## Build Instructions

### Option 1: Visual Studio (IDE)

1. Open **Visual Studio** and create or open the `MousePollingTester` **Empty Project (C++, Windows)**.
2. Ensure `src/main.cpp` is added under **Source Files**.
3. Open **Project Properties** (`Alt + Enter`), set **Configuration** to `All Configurations` and **Platform** to `x64`, then verify:
   - **Linker > System > SubSystem:** `Windows (/SUBSYSTEM:WINDOWS)`
   - **C/C++ > Language > C++ Language Standard:** `ISO C++17 Standard (/std:c++17)`
   - **Advanced > Character Set:** `Use Unicode Character Set`
4. Switch **Configuration** to `Release` > **C/C++ > Code Generation > Runtime Library** > **`Multi-threaded (/MT)`**.
5. Select **`Release`** and **`x64`** in the toolbar, then press **`Ctrl + Shift + B`** to build.
6. Copy `x64\Release\MousePollingTester.exe` to `build\MousePollingTester.exe` before compiling the installer.

### Option 2: Visual Studio Developer Command Prompt (`cl.exe`)

```bat
if not exist build mkdir build
cl /O2 /MT /EHsc /std:c++17 /DUNICODE /D_UNICODE src\main.cpp /Fe:build\MousePollingTester.exe user32.lib gdi32.lib /link /SUBSYSTEM:WINDOWS
```

### Option 3: MinGW-w64 (`g++`)

```powershell
mkdir build -Force
g++ -O2 -std=c++17 -mwindows -municode src/main.cpp -o build/MousePollingTester.exe -lgdi32 -luser32
```

## Building & Upgrading the Windows Installer

1. Build `build\MousePollingTester.exe` using one of the methods above.
2. Open `installer/installer.iss` in **Inno Setup Compiler**.
3. Click **Build > Compile** (`Ctrl + F9`).
4. The upgraded installer will be generated at `output\MousePollingTester_Setup_v1.1.0.exe`.

**Upgrading from v1.0.0:**
- Because `installer.iss` keeps the same `AppId`, running `MousePollingTester_Setup_v1.1.0.exe` automatically upgrades an existing `v1.0.0` installation in-place without leaving duplicate entries in **Windows Settings > Apps**.

## Tips for Accurate High-Polling Tests (4,000–8,000 Hz)

- **Use Sufficient DPI:** Set your mouse to at least **1,600–3,200 DPI** and move it in steady, fast circles so the sensor generates enough motion counts to saturate 4,000–8,000 Hz.
- **Direct USB Connection:** Plug the mouse or wireless receiver directly into a motherboard USB port instead of a shared USB hub.
- **Minimize Background CPU Load:** 8,000 Hz generates an interrupt every 0.125 ms; closing heavy background tasks produces cleaner jitter readings.

## License

This project is licensed under the MIT License. See the `LICENSE` file for details.