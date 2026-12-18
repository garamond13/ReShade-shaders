#include "Include/Color.hlsli"
#include "Include/Noise.hlsli"
#include "Include/GraphicalUpgradeCB.hlsli.h"

#define cmp

Texture2D<float4> t0 : register(t0);
SamplerState s1_s : register(s1);

cbuffer cb3 : register(b3)
{
  float4 cb3[18];
}

void main(
  linear noperspective float4 v0 : SV_Position0,
  float2 in_v1_xy : TEXCOORD0,
  float2 in_v1_zw : TEXCOORD2,
  out float4 o0 : SV_Target0)
{
  float4 v1 = 0;
  v1.xy = in_v1_xy;
  v1.zw = in_v1_zw;
  float4 r0,r1,r2,r3;

  r0.xy = cb3[17].zw * v0.xy;
  r0.zw = v0.xy * cb3[17].zw + -cb3[17].xy;
  r0.zw = r0.zw / cb3[17].xy;
  r1.x = dot(r0.zw, r0.zw);
  r1.x = sqrt(r1.x);
  r1.y = -cb3[16].y + r1.x;
  r1.y = saturate(cb3[16].z * r1.y);
  r2.xyz = t0.SampleLevel(s1_s, r0.xy, 0.0).xyz;
  r1.z = asfloat(cmp(0.0 < r1.y) ? ~0u : 0u);
  if (asuint(r1.z) != 0) {
    r1.y = r1.y * r1.y;
    r1.y = cb3[16].x * r1.y;
    r1.x = max(9.99999975e-05, r1.x);
    r1.x = r1.y / r1.x;
    r0.zw = r1.xx * r0.zw;
    r0.zw = cb3[17].zw * r0.zw;
    r0.xy = -r0.zw * float2(2.0,2.0) + r0.xy;
    r2.x = t0.SampleLevel(s1_s, r0.xy, 0.0).x;
    r0.xy = v0.xy * cb3[17].zw + -r0.zw;
    r2.y = t0.SampleLevel(s1_s, r0.xy, 0.0).y;
  }
  r0.xyz = log2(abs(r2.xyz));
  r0.xyz = cb3[8].xxx * r0.xyz;
  r0.xyz = exp2(r0.xyz);
  r0.xyz = r0.xyz * cb3[14].xxx + cb3[14].yyy;
  r0.xyz = max(float3(0.0,0.0,0.0), r0.xyz);
  r0.xyz = log2(r0.xyz);
  r0.xyz = cb3[14].zzz * r0.xyz;
  r0.xyz = exp2(r0.xyz);
  r0.w = dot(float3(0.298999995,0.587000012,0.114), r0.xyz);
  r1.xy = -cb3[10].xz + r0.ww;
  r1.xy = saturate(cb3[10].yw * r1.xy);
  r0.xyz = min(float3(1.0,1.0,1.0), r0.xyz);
  r0.xyz = log2(r0.xyz);
  r0.xyz = float3(2.20000005,2.20000005,2.20000005) * r0.xyz;
  r0.xyz = exp2(r0.xyz);
  r0.w = dot(float3(0.212599993,0.715200007,0.0722000003), r0.xyz);
  r2.xyzw = -cb3[12].xyzw + cb3[11].xyzw;
  r2.xyzw = r1.xxxx * r2.xyzw + cb3[12].xyzw;
  r3.xyzw = cb3[13].xyzw + -r2.xyzw;
  r1.xyzw = r1.yyyy * r3.xyzw + r2.xyzw;
  r0.xyz = r0.xyz + -r0.www;
  r0.xyz = r0.xyz * r1.www + r0.www;
  r0.xyz = saturate(r0.xyz * r1.xyz);
  r0.xyz = log2(r0.xyz);
  r0.xyz = float3(0.454545468,0.454545468,0.454545468) * r0.xyz;
  r0.xyz = exp2(r0.xyz);
  r1.xyz = cb3[9].xyz * r0.xyz;
  r2.xy = float2(-0.5,-0.5) + v1.zw;
  r0.w = dot(r2.xy, r2.xy);
  r0.w = sqrt(r0.w);
  r0.w = r0.w * 2.0 + -0.550000012;
  r2.w = saturate(1.21951222 * r0.w);
  r2.z = r2.w * r2.w;
  r2.xy = r2.zz * r2.zw;
  r0.w = dot(float4(-0.100000001,-0.104999997,1.12,0.0900000036), r2.xyzw);
  r0.w = min(0.939999998, r0.w);
  r2.xyz = log2(r1.xyz);
  r2.xyz = float3(2.20000005,2.20000005,2.20000005) * r2.xyz;
  r2.xyz = exp2(r2.xyz);
  r1.w = dot(r2.xyz, cb3[6].xyz);
  r1.w = saturate(1.0 + -r1.w);
  r1.w = cb3[6].w * r1.w;
  r0.w = saturate(r1.w * r0.w);
  r0.xyz = -r0.xyz * cb3[9].xyz + cb3[7].xyz;
  r0.xyz = r0.www * r0.xyz + r1.xyz;
  r0.w = cb3[15].y + -cb3[15].x;

  // Original out, gamma 2.2.
  //o0.xyz = saturate(r0.xyz * r0.www + cb3[15].xxx);

  // Dithered sRGB out.
  r0.xyz = saturate(r0.xyz * r0.www + cb3[15].xxx);
  r0.xyz = pow(r0.xyz, 2.2);
  r0.xyz = srgb(r0.xyz);
  o0.xyz = dither(r0.xyz, uint3(v0.xy, noise_index), 8);

  o0.w = 1.0;
}