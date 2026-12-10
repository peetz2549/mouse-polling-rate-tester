# Mouse Polling Rate Tester (Native Windows)

A lightweight, zero-dependency Windows desktop utility written in **C++17** and **Win32 Raw Input API** to accurately measure high-frequency mouse polling rates (**125 Hz – 8,000 Hz**), report intervals (ms), and interval jitter (standard deviation) without web browser bottlenecks.

## Why Native Instead of Web-Based Testers?

Browser-based polling rate tests often hit technical limitations, especially on 2,000–8,000 Hz gaming mice:

1. **Event Coalescing & VSync Throttling:** Browsers frequently batch pointer events to match display refresh rates or throttle IPC traffic between processes.
2. **Timer Resolution Clamping:** To mitigate timing side-channel attacks, browsers reduce `performance.now()` precision, making sub-millisecond intervals (e.g., 0.125 ms at 8,000 Hz) inaccurate.
3. **Runtime Overhead:** Garbage collection and DOM rendering on the main thread can introduce artificial jitter spikes.

This application bypasses those limitations by using:

- **Win32 Raw Input (`WM_INPUT`):** Captures raw HID mouse packets directly from the OS input stream without pointer acceleration or coalescing.
- **Hardware High-Resolution Timers (`QueryPerformanceCounter`):** Microsecond-level timestamp precision suitable for 8,000 Hz polling.
- **Decoupled UI Rendering:** Input sampling runs immediately on `WM_INPUT`, while the double-buffered GDI interface refreshes at a steady 20 FPS so rendering never stalls input capture.

## Features

- **Current Polling Rate (Hz & ms):** 1-second sliding window calculation.
- **Peak Polling Rate (Hz & min ms):** Captures maximum sustained report rate (ignores initial startup spikes).
- **Average Polling Rate (Hz & avg ms):** Computed across active motion only (automatically excludes idle pauses).
- **Interval Jitter (SD in ms):** Online standard deviation calculated with Welford's algorithm, plus total sample count.
- **Zero External Dependencies:** Pure Win32 API (`user32.lib`, `gdi32.lib`), producing a standalone executable under a few hundred KB.
- **DPI-Aware UI:** Crisp text rendering on high-DPI Windows displays.
- **Easy Reset:** Click **Reset** or press `R` / `Space` at any time.

## Project Structure

```text
mouse-polling-rate-tester/
├── .gitignore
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

1. Open **Visual Studio** and click **Create a new project**.
2. Search for and select **Empty Project (C++, Windows, Console)**, name it `MousePollingTester`, and check **Place solution and project in the same directory**.
3. In **Solution Explorer**, right-click **Source Files** > **Add** > **Existing Item...** and select `src/main.cpp`.
4. Right-click the project > **Properties** (`Alt + Enter`), set **Configuration** to `All Configurations` and **Platform** to `All Platforms`, then configure:
   - **Linker > System > SubSystem:** `Windows (/SUBSYSTEM:WINDOWS)`
   - **C/C++ > Language > C++ Language Standard:** `ISO C++17 Standard (/std:c++17)`
   - **Advanced > Character Set:** `Use Unicode Character Set`
5. *(Recommended for standalone distribution)* Switch **Configuration** to `Release`, then go to **C/C++ > Code Generation > Runtime Library** and select **`Multi-threaded (/MT)`** so the `.exe` runs on other PCs without requiring the Visual C++ Redistributable.
6. Set the toolbar configuration to **`Release`** and **`x64`**, then press **`Ctrl + Shift + B`** to build.
7. The compiled executable will be at `x64\Release\MousePollingTester.exe`. Copy it to `build\MousePollingTester.exe` if you plan to run the installer script.

### Option 2: Visual Studio Developer Command Prompt (`cl.exe`)

```bat
mkdir build
cl /O2 /MT /EHsc /std:c++17 /DUNICODE /D_UNICODE src\main.cpp /Fe:build\MousePollingTester.exe user32.lib gdi32.lib /link /SUBSYSTEM:WINDOWS
```

### Option 3: MinGW-w64 (`g++`)

```powershell
mkdir build -Force
g++ -O2 -std=c++17 -mwindows -municode src/main.cpp -o build/MousePollingTester.exe -lgdi32 -luser32
```

## Building the Windows Installer (with Uninstaller)

1. Build `build\MousePollingTester.exe` using one of the methods above.
2. Open `installer/installer.iss` in **Inno Setup Compiler**.
3. Click **Build > Compile** (`Ctrl + F9`).
4. The installer will be generated at `output\MousePollingTester_Setup_v1.0.0.exe`.

**Installation & Uninstallation:**
- Installs per-user under `%LOCALAPPDATA%\Programs\MousePollingTester` (no Administrator privileges required).
- Automatically registers a clean uninstaller accessible via **Windows Settings > Apps > Installed apps**, the **Start Menu** shortcut, or `unins000.exe`.

## Tips for Accurate High-Polling Tests (4,000–8,000 Hz)

- **Use Sufficient DPI:** Set your mouse to at least **1,600–3,200 DPI** and move it in steady, fast circles so the sensor generates enough motion counts to saturate 4,000–8,000 Hz.
- **Direct USB Connection:** Plug the mouse or wireless receiver directly into a motherboard USB port instead of a shared USB hub.
- **Minimize Background CPU Load:** 8,000 Hz generates an interrupt every 0.125 ms; closing heavy background tasks produces cleaner jitter readings.

## License

This project is licensed under the MIT License. See the `LICENSE` file for details.