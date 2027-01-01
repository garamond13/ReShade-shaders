#ifndef __SMOOTH_SATURATE_HLSLI__
#define __SMOOTH_SATURATE_HLSLI__

// x - input
// k - peak, should be in range (0, +inf)
// s - shoulder start, should be in range [0, k)
// p - shoulder sharpness, for s = 0 should be in range (0, +inf) and for s > 0 should be in range (1, +inf)
//
// f(x) = x for 0 <= x < s
// f(x) = s + (k - s) * (x - s) * ((k - s)^p + (x - s)^p)^(-1 / p) for x >= s
//
// Returns input in range [0, k).
#define SMOOTH_SATURATE_TEMPLATE(T)                                                                      \
T smooth_saturate(T x, float k, float s, float p)                                                        \
{                                                                                                        \
    x = max(0.0, x);                                                                                     \
    const T x_minus_s = x - s;                                                                           \
    const float k_minus_s = k - s;                                                                       \
    return x < s ? x : s + k_minus_s * x_minus_s * pow(pow(k_minus_s, p) + pow(x_minus_s, p), -1.0 / p); \
}                                                                                                        \

// Generate functions.
SMOOTH_SATURATE_TEMPLATE(float)
SMOOTH_SATURATE_TEMPLATE(float2)
SMOOTH_SATURATE_TEMPLATE(float3)
SMOOTH_SATURATE_TEMPLATE(float4)

#undef SMOOTH_SATURATE_TEMPLATE

// x - input
// k - peak, should be in range (0, +inf)
// w - white/clip point, should be in range [k, +inf)
// s - shoulder start, should be in range [0, k)
// p - shoulder sharpness, for s = 0 should be in range (0, +inf) and for s > 0 should be in range (1, +inf)
//
// f(x) = x for 0 <= x < s
// f(x) = s + (k - s) * (w - s) * (x - s) * ((k - s)^p * (w - s)^p + ((w - s)^p - (k - s)^p) * (x - s)^p)^(-1 / p) for s <= x <= w
// f(x) = k for x > w
//
// Returns input in range [0, k].
#define SMOOTH_SATURATE_TEMPLATE(T)                                                                                                                                            \
T smooth_saturate(T x, float k, float w, float s, float p)                                                                                                                     \
{                                                                                                                                                                              \
    x = max(0.0, x);                                                                                                                                                           \
    const T x_minus_s = x - s;                                                                                                                                                 \
    const float k_minus_s = k - s;                                                                                                                                             \
    const float w_minus_s = w - s;                                                                                                                                             \
    const float k_minus_s_to_p = pow(k_minus_s, p);                                                                                                                            \
    const float w_minus_s_to_p = pow(w_minus_s, p);                                                                                                                            \
    return x < s ? x : min(s + k_minus_s * w_minus_s * x_minus_s * pow(k_minus_s_to_p * w_minus_s_to_p + (w_minus_s_to_p - k_minus_s_to_p) * pow(x_minus_s, p), -1.0 / p), k); \
}                                                                                                                                                                              \

// Generate functions.
SMOOTH_SATURATE_TEMPLATE(float)
SMOOTH_SATURATE_TEMPLATE(float2)
SMOOTH_SATURATE_TEMPLATE(float3)
SMOOTH_SATURATE_TEMPLATE(float4)

#undef SMOOTH_SATURATE_TEMPLATE

// x - input
// k - peak, should be in range (0, +inf)
// t - toe end, should be in range (0, s]
// r - toe power, should be in range [0, +inf)
// q - toe sharpness, should be in range (2, +inf)
// c - toe strength, should be in range [0, +inf)
// s - shoulder start, should be in range [t, k)
// p - shoulder sharpness, should be in range (1, +inf)
//
// f(x) = (x / t)^r * x / ((x / t)^r + c * (1 - x / t)^q) for 0 <= x < t
// f(x) = x for t <= x <= s
// f(x) = s + (k - s) * (x - s) * ((k - s)^p + (x - s)^p)^(-1 / p) for x >= s
//
// Returns input in range [0, k).
#define SMOOTH_SATURATE_TEMPLATE(T)                                                                      \
T smooth_saturate(T x, float k, float t, float r, float q, float c, float s, float p)                    \
{                                                                                                        \
    x = max(0.0, x);                                                                                     \
    const T x_over_t = x / t;                                                                            \
    const T x_over_t_to_r = r == 0.0 ? 1.0 : pow(x_over_t, r);                                           \
    const T toe = x_over_t_to_r * x / (x_over_t_to_r + c * pow(1.0 - x_over_t, q));                      \
    const T x_minus_s = x - s;                                                                           \
    const float k_minus_s = k - s;                                                                       \
    const T shoulder = s + k_minus_s * x_minus_s * pow(pow(k_minus_s, p) + pow(x_minus_s, p), -1.0 / p); \
    return x > s ? shoulder : (x < t ? toe : x);                                                         \
}                                                                                                        \

// Generate functions.
SMOOTH_SATURATE_TEMPLATE(float)
SMOOTH_SATURATE_TEMPLATE(float2)
SMOOTH_SATURATE_TEMPLATE(float3)
SMOOTH_SATURATE_TEMPLATE(float4)

#undef SMOOTH_SATURATE_TEMPLATE

