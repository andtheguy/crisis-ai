#include "texture.h"
#include "../core/log.h"
#include <windows.h>
#include <wincodec.h>
#include <vector>

namespace crisis {

bool LoadTextureFromMemory(ID3D11Device* dev, const void* data, size_t size, Texture& out) {
    IWICImagingFactory* factory = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* conv = nullptr;
    bool ok = false;
    UINT w = 0, h = 0;
    std::vector<unsigned char> pixels;

    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
    if (SUCCEEDED(hr)) hr = factory->CreateStream(&stream);
    if (SUCCEEDED(hr)) hr = stream->InitializeFromMemory((BYTE*)data, (DWORD)size);
    if (SUCCEEDED(hr)) hr = factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &decoder);
    if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, &frame);
    if (SUCCEEDED(hr)) hr = factory->CreateFormatConverter(&conv);
    if (SUCCEEDED(hr)) hr = conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr)) hr = conv->GetSize(&w, &h);
    if (SUCCEEDED(hr)) {
        pixels.resize((size_t)w * h * 4);
        hr = conv->CopyPixels(nullptr, w * 4, (UINT)pixels.size(), pixels.data());
    }
    if (SUCCEEDED(hr)) {
        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width = w; desc.Height = h; desc.MipLevels = 1; desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT; desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sub = { pixels.data(), w * 4, 0 };
        ID3D11Texture2D* tex = nullptr;
        hr = dev->CreateTexture2D(&desc, &sub, &tex);
        if (SUCCEEDED(hr)) {
            D3D11_SHADER_RESOURCE_VIEW_DESC srvd = {};
            srvd.Format = desc.Format;
            srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            srvd.Texture2D.MipLevels = 1;
            hr = dev->CreateShaderResourceView(tex, &srvd, &out.srv);
            tex->Release();
        }
    }
    if (SUCCEEDED(hr)) { out.width = (int)w; out.height = (int)h; ok = true; }
    else CLOG_E("Texture decode failed: 0x%08X", (unsigned)hr);

    if (conv) conv->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (stream) stream->Release();
    if (factory) factory->Release();
    return ok;
}

bool LoadTextureFromResource(ID3D11Device* dev, int resourceId, Texture& out) {
    HMODULE mod = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(resourceId), MAKEINTRESOURCEW(10) /*RT_RCDATA*/);
    if (!res) { CLOG_E("Resource %d not found", resourceId); return false; }
    HGLOBAL h = LoadResource(mod, res);
    const void* data = h ? LockResource(h) : nullptr;
    DWORD size = SizeofResource(mod, res);
    if (!data || !size) return false;
    return LoadTextureFromMemory(dev, data, size, out);
}

} // namespace crisis
