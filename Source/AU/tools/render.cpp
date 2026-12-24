// SPDX-License-Identifier: AGPL-3.0-only
#include "Engine.h"
#include "Defaults.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
int main(int argc,char**argv){try{
    if(argc<3)return 1;
    double sr=atof(argv[1]);float amount=float(atof(argv[2]));
    const bool reference=argc>3&&std::string(argv[3])=="nam-ir-only";
    std::vector<float> input;float buf[256];size_t n;
    while((n=fread(buf,4,256,stdin)))input.insert(input.end(),buf,buf+n);
    std::vector<float> left(input.size()),right(input.size());
    if(reference){
        if(sr!=48000)return 3;
        nam::DspLoadOptions opts;opts.prewarm=false;
        auto amp=nam::get_dsp(std::filesystem::path(rig::defaultNAM),opts);
        auto cab=nam::get_dsp(std::filesystem::path(rig::defaultIR),opts);
        amp->SetPrewarmOnReset(true);amp->Reset(sr,256);cab->SetPrewarmOnReset(false);cab->Reset(sr,256);
        float tmp[256];float* mid[]={tmp};
        for(size_t pos=0;pos<input.size();pos+=256){auto count=int(std::min(size_t(256),input.size()-pos));
            float* in[]={input.data()+pos};float* out[]={left.data()+pos};amp->process(in,mid,count);cab->process(mid,out,count);}
        right=left;
    }else{
        rig::Engine engine(rig::defaultNAM,rig::defaultIR,sr);
        engine.process(input.data(),left.data(),right.data(),int(input.size()),amount);
    }
    for(size_t i=0;i<input.size();++i){float stereo[]={left[i],right[i]};if(fwrite(stereo,4,2,stdout)!=2)return 2;}
    return 0;
}catch(const std::exception& e){std::fprintf(stderr,"FAIL %s\n",e.what());return 1;}}
