// SPDX-License-Identifier: GPL-3.0-or-later
#include "core.hpp"
namespace ce {void gpu_tests(const Options&,Result&);void dx9_tests(const Options&,Result&);int camera_regression();}
int main(int argc,char** argv){
 std::setvbuf(stdout,nullptr,_IONBF,0);std::setvbuf(stderr,nullptr,_IONBF,0);
 try{
  auto o=ce::parse(argc,argv);if(o.selftest)return ce::self_test();
  if(o.camera_test)return ce::camera_regression();
  if(o.list){
#ifdef _WIN32
  std::cout<<"dx9 dx11 dx12 gl vulkan\n";
#else
  std::cout<<"gl vulkan\n";
#endif
  return 0;}
  ce::Result r;
  if(o.test!="gpu"){
   uint64_t n=o.smoke?4096: o.preset=="low"?262144:o.preset=="medium"?524288:1048576;
   unsigned steps=o.smoke?64:512;
   unsigned workers=std::max(1u,std::min(128u,std::thread::hardware_concurrency()));
   for(unsigned threads:{1u,workers}){std::cout<<"CPU test: "<<threads<<" threads"<<std::endl;ce::TelemetryMonitor monitor;auto run=ce::cpu_run(n,steps,threads);monitor.finish();run.telemetry=monitor.since(0);r.cpu.push_back(std::move(run));}
   if(r.cpu[0].checksum!=r.cpu[1].checksum)throw std::runtime_error("CPU checksum mismatch");
  }
  if(o.test!="cpu"){if(o.api=="dx9")ce::dx9_tests(o,r);else ce::gpu_tests(o,r);}
  ce::write_results(o,r);return 0;
 }catch(const std::exception& e){std::cerr<<"ERROR: "<<e.what()<<'\n';return 1;}
}
