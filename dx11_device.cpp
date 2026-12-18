#include "dx11_device.h"
#include "../core/log.h"

namespace crisis {

bool Dx11Device::Create(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    D3D_FEATURE_LEVEL got{};
    UINT flags = 0;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        levels, 2, D3D11_SDK_VERSION, &sd, &m_swap, &m_device, &got, &m_context);
    if (hr == DXGI_ERROR_UNSUPPORTED) {
        CLOG_W("Hardware D3D11 unsupported, falling back to WARP");
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags,
            levels, 2, D3D11_SDK_VERSION, &sd, &m_swap, &m_device, &got, &m_context);
    }
    if (FAILED(hr)) {
        CLOG_E("D3D11CreateDeviceAndSwapChain failed: 0x%08X", (unsigned)hr);
        return false;
    }
    CLOG_I("D3D11 device created (feature level 0x%X)", (unsigned)got);
    CreateRenderTarget();
    return true;
}

void Dx11Device::CreateRenderTarget() {
    ID3D11Texture2D* back = nullptr;
    if (SUCCEEDED(m_swap->GetBuffer(0, IID_PPV_ARGS(&back))) && back) {
        m_device->CreateRenderTargetView(back, nullptr, &m_rtv);
        back->Release();
    }
}

void Dx11Device::CleanupRenderTarget() {
    if (m_rtv) { m_rtv->Release(); m_rtv = nullptr; }
}

void Dx11Device::Resize(UINT width, UINT height) {
    if (!m_swap || width == 0 || height == 0) return;
    CleanupRenderTarget();
    m_swap->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    CreateRenderTarget();
}

void Dx11Device::BeginFrame(const float clearColor[4]) {
    m_context->OMSetRenderTargets(1, &m_rtv, nullptr);
    m_context->ClearRenderTargetView(m_rtv, clearColor);
}

bool Dx11Device::Present(bool vsync) {
    HRESULT hr = m_swap->Present(vsync ? 1 : 0, 0);
    m_occluded = (hr == DXGI_STATUS_OCCLUDED);
    return !m_occluded;
}

void Dx11Device::Destroy() {
    CleanupRenderTarget();
    if (m_swap)    { m_swap->Release();    m_swap = nullptr; }
    if (m_context) { m_context->Release(); m_context = nullptr; }
    if (m_device)  { m_device->Release();  m_device = nullptr; }
}

} // namespace crisis
