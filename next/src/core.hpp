// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <atomic>
namespace ce {
using Clock=std::chrono::steady_clock;
struct Options {
 std::string api="dx11", preset="medium", test="all", label="Windows";
 int width=1920,height=1080; bool smoke=false,vsync=false,selftest=false,list=false;
 std::filesystem::path output="results/result.json", assets="assets";
};
struct Preset {int terrain,trees,detail,shadow,objects,msaa;};
inline Preset get_preset(const std::string& s){
 if(s=="low")return {72,180,12,1024,36,0};
 if(s=="medium")return {120,420,20,2048,90,0};
 if(s=="high")return {192,900,32,4096,180,0};
 throw std::runtime_error("Invalid preset");
}
inline Options parse(int argc,char** argv){
 Options o;
 for(int i=1;i<argc;++i){
  std::string a=argv[i];auto arg=[&]{if(++i>=argc)throw std::runtime_error("Missing value: "+a);return std::string(argv[i]);};
  if(a=="--api")o.api=arg();else if(a=="--preset")o.preset=arg();else if(a=="--test")o.test=arg();
  else if(a=="--label")o.label=arg();else if(a=="--output")o.output=arg();else if(a=="--assets")o.assets=arg();
  else if(a=="--resolution"){auto v=arg();int w=0,h=0;char extra=0;if(std::sscanf(v.c_str(),"%dx%d%c",&w,&h,&extra)!=2||w<640||h<360||w>7680||h>4320)throw std::runtime_error("Resolution must be 640x360 to 7680x4320");o.width=w;o.height=h;}
  else if(a=="--vsync")o.vsync=true;else if(a=="--smoke")o.smoke=true;else if(a=="--self-test")o.selftest=true;else if(a=="--list-apis")o.list=true;
  else throw std::runtime_error("Unknown option: "+a);
 }
 get_preset(o.preset);
 if(o.test!="all"&&o.test!="gpu"&&o.test!="cpu")throw std::runtime_error("Invalid test");
 if(o.api!="dx11"&&o.api!="dx12"&&o.api!="gl"&&o.api!="vulkan")throw std::runtime_error("Unsupported modern API: "+o.api);
 return o;
}
struct Stats {double fps=0,p50=0,p95=0,p99=0,low1=0,seconds=0;};
inline Stats stats(std::vector<double> v){
 if(v.empty())return {};
 for(double x:v)if(!std::isfinite(x)||x<=0)throw std::runtime_error("Invalid frame sample");
 std::sort(v.begin(),v.end());auto n=v.size();double total=std::accumulate(v.begin(),v.end(),0.0);
 auto p=[&](double f){return v[std::min(n-1,size_t(std::ceil(n*f)-1))];};
 auto count=std::max<size_t>(1,(n+99)/100);double slow=std::accumulate(v.end()-count,v.end(),0.0);
 return {n*1000.0/total,p(.5),p(.95),p(.99),count*1000.0/slow,total/1000};
}
struct CpuRun {unsigned threads=0;uint64_t particles=0,steps=0,checksum=0;double seconds=0;};
inline uint64_t compute_chunk(uint64_t begin,uint64_t end,unsigned steps) {
 uint64_t checksum=0;
 for(uint64_t q=begin;q<end;++q){
  // Fixed-point particle state, deterministic across thread counts. No renderer involvement.
  uint32_t x=uint32_t(q*2654435761u), y=uint32_t((q+71)*2246822519u), vx=x^0x12345678u, vy=y^0x9e3779b9u;
  for(unsigned k=0;k<steps;++k){
   vx+=(y>>13)^((x<<5)|(x>>27));vy+=(x>>11)^((y<<7)|(y>>25));
   x+=vx;y+=vy;vx^=(vy>>17);vy^=(vx<<9);
  }
  checksum+=uint64_t(x)<<32|y;
 }
 return checksum;
}
inline CpuRun cpu_run(uint64_t n,unsigned steps,unsigned workers){
 workers=std::max(1u,std::min(workers,unsigned(n)));
 std::vector<std::thread> threads;std::vector<uint64_t> sums(workers);
 std::atomic<unsigned> ready{0};std::atomic<bool> go{false};
 for(unsigned i=0;i<workers;++i)threads.emplace_back([&,i]{ready.fetch_add(1,std::memory_order_release);while(!go.load(std::memory_order_acquire))std::this_thread::yield();sums[i]=compute_chunk(n*i/workers,n*(i+1)/workers,steps);});
 while(ready.load(std::memory_order_acquire)<workers)std::this_thread::yield();
 auto start=Clock::now();go.store(true,std::memory_order_release);for(auto& t:threads)t.join();
 return {workers,n,steps,std::accumulate(sums.begin(),sums.end(),uint64_t(0)),std::chrono::duration<double>(Clock::now()-start).count()};
}
struct SceneResult {std::string name;std::vector<double> frames,gpu;uint64_t draws=0;};
struct Result {std::string actual_api="not used",adapter="not used",engine="HARFANG 3D 3.2.7 / bgfx";std::vector<SceneResult> scenes;std::vector<CpuRun> cpu;bool diagnostic=false;};
inline std::string json(const std::string& s){std::ostringstream o;o<<'"';for(unsigned char c:s){if(c=='"'||c=='\\')o<<'\\'<<c;else if(c<32)o<<"\\u"<<std::hex<<std::setfill('0')<<std::setw(4)<<int(c)<<std::dec;else o<<c;}o<<'"';return o.str();}
inline std::string html(const std::string& s){std::string o;for(char c:s){switch(c){case '&':o+="&amp;";break;case '<':o+="&lt;";break;case '>':o+="&gt;";break;case '"':o+="&quot;";break;default:o+=c;}}return o;}
inline void vector_json(std::ostream& o,const std::vector<double>& v){o<<'[';for(size_t i=0;i<v.size();i++){if(i)o<<',';o<<v[i];}o<<']';}
inline void write_results(const Options& opt,const Result& r){
 auto path=opt.output;if(path.has_parent_path())std::filesystem::create_directories(path.parent_path());
 auto report=path;report.replace_extension(".html");auto csv=path;csv.replace_extension(".csv");
 std::ofstream j(path),h(report),c(csv);if(!j||!h||!c)throw std::runtime_error("Cannot open results");
 j<<std::fixed<<std::setprecision(6);h<<std::fixed<<std::setprecision(2);c<<std::fixed<<std::setprecision(6);
 j<<"{\n\"version\":\"0.2.0-alpha\",\"engine\":"<<json(r.engine)<<",\"label\":"<<json(opt.label)<<",\"requested_api\":"<<json(opt.api)<<",\"actual_api\":"<<json(r.actual_api)<<",\"adapter\":"<<json(r.adapter)<<",\"test\":"<<json(opt.test)<<",\"preset\":"<<json(opt.preset)<<",\"width\":"<<opt.width<<",\"height\":"<<opt.height<<",\"vsync_requested\":"<<(opt.vsync?"true":"false")<<",\"diagnostic\":"<<((r.diagnostic||opt.smoke||opt.vsync)?"true":"false")<<",\"cpu\":[";
 h<<"<!doctype html><html lang='en'><meta charset='utf-8'><title>CE Benchmark results</title><style>body{font:16px system-ui;background:#121a25;color:#e5edf7;margin:40px auto;max-width:1100px;padding:0 20px}h1{font-size:34px}h2{margin-top:35px;color:#7dd3fc}p{color:#aebdd0}table{width:100%;border-collapse:collapse;background:#1c2839}td,th{text-align:left;padding:12px;border-bottom:1px solid #344358}svg{background:#182332;width:100%;height:auto}a{color:#7dd3fc}.info{padding:18px;background:#1c2839;border-left:4px solid #4fc4e3}</style><h1>City Evolution Benchmark 0.2 Alpha</h1><div class='info'>"<<html(r.engine)<<"<br>"<<html(opt.label)<<" | "<<html(r.actual_api)<<" | "<<html(r.adapter)<<"<br>"<<html(opt.preset)<<" | "<<opt.width<<" × "<<opt.height<<" | VSync "<<(opt.vsync?"requested":"off requested")<<"</div><p>Preliminary measurements. Compare only the same build, presets, test duration and physical GPU. Frame pacing measures submission/presentation intervals, not display scanout.</p>";
 if(r.diagnostic||opt.smoke||opt.vsync)h<<"<p><strong>Diagnostic run: not a comparable uncapped score.</strong></p>";
 if(!r.cpu.empty())h<<"<h2>CPU simulation</h2><table><tr><th>Threads</th><th>Duration (s)</th><th>Million updates/s</th><th>Checksum</th></tr>";
 for(size_t i=0;i<r.cpu.size();i++){const auto& a=r.cpu[i];double rate=a.particles*a.steps/a.seconds/1e6;if(i)j<<',';j<<"{\"threads\":"<<a.threads<<",\"particles\":"<<a.particles<<",\"steps\":"<<a.steps<<",\"seconds\":"<<a.seconds<<",\"million_updates_per_second\":"<<rate<<",\"checksum\":"<<json(std::to_string(a.checksum))<<'}';h<<"<tr><td>"<<a.threads<<"</td><td>"<<a.seconds<<"</td><td>"<<rate<<"</td><td>"<<a.checksum<<"</td></tr>";}if(!r.cpu.empty())h<<"</table>";
 j<<"],\"scenes\":[";c<<"scene,frame,frame_ms\n";double logsum=0;
 for(size_t i=0;i<r.scenes.size();i++){const auto& a=r.scenes[i];auto s=stats(a.frames);auto g=stats(a.gpu);if(i)j<<',';j<<"{\"name\":"<<json(a.name)<<",\"frames\":"<<a.frames.size()<<",\"seconds\":"<<s.seconds<<",\"average_fps\":"<<s.fps<<",\"one_percent_low_fps\":"<<s.low1<<",\"p50_ms\":"<<s.p50<<",\"p95_ms\":"<<s.p95<<",\"p99_ms\":"<<s.p99<<",\"max_draw_calls\":"<<a.draws<<",\"gpu_p50_ms\":";if(a.gpu.empty())j<<"null";else j<<g.p50;j<<",\"frame_ms\":";vector_json(j,a.frames);j<<",\"gpu_ms\":";vector_json(j,a.gpu);j<<'}';logsum+=std::log(std::max(s.fps,.0001));
  h<<"<h2>"<<html(a.name)<<"</h2><table><tr><th>Average FPS</th><th>1% low FPS</th><th>Median / P95 / P99 (ms)</th><th>GPU median (ms)</th><th>Peak draws</th></tr><tr><td>"<<s.fps<<"</td><td>"<<s.low1<<"</td><td>"<<s.p50<<" / "<<s.p95<<" / "<<s.p99<<"</td><td>";if(a.gpu.empty())h<<"Unavailable";else h<<g.p50;h<<"</td><td>"<<a.draws<<"</td></tr></table><h3>Frame pacing (ms)</h3>";
  double ymax=std::max(33.33,*std::max_element(a.frames.begin(),a.frames.end())); h<<"<svg viewBox='0 0 920 230' role='img' aria-label='Frame times; vertical scale "<<ymax<<" ms'><g stroke='#435065' stroke-width='1'>";for(int k=0;k<5;k++){double y=10+k*45;h<<"<line x1='55' x2='910' y1='"<<y<<"' y2='"<<y<<"'/><text fill='#bfcddd' stroke='none' x='2' y='"<<y+6<<"' font-size='12'>"<<ymax*(1-k*.25)<<"</text>";}h<<"</g><polyline fill='none' stroke='#57c8e9' stroke-width='1.5' points='";
  size_t buckets=std::min<size_t>(855,a.frames.size());for(size_t k=0;k<buckets;++k){auto b=a.frames.begin()+k*a.frames.size()/buckets,e=a.frames.begin()+(k+1)*a.frames.size()/buckets;double v=*std::max_element(b,e);h<<55+855.0*k/std::max<size_t>(1,buckets-1)<<','<<190-180*v/ymax<<' ';}h<<"'/><text x='55' y='216' fill='#bfcddd' font-size='12'>1st frame</text><text x='835' y='216' fill='#bfcddd' font-size='12'>"<<a.frames.size()<<" frames</text></svg><p>Peak per plotted bucket; CSV contains all samples.</p>";
  for(size_t k=0;k<a.frames.size();++k)c<<a.name<<','<<k+1<<','<<a.frames[k]<<'\n';
 }
 j<<"],\"gpu_score\":";bool scored=!r.scenes.empty()&&!opt.smoke&&!opt.vsync&&!r.diagnostic;if(scored){double score=100*std::exp(logsum/r.scenes.size());j<<score;h<<"<h2>Preliminary GPU score: "<<score<<"</h2>";}else j<<"null";j<<"}\n";h<<"<p>Raw JSON and CSV are saved beside this report.</p></html>";if(!j||!h||!c)throw std::runtime_error("Failed to save results");
 std::cout<<"Results: "<<path<<"\nReport: "<<report<<"\n";
}
inline int self_test(){auto s=stats({10,10,20,40});if(std::abs(s.fps-50)>1e-8||s.p99!=40||s.low1!=25)return 1;auto a=cpu_run(4096,64,1),b=cpu_run(4096,64,4);if(a.checksum!=b.checksum||a.seconds<=0||b.seconds<=0)return 2;std::cout<<"PASS: frame statistics and deterministic CPU simulation\n";return 0;}
}
