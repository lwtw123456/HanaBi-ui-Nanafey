#pragma once

#include <d3d11.h>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace hanabi {

struct Texture {
    ID3D11ShaderResourceView* srv = nullptr;
    ID3D11Texture2D* tex = nullptr;
    int w = 0, h = 0;

    bool Valid() const { return srv != nullptr; }
    void Release();
};

Texture LoadTexture(ID3D11Device* dev, const void* bytes, size_t size);

}
