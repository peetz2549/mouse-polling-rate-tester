#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <cmath>
#include <cstdio>
#include <deque>
#include <string>

// Application version and measurement constants
constexpr wchar_t APP_VERSION[] = L"v1.1.0";
constexpr int ID_BTN_RESET = 101;
constexpr UINT_PTR TIMER_UI_REFRESH = 1;
constexpr double WINDOW_SEC = 1.0;        // 1-second sliding window for current Hz
constexpr double IDLE_TIMEOUT_SEC = 0.20; // Consider idle after 200 ms without motion
constexpr double MAX_VALID_DT_SEC = 0.15; // Exclude pauses > 150 ms from jitter statistics

struct PollingStats {
    LARGE_INTEGER freq{};
    std::deque<double> timestamps;

    double lastEventSec = 0.0;
    double continuousStartSec = 0.0;

    // Live and session rate metrics
    double currentHz = 0.0;
    double peakHz = 0.0;
    double avgHz = 0.0;

    // Welford's online algorithm for mean and variance of report intervals (ms)
    long long totalSamples = 0;
    long long validDtCount = 0;
    double dtMeanMs = 0.0;
    double dtM2 = 0.0;

    // Diagnostic counter for GetRawInputBuffer batching
    UINT maxBatchSize = 0;

    void Init() {
        QueryPerformanceFrequency(&freq);
        Reset();
    }

    void Reset() {
        timestamps.clear();
        lastEventSec = 0.0;
        continuousStartSec = 0.0;
        currentHz = 0.0;
        peakHz = 0.0;
        avgHz = 0.0;
        totalSamples = 0;
        validDtCount = 0;
        dtMeanMs = 0.0;
        dtM2 = 0.0;
        maxBatchSize = 0;
    }

    double NowSec() const {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        return static_cast<double>(now.QuadPart) / static_cast<double>(freq.QuadPart);
    }

    // Record one or more raw mouse motion packets captured in the same batch
    void OnMouseMotionBatch(UINT packetCount) {
        if (packetCount == 0) return;

        double now = NowSec();
        if (packetCount > maxBatchSize) {
            maxBatchSize = packetCount;
        }

        if (lastEventSec > 0.0) {
            double totalDt = now - lastEventSec;
            if (totalDt > MAX_VALID_DT_SEC || totalDt < 0.0) {
                // Start a new continuous motion burst after an idle pause
                timestamps.clear();
                continuousStartSec = now;
                for (UINT i = 0; i < packetCount; ++i) {
                    timestamps.push_back(now);
                }
            }
            else {
                // Sub-interval interpolation for multi-packet batches
                double dtPerPacket = totalDt / static_cast<double>(packetCount);
                for (UINT i = 1; i <= packetCount; ++i) {
                    double pktTime = lastEventSec + dtPerPacket * static_cast<double>(i);
                    timestamps.push_back(pktTime);

                    if (dtPerPacket > 0.0) {
                        double dtMs = dtPerPacket * 1000.0;
                        validDtCount++;
                        double delta = dtMs - dtMeanMs;
                        dtMeanMs += delta / static_cast<double>(validDtCount);
                        double delta2 = dtMs - dtMeanMs;
                        dtM2 += delta * delta2;
                    }
                }
            }
        }
        else {
            continuousStartSec = now;
            for (UINT i = 0; i < packetCount; ++i) {
                timestamps.push_back(now);
            }
        }

        lastEventSec = now;
        totalSamples += static_cast<long long>(packetCount);

        // Evict timestamps older than 1 second
        double cutoff = now - WINDOW_SEC;
        while (!timestamps.empty() && timestamps.front() < cutoff) {
            timestamps.pop_front();
        }

        // Compute current polling rate (Hz)
        double elapsed = now - continuousStartSec;
        if (elapsed >= WINDOW_SEC) {
            currentHz = static_cast<double>(timestamps.size());
        }
        else if (elapsed >= 0.15 && timestamps.size() >= 2) {
            double span = timestamps.back() - timestamps.front();
            if (span > 0.0) {
                currentHz = static_cast<double>(timestamps.size() - 1) / span;
            }
        }

        // Lock peak only after 250 ms of sustained motion to avoid startup spikes
        if (elapsed >= 0.25 && currentHz > peakHz) {
            peakHz = currentHz;
        }

        if (dtMeanMs > 0.0) {
            avgHz = 1000.0 / dtMeanMs;
        }
    }

