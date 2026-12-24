#pragma once
#include "Coefficients.generated.hpp"
#include <Accelerate/Accelerate.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace pedal {
struct Section {
    double z1=0,z2=0;
    double run(double x,const double *c) {
        double y=c[0]*x+z1;
        z1=c[1]*x-c[4]*y+z2;z2=c[2]*x-c[5]*y;
        return y;
    }
};

class NeuralControl {
    Section filters[6];
    double power[3]{};
    int featurePos=0, samples=0;
    float history[576][3]{}, patch1[96][36]{}, patch2[16][192]{};
    float first[96][16],second[16][16],gates[16][144];
    static float sigmoid(float x){return 1.f/(1.f+std::exp(-x));}
public:
    void observe(float sample){
        for(int b=0;b<3;b++){
            double x=sample;
            for(int j=2*b;j<2*b+2;j++) x=filters[j].run(x,weights::filters+6*j);
            power[b]+=x*x;
        }
        if(++samples==12){
            samples=0;
            for(int b=0;b<3;b++){
                history[featurePos][b]=std::log1p(180.*std::sqrt(power[b]/12.));
                power[b]=0;
            }
            featurePos=(featurePos+1)%576;
        }
    }
    void predict(float *result){
        for(int i=0;i<96;i++)for(int k=0;k<12;k++){
            int j=6*i+k-3;
            if(j>=0 && j<576)std::memcpy(&patch1[i][3*k],history[(featurePos+j)%576],3*sizeof(float));
        }
        cblas_sgemm(CblasRowMajor,CblasNoTrans,CblasNoTrans,96,16,36,1,patch1[0],36,weights::firstW,16,0,first[0],16);
        for(auto &row:first)for(int k=0;k<16;k++)row[k]+=weights::firstB[k];
        for(int i=0;i<16;i++)for(int k=0;k<12;k++){
            int j=6*i+k-3;
            if(j>=0 && j<96)std::memcpy(&patch2[i][16*k],first[j],16*sizeof(float));
        }
        cblas_sgemm(CblasRowMajor,CblasNoTrans,CblasNoTrans,16,16,192,1,patch2[0],192,weights::secondW,16,0,second[0],16);
        for(auto &row:second)for(int k=0;k<16;k++)row[k]+=weights::secondB[k];
        cblas_sgemm(CblasRowMajor,CblasNoTrans,CblasNoTrans,16,144,16,1,second[0],16,weights::lstmW,144,0,gates[0],144);
        float hidden[36]{}, cell[36]{};
        for(auto &g:gates){
            cblas_sgemv(CblasRowMajor,CblasTrans,36,144,1,weights::lstmR,144,hidden,1,1,g,1);
            for(int k=0;k<144;k++)g[k]+=weights::lstmB[k];
            for(int k=0;k<36;k++){
                cell[k]=sigmoid(g[36+k])*cell[k]+sigmoid(g[k])*std::tanh(g[72+k]);
                hidden[k]=sigmoid(g[108+k])*std::tanh(cell[k]);
            }
        }
        constexpr float limits[]={.44f,.95f,.42f,.95f};
        for(int k=0;k<4;k++){
            float y=weights::denseB[k];
            for(int i=0;i<36;i++)y+=hidden[i]*weights::denseW[4*i+k];
            result[k]=limits[k]*std::tanh(y);
        }
    }
};

