// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
struct Vec { float x{},y{},z{}; Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};} Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};} Vec operator*(float s)const{return {x*s,y*s,z*s};} };
inline float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline Vec unit(Vec a){float l=std::sqrt(dot(a,a));return l>1e-7f?a*(1/l):Vec{0,1,0};}
struct Vertex { Vec p,n; float r,g,b,a; };
static_assert(sizeof(Vertex)==40);
struct Range { uint32_t first,count; };
struct World { std::vector<Vertex> vertices; std::vector<uint32_t> indices; std::vector<Range> draws; };
struct Frame { std::array<float,32> data{}; };
inline constexpr const char* scenes[]={"Riverfront","Alpine Crossing","City Lights"};
inline constexpr const char* version="0.1.0";
World make_world(const std::filesystem::path& model_path, bool low,bool high=false);
Frame camera_frame(int scene,double t,float aspect,bool low);
struct Options {std::string api="gl",profile="standard"; int width=1280,height=720; double seconds=20,warmup=5; bool smoke=false,fullscreen=false,vsync=false; std::filesystem::path assets="assets",output="results.json";};
struct Stats { double mean_fps{},p50_ms{},p95_ms{},p99_ms{},low1_fps{},seconds{}; size_t frames{}; };
Stats calculate_stats(const std::vector<double>& ms);
struct DeviceInfo {std::string adapter,driver; bool uncapped=false,software=false; int width=0,height=0;unsigned vendor=0,device=0;};
class Renderer {
public:
 DeviceInfo info;
 virtual ~Renderer()=default;
 virtual void render(const Frame& f)=0;
 virtual void finish()=0;
 virtual void set_overlay(const std::string&){}
 virtual uint64_t draw_count()const{return 0;}
 virtual void capture_next(const std::filesystem::path&){throw std::runtime_error("Image capture is only available in the OpenGL diagnostic mode");}
};
std::unique_ptr<Renderer> make_gl(void* window,const Options&,const World&);
#ifdef CE_VULKAN
std::unique_ptr<Renderer> make_vk(void* window,const Options&,const World&);
#endif
#ifdef _WIN32
void validate_dx_shaders();
std::unique_ptr<Renderer> make_dx(void* window,const Options&,const World&);
#endif
// Shared cinematic scene and camera contract (right-handed, Y-up).
World make_cinematic_world(const std::filesystem::path&,int scene,int quality);
struct CinematicCamera {Vec eye,target,sun,sky;float day,night,snow,fog;};
CinematicCamera cinematic_camera(int scene,double progress);
Frame cinematic_frame(int scene,double progress,float aspect,int quality);
void export_cinematic_world(const World&,const std::filesystem::path&);
void append_native_snow(World&,int scene,int quality);
