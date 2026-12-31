module;

#include <common.hxx>
#include <d3dx9.h>

export module gamma;

import common;
import comvars;
import d3dx9_43;
import settings;

#define IDR_GAMMA 134

export class Gamma
{
public:
    static inline int nGammaMode = 0;

private:
    struct ScreenVertex
    {
        float PosRHW[4];
        float TexCoord[2];
    };

    template <typename T>
    static void SafeRelease(T*& p)
    {
        if (p)
        {
            p->Release();

            p = nullptr;
        }
    }

    struct BackBufferInfo
    {
        D3DFORMAT format = D3DFMT_UNKNOWN;
        UINT width = 0;
        UINT height = 0;
    };

    static inline BackBufferInfo backBufferInfo{};

    static inline bool bEffectLoadFailed = false;
    static inline ID3DXEffect* pEffect = nullptr;

    static inline D3DXHANDLE hInputTex2D = nullptr;
    static inline D3DXHANDLE hGlobalScreenSize = nullptr;
    static inline D3DXHANDLE hTechniqueBlitXenonGamma = nullptr;
    static inline D3DXHANDLE hTechniqueBlitCellGamma = nullptr;

    static inline D3DXVECTOR4 screenSize{};

    // New render target
    static inline rage::grcRenderTargetPC* pGammaRT = nullptr;
    static inline IDirect3DTexture9* pGammaTex = nullptr;
    static inline IDirect3DSurface9* pGammaSurf = nullptr;

    static IDirect3DSurface9* GetRealBackBuffer(IDirect3DDevice9* device)
    {
        IDirect3DSurface9* backBuffer = nullptr;
        if (!device)
            return backBuffer;

        IDirect3DSwapChain9* swapChain = nullptr;
        if (SUCCEEDED(device->GetSwapChain(0, &swapChain)) && swapChain)
        {
            swapChain->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &backBuffer);

            swapChain->Release();
        }

