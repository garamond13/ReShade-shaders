// AMD FidelityFX Linear Film Grain Aplicator
// Ported from: https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/blob/54fbaafdc34716811751bea5032700e78f5a0f33/sdk/include/FidelityFX/gpu/fsr1/ffx_fsr1.h

#include "ReShade.fxh"

uniform float amount <
    ui_type = "drag";
    ui_label = "Amount";
    ui_min = 0.0;
    ui_max = 1.0;
> = 1.0;

uniform int framecount < source = "framecount"; >;

sampler2D samplerColor
{
    Texture = ReShade::BackBufferTex;
    SRGBTexture = true;
};

// http://www.jcgt.org/published/0009/03/02/
uint4 pcg4d(uint4 v)
{
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.w;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v.w += v.y * v.z;
    v ^= v >> 16u;
    v.x += v.y * v.w;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v.w += v.y * v.z;
    return v;
}

float4 FsrLfga(float4 pos : SV_Position, float2 texcoord : TEXCOORD0) : SV_Target
{
    // Approximated Gaussian noise in range [-0.5, 0.5].
    const uint4 noise = pcg4d(uint4(pos.xy, framecount & 64, 0u));
    const uint4 sum1 = (noise & 0xFFFFu) + (noise >> 16u);
    const float gaus_noise = float(sum1.x + sum1.y + sum1.z + sum1.w) * (0.125 / 65535.0) - 0.5;
    
    float4 color = tex2D(samplerColor, texcoord);
    color.rgb = color.rgb + gaus_noise * amount * min(1.0 - color.rgb, color.rgb);
    return color;
}

technique LFGA < ui_label = "AMD FidelityFX Linear Film Grain Aplicator"; >
{
    pass
    {
        VertexShader = PostProcessVS;
        PixelShader = FsrLfga;
        SRGBWriteEnable = true;
    }
}
