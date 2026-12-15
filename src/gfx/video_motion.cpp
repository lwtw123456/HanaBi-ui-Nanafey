#include "gfx/video_motion.h"

#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <shlwapi.h>
#include <mfapi.h>
#include <mfidl.h>
// Windows SDK 10.0.26100 起不再随附 mfmediaengine.lib。initguid.h 让
// mfmediaengine.h 里的 EXTERN_GUID 在本编译单元内变成定义，Media Engine
// 的 CLSID/IID 因此不再依赖任何导入库。
#include <initguid.h>
#include <mfmediaengine.h>
#include <wrl/client.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <new>
#include <vector>

#include "assets/embedded.h"

using Microsoft::WRL::ComPtr;

namespace hanabi {
namespace {

class MediaEngineNotify final : public IMFMediaEngineNotify {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** object) override {
        if (!object) return E_POINTER;
        *object = nullptr;
        if (riid == IID_IUnknown || riid == __uuidof(IMFMediaEngineNotify)) {
            *object = static_cast<IMFMediaEngineNotify*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refs_;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG left = --refs_;
        if (!left) delete this;
        return left;
    }

    HRESULT STDMETHODCALLTYPE EventNotify(DWORD event, DWORD_PTR, DWORD) override {
        if (event == MF_MEDIA_ENGINE_EVENT_CANPLAY ||
            event == MF_MEDIA_ENGINE_EVENT_CANPLAYTHROUGH) {
            ready_.store(true, std::memory_order_release);
        } else if (event == MF_MEDIA_ENGINE_EVENT_ERROR) {
            failed_.store(true, std::memory_order_release);
        }
        return S_OK;
    }

    bool Ready() const { return ready_.load(std::memory_order_acquire); }
    bool Failed() const { return failed_.load(std::memory_order_acquire); }

private:
    std::atomic<ULONG> refs_{1};
    std::atomic<bool> ready_{false};
    std::atomic<bool> failed_{false};
};

bool WriteAll(HANDLE file, const void* data, size_t size) {
    const auto* bytes = static_cast<const BYTE*>(data);
    size_t offset = 0;
    while (offset < size) {
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(size - offset, 1u << 20));
        DWORD written = 0;
        if (!WriteFile(file, bytes + offset, chunk, &written, nullptr) || written != chunk)
            return false;
        offset += written;
    }
    return true;
}

} // namespace

bool VideoMotionRig::Init(ID3D11Device* dev) {
    dev_ = dev;
    if (!dev_) return false;

    const AssetBlob baseAsset = LoadAsset("tex/wallpaper-base.jpg");
    if (!baseAsset.Valid()) {
        std::printf("[motion] missing base image\n");
        return false;
    }
    base_ = LoadTexture(dev_, baseAsset.data, baseAsset.size);
    if (!base_.Valid() || base_.w != CanvasW || base_.h != CanvasH) {
        std::printf("[motion] invalid base image (%d x %d)\n", base_.w, base_.h);
        Shutdown();
        return false;
    }

    if (!CreateMotionTexture()) {
        std::printf("[motion] D3D11 patch texture unavailable; static base fallback\n");
        return true;
    }

    if (!ExtractMotionFile()) {
        std::printf("[motion] embedded clip unavailable; static base fallback\n");
        return true;
    }

    if (!CreateMediaEngine()) {
        std::printf("[motion] Media Foundation decoder unavailable; static base fallback\n");
        return true;
    }

    std::printf("[motion] source-pixel atlas %dx%d (centre %dpx + packed edges %dpx), loop ~8s\n",
                CanvasW, CanvasH, PatchW, EdgeAtlasW);
    return true;
}

