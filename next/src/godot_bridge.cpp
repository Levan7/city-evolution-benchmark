// SPDX-License-Identifier: GPL-3.0-or-later
#include "core.hpp"
#include "../../src/core.hpp"
#ifdef _WIN32
#include <windows.h>
namespace {
std::wstring quote(const std::wstring&s){std::wstring r=L"\"";unsigned slashes=0;for(wchar_t ch:s){if(ch==L'\\'){++slashes;continue;}if(ch==L'"'){r.append(slashes*2+1,L'\\');r+=ch;}else{r.append(slashes,L'\\');r+=ch;}slashes=0;}r.append(slashes*2,L'\\');r+=L'"';return r;}
struct Child {
 HANDLE process=nullptr,job=nullptr;
 ~Child(){if(job)CloseHandle(job);if(process){if(WaitForSingleObject(process,0)==WAIT_TIMEOUT)TerminateProcess(process,1);CloseHandle(process);}}
};
std::filesystem::path exe_directory(){wchar_t path[32768];auto n=GetModuleFileNameW(nullptr,path,32768);if(!n||n>=32768)throw std::runtime_error("Cannot locate benchmark executable");return std::filesystem::path(path).parent_path();}
}
#endif
namespace ce {
int camera_regression(){for(int s=0;s<5;++s){auto a=cinematic_camera(s,.1),b=cinematic_camera(s,.8);if(dot(a.eye-b.eye,a.eye-b.eye)<25)return 1;auto f=cinematic_frame(s,.5,16.f/9,1);for(auto x:f.data)if(!std::isfinite(x))return 2;}std::cout<<"PASS: five cinematic camera paths\n";return 0;}
void gpu_tests(const Options& opt,Result& result){
#ifndef _WIN32
 throw std::runtime_error("This hybrid launcher currently targets Windows; the Godot scene project can run natively on Linux.");
#else
 auto exe=exe_directory()/L"CEBenchmark-Godot.exe";if(!std::filesystem::exists(exe))throw std::runtime_error("Missing Godot export executable");
 const std::string expected_driver=opt.api=="dx12"?"d3d12":opt.api=="gl"?"opengl3":"vulkan";
 const std::wstring driver=opt.api=="dx12"?L"d3d12":opt.api=="gl"?L"opengl3":L"vulkan";
 const int quality=opt.preset=="low"?0:opt.preset=="medium"?1:2;
 result.engine=opt.api=="gl"?"Godot / Compatibility":"Godot / Forward+";
 auto folder=std::filesystem::absolute(opt.output);folder.replace_extension(".cinematic");std::filesystem::create_directories(folder);
 for(int stage:selected_stages(opt)){
  SceneResult sr;sr.name=cinematic_titles[stage];heartbeat(opt,"Building "+sr.name);
  auto geometry=folder/(std::to_wstring(stage)+L".scene");auto out=folder/(std::to_wstring(stage)+L".frames");
  auto measure=std::filesystem::path(out.wstring()+L".measuring"),telemetry=std::filesystem::path(out.wstring()+L".telemetry");
  std::error_code ec;std::filesystem::remove(out,ec);std::filesystem::remove(measure,ec);std::filesystem::remove(telemetry,ec);
  struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove(p,e);}} cleanup{geometry};
  {auto world=make_cinematic_world(opt.assets/"models.cebm",stage,quality);export_cinematic_world(world,geometry);std::cout<<sr.name<<": "<<world.vertices.size()<<" vertices, "<<world.indices.size()/3<<" triangles\n";}
  std::wstring command=quote(exe.wstring())+L" --audio-driver Dummy --rendering-driver "+driver+L" --rendering-method "+(opt.api=="gl"?L"gl_compatibility":L"forward_plus")+L" --resolution "+std::to_wstring(opt.width)+L"x"+std::to_wstring(opt.height);
  command+=L" --log-file "+quote((folder/(std::to_wstring(stage)+L".godot.log")).wstring());
  if(opt.fullscreen)command+=L" --fullscreen";if(!opt.vsync)command+=L" --disable-vsync";
  command+=L" -- "+quote(L"--world="+geometry.wstring())+L" "+quote(L"--out="+out.wstring())+L" --driver="+driver+L" --stage="+std::to_wstring(stage)+L" --quality="+std::to_wstring(quality)+L" --width="+std::to_wstring(opt.width)+L" --height="+std::to_wstring(opt.height)+L" --vsync="+(opt.vsync?L"1":L"0")+L" --smoke="+(opt.smoke?L"1":L"0");
  STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
  Child child;child.job=CreateJobObjectW(nullptr,nullptr);if(!child.job)throw std::runtime_error("Cannot create Godot child job");
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  if(!SetInformationJobObject(child.job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))throw std::runtime_error("Cannot supervise Godot child");
  if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,TRUE,CREATE_SUSPENDED,nullptr,exe.parent_path().c_str(),&si,&pi))throw std::runtime_error("Godot launch failed");
  child.process=pi.hProcess;
  if(!AssignProcessToJobObject(child.job,child.process)){CloseHandle(pi.hThread);throw std::runtime_error("Cannot supervise Godot process");}
  ResumeThread(pi.hThread);CloseHandle(pi.hThread);
  TelemetryMonitor monitor(0,0,true,child.process);
  double begin=-1;auto start=Clock::now();int ticks=0;
  while(WaitForSingleObject(child.process,250)==WAIT_TIMEOUT){
   if(begin<0&&std::filesystem::exists(measure))begin=monitor.time();
   if(ticks++%4==0)heartbeat(opt,sr.name+(begin>=0?" / measuring":" / Godot loading or warm-up"));
   auto t=monitor.current(),avg=monitor.averages(begin);
   std::ofstream h(telemetry);h<<"CPU "<<metric(t.cpu)<<"% | GPU "<<metric(t.gpu)<<"% | process CPU "<<metric(t.process_cpu)<<"%\nRAM "<<metric(t.ram,0)<<"/"<<metric(t.ram_total,0)<<" MiB | VRAM "<<metric(t.vram,0)<<"/"<<metric(t.vram_total,0)<<" MiB\nAvg CPU "<<metric(avg.cpu)<<"% | Avg GPU "<<metric(avg.gpu)<<"%";
   if(std::chrono::duration<double>(Clock::now()-start).count()>180)throw std::runtime_error("Godot stage timeout: "+sr.name);
  }
  DWORD exit=0;GetExitCodeProcess(child.process,&exit);double end=monitor.time();monitor.finish();
  if(exit!=0)throw std::runtime_error("Godot failed in "+sr.name+" (exit "+std::to_string(exit)+"). Check console log; no renderer fallback accepted.");
  std::ifstream log(folder/(std::to_wstring(stage)+L".godot.log"));std::string event;
  while(std::getline(log,event)){
   if(event.find("SCRIPT ERROR")!=std::string::npos||event.find("Shader compilation failed")!=std::string::npos||event.rfind("ERROR:",0)==0)
    throw std::runtime_error("Godot renderer reported an error in "+sr.name+": "+event);
  }
  if(opt.smoke&&(!std::filesystem::exists(std::filesystem::path(out.wstring()+L".mid.png"))||!std::filesystem::exists(std::filesystem::path(out.wstring()+L".png"))))throw std::runtime_error("Missing rendered diagnostic frames in "+sr.name);
  std::ifstream f(out);std::string actual,adapter,method,count,vsync,line;
  if(!std::getline(f,actual)||!std::getline(f,adapter)||!std::getline(f,method)||!std::getline(f,count)||!std::getline(f,vsync))throw std::runtime_error("Godot frame report missing");
  if(actual!=expected_driver||method!=(opt.api=="gl"?"gl_compatibility":"forward_plus"))throw std::runtime_error("Unexpected Godot renderer");
  result.actual_api=actual;result.adapter=adapter;if(adapter.empty()||adapter.find("llvmpipe")!=std::string::npos||adapter.find("Microsoft Basic")!=std::string::npos||adapter.find("SwiftShader")!=std::string::npos||adapter.find("GDI Generic")!=std::string::npos||adapter.find("WARP")!=std::string::npos||adapter.find("Software")!=std::string::npos||(!opt.vsync&&vsync!="0"))result.diagnostic=true;
  sr.draws=std::stoull(count);while(std::getline(f,line)){double value=std::stod(line);if(!std::isfinite(value)||value<=0)throw std::runtime_error("Invalid Godot frame interval");sr.frames.push_back(value);}
  if(sr.frames.empty())throw std::runtime_error("No measured Godot frames");
  sr.telemetry_source=monitor.source();if(begin>=0){sr.telemetry=monitor.since(begin);sr.telemetry.erase(std::remove_if(sr.telemetry.begin(),sr.telemetry.end(),[&](auto t){return t.elapsed>end-begin;}),sr.telemetry.end());}
  result.scenes.push_back(std::move(sr));write_results(opt,result);
 }
#endif
}
}
