#pragma once
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <string>

// DX11 transparent overlay window.
// Creates a layered WS_POPUP window, initialises D3D11, and sets up ImGui.
// Call begin_frame() / end_frame() each tick.
class Overlay {
public:
    Overlay()  = default;
    ~Overlay() { destroy(); }

    Overlay(const Overlay&)            = delete;
    Overlay& operator=(const Overlay&) = delete;

    // target_hwnd: the game window to overlay.
    bool create(HWND target_hwnd, HINSTANCE hinstance);
    void destroy();

    // Pump the Win32 message queue; returns false when the user closes the overlay.
    bool poll_events();

    // Synchronise overlay position/size with the game window.
    void sync_to_target();

    void begin_frame();
    void end_frame();

    [[nodiscard]] float              width()   const { return static_cast<float>(width_);  }
    [[nodiscard]] float              height()  const { return static_cast<float>(height_); }
    [[nodiscard]] bool               valid()   const { return hwnd_ && device_; }
    [[nodiscard]] HWND               hwnd()    const { return hwnd_; }
    [[nodiscard]] HWND               target()  const { return target_; }
    [[nodiscard]] ID3D11Device*      device()  const { return device_; }
    [[nodiscard]] ID3D11DeviceContext* ctx()   const { return ctx_; }

private:
    bool create_device();
    void destroy_device();
    void resize(int w, int h);

    HWND   hwnd_{};
    HWND   target_{};
    int    width_{}, height_{};

    ID3D11Device*           device_{};
    ID3D11DeviceContext*    ctx_{};
    IDXGISwapChain1*        swap_chain_{};
    ID3D11RenderTargetView* rtv_{};
    ID3D11BlendState*       blend_state_{};
};
