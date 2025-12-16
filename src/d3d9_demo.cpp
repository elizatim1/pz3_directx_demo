#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <DirectXMath.h>

#include <cstdint>
#include <string>

#pragma comment(lib, "d3d9.lib")

using namespace DirectX;

static IDirect3D9* g_d3d = nullptr;
static IDirect3DDevice9* g_dev = nullptr;

static float g_angle = 0.0f;

struct Vertex {
    float x, y, z;
    float nx, ny, nz;
    DWORD diffuse;
};
static constexpr DWORD FVF = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE;

static void SafeRelease(IUnknown*& p) {
    if (p) { p->Release(); p = nullptr; }
}

static void Fail(HWND hWnd, const wchar_t* msg, HRESULT hr) {
    wchar_t buf[512];
    wsprintfW(buf, L"%s\nHRESULT=0x%08X", msg, (unsigned)hr);
    MessageBoxW(hWnd, buf, L"ПЗ3 Direct3D9 — помилка", MB_ICONERROR);
}

static D3DMATRIX ToD3D(const XMMATRIX& m) {
    XMFLOAT4X4 f{};
    XMStoreFloat4x4(&f, m);
    D3DMATRIX out{};
    out._11 = f._11; out._12 = f._12; out._13 = f._13; out._14 = f._14;
    out._21 = f._21; out._22 = f._22; out._23 = f._23; out._24 = f._24;
    out._31 = f._31; out._32 = f._32; out._33 = f._33; out._34 = f._34;
    out._41 = f._41; out._42 = f._42; out._43 = f._43; out._44 = f._44;
    return out;
}

static bool InitD3D(HWND hWnd) {
    g_d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!g_d3d) {
        MessageBoxW(hWnd, L"Direct3DCreate9 failed", L"ПЗ3 Direct3D9", MB_ICONERROR);
        return false;
    }

    D3DPRESENT_PARAMETERS pp{};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;
    pp.EnableAutoDepthStencil = TRUE;
    pp.AutoDepthStencilFormat = D3DFMT_D16;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;

    HRESULT hr = g_d3d->CreateDevice(
        D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd,
        D3DCREATE_HARDWARE_VERTEXPROCESSING,
        &pp, &g_dev
    );

    if (FAILED(hr)) {
        hr = g_d3d->CreateDevice(
            D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd,
            D3DCREATE_SOFTWARE_VERTEXPROCESSING,
            &pp, &g_dev
        );
    }

    if (FAILED(hr)) {
        Fail(hWnd, L"CreateDevice failed", hr);
        return false;
    }

    g_dev->SetFVF(FVF);

    g_dev->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_dev->SetRenderState(D3DRS_LIGHTING, TRUE);
    g_dev->SetRenderState(D3DRS_NORMALIZENORMALS, TRUE);

    g_dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

    g_dev->SetRenderState(D3DRS_AMBIENT, D3DCOLOR_XRGB(60, 60, 60));

    g_dev->SetRenderState(D3DRS_COLORVERTEX, TRUE);
    g_dev->SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
    g_dev->SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);

    g_dev->SetRenderState(D3DRS_SPECULARENABLE, TRUE);
    g_dev->SetRenderState(D3DRS_LOCALVIEWER, TRUE);

    D3DMATERIAL9 mtl{};
    mtl.Diffuse = D3DCOLORVALUE{ 1, 1, 1, 1 };
    mtl.Ambient = D3DCOLORVALUE{ 1, 1, 1, 1 };
    mtl.Specular = D3DCOLORVALUE{ 0.8f, 0.8f, 0.8f, 1 };
    mtl.Power = 24.0f;
    g_dev->SetMaterial(&mtl);

    D3DLIGHT9 light{};
    light.Type = D3DLIGHT_DIRECTIONAL;
    light.Direction = D3DVECTOR{ 0.3f, -0.6f, 0.8f };
    light.Diffuse = D3DCOLORVALUE{ 1, 1, 1, 1 };
    light.Ambient = D3DCOLORVALUE{ 0.25f, 0.25f, 0.25f, 1 };
    light.Specular = D3DCOLORVALUE{ 0.8f, 0.8f, 0.8f, 1 };

    g_dev->SetLight(0, &light);
    g_dev->LightEnable(0, TRUE);

    return true;
}

