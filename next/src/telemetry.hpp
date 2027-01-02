// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <dxgi1_4.h>
#include <cwchar>
// Win32 legacy macros collide with HARFANG ForwardPipelineFog fields.
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif
#endif
namespace ce {
using TeleClock=std::chrono::steady_clock;
// -1 is unavailable, never a measurement of zero.
struct TelemetrySample {double elapsed=0,cpu=-1,process_cpu=-1,gpu=-1,ram=-1,process_ram=-1,vram=-1,ram_total=-1,vram_total=-1;};
struct TelemetrySummary {double average=-1,peak=-1;size_t count=0;};
inline TelemetrySummary summarize(const std::vector<TelemetrySample>& samples,double TelemetrySample::*field){
 TelemetrySummary m;double sum=0;
 for(const auto& s:samples){double v=s.*field;if(std::isfinite(v)&&v>=0){sum+=v;m.peak=std::max(m.peak,v);++m.count;}}
 if(m.count)m.average=sum/m.count;return m;
}
inline std::string metric(double d,int decimals=1){if(!std::isfinite(d)||d<0)return "N/A";char b[64];std::snprintf(b,sizeof(b),"%.*f",decimals,d);return b;}
class TelemetryMonitor {
 std::mutex lock;std::condition_variable wake;bool closing=false;
 TeleClock::time_point start=TeleClock::now();std::thread worker;
 std::vector<TelemetrySample> samples;TelemetrySample latest;std::string gpu_source="Unavailable";
#ifdef _WIN32
 HANDLE target_process=GetCurrentProcess();
 PDH_HQUERY query=nullptr;PDH_HCOUNTER engines=nullptr,memory=nullptr;
 std::wstring adapter_luid;double dedicated_total=-1;
 // NVML is optional, dynamically loaded only from the NVIDIA driver installation.
 HMODULE nvml=nullptr;void* nv_device=nullptr;bool nv_initialized=false;
 struct NvUtil{unsigned gpu,memory;};
 struct NvMemory{unsigned long long total,free,used;};
 using NvInit=int (__cdecl*)();using NvCount=int (__cdecl*)(unsigned*);using NvHandle=int (__cdecl*)(unsigned,void**);
 using NvGetUtil=int (__cdecl*)(void*,NvUtil*);using NvGetMemory=int (__cdecl*)(void*,NvMemory*);
 NvInit nv_shutdown=nullptr;NvGetUtil nv_util=nullptr;NvGetMemory nv_memory=nullptr;
 template<class T> T nv_symbol(const char* n){return reinterpret_cast<T>(GetProcAddress(nvml,n));}
 void init_nvml(){
  nvml=LoadLibraryExW(L"nvml.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!nvml){wchar_t pf[32768];auto n=GetEnvironmentVariableW(L"ProgramW6432",pf,32768);
   if(n&&n<32768){std::wstring dll=std::wstring(pf)+L"\\NVIDIA Corporation\\NVSMI\\nvml.dll";nvml=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);}}
  if(!nvml)return;
  auto init=nv_symbol<NvInit>("nvmlInit_v2");nv_shutdown=nv_symbol<NvInit>("nvmlShutdown");
  auto count=nv_symbol<NvCount>("nvmlDeviceGetCount_v2");auto handle=nv_symbol<NvHandle>("nvmlDeviceGetHandleByIndex_v2");
  nv_util=nv_symbol<NvGetUtil>("nvmlDeviceGetUtilizationRates");nv_memory=nv_symbol<NvGetMemory>("nvmlDeviceGetMemoryInfo");
  if(!init||!nv_shutdown||!count||!handle||!nv_util||!nv_memory||init()!=0)return;
  nv_initialized=true;unsigned n=0;void* device=nullptr;
  // Match only the single NVIDIA GPU, never select an arbitrary GPU in a multi-NVIDIA system.
  if(count(&n)==0&&n==1&&handle(0,&device)==0){nv_device=device;gpu_source="NVIDIA NVML / WDDM fallback";}
 }
 uint64_t idle0=0,total0=0,process0=0;bool cpu_seeded=false;
 static uint64_t ticks(FILETIME t){return (uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;}
 static constexpr double mib=1048576.;
 void init_adapter(unsigned vendor,unsigned device,bool graphics){
  if(!graphics)return;
  bool unidentified=!vendor||!device;
  IDXGIFactory1* factory=nullptr;if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))return;
  DXGI_ADAPTER_DESC1 match{};int count=0,nvidia=0;
  for(UINT i=0;;++i){IDXGIAdapter1* a=nullptr;if(factory->EnumAdapters1(i,&a)!=S_OK)break;DXGI_ADAPTER_DESC1 d{};if(SUCCEEDED(a->GetDesc1(&d))&&!(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)){if(d.VendorId==0x10de)++nvidia;if(unidentified||(d.VendorId==vendor&&d.DeviceId==device)){match=d;++count;}}a->Release();}
  factory->Release();if(count!=1)return; // Don't attribute other adapters' load to the benchmark GPU.
  wchar_t key[80];swprintf(key,80,L"luid_0x%08x_0x%08x",unsigned(match.AdapterLuid.HighPart),unsigned(match.AdapterLuid.LowPart));
  adapter_luid=key;dedicated_total=double(match.DedicatedVideoMemory)/mib;
  gpu_source="Windows WDDM / PDH";
  if(match.VendorId==0x10de&&nvidia==1)init_nvml();
  if(unidentified)gpu_source+=" (only detected adapter; unverified renderer)";
  std::printf("Telemetry adapter: %s\n",gpu_source.c_str());
  if(PdhOpenQueryW(nullptr,0,&query)!=ERROR_SUCCESS){query=nullptr;return;}
  if(PdhAddEnglishCounterW(query,L"\\GPU Engine(*)\\Utilization Percentage",0,&engines)!=ERROR_SUCCESS)engines=nullptr;
  if(PdhAddEnglishCounterW(query,L"\\GPU Adapter Memory(*)\\Dedicated Usage",0,&memory)!=ERROR_SUCCESS)memory=nullptr;
 }
 template<class F> void array(PDH_HCOUNTER c,F fn){
  if(!c)return;DWORD bytes=0,count=0;
  if(PdhGetFormattedCounterArrayW(c,PDH_FMT_DOUBLE,&bytes,&count,nullptr)!=PDH_MORE_DATA||bytes==0||bytes>64*1024*1024)return;
  std::vector<unsigned char> buf(bytes);auto* values=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
  if(PdhGetFormattedCounterArrayW(c,PDH_FMT_DOUBLE,&bytes,&count,values)!=ERROR_SUCCESS)return;
  for(DWORD i=0;i<count;++i){auto& a=values[i];if(a.FmtValue.CStatus!=PDH_CSTATUS_VALID_DATA&&a.FmtValue.CStatus!=PDH_CSTATUS_NEW_DATA)continue;
   std::wstring name=a.szName;auto pos=name.find(adapter_luid);double v=a.FmtValue.doubleValue;if(pos!=std::wstring::npos&&std::isfinite(v)&&v>=0)fn(name.substr(pos),v);}
 }
