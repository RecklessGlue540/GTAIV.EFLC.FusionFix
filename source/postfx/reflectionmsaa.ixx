module;

#include <common.hxx>
#include <d3dx9.h>

export module reflectionmsaa;

import common;
import comvars;
import d3dx9_43;
import settings;

GameRef<bool> g_bRenderInteriorReflection;

#define IDR_REFMIPBLUR 130

export class ReflectionMSAA
{
public:
    static inline bool bDrawReflections = false;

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

    static inline bool bEffectLoadFailed = false;
    static inline ID3DXEffect* pEffect = nullptr;

    static inline D3DXHANDLE hInputTex2D = nullptr;
    static inline D3DXHANDLE hRefMipBlurParams = nullptr;
    static inline D3DXHANDLE hTechniqueRefMipBlur = nullptr;
    static inline D3DXHANDLE hTechniqueRefMipBlurBlend = nullptr;

    // Game render target
    static inline rage::grcRenderTargetPC* pReflectionMapColourRT = nullptr;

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

        HRSRC hRes = FindResourceW(hModule, MAKEINTRESOURCEW(IDR_REFMIPBLUR), RT_RCDATA);
        HGLOBAL hGlob = hRes ? LoadResource(hModule, hRes) : nullptr;
        const void* pData = hGlob ? LockResource(hGlob) : nullptr;
        DWORD dataSize = pData ? SizeofResource(hModule, hRes) : 0;
        if (!dataSize)
        {
            OutputDebugStringA("ReflectionMSAA: Failed to read effect file\n");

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
        hRefMipBlurParams = pEffect->GetParameterByName(nullptr, "RefMipBlurParams");
        hTechniqueRefMipBlur = pEffect->GetTechniqueByName("RefMipBlur");
        hTechniqueRefMipBlurBlend = pEffect->GetTechniqueByName("RefMipBlurBlend");
        if (!hInputTex2D || !hRefMipBlurParams || !hTechniqueRefMipBlur || !hTechniqueRefMipBlurBlend || FAILED(pEffect->ValidateTechnique(hTechniqueRefMipBlur)) || FAILED(pEffect->ValidateTechnique(hTechniqueRefMipBlurBlend)))
        {
            OutputDebugStringA("ReflectionMSAA: The effect file is unusable\n");

            SafeRelease(pEffect);

            return false;
        }

        bEffectLoadFailed = false;

        return true;
    }

