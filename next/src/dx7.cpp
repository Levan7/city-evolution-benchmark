// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef _WIN32
#include <windows.h>
// Compatibility definitions for the pinned MinGW-w64 declarations under MSVC.
#ifndef __MSABI_LONG
#define __MSABI_LONG(x) (x)
#endif
#ifndef WINBOOL
#define WINBOOL BOOL
#endif
#define DIRECTDRAW_VERSION 0x0700
#define DIRECT3D_VERSION 0x0700
#include <initguid.h>
#if defined(_MSC_VER) && defined(_M_IX86)
#define __i386__ 1
#define CE_UNDEF_I386
#endif
#include <d3d.h>
#ifdef CE_UNDEF_I386
#undef __i386__
#undef CE_UNDEF_I386
#endif
#include "fixed_legacy.hpp"
using namespace fixed_legacy;
namespace {
constexpr DWORD FVF=D3DFVF_XYZ|D3DFVF_NORMAL|D3DFVF_DIFFUSE|D3DFVF_TEX1;
struct Mesh{int tag;legacy_material::Kind material;DWORD count;ComPtr<IDirect3DVertexBuffer7> vb;std::vector<WORD> indices;};
HRESULT CALLBACK depth_format(DDPIXELFORMAT* fmt,void* data){
 auto* selected=static_cast<DDPIXELFORMAT*>(data);if((fmt->dwFlags&DDPF_ZBUFFER)&&(!(fmt->dwFlags&DDPF_STENCILBUFFER))&&fmt->dwZBufferBitDepth>=16&&fmt->dwZBufferBitDepth>selected->dwZBufferBitDepth)*selected=*fmt;return D3DENUMRET_OK;
}
HRESULT CALLBACK texture_format(DDPIXELFORMAT* fmt,void* data){
 auto* selected=static_cast<DDPIXELFORMAT*>(data);
 if((fmt->dwFlags&DDPF_RGB)&&!(fmt->dwFlags&(DDPF_FOURCC|DDPF_ALPHAPIXELS))&&fmt->dwRGBBitCount==32&&fmt->dwRBitMask==0x00ff0000&&fmt->dwGBitMask==0x0000ff00&&fmt->dwBBitMask==0x000000ff)*selected=*fmt;
 return D3DENUMRET_OK;
}
class DX7 final:public Renderer{
 Module runtime{L"ddraw.dll"};ComPtr<IDirectDraw7> dd;ComPtr<IDirectDrawSurface7> primary,target,depth;ComPtr<IDirectDrawClipper> clip;ComPtr<IDirect3D7> api;ComPtr<IDirect3DDevice7> dev;std::vector<Mesh> meshes;std::array<ComPtr<IDirectDrawSurface7>,legacy_material::Count> textures;HWND hwnd;bool vsync;Hud hud;
 void state(D3DRENDERSTATETYPE s,DWORD v){CE_LEGACY_HR(dev->SetRenderState(s,v));}
public:
 DX7(void* w,const Options& o,const World& world,int stage):hwnd(window_handle(w)),vsync(o.vsync){
  using Create=HRESULT(WINAPI*)(GUID*,void**,REFIID,IUnknown*);auto create=reinterpret_cast<Create>(GetProcAddress(runtime.h,"DirectDrawCreateEx"));if(!create)throw std::runtime_error("DirectDrawCreateEx missing");
  CE_LEGACY_HR(create(nullptr,reinterpret_cast<void**>(dd.GetAddressOf()),IID_IDirectDraw7,nullptr));
  CE_LEGACY_HR(dd->SetCooperativeLevel(hwnd,DDSCL_NORMAL));CE_LEGACY_HR(dd->QueryInterface(IID_IDirect3D7,reinterpret_cast<void**>(api.GetAddressOf())));
  DDSURFACEDESC2 d{};d.dwSize=sizeof(d);d.dwFlags=DDSD_CAPS;d.ddsCaps.dwCaps=DDSCAPS_PRIMARYSURFACE;CE_LEGACY_HR(dd->CreateSurface(&d,primary.GetAddressOf(),nullptr));
  CE_LEGACY_HR(dd->CreateClipper(0,clip.GetAddressOf(),nullptr));CE_LEGACY_HR(clip->SetHWnd(0,hwnd));CE_LEGACY_HR(primary->SetClipper(clip.Get()));
  DDSURFACEDESC2 display{};display.dwSize=sizeof(display);CE_LEGACY_HR(primary->GetSurfaceDesc(&display));
  d={};d.dwSize=sizeof(d);d.dwFlags=DDSD_CAPS|DDSD_WIDTH|DDSD_HEIGHT|DDSD_PIXELFORMAT;d.dwWidth=o.width;d.dwHeight=o.height;d.ddpfPixelFormat=display.ddpfPixelFormat;d.ddsCaps.dwCaps=DDSCAPS_OFFSCREENPLAIN|DDSCAPS_3DDEVICE|DDSCAPS_VIDEOMEMORY;CE_LEGACY_HR(dd->CreateSurface(&d,target.GetAddressOf(),nullptr));
  DDPIXELFORMAT z{};CE_LEGACY_HR(api->EnumZBufferFormats(IID_IDirect3DTnLHalDevice,depth_format,&z));if(!z.dwSize)throw std::runtime_error("DX7 hardware T&L depth buffer unavailable");
  d.ddpfPixelFormat=z;d.ddsCaps.dwCaps=DDSCAPS_ZBUFFER|DDSCAPS_VIDEOMEMORY;CE_LEGACY_HR(dd->CreateSurface(&d,depth.GetAddressOf(),nullptr));CE_LEGACY_HR(target->AddAttachedSurface(depth.Get()));
  CE_LEGACY_HR(api->CreateDevice(IID_IDirect3DTnLHalDevice,target.Get(),dev.GetAddressOf()));D3DDEVICEDESC7 caps{};CE_LEGACY_HR(dev->GetCaps(&caps));if(!(caps.dwDevCaps&D3DDEVCAPS_HWTRANSFORMANDLIGHT))throw std::runtime_error("DX7 hardware T&L required");
  DDDEVICEIDENTIFIER2 id{};CE_LEGACY_HR(dd->GetDeviceIdentifier(&id,0));info.adapter=id.szDescription;info.driver=std::string("D3D7 T&L HAL / fixed function / ")+id.szDriver;info.vendor=id.dwVendorId;info.device=id.dwDeviceId;info.width=o.width;info.height=o.height;info.uncapped=!o.vsync;
  DDPIXELFORMAT texfmt{};CE_LEGACY_HR(dev->EnumTextureFormats(texture_format,&texfmt));if(!texfmt.dwSize)throw std::runtime_error("DX7 32-bit RGB texture format not supported");
  for(int k=0;k<legacy_material::Count;++k){
   auto& texture=textures[k];constexpr int size=legacy_material::size;
   DDSURFACEDESC2 sd{};sd.dwSize=sizeof(sd);sd.dwFlags=DDSD_CAPS|DDSD_WIDTH|DDSD_HEIGHT|DDSD_PIXELFORMAT;sd.dwWidth=sd.dwHeight=size;sd.ddpfPixelFormat=texfmt;sd.ddsCaps.dwCaps=DDSCAPS_TEXTURE|DDSCAPS_VIDEOMEMORY;
   CE_LEGACY_HR(dd->CreateSurface(&sd,texture.GetAddressOf(),nullptr));
   auto pixels=legacy_material::texture(legacy_material::Kind(k));DDSURFACEDESC2 lock{};lock.dwSize=sizeof(lock);
   CE_LEGACY_HR(texture->Lock(nullptr,&lock,DDLOCK_WAIT|DDLOCK_WRITEONLY,nullptr));
   for(int y=0;y<size;y++)std::memcpy(static_cast<char*>(lock.lpSurface)+y*lock.lPitch,pixels.data()+y*size,size*4);
   CE_LEGACY_HR(texture->Unlock(nullptr));
  }
  for(auto& b:batches(world,stage)){
   Mesh m{b.tag,b.material,DWORD(b.vertices.size()),{},std::move(b.indices)};D3DVERTEXBUFFERDESC desc{};desc.dwSize=sizeof(desc);desc.dwCaps=D3DVBCAPS_WRITEONLY;desc.dwFVF=FVF;desc.dwNumVertices=m.count;
   CE_LEGACY_HR(api->CreateVertexBuffer(&desc,m.vb.GetAddressOf(),0));void* data=nullptr;DWORD bytes=0;CE_LEGACY_HR(m.vb->Lock(DDLOCK_WAIT|DDLOCK_WRITEONLY,&data,&bytes));if(bytes<b.vertices.size()*sizeof(V))throw std::runtime_error("DX7 vertex buffer too small");std::memcpy(data,b.vertices.data(),b.vertices.size()*sizeof(V));CE_LEGACY_HR(m.vb->Unlock());meshes.push_back(std::move(m));
  }
  D3DVIEWPORT7 viewport{0,0,DWORD(o.width),DWORD(o.height),0,1};CE_LEGACY_HR(dev->SetViewport(&viewport));
  state(D3DRENDERSTATE_CULLMODE,D3DCULL_NONE);state(D3DRENDERSTATE_ZENABLE,TRUE);state(D3DRENDERSTATE_ZWRITEENABLE,TRUE);state(D3DRENDERSTATE_LIGHTING,TRUE);state(D3DRENDERSTATE_COLORVERTEX,TRUE);state(D3DRENDERSTATE_DIFFUSEMATERIALSOURCE,D3DMCS_COLOR1);state(D3DRENDERSTATE_AMBIENTMATERIALSOURCE,D3DMCS_COLOR1);
  D3DMATERIAL7 material{};static_assert(sizeof(D3DMATERIAL7)==68);const float white[8]={1,1,1,1,1,1,1,1};std::memcpy(&material,white,sizeof white);CE_LEGACY_HR(dev->SetMaterial(&material));
  CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_ADDRESSU,D3DTADDRESS_WRAP));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_ADDRESSV,D3DTADDRESS_WRAP));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_MINFILTER,D3DTFN_LINEAR));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_MAGFILTER,D3DTFG_LINEAR));CE_LEGACY_HR(dev->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE));
  state(D3DRENDERSTATE_FOGVERTEXMODE,D3DFOG_LINEAR);state(D3DRENDERSTATE_FOGTABLEMODE,D3DFOG_NONE);
 }
 uint64_t draw_count()const override{return meshes.size()+1;}
 void set_overlay(const std::string& text)override{hud.set(text,info.width);}
 void render(const Frame& f)override{
  auto& c=f.data;auto v=view(f),p=projection(f);CE_LEGACY_HR(dev->SetTransform(D3DTRANSFORMSTATE_VIEW,&v));CE_LEGACY_HR(dev->SetTransform(D3DTRANSFORMSTATE_PROJECTION,&p));
  D3DLIGHT7 light{};light.dltType=D3DLIGHT_DIRECTIONAL;light.dvDirection={-c[16],-c[17],-c[18]};light.dcvDiffuse={c[19],c[19]*.93f,c[19]*.8f,1};CE_LEGACY_HR(dev->SetLight(0,&light));CE_LEGACY_HR(dev->LightEnable(0,TRUE));state(D3DRENDERSTATE_AMBIENT,rgb(.43f,.46f,.50f));
  DWORD sky=rgb(c[20],c[21],c[22]);state(D3DRENDERSTATE_FOGENABLE,TRUE);state(D3DRENDERSTATE_FOGCOLOR,sky);state(D3DRENDERSTATE_FOGSTART,bits(5.f));state(D3DRENDERSTATE_FOGEND,bits(std::clamp(1.f/std::max(.001f,c[23]),25.f,180.f)));
  CE_LEGACY_HR(dev->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,sky,1,0));CE_LEGACY_HR(dev->BeginScene());
  CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE));
  for(auto& m:meshes){state(D3DRENDERSTATE_LIGHTING,m.tag<6);CE_LEGACY_HR(dev->SetTexture(0,textures[m.material].Get()));auto x=transform(m.tag,f);CE_LEGACY_HR(dev->SetTransform(D3DTRANSFORMSTATE_WORLD,&x));CE_LEGACY_HR(dev->DrawIndexedPrimitiveVB(D3DPT_TRIANGLELIST,m.vb.Get(),0,m.count,m.indices.data(),DWORD(m.indices.size()),0));}
  if(!hud.mesh.empty()){CE_LEGACY_HR(dev->SetTexture(0,nullptr));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG2));state(D3DRENDERSTATE_FOGENABLE,FALSE);state(D3DRENDERSTATE_LIGHTING,FALSE);state(D3DRENDERSTATE_ZENABLE,FALSE);CE_LEGACY_HR(dev->DrawPrimitive(D3DPT_TRIANGLELIST,D3DFVF_XYZRHW|D3DFVF_DIFFUSE,hud.mesh.data(),DWORD(hud.mesh.size()),0));state(D3DRENDERSTATE_ZENABLE,TRUE);state(D3DRENDERSTATE_LIGHTING,TRUE);}
  CE_LEGACY_HR(dev->EndScene());
  if(vsync)CE_LEGACY_HR(dd->WaitForVerticalBlank(DDWAITVB_BLOCKBEGIN,nullptr));POINT origin{0,0};ClientToScreen(hwnd,&origin);RECT dest{origin.x,origin.y,origin.x+info.width,origin.y+info.height};
  CE_LEGACY_HR(primary->Blt(&dest,target.Get(),nullptr,DDBLT_WAIT,nullptr));
 }
 void finish()override{
  ULONGLONG start=GetTickCount64();HRESULT hr;
  while((hr=primary->GetBltStatus(DDGBS_ISBLTDONE))==DDERR_WASSTILLDRAWING){
   if(GetTickCount64()-start>5000)throw std::runtime_error("DX7 final blit timed out");Sleep(1);
  }
  CE_LEGACY_HR(hr);
 }
};
}
std::unique_ptr<Renderer> make_dx7(void* w,const Options& o,const World& scene,int stage){return std::make_unique<DX7>(w,o,scene,stage);}
#endif