// x - input
// k - peak, should be in range (0, +inf)
// w - white/clip point, should be in range [k, +inf)
// t - toe end, should be in range (0, s]
// r - toe power, should be in range [0, +inf)
// q - toe sharpness, should be in range (2, +inf)
// c - toe strength, should be in range [0, +inf)
// s - shoulder start, should be in range [t, k)
// p - shoulder sharpness, should be in range (1, +inf)
//
// f(x) = (x / t)^r * x / ((x / t)^r + c * (1 - x / t)^q) for 0 <= x < t
// f(x) = x for t <= x <= s
// f(x) = s + (k - s) * (w - s) * (x - s) * ((k - s)^p * (w - s)^p + ((w - s)^p - (k - s)^p) * (x - s)^p)^(-1 / p) for s <= x <= w
// f(x) = k for x > w
//
// Returns input in range [0, k].
#define SMOOTH_SATURATE_TEMPLATE(T)                                                                                                                                            \
T smooth_saturate(T x, float k, float w, float t, float r, float q, float c, float s, float p)                                                                                 \
{                                                                                                                                                                              \
    x = max(0.0, x);                                                                                                                                                           \
    const T x_over_t = x / t;                                                                                                                                                  \
    const T x_over_t_to_r = r == 0.0 ? 1.0 : pow(x_over_t, r);                                                                                                                 \
    const T toe = x_over_t_to_r * x / (x_over_t_to_r + c * pow(1.0 - x_over_t, q));                                                                                            \
    const T x_minus_s = x - s;                                                                                                                                                 \
    const float k_minus_s = k - s;                                                                                                                                             \
    const float w_minus_s = w - s;                                                                                                                                             \
    const float k_minus_s_to_p = pow(k_minus_s, p);                                                                                                                            \
    const float w_minus_s_to_p = pow(w_minus_s, p);                                                                                                                            \
    const T shoulder = min(s + k_minus_s * w_minus_s * x_minus_s * pow(k_minus_s_to_p * w_minus_s_to_p + (w_minus_s_to_p - k_minus_s_to_p) * pow(x_minus_s, p), -1.0 / p), k); \
    return x > s ? shoulder : (x < t ? toe : x);                                                                                                                               \
}                                                                                                                                                                              \

// Generate functions.
SMOOTH_SATURATE_TEMPLATE(float)
SMOOTH_SATURATE_TEMPLATE(float2)
SMOOTH_SATURATE_TEMPLATE(float3)
SMOOTH_SATURATE_TEMPLATE(float4)

#undef SMOOTH_SATURATE_TEMPLATE

// Inverse functions.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// x - input
// k - peak
// s - shoulder start
// p - shoulder sharpness
//
// f(x) = x for 0 <= x < s
// f(x) = s + (k - s) * (x - s) * ((k - s)^p - (x - s)^p)^(-1 / p) for x >= s
//
// Returns input in range [0, +inf).
#define SMOOTH_SATURATE_TEMPLATE(T)                                                                      \
T inv_smooth_saturate(T x, float k, float s, float p)                                                    \
{                                                                                                        \
    x = clamp(x, 0.0, asfloat(asuint(k) - 17u));                                                         \
    const T x_minus_s = x - s;                                                                           \
    const float k_minus_s = k - s;                                                                       \
    return x < s ? x : s + k_minus_s * x_minus_s * pow(pow(k_minus_s, p) - pow(x_minus_s, p), -1.0 / p); \
}                                                                                                        \

// Generate functions.
SMOOTH_SATURATE_TEMPLATE(float)
SMOOTH_SATURATE_TEMPLATE(float2)
SMOOTH_SATURATE_TEMPLATE(float3)
SMOOTH_SATURATE_TEMPLATE(float4)

#undef SMOOTH_SATURATE_TEMPLATE

// x - input
// k - peak
// w - white/clip point
// s - shoulder start
// p - shoulder sharpness
//
// f(x) = x for 0 <= x < s
// f(x) = s + (k - s) * (w - s) * (x - s) * ((k - s)^p * (w - s)^p - ((w - s)^p - (k - s)^p) * (x - s)^p)^(-1 / p) for x >= s
//
// Returns input in range [0, w].
#define SMOOTH_SATURATE_TEMPLATE(T)                                                                                                                                    \
T inv_smooth_saturate(T x, float k, float w, float s, float p)                                                                                                         \
{                                                                                                                                                                      \
    x = clamp(x, 0.0, k);                                                                                                                                              \
    const T x_minus_s = x - s;                                                                                                                                         \
    const float k_minus_s = k - s;                                                                                                                                     \
    const float w_minus_s = w - s;                                                                                                                                     \
    const float k_minus_s_to_p = pow(k_minus_s, p);                                                                                                                    \
    const float w_minus_s_to_p = pow(w_minus_s, p);                                                                                                                    \
    return x < s ? x : s + k_minus_s * w_minus_s * x_minus_s * pow(k_minus_s_to_p * w_minus_s_to_p - (w_minus_s_to_p - k_minus_s_to_p) * pow(x_minus_s, p), -1.0 / p); \
}                                                                                                                                                                      \

// Generate functions.
SMOOTH_SATURATE_TEMPLATE(float)
SMOOTH_SATURATE_TEMPLATE(float2)
SMOOTH_SATURATE_TEMPLATE(float3)
SMOOTH_SATURATE_TEMPLATE(float4)

#undef SMOOTH_SATURATE_TEMPLATE

#endif // __SMOOTH_SATURATE_HLSLI__