bool VideoMotionRig::CreateMotionTexture() {
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = CanvasW;
    desc.Height = CanvasH;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    HRESULT hr = dev_->CreateTexture2D(&desc, nullptr, &motionTexture_);
    if (FAILED(hr)) {
        std::printf("[motion] CreateTexture2D failed 0x%08X\n", (unsigned)hr);
        return false;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
    srv.Format = desc.Format;
    srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srv.Texture2D.MipLevels = 1;
    hr = dev_->CreateShaderResourceView(motionTexture_, &srv, &motionSrv_);
    if (FAILED(hr)) {
        std::printf("[motion] CreateShaderResourceView failed 0x%08X\n", (unsigned)hr);
        return false;
    }
    return true;
}

bool VideoMotionRig::ExtractMotionFile() {
    const AssetBlob asset = LoadAsset("tex/wallpaper-motion.mp4");
    if (!asset.Valid()) {
        std::printf("[motion] missing embedded motion clip\n");
        return false;
    }

    std::error_code ec;
    std::filesystem::path dir = std::filesystem::temp_directory_path(ec);
    if (ec) return false;
    dir /= L"HanaBi";
    std::filesystem::create_directories(dir, ec);
    if (ec) return false;

    motionPath_ = (dir / (L"wallpaper-motion-" + std::to_wstring(GetCurrentProcessId()) + L".mp4")).wstring();
    HANDLE file = CreateFileW(motionPath_.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        std::printf("[motion] cannot create temporary clip (0x%08X)\n", (unsigned)GetLastError());
        motionPath_.clear();
        return false;
    }

    const bool ok = WriteAll(file, asset.data, asset.size);
    CloseHandle(file);
    if (!ok) {
        DeleteFileW(motionPath_.c_str());
        motionPath_.clear();
        return false;
    }
    return true;
}

bool VideoMotionRig::CreateMediaEngine() {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(hr)) {
        comInitialized_ = true;
    } else if (hr != RPC_E_CHANGED_MODE) {
        std::printf("[motion] CoInitializeEx failed 0x%08X\n", (unsigned)hr);
        return false;
    }

    hr = MFStartup(MF_VERSION, MFSTARTUP_FULL);
    if (FAILED(hr)) {
        std::printf("[motion] MFStartup failed 0x%08X\n", (unsigned)hr);
        return false;
    }
    mfStarted_ = true;

    UINT resetToken = 0;
    hr = MFCreateDXGIDeviceManager(&resetToken, &dxgiManager_);
    if (FAILED(hr) || !dxgiManager_) {
        std::printf("[motion] MFCreateDXGIDeviceManager failed 0x%08X\n", (unsigned)hr);
        return false;
    }
    hr = dxgiManager_->ResetDevice(dev_, resetToken);
    if (FAILED(hr)) {
        std::printf("[motion] DXGI manager ResetDevice failed 0x%08X\n", (unsigned)hr);
        return false;
    }

    auto* notify = new (std::nothrow) MediaEngineNotify();
    if (!notify) return false;
    notify_ = notify;

    ComPtr<IMFAttributes> attributes;
    hr = MFCreateAttributes(attributes.GetAddressOf(), 4);
    if (SUCCEEDED(hr)) hr = attributes->SetUnknown(MF_MEDIA_ENGINE_CALLBACK, notify_);
    if (SUCCEEDED(hr)) hr = attributes->SetUnknown(MF_MEDIA_ENGINE_DXGI_MANAGER, dxgiManager_);
    if (SUCCEEDED(hr)) hr = attributes->SetUINT32(MF_MEDIA_ENGINE_VIDEO_OUTPUT_FORMAT,
                                                  static_cast<UINT32>(DXGI_FORMAT_B8G8R8A8_UNORM));
    if (FAILED(hr)) {
        std::printf("[motion] Media Engine attributes failed 0x%08X\n", (unsigned)hr);
        return false;
    }

    ComPtr<IMFMediaEngineClassFactory> factory;
    hr = CoCreateInstance(CLSID_MFMediaEngineClassFactory, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(factory.GetAddressOf()));
    if (FAILED(hr)) {
        std::printf("[motion] Media Engine factory failed 0x%08X\n", (unsigned)hr);
        return false;
    }

    hr = factory->CreateInstance(0, attributes.Get(), &engine_);
    if (FAILED(hr) || !engine_) {
        std::printf("[motion] CreateInstance failed 0x%08X\n", (unsigned)hr);
        return false;
    }

    engine_->SetMuted(TRUE);
    engine_->SetVolume(0.0);
    engine_->SetLoop(TRUE);
    engine_->SetAutoPlay(FALSE);
    engine_->SetPreload(MF_MEDIA_ENGINE_PRELOAD_AUTOMATIC);

    std::vector<wchar_t> url(4096, L'\0');
    DWORD urlChars = static_cast<DWORD>(url.size());
    hr = UrlCreateFromPathW(motionPath_.c_str(), url.data(), &urlChars, 0);
    if (FAILED(hr)) {
        std::printf("[motion] UrlCreateFromPath failed 0x%08X\n", (unsigned)hr);
        return false;
    }

    BSTR source = SysAllocString(url.data());
    if (!source) return false;
    hr = engine_->SetSource(source);
    SysFreeString(source);
    if (SUCCEEDED(hr)) hr = engine_->Load();
    if (FAILED(hr)) {
        std::printf("[motion] loading patch clip failed 0x%08X\n", (unsigned)hr);
        return false;
    }

    return true;
}

