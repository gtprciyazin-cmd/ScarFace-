#include "overlay.hpp"
#include "bypass/obfuscate.hpp"
#include "bypass/evasion.hpp"
#include <dxgi1_2.h>
#include <stdexcept>

// ImGui headers
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "ole32.lib")

// Obfuscated window/class names — not plain strings in .rdata
static constexpr auto kClassNameXS = XS("wnd_host_drv_v2");  // masked class name
static constexpr auto kWindowTitleXS = XS("Windows Desktop Host");  // neutral title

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

    WNDCLASSEXW wc{ .cbSize = sizeof(wc), .lpfnWndProc = overlay_wndproc,
                    .hInstance = hinstance, .lpszClassName = kClassName };
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
        WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,  // WS_EX_TOOLWINDOW: hidden from taskbar/Alt+Tab
        kClassName, L"Windows Desktop Host",   // neutral title
        WS_POPUP,
        r.left, r.top, width_, height_,
        nullptr, nullptr, hinstance, nullptr);
    if (!hwnd_) return false;

    // Hide from screen capture (OBS, game bar, VAC window scan)
    bypass::cloak_window(hwnd_);

    // Per-pixel alpha: DWM composites our transparent backbuffer.
    SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);

    if (!create_device()) { destroy(); return false; }

    ShowWindow(hwnd_, SW_SHOW);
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
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width       = static_cast<UINT>(width_);
    sd.Height      = static_cast<UINT>(height_);
    sd.Format      = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.SampleDesc.Count = 1;
    sd.SwapEffect  = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.AlphaMode   = DXGI_ALPHA_MODE_PREMULTIPLIED;

    D3D_FEATURE_LEVEL feature_level;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                                   nullptr, 0, D3D11_SDK_VERSION,
                                   &device_, &feature_level, &ctx_);
    if (FAILED(hr)) return false;

    IDXGIDevice* dxgi_device{};
    device_->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi_device));
    IDXGIAdapter* adapter{};
    dxgi_device->GetAdapter(&adapter);
    IDXGIFactory2* factory{};
    adapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&factory));
    dxgi_device->Release(); adapter->Release();

    hr = factory->CreateSwapChainForHwnd(device_, hwnd_, &sd, nullptr, nullptr, &swap_chain_);
    factory->Release();
    if (FAILED(hr)) return false;

    // Build RTV
    ID3D11Texture2D* back_buf{};
    swap_chain_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back_buf));
    device_->CreateRenderTargetView(back_buf, nullptr, &rtv_);
    back_buf->Release();

    // Alpha blending
    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0] = {
        TRUE,
        D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD,
        D3D11_BLEND_ONE,       D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD,
        D3D11_COLOR_WRITE_ENABLE_ALL
    };
    device_->CreateBlendState(&bd, &blend_state_);
    return true;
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
    swap_chain_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back_buf));
    device_->CreateRenderTargetView(back_buf, nullptr, &rtv_);
    back_buf->Release();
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
    int w = r.right - r.left;
    int h = r.bottom - r.top;
    SetWindowPos(hwnd_, HWND_TOPMOST, r.left, r.top, w, h, SWP_NOACTIVATE);
    if (w != width_ || h != height_) resize(w, h);
}

void Overlay::begin_frame() {
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    // Clear to fully transparent
    float clear[4]{ 0.f, 0.f, 0.f, 0.f };
    ctx_->OMSetRenderTargets(1, &rtv_, nullptr);
    ctx_->ClearRenderTargetView(rtv_, clear);
    float blend_factor[4]{};
    ctx_->OMSetBlendState(blend_state_, blend_factor, 0xFFFFFFFF);
}

void Overlay::end_frame() {
    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    swap_chain_->Present(1, 0);
}
