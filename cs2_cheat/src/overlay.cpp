#include "overlay.hpp"
#include "bypass/obfuscate.hpp"
#include "bypass/evasion.hpp"
#include <d3d11.h>
#include <stdexcept>

// ImGui headers
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "ole32.lib")

// LWA_COLORKEY: pixels rendered as this exact color become transparent.
// Using magenta #FF00FF — game/menu UI should never produce this.
static constexpr COLORREF kColorKey = RGB(255, 0, 255);
// D3D clears to [R,G,B,A] in 0-1 range. Magenta = {1,0,1,1}.
static constexpr float kClearColor[4]{ 1.f, 0.f, 1.f, 1.f };

// Obfuscated window/class names
static constexpr wchar_t kClassName[] = L"wnd_host_drv_v2";

static LRESULT CALLBACK overlay_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return 1;
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool Overlay::create(HWND target_hwnd, HINSTANCE hinstance) {
    target_ = target_hwnd;

    RECT r{};
    GetWindowRect(target_, &r);
    width_  = r.right  - r.left;
    height_ = r.bottom - r.top;

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = overlay_wndproc;
    wc.hInstance     = hinstance;
    wc.lpszClassName = kClassName;
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
        WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        kClassName, L"Windows Desktop Host",
        WS_POPUP,
        r.left, r.top, width_, height_,
        nullptr, nullptr, hinstance, nullptr);
    if (!hwnd_) return false;

    // LWA_COLORKEY: magenta pixels are fully transparent.
    // No DXGI_ALPHA_MODE_PREMULTIPLIED needed — simpler and works on all GPUs.
    SetLayeredWindowAttributes(hwnd_, kColorKey, 0, LWA_COLORKEY);

    // Hide from screen capture
    bypass::cloak_window(hwnd_);

    if (!create_device()) { destroy(); return false; }

    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    UpdateWindow(hwnd_);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui::GetIO().IniFilename = nullptr;

    ImGui_ImplWin32_Init(hwnd_);
    ImGui_ImplDX11_Init(device_, ctx_);
    return true;
}

bool Overlay::create_device() {
    // Use the classic D3D11CreateDeviceAndSwapChain — no DXGI 1.2 alpha modes.
    // Windowed = TRUE, standard BGRA format. LWA_COLORKEY handles transparency.
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferDesc.Width             = static_cast<UINT>(width_);
    sd.BufferDesc.Height            = static_cast<UINT>(height_);
    sd.BufferDesc.Format            = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator   = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.SampleDesc.Count   = 1;
    sd.SampleDesc.Quality = 0;
    sd.BufferUsage  = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount  = 2;
    sd.OutputWindow = hwnd_;
    sd.Windowed     = TRUE;
    sd.SwapEffect   = DXGI_SWAP_EFFECT_DISCARD;
    sd.Flags        = 0;

    static const D3D_FEATURE_LEVEL kLevels[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0,
    };
    D3D_FEATURE_LEVEL feature_level{};

    IDXGISwapChain* sc{};
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        kLevels, _countof(kLevels), D3D11_SDK_VERSION,
        &sd, &sc, &device_, &feature_level, &ctx_);

    if (FAILED(hr)) {
        // WARP fallback (software rasteriser)
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            kLevels, _countof(kLevels), D3D11_SDK_VERSION,
            &sd, &sc, &device_, &feature_level, &ctx_);
        if (FAILED(hr)) return false;
    }
    swap_chain_ = sc;

    // Build the render target view
    ID3D11Texture2D* back_buf{};
    swap_chain_->GetBuffer(0, __uuidof(ID3D11Texture2D),
                           reinterpret_cast<void**>(&back_buf));
    if (!back_buf) { swap_chain_->Release(); swap_chain_ = nullptr; return false; }
    device_->CreateRenderTargetView(back_buf, nullptr, &rtv_);
    back_buf->Release();

    // Standard src-alpha blend — ImGui outputs straight alpha; this is correct.
    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0] = {
        TRUE,
        D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD,
        D3D11_BLEND_ONE,       D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD,
        D3D11_COLOR_WRITE_ENABLE_ALL
    };
    device_->CreateBlendState(&bd, &blend_state_);

    return rtv_ && blend_state_;
}

void Overlay::destroy_device() {
    if (blend_state_) { blend_state_->Release(); blend_state_ = nullptr; }
    if (rtv_)         { rtv_->Release();         rtv_         = nullptr; }
    if (swap_chain_)  { swap_chain_->Release();  swap_chain_  = nullptr; }
    if (ctx_)         { ctx_->Release();         ctx_         = nullptr; }
    if (device_)      { device_->Release();      device_      = nullptr; }
}

void Overlay::resize(int w, int h) {
    if (!swap_chain_) return;
    if (rtv_) { rtv_->Release(); rtv_ = nullptr; }
    swap_chain_->ResizeBuffers(2, static_cast<UINT>(w), static_cast<UINT>(h),
                               DXGI_FORMAT_B8G8R8A8_UNORM, 0);
    ID3D11Texture2D* back_buf{};
    swap_chain_->GetBuffer(0, __uuidof(ID3D11Texture2D),
                           reinterpret_cast<void**>(&back_buf));
    if (back_buf) {
        device_->CreateRenderTargetView(back_buf, nullptr, &rtv_);
        back_buf->Release();
    }
    width_ = w; height_ = h;
}

void Overlay::destroy() {
    if (device_) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        destroy_device();
    }
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
    UnregisterClassW(kClassName, GetModuleHandleW(nullptr));
}

bool Overlay::poll_events() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (msg.message == WM_QUIT) return false;
    }
    return true;
}

void Overlay::sync_to_target() {
    if (!target_ || !hwnd_) return;
    RECT r{};
    GetWindowRect(target_, &r);
    int w = r.right  - r.left;
    int h = r.bottom - r.top;
    SetWindowPos(hwnd_, HWND_TOPMOST, r.left, r.top, w, h, SWP_NOACTIVATE);
    if (w != width_ || h != height_) resize(w, h);
}

void Overlay::begin_frame() {
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    // Clear to magenta — LWA_COLORKEY makes these pixels transparent.
    // Any pixel ImGui draws will cover this and become visible.
    ctx_->OMSetRenderTargets(1, &rtv_, nullptr);
    ctx_->ClearRenderTargetView(rtv_, kClearColor);
    float blend_factor[4]{};
    ctx_->OMSetBlendState(blend_state_, blend_factor, 0xFFFFFFFF);
}

void Overlay::end_frame() {
    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    swap_chain_->Present(1, 0);
}
