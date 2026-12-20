    Hardware hardware[limit];
    int lastStep[limit]{};
    void renderPorts(const AudioSourceChannelInfo& out,int offset,int count,int step){
        for(int t=0;t<trackCount;++t){
            auto& slot=slots[t];auto& h=hardware[t];
            if(slot.mode<4||audioRows[t].enabled||muted[t]||(solo>=0&&solo!=t)){
                if(h.engine)h.reset();
                continue;
            }
            h.setup(slot.mode,0,0);
            if(slot.mode==4)h.configure(slot.pra.current);
            if(slot.mode==5)h.configure(slot.table());
            std::bitset<128> wanted;
            if(step>=0){
                for(int s=scanFrom(step);s<=step;++s)
                    for(int p=0;p<128;++p)if(notes[t][s][p]>step-s)wanted.set(p);
            }
            for(int p=0;p<128;++p){
                if(monitorTrack(p)==t+1)wanted.set(p);
                if(h.held[p]&&(!wanted[p]||(step>=0&&step!=lastStep[t]&&notes[t][step][p])))
                    h.midi(128,p,0);
            }
            for(int p=0;p<128;++p)if(wanted[p]&&!h.held[p])h.midi(144,p,110);
            lastStep[t]=step;
            float scale=level[t]*(slot.mode==4?6.f:.32f);
            for(int i=0;i<count;++i){
                float l,r;h.tick(rate,l,r);
                for(int c=0;c<2;++c){
                    float value=scale*(c?r:l)*balance(pans[t],c);
                    if(fx[t].active())processors[t].bus[2*(offset+i)+c]+=value;
                    else if(c<out.buffer->getNumChannels())out.buffer->addSample(c,out.startSample+offset+i,value);
                }
            }
        }
    }
