// SPDX-License-Identifier: GPL-2.0-or-later
#ifdef _WIN32
#include <windows.h>
#include <d3d9.h>
#include <d3d10_1.h>
#include <d3d11.h>
#include <d3d12.h>
#include <dxgi1_5.h>
#include <d3dcompiler.h>
#include <d3d11shader.h>
#include <fstream>
#include <iostream>
#include <wrl/client.h>
#include "core.hpp"
#include "sdl.hpp"
#include <SDL_syswm.h>
#include "shader_text.hpp"
#include <cstring>
#include <climits>
#include <sstream>
#include <chrono>
#include <thread>
using Microsoft::WRL::ComPtr;
namespace {
void hr(HRESULT h,const char* where){if(FAILED(h)){std::ostringstream s;s<<where<<" failed, HRESULT 0x"<<std::hex<<static_cast<unsigned long>(h);throw std::runtime_error(s.str());}}
#define HR(x) hr((x),#x)
HWND hwnd(void* w){SDL_SysWMinfo i{};SDL_VERSION(&i.version);if(!SDL_GetWindowWMInfo(static_cast<SDL_Window*>(w),&i)||i.subsystem!=SDL_SYSWM_WINDOWS)throw std::runtime_error("Win32 window unavailable");return i.info.win.window;}
std::string utf8(const wchar_t* s){int n=WideCharToMultiByte(CP_UTF8,0,s,-1,nullptr,0,nullptr,nullptr);if(n<=0)return "unknown";std::string a(size_t(n),0);WideCharToMultiByte(CP_UTF8,0,s,-1,a.data(),n,nullptr,nullptr);a.pop_back();return a;}
ComPtr<ID3DBlob> compile(const char* entry,const char* target,bool legacy=false,bool advanced10=false,bool advanced11=false){ComPtr<ID3DBlob> shader,errors;D3D_SHADER_MACRO macros[]={{legacy?"LEGACY":advanced11?"DX11_ADVANCED":"DX10_ADVANCED","1"},{nullptr,nullptr}};
 HRESULT r=D3DCompile(hlsl,std::strlen(hlsl),"city.hlsl",(legacy||advanced10||advanced11)?macros:nullptr,nullptr,entry,target,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&shader,&errors);
 if(FAILED(r))throw std::runtime_error(std::string(target)+": "+(errors?static_cast<const char*>(errors->GetBufferPointer()):"shader compilation failed"));return shader;
}
template<class T> void adapter_info(T* device,DeviceInfo& info,const char* api){ComPtr<IDXGIDevice> dxgi;HR(device->QueryInterface(IID_PPV_ARGS(&dxgi)));ComPtr<IDXGIAdapter> adapter;HR(dxgi->GetAdapter(&adapter));DXGI_ADAPTER_DESC d{};HR(adapter->GetDesc(&d));info.adapter=utf8(d.Description);info.driver=api;info.vendor=d.VendorId;info.device=d.DeviceId;
 LARGE_INTEGER v{};if(SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice),&v))){info.driver+=" / "+std::to_string(HIWORD(v.HighPart))+"."+std::to_string(LOWORD(v.HighPart))+"."+std::to_string(HIWORD(v.LowPart))+"."+std::to_string(LOWORD(v.LowPart));}
}
DXGI_SWAP_CHAIN_DESC swap_desc(HWND w,const Options& o){DXGI_SWAP_CHAIN_DESC d{};d.BufferDesc.Width=o.width;d.BufferDesc.Height=o.height;d.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.SampleDesc.Count=1;d.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;d.BufferCount=2;d.OutputWindow=w;d.Windowed=TRUE;d.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;return d;}
void timeout(std::chrono::steady_clock::time_point start){if(std::chrono::steady_clock::now()-start>std::chrono::seconds(30))throw std::runtime_error("GPU synchronization timeout");std::this_thread::yield();}
class DX9 final:public Renderer {
 ComPtr<IDirect3D9> api;ComPtr<IDirect3DDevice9> dev;ComPtr<IDirect3DVertexBuffer9> vb;ComPtr<IDirect3DIndexBuffer9> ib;ComPtr<IDirect3DVertexDeclaration9> decl;ComPtr<IDirect3DVertexShader9> vs;ComPtr<IDirect3DPixelShader9> ps;ComPtr<IDirect3DQuery9> query;
 std::vector<Range> draws;UINT vertex_count;
 ComPtr<IDirect3DTexture9> overlay_texture;ComPtr<IDirect3DStateBlock9> overlay_state;
 static constexpr unsigned ow=768,oh=120;bool overlay_ready=false;
 std::string overlay_text;
 void draw_overlay(){
  if(!overlay_ready)return;
  HR(overlay_state->Capture());
  HR(dev->SetVertexShader(nullptr));HR(dev->SetPixelShader(nullptr));HR(dev->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1));
  HR(dev->SetRenderState(D3DRS_ZENABLE,FALSE));HR(dev->SetRenderState(D3DRS_ZWRITEENABLE,FALSE));HR(dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE));HR(dev->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE));HR(dev->SetTexture(0,overlay_texture.Get()));
  HR(dev->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1));HR(dev->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE));HR(dev->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE));
  HR(dev->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT));HR(dev->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT));
  struct V{float x,y,z,w,u,v;};float width=float(std::min<unsigned>(ow,info.width-20)),height=width/ow*oh;
  V v[]={{9.5f,9.5f,0,1,0,0},{9.5f+width,9.5f,0,1,1,0},{9.5f,9.5f+height,0,1,0,1},{9.5f+width,9.5f+height,0,1,1,1}};
  HR(dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,v,sizeof(V)));HR(overlay_state->Apply());HR(dev->SetVertexDeclaration(decl.Get()));HR(dev->SetVertexShader(vs.Get()));HR(dev->SetPixelShader(ps.Get()));HR(dev->SetStreamSource(0,vb.Get(),0,sizeof(Vertex)));HR(dev->SetIndices(ib.Get()));
 }

