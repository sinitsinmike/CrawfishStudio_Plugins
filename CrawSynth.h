#pragma once
#include "Hardware.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

struct CrawSynth {
    struct Sample {
        int used=0;
        double hz=44100;
        std::vector<float> data;
    };
    std::shared_ptr<const Sample> source;
    PraPatch pra;
    QtPatch qt;
    QtTable table()const{
        QtTable t;static_cast<QtPatch&>(t)=qt;
        if(source&&qt.bank==16){t.data=source->data.data();t.size=int(source->data.size());t.used=source->used;}
        return t;
    }
    enum { Default, Analog, Table, Grain };
    int preset=0,amount=0;
    int mode=Default, frame=256, detune=7, width=50, position=25, scan=2, duration=80, spread=20;
    static double wrap(double x){return x-std::floor(x);}
    // Polynomial correction on both sides of each oscillator discontinuity.
    static double blep(double x,double dt){
        if(x<dt){x=x/dt-1;return -x*x;}
        if(x>1-dt){x=(x-1)/dt+1;return x*x;}
        return 0;
    }
    double render(double age,double freq,double rate)const{
        constexpr double tau=6.283185307179586;
        double phase=wrap(age*freq);
        if(mode==Analog){
            double f2=freq*std::exp2(detune/1200.);
            double p=wrap(age*f2), w=width*.01;
            double saw=2*phase-1-blep(phase,freq/rate);
            double pulse=(p<w?1.: -1.)+blep(p,f2/rate)-blep(wrap(p-w),f2/rate)-(2*w-1);
            return std::tanh(1.3*(.75*saw+.5*pulse+.24*std::sin(age*freq*tau*.5)));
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
