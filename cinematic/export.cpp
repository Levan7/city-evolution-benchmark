// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/core.hpp"
#include <iostream>
int main(int argc,char** argv){
 try{
  if(argc!=5)throw std::runtime_error("Usage: ce-scene-export models.cebm stage quality output");
  int stage=std::stoi(argv[2]),quality=std::stoi(argv[3]);auto w=make_cinematic_world(argv[1],stage,quality);
  auto a=cinematic_camera(stage,0),b=cinematic_camera(stage,1);
  if(dot(b.eye-a.eye,b.eye-a.eye)<100)throw std::runtime_error("Camera did not move");
  for(auto i:w.indices)if(i>=w.vertices.size())throw std::runtime_error("Invalid world index");
  export_cinematic_world(w,argv[4]);std::cout<<w.vertices.size()<<" vertices, "<<w.indices.size()/3<<" triangles, "<<w.draws.size()<<" draws\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}
}
