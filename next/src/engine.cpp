// SPDX-License-Identifier: GPL-3.0-or-later
#include "core.hpp"
#include <bgfx/bgfx.h>
#include "engine/assets.h"
#include "engine/create_geometry.h"
#include "engine/forward_pipeline.h"
#include "engine/model_builder.h"
#include "engine/scene.h"
#include "engine/scene_forward_pipeline.h"
#include "platform/input_system.h"
#include "platform/window_system.h"
#include <random>
#include <memory>
namespace ce {
namespace {
constexpr float pi=3.14159265358979323846f;
using V=hg::Vec3;
using M=hg::Material;
using R=hg::ModelRef;
bgfx::RendererType::Enum renderer_type(const std::string& api){
 if(api=="dx11")return bgfx::RendererType::Direct3D11;
 if(api=="dx12")return bgfx::RendererType::Direct3D12;
 if(api=="gl")return bgfx::RendererType::OpenGL;
 if(api=="vulkan")return bgfx::RendererType::Vulkan;
 throw std::runtime_error("Unsupported renderer");
}
float terrain(float x,float z){
 float ridge=8.f*std::exp(-std::pow((std::abs(x)-39.f)/15.f,2.f));
 return ridge+1.3f*std::sin(x*.19f)*std::cos(z*.12f)+.5f*std::sin((x+z)*.39f)+.23f*std::cos(x*.79f-z*.61f);
}
V normal(float x,float z){float a=(terrain(x-.1f,z)-terrain(x+.1f,z))/.2f,b=(terrain(x,z-.1f)-terrain(x,z+.1f))/.2f;float m=std::sqrt(a*a+1+b*b);return {a/m,1/m,b/m};}
hg::Mat4 trs(V p,V size,V rotation={0,0,0}){return hg::TransformationMat4(p,rotation,size);}
struct World {
 hg::Scene scene;
 hg::Node camera;
 std::vector<hg::Node> animated;
 std::vector<V> animation_origin;
 std::string name;
};
struct SceneFactory{
 hg::PipelineResources& res;Preset p;bgfx::VertexLayout layout;hg::PipelineProgramRef program;
 R cube,cylinder,sphere,cone;
 M stone,rock,grass,snow,bark,pineA,pineB,metal,panel,glass,amber,teal,ground;
 unsigned surface_id=0;
 std::mt19937 rng{0xC1705u};
 float random(float a,float b){return a+(b-a)*(float(rng()>>8)/16777216.f);}
 static uint32_t hash(unsigned x,unsigned y,unsigned seed){uint32_t z=x*0x9e3779b9u^y*0x85ebca6bu^seed*0xc2b2ae35u;z^=z>>16;z*=0x7feb352du;z^=z>>15;z*=0x846ca68bu;return z^(z>>16);}
 static float noise(float u,float v,unsigned cells,unsigned seed){
  float x=u*cells,y=v*cells;unsigned ix=unsigned(x),iy=unsigned(y);float a=x-ix,b=y-iy;a=a*a*(3-2*a);b=b*b*(3-2*b);
  auto n=[&](unsigned xx,unsigned yy){return float(hash(xx%cells,yy%cells,seed)>>8)/16777216.f;};
  return (n(ix,iy)*(1-a)+n(ix+1,iy)*a)*(1-b)+(n(ix,iy+1)*(1-a)+n(ix+1,iy+1)*a)*b;
 }
 hg::TextureRef surface(float r,float g,float b,unsigned kind){
  constexpr unsigned size=256;std::vector<uint8_t> level(size*size*4),mips;unsigned seed=kind+17;
  for(unsigned y=0;y<size;y++)for(unsigned x=0;x<size;x++){
   float u=x/float(size),v=y/float(size);
   float f=.63f+.40f*noise(u,v,4,seed)+.23f*noise(u,v,16,seed+1)+.16f*noise(u,v,64,seed+2)+.09f*noise(u,v,128,seed+3);
   if(kind==0||kind==1)f*=.82f+.20f*std::abs(std::sin((u+v)*pi*10+noise(u,v,8,seed)*4));
   if(kind==4)f*=.72f+.35f*std::abs(std::sin(u*pi*36+noise(u,v,8,seed)*3));
   if(kind==8||kind==9||kind==12){float edge=std::fmod(u*4,1.f);if(edge<.023f||std::fmod(v*4,1.f)<.023f)f*=.55f;}
   auto c=[&](float value){return uint8_t(std::clamp(value*f,0.f,1.f)*255.f+.5f);};size_t k=(y*size+x)*4;
   level[k]=c(r);level[k+1]=c(g);level[k+2]=c(b);level[k+3]=255;
  }
  for(unsigned n=size;;n/=2){mips.insert(mips.end(),level.begin(),level.end());if(n==1)break;std::vector<uint8_t> next(n*n);for(unsigned y=0;y<n/2;y++)for(unsigned x=0;x<n/2;x++)for(unsigned c=0;c<4;c++){
   next[(y*(n/2)+x)*4+c]=uint8_t((unsigned(level[((2*y)*n+2*x)*4+c])+level[((2*y)*n+2*x+1)*4+c]+level[((2*y+1)*n+2*x)*4+c]+level[((2*y+1)*n+2*x+1)*4+c]+2)/4);
  }level=std::move(next);}
  auto h=bgfx::createTexture2D(size,size,true,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_NONE|BGFX_SAMPLER_MIN_ANISOTROPIC,bgfx::copy(mips.data(),uint32_t(mips.size())));
  if(!bgfx::isValid(h))throw std::runtime_error("Surface texture creation failed");
  return res.textures.Add(("surface-"+std::to_string(kind)).c_str(),hg::MakeTexture(h));
 }
 M material(float r,float g,float b,float rough,float metallic=0,float emission=0){
  M m=hg::CreateMaterial(program,"uDiffuseColor",hg::Vec4(r,g,b,1),"uSpecularColor",hg::Vec4(.12f+metallic*.48f,.12f+metallic*.48f,.12f+metallic*.48f,1.f+rough*6.f));
  // Every material must set emission; the old build leaked emissive values between draws.
  hg::SetMaterialValue(m,"uSelfColor",hg::Vec4(r*emission,g*emission,b*emission,1));
  unsigned kind=surface_id++;if(emission==0){hg::SetMaterialTexture(m,"uDiffuseMap",surface(r,g,b,kind),0);}
  hg::UpdateMaterialPipelineProgramVariant(m,res);
  hg::SetMaterialFaceCulling(m,hg::FC_Disabled);return m;
 }
 SceneFactory(hg::PipelineResources& rr,Preset pp):res(rr),p(pp){
  layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float).add(bgfx::Attrib::Normal,4,bgfx::AttribType::Uint8,true).add(bgfx::Attrib::TexCoord0,2,bgfx::AttribType::Float).end();
  program=hg::LoadPipelineProgramRefFromAssets("core/shader/default.hps",res,hg::GetForwardPipelineInfo());
  if(!res.programs.IsValidRef(program))throw std::runtime_error("Forward lighting shader assets failed to load");
  cube=res.models.Add("cube",hg::CreateCubeModel(layout,1,1,1));
  cylinder=res.models.Add("cylinder",hg::CreateCylinderModel(layout,.5f,1,p.detail*2));
  sphere=res.models.Add("sphere",hg::CreateSphereModel(layout,.5f,p.detail,p.detail*2));
  cone=res.models.Add("cone",hg::CreateConeModel(layout,.5f,1,p.detail*2));
  stone=material(.33f,.35f,.32f,.87f);rock=material(.19f,.22f,.24f,.93f);grass=material(.15f,.22f,.12f,.96f);snow=material(.71f,.81f,.86f,.68f);
  bark=material(.17f,.105f,.065f,.96f);pineA=material(.045f,.19f,.115f,.91f);pineB=material(.09f,.25f,.17f,.89f);
  metal=material(.34f,.39f,.43f,.35f,.68f);panel=material(.12f,.17f,.23f,.52f,.32f);glass=material(.055f,.23f,.27f,.16f,.45f);
  amber=material(.72f,.32f,.05f,.42f,.05f,.65f);teal=material(.07f,.54f,.64f,.32f,.1f,.65f);ground=material(.20f,.24f,.28f,.72f,.1f);
 }
 hg::Node add(World& w,R r,const M& m,V pos,V scale,V rot={0,0,0}){return hg::CreateObject(w.scene,trs(pos,scale,rot),r,{m});}
 void camera(World& w,V pos,V target){
  w.camera=hg::CreateCamera(w.scene,hg::Mat4LookAt(pos,target),.15f,220.f,hg::Deg(68.f));w.scene.SetCurrentCamera(w.camera);
 }
 void environment(World& w,hg::Color clear,hg::Color ambient,hg::Color sun,V angles){
  w.scene.canvas.color=clear;w.scene.environment.ambient=ambient;w.scene.environment.fog_color=clear;w.scene.environment.fog_near=65;w.scene.environment.fog_far=180;
  hg::CreateLinearLight(w.scene,hg::TransformationMat4(V{0,30,0},angles),sun,1.2f,sun,.40f,0,hg::LST_Map,.0007f);
 }
 R terrain_mesh(){
  hg::ModelBuilder b;int n=p.terrain;float step=132.f/float(n);
  for(int mat=0;mat<3;++mat){
   for(int z=0;z<n;++z)for(int x=0;x<n;++x){
    float a=-66+x*step,d=-66+z*step;float ht=terrain(a+.5f*step,d+.5f*step);
    int kind=ht>7.5f?2:ht>4.6f?1:0;if(kind!=mat)continue;
    auto vertex=[&](float px,float pz){return b.AddVertex(hg::MakeVertex({px,terrain(px,pz),pz},normal(px,pz),{px*.07f,pz*.07f}));};
    auto i0=vertex(a,d),i1=vertex(a,d+step),i2=vertex(a+step,d+step),i3=vertex(a+step,d);b.AddTriangle(i0,i1,i2);b.AddTriangle(i0,i2,i3);
   }b.EndList(uint16_t(mat));
  }
  return res.models.Add("alpine-terrain",b.MakeModel(layout,hg::MOL_Minimal));
 }
 R tree_mesh(int style){
  // Original, tiered conifer branch geometry. 2 material groups with irregular radii and silhouettes.
  hg::ModelBuilder b;int sides=p.detail+style*2;
  for(int material=0;material<2;++material){
   for(int layer=0;layer<8;++layer){if((layer&1)!=material)continue;float y=.85f+layer*.51f, radius=1.45f*(1-layer*.095f),height=1.65f-layer*.10f;
    auto tip=b.AddVertex(hg::MakeVertex({0,y+height,0},{0,1,0},{.5f,1}));
    std::vector<hg::VtxIdxType> rim;
    for(int j=0;j<sides;++j){float ang=2*pi*j/sides,rr=radius*(.82f+.18f*std::sin(ang*5+layer*1.3f+style));float yy=y+.11f*std::cos(ang*7+layer);
      rim.push_back(b.AddVertex(hg::MakeVertex({std::cos(ang)*rr,yy,std::sin(ang)*rr},{std::cos(ang)*.72f,.69f,std::sin(ang)*.72f},{float(j)/sides,0})));
    }for(int j=0;j<sides;++j)b.AddTriangle(rim[j],rim[(j+1)%sides],tip);
   }b.EndList(uint16_t(material));
  }return res.models.Add(("tree-"+std::to_string(style)).c_str(),b.MakeModel(layout,hg::MOL_Minimal));
 }
 std::unique_ptr<World> alpine(){
  auto w=std::make_unique<World>();w->name="Pine Basin";
  environment(*w,{.32f,.45f,.58f,1},{.20f,.25f,.31f,1},{1,.82f,.59f,1},{.82f,-.75f,0});
  auto t=terrain_mesh();hg::CreateObject(w->scene,hg::Mat4::Identity,t,{grass,rock,snow});
  R trees[3]={tree_mesh(0),tree_mesh(1),tree_mesh(2)};
  rng.seed(0xA1711u);
  for(int i=0;i<p.trees;++i){float x=random(-59,59),z=random(-59,59);
   if(std::abs(x)<14&&std::abs(z)<23) x+=x<0?-20.f:20.f;
   float s=random(.7f,1.8f),y=terrain(x,z),rot=random(0,2*pi);
   hg::CreateObject(w->scene,trs({x,y,z},{s,s,s},{0,rot,0}),trees[i%3],{pineA,pineB});
   add(*w,cylinder,bark,{x,y+1.25f*s,z},{.26f*s,2.5f*s,.26f*s});
  }
  // Mossy stone causeway, broken masonry and scattered slender ground vegetation.
  for(int i=0;i<36;++i){float z=-31.f+i*.98f,x=1.8f*std::sin(z*.16f);float h=terrain(x,z);add(*w,cube,stone,{x,h+.08f,z},{2.7f,.15f,.83f},{0,.07f*std::sin(float(i)),0});
   if(i%5==0){float xx=x+(i%2?-2.5f:2.5f);add(*w,cube,rock,{xx,terrain(xx,z)+.45f,z},{.6f,.9f,.7f},{.07f,.17f*float(i),0});}}
  for(int i=0;i<p.objects*2;++i){float x=random(-30,30),z=random(-48,32);if(std::abs(x)<3.5f||std::abs(z-4)<10&&std::abs(x)<12)continue;float h=terrain(x,z),rh=random(.25f,.65f);add(*w,cone,pineB,{x,h+rh*.5f,z},{.26f,rh,.26f},{.22f,random(0,6),.15f});}
  // An original ruined observatory, terraced blocks, pillars, rings and illuminated beacons.
  for(int i=0;i<3;++i)add(*w,cube,stone,{0,terrain(0,0)+.8f*i,4},{19.f-i*3.f,.65f,15.f-i*2.f});
  for(int i=0;i<12;++i){float a=2*pi*i/12,x=6.6f*std::cos(a),z=4+5.4f*std::sin(a);
   add(*w,cylinder,stone,{x,3.6f,z},{.88f,5.8f,.88f});
   add(*w,cube,rock,{x,6.6f,z},{1.45f,.45f,1.45f});
   add(*w,cube,stone,{x,6.95f,z},{3.6f,.45f,1.5f},{0,-a+pi*.5f,0});
  }
  add(*w,sphere,metal,{0,3.7f,4},{4,4,4});add(*w,cylinder,metal,{0,1.6f,4},{5,.7f,5});
  for(int i=0;i<p.objects;++i){float x=random(-50,50),z=random(-50,50),size=random(.35f,1.5f);if(std::abs(x)<10&&std::abs(z)<18)continue;
   add(*w,sphere,rock,{x,terrain(x,z)+size*.12f,z},{size*1.6f,size*.72f,size},{random(0,1),random(0,6),0});}
  for(int i=0;i<4;++i){float a=i*pi/2,x=5*std::cos(a),z=4+5*std::sin(a);add(*w,cylinder,rock,{x,2.2f,z},{.18f,3.5f,.18f});add(*w,sphere,amber,{x,4,z},{.65f,.65f,.65f});}
  camera(*w,{24,12,-32},{0,3,4});return w;
 }
 std::unique_ptr<World> orbital(){
  auto w=std::make_unique<World>();w->name="Helios Array";
  environment(*w,{.07f,.095f,.15f,1},{.18f,.22f,.3f,1},{.68f,.83f,1,1},{.62f,.6f,0});w->scene.environment.fog_near=85;w->scene.environment.fog_far=200;
  add(*w,cube,ground,{0,-.6f,0},{115,1,115});
  // Central antenna ring, segmented habitat modules, towers, trusses and solar collectors.
  add(*w,cylinder,metal,{0,1.3f,0},{24,2.5f,24});
  add(*w,cylinder,panel,{0,4.5f,0},{15,4,15});
  add(*w,sphere,metal,{0,6,0},{18,8,18});
  for(int j=0;j<48;++j){float a=j*2*pi/48,x=12.8f*std::cos(a),z=12.8f*std::sin(a);
   add(*w,cube,j%4==0?teal:panel,{x,2.6f,z},{1.4f,.46f,1.15f},{0,-a,0});}
  for(int j=0;j<6;++j){
   float a=j*pi/3,x=27*std::cos(a),z=27*std::sin(a);
   add(*w,cylinder,metal,{x,4,z},{2.6f,8,2.6f});
   add(*w,cube,panel,{x,8.2f,z},{10,.65f,5.6f},{0,a,0});
   add(*w,cube,glass,{x,8.6f,z},{9.6f,.15f,5.2f},{0,a,0});
   for(int k=0;k<7;++k){float off=k-3.f;add(*w,cube,metal,{x+off*1.3f*std::cos(a),8.75f,z-off*1.3f*std::sin(a)},{.08f,.14f,5.5f},{0,a,0});}
   add(*w,cylinder,metal,{x,11.5f,z},{1.4f,6,1.4f});
   auto orb=add(*w,sphere,amber,{x,14.8f,z},{1.15f,1.15f,1.15f});w->animated.push_back(orb);w->animation_origin.push_back({x,14.8f,z});
   hg::CreatePointLight(w->scene,hg::TranslationMat4(V{x,7,z}),16.f,{.04f,.4f,1,1},3.f,{.2f,.4f,1,1},.6f);
  }
  rng.seed(0x501A2u);
  for(int j=0;j<p.objects;++j){float x=random(-52,52),z=random(-52,52);if(x*x+z*z<230)continue;float h=random(.65f,4.f);
   add(*w,cube,panel,{x,h*.5f,z},{random(1,3),h,random(1,4)});add(*w,cube,metal,{x,h,z},{2,.12f,1.8f});add(*w,cube,j%3==0?amber:teal,{x,h*.75f,z-1.f},{.5f,.16f,.12f});
  }
  for(int i=-48;i<=48;i+=8){add(*w,cube,metal,{float(i),.025f,0},{.075f,.06f,105});add(*w,cube,metal,{0,.025f,float(i)},{105,.06f,.075f});}
  camera(*w,{42,20,-47},{0,5,0});return w;
 }
};
void set_camera_pose(World& w,V pos,V target){
 // Set persistent position and rotation rather than the per-frame world-matrix override.
 auto matrix=hg::Mat4LookAt(pos,target);V translation,rotation,scale;hg::Decompose(matrix,&translation,&rotation,&scale);
 auto transform=w.camera.GetTransform();transform.SetPos(translation);transform.SetRot(rotation);
}
void animate(World& w,int stage,double t){
 const float a=float(t)*2*pi;
 if(stage==0){V p{29*std::cos(a*.63f),7.8f+2.8f*std::sin(a),-37.f+27.f*float(t)};set_camera_pose(w,p,{0,3.1f,4});}
 else {V p{47*std::cos(a),15+8*std::sin(a*.5f),47*std::sin(a)};set_camera_pose(w,p,{0,4.5f,0});}
 for(size_t i=0;i<w.animated.size();i++){auto p=w.animation_origin[i];p.y+=.8f*std::sin(a*2+float(i));w.animated[i].GetTransform().SetPos(p);}
}
std::string adapter_label(){const auto* caps=bgfx::getCaps();std::ostringstream s;s<<"PCI vendor 0x"<<std::hex<<caps->vendorId<<" / device 0x"<<caps->deviceId;return s.str();}
}
int camera_regression(){
 std::cout<<"Camera regression: creating scene"<<std::endl;
 auto owned=std::make_unique<World>();World& w=*owned;
 std::cout<<"Camera regression: creating camera"<<std::endl;
 w.camera=hg::CreateCamera(w.scene,hg::Mat4LookAt({24,12,-32},{0,3,4}),.15f,220.f,hg::Deg(68.f));
 w.scene.SetCurrentCamera(w.camera);
 std::cout<<"Camera regression: initial scene update"<<std::endl;
 w.scene.Update(hg::time_from_sec_d(0.));
 for(int stage=0;stage<2;++stage){std::cout<<"Camera regression stage "<<stage<<std::endl;animate(w,stage,.12);w.scene.Update(hg::time_from_sec_d(.016));auto a=hg::GetT(w.camera.GetWorld());
 animate(w,stage,.68);w.scene.Update(hg::time_from_sec_d(.016));auto b=hg::GetT(w.camera.GetWorld());
 double dist=std::hypot(std::hypot(a.x-b.x,a.y-b.y),a.z-b.z);if(!std::isfinite(dist)||dist<2.)return 1;}
 std::cout<<"PASS: both animated cameras move after scene update"<<std::endl;return 0;
}
void gpu_tests(const Options& opt,Result& result){
 const auto type=renderer_type(opt.api);const auto ap=opt.assets/opt.api;
 bgfx::RendererType::Enum available[bgfx::RendererType::Count];uint8_t n=bgfx::getSupportedRenderers(uint8_t(bgfx::RendererType::Count),available);
 std::cout<<"Requested backend: "<<opt.api<<" | compiled backends:";bool supported=false;for(unsigned i=0;i<n;i++){std::cout<<" "<<bgfx::getRendererName(available[i]);if(available[i]==type)supported=true;}std::cout<<std::endl;
 if(!supported)throw std::runtime_error("The SDK does not advertise this native renderer: "+opt.api);
 if(!std::filesystem::exists(ap/"core/shader/default.hps"))throw std::runtime_error("Missing compiled engine assets for "+opt.api);
 hg::InputInit();hg::WindowSystemInit();
 std::cout<<"Creating "<<(opt.fullscreen?"fullscreen":"windowed")<<" surface "<<opt.width<<"x"<<opt.height<<std::endl;
 auto *win=hg::NewWindow("City Evolution Benchmark 0.4",opt.width,opt.height,32,opt.fullscreen?hg::WV_Fullscreen:hg::WV_Windowed);
 if(!win){hg::WindowSystemShutdown();throw std::runtime_error("Window creation failed");}
 int initial_w=0,initial_h=0;if(!hg::GetWindowClientSize(win,initial_w,initial_h)||initial_w!=opt.width||initial_h!=opt.height){hg::DestroyWindow(win);hg::WindowSystemShutdown();throw std::runtime_error("Selected display mode is not supported at the exact resolution");}
 std::cout<<"Initializing "<<opt.api<<" native renderer..."<<std::endl;
 if(!hg::RenderInit(win,type)){hg::DestroyWindow(win);hg::WindowSystemShutdown();throw std::runtime_error("Native renderer initialization failed: "+opt.api);}
 bgfx::reset(opt.width,opt.height,(opt.vsync?BGFX_RESET_VSYNC:BGFX_RESET_NONE)|BGFX_RESET_MAXANISOTROPY);bgfx::setDebug(BGFX_DEBUG_TEXT);
 struct Shutdown{hg::Window* win;~Shutdown(){hg::RenderShutdown();hg::DestroyWindow(win);hg::WindowSystemShutdown();}} cleanup{win};
 if(bgfx::getRendererType()!=type)throw std::runtime_error(std::string("Renderer fallback refused: actual ")+bgfx::getRendererName(bgfx::getRendererType()));
 result.actual_api=bgfx::getRendererName(bgfx::getRendererType());result.adapter=adapter_label();
 const auto* caps=bgfx::getCaps();if(caps->vendorId==0x1414||caps->vendorId==0x10005||caps->vendorId==0||caps->deviceId==0)result.diagnostic=true;
 std::cout<<"Actual API: "<<result.actual_api<<" | "<<result.adapter<<std::endl;
 write_results(opt,result);heartbeat(opt,"Native clear / presentation preflight");
 std::cout<<"Preflight: submitting clear-only frames before scene/shader setup"<<std::endl;
 for(int i=0;i<4;++i){bgfx::setViewRect(0,0,0,uint16_t(opt.width),uint16_t(opt.height));bgfx::setViewClear(0,BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH,0x243648ff,1.f,0);bgfx::touch(0);bgfx::frame();hg::UpdateWindow(win);}
 std::cout<<"Preflight: clear-only frames returned"<<std::endl;
 heartbeat(opt,"Loading scene and materials");
 if(!hg::AddAssetsFolder(ap.string().c_str()))throw std::runtime_error("Could not mount shader assets");
 const auto preset=get_preset(opt.preset);
 std::cout<<"Loading scene and initializing materials..."<<std::endl;
 hg::PipelineResources resources;
 auto pipeline=hg::CreateForwardPipeline(preset.shadow);
 struct PipelineCleanup{hg::ForwardPipeline& p;~PipelineCleanup(){hg::DestroyForwardPipeline(p);}} pipe_cleanup{pipeline};
 SceneFactory factory(resources,preset);
 auto w0=factory.alpine(),w1=factory.orbital();
 int w,h;if(!hg::GetWindowClientSize(win,w,h)||w!=opt.width||h!=opt.height)throw std::runtime_error("Incorrect drawable size");
 const double warmup=opt.smoke?0.6:5.,duration=opt.smoke?.7:25.;
 for(int stage=0;stage<2;++stage){
  World& world=stage?*w1:*w0;SceneResult sr;sr.name=world.name;
  TelemetryMonitor monitor(caps->vendorId,caps->deviceId,true);double measure_at=-1;std::cout<<"Running "<<world.name<<std::endl;
  auto start=Clock::now(),last=start;double elapsed=0,avg_ms=0,last_ms=0;std::vector<double> history;V first_camera;bool checked_camera=false,have_first_camera=false;double heartbeat_at=-2;unsigned frame_index=0;
  while(elapsed<warmup+duration){
   if(!hg::IsWindowOpen(win)||hg::ReadKeyboard().key[hg::K_Escape])throw std::runtime_error("Benchmark cancelled");
   int aw,ah;if(!hg::GetWindowClientSize(win,aw,ah)||aw!=w||ah!=h)throw std::runtime_error("Window resized; run invalidated");
   const bool measure=elapsed>=warmup;if(measure&&measure_at<0)measure_at=monitor.time();double pct=measure?std::min(1.,(elapsed-warmup)/duration):0.;
   animate(world,stage,pct);world.scene.Update(hg::time_from_sec_d(std::min(.1,last_ms/1000.)));
   if(measure){auto pos=hg::GetT(world.camera.GetWorld());if(!have_first_camera){first_camera=pos;have_first_camera=true;}else if(!checked_camera&&pct>.20){auto d=pos-first_camera;if(d.x*d.x+d.y*d.y+d.z*d.z<.25f)throw std::runtime_error("Camera did not move; benchmark invalidated");checked_camera=true;}}
   if(elapsed-heartbeat_at>=1.){heartbeat(opt,world.name+(measure?" / measuring":" / warming up"));heartbeat_at=elapsed;}
   if(frame_index==0)std::cout<<"First scene frame: entering SubmitSceneToPipeline"<<std::endl;
   bgfx::ViewId view=0;hg::SceneForwardPipelinePassViewId views{};
   hg::SubmitSceneToPipeline(view,world.scene,hg::Rect<int>(0,0,w,h),true,pipeline,resources,views);
   if(frame_index==0)std::cout<<"First scene frame: submission returned"<<std::endl;
   bgfx::dbgTextClear();
   bgfx::dbgTextPrintf(2,1,0x0f,"CE BENCHMARK 0.4 | %s | %s | %s",result.actual_api.c_str(),world.name.c_str(),opt.preset.c_str());
   bgfx::dbgTextPrintf(2,2,0x0b,"FPS %.1f  FRAME %.2f ms  %s %3.0f%%",avg_ms>0?1000/avg_ms:0,last_ms,measure?"TEST":"WARMUP",pct*100);
   std::string bars;for(double x:history)bars+=x>33.33?'#':x>16.67?'o':x>8.33?'+':'.';
   bgfx::dbgTextPrintf(2,3,0x0e,"FRAME PACING %s",bars.c_str());
   auto tele=monitor.current();
   bgfx::dbgTextPrintf(2,4,0x0f,"CPU %s%%   GPU %s%%   PROCESS CPU %s%%",metric(tele.cpu).c_str(),metric(tele.gpu).c_str(),metric(tele.process_cpu).c_str());
   auto av=monitor.averages(measure_at);
   bgfx::dbgTextPrintf(2,6,0x0f,"AVG CPU %s%%  GPU %s%%  (%s)",metric(av.cpu).c_str(),metric(av.gpu).c_str(),monitor.source().c_str());
   bgfx::dbgTextPrintf(2,5,0x0f,"RAM %s / %s MiB   VRAM %s / %s MiB",metric(tele.ram,0).c_str(),metric(tele.ram_total,0).c_str(),metric(tele.vram,0).c_str(),metric(tele.vram_total,0).c_str());
   // Only diagnostic runs request a readback; scored runs never capture screenshots.
   if(opt.smoke&&frame_index==2){auto snap=opt.output;snap.replace_extension();auto name=snap.string()+"-scene"+std::to_string(stage+1);bgfx::requestScreenShot(BGFX_INVALID_HANDLE,name.c_str());}
   if(frame_index==0)std::cout<<"First scene frame: entering bgfx::frame"<<std::endl;
   bgfx::frame();hg::UpdateWindow(win);
   if(frame_index==0)std::cout<<"First scene frame: bgfx::frame returned"<<std::endl;
   ++frame_index;
   auto now=Clock::now();last_ms=std::chrono::duration<double,std::milli>(now-last).count();last=now;elapsed=std::chrono::duration<double>(now-start).count();avg_ms=avg_ms?avg_ms*.9+last_ms*.1:last_ms;
   if(history.size()==48)history.erase(history.begin());history.push_back(last_ms);
   if(measure){sr.frames.push_back(last_ms);const auto* s=bgfx::getStats();if(s){sr.draws=std::max(sr.draws,uint64_t(s->numDraw));if(s->gpuTimerFreq>0&&s->gpuTimeEnd>s->gpuTimeBegin){double gm=1000.0*(s->gpuTimeEnd-s->gpuTimeBegin)/s->gpuTimerFreq;if(std::isfinite(gm)&&gm>0)sr.gpu.push_back(gm);}}}
  }
  monitor.finish();sr.telemetry_source=monitor.source();sr.telemetry=monitor.since(measure_at);
  if(sr.frames.empty())throw std::runtime_error("No measured frames");if(!checked_camera&&!opt.smoke)throw std::runtime_error("Camera movement could not be verified");
  auto ss=stats(sr.frames);std::cout<<sr.name<<": "<<ss.fps<<" FPS, 1% low "<<ss.low1<<" FPS\n";
  result.scenes.push_back(std::move(sr));write_results(opt,result);
 }
}
}
