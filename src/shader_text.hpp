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
 if(tag==4.0)pos.y+=.42*sin(c[6].w*1.2);
 if(tag==5.0){float p=clamp(c[6].w/25.,0.,1.);pos+=vec3(1.4*sin(p*10.6814),3.1+.6*sin(p*14.4513),-17+39*p);}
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
 float p=clamp(c[6].w/25.,0.,1.);
 vec3 firefly=vec3(1.4*sin(p*10.6814),3.1+.6*sin(p*14.4513),-17+39*p);
 vec3 delta=firefly-wp;
 if(abs(c[7].w-1.)<.1)shade+=col*vec3(1.0,.72,.22)*3.2*max(dot(n,normalize(delta+vec3(.0001))),0.)/(1.+dot(delta,delta));
 shade+=step(.68,pigment.a)*(1.-step(.74,pigment.a))*vec3(.95,.56,.13);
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
Varying VS(Input i){Varying o;float tag=floor(i.color.a/2.0);float3 pos=i.position;if(tag==1)pos.z+=.32*sin(c[6].w*.8);if(tag==2)pos.x+=.32*sin(c[6].w*.8);if(tag==3)pos.z+=.52*sin(c[6].w*.5);if(tag==4)pos.y+=.42*sin(c[6].w*1.2);if(tag==5){float p=saturate(c[6].w/25);pos+=float3(1.4*sin(p*10.6814),3.1+.6*sin(p*14.4513),-17+39*p);}if(tag>=6&&tag<=9){pos.y-=frac(c[6].w*.11+(tag-6)*.25)*9;pos.x+=.65*sin(c[6].w*.7+tag);}
 float4 q=float4(pos,1);o.position=float4(dot(c[0],q),dot(c[1],q),dot(c[2],q),dot(c[3],q));o.wp=pos;o.wn=i.normal;o.pigment=float4(i.color.rgb,i.color.a-tag*2.0);return o;}
