#include "../src/core.hpp"
static std::string read(const std::filesystem::path& path){
 std::ifstream f(path);return std::string(std::istreambuf_iterator<char>(f),{});
}
int main(){
 if(ce::self_test())return 1;
 ce::TelemetrySample a,b,c;a.cpu=20;b.cpu=80;c.cpu=-1;
 auto m=ce::summarize({a,b,c},&ce::TelemetrySample::cpu);
 if(m.count!=2||m.average!=50||m.peak!=80)return 2;
 if(ce::summarize({c},&ce::TelemetrySample::gpu).average!=-1)return 3;
 ce::Options o;o.test="cpu";o.smoke=true;o.output="test-results/result.json";
 ce::Result r;r.cpu.push_back(ce::cpu_run(4096,32,1));r.cpu.push_back(ce::cpu_run(4096,32,4));
 r.scenes.push_back({"Test",{12,15,17,35},{4,7,8},12,{a,b,c}});ce::write_results(o,r);
 o.smoke=false;o.test="squares";o.output="test-results/feature.json";r={};r.complete=true;
 r.scenes.push_back({ce::cinematic_titles[4],{10,10,10},{}});
 if(ce::selected_stages(o)!=std::vector<int>{4})return 4;
 ce::write_results(o,r);auto f=read(o.output);
 if(f.find("\"feature_score\":10000.000000")==std::string::npos||f.find("\"gpu_score\":null")==std::string::npos||f.find("\"overall_score\":null")==std::string::npos)return 5;
 o.test="gpu";o.output="test-results/suite.json";r.scenes.clear();
 if(ce::selected_stages(o)!=std::vector<int>{0,1,2,3})return 6;
 for(int stage:ce::selected_stages(o))r.scenes.push_back({ce::cinematic_titles[stage],{20,20,20},{}});
 ce::write_results(o,r);f=read(o.output);
 if(f.find("\"gpu_score\":5000.000000")==std::string::npos||f.find("\"feature_score\":null")==std::string::npos)return 7;
 r.scenes.pop_back();o.output="test-results/partial.json";ce::write_results(o,r);f=read(o.output);
 if(f.find("\"gpu_score\":null")==std::string::npos)return 8;
 return 0;
}
