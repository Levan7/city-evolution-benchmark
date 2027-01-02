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

// Original City Evolution environments. All renderer profiles use this same geometry and timeline.
namespace {
float cinematic_height(int scene,float x,float z){
 if(scene==0){
  float d=std::sqrt(x*x+(z-13)*(z-13));
  return 5.6f*std::clamp((23.f-d)/13.f,0.f,1.f)+.45f*std::sin(x*.14f)*std::sin(z*.12f)*std::min(1.f,std::max(0.f,(d-10)/5));
 }
 if(scene==1)return .7f*std::sin(z*.11f)+1.1f*std::sin(x*.12f)*std::sin(z*.07f)+.018f*x*x/(1+.07f*std::abs(x));
 if(scene==3){
  float d=std::max(std::abs(x)-18.f,std::abs(z)-30.f);
  return .055f*std::sin(x*.41f)*std::cos(z*.17f)+std::clamp(d/12.f,0.f,1.f)*(2.5f+2.f*std::sin(x*.16f+z*.13f));
 }
 return .06f*std::sin(x*.13f)*std::sin(z*.11f);
}
}
// Original industrial props, with explicit flat normals and per-material tags.
namespace {
void block(World& w,Vec c,Vec size,Vec color,float tag=.38f){
 Vec a=c-size*.5f,b=c+size*.5f;uint32_t start=uint32_t(w.indices.size());
 auto face=[&](Vec n,Vec p,Vec q,Vec r,Vec t){auto v=[&](Vec x){return Vertex{x,n,color.x,color.y,color.z,tag};};quad(w,v(p),v(q),v(r),v(t));};
 face({0,1,0},{a.x,b.y,a.z},{a.x,b.y,b.z},{b.x,b.y,b.z},{b.x,b.y,a.z});
 face({0,-1,0},{a.x,a.y,a.z},{b.x,a.y,a.z},{b.x,a.y,b.z},{a.x,a.y,b.z});
 face({1,0,0},{b.x,a.y,a.z},{b.x,b.y,a.z},{b.x,b.y,b.z},{b.x,a.y,b.z});
 face({-1,0,0},{a.x,a.y,b.z},{a.x,b.y,b.z},{a.x,b.y,a.z},{a.x,a.y,a.z});
 face({0,0,1},{a.x,a.y,b.z},{b.x,a.y,b.z},{b.x,b.y,b.z},{a.x,b.y,b.z});
 face({0,0,-1},{b.x,a.y,a.z},{a.x,a.y,a.z},{a.x,b.y,a.z},{b.x,b.y,a.z});
 draw(w,start);
}
void beam(World& w,Vec a,Vec b,float width,Vec color,float tag=.38f){
 Vec d=unit(b-a),r=unit(cross(d,std::abs(d.y)>.95f?Vec{1,0,0}:Vec{0,1,0}))*width*.5f,u=unit(cross(d,r))*width*.5f;
 Vec corners[]={a-r-u,a+r-u,a+r+u,a-r+u,b-r-u,b+r-u,b+r+u,b-r+u};
 uint32_t start=uint32_t(w.indices.size());
 auto f=[&](int i,int j,int k,int l){Vec n=unit(cross(corners[j]-corners[i],corners[k]-corners[i]));auto v=[&](int m){return Vertex{corners[m],n,color.x,color.y,color.z,tag};};quad(w,v(i),v(j),v(k),v(l));};
 f(0,3,2,1);f(4,5,6,7);f(0,1,5,4);f(1,2,6,5);f(2,3,7,6);f(3,0,4,7);draw(w,start);
}
void outpost(World& w,int quality){
 const Vec steel{.23f,.29f,.32f}, rust{.34f,.22f,.16f}, dark{.075f,.11f,.13f}, frost{.70f,.78f,.83f}, signal{.53f,.19f,.085f};
 // Low science labs flank an empty, windswept access lane.
 for(int side:{-1,1})for(int k=0;k<3;k++){
  float x=side*(9.1f+(k%2)*1.1f),z=-18.f+15.f*k,ht=3.7f+(k%2)*1.2f;
  block(w,{x,ht*.5f,z},{7.8f,ht,10.4f},k%2?steel:rust);
  block(w,{x,ht+.2f,z},{8.2f,.4f,10.8f},frost);
  for(int i=-5;i<=5;i++){float zz=z+i*.92f;block(w,{x-side*3.95f,ht*.5f,zz},{.16f,ht,.14f},steel);}
  for(int i=-1;i<=1;i++){float zz=z+i*2.7f;block(w,{x-side*4.04f,2.25f,zz},{.12f,1.05f,1.8f},dark,.47f);block(w,{x-side*4.13f,2.25f,zz},{.11f,1.15f,.08f},steel);}
  block(w,{x-side*4.05f,1.08f,z-4.0f},{.18f,2.15f,1.4f},dark,.47f);
  block(w,{x-side*4.18f,2.8f,z-4.f},{.30f,.15f,.60f},Vec{.75f,.35f,.08f},.71f);
  block(w,{x,ht+.7f,z+2.3f},{2.4f,1.f,1.5f},steel);
  for(int i=0;i<7;i++)block(w,{x-1.f+i*.33f,ht+.7f,z+3.07f},{.13f,.65f,.08f},dark);
  for(int i=0;i<4;i++)block(w,{x-side*(4.9f+i*.40f),.25f,z+3.5f},{.36f,.46f,.72f},i%2?rust:steel);
 }
 // Tall weather-instrument mast, framed empty equipment bay and pipes.
 for(int side:{-1,1}){
  float x=side*13.7f;
  for(int j=0;j<4;j++){
   float y=j*2.8f;
   beam(w,{x-1.5f,y,24},{x-1.5f,y+2.8f,24},.18f,steel);beam(w,{x+1.5f,y,24},{x+1.5f,y+2.8f,24},.18f,steel);
   beam(w,{x-1.5f,y,24},{x+1.5f,y+2.8f,24},.12f,rust);beam(w,{x+1.5f,y,24},{x-1.5f,y+2.8f,24},.12f,rust);
  }
  beam(w,{x-2,11.2f,24},{x+2,11.2f,24},.17f,steel);
  block(w,{x,11.45f,24},{.24f,.35f,.24f},signal,.72f);
  for(int k=0;k<7;k++){float z=-25.f+k*8.f;block(w,{side*16.5f,1.8f,z},{.19f,3.6f,.19f},steel);beam(w,{side*16.5f,2.85f,z},{side*16.5f,2.85f,z+8},.42f,rust);}
  for(int k=0;k<10+quality*7;k++){
   uint32_t seed=h(side,k);float z=-29.f+float(seed%580)/10.f,xp=side*(5.0f+float((seed>>10)%35)/10.f);
   if(std::abs(z+18)<4||std::abs(z+3)<4||std::abs(z-12)<4)continue;
   float ht=.55f+float(seed%6)*.11f;
   block(w,{xp,ht*.5f,z},{1.2f,ht,1.1f},seed%2?rust:steel);
   block(w,{xp,ht+.03f,z},{1.25f,.10f,1.15f},frost);
  }
 }
 // Distinct final silhouette: fenced observation platform and raised sensor array.
 block(w,{0,.6f,29},{14,1.2f,6},dark);
 block(w,{0,1.3f,29},{14.3f,.2f,6.2f},frost);
 for(int side:{-1,1}){beam(w,{side*5.f,1.4f,29},{side*5.f,8.9f,29},.36f,steel);beam(w,{side*5.f,8.9f,29},{0,10.2f,29},.26f,steel);}
 for(int k=-5;k<=5;k++){beam(w,{float(k),7.5f+std::abs(k)*.18f,28},{float(k),9.4f+std::abs(k)*.10f,30},.28f,steel);}
}
}

