#pragma once
#include <wrl/client.h>

// Shared only by the read-only routing steps of one DrawPrimitive callback.
struct DrawInputs {
    using Texture = Microsoft::WRL::ComPtr<IDirect3DBaseTexture8>;
    DWORD shader{};
    bool shaderKnown{};
    bool fixedGround{}, fixedBlended{};
    Texture bound[2];
    bool textureKnown[2]{};

    static HRESULT pixel(IDirect3DDevice8* d, DWORD& value, DrawInputs* inputs) {
        if (inputs && inputs->shaderKnown) {
            value = inputs->shader;
            return S_OK;
        }
        const HRESULT hr = d->GetPixelShader(&value);
        if (inputs && SUCCEEDED(hr)) {
            inputs->shader = value;
            inputs->shaderKnown = true;
        }
        return hr;
    }

    // The returned binding is owned by the callback or by the caller's local.
    // Distinguish a successful null binding from a getter failure.
    static HRESULT texture(IDirect3DDevice8* d, DWORD stage, Texture& local,
                           IDirect3DBaseTexture8*& value, DrawInputs* inputs) {
        if (!inputs || stage >= 2) {
            const HRESULT hr = d->GetTexture(stage, local.ReleaseAndGetAddressOf());
            value = local.Get();
            return hr;
        }
        if (!inputs->textureKnown[stage]) {
            const HRESULT hr = d->GetTexture(stage, inputs->bound[stage].ReleaseAndGetAddressOf());
            if (FAILED(hr)) { value = nullptr; return hr; }
            inputs->textureKnown[stage] = true;
        }
        value = inputs->bound[stage].Get();
        return S_OK;
    }

    void invalidate() {
        shaderKnown = fixedGround = false;
        textureKnown[0] = textureKnown[1] = false;
    }
};
