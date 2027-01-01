#include "../src/core.hpp"
int main(){if(ce::self_test())return 1;ce::Options o;o.test="cpu";o.smoke=true;o.output="test-results/result.json";ce::Result r;r.cpu.push_back(ce::cpu_run(4096,32,1));r.cpu.push_back(ce::cpu_run(4096,32,4));r.scenes.push_back({"Test",{12,15,17,35},{4,7,8},12});ce::write_results(o,r);return 0;}