World make_cinematic_world(const std::filesystem::path& path,int scene,int quality){
 if(scene<0||scene>4||quality<0||quality>2)throw std::runtime_error("Invalid cinematic scenario");
 World w;
 if(scene==4){
  // Independent feature test: exactly 1,536 solid floating cubes at every quality.
  // The profile changes shading settings, not cube count.
  for(int z=0;z<8;z++)for(int y=0;y<12;y++)for(int x=0;x<16;x++){
   uint32_t r=h(x+y*31,z);Vec c{.18f+float(r%100)*.006f,.22f+float((r>>9)%100)*.006f,.28f+float((r>>17)%100)*.006f};
   block(w,{(x-7.5f)*1.65f,1.0f+y*1.65f,(z-3.5f)*1.65f},{1.05f,1.05f,1.05f},c,8.38f);
  }
  return w;
 }
 Models models=load(path);const int half=quality==0?36:quality==1?48:62;
 auto height=[&](float x,float z){return cinematic_height(scene,x,z);};
 auto vtx=[&](float x,float z){float y=height(x,z),t=.92f+.16f*float(h(int(x*2),int(z*2))%101)/100.f;
  Vec n=unit({height(x-.1f,z)-height(x+.1f,z),.2f,height(x,z-.1f)-height(x,z+.1f)});
  Vec c=(scene==0||scene==3)?Vec{.68f,.76f,.82f}:scene==1?Vec{.25f,.34f,.17f}:Vec{.28f,.34f,.25f};
  if(scene==0&&std::abs(x)<1.75f&&z<6)c={.35f,.32f,.30f};
  if(scene==3&&std::abs(x)<3.f)c={.30f,.36f,.39f};
  if(scene==1&&std::abs(x-2.f*std::sin(z*.10f))<1.5f)c={.34f,.27f,.17f};
  return Vertex{{x,y,z},n,c.x*t,c.y*t,c.z*t,(scene==3&&std::abs(x)<3.f)?.25f:.94f};};
 for(int z=-half;z<half;z+=4)for(int x=-half;x<half;x+=4){uint32_t start=uint32_t(w.indices.size());
  for(int j=z;j<std::min(z+4,half);++j)for(int i=x;i<std::min(x+4,half);++i)
   quad(w,vtx(float(i),float(j)),vtx(float(i+1),float(j)),vtx(float(i+1),float(j+1)),vtx(float(i),float(j+1)));
  draw(w,start);
 }
 auto put=[&](unsigned id,unsigned variant,float x,float z,float scale,float angle=0.f,float lift=.025f){model(w,models,id,variant,x,z,height(x,z)+lift,scale,angle);};
 if(scene==0){
  // Large original castle perched on a broad snow-covered summit, village below.
  put(114,0,0,13,12,0);
  for(int side:{-1,1})for(int k=0;k<5;k++)put(64+(k%3),0,float(side)*(4.f+float(k%2)*2),-18.f+float(k)*3.4f,2.5f,side==1?pi:0);
 }
 if(scene<2){
  // Fixed placement lattice: higher presets extend the world and increase canopy density.
  int step=quality==0?4:quality==1?3:2;
  for(int z=-half+2;z<half-2;z+=step)for(int x=-half+2;x<half-2;x+=step){
   uint32_t r=h(x+scene*123,z);if(r%100> (quality==2?84:72))continue;
   float xf=x+float(r%31)/31.f*1.2f,zf=z+float((r>>8)%31)/31.f*1.2f;
   if(scene==0){
    // Keep the actual camera sweep free of trees even at the densest preset.
    // Model bounds at final approach could otherwise engulf the camera.
    float camera_x=-13.f+(zf+25.f)*25.f/32.f;
    bool camera_clear=zf>-30.f&&zf<13.f&&std::abs(xf-camera_x)<5.2f;
    if(camera_clear||(std::abs(xf)<11&&std::abs(zf-13)<13)||(std::abs(xf)<10&&zf<6&&zf>-24))continue;
   }
   if(scene==1&&std::abs(xf-2.f*std::sin(zf*.10f))<3.4f)continue;
   put(43+r%3,0,xf,zf,3.6f+float(r%43)*.071f,float(r%360)*pi/180.f);
  }
 }else if(scene==2){
  const unsigned buildings[]={64,65,66,67,68,69,101,102,103,104,106,108,113,75};
  // Boulevard, cross streets and packed original buildings. Roads are original game models.
  for(int z=-half+1;z<half-1;z+=2)for(int x=-half+1;x<half-1;x+=2){
   uint32_t r=h(x,z);bool roadX=std::abs(x)<3||std::abs(x%12)<=1,roadZ=std::abs(z%12)<=1;
   if(roadX||roadZ){put(11,roadX&&roadZ?15:roadX?10:5,float(x),float(z),2.f,0,.04f);
    if(r%6==0)put(300,0,float(x),float(z),2.f,roadX?pi*.5f:0,.065f);
   }else if(r%7==0){put(43+r%3,0,float(x),float(z),2.5f);}
   else if((x%4==1||x%4==-3)&&(z%4==1||z%4==-3)){
    put(buildings[r%(sizeof(buildings)/sizeof(*buildings))],0,float(x),float(z),3.2f+float(r%13)*.025f,float(r%4)*pi*.5f);
   }
  }
 }
 if(scene==1)block(w,{0,0,0},{.20f,.20f,.20f},{.96f,.79f,.23f},10.70f);
 if(scene==3){
  outpost(w,quality);
  // Sparse windswept pines outside the station perimeter.
  int step=quality==0?8:quality==1?6:4;
  for(int z=-half+2;z<half-2;z+=step)for(int x=-half+2;x<half-2;x+=step){
   if(std::abs(x)<21&&std::abs(z)<34)continue;
   uint32_t r=h(x+313,z);if(r%100<58)put(43+r%3,0,float(x),float(z),3.2f+float(r%40)*.055f,float(r%360)*pi/180);
  }
 }
 if(w.indices.empty()||w.vertices.empty())throw std::runtime_error("Empty cinematic world");
 return w;
}
CinematicCamera cinematic_camera(int scene,double progress){
 float p=float(std::clamp(progress,0.,1.)),a=pi*p;
 CinematicCamera c{};
 if(scene==0){c.eye={-13.f+25.f*p,4.5f+7.5f*std::sin(a*.84f),-25.f+32.f*p};c.target={0,9.0f,13};c.sun=unit({-.62f,.53f,-.44f});c.sky={.34f,.47f,.62f};c.day=.85f;c.night=.18f;c.snow=1;c.fog=.012f;}
 else if(scene==1){c.eye={2.f*std::sin((-25.f+48.f*p)*.10f),2.2f+.5f*std::sin(a),-25.f+48.f*p};c.target={c.eye.x+1.3f,c.eye.y+.6f,c.eye.z+9.f};c.sun=unit({-.78f,.34f,.42f});c.sky={.42f,.54f,.62f};c.day=1.15f;c.fog=.018f;}
 else if(scene==2){c.eye={0.8f+1.5f*std::sin(a),4.2f+3.5f*std::sin(a),-29.f+53.f*p};c.target={-1.5f,2.9f,c.eye.z+11.f};c.sun=unit({-1.f,.70f-.67f*p,-.35f});c.sky={.45f-.34f*p,.50f-.39f*p,.66f-.42f*p};c.day=1.06f-.88f*p;c.night=std::clamp((p-.21f)*1.55f,0.f,1.f);c.fog=.008f;}
 else if(scene==3){c.eye={1.5f*std::sin(a*1.7f),2.6f+1.5f*std::sin(a),-34.f+57.f*p};c.target={2.f*std::sin(a*2.f),2.7f,c.eye.z+10.f};c.sun=unit({-.58f,.30f,-.45f});c.sky={.16f,.23f,.34f};c.day=.52f;c.night=.65f;c.snow=1;c.fog=.022f;}
 else {c.eye={30.f*std::cos(a),12.f+8.f*std::sin(a),-26.f-10.f*std::sin(a)};c.target={0,10,0};c.sun=unit({-.52f,.76f,-.35f});c.sky={.10f,.15f,.23f};c.day=1.15f;c.fog=.003f;}
 return c;
}
Frame cinematic_frame(int scene,double p,float aspect,int quality){
 auto c=cinematic_camera(scene,p);Vec f=unit(c.target-c.eye),r=unit(cross(f,{0,1,0})),u=unit(cross(r,f));float v=1.f/std::tan(60.f*pi/360.f),near=.15f,far=180.f,A=far/(far-near),B=-near*far/(far-near);
 Frame b;auto row=[&](int i,Vec x,float w){b.data[4*i]=x.x;b.data[4*i+1]=x.y;b.data[4*i+2]=x.z;b.data[4*i+3]=w;};
 row(0,r*(v/aspect),-dot(r,c.eye)*(v/aspect));row(1,u*v,-dot(u,c.eye)*v);row(2,f*A,B-dot(f,c.eye)*A);row(3,f,-dot(f,c.eye));row(4,c.sun,c.day);row(5,c.sky,c.fog);row(6,c.eye,float(p)*25.f);row(7,{c.snow,c.night,float(quality)},float(scene));return b;
}
// CEBSCN01 chunks use local 32-bit indices, capped at 60k vertices. No 16-bit rollover.
void export_cinematic_world(const World&w,const std::filesystem::path& path){
 std::ofstream f(path,std::ios::binary);if(!f)throw std::runtime_error("Cannot write cinematic geometry");
 f.write("CEBSCN01",8);auto write=[&](const auto& x){f.write(reinterpret_cast<const char*>(&x),sizeof(x));};
 struct Chunk{uint32_t first,end,lo,hi;};std::vector<Chunk> chunks;
 for(auto r:w.draws){auto b=w.indices.begin()+r.first,e=b+r.count;auto mm=std::minmax_element(b,e);uint32_t lo=*mm.first,hi=*mm.second+1;
  if(hi-lo>60000)throw std::runtime_error("Model exceeds cinematic chunk capacity");
  if(!chunks.empty()&&hi-chunks.back().lo<=60000){chunks.back().end=r.first+r.count;chunks.back().hi=hi;}
  else chunks.push_back({r.first,r.first+r.count,lo,hi});
 }
 write(uint32_t(chunks.size()));
 for(auto c:chunks){write(c.hi-c.lo);write(c.end-c.first);
  for(uint32_t i=c.lo;i<c.hi;++i)write(w.vertices[i].p);
  for(uint32_t i=c.lo;i<c.hi;++i)write(w.vertices[i].n);
  for(uint32_t i=c.lo;i<c.hi;++i){auto v=w.vertices[i];write(v.r);write(v.g);write(v.b);write(std::fmod(v.a,2.f)/2.f);}
  for(uint32_t i=c.lo;i<c.hi;++i){write(std::floor(w.vertices[i].a/2.f));write(0.f);}
  for(uint32_t i=c.first;i<c.end;++i)write(w.indices[i]-c.lo);
 }
 if(!f)throw std::runtime_error("Cinematic geometry write failed");
}

