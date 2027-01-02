// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Only included by the separate Direct3D 7 and Direct3D 8 translation units.
// The SDK declarations are headers only; the runtime is the OS API DLL.
#include "legacy_material.hpp"
#include "../../src/sdl.hpp"
#include <SDL_syswm.h>
#include <wrl/client.h>
#include <windows.h>
#include <cstring>
#include <sstream>
#include <utility>
namespace fixed_legacy {
using Microsoft::WRL::ComPtr;
inline void check(HRESULT h,const char* what){if(FAILED(h)){std::ostringstream s;s<<what<<" failed (HRESULT 0x"<<std::hex<<static_cast<unsigned long>(h)<<")";throw std::runtime_error(s.str());}}
#define CE_LEGACY_HR(x) ::fixed_legacy::check((x),#x)
struct Module {
 HMODULE h;
 explicit Module(const wchar_t* name):h(LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){if(!h)throw std::runtime_error("Required Direct3D runtime DLL not available");}
 ~Module(){FreeLibrary(h);}
 Module(const Module&)=delete;Module& operator=(const Module&)=delete;
};
inline HWND window_handle(void* w){SDL_SysWMinfo i{};SDL_VERSION(&i.version);if(!SDL_GetWindowWMInfo(static_cast<SDL_Window*>(w),&i)||i.subsystem!=SDL_SYSWM_WINDOWS)throw std::runtime_error("Win32 window unavailable");return i.info.win.window;}
inline DWORD rgb(float r,float g,float b){auto c=[](float v){return DWORD(std::clamp(v,0.f,1.f)*255.f+.5f);};return 0xff000000u|(c(r)<<16)|(c(g)<<8)|c(b);}
inline DWORD bits(float f){DWORD d;std::memcpy(&d,&f,4);return d;}
struct V {Vec p,n;DWORD color;float u,v;};
static_assert(sizeof(V)==36);
struct Batch {int tag;legacy_material::Kind material;std::vector<V> vertices;std::vector<WORD> indices;};
inline std::vector<Batch> batches(const World& w,int stage){
 using namespace legacy_material;
 std::vector<Batch> result;
 // Group by animation and texture, then remap only referenced vertices.
 // Every batch respects the 16-bit local index limit.
 std::array<std::array<int,Count>,10> current{};for(auto& row:current)row.fill(-1);
 for(auto r:w.draws){
  auto i=w.indices.begin()+r.first,j=i+r.count;auto mm=std::minmax_element(i,j);uint32_t lo=*mm.first,hi=*mm.second+1;
  if(hi-lo>60000)throw std::runtime_error("Legacy 16-bit mesh limit exceeded");
  int tag=int(w.vertices[lo].a/2);if(tag<0||tag>=10)throw std::runtime_error("Invalid legacy animation tag");
  std::array<std::vector<WORD>,Count> remap;
  std::array<int,Count> active;active.fill(-1);
  for(;i!=j;i+=3){
   auto m=kind(w.vertices[*i],stage);
   if(active[m]<0){
    int& slot=current[tag][m];
    if(slot<0||result[slot].vertices.size()+hi-lo>60000||result[slot].indices.size()+r.count>180000){
     slot=int(result.size());result.push_back({tag,m,{},{}});
    }
    active[m]=slot;remap[m].assign(hi-lo,WORD(0xffff));
   }
   auto& b=result[active[m]];
   for(int k=0;k<3;++k){
    uint32_t idx=i[k];auto& local=remap[m][idx-lo];
    if(local==0xffff){
     const auto& v=w.vertices[idx];if(int(v.a/2)!=tag)throw std::runtime_error("Mixed animation tags");
     float snow=snow_cover(v,stage);auto uv0=uv(v,m);
     float r=v.r*(1-snow)+.88f*snow,g=v.g*(1-snow)+.93f*snow,blue=v.b*(1-snow)+.98f*snow;
     local=WORD(b.vertices.size());b.vertices.push_back({v.p,v.n,rgb(r,g,blue),uv0[0],uv0[1]});
    }
    b.indices.push_back(local);
   }
  }
 }
 return result;
}
inline D3DMATRIX identity(){D3DMATRIX m{};m._11=m._22=m._33=m._44=1;return m;}
inline D3DMATRIX view(const Frame& f){
 auto& c=f.data;Vec r=unit({c[0],c[1],c[2]}),u=unit({c[4],c[5],c[6]}),d=unit({c[12],c[13],c[14]}),eye{c[24],c[25],c[26]};
 D3DMATRIX m=identity();m._11=r.x;m._21=r.y;m._31=r.z;m._41=-dot(r,eye);
 m._12=u.x;m._22=u.y;m._32=u.z;m._42=-dot(u,eye);
 m._13=d.x;m._23=d.y;m._33=d.z;m._43=-dot(d,eye);return m;
}
inline D3DMATRIX projection(const Frame& f){
 D3DMATRIX m{};auto& c=f.data;
 m._11=std::sqrt(c[0]*c[0]+c[1]*c[1]+c[2]*c[2]);m._22=std::sqrt(c[4]*c[4]+c[5]*c[5]+c[6]*c[6]);
 m._33=180.f/(180.f-.15f);m._34=1;m._43=-.15f*180.f/(180.f-.15f);return m;
}
inline D3DMATRIX transform(int tag,const Frame& f){auto m=identity();float t=f.data[27];
 if(tag==1)m._43=.32f*std::sin(t*.8f);
 if(tag==2)m._41=.32f*std::sin(t*.8f);
 if(tag==3)m._43=.52f*std::sin(t*.5f);
 if(tag==4)m._42=.42f*std::sin(t*1.2f);
 if(tag==5){float p=std::clamp(t/25.f,0.f,1.f);m._41=1.4f*std::sin(p*10.6814f);m._42=3.1f+.6f*std::sin(p*14.4513f);m._43=-17+39*p;}
 if(tag>=6&&tag<=9){float phase=t*.11f+(tag-6)*.25f;m._42=-(phase-std::floor(phase))*9;m._41=.65f*std::sin(t*.7f+tag);}
 return m;
}
// GDI rasterizes only glyphs on HUD updates; colored triangle spans are drawn through D3D.
struct HudV{float x,y,z,rhw;DWORD color;};
struct Hud{
 std::string last;std::vector<HudV> mesh;
 void set(const std::string& text,int width){
  if(text==last)return;last=text;mesh.clear();int w=std::min(760,width-20),h=104;if(w<=0)return;
  HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  void* pixels=nullptr;HBITMAP bm=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
  if(!bm||!pixels){if(bm)DeleteObject(bm);DeleteDC(dc);return;}
  auto old=SelectObject(dc,bm);auto font=CreateFontA(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,ANSI_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,NONANTIALIASED_QUALITY,FIXED_PITCH,"Consolas");
  auto prev=SelectObject(dc,font);std::memset(pixels,0,size_t(w)*h*4);SetTextColor(dc,RGB(255,255,255));SetBkMode(dc,TRANSPARENT);RECT rect{6,4,w-2,h};DrawTextA(dc,text.c_str(),int(text.size()),&rect,DT_LEFT|DT_NOPREFIX|DT_WORDBREAK);GdiFlush();
  auto quad=[&](float x,float y,float a,float b,DWORD c){HudV p{x+10,y+10,0,1,c},q{a+10,y+10,0,1,c},r{a+10,b+10,0,1,c},s{x+10,b+10,0,1,c};mesh.insert(mesh.end(),{p,q,r,p,r,s});};
  quad(0,0,float(w),float(h),0xff13202c);
  auto* data=static_cast<const DWORD*>(pixels);
  for(int y=0;y<h;y++)for(int x=0;x<w;){if(!(data[y*w+x]&0xffffff)){++x;continue;}int start=x++;while(x<w&&(data[y*w+x]&0xffffff))++x;quad(float(start),float(y),float(x),float(y+1),0xffe6f5ff);}
  SelectObject(dc,prev);DeleteObject(font);SelectObject(dc,old);DeleteObject(bm);DeleteDC(dc);
 }
};
}
