#ifndef __DEBUG_HLSLI__
#define __DEBUG_HLSLI__

#include "Include/Math.hlsli"

float3 heatmap(float3 color, float w)
{
    const float3 black = 0.0;
    const float3 white = 1.0;
    const float3 red = float3(1.0, 0.0, 0.0);
    const float3 yellow = float3(1.0, 1.0, 0.0);
    const float3 green = float3(0.0, 1.0, 0.0);

    color = max(0.0, color);
    const float k = max3(color.r, color.g, color.b);
    if (k <= 1.0) {
        return lerp(black, white, k);
    }
    else if (k <= w) {
        return lerp(red, yellow, saturate((k - 1.0) / (w - 1.0)));
    }
    return green;
}

#endif // __DEBUG_HLSLI__