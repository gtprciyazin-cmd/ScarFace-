#pragma once
// Skin image cache: downloads preview images from Steam CDN, decodes with WIC,
// uploads to D3D11 as shader resource views, caches on disk under %TEMP%\sf_cache\.
// Usage:
//   TexCache::init(device, ctx);
//   ImTextureID tid = TexCache::get("AK-47 | Redline", url);
//   ImGui::Image(tid, {96, 96});
//
// get() is non-blocking: returns nullptr if the image is not ready yet,
// starts an async download on first call, and returns the texture once loaded.

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <wincodec.h>       // WIC – built-in Windows PNG/JPEG decoder
#include <winhttp.h>
#include <d3d11.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "winhttp.lib")

#include <string>
#include <unordered_map>
#include <mutex>
#include <thread>
#include <filesystem>

namespace TexCache {

struct Entry {
    ID3D11ShaderResourceView* srv  = nullptr; // null = pending
    bool                      done = false;   // true = loaded (or failed)
};

static ID3D11Device*           s_dev  = nullptr;
static ID3D11DeviceContext*    s_ctx  = nullptr;
static std::unordered_map<std::string, Entry> s_cache;
static std::mutex              s_mtx;
static std::filesystem::path   s_cache_dir;

inline void init(ID3D11Device* dev, ID3D11DeviceContext* ctx) {
    s_dev = dev; s_ctx = ctx;

    wchar_t tmp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp);
    s_cache_dir = std::filesystem::path(tmp) / L"sf_cache";
    std::filesystem::create_directories(s_cache_dir);
}

// Decode image bytes (PNG/JPEG) with WIC → RGBA32 → D3D11 texture
static ID3D11ShaderResourceView* load_from_bytes(const std::vector<uint8_t>& bytes) {
    if (!s_dev || bytes.empty()) return nullptr;

    IWICImagingFactory* wic = nullptr;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                     IID_IWICImagingFactory, reinterpret_cast<void**>(&wic));
    if (!wic) return nullptr;

    IWICStream* stream = nullptr;
    wic->CreateStream(&stream);
    stream->InitializeFromMemory(const_cast<uint8_t*>(bytes.data()),
                                 static_cast<DWORD>(bytes.size()));

    IWICBitmapDecoder* dec = nullptr;
    wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &dec);
    stream->Release();

    if (!dec) { wic->Release(); return nullptr; }

    IWICBitmapFrameDecode* frame = nullptr;
    dec->GetFrame(0, &frame);
    dec->Release();

    IWICFormatConverter* conv = nullptr;
    wic->CreateFormatConverter(&conv);
    conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA,
                     WICBitmapDitherTypeNone, nullptr, 0.0,
                     WICBitmapPaletteTypeMedianCut);
    frame->Release();
    wic->Release();

    UINT w{}, h{};
    conv->GetSize(&w, &h);
    if (w == 0 || h == 0) { conv->Release(); return nullptr; }

    std::vector<uint8_t> rgba(w * h * 4);
    conv->CopyPixels(nullptr, w * 4, static_cast<UINT>(rgba.size()), rgba.data());
    conv->Release();

    D3D11_TEXTURE2D_DESC td{};
    td.Width            = w;
    td.Height           = h;
    td.MipLevels        = 1;
    td.ArraySize        = 1;
    td.Format           = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage            = D3D11_USAGE_DEFAULT;
    td.BindFlags        = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA sd_data{};
    sd_data.pSysMem     = rgba.data();
    sd_data.SysMemPitch = w * 4;

    ID3D11Texture2D* tex = nullptr;
    s_dev->CreateTexture2D(&td, &sd_data, &tex);
    if (!tex) return nullptr;

    ID3D11ShaderResourceView* srv = nullptr;
    s_dev->CreateShaderResourceView(tex, nullptr, &srv);
    tex->Release();
    return srv;
}