void VideoMotionRig::Update(bool active) {
    if (!engine_) return;

    auto* notify = static_cast<MediaEngineNotify*>(notify_);
    if (!started_ && !playFailed_ && active && notify && !notify->Failed()) {
        const USHORT ready = engine_->GetReadyState();
        if (notify->Ready() || ready >= MF_MEDIA_ENGINE_READY_HAVE_CURRENT_DATA) {
            const HRESULT playHr = engine_->Play();
            if (SUCCEEDED(playHr)) {
                started_ = true;
                std::printf("[motion] GPU-backed Media Engine playback started\n");
            } else {
                playFailed_ = true;
                std::printf("[motion] Play failed 0x%08X; keeping the still background\n", (unsigned)playHr);
            }
        }
    }

    if (!started_) return;

    LONGLONG pts = 0;
    const HRESULT tick = engine_->OnVideoStreamTick(&pts);
    if (tick != S_OK) return;

    MFVideoNormalizedRect src{};
    src.left = 0.f; src.top = 0.f; src.right = 1.f; src.bottom = 1.f;
    RECT dst{0, 0, CanvasW, CanvasH};
    const HRESULT transfer = engine_->TransferVideoFrame(motionTexture_, &src, &dst, nullptr);
    if (SUCCEEDED(transfer)) {
        hasFrame_ = true;
    } else if (!transferErrorLogged_) {
        transferErrorLogged_ = true;
        std::printf("[motion] TransferVideoFrame failed 0x%08X\n", (unsigned)transfer);
    }
}

void VideoMotionRig::Shutdown() {
    if (engine_) {
        engine_->Pause();
        engine_->Shutdown();
        engine_->Release();
        engine_ = nullptr;
    }
    if (notify_) {
        notify_->Release();
        notify_ = nullptr;
    }
    if (dxgiManager_) {
        dxgiManager_->Release();
        dxgiManager_ = nullptr;
    }
    if (motionSrv_) { motionSrv_->Release(); motionSrv_ = nullptr; }
    if (motionTexture_) { motionTexture_->Release(); motionTexture_ = nullptr; }
    base_.Release();

    if (mfStarted_) {
        MFShutdown();
        mfStarted_ = false;
    }
    if (comInitialized_) {
        CoUninitialize();
        comInitialized_ = false;
    }
    if (!motionPath_.empty()) {
        DeleteFileW(motionPath_.c_str());
        motionPath_.clear();
    }

    dev_ = nullptr;
    started_ = false;
    playFailed_ = false;
    transferErrorLogged_ = false;
    hasFrame_ = false;
}

} // namespace hanabi
