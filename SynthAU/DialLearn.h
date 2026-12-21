#pragma once
// Per-instance channel + CC assignments. Zero means unassigned.
struct DialLearn {
    std::array<std::atomic<int>,128> codes{};
    std::atomic<int> target{-1};
    DialLearn(){for(auto& c:codes)c=0;}
    bool mapped(int key)const{
        for(auto& c:codes)if(c.load()==key)return true;
        return false;
    }
    static int keyOf(MidiMessageMetadata e){
        if(e.numBytes!=3||(e.data[0]&240)!=176||e.data[1]>=120)return 0;
        return 1+(e.data[0]&15)*128+e.data[1];
    }
    void process(AudioProcessor& synth,const MidiBuffer& midi){
        for(auto e:midi){
            int code=keyOf(e);
            if(!code)continue;
            int index=target.exchange(-1);
            if(isPositiveAndBelow(index,synth.getParameters().size())){
                for(auto& old:codes)if(old.load()==code)old=0;
                codes[index]=code;
            }
            for(auto* p:synth.getParameters())
                if(codes[p->getParameterIndex()]==code)p->setValueNotifyingHost(e.data[2]/127.f);
        }
    }
    void write(XmlElement& xml)const{
        for(int i=0;i<int(codes.size());++i)
            if(int c=codes[i])xml.setAttribute("ccMap"+String(i),c);
    }
    void read(const XmlElement& xml){
        target=-1;
        for(int i=0;i<int(codes.size());++i){
            int c=xml.getIntAttribute("ccMap"+String(i));
            codes[i]=(c>0&&c<=2048&&(c-1)%128<120)?c:0;
        }
    }
    struct UI final : MouseListener,private Timer {
        AudioProcessor& owner;
        DialLearn& map;
        std::map<Component*,int> knobs;
        Label info;
        TextButton cancel{"Cancel"},clear{"Unlearn"};
        int pressed=-1,armed=-1;
        bool ru=SystemStats::getUserLanguage().startsWithIgnoreCase("ru");
        UI(AudioProcessor& o,DialLearn& m):owner(o),map(m){
            info.setColour(Label::backgroundColourId,Colour(0xff252a40));
            info.setColour(Label::textColourId,Colour(0xff8cf4d6));
            info.setFont(FontOptions(15,Font::bold));
            if(ru){cancel.setButtonText(String::fromUTF8("Отмена"));clear.setButtonText(String::fromUTF8("Отвязать"));}
            cancel.onClick=[this]{finish();};
            clear.onClick=[this]{if(armed>=0)map.codes[armed]=0;finish();};
        }
        ~UI()override{
            stopTimer();map.target=-1;
            for(auto& k:knobs)k.first->removeMouseListener(this);
        }
        void bind(Slider& d,AudioProcessorParameter& p){
            knobs[&d]=p.getParameterIndex();
            d.addMouseListener(this,false);
            d.setTooltip(ru?String::fromUTF8("MIDI Learn · удерживайте 3 с"):"MIDI Learn · hold 3 s");
        }
        void mouseDown(const MouseEvent& e)override{
            if(armed>=0)finish();
            auto it=knobs.find(e.eventComponent);
            if(it==knobs.end())return;
            pressed=it->second;
            if(e.mods.isPopupMenu())arm();else startTimer(3000);
        }
        void mouseDrag(const MouseEvent& e)override{if(e.getDistanceFromDragStart()>4)release();}
        void mouseUp(const MouseEvent&)override{release();}
        void release(){pressed=-1;if(armed<0)stopTimer();}
        void arm(){
            if(pressed<0)return;
            armed=pressed;pressed=-1;
            auto& panel=*knobs.begin()->first->getParentComponent();
            int x=(panel.getWidth()-590)/2;
            info.setBounds(x,5,390,40);clear.setBounds(x+390,5,100,40);cancel.setBounds(x+490,5,100,40);
            for(Component* c:std::array<Component*,3>{&info,&clear,&cancel}){
                panel.addAndMakeVisible(c);c->toFront(false);
            }
            int code=map.codes[armed]-1;
            String title="MIDI Learn   "+owner.getParameters()[armed]->getName(24);
            if(code>=0)title+="   Ch "+String(code/128+1)+" CC "+String(code%128);
            info.setText(title+(ru?String::fromUTF8("   Жду CC…"):"   Move CC..."),dontSendNotification);
            clear.setEnabled(code>=0);
            map.target=armed;startTimer(40);
        }
        void finish(){
            stopTimer();map.target=-1;armed=pressed=-1;
            info.setVisible(false);cancel.setVisible(false);clear.setVisible(false);
            owner.updateHostDisplay(AudioProcessor::ChangeDetails{}.withNonParameterStateChanged(true));
        }
        void timerCallback()override{
            if(armed<0){arm();return;}
            if(map.target<0)finish();
        }
    };
};