// D3D9 links varyings by semantic; SM4/5 link the packed signature by
// register. Keep SV_POSITION in the SM4/5 input in the same order as VS.
#ifdef LEGACY
struct PixelIn{float3 wp:TEXCOORD0;float3 wn:TEXCOORD1;float4 pigment:TEXCOORD2;};
#else
#define PixelIn Varying
#endif
float4 PS(PixelIn i):PIX{
 float3 wp=i.wp,n=normalize(i.wn),col=saturate(i.pigment.rgb);
 float mat=i.pigment.a;
 float water=step(1.4,mat);
 float road=step(.20,mat)*(1-step(.29,mat));
 float foliage=step(.14,mat)*(1-step(.19,mat));
 float bark=step(.33,mat)*(1-step(.36,mat));
 float window=step(.50,mat)*(1-step(.53,mat));
 float flake=step(.75,mat)*(1-step(.79,mat));
 float grain=.97+.03*sin(wp.x*7.3+wp.z*9.1)*sin(wp.y*8.2-wp.z*5.7);
 float wave=.65*sin(wp.x*6+wp.z*2.2+c[6].w*2)+.35*cos(wp.z*8+wp.x*3.1-c[6].w*1.7);
 float snow=saturate(c[7].x*smoothstep(.08,.68,n.y)*(1-water)*(1-road*.85)*(1-window)*(1-bark)*(1-flake));
 float lit=(.38+.62*max(dot(n,c[4].xyz),0))*c[4].w;
 float amber=window*c[7].y;
#if defined(LEGACY) || defined(DX10_ADVANCED) || defined(DX11_ADVANCED)
 // Real material masks: masonry only on masonry, needles/bark on trees,
 // smooth snow on ground/roofs. Preserve the unperturbed snow coverage.
 float3 eye=normalize(c[6].xyz-wp);
 float3 light=normalize(c[4].xyz);
 float3 absn=abs(n);
 float masonry=max(step(.82,mat)*(1-step(.87,mat)),step(.98,mat)*(1-step(1.02,mat)));
 float wall=masonry*(1-smoothstep(.46,.83,absn.y));
 float2 uv=absn.x>absn.z?wp.zy:wp.xy;
 float2 brick=float2(uv.x*3.5+floor(uv.y*6)*.5,uv.y*6);
 float2 cell=frac(brick);
 float seam=1-smoothstep(.025,.095,min(min(cell.x,1-cell.x),min(cell.y,1-cell.y)));
 // Avoid high-frequency directional sine banding on snow; the second term
 // breaks the repeating pattern. Retain fine surface detail on exposed stone.
 float textureWave=.5*sin(wp.x*9.1+wp.z*7.7)*cos(wp.y*11.2-wp.z*6.3)+.5*sin(wp.z*15.7+wp.y*13.2)*cos(wp.x*12.1);
 float needles=sin(wp.y*29+wp.x*11+wp.z*13)*sin(wp.x*21-wp.z*19);
 float barkGrain=sin(wp.x*47+wp.z*41+2*sin(wp.y*7));
 float noise=lerp(textureWave,needles,foliage);
 noise=lerp(noise,barkGrain,bark);
 float rough=(1-water)*(1-window)*(1-flake)*(1-snow);
 float height=(.006*noise+.018*wall*(1-seam))*rough;
 float3 dx=ddx(wp),dy=ddy(wp);
 float3 r1=cross(dy,n),r2=cross(n,dx);
 float det=dot(dx,r1);
 float3 grad=sign(det)*(ddx(height)*r1+ddy(height)*r2);
 // Bound the perturbation, particularly at triangle/material boundaries.
 n=normalize(max(abs(det),.0001)*n-grad*.55);
 float3 waterN=normalize(float3(.13*cos(wp.x*6+wp.z*2.2+c[6].w*2),1,.10*sin(wp.z*8+wp.x*3.1-c[6].w*1.7)));
 n=normalize(lerp(n,waterN,water));
 col*=lerp(1+.12*noise,1,water);
 col*=1-.33*wall*seam;
 col=lerp(col,float3(.86,.91,.97)*(1+.045*textureWave),snow*.96);
 float diffuse=saturate(dot(n,light));
 float spec=pow(saturate(dot(n,normalize(light+eye))),lerp(20,56,water));
 float fresnel=pow(1-saturate(dot(eye,n)),5);
 float3 ambient=lerp(float3(.30,.34,.41),float3(.49,.53,.58),saturate(n.y));
 float3 shade=col*(ambient*lerp(.48,1.0,saturate(c[4].w)) + diffuse*c[4].w*float3(1.0,.97,.93))+spec*c[4].w*lerp(.055,.75,water);
 float3 sky=lerp(c[5].rgb,float3(.65,.78,.88),saturate(eye.y));
 shade=lerp(shade,lerp(shade,sky,.26+.68*fresnel)+float3(1,.85,.63)*spec*1.4,water);
 shade+=amber*float3(2.8,1.4,.32);
 float p=saturate(c[6].w/25);float3 delta=float3(1.4*sin(p*10.6814),3.1+.6*sin(p*14.4513),-17+39*p)-wp;
 if(abs(c[7].w-1)<.1)shade+=col*float3(1,.72,.22)*3.2*saturate(dot(n,normalize(delta+float3(.0001,.0001,.0001))))/(1+dot(delta,delta));
 shade+=step(.68,mat)*(1-step(.74,mat))*float3(1.9,.85,.18);
 shade=lerp(shade,float3(.88,.93,1.0),flake);
 float fog=1-exp(-length(c[6].xyz-wp)*c[5].w*(1.0+.15*c[7].x));
 shade=lerp(shade,c[5].rgb,saturate(fog));
 #if defined(LEGACY) || defined(DX11_ADVANCED)
 // Forward tone mapping; no claim of an HDR render-target on DX9.
 shade=shade/(1+.30*shade);
 shade=pow(max(shade,0),.82);
 #endif
 return float4(max(shade,0),1);
#else
 col=lerp(col,col+float3(.028,.055,.07)*wave,water);col=lerp(col,float3(.86,.91,.97),snow*.96);
 float3 shade=col*grain*lit+amber*float3(.62,.36,.11);
 shade+=water*pow(max(dot(reflect(-c[4].xyz,n),normalize(c[6].xyz-wp)),0),24)*c[4].w*.4;
 float fog=clamp(length(c[6].xyz-wp)*c[5].w,0,.85);return float4(lerp(shade,c[5].rgb,fog),1);
#endif
}
#if defined(DX10_ADVANCED) || defined(DX11_ADVANCED)
// Native SM4 geometry shader generates additional meadow detail from ground triangles.
Varying GroundBlade(float3 p,float3 n,float3 col){
 Varying o;float4 q=float4(p,1);
 o.position=float4(dot(c[0],q),dot(c[1],q),dot(c[2],q),dot(c[3],q));
 o.wp=p;o.wn=n;o.pigment=float4(col,.94);return o;
}
[maxvertexcount(6)]
void GS(triangle Varying input[3],inout TriangleStream<Varying> stream){
 stream.Append(input[0]);stream.Append(input[1]);stream.Append(input[2]);stream.RestartStrip();
 float3 p=(input[0].wp+input[1].wp+input[2].wp)/3.0;
 float3 n=normalize(input[0].wn+input[1].wn+input[2].wn);
 float seed=frac(sin(dot(p.xz,float2(53.72,71.91)))*12345.67);
 float coverage=.02+.02*c[7].z;
 if(abs(input[0].pigment.a-.94)<.005&&n.y>.75&&seed<coverage){
  float3 side=float3(.04*cos(seed*31.4),0,.04*sin(seed*31.4));
  float3 tip=p+float3(.07*sin(p.x+c[6].w),.22+seed*.22,.05);
  stream.Append(GroundBlade(p-side,n,float3(.12,.25,.06)));
  stream.Append(GroundBlade(p+side,n,float3(.16,.29,.08)));
  stream.Append(GroundBlade(tip,n,float3(.38,.48,.15)));
  stream.RestartStrip();
 }
}
Texture2D postInput:register(t0);SamplerState postSampler:register(s0);
struct PostVarying{float4 position:SV_POSITION;float2 uv:TEXCOORD0;};
PostVarying PostVS(uint vertex:SV_VertexID){
 PostVarying o;o.uv=float2((vertex<<1)&2,vertex&2);o.position=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;
}
float4 PostPS(PostVarying i):SV_TARGET{
 uint w,h;postInput.GetDimensions(w,h);float2 pixel=1.0/float2(w,h);
 float3 hdr=postInput.Sample(postSampler,i.uv).rgb;
 float3 bloom=0;
 [unroll] for(int j=-1;j<=1;++j){[unroll] for(int k=-1;k<=1;++k){
  float3 bright=postInput.Sample(postSampler,i.uv+float2(j,k)*pixel*3.0).rgb;
  bloom+=max(bright-1.0,0);
 }}
 hdr+=bloom*.075;
 float3 mapped=hdr/(1+.30*hdr);
 return float4(pow(saturate(mapped),.82),1);
}
float4 HudPS(PostVarying i):SV_TARGET{return postInput.Sample(postSampler,i.uv);}
#endif
)";
