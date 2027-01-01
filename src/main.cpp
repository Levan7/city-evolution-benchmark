// SPDX-License-Identifier: GPL-2.0-or-later
#include "core.hpp"
#include "sdl.hpp"
#include <chrono>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <cstdlib>
#include <utility>
using clock_type=std::chrono::steady_clock;
static std::string json(const std::string& s){std::ostringstream o;o<<'"';for(unsigned char c:s){if(c=='"'||c=='\\')o<<'\\'<<c;else if(c<32)o<<"\\u"<<std::hex<<std::setw(4)<<std::setfill('0')<<int(c)<<std::dec;else o<<c;}o<<'"';return o.str();}
static constexpr const char* help=R"(City Evolution Benchmark 0.1.0
  --api gl|vulkan|dx9|dx10|dx11|dx12
  --profile low|standard
  --resolution 1280x720|1920x1080|2560x1440|3840x2160 (or WxH)
  --seconds N      measured seconds per scene (default 20)
  --warmup N       unmeasured seconds per scene (default 5)
  --label TEXT     environment label (e.g. Wine DXVK, native Windows)
  --output PATH    JSON results file (default results.json)
  --assets PATH    assets folder (default beside executable or cwd)
  --smoke          three short non-scoring render checks
  --list-apis      compiled APIs, not hardware availability
  --validate-shaders  Windows HLSL shader compile test without GPU
  --capture-dir DIR (OpenGL smoke only, three PPM previews)
  --inspect        load geometry and report workload without GPU
  --help
ESC closes the benchmark. No renderer fallback; no API emulation.
)";
static std::string apis(){
 std::string s="gl";
#ifdef CE_VULKAN
 s+=" vulkan";
#endif
#ifdef _WIN32
 s+=" dx9 dx10 dx11 dx12";
#endif
 return s;
}
static void file_stats(std::ostream& o,const Stats& s){
 o<<"{\"frames\":"<<s.frames<<",\"seconds\":"<<s.seconds<<",\"mean_fps\":"<<s.mean_fps<<",\"p50_ms\":"<<s.p50_ms<<",\"p95_ms\":"<<s.p95_ms<<",\"p99_ms\":"<<s.p99_ms<<",\"slowest_1pct_mean_fps\":"<<s.low1_fps<<"}";
}
static double number(const std::string& s){size_t n;double v=std::stod(s,&n);if(n!=s.size()||!std::isfinite(v))throw std::runtime_error("Invalid number: "+s);return v;}
int main(int argc,char** argv){
 try{
 Options opt;bool inspect=false;std::string label;std::filesystem::path captures;bool explicit_assets=false;
 for(int i=1;i<argc;i++){
  std::string a=argv[i];auto arg=[&](){if(++i>=argc)throw std::runtime_error("Missing value for "+a);return std::string(argv[i]);};
  if(a=="--help"){std::cout<<help;return 0;}if(a=="--list-apis"){std::cout<<apis()<<"\n";return 0;}
  if(a=="--validate-shaders"){
#ifdef _WIN32
    validate_dx_shaders();std::cout<<"PASS: D3D9 SM3, D3D10 SM4, D3D11/D3D12 SM5 shader compilation\n";return 0;
#else
    throw std::runtime_error("Direct3D shader validation requires Windows.");
#endif
  }
  if(a=="--inspect")inspect=true;else if(a=="--smoke")opt.smoke=true;else if(a=="--api")opt.api=arg();else if(a=="--profile")opt.profile=arg();else if(a=="--assets"){explicit_assets=true;opt.assets=arg();}
  else if(a=="--label")label=arg();else if(a=="--capture-dir")captures=arg();else if(a=="--output")opt.output=arg();else if(a=="--seconds")opt.seconds=number(arg());else if(a=="--warmup")opt.warmup=number(arg());
  else if(a=="--resolution"){std::string s=arg();size_t x=s.find('x');if(x==std::string::npos)throw std::runtime_error("Use WxH");double w=number(s.substr(0,x)),h=number(s.substr(x+1));if(w<320||w>7680||h<240||h>4320||std::floor(w)!=w||std::floor(h)!=h)throw std::runtime_error("Invalid resolution");opt.width=int(w);opt.height=int(h);}
  else throw std::runtime_error("Unknown option: "+a);
 }
 if(opt.profile!="standard"&&opt.profile!="low")throw std::runtime_error("Invalid profile");
 if(opt.seconds<1||opt.seconds>600||opt.warmup<0||opt.warmup>60)throw std::runtime_error("Invalid timing");
 if(!captures.empty()&&(!opt.smoke||opt.api!="gl"))throw std::runtime_error("Capture requires --api gl --smoke");
 if(opt.smoke){opt.warmup=0;opt.seconds=.5;}
 if(!explicit_assets){auto beside=std::filesystem::absolute(argv[0]).parent_path()/"assets";if(std::filesystem::exists(beside/"models.cebm"))opt.assets=beside;}
 if(!inspect&&(" "+apis()+" ").find(" "+opt.api+" ")==std::string::npos)throw std::runtime_error("API not compiled on this platform: "+opt.api+"; available: "+apis());
 World world=make_world(opt.assets/"models.cebm",opt.profile=="low");
 std::cout<<"City Evolution Benchmark "<<version<<" | "<<opt.profile<<" | "<<world.vertices.size()<<" vertices | "<<world.indices.size()/3<<" triangles | "<<world.draws.size()<<" draws/frame\n"<<std::flush;
 if(inspect)return 0;
 SDL_SetMainReady();if(SDL_Init(SDL_INIT_VIDEO)!=0)throw std::runtime_error(SDL_GetError());
 struct Quit{~Quit(){SDL_Quit();}} quit;
 uint32_t flags=SDL_WINDOW_SHOWN;if(opt.api=="gl"){
  flags|=SDL_WINDOW_OPENGL;SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_RED_SIZE,8);SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE,8);SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE,8);SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE,8);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
 }else if(opt.api=="vulkan")flags|=SDL_WINDOW_VULKAN;
 SDL_Window* raw=SDL_CreateWindow("City Evolution Benchmark",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,opt.width,opt.height,flags);if(!raw)throw std::runtime_error(SDL_GetError());
 std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)> window(raw,SDL_DestroyWindow);
 std::unique_ptr<Renderer> renderer;
 if(opt.api=="gl")renderer=make_gl(raw,opt,world);
