#include "../src/TuningOffsets.h"
#include <cassert>
#include <cstdio>
int main(){
 const double expected[5][6]={{0,0,0,0,0,0},{-2.3,0,0,-.4,-2.1,-2.3},{0,0,0,-4,-2,0},{0,0,0,-5,0,0},{-12,-10,-8,-4,-6,-3}};
 int cases=0;
 for(int p=0;p<5;p++)for(int s=0;s<6;s++){
  const int midi=rig::stringMidi[s];assert(rig::offsetFor(p,midi)==expected[p][s]);
  const auto target=rig::nearestTarget(440*std::pow(2.,(midi-69)/12.+expected[p][s]/1200.),p);
  assert(target.midi==midi&&std::abs(target.cents)<1e-7);++cases;
 }
 for(int p=0;p<5;p++)for(int n=27;n<90;n++)for(int delta=-60;delta<=60;delta+=3){
  const double hz=440*std::pow(2.,(n-69)/12.+delta/1200.);double minimum=1e9;
  for(int midi=20;midi<100;midi++){
   double offset=0;for(int s=0;s<6;s++)if(rig::stringMidi[s]==midi)offset=expected[p][s];
   minimum=std::min(minimum,std::abs(1200*std::log2(hz/(440*std::pow(2.,(midi-69)/12.+offset/1200.)))));
  }
  auto r=rig::nearestTarget(hz,p);assert(std::abs(r.cents)<=minimum+1e-7);++cases;
 }
 auto edge=rig::nearestTarget(440*std::pow(2.,(40-69)/12.-51/1200.),4);
 assert(edge.midi==40&&std::abs(edge.cents+39)<1e-7);
 std::printf("PASS %d independent compensated target/boundary cases; James Taylor E2 -51c -> E2 -39c\n",cases);
}
