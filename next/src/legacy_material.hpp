// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../../src/core.hpp"
#include <array>
namespace legacy_material {
enum Kind { Plain, Masonry, Needles, Bark, Snow, Ground, Metal, Count };
constexpr int size=128;
inline float material_tag(const Vertex& v){return v.a-2.f*std::floor(v.a*.5f);}
inline float snow_cover(const Vertex& v,int stage){
 if(stage!=0&&stage!=3)return 0;
 float a=material_tag(v);
 if(a>=1.4f||(a>.49f&&a<.53f)||(a>.33f&&a<.36f)||(a>.75f&&a<.79f))return 0;
 float q=std::clamp((v.n.y-.08f)/.60f,0.f,1.f);
 return q*q*(3-2*q)*(a>.20f&&a<.29f?.15f:.96f);
}
inline Kind kind(const Vertex& v,int stage){
 float a=material_tag(v);
 if(a>.75f&&a<.79f)return Plain;
 if(snow_cover(v,stage)>.78f)return Snow;
 if(a>.14f&&a<.19f)return Needles;
 if(a>.33f&&a<.36f)return Bark;
 if(a>.81f&&a<.87f||a>.98f&&a<1.02f)return Masonry;
 if(a>.91f&&a<.97f||a>.20f&&a<.29f)return Ground;
 if(a>.36f&&a<.40f)return Metal;
 return Plain;
}
inline std::array<float,2> uv(const Vertex& v,Kind m){
 const auto p=v.p,n=v.n;
 if(m==Snow||m==Ground)return {p.x*.65f,p.z*.65f};
 float x=std::abs(n.x)>std::abs(n.z)?p.z:p.x;
 if(m==Masonry)return std::abs(n.y)>.72f?std::array<float,2>{p.x*1.75f,p.z*3.f}:std::array<float,2>{x*1.75f,p.y*3.f};
 if(m==Needles)return {x*2.2f,p.y*2.7f};
 if(m==Bark)return {x*3.5f,p.y*.8f};
 return {x*.9f,p.y*.9f};
}
inline uint32_t hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
inline float noise(int x,int y){return float(hash(uint32_t(x)*0x9e3779b9u^uint32_t(y)*0x85ebca6bu)%1024)/1023.f;}
inline uint32_t pixel(Kind m,int x,int y){
 constexpr float pi=3.141592653589793f;
 float u=(x+.5f)/size,v=(y+.5f)/size;
 float fine=noise(x,y),v0=1;
 if(m==Masonry){
  float row=v*2.f,col=u*2.f+.5f*std::floor(row);
  float a=col-std::floor(col),b=row-std::floor(row);
  float edge=std::min({a,1-a,b,1-b});
  v0=edge<.043f?.43f:edge<.078f?.72f+.18f*(b>.5f):.80f+.14f*noise(int(std::floor(col))%2,int(std::floor(row)))+.08f*fine;
 }else if(m==Needles)v0=.74f+.19f*std::abs(std::sin(2*pi*(u*7+v*5)))*std::abs(std::sin(2*pi*(u*9-v*6)))+.07f*fine;
 else if(m==Bark)v0=.60f+.32f*std::abs(std::sin(2*pi*(u*7+.11f*std::sin(2*pi*v))))+.08f*fine;
 else if(m==Snow)v0=.94f+.04f*std::sin(2*pi*(u*2+v))*std::cos(2*pi*(v*3-u))+.04f*fine;
 else if(m==Ground)v0=.83f+.13f*fine+.035f*std::sin(2*pi*(u*3+v*4));
 else if(m==Metal)v0=.86f+.10f*fine-.12f*(x<2||y<2);
 uint32_t n=uint32_t(std::clamp(v0,0.f,1.f)*255+.5f);return 0xff000000u|n*0x010101u;
}
inline std::array<uint32_t,size*size> texture(Kind kind){
 std::array<uint32_t,size*size> out{};for(int y=0;y<size;++y)for(int x=0;x<size;++x)out[y*size+x]=pixel(kind,x,y);return out;
}
}
