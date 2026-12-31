float4 RefMipBlurParams : register(c206);
texture2D InputTex2D;

sampler2D ReflectionSampler
{
    Texture = <InputTex2D>;

    AddressU = Clamp;
    AddressV = Clamp;
    MipFilter = Linear;
    MinFilter = Linear;
    MagFilter = Linear;
};

float4 PSMain_RefMipBlur(float2 uv : TEXCOORD0) : COLOR0
{
    float3 color = tex2Dlod(ReflectionSampler, float4(uv, 0.0, RefMipBlurParams.z)).rgb;
    float scale = pow(abs(RefMipBlurParams.w), 0.25);

    return float4(color * scale, 1.0);
}

float4 PSMain_RefMipBlurBlend(float2 uv : TEXCOORD0) : COLOR0
{
    float3 color = tex2Dlod(ReflectionSampler, float4(uv, 0.0, RefMipBlurParams.z)).rgb;

    return float4(color, RefMipBlurParams.w);
}

technique RefMipBlur
{
    pass P0
    {
        VertexShader = null;
        PixelShader = compile ps_3_0 PSMain_RefMipBlur();

        CullMode = none;
        ZEnable = false;
        ZWriteEnable = false;
        AlphaBlendEnable = false;
        AlphaTestEnable = false;
    }
}

technique RefMipBlurBlend
{
    pass P0
    {
        VertexShader = null;
        PixelShader = compile ps_3_0 PSMain_RefMipBlurBlend();

        CullMode = none;
        ZEnable = false;
        ZWriteEnable = false;
        AlphaBlendEnable = true;
        AlphaTestEnable = false;
        SrcBlend = SrcAlpha;
        DestBlend = InvSrcAlpha;
        BlendOp = Add;
    }
}