#ifdef CE_VULKAN
 else if(opt.api=="vulkan")renderer=make_vk(raw,opt,world);
#endif
#ifdef _WIN32
 else renderer=make_dx(raw,opt,world);
#endif
 if(!renderer)throw std::runtime_error("Renderer construction failed");
 const auto info=renderer->info;std::cout<<opt.api<<" | "<<info.adapter<<" | "<<info.driver<<" | "<<info.width<<"x"<<info.height<<" | unsynced requested/confirmed: "<<info.uncapped<<"\n";
 if(info.software&&!opt.smoke)std::cerr<<"Software renderer: score disabled.\n";
 if(!info.uncapped&&!opt.smoke)std::cerr<<"VSync could not be disabled: score disabled.\n";
 auto alive=[&](){SDL_Event event;while(SDL_PollEvent(&event))if(event.type==SDL_QUIT)return false;return !SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_ESCAPE];};
 std::vector<Stats> results;
 std::vector<std::vector<double>> traces;
 for(int stage=0;stage<3;stage++){
  std::string title="City Evolution Benchmark | "+opt.api+" | "+scenes[stage];SDL_SetWindowTitle(raw,(title+" (warmup)").c_str());
  auto start=clock_type::now();while(std::chrono::duration<double>(clock_type::now()-start).count()<opt.warmup){if(!alive())return 2;renderer->render(camera_frame(stage,0.f,float(info.width)/info.height,opt.profile=="low"));}
  renderer->finish();
  if(!captures.empty()){std::filesystem::create_directories(captures);renderer->capture_next(captures/(std::to_string(stage+1)+".ppm"));renderer->render(camera_frame(stage,.5,float(info.width)/info.height,opt.profile=="low"));renderer->finish();}
  SDL_SetWindowTitle(raw,title.c_str());std::vector<double> ms;auto last=clock_type::now();start=last;
  do{
   if(!alive())return 2;
   double elapsed=std::chrono::duration<double>(last-start).count();
   renderer->render(camera_frame(stage,elapsed/opt.seconds,float(info.width)/info.height,opt.profile=="low"));
   auto now=clock_type::now();ms.push_back(std::chrono::duration<double,std::milli>(now-last).count());last=now;
  }while(std::chrono::duration<double>(last-start).count()<opt.seconds);
  renderer->finish(); // Include remaining queued GPU work in the final frame.
  ms.back()+=std::chrono::duration<double,std::milli>(clock_type::now()-last).count();
  results.push_back(calculate_stats(ms));traces.push_back(std::move(ms));std::cout<<scenes[stage]<<": "<<results.back().mean_fps<<" FPS | 1% low "<<results.back().low1_fps<<" FPS | P99 "<<results.back().p99_ms<<" ms\n"<<std::flush;
 }
 bool official=!opt.smoke&&!info.software&&info.uncapped&&opt.seconds==20&&opt.warmup==5;
 double score=100.*std::cbrt(results[0].mean_fps*results[1].mean_fps*results[2].mean_fps);
 std::ofstream out(opt.output);if(!out)throw std::runtime_error("Cannot write result file");
 out<<std::fixed<<std::setprecision(5)<<"{\n\"version\":"<<json(version)<<",\"api\":"<<json(opt.api)<<",\"label\":"<<json(label)<<",\"profile\":"<<json(opt.profile)<<",\"platform\":"<<json(SDL_GetPlatform())<<",\"window_driver\":"<<json(SDL_GetCurrentVideoDriver()?SDL_GetCurrentVideoDriver():"unknown")<<",\"adapter\":"<<json(info.adapter)<<",\"driver\":"<<json(info.driver)<<",\"width\":"<<info.width<<",\"height\":"<<info.height<<",\"uncapped\":"<<(info.uncapped?"true":"false")<<",\"software\":"<<(info.software?"true":"false")<<",\"smoke\":"<<(opt.smoke?"true":"false")<<",\"rankable\":"<<(official?"true":"false")<<",\"warmup_seconds\":"<<opt.warmup<<",\"target_seconds_per_scene\":"<<opt.seconds<<",\"vertices\":"<<world.vertices.size()<<",\"triangles_per_frame\":"<<world.indices.size()/3<<",\"draws_per_frame\":"<<world.draws.size()<<",\"score\":";
 if(official)out<<score;else out<<"null";out<<",\"scenes\":[";
 for(size_t i=0;i<results.size();i++){if(i)out<<",";out<<"\n{\"name\":"<<json(scenes[i])<<",\"stats\":";file_stats(out,results[i]);out<<",\"frame_ms\":[";for(size_t k=0;k<traces[i].size();k++){if(k)out<<",";out<<traces[i][k];}out<<"]}";}
 out<<"\n]}\n";out.close();if(!out)throw std::runtime_error("Result write failed");
 if(official)std::cout<<"Score: "<<std::llround(score)<<"\n";else std::cout<<"Non-scoring run.\n";
 std::cout<<"Results: "<<opt.output<<"\n";return 0;
 }catch(const std::exception& e){std::cerr<<"ERROR: "<<e.what()<<"\n";return 1;}
}
