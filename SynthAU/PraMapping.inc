// Existing parameter indices are stable, including the global output level.
enum { Level=PraPatch::count, Shared=Level+1, Slots=Shared+3 };
std::array<std::atomic<int>,Slots> codes{};
std::atomic<int> screen{0};
std::atomic<bool> follow{false},initialised{false};
static bool individual(int id){return id<Level;}
static bool enabled(int id,bool linked){return id==Level||(linked?id>=Shared:id<Level);}
static int destination(int id,int page){
    if(id<Shared)return id;
    int column=id-Shared;
    for(int i=0;i<Level;i++)
        if(PraPatch::params[i].page==page&&column--==0)return i;
    return -1;
}
int slot(int id)const{
    if(!follow||!individual(id))return id;
    int column=0;
    for(int i=0;i<id;i++)if(PraPatch::params[i].page==PraPatch::params[id].page)++column;
    return Shared+column;
}
void selectMode(bool linked){
    target=-1;
    if(linked&&!initialised.exchange(true)){
        for(int i=Shared;i<Slots;i++){
            int param=destination(i,screen);
            codes[i]=param<0?0:codes[param].load();
        }
    }
    follow=linked;
}
void processPra(AudioProcessor& owner,const MidiBuffer& midi){
    const bool linked=follow;
    const int page=screen;
    for(auto event:midi){
        int code=keyOf(event);
        if(!code)continue;
        int id=target.exchange(-1);
        if(isPositiveAndBelow(id,int(Slots))&&enabled(id,linked)){
            // Level is global. Both banks may reuse the same physical dials.
            for(int i=0;i<Slots;i++)
                if((id==Level||enabled(i,linked))&&codes[i]==code)codes[i]=0;
            codes[id]=code;
        }
        for(int i=0;i<Slots;i++){
            if(codes[i]!=code||!enabled(i,linked))continue;
            int param=destination(i,page);
            if(param>=0)owner.getParameters()[param]->setValueNotifyingHost(event.data[2]/127.f);
            break;
        }
    }
}
