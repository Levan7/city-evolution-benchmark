// SPDX-License-Identifier: GPL-3.0-or-later
#include "core.hpp"
namespace ce {void gpu_tests(const Options&,Result&);}
int main(int argc,char** argv){
 try{
  auto o=ce::parse(argc,argv);if(o.selftest)return ce::self_test();
  if(o.list){std::cout<<"dx11 dx12 gl vulkan\n";return 0;}
  ce::Result r;
  if(o.test!="gpu"){
   uint64_t n=o.smoke?4096: o.preset=="low"?262144:o.preset=="medium"?524288:1048576;
   unsigned steps=o.smoke?64:512;
   unsigned workers=std::max(1u,std::min(128u,std::thread::hardware_concurrency()));
   r.cpu.push_back(ce::cpu_run(n,steps,1));r.cpu.push_back(ce::cpu_run(n,steps,workers));
   if(r.cpu[0].checksum!=r.cpu[1].checksum)throw std::runtime_error("CPU checksum mismatch");
  }
  if(o.test!="cpu")ce::gpu_tests(o,r);
  ce::write_results(o,r);return 0;
 }catch(const std::exception& e){std::cerr<<"ERROR: "<<e.what()<<'\n';return 1;}
}
