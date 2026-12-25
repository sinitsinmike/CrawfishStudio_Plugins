#pragma once
// One microphone clock for key noise and speaker return. The MIDI arrival
// only triggers the reference sweep; it is not the acoustic start timestamp.
struct MidiLatency {
    enum Phase { idle,warmup,ready,triggered,capturing,complete };
    std::atomic<int> phase{idle};
    int hz=0,head=0,count=0,after=0;
    std::vector<float> ring,tone;
    void prepare(int rate){
        hz=rate;head=count=after=0;
        ring.assign(hz*7/10,0);
        tone.resize(hz/80);
        for(int i=0;i<int(tone.size());++i){
            double x=double(i)/tone.size();
            tone[i]=float(.17*std::min(1.,std::min(x,1-x)*12)*std::sin(6.283185307*i/hz*(850+1350*x)));
        }
        phase=warmup;
    }
    bool hit(){
        int expected=ready;
        return phase.compare_exchange_strong(expected,triggered);
    }
    void process(float* io,int n){
        int p=phase.load();
        if(p==triggered){after=0;phase=p=capturing;}
        for(int i=0;i<n;++i){
            float mic=io[i];io[i]=0;
            if(p==complete||p==idle)continue;
            ring[head]=mic;head=(head+1)%int(ring.size());
            if(p==warmup&&++count>=hz*3/10){p=ready;phase=ready;}
            if(p!=capturing)continue;
            if(after<int(tone.size()))io[i]=tone[after];
            if(++after>=hz*4/10){p=complete;phase=complete;}
        }
    }
    // Called only after the audio thread publishes a complete window.
    double estimate()const{
        if(phase!=complete)return -1;
        std::vector<float> x(ring.size());
        for(size_t i=0;i<x.size();++i)x[i]=ring[(head+i)%ring.size()];
        if(std::any_of(x.begin(),x.end(),[](float v){return !std::isfinite(v)||std::abs(v)>=.999f;}))return -1;
        const int zero=int(x.size())-after, stride=std::max(1,hz/24000);
        double ref=0;
        for(int j=0;j<int(tone.size());j+=stride)ref+=tone[j]*tone[j];
        auto score=[&](int i){
            double xx=0,xy=0;
            for(int j=0;j<int(tone.size());j+=stride){
                double v=x[i+j];xx+=v*v;xy+=v*tone[j];
            }
            return xx>1.e-8*tone.size()/stride?xy*xy/(xx*ref):0.;
        };
        int speaker=-1;double best=.18;
        for(int i=zero;i<zero+hz*37/100;i+=stride){
            double s=score(i);
            if(s>best){best=s;speaker=i;}
        }
        if(speaker<0)return -1;
        int coarse=speaker;
        for(int i=std::max(zero,coarse-stride);i<=coarse+stride;++i){
            auto s=score(i);if(s>best){best=s;speaker=i;}
        }
        // 0.5 ms RMS windows. Find a clear attack above the pre-event floor.
        int w=hz/2000;
        auto rms=[&](int i){
            double energy=0;
            for(int j=i;j<i+w;++j)energy+=double(x[j])*x[j];
            return std::sqrt(energy/w);
        };
        std::vector<double> floor;
        for(int i=0;i<zero-hz/5;i+=w)floor.push_back(rms(i));
        std::sort(floor.begin(),floor.end());
        double noise=std::max(.00004,floor[floor.size()*9/10]);
        int begin=std::max(zero-hz/6,speaker-hz/5),end=speaker-hz/400;
        int onset=-1,quiet=0;
        for(int i=begin;i+w<=end;i+=w){
            double a=rms(i);
            if(a>noise*5){
                if(onset<0)onset=i;
                else if(quiet*w>hz/50)return -1; // two separate impacts
                quiet=0;
            }else if(a<noise*2)++quiet;
        }
        if(onset<0||onset==begin)return -1;
        return (speaker-onset)*1000./hz;
    }
};
