// SPDX-License-Identifier: GPL-3.0-or-later
#include "core.hpp"
#ifdef _WIN32
#include "../../src/core.hpp"
#include "../../src/sdl.hpp"
 #ifdef CE_LEGACY32
std::unique_ptr<Renderer> make_dx7(void*,const ::Options&,const World&,int);
std::unique_ptr<Renderer> make_dx8(void*,const ::Options&,const World&,int);
 #endif
namespace ce {
void dx9_tests(const ce::Options& opt,Result& result){
 // Native D3D hardware devices; geometry and camera shared with the Godot suite.
 ::Options old;old.api=opt.api;old.profile=opt.preset=="low"?"low":"standard";old.width=opt.width;old.height=opt.height;old.fullscreen=opt.fullscreen;old.vsync=opt.vsync;
 result.engine=opt.api=="dx7"?"CE Native / D3D7 fixed function":opt.api=="dx8"?"CE Native / D3D8 fixed function":opt.api=="dx9"?"CE Native / SM3":opt.api=="dx10"?"CE Native / SM4 HDR":"CE Native / SM5";const std::string api_name=opt.api=="dx7"?"Direct3D 7 (T&L HAL)":opt.api=="dx8"?"Direct3D 8 (HAL)":opt.api=="dx9"?"Direct3D 9 (HAL / SM3)":opt.api=="dx10"?"Direct3D 10 (hardware / SM4)":"Direct3D 11 (hardware / SM5)";
 std::cout<<"Initializing native "<<opt.api<<" legacy workload"<<std::endl;
 int quality=opt.preset=="low"?0:opt.preset=="medium"?1:2;
 SDL_SetMainReady();if(SDL_Init(SDL_INIT_VIDEO)!=0)throw std::runtime_error(SDL_GetError());
 struct Quit{~Quit(){SDL_Quit();}} quit;
 SDL_Window* raw=SDL_CreateWindow(api_name.c_str(),SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,opt.width,opt.height,SDL_WINDOW_SHOWN|(opt.fullscreen?SDL_WINDOW_FULLSCREEN:0));
 if(!raw)throw std::runtime_error(SDL_GetError());std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(raw,SDL_DestroyWindow);
 int w=0,h=0;SDL_GetWindowSize(raw,&w,&h);if(w!=opt.width||h!=opt.height)throw std::runtime_error("Selected fullscreen resolution is unavailable");
 for(int stage:selected_stages(opt)){
 heartbeat(opt,std::string("Loading ")+cinematic_titles[stage]);
 auto world=make_cinematic_world(opt.assets/"models.cebm",stage,quality);
 append_native_snow(world,stage,quality);
#ifndef CE_LEGACY32
 // Single material/shader and shared vertex/index buffers: combine contiguous
 // ranges to benchmark GPU rendering rather than thousands of redundant calls.
 std::vector<Range> batches;
 for(auto r:world.draws){
  if(!batches.empty()&&batches.back().first+batches.back().count==r.first&&batches.back().count+r.count<=180000)batches.back().count+=r.count;
  else batches.push_back(r);
 }
 world.draws=std::move(batches);
#endif
 #ifdef CE_LEGACY32
 auto renderer=opt.api=="dx7"?make_dx7(raw,old,world,stage):make_dx8(raw,old,world,stage);
#else
 if(opt.api=="dx7"||opt.api=="dx8")throw std::runtime_error("DX7/8 require the packaged 32-bit benchmark executable");
 auto renderer=make_dx(raw,old,world);
#endif
 result.actual_api=api_name;result.adapter=renderer->info.adapter+" / "+renderer->info.driver;
 unsigned vendor=renderer->info.vendor,device=renderer->info.device;if(vendor==0x1414||vendor==0||device==0||(!opt.vsync&&!renderer->info.uncapped))result.diagnostic=true;
 write_results(opt,result);std::cout<<result.actual_api<<" | "<<result.adapter<<" | "<<world.vertices.size()<<" vertices | "<<world.draws.size()<<" draws"<<std::endl;
  SceneResult sr;sr.name=cinematic_titles[stage];sr.draws=renderer->draw_count()?renderer->draw_count():world.draws.size();
  TelemetryMonitor monitor(vendor,device,true);double start_measure=-1;
  const double warmup=opt.smoke?.4:5.,duration=opt.smoke?1.2:25.;
  auto start=Clock::now(),last=start;double elapsed=0,ms=0,avg=0,overlay_at=-1,heartbeat_at=-2;std::string pacing;
  while(elapsed<warmup+duration){
   SDL_Event e;while(SDL_PollEvent(&e))if(e.type==SDL_QUIT)throw std::runtime_error("Benchmark cancelled");
   if(SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_ESCAPE])throw std::runtime_error("Benchmark cancelled");
   int cw,ch;SDL_GetWindowSize(raw,&cw,&ch);if(cw!=w||ch!=h)throw std::runtime_error("Window resized, test invalidated");
   bool measured=elapsed>=warmup;if(measured&&start_measure<0)start_measure=monitor.time();
   double progress=measured?std::clamp((elapsed-warmup)/duration,0.,1.):0.;
   if(elapsed-heartbeat_at>=1.){heartbeat(opt,sr.name+(measured?" / measuring":" / warming up"));heartbeat_at=elapsed;}
   if(elapsed-overlay_at>=.25){auto t=monitor.current();auto av=monitor.averages(start_measure);std::ostringstream o;o<<result.actual_api<<" | "<<sr.name<<" | "<<opt.preset<<(measured?" | TEST ":" | WARMUP ")<<int(progress*100)<<"%\n";
    o<<"FPS "<<metric(avg>0?1000/avg:-1)<<"    "<<metric(ms)<<" ms    "<<pacing<<"\n";
    o<<"CPU "<<metric(t.cpu)<<"%   GPU "<<metric(t.gpu)<<"%   Process CPU "<<metric(t.process_cpu)<<"%\n";
    o<<"RAM "<<metric(t.ram,0)<<" / "<<metric(t.ram_total,0)<<" MiB   VRAM "<<metric(t.vram,0)<<" / "<<metric(t.vram_total,0)<<" MiB\nAVG CPU "<<metric(av.cpu)<<"%  GPU "<<metric(av.gpu)<<"% ("<<monitor.source()<<")";renderer->set_overlay(o.str());if(opt.api=="dx11"){SDL_SetWindowTitle(raw,(result.actual_api+" | "+sr.name+" | "+metric(avg>0?1000/avg:-1)+" FPS").c_str());}overlay_at=elapsed;}
   auto frame=cinematic_frame(stage,measured?progress:std::clamp(elapsed/warmup,0.,1.),float(w)/h,quality);frame.data[30]=opt.preset=="low"?0.f:opt.preset=="medium"?1.f:2.f;renderer->render(frame);
   auto now=Clock::now();ms=std::chrono::duration<double,std::milli>(now-last).count();last=now;elapsed=std::chrono::duration<double>(now-start).count();avg=avg?avg*.9+.1*ms:ms;
   pacing+=ms>33.3?'#':ms>16.7?'o':ms>8.3?'+':'.';if(pacing.size()>24)pacing.erase(pacing.begin());if(measured)sr.frames.push_back(ms);
  }
  renderer->finish();monitor.finish();sr.telemetry_source=monitor.source();sr.telemetry=monitor.since(start_measure);if(sr.frames.empty())throw std::runtime_error("No legacy API measured frames");result.scenes.push_back(std::move(sr));write_results(opt,result);
 }
}
}
#else
namespace ce {void dx9_tests(const Options&,Result&){throw std::runtime_error("Native Direct3D is available in the Windows build only");}}
#endif
