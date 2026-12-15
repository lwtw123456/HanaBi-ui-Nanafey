#include "gfx/texture.h"

#include <cstdio>
#include <vector>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace hanabi {
namespace {

bool DecodeRGBA(const unsigned char* bytes, int size, std::vector<uint8_t>& out, int& w, int& h) {
    if (!bytes || size <= 0) return false;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool uninit = SUCCEEDED(hr);
    bool ok = false;
    {
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> conv;
        hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()));
        if (SUCCEEDED(hr)) hr = factory->CreateStream(stream.GetAddressOf());
        if (SUCCEEDED(hr)) hr = stream->InitializeFromMemory(const_cast<BYTE*>(bytes), (DWORD)size);
        if (SUCCEEDED(hr)) hr = factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, decoder.GetAddressOf());
        if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, frame.GetAddressOf());
        if (SUCCEEDED(hr)) hr = factory->CreateFormatConverter(conv.GetAddressOf());
        if (SUCCEEDED(hr)) hr = conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom);
        UINT ww = 0, hh = 0;
        if (SUCCEEDED(hr)) hr = conv->GetSize(&ww, &hh);
        if (SUCCEEDED(hr) && ww > 0 && hh > 0 && ww <= INT_MAX && hh <= INT_MAX) {
            const size_t stride = (size_t)ww * 4;
            const size_t total = stride * (size_t)hh;
            if (total <= UINT_MAX) {
                out.resize(total);
                hr = conv->CopyPixels(nullptr, (UINT)stride, (UINT)total, out.data());
                if (SUCCEEDED(hr)) { w = (int)ww; h = (int)hh; ok = true; }
            }
        }
    }
    if (uninit) CoUninitialize();
    if (!ok) printf("[img] decode failed (0x%08X)\n", (unsigned)hr);
    return ok;
}

}

void Texture::Release() {
    if (srv) { srv->Release(); srv = nullptr; }
    if (tex) { tex->Release(); tex = nullptr; }
}

namespace {
Texture UploadTexture(ID3D11Device* dev, const std::vector<uint8_t>& px,
                      int w, int h, DXGI_FORMAT format, UINT bytesPerPixel) {
    Texture t;
    if (!dev || w<=0 || h<=0 || px.empty()) return t;
    D3D11_TEXTURE2D_DESC d{};
    d.Width = (UINT)w;
    d.Height = (UINT)h;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = format;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA sd{};
    sd.pSysMem = px.data();
    sd.SysMemPitch = UINT(w) * bytesPerPixel;

    if (FAILED(dev->CreateTexture2D(&d, &sd, &t.tex))) return t;

    D3D11_SHADER_RESOURCE_VIEW_DESC sv{};
    sv.Format = d.Format;
    sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sv.Texture2D.MipLevels = 1;
    if (FAILED(dev->CreateShaderResourceView(t.tex, &sv, &t.srv))) {
        t.Release();
        return t;
    }
    t.w = w;
    t.h = h;
    return t;
}

} // namespace

Texture LoadTexture(ID3D11Device* dev, const void* bytes, size_t size) {
    std::vector<uint8_t> px;
    int w=0,h=0;
    if (size>INT_MAX || !DecodeRGBA(static_cast<const unsigned char*>(bytes),int(size),px,w,h)) return {};
    return UploadTexture(dev,px,w,h,DXGI_FORMAT_R8G8B8A8_UNORM,4);
}

}