    void CheckIdle() {
        if (lastEventSec > 0.0) {
            double now = NowSec();
            if (now - lastEventSec > IDLE_TIMEOUT_SEC) {
                currentHz = 0.0;
            }
        }
    }

    double GetJitterSdMs() const {
        if (validDtCount > 1) {
            return std::sqrt(dtM2 / static_cast<double>(validDtCount - 1));
        }
        return 0.0;
    }
};

static PollingStats g_stats;
static HWND g_resetBtn = nullptr;
static HFONT g_fontTitle = nullptr;
static HFONT g_fontBig = nullptr;
static HFONT g_fontLabel = nullptr;
static HFONT g_fontMono = nullptr;

// Register for Raw Input mouse packets while the window is focused
bool RegisterMouseRawInput(HWND hwnd) {
    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01; // HID_USAGE_PAGE_GENERIC
    rid.usUsage = 0x02;     // HID_USAGE_GENERIC_MOUSE
    rid.dwFlags = 0;        // Receive input when foreground
    rid.hwndTarget = hwnd;
    return RegisterRawInputDevices(&rid, 1, sizeof(rid)) == TRUE;
}

inline bool HasMouseMotion(const RAWINPUT* raw) {
    return raw &&
        raw->header.dwType == RIM_TYPEMOUSE &&
        (raw->data.mouse.lLastX != 0 || raw->data.mouse.lLastY != 0);
}

void DrawMetricCard(HDC hdc, RECT r, const wchar_t* label, const wchar_t* value, const wchar_t* sub, bool highlight) {
    HBRUSH bgBrush = CreateSolidBrush(highlight ? RGB(240, 249, 255) : RGB(255, 255, 255));
    HPEN borderPen = CreatePen(PS_SOLID, 1, highlight ? RGB(14, 165, 233) : RGB(226, 232, 240));
    HGDIOBJ oldBrush = SelectObject(hdc, bgBrush);
    HGDIOBJ oldPen = SelectObject(hdc, borderPen);

    RoundRect(hdc, r.left, r.top, r.right, r.bottom, 10, 10);
    SetBkMode(hdc, TRANSPARENT);

    // Label
    SelectObject(hdc, g_fontLabel);
    SetTextColor(hdc, RGB(100, 116, 139));
    RECT rLabel = { r.left + 14, r.top + 12, r.right - 14, r.top + 32 };
    DrawTextW(hdc, label, -1, &rLabel, DT_LEFT | DT_SINGLELINE);

    // Value
    SelectObject(hdc, g_fontBig);
    SetTextColor(hdc, highlight ? RGB(3, 105, 161) : RGB(15, 23, 42));
    RECT rVal = { r.left + 14, r.top + 36, r.right - 14, r.top + 80 };
    DrawTextW(hdc, value, -1, &rVal, DT_LEFT | DT_SINGLELINE);

    // Subtext
    SelectObject(hdc, g_fontMono);
    SetTextColor(hdc, RGB(71, 85, 105));
    RECT rSub = { r.left + 14, r.top + 84, r.right - 14, r.bottom - 10 };
    DrawTextW(hdc, sub, -1, &rSub, DT_LEFT | DT_SINGLELINE);

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(bgBrush);
    DeleteObject(borderPen);
}

