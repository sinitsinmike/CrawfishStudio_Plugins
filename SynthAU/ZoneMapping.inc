// Keep B57 parameter and action IDs stable. The extra slots store a separate
// set of eight dials and three switches for the selected zone.
enum {Play=126,Stop=127,Selected=3,FirstDial=5,Stride=14,Shared=Count,SharedFlag=Shared+8,Slots=SharedFlag+3};
std::array<std::atomic<int>,Slots> codes{};
std::atomic<bool> follow{false},initialised{false};
static bool individual(int id){
    return (id>=FirstDial&&id<FirstDial+8*Stride&&(id-FirstDial)%Stride<8)
        || (id>=Flag&&id<Fit);
}
static bool buttonId(int id){return (id>=Play&&id<Shared)||id>=SharedFlag;}
static bool enabled(int id,bool linked){
    return id>=Shared?linked:!linked||!individual(id);
}
static int destination(int id,int zone){
    if(id>=SharedFlag)return Flag+3*zone+(id-SharedFlag);
    if(id>=Shared)return FirstDial+Stride*zone+(id-Shared);
    return id;
}
int slot(int id)const{
    if(!follow||!individual(id))return id;
    return id>=Flag?SharedFlag+(id-Flag)%3:Shared+(id-FirstDial)%Stride;
}
static String sharedName(int id){
    return StringArray{"Position","Grain","Density","Speed","Pitch","Spread","Level","Pan",
                       "Reverse grain","Mute","Solo"}[id-Shared];
}
void selectMode(bool linked,int zone){
    target=-1;
    if(linked&&!initialised.exchange(true))
        for(int i=Shared;i<Slots;i++)codes[i]=codes[destination(i,zone)].load();
    follow=linked;
}
void assignCode(int id,int code){
    for(int k=0;k<Slots;k++){
        if((id>=Shared&&individual(k))||(individual(id)&&k>=Shared))continue;
        if(codes[k]==code)codes[k]=0;
    }
    codes[id]=code;
}
