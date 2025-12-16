#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ddraw.h>

#include <cstdint>
#include <string>
#include <vector>

#pragma comment(lib, "ddraw.lib")
#pragma comment(lib, "dxguid.lib")

// ------------------------------
// Simple DirectDraw7 demo for PZ3:
// - Init DirectDraw in fullscreen (1024x768x32)
// - Create primary surface + back buffer (Flip chain)
// - Load BMP into an offscreen surface (auto-find assets/test.bmp)
// - Show BltFast, Blt (scaling), color fill rectangles, line drawing via Lock
// ------------------------------

static constexpr int kWidth = 1024;
static constexpr int kHeight = 768;

static IDirectDraw7* g_dd = nullptr;
static IDirectDrawSurface7* g_primary = nullptr;
static IDirectDrawSurface7* g_back = nullptr;
static IDirectDrawSurface7* g_image = nullptr;

static int g_imgW = 0;
static int g_imgH = 0;

static void SafeRelease(IUnknown*& p) {
    if (p) { p->Release(); p = nullptr; }
}

static void Fail(HWND hWnd, const wchar_t* msg, HRESULT hr) {
    wchar_t buf[512];
    wsprintfW(buf, L"%s\nHRESULT=0x%08X", msg, (unsigned)hr);
    MessageBoxW(hWnd, buf, L"ПЗ3 DirectDraw — помилка", MB_ICONERROR);
}