#endif
 TelemetrySample collect(){
  TelemetrySample s;s.elapsed=std::chrono::duration<double>(TeleClock::now()-start).count();
#ifdef _WIN32
  FILETIME idle{},kernel{},user{},create{},exit{},pk{},pu{};
  if(GetSystemTimes(&idle,&kernel,&user)&&GetProcessTimes(target_process,&create,&exit,&pk,&pu)){
   auto id=ticks(idle),total=ticks(kernel)+ticks(user),proc=ticks(pk)+ticks(pu);
   if(cpu_seeded&&total>total0&&id>=idle0&&proc>=process0){double dt=double(total-total0);s.cpu=std::clamp(100.*(1.-double(id-idle0)/dt),0.,100.);s.process_cpu=std::clamp(100.*double(proc-process0)/dt,0.,100.);}
   idle0=id;total0=total;process0=proc;cpu_seeded=true;
  }
  MEMORYSTATUSEX ms{};ms.dwLength=sizeof(ms);if(GlobalMemoryStatusEx(&ms)){s.ram_total=double(ms.ullTotalPhys)/mib;s.ram=double(ms.ullTotalPhys-ms.ullAvailPhys)/mib;}
  PROCESS_MEMORY_COUNTERS pm{};pm.cb=sizeof(pm);if(GetProcessMemoryInfo(target_process,&pm,sizeof(pm)))s.process_ram=double(pm.WorkingSetSize)/mib;
  s.vram_total=dedicated_total;
  if(query&&PdhCollectQueryData(query)==ERROR_SUCCESS){
   // Each physical engine is shared by processes. Sum process counters for that engine,
   // then use the busiest engine as Windows Task Manager-style GPU utilization.
   std::map<std::wstring,double> busy;
   array(engines,[&](std::wstring name,double value){auto dup=name.find(L'#');if(dup!=std::wstring::npos)name.resize(dup);busy[name]+=value;});
   for(const auto& e:busy)s.gpu=std::max(s.gpu,std::clamp(e.second,0.,100.));
   double dedicated=0;bool found=false;
   array(memory,[&](const std::wstring&,double value){dedicated+=value;found=true;});if(found)s.vram=dedicated/mib;
  }
  if(nv_device){
   NvUtil u{};NvMemory m{};
   if(nv_util(nv_device,&u)==0&&u.gpu<=100)s.gpu=u.gpu;
   if(nv_memory(nv_device,&m)==0&&m.total&&m.used<=m.total){s.vram_total=double(m.total)/mib;s.vram=double(m.used)/mib;}
  }
#endif
  return s;
 }
 void poll(){auto s=collect();std::lock_guard<std::mutex> g(lock);latest=s;samples.push_back(s);}
