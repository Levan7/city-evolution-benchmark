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
#if defined(_MSC_VER) && defined(_M_IX86)
#define __i386__ 1
#define CE_UNDEF_I386
#endif
#include <d3d8.h>
#ifdef CE_UNDEF_I386
#undef __i386__
#undef CE_UNDEF_I386
#endif
#include "fixed_legacy.hpp"
using namespace fixed_legacy;
namespace {
constexpr DWORD FVF=D3DFVF_XYZ|D3DFVF_NORMAL|D3DFVF_DIFFUSE|D3DFVF_TEX1;
struct Mesh {int tag;legacy_material::Kind material;UINT count,indices;ComPtr<IDirect3DVertexBuffer8> vb;ComPtr<IDirect3DIndexBuffer8> ib;};
class DX8 final:public Renderer {
 Module runtime{L"d3d8.dll"};
 ComPtr<IDirect3D8> api;ComPtr<IDirect3DDevice8> dev;std::vector<Mesh> meshes;std::array<ComPtr<IDirect3DTexture8>,legacy_material::Count> textures;Hud hud;
 void state(D3DRENDERSTATETYPE s,DWORD v){CE_LEGACY_HR(dev->SetRenderState(s,v));}
public:
 DX8(void* w,const Options& o,const World& world,int stage){
  using Create=IDirect3D8*(WINAPI*)(UINT);auto create=reinterpret_cast<Create>(GetProcAddress(runtime.h,"Direct3DCreate8"));if(!create)throw std::runtime_error("Direct3DCreate8 missing");api.Attach(create(D3D_SDK_VERSION));if(!api)throw std::runtime_error("Direct3DCreate8 failed");
  D3DCAPS8 caps{};CE_LEGACY_HR(api->GetDeviceCaps(0,D3DDEVTYPE_HAL,&caps));if(!(caps.DevCaps&D3DDEVCAPS_HWTRANSFORMANDLIGHT))throw std::runtime_error("DX8 hardware T&L not supported");
  D3DDISPLAYMODE mode{};CE_LEGACY_HR(api->GetAdapterDisplayMode(0,&mode));D3DPRESENT_PARAMETERS p{};p.BackBufferWidth=o.width;p.BackBufferHeight=o.height;p.BackBufferFormat=mode.Format;p.BackBufferCount=1;p.SwapEffect=D3DSWAPEFFECT_DISCARD;p.hDeviceWindow=window_handle(w);p.Windowed=!o.fullscreen;p.EnableAutoDepthStencil=TRUE;
  p.AutoDepthStencilFormat=D3DFMT_D16;
  if(SUCCEEDED(api->CheckDeviceFormat(0,D3DDEVTYPE_HAL,mode.Format,D3DUSAGE_DEPTHSTENCIL,D3DRTYPE_SURFACE,D3DFMT_D24S8))&&SUCCEEDED(api->CheckDepthStencilMatch(0,D3DDEVTYPE_HAL,mode.Format,p.BackBufferFormat,D3DFMT_D24S8)))p.AutoDepthStencilFormat=D3DFMT_D24S8;
  // DX8 only permits explicit presentation intervals in exclusive fullscreen.
  if(o.fullscreen)p.FullScreen_PresentationInterval=o.vsync?D3DPRESENT_INTERVAL_ONE:D3DPRESENT_INTERVAL_IMMEDIATE;
  CE_LEGACY_HR(api->CreateDevice(0,D3DDEVTYPE_HAL,p.hDeviceWindow,D3DCREATE_HARDWARE_VERTEXPROCESSING,&p,dev.GetAddressOf()));
  D3DADAPTER_IDENTIFIER8 id{};CE_LEGACY_HR(api->GetAdapterIdentifier(0,0,&id));info.adapter=id.Description;info.driver=std::string("D3D8 HAL / fixed function / ")+id.Driver;info.vendor=id.VendorId;info.device=id.DeviceId;info.uncapped=o.fullscreen&&!o.vsync;info.width=o.width;info.height=o.height;
  for(int k=0;k<legacy_material::Count;++k){
   auto& texture=textures[k];constexpr int size=legacy_material::size;
   CE_LEGACY_HR(dev->CreateTexture(size,size,1,0,D3DFMT_X8R8G8B8,D3DPOOL_MANAGED,texture.GetAddressOf()));
   auto pixels=legacy_material::texture(legacy_material::Kind(k));D3DLOCKED_RECT l{};
   CE_LEGACY_HR(texture->LockRect(0,&l,nullptr,0));for(int y=0;y<size;y++)std::memcpy(static_cast<char*>(l.pBits)+y*l.Pitch,pixels.data()+y*size,size*4);CE_LEGACY_HR(texture->UnlockRect(0));
  }
  for(const auto& b:batches(world,stage)){
   Mesh m{b.tag,b.material,UINT(b.vertices.size()),UINT(b.indices.size())};BYTE* data=nullptr;
   CE_LEGACY_HR(dev->CreateVertexBuffer(UINT(b.vertices.size()*sizeof(V)),D3DUSAGE_WRITEONLY,FVF,D3DPOOL_DEFAULT,m.vb.GetAddressOf()));
   CE_LEGACY_HR(m.vb->Lock(0,0,&data,0));std::memcpy(data,b.vertices.data(),b.vertices.size()*sizeof(V));CE_LEGACY_HR(m.vb->Unlock());
   CE_LEGACY_HR(dev->CreateIndexBuffer(UINT(b.indices.size()*2),D3DUSAGE_WRITEONLY,D3DFMT_INDEX16,D3DPOOL_DEFAULT,m.ib.GetAddressOf()));
   CE_LEGACY_HR(m.ib->Lock(0,0,&data,0));std::memcpy(data,b.indices.data(),b.indices.size()*2);CE_LEGACY_HR(m.ib->Unlock());meshes.push_back(std::move(m));
  }
  state(D3DRS_CULLMODE,D3DCULL_NONE);state(D3DRS_ZENABLE,TRUE);state(D3DRS_ZWRITEENABLE,TRUE);state(D3DRS_LIGHTING,TRUE);state(D3DRS_COLORVERTEX,TRUE);state(D3DRS_DIFFUSEMATERIALSOURCE,D3DMCS_COLOR1);state(D3DRS_AMBIENTMATERIALSOURCE,D3DMCS_COLOR1);
  D3DMATERIAL8 material{};material.Diffuse=material.Ambient={1,1,1,1};CE_LEGACY_HR(dev->SetMaterial(&material));
  CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_ADDRESSU,D3DTADDRESS_WRAP));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_ADDRESSV,D3DTADDRESS_WRAP));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_MINFILTER,D3DTEXF_LINEAR));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_MAGFILTER,D3DTEXF_LINEAR));CE_LEGACY_HR(dev->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE));
  state(D3DRS_FOGVERTEXMODE,D3DFOG_LINEAR);state(D3DRS_FOGTABLEMODE,D3DFOG_NONE);
 }
 uint64_t draw_count()const override{return meshes.size()+1;}
 void set_overlay(const std::string& t)override{hud.set(t,info.width);}
 void render(const Frame& f)override{
  auto& c=f.data;auto v=view(f),p=projection(f);CE_LEGACY_HR(dev->SetTransform(D3DTS_VIEW,&v));CE_LEGACY_HR(dev->SetTransform(D3DTS_PROJECTION,&p));
  D3DLIGHT8 light{};light.Type=D3DLIGHT_DIRECTIONAL;light.Direction={-c[16],-c[17],-c[18]};light.Diffuse={c[19],c[19]*.93f,c[19]*.8f,1};CE_LEGACY_HR(dev->SetLight(0,&light));CE_LEGACY_HR(dev->LightEnable(0,TRUE));state(D3DRS_AMBIENT,rgb(.43f,.46f,.50f));
  DWORD sky=rgb(c[20],c[21],c[22]);state(D3DRS_FOGENABLE,TRUE);state(D3DRS_FOGCOLOR,sky);state(D3DRS_FOGSTART,bits(5.f));state(D3DRS_FOGEND,bits(std::clamp(1.f/std::max(.001f,c[23]),25.f,180.f)));
  CE_LEGACY_HR(dev->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,sky,1,0));CE_LEGACY_HR(dev->BeginScene());CE_LEGACY_HR(dev->SetVertexShader(FVF));
  CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE));
  for(auto& m:meshes){state(D3DRS_LIGHTING,m.tag<6);CE_LEGACY_HR(dev->SetTexture(0,textures[m.material].Get()));auto x=transform(m.tag,f);CE_LEGACY_HR(dev->SetTransform(D3DTS_WORLD,&x));CE_LEGACY_HR(dev->SetStreamSource(0,m.vb.Get(),sizeof(V)));CE_LEGACY_HR(dev->SetIndices(m.ib.Get(),0));CE_LEGACY_HR(dev->DrawIndexedPrimitive(D3DPT_TRIANGLELIST,0,m.count,0,m.indices/3));}
  if(!hud.mesh.empty()){CE_LEGACY_HR(dev->SetTexture(0,nullptr));CE_LEGACY_HR(dev->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG2));state(D3DRS_FOGENABLE,FALSE);state(D3DRS_LIGHTING,FALSE);state(D3DRS_ZENABLE,FALSE);CE_LEGACY_HR(dev->SetVertexShader(D3DFVF_XYZRHW|D3DFVF_DIFFUSE));CE_LEGACY_HR(dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST,UINT(hud.mesh.size()/3),hud.mesh.data(),sizeof(HudV)));state(D3DRS_ZENABLE,TRUE);state(D3DRS_LIGHTING,TRUE);}
  CE_LEGACY_HR(dev->EndScene());CE_LEGACY_HR(dev->Present(nullptr,nullptr,nullptr,nullptr));
 }
 void finish()override{CE_LEGACY_HR(dev->TestCooperativeLevel());}
};
}
std::unique_ptr<Renderer> make_dx8(void* w,const Options& o,const World& scene,int stage){return std::make_unique<DX8>(w,o,scene,stage);}
#endif
