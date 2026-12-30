#include "Include/GraphicalUpgradeCB.hlsli.h"
#include "Include/Math.hlsli"

cbuffer _Globals : register(b12)
{
    float4 SceneShadowsAndDesaturation : packoffset(c0);
    float4 SceneInverseHighLights : packoffset(c1);
    float4 SceneMidTones : packoffset(c2);
    float4 SceneScaledLuminanceWeights : packoffset(c3);
    float4 GammaColorScaleAndInverse : packoffset(c4);
    float4 GammaOverlayColor : packoffset(c5);
    float4 RenderTargetExtent : packoffset(c6);
    float2 DownsampledDepthScale : packoffset(c7);
    float2 BloomScaleAndThreshold : packoffset(c7.z);
    float4 PackedParameters : packoffset(c8);
    float4 PackedParameters2 : packoffset(c9);
    float4 MinMaxBlurClamp : packoffset(c10);
    float4x4 CameraDelta : packoffset(c11);
    float4 MotionBlurSettings : packoffset(c15);
}

SamplerState smp : register(s1); // Should be linear clamp.
Texture2D tex : register(t0);

#ifndef THRESHOLD
#define THRESHOLD 0
#endif

// Optimized from standard e^(-x * x / (2 * s * s)) to 2^(-s * x * x)
// Sigma conversion from standard: 1 / ln(4) / (s * s)
float get_gaussian_weight(float x)
{
    return exp2(-sigma * x * x);
}

// Effective threshold used by the original bloom.
float3 threshold(float3 color)
{
    const float k = max3(color.r, color.g, color.b);
    const float mask = saturate((k - BloomScaleAndThreshold.y) * 0.5);
    return color * mask * BloomScaleAndThreshold.x;
}

// Samples one axis at a time.
float4 downsample_ps(float4 pos : SV_Position, float2 texcoord : TEXCOORD) : SV_Target
{
    // Calculate fractional part and texel center.
    const float f = dot(frac(texcoord * src_size - 0.5), axis);
    const float2 tc = texcoord - f * inv_src_size * axis;

    float3 csum = 0.0;
    float wsum = 0.0;

    // Optimized, we are processing 2 samples per linear texture fetch.
    for (float i = 1.0 - radius; i <= radius; i += 2.0) {
        const float w1 = get_gaussian_weight(i - f);
        const float w2 = get_gaussian_weight(i + 1.0 - f);
        const float w12 = w1 + w2;
        const float offset = (i * w1 + (i + 1.0) * w2) / w12;
        csum += tex.SampleLevel(smp, tc + offset * inv_src_size * axis, 0.0).rgb * w12;
        wsum += w12;
    }

    // Normalize.
    csum /= wsum;

    #if THRESHOLD
    csum = threshold(csum);
    #endif

    return float4(csum, 1.0);
}

// From https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare/
float4 upsample_ps(float4 pos : SV_Position, float2 texcoord : TEXCOORD) : SV_Target
{
    const float3 a = tex.SampleLevel(smp, texcoord, 0.0, int2(-1, 1)).rgb;
    const float3 b = tex.SampleLevel(smp, texcoord, 0.0, int2(0, 1)).rgb;
    const float3 c = tex.SampleLevel(smp, texcoord, 0.0, int2(1, 1)).rgb;
    const float3 d = tex.SampleLevel(smp, texcoord, 0.0, int2(-1, 0)).rgb;
    const float3 e = tex.SampleLevel(smp, texcoord, 0.0).rgb;
    const float3 f = tex.SampleLevel(smp, texcoord, 0.0, int2(1, 0)).rgb;
    const float3 g = tex.SampleLevel(smp, texcoord, 0.0, int2(-1, -1)).rgb;
    const float3 h = tex.SampleLevel(smp, texcoord, 0.0, int2(0, -1)).rgb;
    const float3 i = tex.SampleLevel(smp, texcoord, 0.0, int2(1, -1)).rgb;

    return float4(e * 0.25 + (b + d + f + h) * 0.125 + (a + c + g + i) * 0.0625, 1.0);
}