static bool FileExists(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring GetExeDir() {
    wchar_t buf[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L"";
    std::wstring p(buf);

    // remove filename
    size_t pos = p.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return L"";
    return p.substr(0, pos);
}

static std::wstring GetCwd() {
    wchar_t buf[MAX_PATH]{};
    DWORD n = GetCurrentDirectoryW(MAX_PATH, buf);
    if (n == 0 || n >= MAX_PATH) return L"";
    return std::wstring(buf);
}

static std::wstring JoinPath(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    wchar_t last = a.back();
    if (last == L'\\' || last == L'/') return a + b;
    return a + L"\\" + b;
}

// Try to find assets/test.bmp automatically regardless of VS working directory
static std::wstring FindTestBmpPath() {
    const std::wstring rel = L"assets\\test.bmp";

    // Candidate roots: CWD and EXE dir (and parents of EXE dir)
    std::vector<std::wstring> roots;
    roots.push_back(GetCwd());
    roots.push_back(GetExeDir());
    roots.push_back(JoinPath(GetExeDir(), L".."));
    roots.push_back(JoinPath(GetExeDir(), L"..\\.."));
    roots.push_back(JoinPath(GetExeDir(), L"..\\..\\.."));

    // Also try plain relative
    std::vector<std::wstring> candidates;
    candidates.push_back(rel);
    candidates.push_back(L".\\assets\\test.bmp");

    for (const auto& r : roots) {
        if (r.empty()) continue;
        candidates.push_back(JoinPath(r, rel));
    }

    for (const auto& c : candidates) {
        if (FileExists(c)) return c;
    }
    return L"";
}

static IDirectDrawSurface7* LoadBMPToSurface(HWND hWnd, const wchar_t* filename, IDirectDraw7* dd, int& outW, int& outH) {
    outW = outH = 0;

    HBITMAP hbmp = (HBITMAP)LoadImageW(
        nullptr, filename, IMAGE_BITMAP, 0, 0,
        LR_LOADFROMFILE | LR_CREATEDIBSECTION
    );
    if (!hbmp) {
        wchar_t msg[1024];
        wsprintfW(msg, L"Не вдалося завантажити BMP:\n%s", filename);
        MessageBoxW(hWnd, msg, L"ПЗ3 DirectDraw", MB_ICONWARNING);
        return nullptr;
    }

    BITMAP bm{};
    GetObjectW(hbmp, sizeof(bm), &bm);
    outW = bm.bmWidth;
    outH = bm.bmHeight;

    DDSURFACEDESC2 ddsd{};
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    ddsd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    ddsd.dwWidth = (DWORD)outW;
    ddsd.dwHeight = (DWORD)outH;

    IDirectDrawSurface7* surf = nullptr;
    HRESULT hr = dd->CreateSurface(&ddsd, &surf, nullptr);
    if (FAILED(hr)) {
        DeleteObject(hbmp);
        Fail(hWnd, L"CreateSurface (image) failed", hr);
        return nullptr;
    }

    // Copy bitmap pixels to surface using GDI
    HDC hdcSurf = nullptr;
    hr = surf->GetDC(&hdcSurf);
    if (FAILED(hr)) {
        DeleteObject(hbmp);
        SafeRelease((IUnknown*&)surf);
        Fail(hWnd, L"GetDC (surface) failed", hr);
        return nullptr;
    }

    HDC hdcMem = CreateCompatibleDC(hdcSurf);
    HGDIOBJ old = SelectObject(hdcMem, hbmp);

    BitBlt(hdcSurf, 0, 0, outW, outH, hdcMem, 0, 0, SRCCOPY);

    SelectObject(hdcMem, old);
    DeleteDC(hdcMem);

    surf->ReleaseDC(hdcSurf);
    DeleteObject(hbmp);

    return surf;
}

static bool InitDirectDraw(HWND hWnd) {
    HRESULT hr = DirectDrawCreateEx(nullptr, (void**)&g_dd, IID_IDirectDraw7, nullptr);
    if (FAILED(hr)) { Fail(hWnd, L"DirectDrawCreateEx failed", hr); return false; }

    hr = g_dd->SetCooperativeLevel(hWnd, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT);
    if (FAILED(hr)) { Fail(hWnd, L"SetCooperativeLevel failed", hr); return false; }

    hr = g_dd->SetDisplayMode(kWidth, kHeight, 32, 0, 0);
    if (FAILED(hr)) { Fail(hWnd, L"SetDisplayMode failed", hr); return false; }

    // Primary surface with 1 back buffer (Flip chain)
    DDSURFACEDESC2 ddsd{};
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    ddsd.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    ddsd.dwBackBufferCount = 1;

    hr = g_dd->CreateSurface(&ddsd, &g_primary, nullptr);
    if (FAILED(hr)) { Fail(hWnd, L"CreateSurface (primary) failed", hr); return false; }

    DDSCAPS2 caps{};
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    hr = g_primary->GetAttachedSurface(&caps, &g_back);
    if (FAILED(hr)) { Fail(hWnd, L"GetAttachedSurface (backbuffer) failed", hr); return false; }

    // Load image surface (AUTO-FIND)
    std::wstring bmpPath = FindTestBmpPath();
    if (!bmpPath.empty()) {
        g_image = LoadBMPToSurface(hWnd, bmpPath.c_str(), g_dd, g_imgW, g_imgH);

        if (g_image) {
            wchar_t ok[1024];
            wsprintfW(ok, L"BMP завантажено:\n%s", bmpPath.c_str());
            // Uncomment if you want confirmation
            // MessageBoxW(hWnd, ok, L"ПЗ3 DirectDraw", MB_OK);
        }
    }
    else {
        // Not fatal: demo still works without picture
        std::wstring hint =
            L"Не вдалося знайти assets\\test.bmp автоматично.\n\n"
            L"Порада: переконайся, що існує файл:\n"
            L"  <корінь_проєкту>\\assets\\test.bmp\n\n"
            L"Або вистав Working Directory у VS на корінь проєкту.";
        MessageBoxW(hWnd, hint.c_str(), L"ПЗ3 DirectDraw", MB_ICONWARNING);
        g_imgW = g_imgH = 0;
    }

    return true;
}

static void ShutdownDirectDraw() {
    SafeRelease((IUnknown*&)g_image);
    SafeRelease((IUnknown*&)g_back);
    SafeRelease((IUnknown*&)g_primary);
    if (g_dd) {
        g_dd->RestoreDisplayMode();
    }
    SafeRelease((IUnknown*&)g_dd);
}

static void ColorFill(IDirectDrawSurface7* surf, const RECT& r, DWORD colorXRGB) {
    DDBLTFX fx{};
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = colorXRGB; // for 32-bit XRGB mode
    surf->Blt((LPRECT)&r, nullptr, nullptr, DDBLT_COLORFILL | DDBLT_WAIT, &fx);
}

static void PutPixel32(uint8_t* base, LONG pitch, int x, int y, uint32_t color) {
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return;
    uint32_t* row = (uint32_t*)(base + y * pitch);
    row[x] = color;
}

static void DrawLineBresenham(IDirectDrawSurface7* surf, int x0, int y0, int x1, int y1, uint32_t colorXRGB) {
    DDSURFACEDESC2 desc{};
    desc.dwSize = sizeof(desc);
    if (FAILED(surf->Lock(nullptr, &desc, DDLOCK_WAIT, nullptr))) return;

    uint8_t* base = (uint8_t*)desc.lpSurface;
    const int dx = abs(x1 - x0);
    const int dy = abs(y1 - y0);
    const int sx = (x0 < x1) ? 1 : -1;
    const int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    while (true) {
        PutPixel32(base, desc.lPitch, x0, y0, colorXRGB);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }

    surf->Unlock(nullptr);
}

static void DrawTextOnSurface(IDirectDrawSurface7* surf, const wchar_t* text, int x, int y) {
    HDC hdc = nullptr;
    if (FAILED(surf->GetDC(&hdc))) return;
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutW(hdc, x, y, text, (int)wcslen(text));
    surf->ReleaseDC(hdc);
}

static void RenderFrame() {
    // 1) Background
    RECT full{ 0, 0, kWidth, kHeight };
    ColorFill(g_back, full, 0x00101010);

    // 2) Show loaded BMP using BltFast (no scaling)
    if (g_image && g_imgW > 0 && g_imgH > 0) {
        g_back->BltFast(10, 10, g_image, nullptr, DDBLTFAST_WAIT);

        // 3) Scaling example using Blt (stretch to a rectangle)
        RECT dst{ kWidth - 320, 10, kWidth - 10, 320 };
        g_back->Blt(&dst, g_image, nullptr, DDBLT_WAIT, nullptr);
    }
    else {
        DrawTextOnSurface(g_back, L"(BMP не завантажено — працює демо без картинки)", 20, 20);
    }

    // 4) Color fill rectangles
    RECT r1{ 50, 380, 350, 520 };
    RECT r2{ 80, 420, 320, 490 };
    ColorFill(g_back, r1, 0x003030A0);
    ColorFill(g_back, r2, 0x00A03030);

    // 5) Line drawing (Bresenham) via Lock/Unlock
    DrawLineBresenham(g_back, 0, 0, kWidth - 1, kHeight - 1, 0x0000FF00);
    DrawLineBresenham(g_back, kWidth - 1, 0, 0, kHeight - 1, 0x00FF00FF);
    DrawLineBresenham(g_back, 0, kHeight / 2, kWidth - 1, kHeight / 2, 0x00FFFF00);

    // 6) Text overlay
    DrawTextOnSurface(g_back, L"ПЗ3 DirectDraw7: BltFast / Blt (scale) / ColorFill / Line / Flip. Esc - вихід", 20, kHeight - 30);

    // 7) Flip: show back buffer
    g_primary->Flip(nullptr, DDFLIP_WAIT);
}

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) { PostQuitMessage(0); return 0; }
        return 0;
    case WM_CLOSE:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"PZ3_DDRAW_CLASS";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    HWND hWnd = CreateWindowExW(
        0, wc.lpszClassName, L"ПЗ3 DirectDraw",
        WS_POPUP, 0, 0, kWidth, kHeight,
        nullptr, nullptr, hInst, nullptr
    );

    ShowWindow(hWnd, SW_SHOW);
    UpdateWindow(hWnd);

    if (!InitDirectDraw(hWnd)) {
        ShutdownDirectDraw();
        return 1;
    }

    MSG msg{};
    while (true) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                ShutdownDirectDraw();
                return (int)msg.wParam;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        RenderFrame();
        Sleep(10);
    }
}
