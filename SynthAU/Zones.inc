using Param=AudioParameterInt;
enum Field { Position,Size,Density,Speed,Pitch,Spread,Level,Pan,Begin,End,Direction,Reverse,Mute,Solo,Fields };
static constexpr int scale=1000000;
Param* zones[8][Fields]{};
Param *selected,*layer;
struct Spec {const char* name;int lo,hi,initial;const char* unit;};
inline static constexpr Spec specs[]={
    {"Position",0,100,0,"%"},{"Grain",10,500,80," ms"},{"Density",1,64,40,"/s"},
    {"Speed",0,400,100,"%"},{"Pitch",-24,24,0," st"},{"Spread",0,100,0,"%"},
    {"Level",0,100,80,"%"},{"Pan",-100,100,0,""},
    {"Start",0,scale,0,""},{"End",0,scale,0,""},{"Direction",0,4,0,""},
    {"Reverse",0,1,0,""},{"Mute",0,1,0,""},{"Solo",0,1,0,""}};
void initZones(auto param){
    static_assert(int(Fields)==int(DialLearn::Stride));
    jassert(getParameters().size()==DialLearn::Selected);
    selected=param("zone","Selected zone",1,8,1);
    layer=param("layer","Layer",0,1,0);
    jassert(getParameters().size()==DialLearn::FirstDial);
    for(int i=0;i<8;i++)for(int f=0;f<Fields;f++){
        auto s=specs[f];
        zones[i][f]=param("z"+String(i+1)+"_"+String(f),"Z"+String(i+1)+" "+s.name,
                          s.lo,s.hi,i==0&&f==End?scale:s.initial);
    }
}
static void set(Param* p,int n){
    if(p->get()==n)return;
    p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(float(n)));p->endChangeGesture();
}
struct Region {
    int start,length,direction,overlap,index;
    double position,density,duration,step,spread,tuning;
    float left,right;
    static double wrap(double x){return x-std::floor(x);}
    template<class Visit>
    void grains(double age,double hz,Visit visit)const{
        double clock=age*density;
        int newest=int(clock);
        for(int i=0;i<overlap&&i<=newest;i++){
            int id=newest-i;
            double seconds=(clock-id)/density;
            double u=seconds/duration;
            if(u>=1)break;
            uint32_t seed=uint32_t(id)*2654435761u+12345u;
            seed=(seed^(seed>>16))*2246822519u;
            double noise=seed/4294967296.;
            double x=position+step*id;
            if(direction==1)x=position-step*id;
            if(direction==2)x=1-std::abs(2*wrap(.5*x)-1);
            if(direction==3)x=noise;
            if(direction==4)x=position;
            double frame=wrap(x+(noise-.5)*spread+seconds*hz*tuning)*length;
            visit(frame,u);
        }
    }
    float sample(const CrawSynth::Sample& src,double age,double hz)const{
        double total=0;
        grains(age,hz,[&](double frame,double u){
            int k=jmin(length-1,int(frame));
            float a=src.data[start+k],b=src.data[start+(k+1==length?0:k+1)];
            total+=(a+(b-a)*(frame-k))*(.5-.5*std::cos(MathConstants<double>::twoPi*u));
        });
        return float(total);
    }
};
struct Mix {Region zones[8];int count=0;};
Mix snapshotZones()const{
    Mix m{};
    if(!patch.source||patch.source->data.empty())return m;
    auto& src=*patch.source;
    bool solo=false;
    for(auto& p:zones)solo|=p[Solo]->get()&&p[End]->get()>p[Begin]->get();
    for(int i=0;i<8;i++){
        auto& p=zones[i];
        if(p[Mute]->get()||(solo?!p[Solo]->get():!layer->get()&&selected->get()!=i+1))continue;
        auto offset=[&](int f){return int(std::round(p[f]->get()*double(src.data.size())/scale));};
        int start=offset(Begin),length=offset(End)-start;
        if(length<=0)continue;
        auto& r=m.zones[m.count++];
        r.index=i;r.start=start;r.length=length;r.direction=p[Direction]->get();
        r.duration=.001*p[Size]->get();r.density=p[Density]->get();
        r.overlap=int(std::ceil(r.duration*r.density));
        r.position=.01*p[Position]->get();r.spread=.01*p[Spread]->get();
        r.step=.01*p[Speed]->get()*src.hz/(length*r.density);
        r.tuning=src.hz/(length*261.625565)*std::exp2(p[Pitch]->get()/12.)*(p[Reverse]->get()?-1:1);
        float gain=.01f*p[Level]->get()/jmax(1.,.5*r.duration*r.density);
        float pan=.01f*p[Pan]->get();
        r.left=gain*std::sqrt(1-pan);r.right=gain*std::sqrt(1+pan);
    }
    return m;
}

// CC values are continuous for dials. Buttons fire on a press, never on release.
void processLearn(const MidiBuffer& midi){
    for(auto e:midi){
        if(e.numBytes!=3)continue;
        bool note=(e.data[0]&240)==144&&e.data[2]!=0;
        int code=note?2049+(e.data[0]&15)*128+e.data[1]:DialLearn::keyOf(e);
        if(!code)continue;
        bool press=note;
        if(!note){
            bool down=e.data[2]!=0;
            press=down&&!learn.held[code];
            learn.held[code]=down;
        }
        int target=learn.target.load();
        if(target>=0&&(DialLearn::buttonId(target)?press:!note)&&learn.target.compare_exchange_strong(target,-1)){
            learn.assignCode(target,code);
            if(DialLearn::buttonId(target))continue;
        }
        bool linked=learn.follow;
        for(int slot=0;slot<DialLearn::Slots;++slot){
            if(learn.codes[slot]!=code||!DialLearn::enabled(slot,linked))continue;
            int id=DialLearn::destination(slot,selected->get()-1);
            if(id==DialLearn::Play||id==DialLearn::Stop){
                if(press)audition=id==DialLearn::Play;
            }else if(id<DialLearn::Tab){
                if(!note&&id<getParameters().size())getParameters()[id]->setValueNotifyingHost(e.data[2]/127.f);
            }else if(press){
                if(id<DialLearn::Layer)*selected=id-DialLearn::Tab+1;
                else if(id==DialLearn::Layer)*layer=!layer->get();
                else if(id<DialLearn::Fit){
                    int n=id-DialLearn::Flag;
                    auto* p=zones[n/3][Reverse+n%3];
                    *p=!p->get();
                }else if(learn.editorOpen)learn.pending.fetch_or(1u<<(id-DialLearn::Fit));
            }
            break;
        }
    }
}
