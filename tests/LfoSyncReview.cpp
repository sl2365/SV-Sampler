#include "SamplerMelodicSequencer.h"
#include <cassert>
#include <iostream>
int main(){
 using namespace samplerSequence;
 for(double bpm:{60.,120.,180.,240.}) for(int d=0;d<rateCount;++d){
  assert(lfoRateHz(1.234f,false,bpm,d)==1.234f);
  assert(std::abs(lfoRateHz(1.f,true,bpm,d)*60.*beats[d]/bpm-1.)<1.e-6);
 }
 assert(lfoRateHz(1,true,120,11)==1.f);
 assert(lfoRateHz(1,true,120,5)==8.f);
 assert(lfoRateHz(1,true,120,7)==4.f);
 assert(lfoRateHz(1,true,240,7)==8.f);
 assert(lfoRateHz(1,true,std::numeric_limits<double>::quiet_NaN(),11)==1.f);
 std::cout<<"PASS: all 16 divisions at four tempos, free-rate identity and fallback\n";
}
