#ifndef __FULLSCREEN_TRIANGLE_HLSLI__
#define __FULLSCREEN_TRIANGLE_HLSLI__

void fullscreen_triangle(uint vertex_id, out float4 position, out float2 texcoord)
{
    texcoord = float2((vertex_id << 1u) & 2u, vertex_id & 2u);
    position = float4(texcoord * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

#endif // __FULLSCREEN_TRIANGLE_HLSLI__