void PaintWindow(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);

    RECT client{};
    GetClientRect(hwnd, &client);
    int w = client.right - client.left;
    int h = client.bottom - client.top;

    // Double buffering to prevent flicker
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    // Main background
    HBRUSH bg = CreateSolidBrush(RGB(243, 245, 248));
    FillRect(memDC, &client, bg);
    DeleteObject(bg);

    SetBkMode(memDC, TRANSPARENT);

    // Header
    SelectObject(memDC, g_fontTitle);
    SetTextColor(memDC, RGB(15, 23, 42));
    RECT rTitle = { 24, 20, w - 140, 52 };
    DrawTextW(memDC, L"Mouse Polling Rate Tester (Raw Input Buffer)", -1, &rTitle, DT_LEFT | DT_SINGLELINE);

    SelectObject(memDC, g_fontLabel);
    SetTextColor(memDC, RGB(100, 116, 139));
    RECT rSubTitle = { 24, 52, w - 140, 74 };
    DrawTextW(memDC, L"Move your mouse continuously in circles while this window is focused. Press [R] or [Space] to reset.", -1, &rSubTitle, DT_LEFT | DT_SINGLELINE);

    // Format metric strings
    wchar_t curHzBuf[64], curMsBuf[64];
    wchar_t peakHzBuf[64], peakMsBuf[64];
    wchar_t avgHzBuf[64], avgMsBuf[64];
    wchar_t jitterBuf[64], sampleBuf[64];
    wchar_t footerBuf[160];

    swprintf(curHzBuf, 64, L"%.0f Hz", g_stats.currentHz);
    if (g_stats.currentHz > 0.0)
        swprintf(curMsBuf, 64, L"Interval: %.3f ms", 1000.0 / g_stats.currentHz);
    else
        swprintf(curMsBuf, 64, L"Interval: -- ms");

    swprintf(peakHzBuf, 64, L"%.0f Hz", g_stats.peakHz);
    if (g_stats.peakHz > 0.0)
        swprintf(peakMsBuf, 64, L"Min Interval: %.3f ms", 1000.0 / g_stats.peakHz);
    else
        swprintf(peakMsBuf, 64, L"Min Interval: -- ms");

    swprintf(avgHzBuf, 64, L"%.0f Hz", g_stats.avgHz);
    if (g_stats.avgHz > 0.0)
        swprintf(avgMsBuf, 64, L"Avg Interval: %.3f ms", g_stats.dtMeanMs);
    else
        swprintf(avgMsBuf, 64, L"Avg Interval: -- ms");

    double sd = g_stats.GetJitterSdMs();
    if (g_stats.validDtCount > 1)
        swprintf(jitterBuf, 64, L"%.3f ms", sd);
    else
        swprintf(jitterBuf, 64, L"-- ms");
    swprintf(sampleBuf, 64, L"Samples: %lld", g_stats.totalSamples);

    // 2x2 metric card layout
    int margin = 24;
    int gap = 16;
    int cardW = (w - margin * 2 - gap) / 2;
    int cardH = 114;
    int topY = 92;

    RECT r1 = { margin, topY, margin + cardW, topY + cardH };
    RECT r2 = { margin + cardW + gap, topY, margin + cardW * 2 + gap, topY + cardH };
    RECT r3 = { margin, topY + cardH + gap, margin + cardW, topY + cardH * 2 + gap };
    RECT r4 = { margin + cardW + gap, topY + cardH + gap, margin + cardW * 2 + gap, topY + cardH * 2 + gap };

    DrawMetricCard(memDC, r1, L"CURRENT POLLING RATE", curHzBuf, curMsBuf, true);
    DrawMetricCard(memDC, r2, L"PEAK POLLING RATE", peakHzBuf, peakMsBuf, false);
    DrawMetricCard(memDC, r3, L"AVERAGE POLLING RATE", avgHzBuf, avgMsBuf, false);
    DrawMetricCard(memDC, r4, L"INTERVAL JITTER (SD)", jitterBuf, sampleBuf, false);

    // Footer status
    swprintf(
        footerBuf, 160,
        L"Backend: GetRawInputBuffer + QPC | Max Batch: %u | Supports 125-8000 Hz | %s",
        g_stats.maxBatchSize, APP_VERSION
    );
    SelectObject(memDC, g_fontMono);
    SetTextColor(memDC, RGB(100, 116, 139));
    RECT rFooter = { 24, h - 34, w - 24, h - 12 };
    DrawTextW(memDC, footerBuf, -1, &rFooter, DT_LEFT | DT_SINGLELINE);

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);

    EndPaint(hwnd, &ps);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_stats.Init();
        RegisterMouseRawInput(hwnd);
        SetTimer(hwnd, TIMER_UI_REFRESH, 50, nullptr); // 20 FPS UI refresh

        g_fontTitle = CreateFontW(24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_fontBig = CreateFontW(34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
        g_fontLabel = CreateFontW(15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_fontMono = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

        g_resetBtn = CreateWindowW(
            L"BUTTON", L"Reset",
            WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            560, 22, 90, 34,
            hwnd, reinterpret_cast<HMENU>(ID_BTN_RESET),
            reinterpret_cast<LPCREATESTRUCT>(lParam)->hInstance, nullptr
        );
        SendMessageW(g_resetBtn, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontLabel), TRUE);
        return 0;
    }

    case WM_SIZE: {
        if (g_resetBtn) {
            int w = LOWORD(lParam);
            MoveWindow(g_resetBtn, w - 114, 22, 90, 34, TRUE);
        }
        return 0;
    }

    case WM_INPUT: {
        UINT motionCount = 0;

        // 1. Read the triggering WM_INPUT packet
        UINT dwSize = 0;
        GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, nullptr, &dwSize, sizeof(RAWINPUTHEADER));
        if (dwSize > 0 && dwSize <= 128) {
            alignas(8) BYTE singleBuf[128];
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, singleBuf, &dwSize, sizeof(RAWINPUTHEADER)) == dwSize) {
                if (HasMouseMotion(reinterpret_cast<const RAWINPUT*>(singleBuf))) {
                    motionCount++;
                }
            }
        }

        // 2. Drain any additional queued WM_INPUT packets in batches via GetRawInputBuffer
        alignas(8) BYTE batchBuf[4096];
        while (true) {
            UINT cbSize = sizeof(batchBuf);
            UINT count = GetRawInputBuffer(reinterpret_cast<PRAWINPUT>(batchBuf), &cbSize, sizeof(RAWINPUTHEADER));
            if (count == 0 || count == static_cast<UINT>(-1)) {
                break;
            }

            PRAWINPUT ptr = reinterpret_cast<PRAWINPUT>(batchBuf);
            for (UINT i = 0; i < count; ++i) {
                if (HasMouseMotion(ptr)) {
                    motionCount++;
                }
                ptr = NEXTRAWINPUTBLOCK(ptr);
            }
        }

        if (motionCount > 0) {
            g_stats.OnMouseMotionBatch(motionCount);
        }

        // Call DefWindowProcW so Windows performs required WM_INPUT cleanup
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    case WM_TIMER: {
        if (wParam == TIMER_UI_REFRESH) {
            g_stats.CheckIdle();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_COMMAND: {
        if (LOWORD(wParam) == ID_BTN_RESET) {
            g_stats.Reset();
            SetFocus(hwnd); // Return keyboard focus to main window
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_KEYDOWN: {
        if (wParam == 'R' || wParam == VK_SPACE) {
            g_stats.Reset();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_ERASEBKGND:
        return 1; // Background is handled by double buffer

    case WM_PAINT:
        PaintWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_UI_REFRESH);
        DeleteObject(g_fontTitle);
        DeleteObject(g_fontBig);
        DeleteObject(g_fontLabel);
        DeleteObject(g_fontMono);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    // Enable DPI awareness for crisp fonts on scaled displays
    SetProcessDPIAware();

    const wchar_t CLASS_NAME[] = L"MousePollingRateTesterClass";
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_CROSS);

    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"Mouse Polling Rate Tester v1.1.0",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 720, 410,
        nullptr, nullptr, hInstance, nullptr
    );

    if (!hwnd) return 0;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}