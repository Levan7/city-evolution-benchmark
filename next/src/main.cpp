// SPDX-License-Identifier: GPL-3.0-or-later
#include "core.hpp"
#if defined(_WIN32) && !defined(CE_LEGACY32)
void validate_dx_shaders();
void validate_dx_rendering(const std::filesystem::path&);
#endif
#if defined(_WIN64)
#include <windows.h>
#include <shellapi.h>
static int legacy_child(){
 wchar_t path[32768]{};auto n=GetModuleFileNameW(nullptr,path,32768);if(!n||n>=32768)throw std::runtime_error("Cannot locate executable");
 auto exe=std::filesystem::path(path).parent_path()/L"legacy"/L"CEBenchmark-Legacy.exe";
 if(!std::filesystem::exists(exe))throw std::runtime_error("Missing packaged 32-bit legacy executable");
 auto quote=[](const std::wstring& s){std::wstring q=L"\"";unsigned slash=0;for(wchar_t c:s){if(c==L'\\'){++slash;continue;}if(c==L'"'){q.append(slash*2+1,L'\\');q+=c;}else{q.append(slash,L'\\');q+=c;}slash=0;}q.append(slash*2,L'\\');return q+L"\"";};
 int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);if(!argv)throw std::runtime_error("Cannot parse command line");
 std::wstring cmd=quote(exe.wstring());for(int i=1;i<argc;i++)cmd+=L" "+quote(argv[i]);LocalFree(argv);
 struct Handles{HANDLE process=nullptr,job=nullptr;~Handles(){if(job)CloseHandle(job);if(process)CloseHandle(process);}} h;
 h.job=CreateJobObjectW(nullptr,nullptr);if(!h.job)throw std::runtime_error("Cannot supervise legacy child");
 JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
 if(!SetInformationJobObject(h.job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))throw std::runtime_error("Cannot configure legacy child job");
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_SUSPENDED,nullptr,nullptr,&si,&pi))throw std::runtime_error("Cannot start legacy 32-bit executable");
 h.process=pi.hProcess;
 if(!AssignProcessToJobObject(h.job,h.process)){TerminateProcess(h.process,2);CloseHandle(pi.hThread);throw std::runtime_error("Cannot supervise legacy child");}
 ResumeThread(pi.hThread);CloseHandle(pi.hThread);
 if(WaitForSingleObject(h.process,INFINITE)!=WAIT_OBJECT_0)throw std::runtime_error("Legacy child wait failed");DWORD status=1;GetExitCodeProcess(h.process,&status);return int(status);
}
#endif
namespace ce {void gpu_tests(const Options&,Result&);void dx9_tests(const Options&,Result&);int camera_regression();}
int main(int argc,char** argv){
 std::setvbuf(stdout,nullptr,_IONBF,0);std::setvbuf(stderr,nullptr,_IONBF,0);
 try{
  auto o=ce::parse(argc,argv);if(o.selftest)return ce::self_test();
  if(o.camera_test)return ce::camera_regression();
#if defined(_WIN32) && !defined(CE_LEGACY32)
  if(o.render_test){::validate_dx_rendering(o.assets);std::cout<<"PASS: SM4 HDR and SM5 real WARP material and winter rendering\n";return 0;}
  if(o.shader_test){::validate_dx_shaders();std::cout<<"PASS: native SM3, SM4 and SM5 shader compilation\n";return 0;}
#endif
  if(o.render_test||o.shader_test)throw std::runtime_error("Native shader diagnostics require 64-bit Windows");
  if(o.list){
#if defined(CE_LEGACY32)
  std::cout<<"dx7 dx8\n";
#elif defined(_WIN32)
  std::cout<<"dx7 dx8 dx9 dx10 dx11 dx12 gl vulkan\n";
#else
  std::cout<<"gl vulkan\n";
#endif
  return 0;}
#if defined(_WIN64)
  if(o.test!="cpu"&&(o.api=="dx7"||o.api=="dx8"))return legacy_child();
#elif defined(CE_LEGACY32)
  if(o.test!="cpu"&&o.api!="dx7"&&o.api!="dx8")throw std::runtime_error("32-bit legacy executable supports DX7/8 only");
#endif
  ce::Result r;
  try{
   ce::heartbeat(o,"Starting benchmark");ce::write_results(o,r);
  if(o.test=="all"||o.test=="cpu"){
   uint64_t n=o.smoke?4096: o.preset=="low"?262144:o.preset=="medium"?524288:1048576;
   unsigned steps=o.smoke?64:512;
   unsigned workers=std::max(1u,std::min(128u,std::thread::hardware_concurrency()));
   for(unsigned threads:{1u,workers}){ce::heartbeat(o,"CPU test: "+std::to_string(threads)+" threads");std::cout<<"CPU test: "<<threads<<" threads"<<std::endl;ce::TelemetryMonitor monitor;auto run=ce::cpu_run(n,steps,threads);monitor.finish();run.telemetry=monitor.since(0);r.cpu.push_back(std::move(run));ce::write_results(o,r);}
   if(r.cpu[0].checksum!=r.cpu[1].checksum)throw std::runtime_error("CPU checksum mismatch");
  }
  if(o.test!="cpu"){ce::heartbeat(o,"Initializing "+o.api);if(o.api=="dx7"||o.api=="dx8"||o.api=="dx9"||o.api=="dx10"||o.api=="dx11")ce::dx9_tests(o,r);else ce::gpu_tests(o,r);}
  r.complete=true;ce::write_results(o,r);ce::heartbeat(o,"Finished");return 0;
  }catch(const std::exception& e){r.complete=false;r.error=e.what();try{ce::write_results(o,r);ce::heartbeat(o,"Failed");}catch(...){}throw;}
 }catch(const std::exception& e){std::cerr<<"ERROR: "<<e.what()<<'\n';return 1;}
}
