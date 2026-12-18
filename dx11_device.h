// Crisis AI - Win32 window + Direct3D 11 device/swap chain.
#pragma once
#include <windows.h>
#include <d3d11.h>

namespace crisis {

class Dx11Device {
public:
    bool Create(HWND hwnd);
    void Destroy();
    void Resize(UINT width, UINT height);
    void BeginFrame(const float clearColor[4]);
    // Returns false if the swap chain is occluded (window minimized/hidden).
    bool Present(bool vsync);

    ID3D11Device*        Device()  const { return m_device; }
    ID3D11DeviceContext* Context() const { return m_context; }
    bool Occluded() const { return m_occluded; }

private:
    void CreateRenderTarget();
    void CleanupRenderTarget();

    ID3D11Device*           m_device  = nullptr;
    ID3D11DeviceContext*    m_context = nullptr;
    IDXGISwapChain*         m_swap    = nullptr;
    ID3D11RenderTargetView* m_rtv     = nullptr;
    bool                    m_occluded = false;
};

} // namespace crisis
