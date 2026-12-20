#pragma once
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

struct CrawSynth {
    struct Sample {
        double hz=44100;
        std::vector<float> data;
    };
    std::shared_ptr<const Sample> source;
    enum { Default, Analog, Table, Grain };
    int mode=Default, frame=256, detune=7, width=50, position=25, scan=2, duration=80, spread=20;
    // detune is OSC 2 in the original saved patches.
    int firstTune=0,subTune=0;
    enum Shape { Saw, Pulse, Sine, Triangle };
    int shape[3]{Saw,Pulse,Sine};
    int attackMs=6,decayMs=180,sustainPct=100,releaseMs=25;
    double heldLevel(double age)const{
        double ms=age*1000;
        if(ms<attackMs)return ms/attackMs;
        return 1-(1-sustainPct*.01)*std::min(1.,(ms-attackMs)/decayMs);
    }
    double releasedLevel(double level,double elapsed)const{
        return level*std::max(0.,1-elapsed*1000/releaseMs);
    }
    static double wrap(double x){return x-std::floor(x);}
    // Polynomial correction on both sides of each oscillator discontinuity.
    static double blep(double x,double dt){
        if(x<dt){x=x/dt-1;return -x*x;}
        if(x>1-dt){x=(x-1)/dt+1;return x*x;}
        return 0;
    }
    double oscillator(int index,double age,double freq,double rate)const{
        int cents=index==0?firstTune:index==1?detune:subTune;
        double hz=freq*(index==2?.5:1.)*(cents?std::exp2(cents/1200.):1.);
        double phase=wrap(age*hz),dt=hz/rate;
        switch(shape[index]){
            case Saw:return 2*phase-1-blep(phase,dt);
            case Pulse:{
                double w=width*.01;
                return (phase<w?1.:-1.)+blep(phase,dt)-blep(wrap(phase-w),dt)-(2*w-1);
            }
            case Triangle:return 1-4*std::abs(phase-.5);
            default:return std::sin(phase*6.283185307179586);
        }
    }
    double render(double age,double freq,double rate)const{
        constexpr double tau=6.283185307179586;
        double phase=wrap(age*freq);
        if(mode==Analog){
            return std::tanh(1.3*(.75*oscillator(0,age,freq,rate)
                                +.5*oscillator(1,age,freq,rate)
                                +.24*oscillator(2,age,freq,rate)));
        }
        if(!source)return 0;
        auto& a=source->data;
        int n=int(a.size());
        double centre=position*.01;
        if(mode==Table){
            int frames=n/frame;
            if(!frames)return 0;
            double cursor=centre+scan*.125*age;
            double index=(frames-1)*(1-std::abs(2*wrap(cursor*.5)-1));
            auto wave=[&](int k){
                double x=phase*frame;
                int i=int(x),base=k*frame;
                return a[base+i]+(x-i)*(a[base+(i+1)%frame]-a[base+i]);
            };
            int k=int(index);
            return wave(k)+(index-k)*(wave(std::min(k+1,frames-1))-wave(k));
        }
        // Four overlapping Hann windows. Grain starts are reproducible after seeks.
        double seconds=duration*.001, ticks=age*4/seconds, sum=0;
        for(int j=0;j<4;++j){
            double id=std::floor(ticks)-j, u=(ticks-id)*.25;
            double start=centre+spread*.01*std::sin(id*78.233+1.7);
            double x=n*wrap(start+u*seconds*source->hz*(freq/261.625565)/n);
            int i=int(x);
            sum+=(1-std::cos(tau*u))*.25*(a[i]+(x-i)*(a[(i+1)%n]-a[i]));
        }
        return sum;
    }
};