    static void DrawScreenQuad(IDirect3DDevice9* device, UINT width, UINT height)
    {
        const ScreenVertex vertices[4] =
        {
            { -0.5f,               -0.5f,                0.0f, 1.0f, 0.0f, 0.0f },
            { (float)width - 0.5f, -0.5f,                0.0f, 1.0f, 1.0f, 0.0f },
            { -0.5f,               (float)height - 0.5f, 0.0f, 1.0f, 0.0f, 1.0f },
            { (float)width - 0.5f, (float)height - 0.5f, 0.0f, 1.0f, 1.0f, 1.0f }
        };

        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, vertices, sizeof(ScreenVertex));
    }

    static void Render()
    {
        auto device = rage::grcDevice::GetD3DDevice();
        if (!device)
            return;

        static auto ReflectionResolution = FusionFixSettings.GetRef("PREF_REFLECTION_RESOLUTION");

        const bool bExteriorReflection = ReflectionResolution->get() && bDrawReflections;
        const bool bInteriorReflection = g_bRenderInteriorReflection;
        if (!bExteriorReflection && !bInteriorReflection)
            return;

        if (!LoadEffectFile(device))
            return;

        pReflectionMapColourRT = rage::grcTextureFactoryPC::GetRTByName("REFLECTION_MAP_COLOUR");
        if (!pReflectionMapColourRT || !pReflectionMapColourRT->mD3DTexture)
            return;

        DWORD oldAddressU = 0, oldAddressV = 0, oldMinFilter = 0, oldMagFilter = 0, oldMipFilter = 0;
        DWORD oldCullMode = 0, oldZEnable = 0, oldZWriteEnable = 0, oldAlphaBlendEnable = 0, oldAlphaTestEnable = 0, oldSrcBlend = 0, oldDestBlend = 0, oldBlendOp = 0;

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
        device->GetRenderState(D3DRS_SRCBLEND, &oldSrcBlend);
        device->GetRenderState(D3DRS_DESTBLEND, &oldDestBlend);
        device->GetRenderState(D3DRS_BLENDOP, &oldBlendOp);

        IDirect3DSurface9* oldRenderTarget = nullptr;
        IDirect3DSurface9* oldDepthStencil = nullptr;
        IDirect3DVertexBuffer9* oldVertexBuffer = nullptr;
        IDirect3DVertexDeclaration9* oldVertexDecl = nullptr;
        UINT oldOffset = 0, oldStride = 0;
        D3DVIEWPORT9 oldViewport{};

        device->GetRenderTarget(0, &oldRenderTarget);
        device->GetDepthStencilSurface(&oldDepthStencil);
        device->GetStreamSource(0, &oldVertexBuffer, &oldOffset, &oldStride);
        device->GetVertexDeclaration(&oldVertexDecl);
        device->GetViewport(&oldViewport);

        device->SetDepthStencilSurface(nullptr);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);

        D3DXVECTOR4 refMipBlurParams(1.0f, 1.0f, 0.0f, 0.0f);

        UINT mipWidth = 0, mipHeight = 0;

        auto DrawPass = [&](D3DXHANDLE technique)
        {
            pEffect->SetTechnique(technique);
            pEffect->SetTexture(hInputTex2D, pReflectionMapColourRT->mD3DTexture);
            pEffect->SetVector(hRefMipBlurParams, &refMipBlurParams);

            UINT passes = 0;
            if (SUCCEEDED(pEffect->Begin(&passes, 0)))
            {
                if (SUCCEEDED(pEffect->BeginPass(0)))
                {
                    DrawScreenQuad(device, mipWidth, mipHeight);

                    pEffect->EndPass();
                }

                pEffect->End();
            }
        };

        for (uint32_t level = 1; level < pReflectionMapColourRT->mLevels; level++)
        {
            IDirect3DSurface9* mipSurface = nullptr;
            if (FAILED(pReflectionMapColourRT->mD3DTexture->GetSurfaceLevel(level, &mipSurface)) || !mipSurface)
                continue;

            device->SetRenderTarget(0, mipSurface);

            mipWidth = std::max(1, pReflectionMapColourRT->mWidth >> level);
            mipHeight = std::max(1, pReflectionMapColourRT->mHeight >> level);

            if (bInteriorReflection)
            {
                refMipBlurParams.z = 0.0f;
                refMipBlurParams.w = std::clamp(1.0f - *TimeCycle::m_InteriorBlendStrength, 0.0f, 1.0f);

                DrawPass(hTechniqueRefMipBlurBlend);
            }

            refMipBlurParams.z = (float)level - 1.0f;
            refMipBlurParams.w = 1.0f / ((float)level + 1.0f);

            DrawPass(hTechniqueRefMipBlur);

            SafeRelease(mipSurface);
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
        device->SetRenderState(D3DRS_SRCBLEND, oldSrcBlend);
        device->SetRenderState(D3DRS_DESTBLEND, oldDestBlend);
        device->SetRenderState(D3DRS_BLENDOP, oldBlendOp);

        device->SetRenderTarget(0, oldRenderTarget);
        device->SetDepthStencilSurface(oldDepthStencil);
        device->SetStreamSource(0, oldVertexBuffer, oldOffset, oldStride);
        device->SetVertexDeclaration(oldVertexDecl);
        device->SetViewport(&oldViewport);

        SafeRelease(oldRenderTarget);
        SafeRelease(oldDepthStencil);
        SafeRelease(oldVertexBuffer);
        SafeRelease(oldVertexDecl);
    }

    static void Shutdown()
    {
        SafeRelease(pEffect);

        bEffectLoadFailed = false;

        hInputTex2D = nullptr;
        hRefMipBlurParams = nullptr;
        hTechniqueRefMipBlur = nullptr;
        hTechniqueRefMipBlurBlend = nullptr;

        pReflectionMapColourRT = nullptr;
    }

