// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// Shared shader math. The HLSL/GLSL variants use the same uniforms, geometry,
// light, fog, water ripple and snow equations; no API receives extra features.
inline const char* gl_vertex=R"(
#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 color;
uniform vec4 c[8];
out vec3 wp; out vec3 wn; out vec4 pigment;
void main(){
 float tag=floor(color.a/2.0);vec3 pos=position;
 if(tag==1.0)pos.z+=0.32*sin(c[6].w*.8);
 if(tag==2.0)pos.x+=0.32*sin(c[6].w*.8);
 if(tag==3.0)pos.z+=0.52*sin(c[6].w*.5);
 vec4 q=vec4(pos,1.0);
 vec4 p=vec4(dot(c[0],q),dot(c[1],q),dot(c[2],q),dot(c[3],q));
 gl_Position=vec4(p.xy,p.z*2.0-p.w,p.w);
 wp=pos;wn=normal;pigment=vec4(color.rgb,color.a-tag*2.0);
}
)";
inline const char* gl_fragment=R"(
#version 330 core
uniform vec4 c[8];
in vec3 wp; in vec3 wn; in vec4 pigment; out vec4 outColor;
void main(){
 vec3 n=normalize(wn);vec3 col=pigment.rgb;
 float grain=0.97+0.03*sin(wp.x*7.3+wp.z*9.1)*sin(wp.y*8.2-wp.z*5.7);
 float water=step(1.4,pigment.a);
 float wave=0.65*sin(wp.x*6.0+wp.z*2.2+c[6].w*2.0)+0.35*cos(wp.z*8.0+wp.x*3.1-c[6].w*1.7);
 col=mix(col,col+vec3(0.028,0.055,0.07)*wave,water);
 float road=step(0.21,pigment.a)*(1.0-step(0.28,pigment.a));
 float snow=c[7].x*smoothstep(0.18,0.85,n.y)*(1.0-water)*(1.0-road*.82);
 col=mix(col,vec3(.80,.86,.91),snow*.88);
 float lit=(.38+.62*max(dot(n,c[4].xyz),0.0))*c[4].w;
 float amber=step(.50,pigment.a)*(1.0-step(.52,pigment.a))*c[7].y;
 vec3 shade=col*grain*lit+amber*vec3(.62,.36,.11);
 shade+=water*pow(max(dot(reflect(-c[4].xyz,n),normalize(c[6].xyz-wp)),0.0),24.0)*c[4].w*.4;
 float fog=clamp(length(c[6].xyz-wp)*c[5].w,0.0,.85);
 outColor=vec4(mix(shade,c[5].rgb,fog),1.0);
}
)";
inline const char* hlsl=R"(
#ifdef LEGACY
float4 c[8] : register(c0);
#define POS POSITION
#define PIX COLOR0
#else
cbuffer Frame : register(b0){float4 c[8];};
#define POS SV_POSITION
#define PIX SV_TARGET
#endif
struct Input{float3 position:POSITION;float3 normal:NORMAL;float4 color:TEXCOORD0;};
struct Varying{float4 position:POS;float3 wp:TEXCOORD0;float3 wn:TEXCOORD1;float4 pigment:TEXCOORD2;};
Varying VS(Input i){Varying o;float tag=floor(i.color.a/2.0);float3 pos=i.position;if(tag==1)pos.z+=.32*sin(c[6].w*.8);if(tag==2)pos.x+=.32*sin(c[6].w*.8);if(tag==3)pos.z+=.52*sin(c[6].w*.5);float4 q=float4(pos,1);o.position=float4(dot(c[0],q),dot(c[1],q),dot(c[2],q),dot(c[3],q));o.wp=pos;o.wn=i.normal;o.pigment=float4(i.color.rgb,i.color.a-tag*2.0);return o;}
struct PixelIn{float3 wp:TEXCOORD0;float3 wn:TEXCOORD1;float4 pigment:TEXCOORD2;};
float4 PS(PixelIn i):PIX{
 float3 wp=i.wp,n=normalize(i.wn),col=i.pigment.rgb;float grain=.97+.03*sin(wp.x*7.3+wp.z*9.1)*sin(wp.y*8.2-wp.z*5.7);
 float water=step(1.4,i.pigment.a);float wave=.65*sin(wp.x*6+wp.z*2.2+c[6].w*2)+.35*cos(wp.z*8+wp.x*3.1-c[6].w*1.7);
 col=lerp(col,col+float3(.028,.055,.07)*wave,water);float road=step(.21,i.pigment.a)*(1-step(.28,i.pigment.a));float snow=c[7].x*smoothstep(.18,.85,n.y)*(1-water)*(1-road*.82);col=lerp(col,float3(.80,.86,.91),snow*.88);
 float lit=(.38+.62*max(dot(n,c[4].xyz),0))*c[4].w;float amber=step(.50,i.pigment.a)*(1-step(.52,i.pigment.a))*c[7].y;
 float3 shade=col*grain*lit+amber*float3(.62,.36,.11);
 shade+=water*pow(max(dot(reflect(-c[4].xyz,n),normalize(c[6].xyz-wp)),0),24)*c[4].w*.4;
 float fog=clamp(length(c[6].xyz-wp)*c[5].w,0,.85);return float4(lerp(shade,c[5].rgb,fog),1);
}
)";
