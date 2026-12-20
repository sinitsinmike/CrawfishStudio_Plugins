// Derived from Tod Kurt's qtpy_synth, MIT license in qtpy/LICENSE.
#include "QtWave.h"
static constexpr int16_t tables[12][16384]={
#include "qtpy/Tables.inc"
};
double QtTable::read(double p,double mix)const{
    mix=std::clamp(mix,0.,1.);
    if(bank<4){
        double saw=2*p-1,sq=p<.5?1.:-1.;
        double a=bank==3?sq:saw,b=bank==0?1-4*std::abs(p-.5):bank==1?sq:std::sin(6.28318530718*p);
        return a+(b-a)*mix;
    }
    int n=length(),count=frames();
    double x=p*n,y=mix*(count-1);
    int i=int(x)%n,j=int(y);
    auto sample=[&](int k)->double{
        if(bank==16&&data)return data[k];
        return tables[bank==16?10:bank-4][k]/32768.;
    };
    auto wave=[&](int k){
        double a=sample(k*n+i),b=sample(k*n+(i+1)%n);
        return a+(b-a)*(x-std::floor(x));
    };
    double a=wave(j);
    return a+(wave(std::min(j+1,count-1))-a)*(y-j);
}
void QtVoiceBank::configure(const QtTable& t){
    if(t.v[QtPatch::Mix]!=table.v[QtPatch::Mix])ccMix=-1;
    if(t.v[QtPatch::Depth]!=table.v[QtPatch::Depth])ccDepth=-1;
    if(t.v[QtPatch::Cutoff]!=table.v[QtPatch::Cutoff])ccCut=-1;
    table=t;
}
void QtVoiceBank::midi(int cmd,int key,int val){
    if(cmd==224)bend=std::exp2(((key+128*val)-8192)/49152.);
    if(cmd==176){
        if(key==71)ccMix=val;
        if(key==1)ccDepth=val;
        if(key==74)ccCut=val;
    }
    if(cmd==128)for(auto& v:voices)if(v.key==key)v.down=false;
    if(cmd!=144)return;
    Voice* pick=&voices[0];
    for(auto& v:voices){
        if(v.key==key){pick=&v;break;}
        if(v.key<0||v.amp<pick->amp)pick=&v;
    }
    *pick=Voice{};pick->key=key;pick->down=true;pick->velocity=val/127.;
    pick->hz=440*std::exp2((key-69)/12.);
}
float QtVoiceBank::tick(double rate){
    using P=QtPatch;
    auto& x=table.v;
    double mix=ccMix>=0?ccMix/127.:x[P::Mix]*.01;
    double depth=ccDepth>=0?ccDepth/127.:x[P::Depth]*.01;
    if(table.bank>=4)mix+=depth*5*(1+std::sin(phase*6.28318530718))/std::max(1,table.frames()-1);
    phase+=x[P::Speed]*.1/rate;phase-=std::floor(phase);
    double sum=0;
    for(auto& v:voices)if(v.key>=0){
        v.amp=std::min(1.,v.amp+(v.down?100.:-5.)/rate);
        if(v.amp<=0){v=Voice{};continue;}
        double s=.5*(table.read(v.a,mix)+table.read(v.b,mix));
        double step=v.hz*bend/rate;
        v.a+=step;v.b+=step*(1+x[P::Tune]*.001);
        v.a-=std::floor(v.a);v.b-=std::floor(v.b);
        if(x[P::Filter]){
            double env=x[P::Attack]?std::max(0.,1-std::abs(v.age*1000/x[P::Attack]-1)):0;
            double cutoff=(ccCut>=0?100+ccCut*7900./127:x[P::Cutoff])+2000*env;
            double g=std::tan(3.14159265359*std::min(.45,cutoff/rate)),k=10./x[P::Q];
            double bp=(v.ic1+g*(s-v.ic2))/(1+g*(g+k)),lp=v.ic2+g*bp;
            v.ic1=2*bp-v.ic1;v.ic2=2*lp-v.ic2;
            s=x[P::Filter]==1?lp:x[P::Filter]==2?s-k*bp-lp:bp;
        }
        sum+=s*v.velocity*v.amp;v.age+=1/rate;
    }
    return float(sum*.65);
}
