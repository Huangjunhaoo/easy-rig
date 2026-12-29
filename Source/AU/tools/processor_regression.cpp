#include "Processor.h"
#include "Defaults.h"
#include <json.hpp>
#include <fstream>
#include <iostream>
#include <thread>
#include <new>
static thread_local bool audio=false;
static std::atomic<size_t> allocs{0},frees{0};
void* operator new(size_t n){if(audio)++allocs;if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{if(audio&&p)++frees;std::free(p);}
void operator delete[](void* p)noexcept{::operator delete(p);}
void need(bool v,const char* text){if(!v)throw std::runtime_error(text);}
void fill(juce::AudioBuffer<float>& b,size_t pos,double rate){for(int c=0;c<2;++c)for(int i=0;i<b.getNumSamples();++i)b.setSample(c,i,float(.04*std::sin(2*3.141592653589793*110*double(pos+i)/rate)));}
int main(int argc,char** argv){try{
    need(argc==4,"args: rejection-list report alternate-model");
    juce::ScopedJuceInitialiser_GUI gui;
    EasyRigProcessor p,reference;
    p.prepareToPlay(48000,2048);reference.prepareToPlay(48000,2048);
    need(p.waitUntilReady(30000)&&reference.waitUntilReady(30000),"initial engines");
    juce::AudioBuffer<float> a(2,128),b(2,128);juce::MidiBuffer midi;
    size_t pos=0;
    auto identical=[&]{fill(a,pos,48000);b.makeCopyOf(a);audio=true;p.processBlock(a,midi);reference.processBlock(b,midi);audio=false;pos+=128;
        for(int c=0;c<2;++c)for(int i=0;i<128;++i)need(a.getSample(c,i)==b.getSample(c,i),"failed load changed valid model output");};
    for(int i=0;i<20;++i)identical();
    std::ifstream list(argv[1]);nlohmann::json paths;list>>paths;
    nlohmann::json errors=nlohmann::json::array();
    for(const auto& path:paths){
        p.chooseFile(true,juce::File(juce::String::fromUTF8(path.get<std::string>().c_str())));
        const auto deadline=juce::Time::getMillisecondCounter()+30000u;
        while(p.loading.load()&&juce::Time::getMillisecondCounter()<deadline){identical();std::this_thread::yield();}
        need(!p.loading.load()&&!p.ready(),"bad model must not publish");
        need(p.statusText()=="NAM","clear failed-model status");
        for(int i=0;i<12;++i)identical();
        errors.push_back({{"path",path},{"message",p.statusText().toStdString()}});
    }
    std::cout<<"PASS 10 failed model switches preserve exact current output and report error\n";
    const auto legacy=reference.selectedFile(true);
    const auto a2=juce::File(juce::String::fromUTF8(argv[3]));
    p.chooseFile(true,legacy);need(p.waitUntilReady(30000),"valid recovery");
    std::atomic<bool> running{true},finite{true};std::atomic<size_t> callbacks{0};
    std::thread worker([&]{juce::AudioBuffer<float> block(2,128);juce::MidiBuffer events;size_t frame=0;
        while(running.load()){
            fill(block,frame,48000);audio=true;p.processBlock(block,events);audio=false;frame+=128;++callbacks;
            for(int c=0;c<2;++c)for(int i=0;i<128;++i)if(!std::isfinite(block.getSample(c,i)))finite=false;
        }});
    bool swaps=true;
    for(int i=0;i<60;++i){p.chooseFile(true,i%2?legacy:a2);if(!p.waitUntilReady(30000)){swaps=false;break;}}
    running=false;worker.join();need(swaps&&finite,"concurrent swaps");
    std::cout<<"PASS 60 concurrent Legacy/A2 model switches, finite output\n";
    int lifecycle=0;
    for(double rate:{44100.,48000.,96000.})for(int size:{32,64,128,256,2048}){
        p.prepareToPlay(rate,size);need(p.waitUntilReady(30000),"sample rate prepare");
        juce::AudioBuffer<float> buffer(2,size);
        for(int n=0;n<20;++n){fill(buffer,n*size,rate);audio=true;p.processBlock(buffer,midi);audio=false;}
        p.releaseResources();p.prepareToPlay(rate,size);need(p.waitUntilReady(30000),"repeated enable");
        for(int cycle=0;cycle<8;++cycle){
            buffer.clear();
            audio=true;p.reset();p.processBlock(buffer,midi);audio=false;
            need(buffer.getMagnitude(0,buffer.getNumSamples())<1.e-8f,"old tail on rapid reset");
            fill(buffer,0,rate);
            audio=true;p.processBlockBypassed(buffer,midi);audio=false;
        }
        need(p.waitUntilReady(30000),"reset");++lifecycle;
    }
    need(allocs==0&&frees==0,"callback C++ allocation/deallocation");
    nlohmann::json result={{"status","PASS"},{"safe_rejections",errors},{"failed_switch_output_bit_exact",true},
        {"concurrent_model_switches",60},{"render_callbacks_during_switches",callbacks.load()},
        {"prepare_release_reset_combinations",lifecycle},{"cpp_callback_allocations",allocs.load()},{"cpp_callback_deallocations",frees.load()}};
    std::ofstream(argv[2])<<result.dump(2)<<'\n';
    std::cout<<"PASS 15 prepare/release/reset combinations; zero callback C++ allocation/reclamation\n";
    return 0;
}catch(const std::exception& e){audio=false;std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