// Native-only snow geometry: four independently falling, deterministic layers.
// Godot retains its own GPU particle effect; these never enter its scene export.
void append_native_snow(World& w,int scene,int quality){
 if(scene!=0&&scene!=3)return;
 const int count=quality==0?600:quality==1?1200:2400;
 for(int band=0;band<4;++band){
  uint32_t first=uint32_t(w.indices.size());
  for(int i=0;i<count/4;++i){
   uint32_t seed=h(i+band*1409,scene+733);
   float x=-18.f+float(seed%3601)*.01f,z=-35.f+float((seed>>12)%6501)*.01f;
   float y=cinematic_height(scene,x,z)+2.f+float(h(i,band+139)%1600)*.01f;
   float r=.028f+float((seed>>6)%17)*.002f;
   Vec c{x,y,z};float tag=2.f*(6+band)+.77f;
   // Two vertical crossed triangles (no alpha sorting or camera facing).
   auto v=[&](Vec p,Vec n){return Vertex{c+p,n,.93f,.96f,1.f,tag};};
   uint32_t base=uint32_t(w.vertices.size());
   w.vertices.insert(w.vertices.end(),{v({-r,0,0},{0,0,1}),v({r,0,0},{0,0,1}),v({0,r*1.55f,0},{0,0,1}),v({0,0,-r},{1,0,0}),v({0,0,r},{1,0,0}),v({0,r*1.55f,0},{1,0,0})});
   w.indices.insert(w.indices.end(),{base,base+1,base+2,base+3,base+4,base+5});
  }
  draw(w,first);
 }
}
