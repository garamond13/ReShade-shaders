Texture2D<float4> t1 : register(t1); // Dirt texture.
Texture2D<float4> t0 : register(t0);
SamplerState s1_s : register(s1);
SamplerState s0_s : register(s0);

cbuffer cb3 : register(b3)
{
  float4 cb3[9];
}

#ifndef DISABLE_LENS_DIRT
#define DISABLE_LENS_DIRT 0
#endif

// 3Dmigoto declarations
#define cmp -

void main(
  float4 v0 : SV_Position0,
  out float4 o0 : SV_Target0)
{
  float4 r0,r1;
  uint4 bitmask, uiDest;
  float4 fDest;

  r0.xy = (int2)v0.xy;
  r0.zw = (int2)cb3[4].zw;
  r0.xy = (int2)-r0.zw + (int2)r0.xy;
  r0.xy = (int2)r0.xy;
  r0.xy = float2(0.5,0.5) + r0.xy;
  r0.xy = r0.xy / cb3[3].xy;
  r0.zw = trunc(cb3[4].xy);
  r0.xy = r0.xy * cb3[1].xy + r0.zw;
  r0.xy = r0.xy / cb3[0].xy;
  r1.xyzw = float4(0.5,0.5,0.5,0.5) + cb3[5].xyzw;
  r1.xyzw = r1.xyzw / cb3[0].xyxy;
  r0.xy = max(r1.xy, r0.xy);
  r0.xy = min(r0.xy, r1.zw);
  r0.xyz = t0.SampleLevel(s0_s, r0.xy, 0).xyz;
  r1.xy = cb3[8].xy * v0.xy;

  #if DISABLE_LENS_DIRT
  // Dirt (t1) = 0.
  o0.xyz = cb3[6].xyz * r0.xyz;
  #else
  r1.xyz = t1.Sample(s1_s, r1.xy).xyz;
  r1.xyz = cb3[7].xyz * r1.xyz + cb3[6].xyz;
  o0.xyz = r1.xyz * r0.xyz;
  #endif

  o0.w = 0;
  return;
}