#include "../src/core.hpp"
#include "../src/legacy_material.hpp"
static std::string read(const std::filesystem::path& path){
 std::ifstream f(path);return std::string(std::istreambuf_iterator<char>(f),{});
}
int main(){
 if(ce::self_test())return 1;
 using namespace legacy_material;
 Vertex stone{{0,1,0},{0,0,1},.5f,.5f,.5f,.84f},tree{{0,1,0},{0,0,1},.2f,.5f,.2f,.16f},ground{{0,1,0},{0,1,0},.3f,.4f,.3f,.94f};
 if(kind(stone,0)!=Masonry||kind(tree,0)!=Needles||kind(ground,0)!=Snow||kind(ground,1)!=Ground||snow_cover(ground,0)<.9f||snow_cover(tree,0)!=0)return 9;
 auto tex=texture(Masonry);auto limits=std::minmax_element(tex.begin(),tex.end());if(*limits.first==*limits.second||texture(Plain)[0]!=0xffffffffu)return 10;
 World winter;append_native_snow(winter,0,2);if(winter.vertices.size()!=2400*6||winter.draws.size()!=4||winter.indices.size()!=winter.vertices.size())return 11;
 World summer;append_native_snow(summer,1,2);if(!summer.vertices.empty())return 12;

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
