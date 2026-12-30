#ifndef __COLOR_HLSLI__
#define __COLOR_HLSLI__

float get_luma(float3 color)
{
    return dot(color, float3(0.2126, 0.7152, 0.0722));
}

#define COLOR_TEMPLATE(T) \
T reinhard(T x)           \
{                         \
    x = max(0.0, x);      \
    return x / (1.0 + x); \
}                         \

// Generate functions.
COLOR_TEMPLATE(float)
COLOR_TEMPLATE(float2)
COLOR_TEMPLATE(float3)
COLOR_TEMPLATE(float4)

#undef COLOR_TEMPLATE

#define COLOR_TEMPLATE(T)                         \
T inv_reinhard(T x)                               \
{                                                 \
    x = clamp(x, 0.0, asfloat(asuint(1.0) - 1u)); \
    return x / (1.0 - x);                         \
}                                                 \

// Generate functions.
COLOR_TEMPLATE(float)
COLOR_TEMPLATE(float2)
COLOR_TEMPLATE(float3)
COLOR_TEMPLATE(float4)

#undef COLOR_TEMPLATE

float3 reinhard_luma(float3 color)
{
    color = max(0.0, color);
    return color / (1.0 + get_luma(color));
}

float3 inv_reinhard_luma(float3 color)
{
    color = clamp(color, 0.0, asfloat(asuint(1.0) - 1u));
    return color / (1.0 - get_luma(color));
}

// m - mid/anchor point, should be in range (0, +inf]
// p - contrast strength, should be in range [0, +inf]
float3 contrast(float3 color, float m, float p)
{
    return m * pow(color * rcp(m), p);
}

// Handles vertical/horizontal strips and square atlases.
float3 load_lut_2d(Texture2D lut, uint3 index, uint lut_size, uint tex_width)
{
    const uint tiles_per_row = max(1u, tex_width / lut_size);

    // Expensive, but compiler should optmize if possible.
    const uint tile_x = index.z % tiles_per_row;
    const uint tile_y = index.z / tiles_per_row;

    const uint x = index.x + tile_x * lut_size;
    const uint y = index.y + tile_y * lut_size;

    return lut.Load(int3(x, y, 0)).rgb;
}

float3 sample_tetrahedral(Texture2D lut, float3 color, uint lut_size, uint tex_width)
{
    const float3 coord = saturate(color) * float(lut_size - 1u);

    // See https://doi.org/10.2312/egp.20211031
    //

    const float3 r = frac(coord);
    bool cond;
    float3 s = 0.0;
    uint3 vert2 = 0u;
    uint3 vert3 = 1u;
    const bool3 c = r.xyz >= r.yzx;
    const bool c_xy = c.x;
    const bool c_yz = c.y;
    const bool c_zx = c.z;
    const bool c_yx = !c.x;
    const bool c_zy = !c.y;
    const bool c_xz = !c.z;

    cond = c_xy && c_yz;
    s = cond ? r.xyz : s;
    vert2.x = cond ? 1u : vert2.x;
    vert3.z = cond ? 0u : vert3.z;

    cond = c_xz && c_zy;
    s = cond ? r.xzy : s;
    vert2.x = cond ? 1u : vert2.x;
    vert3.y = cond ? 0u : vert3.y;

    cond = c_zx && c_xy;
    s = cond ? r.zxy : s;
    vert2.z = cond ? 1u : vert2.z;
    vert3.y = cond ? 0u : vert3.y;

    cond = c_zy && c_yx;
    s = cond ? r.zyx : s;
    vert2.z = cond ? 1u : vert2.z;
    vert3.x = cond ? 0u : vert3.x;

    cond = c_yz && c_zx;
    s = cond ? r.yzx : s;
    vert2.y = cond ? 1u : vert2.y;
    vert3.x = cond ? 0u : vert3.x;

    cond = c_yx && c_xz;
    s = cond ? r.yxz : s;
    vert2.y = cond ? 1u : vert2.y;
    vert3.z = cond ? 0u : vert3.z;

    const float4 bary = float4(1.0 - s.x, s.z, s.x - s.y, s.y - s.z);

    //

    // Interpolate between 4 vertices using barycentric weights.
    const uint3 base = floor(coord);
    const float3 v0 = load_lut_2d(lut, base, lut_size, tex_width) * bary.x;
    const float3 v1 = load_lut_2d(lut, base + 1u, lut_size, tex_width) * bary.y;
    const float3 v2 = load_lut_2d(lut, base + vert2, lut_size, tex_width) * bary.z;
    const float3 v3 = load_lut_2d(lut, base + vert3, lut_size, tex_width) * bary.w;
    return v0 + v1 + v2 + v3;
}

