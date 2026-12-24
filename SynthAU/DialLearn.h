#pragma once
// Per-instance channel + CC assignments. Zero means unassigned.
struct DialLearn {
#ifdef GRANULAR_V2
    enum {Tab=128,Layer=136,Flag=137,Fit=161,Draw,Clear,Load,Full,Preview,Count=Preview+6};
    std::atomic<unsigned> pending{0};
    std::atomic<bool> editorOpen{false};
    std::array<bool,2049> held{};
    #include "ZoneMapping.inc"
#elif ENGINE == 4
    #include "PraMapping.inc"
#else
    std::array<std::atomic<int>,128> codes{};
#endif
    std::atomic<int> target{-1};
    static File folder(){
        return File::getSpecialLocation(File::userDocumentsDirectory)
            .getChildFile("Crawfish Studio/MIDI Maps").getChildFile(JucePlugin_Name);
    }
    static File defaults(){return folder().getChildFile("Default.midimap");}
    DialLearn(){
        for(auto& c:codes)c=0;
        if(defaults().existsAsFile())loadProfile(defaults());
    }
    bool saveProfile(File file)const{
        XmlElement root("CrawfishMidiMap");
        root.setAttribute("instrument",JucePlugin_Name);
        root.setAttribute("version",1);
        write(root);
        return file.getParentDirectory().createDirectory().wasOk()&&root.writeTo(file);
    }
    bool loadProfile(File file){
        if(file.getSize()>65536)return false;
        auto root=XmlDocument::parse(file);
        if(!root||!root->hasTagName("CrawfishMidiMap")||
           root->getStringAttribute("instrument")!=JucePlugin_Name||
           root->getIntAttribute("version")!=1)return false;
        std::array<int,4097> used{};
        for(int i=0;i<root->getNumAttributes();++i){
            String attr=root->getAttributeName(i);
            if(attr=="version"||attr=="instrument")continue;
#if ENGINE == 4
            if(attr=="followScreen"||attr=="followReady")continue;
#endif
#ifdef GRANULAR_V2
            if(attr=="followZone"||attr=="followReady")continue;
#endif
            int id=attr.substring(5).getIntValue(),c=root->getIntAttribute(attr);
            bool button=false;
#ifdef GRANULAR_V2
            button=buttonId(id);
#endif
#if defined(GRANULAR_V2) || ENGINE == 4
            int mask=id>=Shared?2:individual(id)?1:3;
#else
            int mask=3;
#endif
            if(attr!="ccMap"+String(id)||!isPositiveAndBelow(id,int(codes.size()))||
               c<1||c>(button?4096:2048)||(c<=2048&&(c-1)%128>=120)||(used[c]&mask))return false;
            used[c]|=mask;
        }
        read(*root);return true;
    }
    bool mapped(int key)const{
#if defined(GRANULAR_V2) || ENGINE == 4
        bool linked=follow;
        for(int id=0;id<Slots;++id)if(enabled(id,linked)&&codes[id]==key)return true;
#else
        for(auto& c:codes)if(c.load()==key)return true;
#endif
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
#ifdef GRANULAR_V2
        xml.setAttribute("followZone",follow.load());
#elif ENGINE == 4
        xml.setAttribute("followScreen",follow.load());
#endif
#if defined(GRANULAR_V2) || ENGINE == 4
        xml.setAttribute("followReady",initialised.load());
#endif
        for(int i=0;i<int(codes.size());++i)
            if(int c=codes[i])xml.setAttribute("ccMap"+String(i),c);
    }
    void read(const XmlElement& xml){
#ifdef GRANULAR_V2
        follow=xml.getBoolAttribute("followZone");
#elif ENGINE == 4
        follow=xml.getBoolAttribute("followScreen");
#endif
#if defined(GRANULAR_V2) || ENGINE == 4
        initialised=follow.load()||xml.getBoolAttribute("followReady");
#endif
        target=-1;
        for(int i=0;i<int(codes.size());++i){
            int c=xml.getIntAttribute("ccMap"+String(i));
#ifdef GRANULAR_V2
            if(buttonId(i)&&c>2048&&c<=4096){codes[i]=c;continue;}
#endif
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
#ifdef GRANULAR_V2
        void bindButton(LearnButton& b,int id,std::function<int()> zone={}){
            b.onLearn=[this,id,zone,label=b.getButtonText()]{
                finish();
                pressed=id+(zone?3*zone():0);
                arm(id>=Tab&&id<Layer?"Zone "+String(id-Tab+1):
                    (zone?"Z"+String(zone()+1)+" ":String())+label);
            };
            b.setTooltip("MIDI Learn: hold 3 s / right-click");
        }
#endif
        void arm(String name={}){
            if(pressed<0)return;
            armed=pressed;pressed=-1;
            auto& panel=*knobs.begin()->first->getParentComponent();
            int x=(panel.getWidth()-590)/2;
            info.setBounds(x,5,390,40);clear.setBounds(x+390,5,100,40);cancel.setBounds(x+490,5,100,40);
            for(Component* c:std::array<Component*,3>{&info,&clear,&cancel}){
                panel.addAndMakeVisible(c);c->toFront(false);
            }
#ifdef GRANULAR_V2
            armed=map.slot(armed);
            if(armed>=Shared)name=(ru?String::fromUTF8("Зона • "):String("Active / "))+sharedName(armed);
            bool button=buttonId(armed);
#elif ENGINE == 4
            armed=map.slot(armed);
            if(map.follow&&armed==Level)name=ru?String::fromUTF8("Ручка 4 / Level"):"Knob 4 / Level";
            if(armed>=Shared)name=(ru?String::fromUTF8("Ручка "):String("Knob "))+String(armed-Shared+1);
            bool button=false;
#else
            bool button=name.isNotEmpty();
#endif
            int code=map.codes[armed]-1;
            String title="MIDI Learn   "+(name.isNotEmpty()?name:owner.getParameters()[armed]->getName(24));
            if(code>=0)title+="   Ch "+String((code%2048)/128+1)+(code>=2048?" Note ":" CC ")+String(code%128);
            info.setText(title+(button?"   Note / CC...":(ru?String::fromUTF8("   Жду CC…"):"   Move CC...")),dontSendNotification);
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