class TailBlend {
    using Time=std::int64_t;
    struct Event {Time begin=-1,end=-1;float trim=0;};
    std::array<Event,8> events{};
    int eventSlot=0,consecutive=0,energyPos=0;
    Time clock=0,trigger=-1;
    bool ready=true;
    Section filters[3];
    double energy[2][48]{},sum[2]{},trough=0,body=0;
    float previousD[2304]{},previousL[2304]{};
    float taper[769]{},gate[1538]{},trim[1538]{};
    int fadePos=0, remaining=0;
    double rms(int b,int width,int offset)const{
        double total=0;for(int i=0;i<width;i++)total+=energy[b][(energyPos+96-i-offset)%48];
        return std::sqrt(total/width);
    }
    void observe(double x){
        double top=filters[1].run(filters[0].run(x,weights::filters+36),weights::filters+42);
        double hp=filters[2].run(x,weights::filters+48);
        sum[0]+=hp*hp;sum[1]+=top*top;
        if(clock%48!=47)return;
        for(int i=0;i<2;i++){energy[i][energyPos]=sum[i]/48;sum[i]=0;}
        double fast=rms(0,7,0), ref=rms(0,34,12), former=rms(0,9,6), highRef=rms(1,34,12);
        bool ringing=highRef>.11*ref && rms(1,8,0)>.84*highRef;
        energyPos=(energyPos+1)%48;
        constexpr double floor=.0007943282347242813;
        if(trigger>=0){
            trough=std::min(trough,fast);
            bool repick=fast>std::max({floor*.55,.14*body,trough*1.7}) && fast>1.28*former;
            if(repick || clock-trigger>=82*48){
                events[eventSlot].end=clock+1+1464-(repick?864:480);
                trigger=-1;consecutive=0;ready=false;
            }
        }else if(!(ref>floor && fast<.53*ref && !ringing)){
            consecutive=0;if(fast>.70*ref)ready=true;
        }else if(ready && ++consecutive==4){
            trigger=clock;body=ref;trough=fast;eventSlot=(eventSlot+1)%events.size();
            events[eventSlot]={clock+1+984,INT64_MAX,0};
        }
    }
public:
    TailBlend(){for(int i=0;i<769;i++)taper[i]=float((.5-.5*std::cos(i*M_PI/384.))/384.);}
    float run(float dry,float d,float lstm){
        observe(dry);
        float command=0,amount=0;
        for(auto &e:events){
            if(e.begin<0 || clock<e.begin || clock>=e.end)continue;
            if(clock==e.begin){
                double a=0,b=0;
                for(Time i=std::max<Time>(0,clock-2304);i<clock-672;i++){
                    double x=previousD[i%2304],y=previousL[i%2304];a+=x*x;b+=y*y;
                }
                if(std::min(a,b)>1e-12)e.trim=std::clamp(std::sqrt(a/b),.8912509381,1.1220184543)-1.;
            }
            command=1;amount=e.trim;
        }
        previousD[clock%2304]=d;previousL[clock%2304]=lstm;clock++;
        gate[fadePos]=gate[fadePos+769]=command;trim[fadePos]=trim[fadePos+769]=amount;
        fadePos=(fadePos+1)%769;
        if(command)remaining=769;
        if(remaining==0)return d;
        remaining--;
        float w,g;
        vDSP_dotpr(gate+fadePos,1,taper,1,&w,769);vDSP_dotpr(trim+fadePos,1,taper,1,&g,769);
        return d+w*(lstm-d)+g*lstm;
    }
};

class Hybrid {
    static constexpr int history=4862;
    float dry[history+64]{},shaped[767+64]{},bases[4][64]{};
    NeuralControl controller;
    TailBlend tail;
    int phase=0;
    float previous[4]{},current[4]{};
public:
    // Up to 64 samples, without padding or block-dependent latency.
    void process(const float *input,float *output,int n){
        std::memcpy(dry+history,input,n*sizeof(float));
        float pre[64],d[64];
        vDSP_conv(dry+history-4095,1,weights::preReverse,1,pre,1,n,4096);
        const float *basis[]={weights::basis0,weights::basis1,weights::basis2,weights::basis3};
        for(int i=0;i<4;i++)vDSP_conv(dry,1,basis[i],1,bases[i],1,n,4863);
        for(int i=0;i<n;i++){
            float y=weights::curve[32];
            for(int j=0;j<8;j++)y+=weights::curve[24+j]*std::max(0.f,weights::curve[2*j+1]*pre[i]+weights::curve[16+j]);
            shaped[767+i]=y;
        }
        vDSP_conv(shaped,1,weights::postReverse,1,d,1,n,768);
        for(int i=0;i<n;i++){
            if(phase==0){std::copy(current,current+4,previous);controller.predict(current);}
            float delta=0,t=(phase+.5f)/240.f;
            for(int j=0;j<4;j++)delta+=bases[j][i]*(previous[j]+t*(current[j]-previous[j]));
            output[i]=tail.run(input[i],d[i],d[i]+delta);
            controller.observe(input[i]);phase=(phase+1)%240;
        }
        std::memmove(dry,dry+n,history*sizeof(float));
        std::memmove(shaped,shaped+n,767*sizeof(float));
    }
};
}
