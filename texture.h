// Crisis AI - PNG -> D3D11 shader resource view, decoded with WIC (no external deps).
#pragma once
#include <d3d11.h>
#include <string>

namespace crisis {

struct Texture {
    ID3D11ShaderResourceView* srv = nullptr;
    int width = 0;
    int height = 0;
    void Release() { if (srv) { srv->Release(); srv = nullptr; } }
};

// Decode an image from memory (PNG/JPG/BMP...) into an RGBA texture.
bool LoadTextureFromMemory(ID3D11Device* dev, const void* data, size_t size, Texture& out);
// Load an RCDATA resource embedded in the executable.
bool LoadTextureFromResource(ID3D11Device* dev, int resourceId, Texture& out);

} // namespace crisis