static void BuildCube(Vertex out[36]) {
    const DWORD c1 = 0xFFFFA000;
    const DWORD c2 = 0xFF00A0FF;

    auto V = [](float x, float y, float z, float nx, float ny, float nz, DWORD c)->Vertex {
        return Vertex{ x,y,z,nx,ny,nz,c };
        };

    int i = 0;

    // +Z face (front)
    out[i++] = V(-1, -1, 1, 0, 0, 1, c1);
    out[i++] = V(-1, 1, 1, 0, 0, 1, c1);
    out[i++] = V(1, 1, 1, 0, 0, 1, c1);
    out[i++] = V(-1, -1, 1, 0, 0, 1, c1);
    out[i++] = V(1, 1, 1, 0, 0, 1, c1);
    out[i++] = V(1, -1, 1, 0, 0, 1, c1);

    // -Z face (back)
    out[i++] = V(1, -1, -1, 0, 0, -1, c2);
    out[i++] = V(1, 1, -1, 0, 0, -1, c2);
    out[i++] = V(-1, 1, -1, 0, 0, -1, c2);
    out[i++] = V(1, -1, -1, 0, 0, -1, c2);
    out[i++] = V(-1, 1, -1, 0, 0, -1, c2);
    out[i++] = V(-1, -1, -1, 0, 0, -1, c2);

    // +X face (right)
    out[i++] = V(1, -1, 1, 1, 0, 0, c1);
    out[i++] = V(1, 1, 1, 1, 0, 0, c1);
    out[i++] = V(1, 1, -1, 1, 0, 0, c1);
    out[i++] = V(1, -1, 1, 1, 0, 0, c1);
    out[i++] = V(1, 1, -1, 1, 0, 0, c1);
    out[i++] = V(1, -1, -1, 1, 0, 0, c1);

    // -X face (left)
    out[i++] = V(-1, -1, -1, -1, 0, 0, c2);
    out[i++] = V(-1, 1, -1, -1, 0, 0, c2);
    out[i++] = V(-1, 1, 1, -1, 0, 0, c2);
    out[i++] = V(-1, -1, -1, -1, 0, 0, c2);
    out[i++] = V(-1, 1, 1, -1, 0, 0, c2);
    out[i++] = V(-1, -1, 1, -1, 0, 0, c2);

    // +Y face (top)
    out[i++] = V(-1, 1, 1, 0, 1, 0, c1);
    out[i++] = V(-1, 1, -1, 0, 1, 0, c1);
    out[i++] = V(1, 1, -1, 0, 1, 0, c1);
    out[i++] = V(-1, 1, 1, 0, 1, 0, c1);
    out[i++] = V(1, 1, -1, 0, 1, 0, c1);
    out[i++] = V(1, 1, 1, 0, 1, 0, c1);

    // -Y face (bottom)
    out[i++] = V(-1, -1, -1, 0, -1, 0, c2);
    out[i++] = V(-1, -1, 1, 0, -1, 0, c2);
    out[i++] = V(1, -1, 1, 0, -1, 0, c2);
    out[i++] = V(-1, -1, -1, 0, -1, 0, c2);
    out[i++] = V(1, -1, 1, 0, -1, 0, c2);
    out[i++] = V(1, -1, -1, 0, -1, 0, c2);
}

static void Render(HWND hWnd) {
    if (!g_dev) return;

    RECT rc{};
    GetClientRect(hWnd, &rc);
    const float w = float(rc.right - rc.left);
    const float h = float(rc.bottom - rc.top);
    const float aspect = (h > 0) ? (w / h) : 1.0f;

    g_angle += 0.01f;

    XMMATRIX world = XMMatrixRotationY(g_angle) * XMMatrixRotationX(g_angle * 0.7f);
    XMMATRIX view = XMMatrixLookAtLH(
        XMVectorSet(0, 2.3f, -5.0f, 1),
        XMVectorSet(0, 0, 0, 1),
        XMVectorSet(0, 1, 0, 0)
    );
    XMMATRIX proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(60.0f), aspect, 0.1f, 100.0f);

    D3DMATRIX mWorld = ToD3D(world);
    D3DMATRIX mView = ToD3D(view);
    D3DMATRIX mProj = ToD3D(proj);

    g_dev->SetTransform(D3DTS_WORLD, &mWorld);
    g_dev->SetTransform(D3DTS_VIEW, &mView);
    g_dev->SetTransform(D3DTS_PROJECTION, &mProj);

    g_dev->Clear(0, nullptr,
        D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER,
        D3DCOLOR_XRGB(10, 40, 80), 1.0f, 0);

    if (SUCCEEDED(g_dev->BeginScene())) {
        Vertex cube[36];
        BuildCube(cube);

        g_dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 12, cube, sizeof(Vertex));

        g_dev->EndScene();
    }

    g_dev->Present(nullptr, nullptr, nullptr, nullptr);
}

static void ShutdownD3D() {
    SafeRelease((IUnknown*&)g_dev);
    SafeRelease((IUnknown*&)g_d3d);
}

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) { PostQuitMessage(0); return 0; }
        return 0;
    case WM_DESTROY:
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
    wc.lpszClassName = L"PZ3_D3D9_CLASS";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    HWND hWnd = CreateWindowExW(
        0, wc.lpszClassName, L"ПЗ3 Direct3D9 cube",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1000, 700,
        nullptr, nullptr, hInst, nullptr
    );

    ShowWindow(hWnd, SW_SHOW);
    UpdateWindow(hWnd);

    if (!InitD3D(hWnd)) {
        ShutdownD3D();
        return 1;
    }

    MSG msg{};
    while (true) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                ShutdownD3D();
                return (int)msg.wParam;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Render(hWnd);
        Sleep(10);
    }
}