public:
 DX9(void* w,const Options& o,const World& world):draws(world.draws),vertex_count(UINT(world.vertices.size())){
 api.Attach(Direct3DCreate9(D3D_SDK_VERSION));if(!api)throw std::runtime_error("Direct3DCreate9 failed");
 D3DCAPS9 caps{};HR(api->GetDeviceCaps(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,&caps));if(caps.VertexShaderVersion<D3DVS_VERSION(3,0)||caps.PixelShaderVersion<D3DPS_VERSION(3,0)||caps.MaxVertexIndex<vertex_count-1)throw std::runtime_error("DX9 requires hardware Shader Model 3.0 and 32-bit indices");
 for(auto& r:draws)if(r.count/3>caps.MaxPrimitiveCount)throw std::runtime_error("DX9 primitive limit");
 D3DPRESENT_PARAMETERS p{};p.BackBufferWidth=o.width;p.BackBufferHeight=o.height;p.BackBufferFormat=D3DFMT_X8R8G8B8;p.BackBufferCount=1;p.SwapEffect=D3DSWAPEFFECT_DISCARD;p.hDeviceWindow=hwnd(w);p.Windowed=TRUE;p.EnableAutoDepthStencil=TRUE;p.AutoDepthStencilFormat=D3DFMT_D24S8;p.PresentationInterval=o.vsync?D3DPRESENT_INTERVAL_ONE:D3DPRESENT_INTERVAL_IMMEDIATE;
 HR(api->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,p.hDeviceWindow,D3DCREATE_HARDWARE_VERTEXPROCESSING,&p,&dev));
 D3DADAPTER_IDENTIFIER9 id{};HR(api->GetAdapterIdentifier(D3DADAPTER_DEFAULT,0,&id));info.adapter=id.Description;info.driver=std::string("D3D9 HAL / ")+id.Driver+" / "+std::to_string(HIWORD(id.DriverVersion.HighPart))+"."+std::to_string(LOWORD(id.DriverVersion.HighPart))+"."+std::to_string(HIWORD(id.DriverVersion.LowPart))+"."+std::to_string(LOWORD(id.DriverVersion.LowPart));info.uncapped=!o.vsync;info.width=o.width;info.height=o.height;info.vendor=id.VendorId;info.device=id.DeviceId;
 auto v=compile("VS","vs_3_0",true),pcode=compile("PS","ps_3_0",true);HR(dev->CreateVertexShader(static_cast<const DWORD*>(v->GetBufferPointer()),&vs));HR(dev->CreatePixelShader(static_cast<const DWORD*>(pcode->GetBufferPointer()),&ps));
 D3DVERTEXELEMENT9 elems[]={{0,0,D3DDECLTYPE_FLOAT3,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},{0,12,D3DDECLTYPE_FLOAT3,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_NORMAL,0},{0,24,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_TEXCOORD,0},D3DDECL_END()};HR(dev->CreateVertexDeclaration(elems,&decl));
 UINT vbytes=UINT(world.vertices.size()*sizeof(Vertex)),ibytes=UINT(world.indices.size()*4);void* data;
 HR(dev->CreateVertexBuffer(vbytes,D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&vb,nullptr));HR(vb->Lock(0,0,&data,0));std::memcpy(data,world.vertices.data(),vbytes);HR(vb->Unlock());
 HR(dev->CreateIndexBuffer(ibytes,D3DUSAGE_WRITEONLY,D3DFMT_INDEX32,D3DPOOL_DEFAULT,&ib,nullptr));HR(ib->Lock(0,0,&data,0));std::memcpy(data,world.indices.data(),ibytes);HR(ib->Unlock());
 HR(dev->SetVertexDeclaration(decl.Get()));HR(dev->SetVertexShader(vs.Get()));HR(dev->SetPixelShader(ps.Get()));HR(dev->SetStreamSource(0,vb.Get(),0,sizeof(Vertex)));HR(dev->SetIndices(ib.Get()));
 HR(dev->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE));HR(dev->SetRenderState(D3DRS_ZENABLE,D3DZB_TRUE));HR(dev->SetRenderState(D3DRS_ZWRITEENABLE,TRUE));HR(dev->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESS));HR(dev->SetRenderState(D3DRS_LIGHTING,FALSE));HR(dev->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE));HR(dev->CreateQuery(D3DQUERYTYPE_EVENT,&query));
 HR(dev->CreateTexture(ow,oh,1,0,D3DFMT_X8R8G8B8,D3DPOOL_MANAGED,&overlay_texture,nullptr));HR(dev->CreateStateBlock(D3DSBT_ALL,&overlay_state));
 }
 void set_overlay(const std::string& text)override{
  if(text==overlay_text)return;overlay_text=text;
  HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=ow;bi.bmiHeader.biHeight=-int(oh);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  void* pixels=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
  if(!bitmap||!pixels){if(bitmap)DeleteObject(bitmap);DeleteDC(dc);return;}
  auto prev=SelectObject(dc,bitmap);auto brush=CreateSolidBrush(RGB(15,25,35));RECT area{0,0,ow,oh};FillRect(dc,&area,brush);DeleteObject(brush);
  auto font=CreateFontA(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FIXED_PITCH,"Consolas");auto oldfont=SelectObject(dc,font);SetTextColor(dc,RGB(220,240,250));SetBkMode(dc,TRANSPARENT);
  RECT bounds{8,4,ow-8,oh-4};DrawTextA(dc,text.c_str(),int(text.size()),&bounds,DT_LEFT|DT_NOPREFIX|DT_NOCLIP);GdiFlush();
  D3DLOCKED_RECT locked{};if(SUCCEEDED(overlay_texture->LockRect(0,&locked,nullptr,0))){for(unsigned y=0;y<oh;++y)std::memcpy(static_cast<char*>(locked.pBits)+y*locked.Pitch,static_cast<const char*>(pixels)+y*ow*4,ow*4);overlay_texture->UnlockRect(0);overlay_ready=true;}
  SelectObject(dc,oldfont);DeleteObject(font);SelectObject(dc,prev);DeleteObject(bitmap);DeleteDC(dc);
 }
 void render(const Frame& f)override{HR(dev->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,D3DCOLOR_COLORVALUE(f.data[20],f.data[21],f.data[22],1),1.f,0));HR(dev->BeginScene());HR(dev->SetVertexShaderConstantF(0,f.data.data(),8));HR(dev->SetPixelShaderConstantF(0,f.data.data(),8));
 for(auto r:draws)HR(dev->DrawIndexedPrimitive(D3DPT_TRIANGLELIST,0,0,vertex_count,r.first,r.count/3));draw_overlay();HR(dev->EndScene());HR(dev->Present(nullptr,nullptr,nullptr,nullptr));}
 void finish()override{HR(query->Issue(D3DISSUE_END));auto start=std::chrono::steady_clock::now();HRESULT r;while((r=query->GetData(nullptr,0,D3DGETDATA_FLUSH))==S_FALSE)timeout(start);HR(r);}
};
class DX10 final:public Renderer {
 ComPtr<ID3D10Device> dev;ComPtr<IDXGISwapChain> chain;ComPtr<ID3D10RenderTargetView> rtv;ComPtr<ID3D10DepthStencilView> dsv;
 ComPtr<ID3D10Buffer> vb,ib,cb;ComPtr<ID3D10VertexShader> vs;ComPtr<ID3D10PixelShader> ps;ComPtr<ID3D10InputLayout> layout;ComPtr<ID3D10RasterizerState> raster;ComPtr<ID3D10DepthStencilState> depth;ComPtr<ID3D10Query> query;std::vector<Range> draws;
 ComPtr<ID3D10GeometryShader> gs;
 ComPtr<ID3D10Texture2D> hdr,hud;
 ComPtr<ID3D10RenderTargetView> hdr_rtv;
 ComPtr<ID3D10ShaderResourceView> hdr_srv,hud_srv;
 ComPtr<ID3D10VertexShader> post_vs;
 ComPtr<ID3D10PixelShader> post_ps,hud_ps;
 ComPtr<ID3D10SamplerState> sampler;
 ComPtr<ID3D10DepthStencilState> depth_off;
 bool vsync=false,hud_ready=false;
 std::string overlay_text;static constexpr unsigned ow=768,oh=120;
 void post(ID3D10ShaderResourceView* tex,ID3D10PixelShader* shader,D3D10_VIEWPORT viewport){
  dev->RSSetViewports(1,&viewport);dev->IASetInputLayout(nullptr);dev->IASetPrimitiveTopology(D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  dev->VSSetShader(post_vs.Get());dev->GSSetShader(nullptr);dev->PSSetShader(shader);
  ID3D10SamplerState* ss=sampler.Get();dev->PSSetSamplers(0,1,&ss);dev->PSSetShaderResources(0,1,&tex);
  dev->Draw(3,0);ID3D10ShaderResourceView* none=nullptr;dev->PSSetShaderResources(0,1,&none);
 }
public:
 DX10(void* w,const Options& o,const World& world):draws(world.draws),vsync(o.vsync){
 auto d=swap_desc(hwnd(w),o);HR(D3D10CreateDeviceAndSwapChain(nullptr,D3D10_DRIVER_TYPE_HARDWARE,nullptr,0,D3D10_SDK_VERSION,&d,&chain,&dev));
 adapter_info(dev.Get(),info,"D3D10 hardware / SM 4.0");info.uncapped=!o.vsync;info.width=o.width;info.height=o.height;
 ComPtr<ID3D10Texture2D> back;HR(chain->GetBuffer(0,IID_PPV_ARGS(&back)));HR(dev->CreateRenderTargetView(back.Get(),nullptr,&rtv));
 D3D10_TEXTURE2D_DESC td{};td.Width=o.width;td.Height=o.height;td.MipLevels=1;td.ArraySize=1;td.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;td.SampleDesc.Count=1;td.Usage=D3D10_USAGE_DEFAULT;td.BindFlags=D3D10_BIND_DEPTH_STENCIL;ComPtr<ID3D10Texture2D> z;HR(dev->CreateTexture2D(&td,nullptr,&z));HR(dev->CreateDepthStencilView(z.Get(),nullptr,&dsv));
 auto v=compile("VS","vs_4_0",false,true),p=compile("PS","ps_4_0",false,true);HR(dev->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),&vs));HR(dev->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),&ps));
 auto geometry=compile("GS","gs_4_0",false,true);HR(dev->CreateGeometryShader(geometry->GetBufferPointer(),geometry->GetBufferSize(),&gs));
 auto pv=compile("PostVS","vs_4_0",false,true),pp=compile("PostPS","ps_4_0",false,true),hp=compile("HudPS","ps_4_0",false,true);
 HR(dev->CreateVertexShader(pv->GetBufferPointer(),pv->GetBufferSize(),&post_vs));HR(dev->CreatePixelShader(pp->GetBufferPointer(),pp->GetBufferSize(),&post_ps));HR(dev->CreatePixelShader(hp->GetBufferPointer(),hp->GetBufferSize(),&hud_ps));
 td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.BindFlags=D3D10_BIND_RENDER_TARGET|D3D10_BIND_SHADER_RESOURCE;
 HR(dev->CreateTexture2D(&td,nullptr,&hdr));HR(dev->CreateRenderTargetView(hdr.Get(),nullptr,&hdr_rtv));HR(dev->CreateShaderResourceView(hdr.Get(),nullptr,&hdr_srv));
 td.Width=ow;td.Height=oh;td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;td.BindFlags=D3D10_BIND_SHADER_RESOURCE;
 HR(dev->CreateTexture2D(&td,nullptr,&hud));HR(dev->CreateShaderResourceView(hud.Get(),nullptr,&hud_srv));
 D3D10_SAMPLER_DESC sd{};sd.Filter=D3D10_FILTER_MIN_MAG_MIP_LINEAR;sd.AddressU=sd.AddressV=sd.AddressW=D3D10_TEXTURE_ADDRESS_CLAMP;sd.ComparisonFunc=D3D10_COMPARISON_ALWAYS;sd.MaxAnisotropy=1;sd.MaxLOD=D3D10_FLOAT32_MAX;HR(dev->CreateSamplerState(&sd,&sampler));
 D3D10_INPUT_ELEMENT_DESC elements[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D10_INPUT_PER_VERTEX_DATA,0},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D10_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D10_INPUT_PER_VERTEX_DATA,0}};HR(dev->CreateInputLayout(elements,3,v->GetBufferPointer(),v->GetBufferSize(),&layout));
 auto buf=[&](UINT bytes,UINT bind,const void* data,ComPtr<ID3D10Buffer>& out){D3D10_BUFFER_DESC b{};b.ByteWidth=bytes;b.Usage=data?D3D10_USAGE_IMMUTABLE:D3D10_USAGE_DEFAULT;b.BindFlags=bind;D3D10_SUBRESOURCE_DATA s{};s.pSysMem=data;HR(dev->CreateBuffer(&b,data?&s:nullptr,&out));};
 buf(UINT(world.vertices.size()*sizeof(Vertex)),D3D10_BIND_VERTEX_BUFFER,world.vertices.data(),vb);buf(UINT(world.indices.size()*4),D3D10_BIND_INDEX_BUFFER,world.indices.data(),ib);buf(sizeof(Frame),D3D10_BIND_CONSTANT_BUFFER,nullptr,cb);
 D3D10_RASTERIZER_DESC rd{};rd.FillMode=D3D10_FILL_SOLID;rd.CullMode=D3D10_CULL_NONE;rd.DepthClipEnable=TRUE;HR(dev->CreateRasterizerState(&rd,&raster));
 D3D10_DEPTH_STENCIL_DESC dd{};dd.DepthEnable=TRUE;dd.DepthWriteMask=D3D10_DEPTH_WRITE_MASK_ALL;dd.DepthFunc=D3D10_COMPARISON_LESS;dd.FrontFace.StencilFunc=dd.BackFace.StencilFunc=D3D10_COMPARISON_ALWAYS;dd.FrontFace.StencilFailOp=dd.FrontFace.StencilDepthFailOp=dd.FrontFace.StencilPassOp=D3D10_STENCIL_OP_KEEP;dd.BackFace=dd.FrontFace;HR(dev->CreateDepthStencilState(&dd,&depth));dd.DepthEnable=FALSE;dd.DepthWriteMask=D3D10_DEPTH_WRITE_MASK_ZERO;HR(dev->CreateDepthStencilState(&dd,&depth_off));
 ID3D10RenderTargetView* r=rtv.Get();dev->OMSetRenderTargets(1,&r,dsv.Get());dev->OMSetDepthStencilState(depth.Get(),0);dev->RSSetState(raster.Get());
 D3D10_VIEWPORT vp{0,0,UINT(o.width),UINT(o.height),0,1};dev->RSSetViewports(1,&vp);dev->IASetInputLayout(layout.Get());dev->IASetPrimitiveTopology(D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 UINT stride=sizeof(Vertex),offset=0;ID3D10Buffer* b=vb.Get();dev->IASetVertexBuffers(0,1,&b,&stride,&offset);dev->IASetIndexBuffer(ib.Get(),DXGI_FORMAT_R32_UINT,0);
 dev->VSSetShader(vs.Get());dev->PSSetShader(ps.Get());b=cb.Get();dev->VSSetConstantBuffers(0,1,&b);dev->GSSetConstantBuffers(0,1,&b);dev->PSSetConstantBuffers(0,1,&b);D3D10_QUERY_DESC q{D3D10_QUERY_EVENT,0};HR(dev->CreateQuery(&q,&query));
 }
 void set_overlay(const std::string& text)override{
  if(text==overlay_text)return;overlay_text=text;
  HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=ow;bi.bmiHeader.biHeight=-int(oh);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  void* pixels=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
  if(!bitmap||!pixels){if(bitmap)DeleteObject(bitmap);DeleteDC(dc);return;}
  auto prev=SelectObject(dc,bitmap);auto brush=CreateSolidBrush(RGB(15,25,35));RECT area{0,0,ow,oh};FillRect(dc,&area,brush);DeleteObject(brush);
  auto font=CreateFontA(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FIXED_PITCH,"Consolas");auto oldfont=SelectObject(dc,font);SetTextColor(dc,RGB(220,240,250));SetBkMode(dc,TRANSPARENT);
  RECT bounds{8,4,ow-8,oh-4};DrawTextA(dc,text.c_str(),int(text.size()),&bounds,DT_LEFT|DT_NOPREFIX|DT_NOCLIP);GdiFlush();
  auto* rgba=static_cast<uint8_t*>(pixels);for(unsigned i=0;i<ow*oh;i++){std::swap(rgba[i*4],rgba[i*4+2]);rgba[i*4+3]=255;}
  dev->UpdateSubresource(hud.Get(),0,nullptr,pixels,ow*4,0);hud_ready=true;
  SelectObject(dc,oldfont);DeleteObject(font);SelectObject(dc,prev);DeleteObject(bitmap);DeleteDC(dc);
 }
 void render(const Frame& f)override{
  float clear[]={f.data[20],f.data[21],f.data[22],1};ID3D10RenderTargetView* r=hdr_rtv.Get();
  dev->OMSetRenderTargets(1,&r,dsv.Get());dev->OMSetDepthStencilState(depth.Get(),0);
  D3D10_VIEWPORT vp{0,0,UINT(info.width),UINT(info.height),0,1};dev->RSSetViewports(1,&vp);dev->IASetInputLayout(layout.Get());
  dev->VSSetShader(vs.Get());dev->GSSetShader(nullptr);dev->PSSetShader(ps.Get());
  dev->ClearRenderTargetView(hdr_rtv.Get(),clear);dev->ClearDepthStencilView(dsv.Get(),D3D10_CLEAR_DEPTH,1,0);
  dev->UpdateSubresource(cb.Get(),0,nullptr,f.data.data(),0,0);for(auto range:draws)dev->DrawIndexed(range.count,range.first,0);
  r=rtv.Get();dev->OMSetRenderTargets(1,&r,nullptr);dev->OMSetDepthStencilState(depth_off.Get(),0);post(hdr_srv.Get(),post_ps.Get(),vp);
  if(hud_ready){auto width=std::min<unsigned>(ow,info.width-20);D3D10_VIEWPORT overlay{10,10,width,width*oh/ow,0,1};post(hud_srv.Get(),hud_ps.Get(),overlay);}
  HR(chain->Present(vsync?1:0,0));
 }
 void finish()override{query->End();auto start=std::chrono::steady_clock::now();BOOL done=FALSE;HRESULT r;while((r=query->GetData(&done,sizeof(done),0))==S_FALSE||(!done&&SUCCEEDED(r)))timeout(start);HR(r);}
};
class DX11 final:public Renderer{
 ComPtr<ID3D11Device> dev;ComPtr<ID3D11DeviceContext> ctx;ComPtr<IDXGISwapChain> chain;ComPtr<ID3D11RenderTargetView> rtv;ComPtr<ID3D11DepthStencilView> dsv;
 ComPtr<ID3D11Buffer> vb,ib,cb;ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;ComPtr<ID3D11InputLayout> layout;ComPtr<ID3D11RasterizerState> raster;ComPtr<ID3D11DepthStencilState> depth;ComPtr<ID3D11Query> query;std::vector<Range> draws;bool vsync=false,hud_ready=false;
 ComPtr<ID3D11Texture2D> hud;ComPtr<ID3D11ShaderResourceView> hud_srv;
 ComPtr<ID3D11VertexShader> hud_vs;ComPtr<ID3D11PixelShader> hud_ps;ComPtr<ID3D11SamplerState> sampler;
 ComPtr<ID3D11DepthStencilState> depth_off;
 std::string overlay_text;static constexpr unsigned ow=768,oh=120;
public:
 DX11(void* w,const Options& o,const World& world):draws(world.draws),vsync(o.vsync){
 auto d=swap_desc(hwnd(w),o);D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0,actual;HR(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,&level,1,D3D11_SDK_VERSION,&d,&chain,&dev,&actual,&ctx));adapter_info(dev.Get(),info,"D3D11 hardware / FL 11_0");info.uncapped=!o.vsync;info.width=o.width;info.height=o.height;
 ComPtr<ID3D11Texture2D> back;HR(chain->GetBuffer(0,IID_PPV_ARGS(&back)));HR(dev->CreateRenderTargetView(back.Get(),nullptr,&rtv));
 D3D11_TEXTURE2D_DESC td{};td.Width=o.width;td.Height=o.height;td.MipLevels=1;td.ArraySize=1;td.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;td.SampleDesc.Count=1;td.Usage=D3D11_USAGE_DEFAULT;td.BindFlags=D3D11_BIND_DEPTH_STENCIL;ComPtr<ID3D11Texture2D> z;HR(dev->CreateTexture2D(&td,nullptr,&z));HR(dev->CreateDepthStencilView(z.Get(),nullptr,&dsv));
 auto v=compile("VS","vs_5_0",false,false,true),p=compile("PS","ps_5_0",false,false,true);HR(dev->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,&vs));HR(dev->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&ps));
 auto hv=compile("PostVS","vs_5_0",false,false,true),hp=compile("HudPS","ps_5_0",false,false,true);
 HR(dev->CreateVertexShader(hv->GetBufferPointer(),hv->GetBufferSize(),nullptr,&hud_vs));HR(dev->CreatePixelShader(hp->GetBufferPointer(),hp->GetBufferSize(),nullptr,&hud_ps));
 td.Width=ow;td.Height=oh;td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 HR(dev->CreateTexture2D(&td,nullptr,&hud));HR(dev->CreateShaderResourceView(hud.Get(),nullptr,&hud_srv));
 D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.ComparisonFunc=D3D11_COMPARISON_ALWAYS;sd.MaxAnisotropy=1;sd.MaxLOD=D3D11_FLOAT32_MAX;HR(dev->CreateSamplerState(&sd,&sampler));
 D3D11_INPUT_ELEMENT_DESC elements[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}};
 HR(dev->CreateInputLayout(elements,3,v->GetBufferPointer(),v->GetBufferSize(),&layout));
 auto buf=[&](UINT bytes,UINT bind,const void* data,ComPtr<ID3D11Buffer>& out){D3D11_BUFFER_DESC b{};b.ByteWidth=bytes;b.Usage=data?D3D11_USAGE_IMMUTABLE:D3D11_USAGE_DEFAULT;b.BindFlags=bind;D3D11_SUBRESOURCE_DATA s{};s.pSysMem=data;HR(dev->CreateBuffer(&b,data?&s:nullptr,&out));};
 buf(UINT(world.vertices.size()*sizeof(Vertex)),D3D11_BIND_VERTEX_BUFFER,world.vertices.data(),vb);buf(UINT(world.indices.size()*4),D3D11_BIND_INDEX_BUFFER,world.indices.data(),ib);buf(sizeof(Frame),D3D11_BIND_CONSTANT_BUFFER,nullptr,cb);
 D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;HR(dev->CreateRasterizerState(&rd,&raster));
 D3D11_DEPTH_STENCIL_DESC dd{};dd.DepthEnable=TRUE;dd.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;dd.DepthFunc=D3D11_COMPARISON_LESS;dd.FrontFace.StencilFunc=D3D11_COMPARISON_ALWAYS;dd.FrontFace.StencilFailOp=dd.FrontFace.StencilDepthFailOp=dd.FrontFace.StencilPassOp=D3D11_STENCIL_OP_KEEP;dd.BackFace=dd.FrontFace;HR(dev->CreateDepthStencilState(&dd,&depth));dd.DepthEnable=FALSE;dd.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;HR(dev->CreateDepthStencilState(&dd,&depth_off));
 ID3D11RenderTargetView* r=rtv.Get();ctx->OMSetRenderTargets(1,&r,dsv.Get());ctx->OMSetDepthStencilState(depth.Get(),0);ctx->RSSetState(raster.Get());D3D11_VIEWPORT vp{0,0,float(o.width),float(o.height),0,1};ctx->RSSetViewports(1,&vp);ctx->IASetInputLayout(layout.Get());ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 UINT stride=sizeof(Vertex),offset=0;ID3D11Buffer* b=vb.Get();ctx->IASetVertexBuffers(0,1,&b,&stride,&offset);ctx->IASetIndexBuffer(ib.Get(),DXGI_FORMAT_R32_UINT,0);ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);b=cb.Get();ctx->VSSetConstantBuffers(0,1,&b);ctx->PSSetConstantBuffers(0,1,&b);D3D11_QUERY_DESC q{D3D11_QUERY_EVENT,0};HR(dev->CreateQuery(&q,&query));
 }
 void set_overlay(const std::string& text)override{
  if(text==overlay_text)return;overlay_text=text;
  HDC dc=CreateCompatibleDC(nullptr);if(!dc)return;
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=ow;bi.bmiHeader.biHeight=-int(oh);bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  void* pixels=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
  if(!bitmap||!pixels){if(bitmap)DeleteObject(bitmap);DeleteDC(dc);return;}
  auto prev=SelectObject(dc,bitmap);auto brush=CreateSolidBrush(RGB(15,25,35));RECT area{0,0,ow,oh};FillRect(dc,&area,brush);DeleteObject(brush);
  auto font=CreateFontA(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FIXED_PITCH,"Consolas");auto oldfont=SelectObject(dc,font);SetTextColor(dc,RGB(220,240,250));SetBkMode(dc,TRANSPARENT);
  RECT bounds{8,4,ow-8,oh-4};DrawTextA(dc,text.c_str(),int(text.size()),&bounds,DT_LEFT|DT_NOPREFIX|DT_NOCLIP);GdiFlush();
  auto* rgba=static_cast<uint8_t*>(pixels);for(unsigned i=0;i<ow*oh;i++){std::swap(rgba[i*4],rgba[i*4+2]);rgba[i*4+3]=255;}
  ctx->UpdateSubresource(hud.Get(),0,nullptr,pixels,ow*4,0);hud_ready=true;
  SelectObject(dc,oldfont);DeleteObject(font);SelectObject(dc,prev);DeleteObject(bitmap);DeleteDC(dc);
 }
 void render(const Frame& f)override{
  D3D11_VIEWPORT vp{0,0,float(info.width),float(info.height),0,1};ctx->RSSetViewports(1,&vp);ctx->OMSetDepthStencilState(depth.Get(),0);
  ctx->IASetInputLayout(layout.Get());ctx->VSSetShader(vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);
  float clear[]={f.data[20],f.data[21],f.data[22],1};ctx->ClearRenderTargetView(rtv.Get(),clear);ctx->ClearDepthStencilView(dsv.Get(),D3D11_CLEAR_DEPTH,1,0);ctx->UpdateSubresource(cb.Get(),0,nullptr,f.data.data(),0,0);for(auto r:draws)ctx->DrawIndexed(r.count,r.first,0);
  if(hud_ready){D3D11_VIEWPORT h{8,8,float(std::min<unsigned>(ow,info.width-16)),float(std::min<unsigned>(oh,info.height-16)),0,1};ctx->RSSetViewports(1,&h);
   ctx->OMSetDepthStencilState(depth_off.Get(),0);ctx->IASetInputLayout(nullptr);ctx->VSSetShader(hud_vs.Get(),nullptr,0);ctx->PSSetShader(hud_ps.Get(),nullptr,0);
   ID3D11SamplerState* sp=sampler.Get();ctx->PSSetSamplers(0,1,&sp);ID3D11ShaderResourceView* sv=hud_srv.Get();ctx->PSSetShaderResources(0,1,&sv);ctx->Draw(3,0);sv=nullptr;ctx->PSSetShaderResources(0,1,&sv);}
  HR(chain->Present(vsync?1:0,0));
 }
 void finish()override{ctx->End(query.Get());auto start=std::chrono::steady_clock::now();BOOL done=FALSE;HRESULT r;while((r=ctx->GetData(query.Get(),&done,sizeof(done),0))==S_FALSE||(!done&&SUCCEEDED(r)))timeout(start);HR(r);}
};
D3D12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE type){D3D12_HEAP_PROPERTIES h{};h.Type=type;h.CreationNodeMask=h.VisibleNodeMask=1;return h;}
D3D12_RESOURCE_DESC buffer_desc(UINT64 bytes){D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;d.Width=bytes;d.Height=1;d.DepthOrArraySize=1;d.MipLevels=1;d.SampleDesc.Count=1;d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;return d;}
D3D12_RESOURCE_BARRIER transition(ID3D12Resource* res,D3D12_RESOURCE_STATES from,D3D12_RESOURCE_STATES to){D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=res;b.Transition.StateBefore=from;b.Transition.StateAfter=to;b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;return b;}
class DX12 final:public Renderer{
 static constexpr UINT count=2;
 ComPtr<ID3D12Device> dev;ComPtr<ID3D12CommandQueue> queue;ComPtr<IDXGISwapChain3> chain;ComPtr<ID3D12DescriptorHeap> rtv_heap,dsv_heap;ComPtr<ID3D12Resource> back[count],z,vb,ib;ComPtr<ID3D12CommandAllocator> alloc[count];ComPtr<ID3D12GraphicsCommandList> list;ComPtr<ID3D12Fence> fence;ComPtr<ID3D12RootSignature> root;ComPtr<ID3D12PipelineState> pipeline;
 UINT64 serial=0,frame_fence[count]{};HANDLE event=nullptr;UINT rtv_stride=0;UINT present_flags=0;D3D12_VERTEX_BUFFER_VIEW vview{};D3D12_INDEX_BUFFER_VIEW iview{};std::vector<Range> draws;
 void wait(UINT64 value){if(!value||fence->GetCompletedValue()>=value)return;HR(fence->SetEventOnCompletion(value,event));if(WaitForSingleObject(event,30000)!=WAIT_OBJECT_0)throw std::runtime_error("D3D12 fence timeout");}
 UINT64 signal(){HR(queue->Signal(fence.Get(),++serial));return serial;}
 ComPtr<ID3D12Resource> resource(UINT64 n,D3D12_HEAP_TYPE type,D3D12_RESOURCE_STATES state){auto h=heap(type);auto d=buffer_desc(n);ComPtr<ID3D12Resource> r;HR(dev->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&d,state,nullptr,IID_PPV_ARGS(&r)));return r;}
 ComPtr<ID3D12Resource> upload(const void* src,UINT bytes,ComPtr<ID3D12Resource>& dst,D3D12_RESOURCE_STATES target){
 dst=resource(bytes,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);auto staging=resource(bytes,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
 void* mapped;D3D12_RANGE read{0,0};HR(staging->Map(0,&read,&mapped));std::memcpy(mapped,src,bytes);staging->Unmap(0,nullptr);
 list->CopyBufferRegion(dst.Get(),0,staging.Get(),0,bytes);auto b=transition(dst.Get(),D3D12_RESOURCE_STATE_COPY_DEST,target);list->ResourceBarrier(1,&b);return staging;
 }
public:
 DX12(void* w,const Options& o,const World& world):draws(world.draws){
 try{
 ComPtr<IDXGIFactory4> factory;HR(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));ComPtr<IDXGIAdapter1> adapter;
 for(UINT i=0;;i++,adapter.Reset()){HRESULT enumerated=factory->EnumAdapters1(i,&adapter);if(enumerated==DXGI_ERROR_NOT_FOUND)break;HR(enumerated);DXGI_ADAPTER_DESC1 d{};HR(adapter->GetDesc1(&d));if(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)continue;if(SUCCEEDED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev)))){info.adapter=utf8(d.Description);break;}}
 if(!dev)throw std::runtime_error("No hardware D3D12 adapter");
 info.driver="D3D12 hardware / SM 5.0";info.width=o.width;info.height=o.height;info.uncapped=true;
 D3D12_COMMAND_QUEUE_DESC q{};q.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;HR(dev->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)));
 DXGI_SWAP_CHAIN_DESC1 sd{};sd.Width=o.width;sd.Height=o.height;sd.Format=DXGI_FORMAT_R8G8B8A8_UNORM;sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.BufferCount=count;sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;sd.AlphaMode=DXGI_ALPHA_MODE_IGNORE;sd.Scaling=DXGI_SCALING_STRETCH;
 ComPtr<IDXGIFactory5> f5;BOOL tearing=FALSE;if(SUCCEEDED(factory.As(&f5))&&SUCCEEDED(f5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,&tearing,sizeof(tearing)))&&tearing){sd.Flags=DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;present_flags=DXGI_PRESENT_ALLOW_TEARING;}
 ComPtr<IDXGISwapChain1> sw;HR(factory->CreateSwapChainForHwnd(queue.Get(),hwnd(w),&sd,nullptr,nullptr,&sw));HR(sw.As(&chain));factory->MakeWindowAssociation(hwnd(w),DXGI_MWA_NO_ALT_ENTER);
 D3D12_DESCRIPTOR_HEAP_DESC hd{};hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;hd.NumDescriptors=count;HR(dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&rtv_heap)));rtv_stride=dev->GetDescriptorHandleIncrementSize(hd.Type);hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_DSV;hd.NumDescriptors=1;HR(dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&dsv_heap)));
 for(UINT i=0;i<count;i++){HR(chain->GetBuffer(i,IID_PPV_ARGS(&back[i])));auto h=rtv_heap->GetCPUDescriptorHandleForHeapStart();h.ptr+=SIZE_T(i)*rtv_stride;dev->CreateRenderTargetView(back[i].Get(),nullptr,h);HR(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&alloc[i])));}
 D3D12_RESOURCE_DESC zd{};zd.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;zd.Width=o.width;zd.Height=o.height;zd.DepthOrArraySize=1;zd.MipLevels=1;zd.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;zd.SampleDesc.Count=1;zd.Layout=D3D12_TEXTURE_LAYOUT_UNKNOWN;zd.Flags=D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;D3D12_CLEAR_VALUE cv{};cv.Format=zd.Format;cv.DepthStencil.Depth=1;auto h=heap(D3D12_HEAP_TYPE_DEFAULT);HR(dev->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&zd,D3D12_RESOURCE_STATE_DEPTH_WRITE,&cv,IID_PPV_ARGS(&z)));dev->CreateDepthStencilView(z.Get(),nullptr,dsv_heap->GetCPUDescriptorHandleForHeapStart());
 D3D12_ROOT_PARAMETER param{};param.ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;param.Constants.Num32BitValues=32;param.Constants.ShaderRegister=0;param.ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;D3D12_ROOT_SIGNATURE_DESC rs{};rs.NumParameters=1;rs.pParameters=&param;rs.Flags=D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
 ComPtr<ID3DBlob> sig,err;HR(D3D12SerializeRootSignature(&rs,D3D_ROOT_SIGNATURE_VERSION_1,&sig,&err));HR(dev->CreateRootSignature(0,sig->GetBufferPointer(),sig->GetBufferSize(),IID_PPV_ARGS(&root)));
 auto vs=compile("VS","vs_5_0"),ps=compile("PS","ps_5_0");D3D12_INPUT_ELEMENT_DESC elements[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}};
 D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};p.pRootSignature=root.Get();p.VS={vs->GetBufferPointer(),vs->GetBufferSize()};p.PS={ps->GetBufferPointer(),ps->GetBufferSize()};p.InputLayout={elements,3};p.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;p.NumRenderTargets=1;p.RTVFormats[0]=sd.Format;p.DSVFormat=zd.Format;p.SampleDesc.Count=1;p.SampleMask=UINT_MAX;
 auto& br=p.BlendState.RenderTarget[0];br.SrcBlend=D3D12_BLEND_ONE;br.DestBlend=D3D12_BLEND_ZERO;br.BlendOp=D3D12_BLEND_OP_ADD;br.SrcBlendAlpha=D3D12_BLEND_ONE;br.DestBlendAlpha=D3D12_BLEND_ZERO;br.BlendOpAlpha=D3D12_BLEND_OP_ADD;br.LogicOp=D3D12_LOGIC_OP_NOOP;br.RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
 p.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;p.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;p.RasterizerState.DepthClipEnable=TRUE;
 p.DepthStencilState.DepthEnable=TRUE;p.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ALL;p.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_LESS;p.DepthStencilState.FrontFace.StencilFunc=D3D12_COMPARISON_FUNC_ALWAYS;p.DepthStencilState.FrontFace.StencilFailOp=p.DepthStencilState.FrontFace.StencilDepthFailOp=p.DepthStencilState.FrontFace.StencilPassOp=D3D12_STENCIL_OP_KEEP;p.DepthStencilState.BackFace=p.DepthStencilState.FrontFace;
 HR(dev->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&pipeline)));HR(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));event=CreateEventW(nullptr,FALSE,FALSE,nullptr);if(!event)throw std::runtime_error("CreateEvent failed");
 HR(dev->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,alloc[0].Get(),nullptr,IID_PPV_ARGS(&list)));
 UINT vbytes=UINT(world.vertices.size()*sizeof(Vertex)),ibytes=UINT(world.indices.size()*4);auto vu=upload(world.vertices.data(),vbytes,vb,D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);auto iu=upload(world.indices.data(),ibytes,ib,D3D12_RESOURCE_STATE_INDEX_BUFFER);HR(list->Close());ID3D12CommandList* commands[]={list.Get()};queue->ExecuteCommandLists(1,commands);wait(signal());vview={vb->GetGPUVirtualAddress(),vbytes,sizeof(Vertex)};iview={ib->GetGPUVirtualAddress(),ibytes,DXGI_FORMAT_R32_UINT};
 }catch(...){if(event)CloseHandle(event);throw;}
 }
 ~DX12()override{if(event){try{finish();}catch(...){}CloseHandle(event);}}
 void render(const Frame& f)override{
 UINT i=chain->GetCurrentBackBufferIndex();wait(frame_fence[i]);HR(alloc[i]->Reset());HR(list->Reset(alloc[i].Get(),pipeline.Get()));
 auto b=transition(back[i].Get(),D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_RENDER_TARGET);list->ResourceBarrier(1,&b);
 auto r=rtv_heap->GetCPUDescriptorHandleForHeapStart();r.ptr+=SIZE_T(i)*rtv_stride;auto d=dsv_heap->GetCPUDescriptorHandleForHeapStart();float clear[]={f.data[20],f.data[21],f.data[22],1};list->OMSetRenderTargets(1,&r,FALSE,&d);list->ClearRenderTargetView(r,clear,0,nullptr);list->ClearDepthStencilView(d,D3D12_CLEAR_FLAG_DEPTH,1,0,0,nullptr);
 D3D12_VIEWPORT vp{0,0,float(info.width),float(info.height),0,1};D3D12_RECT sc{0,0,info.width,info.height};list->RSSetViewports(1,&vp);list->RSSetScissorRects(1,&sc);list->SetGraphicsRootSignature(root.Get());list->SetGraphicsRoot32BitConstants(0,32,f.data.data(),0);
 list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);list->IASetVertexBuffers(0,1,&vview);list->IASetIndexBuffer(&iview);
 for(auto d:draws)list->DrawIndexedInstanced(d.count,1,d.first,0,0);
 b=transition(back[i].Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT);list->ResourceBarrier(1,&b);HR(list->Close());ID3D12CommandList* commands[]={list.Get()};queue->ExecuteCommandLists(1,commands);HR(chain->Present(0,present_flags));frame_fence[i]=signal();
 }
 void finish()override{wait(signal());}
};
}
// Verify shader stage linkage by actual compiled register indices. A PS signature
// that omits SV_POSITION can shift all TEXCOORDs even though both stages compile.
static void validate_linkage(ID3DBlob* vertex,ID3DBlob* pixel){
 ComPtr<ID3D11ShaderReflection> v,p;
 HR(D3DReflect(vertex->GetBufferPointer(),vertex->GetBufferSize(),IID_PPV_ARGS(&v)));
 HR(D3DReflect(pixel->GetBufferPointer(),pixel->GetBufferSize(),IID_PPV_ARGS(&p)));
 D3D11_SHADER_DESC vd{},pd{};HR(v->GetDesc(&vd));HR(p->GetDesc(&pd));
 for(UINT i=0;i<pd.InputParameters;i++){
  D3D11_SIGNATURE_PARAMETER_DESC in{};HR(p->GetInputParameterDesc(i,&in));
  bool matched=false;
  for(UINT j=0;j<vd.OutputParameters;j++){
   D3D11_SIGNATURE_PARAMETER_DESC out{};HR(v->GetOutputParameterDesc(j,&out));
   if(std::strcmp(in.SemanticName,out.SemanticName)==0&&in.SemanticIndex==out.SemanticIndex&&in.Register==out.Register&&(in.Mask&out.Mask)==in.Mask&&in.ComponentType==out.ComponentType){matched=true;break;}
  }
  if(!matched)throw std::runtime_error(std::string("Vertex/pixel signature mismatch: ")+in.SemanticName+std::to_string(in.SemanticIndex));
 }
}
// Mandatory software-device diagnostic. Uses the production shader bytecode and
// input layout, no visible HWND or hardware fallback in any scored run.
static std::vector<uint8_t> warp_image(const World& world,const Frame& frame,bool sm4,UINT width,UINT height){
 ComPtr<ID3D11Device> device;ComPtr<ID3D11DeviceContext> context;D3D_FEATURE_LEVEL requested=sm4?D3D_FEATURE_LEVEL_10_0:D3D_FEATURE_LEVEL_11_0,actual{};
 HR(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,&requested,1,D3D11_SDK_VERSION,&device,&actual,&context));
 auto vc=compile("VS",sm4?"vs_4_0":"vs_5_0",false,sm4,!sm4),pc=compile("PS",sm4?"ps_4_0":"ps_5_0",false,sm4,!sm4);
 validate_linkage(vc.Get(),pc.Get());
 ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;ComPtr<ID3D11InputLayout> input;
 HR(device->CreateVertexShader(vc->GetBufferPointer(),vc->GetBufferSize(),nullptr,&vs));HR(device->CreatePixelShader(pc->GetBufferPointer(),pc->GetBufferSize(),nullptr,&ps));
 D3D11_INPUT_ELEMENT_DESC e[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,24,D3D11_INPUT_PER_VERTEX_DATA,0}};
 HR(device->CreateInputLayout(e,3,vc->GetBufferPointer(),vc->GetBufferSize(),&input));
 auto buffer=[&](UINT bytes,UINT bind,const void* data){ComPtr<ID3D11Buffer> b;D3D11_BUFFER_DESC d{};d.ByteWidth=bytes;d.BindFlags=bind;d.Usage=D3D11_USAGE_IMMUTABLE;D3D11_SUBRESOURCE_DATA s{};s.pSysMem=data;HR(device->CreateBuffer(&d,&s,&b));return b;};
 auto vb=buffer(UINT(world.vertices.size()*sizeof(Vertex)),D3D11_BIND_VERTEX_BUFFER,world.vertices.data()),ib=buffer(UINT(world.indices.size()*4),D3D11_BIND_INDEX_BUFFER,world.indices.data()),cb=buffer(sizeof(Frame),D3D11_BIND_CONSTANT_BUFFER,frame.data.data());
 D3D11_TEXTURE2D_DESC td{};td.Width=width;td.Height=height;td.MipLevels=1;td.ArraySize=1;td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;td.SampleDesc.Count=1;td.Usage=D3D11_USAGE_DEFAULT;td.BindFlags=D3D11_BIND_RENDER_TARGET;
 ComPtr<ID3D11Texture2D> color,z,hdr;ComPtr<ID3D11RenderTargetView> output,target;ComPtr<ID3D11DepthStencilView> depth;ComPtr<ID3D11ShaderResourceView> hdr_srv;
 HR(device->CreateTexture2D(&td,nullptr,&color));HR(device->CreateRenderTargetView(color.Get(),nullptr,&output));
 if(sm4){td.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;td.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;HR(device->CreateTexture2D(&td,nullptr,&hdr));HR(device->CreateRenderTargetView(hdr.Get(),nullptr,&target));HR(device->CreateShaderResourceView(hdr.Get(),nullptr,&hdr_srv));}else target=output;
 td.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;td.BindFlags=D3D11_BIND_DEPTH_STENCIL;HR(device->CreateTexture2D(&td,nullptr,&z));HR(device->CreateDepthStencilView(z.Get(),nullptr,&depth));
 D3D11_RASTERIZER_DESC rd{};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;ComPtr<ID3D11RasterizerState> raster;HR(device->CreateRasterizerState(&rd,&raster));
 context->RSSetState(raster.Get());D3D11_VIEWPORT viewport{0,0,float(width),float(height),0,1};context->RSSetViewports(1,&viewport);
 ID3D11RenderTargetView* rt=target.Get();context->OMSetRenderTargets(1,&rt,depth.Get());
 float clear[]={frame.data[20],frame.data[21],frame.data[22],1};context->ClearRenderTargetView(rt,clear);context->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
 UINT stride=sizeof(Vertex),offset=0;ID3D11Buffer* b=vb.Get();context->IASetVertexBuffers(0,1,&b,&stride,&offset);context->IASetIndexBuffer(ib.Get(),DXGI_FORMAT_R32_UINT,0);context->IASetInputLayout(input.Get());context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 context->VSSetShader(vs.Get(),nullptr,0);context->PSSetShader(ps.Get(),nullptr,0);b=cb.Get();context->VSSetConstantBuffers(0,1,&b);context->PSSetConstantBuffers(0,1,&b);
 context->DrawIndexed(UINT(world.indices.size()),0,0);
 if(sm4){
  auto a=compile("PostVS","vs_4_0",false,true),p=compile("PostPS","ps_4_0",false,true);
  ComPtr<ID3D11VertexShader> pv;ComPtr<ID3D11PixelShader> pp;
  HR(device->CreateVertexShader(a->GetBufferPointer(),a->GetBufferSize(),nullptr,&pv));HR(device->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,&pp));validate_linkage(a.Get(),p.Get());
  D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.ComparisonFunc=D3D11_COMPARISON_ALWAYS;sd.MaxLOD=D3D11_FLOAT32_MAX;sd.MaxAnisotropy=1;
  ComPtr<ID3D11SamplerState> sampler;HR(device->CreateSamplerState(&sd,&sampler));ID3D11SamplerState* sp=sampler.Get();
  rt=output.Get();context->OMSetRenderTargets(1,&rt,nullptr);context->IASetInputLayout(nullptr);context->VSSetShader(pv.Get(),nullptr,0);context->PSSetShader(pp.Get(),nullptr,0);
  ID3D11ShaderResourceView* srv=hdr_srv.Get();context->PSSetShaderResources(0,1,&srv);context->PSSetSamplers(0,1,&sp);context->Draw(3,0);srv=nullptr;context->PSSetShaderResources(0,1,&srv);
 }
 td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;td.BindFlags=0;td.Usage=D3D11_USAGE_STAGING;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ComPtr<ID3D11Texture2D> staging;HR(device->CreateTexture2D(&td,nullptr,&staging));
 context->OMSetRenderTargets(0,nullptr,nullptr);context->CopyResource(staging.Get(),color.Get());D3D11_MAPPED_SUBRESOURCE data{};HR(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&data));
 std::vector<uint8_t> pixels(size_t(width)*height*4);for(UINT y=0;y<height;++y)std::memcpy(pixels.data()+size_t(y)*width*4,static_cast<const char*>(data.pData)+size_t(y)*data.RowPitch,width*4);context->Unmap(staging.Get(),0);return pixels;
}
static void save_warp_ppm(const std::filesystem::path& path,const std::vector<uint8_t>& pixels,UINT w,UINT h){
 std::ofstream stream(path,std::ios::binary);stream<<"P6\n"<<w<<" "<<h<<"\n255\n";for(size_t i=0;i<pixels.size();i+=4)stream.write(reinterpret_cast<const char*>(pixels.data()+i),3);if(!stream)throw std::runtime_error("Cannot write WARP preview");
}
void validate_dx_rendering(const std::filesystem::path& assets){
 constexpr UINT w=640,h=360;
 World probe;
 auto panel=[&](float x,float y,float alpha,Vec n,Vec color){
  uint32_t base=uint32_t(probe.vertices.size());
  for(Vec p:{Vec{x,-.8f,0},Vec{y,-.8f,0},Vec{y,.8f,0},Vec{x,.8f,0}})probe.vertices.push_back({p,n,color.x,color.y,color.z,alpha});
  probe.indices.insert(probe.indices.end(),{base,base+1,base+2,base,base+2,base+3});
 };
 panel(-.95f,-.35f,.94f,{0,1,0},{.30f,.32f,.34f});
 panel(-.30f,.30f,.16f,{0,0,1},{.15f,.50f,.18f});
 panel(.35f,.95f,.84f,{0,0,1},{.50f,.50f,.50f});
 Frame f;f.data={1,0,0,0,0,1,0,0,0,0,0,.5f,0,0,0,1,0,.7071f,.7071f,1,.30f,.40f,.50f,0,0,0,5,0,1,0,2,0};
 auto scene=make_cinematic_world(assets/"models.cebm",0,0);append_native_snow(scene,0,0);
 for(bool sm4:{true,false}){
  auto image=warp_image(probe,f,sm4,w,h);
  auto region=[&](UINT x0,UINT x1){std::array<double,3> sum{};int lo=255,hi=0;size_t count=0;
   for(UINT y=80;y<280;++y)for(UINT x=x0;x<x1;++x){auto k=(size_t(y)*w+x)*4;for(int c=0;c<3;++c)sum[c]+=image[k+c];lo=std::min(lo,int(image[k]));hi=std::max(hi,int(image[k]));++count;}
   for(auto& n:sum)n/=count;return std::make_pair(sum,hi-lo);
  };
  auto snow=region(42,200),tree=region(245,390),stone=region(445,600);
  std::cout<<(sm4?"SM4 HDR":"SM5")<<" WARP: snow "<<snow.first[0]<<","<<snow.first[1]<<","<<snow.first[2]<<" foliage "<<tree.first[0]<<","<<tree.first[1]<<","<<tree.first[2]<<" masonry contrast "<<stone.second<<"\n";
  if(snow.first[0]<145||snow.first[1]<145||snow.first[2]<145||std::abs(snow.first[0]-snow.first[2])>60||tree.first[1]<tree.first[0]+20||tree.first[1]<tree.first[2]+20||stone.second<8||std::abs(stone.first[0]-stone.first[1])>35)throw std::runtime_error("Material color/detail regression");
  const std::string name=sm4?"sm4":"sm5";
  save_warp_ppm(name+"-materials.ppm",image,w,h);
  auto winter=warp_image(scene,cinematic_frame(0,.65f,float(w)/h,0),sm4,w,h);save_warp_ppm(name+"-winter.ppm",winter,w,h);
 }
}
void validate_dx_shaders(){
 compile("VS","vs_3_0",true);compile("PS","ps_3_0",true);
 validate_linkage(compile("VS","vs_4_0",false,true).Get(),compile("PS","ps_4_0",false,true).Get());compile("GS","gs_4_0",false,true);compile("PostVS","vs_4_0",false,true);compile("PostPS","ps_4_0",false,true);compile("HudPS","ps_4_0",false,true);
 validate_linkage(compile("VS","vs_5_0",false,false,true).Get(),compile("PS","ps_5_0",false,false,true).Get());compile("PostVS","vs_5_0",false,false,true);compile("HudPS","ps_5_0",false,false,true);compile("VS","vs_5_0");compile("PS","ps_5_0");
}
std::unique_ptr<Renderer> make_dx(void* w,const Options& o,const World& world){
 if(o.api=="dx9")return std::make_unique<DX9>(w,o,world);if(o.api=="dx10")return std::make_unique<DX10>(w,o,world);if(o.api=="dx11")return std::make_unique<DX11>(w,o,world);if(o.api=="dx12")return std::make_unique<DX12>(w,o,world);throw std::runtime_error("Unknown Direct3D API");
}
#endif
