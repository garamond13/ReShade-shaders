#include "Include/Color.hlsli"

#define cmp
#define asfloatbits(value) asfloat((asuint(value) * 3u) * 0xaaaaaaabu)

Texture2D<float4> t0 : register(t0);
SamplerState s0_s : register(s0);

cbuffer cb0 : register(b0)
{
  float4 cb0[2];
}

void main(
  linear noperspective float4 v0 : SV_POSITION0,
  out float4 o0 : SV_TARGET0)
{
  float4 r1;
  uint4 r0;

  r0.xy = asuint((float2)(-cb0[0].xy + v0.xy));
  r0.xy = asuint((float2)(asfloat(r0.xy) / cb0[0].zw));
  r0.zw = cmp(float2(0.15625,0.935185194) < asfloat(r0.xy)) ? ~0u : 0u;
  r1.x = cb0[1].x * 0.6875 + 0.15625;
  r1.x = asfloat(cmp(asfloat(r0.x) < r1.x) ? ~0u : 0u);
  r1.x = asfloatbits(asint(r0.z) & asint(r1.x));
  r1.x = asfloatbits(asint(r0.w) & asint(r1.x));
  r1.y = asfloat(cmp(asfloat(r0.y) < 0.937037051) ? ~0u : 0u);
  r1.x = asfloatbits(asint(r1.y) & asint(r1.x));
  if (asuint(r1.x) != 0) {
    o0.xyzw = float4(0.768627465,0.423529416,0.0509803928,1.0);

    // Delinearized output.
    o0.xyz = srgb(o0.xyz);

    return;
  } else {
    r1.x = asfloat(cmp(asfloat(r0.x) < 0.84375) ? ~0u : 0u);
    r0.z = (uint)(asint(r0.z) & asint(r1.x));
    r0.z = (uint)(asint(r0.w) & asint(r0.z));
    r0.z = (uint)(asint(r1.y) & asint(r0.z));
    if (r0.z != 0) {
      o0.xyzw = float4(0.899999976,0.899999976,0.899999976,1.0);

      // Delinearized output.
      o0.xyz = srgb(o0.xyz);

      return;
    } else {
      r0.z = cmp(cb0[1].y == 1.0) ? ~0u : 0u;
      if (r0.z != 0) {
        r0.xyzw = asuint((float4)(t0.Sample(s0_s, asfloat(r0.xy)).xyzw));

        // The original linearized ouput for the original _srgb render target.
        //r0.xyzw = asuint((float4)(log2(asfloat(r0.xyzw))));
        //r0.xyzw = asuint((float4)(float4(2.20000005,2.20000005,2.20000005,2.20000005) * asfloat(r0.xyzw)));
        //o0.xyzw = exp2(asfloat(r0.xyzw));

        // Non linearized output.
        o0.xyzw = asfloat(r0.xyzw);

        return;
      } else {
        o0.xyzw = float4(0.0,0.0,0.0,1.0);
        return;
      }
    }
  }
}