#pragma once
#include "PickWeights.hpp"
#include <array>
#include <algorithm>
#include <cmath>
namespace pedal {
class PickColor {
    std::array<double,2> low{};
    std::array<double,9> power{};
    std::array<float,12> smooth{};
    std::array<float,513> amount{};
    std::array<unsigned,513> region{};
    const double k1=-std::expm1(-2*M_PI*420/48000),k2=-std::expm1(-2*M_PI*2300/48000);
    const double k[3]={-std::expm1(-1./384),-std::expm1(-1./2160),-std::expm1(-1./11520)};
    int until=128;
public:
    PickColor(){
        for(int i=0;i<513;i++){double f=i*48000./1024;unsigned j=0;
            while(j<10 && f>pickfit::centers[j+1])j++;
            region[i]=j;amount[i]=std::log((f+80)/(pickfit::centers[j]+80))/std::log((pickfit::centers[j+1]+80)/(pickfit::centers[j]+80));
        }
    }
    void observe(float sample){
        low[0]+=k1*(sample-low[0]);low[1]+=k2*(sample-low[1]);
        const double v[3]={sample,sample-low[0],sample-low[1]};
        for(int b=0;b<3;b++)for(int j=0;j<3;j++)power[3*b+j]+=k[j]*(v[b]*v[b]-power[3*b+j]);
        if(--until)return;until=128;
        float feature[9];for(int i=0;i<9;i++)feature[i]=(10*std::log10(1e-13+power[i])-pickfit::mean[i])*pickfit::inv[i];
        std::array<float,12> db;std::copy(pickfit::bias,pickfit::bias+12,db.begin());
        for(int node=0;node<18;node++){
            float dist=0;for(int i=0;i<9;i++){float d=feature[i]-pickfit::nodes[node*9+i];dist+=d*d;}
            float activation=std::exp(-dist/(9*.65f));
            for(int b=0;b<12;b++)db[b]+=activation*pickfit::weights[node*12+b];
        }
        for(int i=0;i<12;i++)smooth[i]+=.23f*(std::clamp(db[i],-9.f,9.f)-smooth[i]);
    }
    float gain(int bin,float fuzzMix)const{
        if(fuzzMix==0)return 1;
        unsigned j=region[bin];float db=smooth[j]+amount[bin]*(smooth[j+1]-smooth[j]);
        return std::exp(.11512925465f*fuzzMix*db);
    }
};
}
