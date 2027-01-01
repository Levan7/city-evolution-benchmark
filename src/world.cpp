// SPDX-License-Identifier: GPL-2.0-or-later
#include "core.hpp"
#include <fstream>
#include <map>
#include <limits>
#include <cstring>
namespace {
constexpr float pi=3.14159265358979323846f;
struct Model{std::vector<Vertex> v;std::vector<uint32_t> i;};
using Models=std::map<std::pair<unsigned,unsigned>,Model>;
template<class T> void read(std::ifstream& f,T* p,size_t n){if(!f.read(reinterpret_cast<char*>(p),sizeof(T)*n)) throw std::runtime_error("Truncated model file");}
Models load(const std::filesystem::path& p){
 std::ifstream f(p,std::ios::binary);char magic[8];read(f,magic,8);if(std::memcmp(magic,"CEBM0001",8))throw std::runtime_error("Invalid model file");
 uint32_t count;read(f,&count,1);if(count>256)throw std::runtime_error("Invalid model count");
 Models m; for(unsigned j=0;j<count;j++){uint32_t h[4];read(f,h,4);if(!h[2]||h[2]>100000||!h[3]||h[3]>300000||h[3]%3)throw std::runtime_error("Invalid mesh size");
  Model a;a.v.resize(h[2]);a.i.resize(h[3]);read(f,a.v.data(),a.v.size());read(f,a.i.data(),a.i.size());for(auto i:a.i)if(i>=a.v.size())throw std::runtime_error("Bad index");if(!m.emplace(std::make_pair(h[0],h[1]),std::move(a)).second)throw std::runtime_error("Duplicate model");
 }return m;
}
uint32_t h(int x,int z){uint32_t u=uint32_t(x)*0x9e3779b9u^uint32_t(z)*0x85ebca6bu^0xc17e2027u;u^=u>>16;u*=0x7feb352du;u^=u>>15;u*=0x846ca68bu;return u^(u>>16);}
float river(float z){return -5.5f+2.f*std::sin(z*.16f);}
float elevation(float x,float z){
 float ridge=std::max(0.f,(z-7.f)/14.f);
 float west=std::max(0.f,(-x-10.f)/10.f);
 float hill=std::min(1.f,ridge*ridge)* (2.6f+2.5f*std::sin(x*.18f+.9f)*std::sin(x*.18f+.9f));
 hill+=std::min(1.f,west*west)*(.8f+1.2f*std::sin(z*.29f)*std::sin(z*.29f));
 float bank=std::clamp((std::abs(x-river(z))-2.6f)/2.f,0.f,1.f);
 return (0.10f+hill)*bank;
}
void draw(World& w,uint32_t first){uint32_t n=uint32_t(w.indices.size())-first;if(n)w.draws.push_back({first,n});}
void model(World& w,const Models& m,unsigned id,unsigned variant,float x,float z,float y,float scale=1,float angle=0){
 const Model& a=m.at({id,variant});uint32_t base=static_cast<uint32_t>(w.vertices.size()),first=static_cast<uint32_t>(w.indices.size());
 float c=std::cos(angle),s=std::sin(angle);
 for(Vertex v:a.v){if(id==300)v.a+=angle>1.f?2.f:4.f;else if(id==314)v.a+=6.f;v.p={x+(v.p.x*c+v.p.z*s)*scale,y+v.p.y*scale,z+(v.p.z*c-v.p.x*s)*scale};v.n={v.n.x*c+v.n.z*s,v.n.y,v.n.z*c-v.n.x*s};w.vertices.push_back(v);}
 for(uint32_t i:a.i)w.indices.push_back(i+base);
 draw(w,first);
}
Vec at(float x,float z){return {x,elevation(x,z),z};}
Vec norm(float x,float z){return unit(cross(at(x,z+.05f)-at(x,z-.05f),at(x+.05f,z)-at(x-.05f,z)));}
void quad(World& w,Vertex a,Vertex b,Vertex c,Vertex d){uint32_t i=static_cast<uint32_t>(w.vertices.size());w.vertices.insert(w.vertices.end(),{a,b,c,d});w.indices.insert(w.indices.end(),{i,i+1,i+2,i,i+2,i+3});}
void ground(World& w,int half){
 for(int z=-half;z<half;z+=4)for(int x=-half;x<half;x+=4){
  uint32_t start=uint32_t(w.indices.size());
  for(int dz=0;dz<4&&z+dz<half;dz++)for(int dx=0;dx<4&&x+dx<half;dx++){
   float px=float(x+dx),pz=float(z+dz);
   auto vertex=[&](float a,float b){float shade=.94f+.08f*float(h(int(a),int(b))%100)/99.f; Vec p=at(a,b);Vec n=norm(a,b);
    return Vertex{p,n,.49f*shade,.63f*shade,.30f*shade,.94f};};
   quad(w,vertex(px,pz),vertex(px+1,pz),vertex(px+1,pz+1),vertex(px,pz+1));
  }draw(w,start);
 }
 // Continuous ribbon. Ground hills conceal the outer edge, so the shoreline
 // follows the smooth heightfield instead of a staircase of blue tiles.
 uint32_t start=uint32_t(w.indices.size());
 auto water=[](float x,float z){return Vertex{{x,.058f,z},{0,1,0},.11f,.36f,.50f,1.5f};};
 for(int z=-half;z<half;z++){
  float a=river(float(z)),b=river(float(z+1));
  quad(w,water(a-4.f,float(z)),water(a+4.f,float(z)),water(b+4.f,float(z+1)),water(b-4.f,float(z+1)));
 }
 draw(w,start);
}
}
World make_world(const std::filesystem::path& path,bool low,bool high){
 Models models=load(path);World w;int half=low?16:high?30:24;
 // Reserve a generous capacity once; repeated exact reallocation would dominate loading.
 w.vertices.reserve(low?1000000:2500000);w.indices.reserve(low?1500000:4500000);
 ground(w,half);
 const unsigned old[]={64,65,66,101,102,106,62,107,109,110,5,93,94};
 const unsigned modern[]={67,68,69,103,104,52,86,88,89,90,92,108,113,75};
 for(int z=-half+1;z<half-1;z++)for(int x=-half+1;x<half-1;x++){
  uint32_t r=h(x,z);float xf=float(x)+.5f,zf=float(z)+.5f, y=elevation(xf,zf); float distance=std::abs(xf-river(zf));
  if(distance<3.5f){
   if(z==-5){model(w,models,47,5,xf,zf,.04f);continue;}
   if(distance<1.2f&&z%7==0&&x==int(river(zf)))model(w,models,314,0,xf,zf,.09f,1.15f,pi*.5f);
   continue;
  }
  if(z==-5&&distance<8.5f){model(w,models,11,5,xf,zf,std::max(.10f,y)+.026f);continue;}
  bool city=z<7&&x>-2, village=x<-10&&z<7;
  if(city||village){
   bool roadX=(x%5==0),roadZ=(z%5==0);
   if(roadX||roadZ){model(w,models,11,roadX&&roadZ?15:roadX?10:5,xf,zf,y+.026f);
    if(r%7==0)model(w,models,300,0,xf,zf,y+.06f,1.3f,roadX?pi*.5f:0);
    continue;}
   if((x&1)||(z&1))continue;
   unsigned id=city?modern[r%(sizeof(modern)/sizeof(*modern))]:old[r%(sizeof(old)/sizeof(*old))];
   float scale=city?1.16f:.98f;
   if(city&&x>half-8&&z<-half+8){const unsigned industrial[]={10,12,18,52,74,82,86};id=industrial[r%7];scale=1.1f;}
   model(w,models,id,0,xf,zf,y+.035f,scale,float(r%4)*pi/2);
  }else if(z>7&&x>0&&x%6==0&&z%6==0){
   model(w,models,z>14?114:111,0,xf,zf,y+.035f,1.1f);
  }else if(r%5<2){
   model(w,models,43+r%3,0,xf,zf,y+.005f,.76f+.4f*float(r%31)/30.f,float(r%4)*pi/2);
  }
 }
 if(w.vertices.empty()||w.indices.empty()||w.draws.empty()||w.vertices.size()>uint32_t(-1))throw std::runtime_error("Invalid scene");
 return w;
}
Frame camera_frame(int scene,double t,float aspect,bool low){
 float p=float(std::clamp(t,0.0,1.0));float range=low?.68f:1.f;float a=p*2.f*pi;Vec eye,target;
 if(scene==0){eye={(-14.f+28.f*p)*range,5.0f+3.5f*std::sin(p*pi),(-20.f+5.f*std::sin(a))*range}; target={(-6.f+10.f*p)*range,1.1f,(-1.f+6.f*p)*range};}
 else if(scene==1){eye={(18.f-32.f*p)*range,6.0f+3.0f*std::sin(p*pi), (2.f+3.f*std::sin(a*.45f))*range};target={(-4.f+8.f*p)*range,3.0f,17.f*range};}
 else {eye={(13.f-10.f*p)*range,2.7f+2.8f*std::sin(p*pi),(-17.f+22.f*p)*range};target={4.f*range,1.0f,(-3.f+14.f*p)*range};}
 Vec f=unit(target-eye),r=unit(cross(f,{0,1,0})),u=unit(cross(r,f));float v=1.f/std::tan(55.f*pi/360.f),near=.15f,far=100.f,A=far/(far-near),B=-near*far/(far-near);
 Frame b;auto row=[&](int i,Vec x,float w){b.data[4*i]=x.x;b.data[4*i+1]=x.y;b.data[4*i+2]=x.z;b.data[4*i+3]=w;};
 row(0,r*(v/aspect),-dot(r,eye)*(v/aspect));row(1,u*v,-dot(u,eye)*v);row(2,f*A,B-dot(f,eye)*A);row(3,f,-dot(f,eye));
 row(4,unit({-0.55f,.8f,-.38f}),scene==2?.38f:1.f);
 row(5,scene==2?Vec{.13f,.17f,.28f}:scene==1?Vec{.67f,.77f,.83f}:Vec{.49f,.70f,.84f},.008f);
 row(6,eye,p*20.f);row(7,{scene==1?1.f:0.f,scene==2?1.f:0.f,0.f},0.f);
 return b;
}
Stats calculate_stats(const std::vector<double>& ms){
 if(ms.empty())return {};
 std::vector<double> ordered=ms;double total=0;for(double t:ms){if(!std::isfinite(t)||t<=0)throw std::runtime_error("Invalid frame time");total+=t;}
 std::sort(ordered.begin(),ordered.end());auto q=[&](double p){return ordered[std::min(ordered.size()-1,size_t(std::ceil(p*ordered.size())-1))];};
 size_t n=std::max<size_t>(1,size_t(std::ceil(ordered.size()*.01)));double tail=0;for(size_t i=ordered.size()-n;i<ordered.size();i++)tail+=ordered[i];
 return {1000.*ms.size()/total,q(.5),q(.95),q(.99),1000.*n/tail,total/1000.,ms.size()};
}