        return backBuffer;
    }

    static bool LoadEffectFile(IDirect3DDevice9* device)
    {
        if (pEffect)
            return true;

        if (bEffectLoadFailed)
            return false;

        bEffectLoadFailed = true;

        HMODULE hModule = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&LoadEffectFile, &hModule))
            return false;

        HRSRC hRes = FindResourceW(hModule, MAKEINTRESOURCEW(IDR_GAMMA), RT_RCDATA);
        HGLOBAL hGlob = hRes ? LoadResource(hModule, hRes) : nullptr;
        const void* pData = hGlob ? LockResource(hGlob) : nullptr;
        DWORD dataSize = pData ? SizeofResource(hModule, hRes) : 0;
        if (!dataSize)
        {
            OutputDebugStringA("Gamma: Failed to read effect file\n");

            return false;
        }

        ID3DXBuffer* errors = nullptr;
        HRESULT hResult = D3DXCreateEffect(device, pData, dataSize, nullptr, nullptr, 0, nullptr, &pEffect, &errors);
        if (errors)
        {
            OutputDebugStringA((const char*)errors->GetBufferPointer());

            SafeRelease(errors);
        }

        if (FAILED(hResult) || !pEffect)
        {
            SafeRelease(pEffect);

            return false;
        }

        hInputTex2D = pEffect->GetParameterByName(nullptr, "InputTex2D");
        hGlobalScreenSize = pEffect->GetParameterByName(nullptr, "globalScreenSize");
        hTechniqueBlitXenonGamma = pEffect->GetTechniqueByName("BlitXenonGamma");
        hTechniqueBlitCellGamma = pEffect->GetTechniqueByName("BlitCellGamma");
        if (!hInputTex2D || !hGlobalScreenSize || !hTechniqueBlitXenonGamma || !hTechniqueBlitCellGamma || FAILED(pEffect->ValidateTechnique(hTechniqueBlitXenonGamma)) || FAILED(pEffect->ValidateTechnique(hTechniqueBlitCellGamma)))
        {
            OutputDebugStringA("Gamma: The effect file is unusable\n");

            SafeRelease(pEffect);

            return false;
        }

        bEffectLoadFailed = false;

        return true;
    }

    static bool CreateRenderTarget(IDirect3DDevice9* device)
    {
        if (pGammaRT)
            return true;

        IDirect3DSurface9* backBuffer = GetRealBackBuffer(device);
        if (!backBuffer)
            return false;

        D3DSURFACE_DESC backBufferDesc{};
        if (FAILED(backBuffer->GetDesc(&backBufferDesc)))
        {
            backBuffer->Release();

            return false;
        }

        backBufferInfo.width = backBufferDesc.Width;
        backBufferInfo.height = backBufferDesc.Height;
        backBufferInfo.format = backBufferDesc.Format;

        screenSize = D3DXVECTOR4((float)backBufferInfo.width, (float)backBufferInfo.height, 1.0f / backBufferInfo.width, 1.0f / backBufferInfo.height);

        backBuffer->Release();

        rage::grcRenderTargetDesc renderTargetDesc{};
        renderTargetDesc.mMultisampleCount = 0;
        renderTargetDesc.field_0 = 1;
        renderTargetDesc.field_12 = 1;
        renderTargetDesc.mDepthRT = nullptr;
        renderTargetDesc.field_8 = 1;
        renderTargetDesc.field_10 = 1;
        renderTargetDesc.field_11 = 1;
        renderTargetDesc.field_24 = false;
        renderTargetDesc.mFormat = rage::getEngineTextureFormat(backBufferInfo.format);

        // Account the backbuffer bit precision for native HDR output if available
        auto bitsPerPixel = backBufferInfo.format == D3DFMT_A16B16G16R16F ? 64 : 32;
        auto* renderTarget = rage::grcTextureFactory::GetInstance()->CreateRenderTarget("GAMMA", 3, backBufferInfo.width, backBufferInfo.height, bitsPerPixel, &renderTargetDesc);

        if (!renderTarget)
            return false;

        rage::grcDevice::grcResolveFlags resolveFlags{};
        rage::grcTextureFactoryPC::GetInstance()->LockRenderTarget(0, renderTarget, nullptr);
        rage::grcTextureFactoryPC::GetInstance()->UnlockRenderTarget(0, &resolveFlags);

        pGammaRT = renderTarget;

        if (!pGammaRT->mD3DTexture)
        {
            pGammaRT->Destroy();

            pGammaRT = nullptr;

            return false;
        }

        pGammaTex = pGammaRT->mD3DTexture;

        if (FAILED(pGammaTex->GetSurfaceLevel(0, &pGammaSurf)))
        {
            pGammaRT->Destroy();

            pGammaRT = nullptr;
            pGammaTex = nullptr;

            return false;
        }

        return true;
    }

    static void ReleaseRenderTarget()
    {
        SafeRelease(pGammaSurf);

        pGammaTex = nullptr;

        if (pGammaRT)
        {
            pGammaRT->Destroy();

            pGammaRT = nullptr;
        }
    }

    static void DrawScreenQuad(IDirect3DDevice9* device)
    {
        const ScreenVertex vertices[4] =
        {
            { -0.5f,                              -0.5f,                               0.0f, 1.0f, 0.0f, 0.0f },
            { -0.5f,                              float(backBufferInfo.height) - 0.5f, 0.0f, 1.0f, 0.0f, 1.0f },
            { float(backBufferInfo.width) - 0.5f, -0.5f,                               0.0f, 1.0f, 1.0f, 0.0f },
            { float(backBufferInfo.width) - 0.5f, float(backBufferInfo.height) - 0.5f, 0.0f, 1.0f, 1.0f, 1.0f }
        };

        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(ScreenVertex));
    }

    static void Render(IDirect3DDevice9* device)
    {
        if (nGammaMode == 0 || !device)
        {
            // Release the scene render target when Gamma is turned off, should save a bit of memory
            if (pGammaRT)
                ReleaseRenderTarget();

            return;
        }

        if (!LoadEffectFile(device) || !CreateRenderTarget(device))
            return;

        IDirect3DSurface9* backBuffer = GetRealBackBuffer(device);
        if (!backBuffer)
            return;

        if (FAILED(device->StretchRect(backBuffer, nullptr, pGammaSurf, nullptr, D3DTEXF_POINT)))
        {
            SafeRelease(backBuffer);

            return;
        }

        DWORD oldAddressU = 0, oldAddressV = 0, oldMinFilter = 0, oldMagFilter = 0, oldMipFilter = 0;
        DWORD oldCullMode = 0, oldZEnable = 0, oldZWriteEnable = 0, oldAlphaBlendEnable = 0, oldAlphaTestEnable = 0, oldStencilEnable = 0, oldScissorTestEnable = 0;

        device->GetSamplerState(0, D3DSAMP_ADDRESSU, &oldAddressU);
        device->GetSamplerState(0, D3DSAMP_ADDRESSV, &oldAddressV);
        device->GetSamplerState(0, D3DSAMP_MINFILTER, &oldMinFilter);
        device->GetSamplerState(0, D3DSAMP_MAGFILTER, &oldMagFilter);
        device->GetSamplerState(0, D3DSAMP_MIPFILTER, &oldMipFilter);

        device->GetRenderState(D3DRS_CULLMODE, &oldCullMode);
        device->GetRenderState(D3DRS_ZENABLE, &oldZEnable);
        device->GetRenderState(D3DRS_ZWRITEENABLE, &oldZWriteEnable);
        device->GetRenderState(D3DRS_ALPHABLENDENABLE, &oldAlphaBlendEnable);
        device->GetRenderState(D3DRS_ALPHATESTENABLE, &oldAlphaTestEnable);
        device->GetRenderState(D3DRS_STENCILENABLE, &oldStencilEnable);
        device->GetRenderState(D3DRS_SCISSORTESTENABLE, &oldScissorTestEnable);

        IDirect3DSurface9* oldRenderTarget = nullptr;
        IDirect3DSurface9* oldDepthStencil = nullptr;
        IDirect3DVertexBuffer9* oldVertexBuffer = nullptr;
        IDirect3DVertexDeclaration9* oldVertexDecl = nullptr;
        UINT oldOffset = 0, oldStride = 0;
        D3DVIEWPORT9 oldViewport{};
        RECT oldScissor{};

        device->GetRenderTarget(0, &oldRenderTarget);
        device->GetDepthStencilSurface(&oldDepthStencil);
        device->GetStreamSource(0, &oldVertexBuffer, &oldOffset, &oldStride);
        device->GetVertexDeclaration(&oldVertexDecl);
        device->GetViewport(&oldViewport);
        device->GetScissorRect(&oldScissor);

        device->SetDepthStencilSurface(nullptr);
        device->SetRenderTarget(0, backBuffer);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);

        pEffect->SetTechnique((nGammaMode == 1) ? hTechniqueBlitXenonGamma : hTechniqueBlitCellGamma);
        pEffect->SetTexture(hInputTex2D, pGammaTex);
        pEffect->SetVector(hGlobalScreenSize, &screenSize);

        UINT passes = 0;
        if (SUCCEEDED(pEffect->Begin(&passes, 0)))
        {
            if (SUCCEEDED(pEffect->BeginPass(0)))
            {
                DrawScreenQuad(device);

                pEffect->EndPass();
            }

            pEffect->End();
        }

        pEffect->SetTexture(hInputTex2D, nullptr);

        device->SetSamplerState(0, D3DSAMP_ADDRESSU, oldAddressU);
        device->SetSamplerState(0, D3DSAMP_ADDRESSV, oldAddressV);
        device->SetSamplerState(0, D3DSAMP_MINFILTER, oldMinFilter);
        device->SetSamplerState(0, D3DSAMP_MAGFILTER, oldMagFilter);
        device->SetSamplerState(0, D3DSAMP_MIPFILTER, oldMipFilter);

        device->SetRenderState(D3DRS_CULLMODE, oldCullMode);
        device->SetRenderState(D3DRS_ZENABLE, oldZEnable);
        device->SetRenderState(D3DRS_ZWRITEENABLE, oldZWriteEnable);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, oldAlphaBlendEnable);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, oldAlphaTestEnable);
        device->SetRenderState(D3DRS_STENCILENABLE, oldStencilEnable);
        device->SetRenderState(D3DRS_SCISSORTESTENABLE, oldScissorTestEnable);

        device->SetRenderTarget(0, oldRenderTarget);
        device->SetDepthStencilSurface(oldDepthStencil);
        device->SetStreamSource(0, oldVertexBuffer, oldOffset, oldStride);
        device->SetVertexDeclaration(oldVertexDecl);
        device->SetViewport(&oldViewport);
        device->SetScissorRect(&oldScissor);

        SafeRelease(oldRenderTarget);
        SafeRelease(oldDepthStencil);
        SafeRelease(oldVertexBuffer);
        SafeRelease(oldVertexDecl);
        SafeRelease(backBuffer);
    }

    static void Shutdown()
    {
        SafeRelease(pEffect);

        bEffectLoadFailed  = false;

        hInputTex2D = nullptr;
        hGlobalScreenSize = nullptr;
        hTechniqueBlitXenonGamma = nullptr;
        hTechniqueBlitCellGamma = nullptr;

        ReleaseRenderTarget();
    }

public:
    Gamma()
    {
        FusionFix::onInitEventAsync() += []()
        {
            static auto Gamma = FusionFixSettings.GetRef("PREF_GAMMA");
            nGammaMode = Gamma->get();

            FusionFixSettings.SetCallback("PREF_GAMMA", [](int32_t value)
            {
                nGammaMode = value;
            });

            FusionFix::onEndScene() += []()
            {
                Gamma::Render(rage::grcDevice::GetD3DDevice());
            };

            FusionFix::onBeforeReset() += []()
            {
                Gamma::Shutdown();
            };
        };
    }
} Gamma;