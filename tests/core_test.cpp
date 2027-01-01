// SPDX-License-Identifier: GPL-2.0-or-later
#include "core.hpp"
#include <iostream>
#include <numeric>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){
 if(argc!=2)return 1;
 try{
 auto a=calculate_stats({10,20,30,40});
 check(std::abs(a.mean_fps-40)<1e-6,"mean fps");check(a.p50_ms==20&&a.p99_ms==40&&a.low1_fps==25,"percentile/slowest 1%");
 for(bool low:{true,false}){World w=make_world(argv[1],low);uint64_t next=0;for(auto d:w.draws){check(d.first==next&&d.count%3==0,"contiguous draw ranges");next+=d.count;}check(next==w.indices.size(),"draw coverage");
  for(auto i:w.indices)check(i<w.vertices.size(),"index bounds");
  for(auto v:w.vertices)check(std::isfinite(v.p.x)&&std::isfinite(v.p.y)&&std::isfinite(v.p.z)&&std::isfinite(v.n.x)&&std::isfinite(v.n.y)&&std::isfinite(v.n.z)&&std::isfinite(v.r)&&std::isfinite(v.g)&&std::isfinite(v.b)&&std::isfinite(v.a),"finite vertex");
  for(int i=0;i<3;i++)for(double t:{0.,.5,1.}){auto f=camera_frame(i,t,16.f/9,low);for(float v:f.data)check(std::isfinite(v),"finite frame");}
  check(w.vertices.size()==(low?759828:1935560),"frozen vertex workload");check(w.indices.size()/3==(low?333886:832227),"frozen triangle workload");check(w.draws.size()==(low?437:1030),"frozen draw workload");
 }
 std::cout<<"PASS workload, index coverage, camera, finite mesh and metrics\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
