#include "Include/GraphicalUpgradeCB.hlsli.h"
#include "Include/AMD_FFX_CAS.hlsli"
#include "Include/Noise.hlsli"
#include "Include/Color.hlsli"

Texture2D t0 : register(t0);

#ifndef SHARPNESS
#define SHARPNESS 0.0
#endif

#ifndef AMOUNT
#define AMOUNT 0.0
#endif

float4 main(float4 pos : SV_Position) : SV_Target
{
    float4 color = amd_ffx_cas(t0, pos.xy, SHARPNESS);
    color.rgb = film_grain(color.rgb, uint4(pos.xy, noise_index, 0u), AMOUNT);
    color.rgb = srgb(color.rgb);
    color.rgb = dither(color.rgb, uint3(pos.xy, noise_index), 10u);
    return color;
}