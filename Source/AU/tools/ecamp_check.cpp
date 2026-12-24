// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include <array>
#include <cstdio>
#include <cmath>
int main(int argc,char** argv){
    if(argc!=3)return 2;
    try{
        rig::Engine engine(argv[1],argv[2],48000);
        std::array<float,256> in{},l{},r{};
        double peak=0;
        for(int block=0;block<192;++block){
            for(int i=0;i<256;++i)in[i]=float(.09*std::sin((block*256+i)*.01439897)+.035*std::sin((block*256+i)*.13));
            engine.process(in.data(),l.data(),r.data(),256,0);
            for(int i=0;i<256;++i){
                if(!std::isfinite(l[i])||!std::isfinite(r[i]))return 4;
                peak=std::max(peak,double(std::max(std::abs(l[i]),std::abs(r[i]))));
            }
        }
        if(peak<1e-9)return 5;
        std::printf("Audio check passed (peak %.7f)\n",peak);
        return 0;
    }catch(const std::exception&){return 3;}
}