// WinHTTP synchronous HTTPS download (runs in background thread)
static std::vector<uint8_t> http_get(const std::wstring& host, const std::wstring& path) {
    HINTERNET session = WinHttpOpen(L"Mozilla/5.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return {};

    HINTERNET conn = WinHttpConnect(session, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!conn) { WinHttpCloseHandle(session); return {}; }

    HINTERNET req = WinHttpOpenRequest(conn, L"GET", path.c_str(), nullptr,
                                       WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                       WINHTTP_FLAG_SECURE);
    if (!req) { WinHttpCloseHandle(conn); WinHttpCloseHandle(session); return {}; }

    if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        WinHttpCloseHandle(req); WinHttpCloseHandle(conn); WinHttpCloseHandle(session);
        return {};
    }
    WinHttpReceiveResponse(req, nullptr);

    std::vector<uint8_t> data;
    DWORD avail{}, read{};
    while (WinHttpQueryDataAvailable(req, &avail) && avail > 0) {
        size_t off = data.size();
        data.resize(off + avail);
        WinHttpReadData(req, data.data() + off, avail, &read);
        data.resize(off + read);
    }
    WinHttpCloseHandle(req);
    WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return data;
}

// Parse URL into host + path (simple, https:// only)
static bool parse_url(const std::string& url, std::wstring& host, std::wstring& path) {
    const std::string pfx = "https://";
    if (url.rfind(pfx, 0) != 0) return false;
    std::string rest = url.substr(pfx.size());
    auto slash = rest.find('/');
    if (slash == std::string::npos) return false;
    std::string h = rest.substr(0, slash);
    std::string p = rest.substr(slash);
    host.assign(h.begin(), h.end());
    path.assign(p.begin(), p.end());
    return true;
}

// Get texture for a skin. key = unique name (e.g. "AK-47 | Redline")
// url = Steam CDN URL (or empty to use disk cache only).
// Returns nullptr while loading; returns the SRV once ready.
inline ID3D11ShaderResourceView* get(const std::string& key, const std::string& url = {}) {
    std::lock_guard lock(s_mtx);
    auto it = s_cache.find(key);
    if (it != s_cache.end()) return it->second.srv;

    // Start a new entry
    s_cache[key] = {};

    // Determine disk cache path (sanitize filename)
    std::string safe_key = key;
    for (char& c : safe_key)
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?'
            || c == '"' || c == '<' || c == '>' || c == '|') c = '_';
    std::filesystem::path disk_path = s_cache_dir / (safe_key + ".png");
    std::string disk_path_str = disk_path.string();
    std::string url_copy = url;

    // Async load/download
    std::thread([key, url_copy, disk_path]() {
        std::vector<uint8_t> bytes;

        // 1) Try disk cache first
        if (std::filesystem::exists(disk_path)) {
            HANDLE f = CreateFileW(disk_path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                   nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (f != INVALID_HANDLE_VALUE) {
                DWORD sz = GetFileSize(f, nullptr);
                bytes.resize(sz);
                DWORD rd{};
                ReadFile(f, bytes.data(), sz, &rd, nullptr);
                CloseHandle(f);
                bytes.resize(rd);
            }
        }

        // 2) Download if disk cache miss and URL provided
        if (bytes.empty() && !url_copy.empty()) {
            std::wstring host, path;
            if (parse_url(url_copy, host, path)) {
                bytes = http_get(host, path);
                if (!bytes.empty()) {
                    // Save to disk cache
                    HANDLE f = CreateFileW(disk_path.c_str(), GENERIC_WRITE, 0,
                                           nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                    if (f != INVALID_HANDLE_VALUE) {
                        DWORD wr{};
                        WriteFile(f, bytes.data(), static_cast<DWORD>(bytes.size()), &wr, nullptr);
                        CloseHandle(f);
                    }
                }
            }
        }

        ID3D11ShaderResourceView* srv = bytes.empty() ? nullptr : load_from_bytes(bytes);

        std::lock_guard lock2(s_mtx);
        s_cache[key].srv  = srv;
        s_cache[key].done = true;
    }).detach();

    return nullptr;
}

inline void shutdown() {
    std::lock_guard lock(s_mtx);
    for (auto& [k, e] : s_cache)
        if (e.srv) e.srv->Release();
    s_cache.clear();
}

} // namespace TexCache