public:
 explicit TelemetryMonitor(unsigned vendor=0,unsigned device=0,bool graphics=false
#ifdef _WIN32
 ,HANDLE target=GetCurrentProcess()
#endif
 ){
#ifdef _WIN32
  target_process=target;
  init_adapter(vendor,device,graphics||vendor!=0||device!=0);
#endif
  poll();worker=std::thread([this]{std::unique_lock<std::mutex> g(lock);while(!wake.wait_for(g,std::chrono::milliseconds(500),[this]{return closing;})){g.unlock();poll();g.lock();}});
 }
 TelemetryMonitor(const TelemetryMonitor&)=delete;
 ~TelemetryMonitor(){finish();
#ifdef _WIN32
 if(query)PdhCloseQuery(query);if(nv_initialized&&nv_shutdown)nv_shutdown();if(nvml)FreeLibrary(nvml);
#endif
 }
 void finish(){if(!worker.joinable())return;{std::lock_guard<std::mutex> g(lock);closing=true;}wake.notify_all();worker.join();poll();}
 double time()const{return std::chrono::duration<double>(TeleClock::now()-start).count();}
 std::string source()const{return gpu_source;}
 TelemetrySample averages(double begin){TelemetrySample a;if(begin<0)return a;std::lock_guard<std::mutex> g(lock);double cs=0,gs=0;unsigned cn=0,gn=0;for(const auto& s:samples)if(s.elapsed>=begin){if(s.cpu>=0){cs+=s.cpu;++cn;}if(s.gpu>=0){gs+=s.gpu;++gn;}}if(cn)a.cpu=cs/cn;if(gn)a.gpu=gs/gn;return a;}
 TelemetrySample current(){std::lock_guard<std::mutex> g(lock);return latest;}
 std::vector<TelemetrySample> since(double begin){std::lock_guard<std::mutex> g(lock);std::vector<TelemetrySample> out;for(auto s:samples)if(s.elapsed>=begin){s.elapsed-=begin;out.push_back(s);}return out;}
};
}