float3 sample_tetrahedral(Texture3D lut, float3 color, uint lut_size)
{
    const float3 coord = saturate(color) * float(lut_size - 1u);

    // See https://doi.org/10.2312/egp.20211031
    //

    const float3 r = frac(coord);
    bool cond;
    float3 s = 0.0;
    int3 vert2 = 0;
    int3 vert3 = 1;
    const bool3 c = r.xyz >= r.yzx;
    const bool c_xy = c.x;
    const bool c_yz = c.y;
    const bool c_zx = c.z;
    const bool c_yx = !c.x;
    const bool c_zy = !c.y;
    const bool c_xz = !c.z;

    cond = c_xy && c_yz;
    s = cond ? r.xyz : s;
    vert2.x = cond ? 1 : vert2.x;
    vert3.z = cond ? 0 : vert3.z;

    cond = c_xz && c_zy;
    s = cond ? r.xzy : s;
    vert2.x = cond ? 1 : vert2.x;
    vert3.y = cond ? 0 : vert3.y;

    cond = c_zx && c_xy;
    s = cond ? r.zxy : s;
    vert2.z = cond ? 1 : vert2.z;
    vert3.y = cond ? 0 : vert3.y;

    cond = c_zy && c_yx;
    s = cond ? r.zyx : s;
    vert2.z = cond ? 1 : vert2.z;
    vert3.x = cond ? 0 : vert3.x;

    cond = c_yz && c_zx;
    s = cond ? r.yzx : s;
    vert2.y = cond ? 1 : vert2.y;
    vert3.x = cond ? 0 : vert3.x;

    cond = c_yx && c_xz;
    s = cond ? r.yxz : s;
    vert2.y = cond ? 1 : vert2.y;
    vert3.z = cond ? 0 : vert3.z;

    const float4 bary = float4(1.0 - s.x, s.z, s.x - s.y, s.y - s.z);

    //

    // Interpolate between 4 vertices using barycentric weights.
    const int3 base = floor(coord);
    const float3 v0 = lut.Load(int4(base, 0)).rgb * bary.x;
    const float3 v1 = lut.Load(int4(base + 1, 0)).rgb * bary.y;
    const float3 v2 = lut.Load(int4(base + vert2, 0)).rgb * bary.z;
    const float3 v3 = lut.Load(int4(base + vert3, 0)).rgb * bary.w;
    return v0 + v1 + v2 + v3;
}

float3 srgb(float3 color)
{
    return color < 0.0031308 ? 12.92 * color : 1.055 * pow(color, 1.0 / 2.4) - 0.055;
}

float3 inv_srgb(float3 color)
{
    return color < 0.04045 ? color / 12.92 : pow((color + 0.055) / 1.055, 2.4);
}

float3 rgb_to_ycocg(float3 color)
{
    const float y = dot(color, float3(0.25, 0.5, 0.25));
    const float co = dot(color, float3(0.5, 0.0, -0.5));
    const float cg = dot(color, float3(-0.25, 0.5, -0.25));
    return float3(y, co, cg);
}

float3 ycocg_to_rgb(float3 color)
{
    const float r = dot(color, float3(1.0, 1.0, -1.0));
    const float g = dot(color, float3(1.0, 0.0, 1.0));
    const float b = dot(color, float3(1.0, -1.0, -1.0));
    return float3(r, g, b);
}

#endif // __COLOR_HLSLI__