public:
    ReflectionMSAA()
    {
        FusionFix::onInitEventAsync() += []()
        {
            CIniReader iniReader("");

            // [EXPERIMENTAL]
            static int nReflectionMSAAQuality = std::clamp(iniReader.ReadInteger("EXPERIMENTAL", "ReflectionMSAAQuality", 0), 0, 8);

            if (nReflectionMSAAQuality > 0 && nReflectionMSAAQuality != 6 && nReflectionMSAAQuality % 2 == 0)
            {
                auto pattern = find_pattern("C6 05 ? ? ? ? ? 8B 97 ? ? ? ? 85 D2", "C6 05 ? ? ? ? ? 8B 8E ? ? ? ? 85 C9");
                g_bRenderInteriorReflection.SetAddress(*pattern.get_first<bool*>(2));

                // Adjust multisample counts for all reflection render targets
                {
                    // MIRROR_RT / MIRROR_DT
                    pattern = hook::pattern("C7 44 24 ? ? ? ? ? BF ? ? ? ? C7 44 24 ? ? ? ? ? E8 ? ? ? ? 8B 4C 24 ? 83 C4 ? 84 C0");
                    if (!pattern.empty())
                    {
                        for (size_t i = 0; i < 2; i++)
                        {
                            injector::WriteMemory(pattern.count(2).get(i).get<void*>(4), nReflectionMSAAQuality, true);
                        }
                    }
                    else
                    {
                        pattern = hook::pattern("C7 44 24 ? ? ? ? ? BF ? ? ? ? C7 44 24 ? ? ? ? ? E8 ? ? ? ? 83 C4 ? 84 C0 74");
                        injector::WriteMemory(pattern.get_first(4), nReflectionMSAAQuality, true);

                        pattern = hook::pattern("89 5C 24 ? BF ? ? ? ? C7 44 24 ? ? ? ? ? E8 ? ? ? ? 83 C4 ? 84 C0");
                        static auto CMirrors__InitCB_Hook = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
                        {
                            *(uint32_t*)(regs.esp + 0x54 - 0x30) = nReflectionMSAAQuality;
                        });
                    }

                    // WATER_REFLECTION_COLOUR / WATER_REFLECTION_DEPTH
                    pattern = hook::pattern("C7 44 24 ? ? ? ? ? C7 44 24 ? ? ? ? ? 8B 01 6A ? 68 ? ? ? ? FF 50 ? 8B 0D ? ? ? ? 89 44 24 ? 8D 44 24 ? 50");
                    if (!pattern.empty())
                    {
                        injector::WriteMemory(pattern.get_first(4), nReflectionMSAAQuality, true);
                    }
                    else
                    {
                        pattern = hook::pattern("89 5C 24 ? C7 44 24 ? ? ? ? ? 8B 11 8B 52 ? 6A ? 68 ? ? ? ? FF D2 8B 0D ? ? ? ? 8D 54 24 ? 52");
                        static auto CViewport3DScene__CreateRenderPhases_Hook1 = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
                        {
                            *(uint32_t*)(regs.esp + 0xB8 - 0x84) = nReflectionMSAAQuality;
                        });
                    }

                    // REFLECTION_MAP_COLOUR / REFLECTION_MAP_DEPTH
                    pattern = hook::pattern("C7 44 24 ? ? ? ? ? 78 ? D3 E6");
                    if (!pattern.empty())
                    {
                        injector::WriteMemory(pattern.get_first(4), nReflectionMSAAQuality, true);
                    }
                    else
                    {
                        pattern = hook::pattern("89 5C 24 ? 7C ? BE ? ? ? ? D3 E6");
                        static auto CViewport3DScene__CreateRenderPhases_Hook2 = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
                        {
                            *(uint32_t*)(regs.esp + 0xA8 - 0x84) = nReflectionMSAAQuality;
                        });
                    }
                }

                // Skip the original mip and blur passes for reflections and interior reflections
                {
                    pattern = find_pattern("0F 8E ? ? ? ? 8D 49 ? 6A ? 6A ? E8 ? ? ? ? 83 C4 ? 85 C0", "0F 8E ? ? ? ? EB ? 8D 49 ? 6A ? 6A ? E8 ? ? ? ? 83 C4 ? 85 C0");
                    injector::WriteMemory<uint16_t>(pattern.get_first(0), 0xE990, true);

                    pattern = hook::pattern("0F 8E ? ? ? ? C7 44 24 ? ? ? ? ? 6A ? 6A ? E8 ? ? ? ? 83 C4 ? 85 C0");
                    injector::WriteMemory<uint16_t>(pattern.get_first(0), 0xE990, true);
                }

                // Don't apply MSAA if reflections are not active
                pattern = find_pattern("80 3D ? ? ? ? ? 57 8B F9 75 ? 80 3D ? ? ? ? ? 0F 85 ? ? ? ? E8 ? ? ? ? 84 C0", "80 3D ? ? ? ? ? 55 8B E9 75 ? 80 3D ? ? ? ? ? 0F 85 ? ? ? ? E8 ? ? ? ? 84 C0");
                static auto CRenderPhaseReflection__BuildDrawList_Hook1 = safetyhook::create_mid(pattern.get_first(0), [](SafetyHookContext& regs)
                {
                    bDrawReflections = false;
                });

                // If reflections are active, since original mip and blur passes are disabled, apply their custom reimplementation tailored for MSAA
                pattern = find_pattern("C3 53 55 56 6A ? 6A ? 89 3D ? ? ? ? E8 ? ? ? ? 8B F0", "C3 56 57 6A ? 6A ? 89 2D ? ? ? ? E8 ? ? ? ? 8B F0");
                static auto CRenderPhaseReflection__BuildDrawList_Hook2 = safetyhook::create_mid(pattern.get_first(1), [](SafetyHookContext& regs)
                {
                    bDrawReflections = true;
                });

                CRenderPhaseDeferredLighting_SceneToGBuffer::OnBuildRenderList() += []()
                {
                    auto BeforeGBufferCB = new T_CB_Generic_NoArgs(ReflectionMSAA::Render);
                    if (BeforeGBufferCB)
                        BeforeGBufferCB->Append();
                };

                FusionFix::onBeforeReset() += []()
                {
                    ReflectionMSAA::Shutdown();
                };
            }
        };
    }
} ReflectionMSAA;