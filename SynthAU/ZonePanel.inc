struct ZonePanel : Component,private Timer {
    Instrument& s;
    String context,sample;
    struct Wave {std::shared_ptr<const CrawSynth::Sample> source;} wave;
    LearnButton load{"Load Sample"},clear{"Clear"},draw{"Draw"},all{"Layer"},fit{"Fit"};
    LearnButton tabs[8];
    struct ZoneSwitch : LearnButton {
        Colour accent;
        void paintButton(Graphics& g,bool hover,bool down)override{
            if(!getToggleState()){
                TextButton::paintButton(g,hover,down);
                return;
            }
            auto bounds=getLocalBounds().toFloat().reduced(1.5f);
            g.setColour(Colour(0xff101320).interpolatedWith(accent,down?.32f:hover?.22f:.14f));
            g.fillRoundedRectangle(bounds,6);
            g.setColour(accent);
            g.drawRoundedRectangle(bounds,6,3);
            g.setFont(FontOptions(14,Font::bold));
            g.drawText(getButtonText(),getLocalBounds(),Justification::centred);
        }
    } flags[3];
    ComboBox direction;
    Slider zoom{Slider::LinearHorizontal,Slider::NoTextBox};
    ScrollBar scroll{false};
    SynthPanel::Dial knobs[8][8],master[5];
    std::vector<std::unique_ptr<SliderParameterAttachment>> bindings;
    bool linked=false;
    int active=-1,drag=0,anchor=0,a=0,b=0,oldA=0,oldB=0;
    double origin=0,width=1;
    Path peaks;
    GrainFrame frame{};
    int stale=0;
    struct Playheads : Timer {
        ZonePanel& panel;
        explicit Playheads(ZonePanel& p):panel(p){startTimerHz(30);}
        void timerCallback()override{
            auto& s=panel.s;
            bool visible=panel.isShowing();
            s.watchGrains.store(visible,std::memory_order_relaxed);
            if(visible)panel.readGrains();
        }
    } playheads{*this};
    void readGrains(){
        int previous=frame.count;
        auto state=Ready;
        if(s.frameState.compare_exchange_strong(state,Reading)){
            frame=s.displayFrame;
            s.frameState.store(Empty);
            stale=0;
        }else if(++stale>=5)frame.count=0;
        if(frame.count||previous)repaint(18,65,W,185);
    }
    void paintGrains(Graphics& g){
        if(!frame.count||!wave.source||frame.frames!=int(wave.source->data.size()))return;
        // Coalesce only marks that land on the same pixel in the same zone.
        for(int j=0;j<frame.mix.count;++j){
            const auto& zone=frame.mix.zones[j];
            std::array<float,W> pixels{};
            for(int i=0;i<frame.count;i++){
                auto note=frame.notes[i];
                zone.grains(note.age,note.hz,[&](double pos,double u){
                    int x=int(std::floor(((zone.start+pos)/frame.frames-origin)*W/width));
                    if(isPositiveAndBelow(x,W))
                        pixels[x]=jmax(pixels[x],float(4*u*(1-u)));
                });
            }
            auto colour=tint(zone.index);
            for(int x=0;x<W;x++)if(pixels[x]>0){
                int cx=x+18;
                int y=201+6*zone.index;
                float light=pixels[x];
                g.setColour(Colours::black.withAlpha(.38f));
                g.fillRect(cx-1,66,3,133);
                g.setColour(colour.withAlpha(.48f+.52f*light));
                g.fillRect(cx,66,1,133);
                int top=68+zone.index*5;
                g.fillRect(cx-3,top,7,4);
                g.setColour(Colours::white);
                g.fillRect(cx-1,top,3,3);
                g.fillRect(cx-1,y,3,4);
            }
        }
    }
    Colour tint(int i)const{
        static constexpr uint32_t palette[]={0xff62f0ce,0xffae9aff,0xffffb360,0xff6bcaff,
            0xffff829e,0xffc4ed68,0xffed93ea,0xffffdf86};
        return Colour(palette[i]);
    }
    static constexpr int W=864;
    int pixel(int n)const{return 18+roundToInt((n/double(scale)-origin)*W/width);}
    int point(int x)const{return jlimit(0,scale,roundToInt((origin+width*(x-18)/W)*scale));}
    void updateWave(){
        peaks.clear();
        if(!wave.source)return;
        auto& d=wave.source->data;
        if(d.empty())return;
        for(int i=0;i<W;i++){
            auto index=[&](int k){return jlimit(0,int(d.size()),int((origin+width*k/W)*d.size()));};
            int lo=jmin(int(d.size()-1),index(i)),hi=jmax(lo+1,index(i+1));
            auto range=FloatVectorOperations::findMinAndMax(d.data()+lo,hi-lo);
            peaks.startNewSubPath(18+i,136-62*range.getEnd());
            peaks.lineTo(18+i,137-62*range.getStart());
        }
        repaint();
    }
    void view(double x,double span){
        width=span;origin=jlimit(0.,1-width,x);
        scroll.setCurrentRange(origin,width,dontSendNotification);
        updateWave();
    }
    struct Scroll : ScrollBar::Listener{
        ZonePanel& owner;
        Scroll(ZonePanel& o):owner(o){}
        void scrollBarMoved(ScrollBar*,double start)override{owner.view(start,owner.width);}
    } listener{*this};
    ZonePanel(Instrument& proc):s(proc){
        setSize(900,604);
        auto place=[this](Component& c,int x,int y,int w,int h=30){
            addAndMakeVisible(c);c.setBounds(x,y,w,h);
        };
        place(load,748,13,134);place(zoom,574,13,108);place(fit,686,13,54);
        place(scroll,18,252,W,12);
        scroll.setRangeLimits(0.,1.);scroll.addListener(&listener);
        zoom.setRange(1,128,.01);zoom.setSkewFactorFromMidPoint(8);
        zoom.onValueChange=[this]{double span=1/zoom.getValue();view(origin+(width-span)/2,span);};
        fit.onClick=[this]{zoom.setValue(1,sendNotificationSync);};
        for(int i=0;i<8;i++){
            auto& t=tabs[i];place(t,18+80*i,274,74,34);
            t.setColour(TextButton::textColourOnId,Colours::black);
            t.setColour(TextButton::buttonOnColourId,tint(i));
            t.setColour(TextButton::textColourOffId,tint(i));
            t.onClick=[this,i]{Instrument::set(s.selected,i+1);timerCallback();draw.setToggleState(true,dontSendNotification);};
        }
        place(draw,662,274,68,34);place(clear,736,274,66,34);place(all,808,274,74,34);
        draw.setClickingTogglesState(true);
        all.onClick=[this]{Instrument::set(s.layer,!s.layer->get());timerCallback();};
        clear.onClick=[this]{assign(0,0);Instrument::set(s.zones[active][Solo],0);timerCallback();};
        place(direction,18,324,144);
        direction.addItemList({"Forward","Backward","Ping-pong","Random","Freeze"},1);
        direction.onChange=[this]{Instrument::set(s.zones[active][Direction],direction.getSelectedItemIndex());};
        for(int i=0;i<3;i++){
            flags[i].accent=Colour(i==0?0xff64eaff:i==1?0xffff8189:0xffffda54);
            flags[i].setButtonText(i==0?"Reverse grain":i==1?"Mute":"Solo");
            place(flags[i],170+128*i,324,120);
            flags[i].onClick=[this,i]{auto p=s.zones[active][Reverse+i];Instrument::set(p,!p->get());timerCallback();};
        }
        timerCallback();startTimerHz(12);
    }
    ~ZonePanel()override{playheads.stopTimer();s.watchGrains=false;scroll.removeListener(&listener);}
    void connect(DialLearn::UI& ui){
        for(int i=0;i<8;i++)ui.bindButton(tabs[i],DialLearn::Tab+i);
        for(int i=0;i<3;i++)ui.bindButton(flags[i],DialLearn::Flag+i,[this]{return active;});
        ui.bindButton(all,DialLearn::Layer);ui.bindButton(draw,DialLearn::Draw);
        ui.bindButton(clear,DialLearn::Clear);ui.bindButton(fit,DialLearn::Fit);
        ui.bindButton(load,DialLearn::Load);
        auto bind=[&](auto& d,Param* p,String name,String unit,Colour colour,int x,int y){
            d.caption=name;d.unit=unit;d.accent=colour;addChildComponent(d);d.setBounds(x,y,102,96);
            ui.bind(d,*p);bindings.push_back(std::make_unique<SliderParameterAttachment>(*p,d,nullptr));
        };
        for(int i=0;i<8;i++)for(int j=0;j<8;j++)
            bind(knobs[i][j],s.zones[i][j],specs[j].name,specs[j].unit,tint(i),21+j*108,364);
        int i=0;
        for(auto p:{s.attack,s.decay,s.sustain,s.release,s.gain}){
            bind(master[i],p,p->getName(20).upToFirstOccurrenceOf(" ",false,false),
                 p==s.gain||p==s.sustain?"%":" ms",Colour(0xffb6b0ff),316+i*116,488);
            master[i++].setVisible(true);
        }
        timerCallback();
    }
    void timerCallback()override{
        int index=s.selected->get()-1;
        if(active!=index){active=index;drag=0;draw.setToggleState(false,dontSendNotification);}
        auto p=s.zones[active];
        for(int i=0;i<8;i++){
            auto& t=tabs[i];
            t.setButtonText(String(i+1)+(s.zones[i][End]->get()>s.zones[i][Begin]->get()?"   *":""));
            t.setToggleState(i==active,dontSendNotification);
            for(auto& k:knobs[i])k.setVisible(i==active);
        }
        if(!drag){a=p[Begin]->get();b=p[End]->get();}
        direction.setSelectedItemIndex(p[Direction]->get(),dontSendNotification);
        all.setToggleState(s.layer->get(),dontSendNotification);
        for(int i=0;i<3;i++)flags[i].setToggleState(p[Reverse+i]->get(),dontSendNotification);
        if(linked!=s.learn.follow.load()){linked=s.learn.follow;repaint(18,520,290,36);}
        repaint(0,50,900,310);
    }
    void assign(int lo,int hi){
        Instrument::set(s.zones[active][Begin],lo);Instrument::set(s.zones[active][End],hi);
    }
    void mouseDown(const MouseEvent& e)override{
        if(e.x<18||e.x>=882||e.y<66||e.y>=249)return;
        if(e.y>=201){Instrument::set(s.selected,1+(e.y-201)/6);timerCallback();return;}
        anchor=point(e.x);oldA=a;oldB=b;
        drag=draw.getToggleState()||b<=a?1:std::abs(pixel(a)-e.x)<10?2:
             std::abs(pixel(b)-e.x)<10?3:anchor>a&&anchor<b?4:1;
    }
    void mouseDrag(const MouseEvent& e)override{
        if(!drag)return;
        int n=point(e.x);
        if(drag==1){a=jmin(anchor,n);b=jmax(anchor,n);}
        if(drag==2)a=jmin(n,b-1);
        if(drag==3)b=jmax(n,a+1);
        if(drag==4){int delta=jlimit(-oldA,scale-oldB,n-anchor);a=oldA+delta;b=oldB+delta;}
        repaint();
    }
    void mouseUp(const MouseEvent& e)override{
        if(!drag)return;
        if(e.getDistanceFromDragStart()>2){
            mouseDrag(e);
            if(b>a&&wave.source&&double(b-a)*wave.source->data.size()>=scale)assign(a,b);
            draw.setToggleState(false,dontSendNotification);
        }
        drag=0;timerCallback();
    }
    void paint(Graphics& g)override{
        g.fillAll(Colour(0xff101320));
        auto accent=tint(active);
        auto label=[&](String text,int x,int y,int w,int h,Colour c,float size){
            g.setColour(c);g.setFont(FontOptions(size,Font::bold));g.drawText(text,x,y,w,h,Justification::centredLeft);
        };
        auto white=Colour(0xffedf0ff),grey=Colour(0xffa1adc6);
        label("GRANULAR   /   02",18,10,220,36,accent,22);
        label(sample,240,10,310,36,white,15);
        g.setColour(Colour(0xff1b2032));g.fillRoundedRectangle(12,57,876,195,8);
        {
            Graphics::ScopedSaveState clip(g);g.reduceClipRegion(18,65,W,185);
            g.setColour(white.withAlpha(.08f));for(int i=1;i<16;i++)g.fillRect(18+i*54,65,1,136);
            g.setColour(grey);g.strokePath(peaks,PathStrokeType(1));
            for(int i=0;i<8;i++){
                int x=pixel(i==active?a:s.zones[i][Begin]->get()),end=pixel(i==active?b:s.zones[i][End]->get());
                if(end<=x)continue;
                g.setColour(tint(i));g.fillRect(x,201+6*i,end-x,4);
                if(i!=active)continue;
                g.setColour(accent.withAlpha(.22f));g.fillRect(x,65,end-x,135);
                g.setColour(accent);
                for(int k:{x,end-2}){g.fillRect(k,65,2,135);g.fillRect(k-3,115,8,36);}
            }
            paintGrains(g);
        }
        auto time=[&](int n){return String(wave.source?wave.source->data.size()/double(wave.source->hz)*n/scale:0.,3);};
        label(b>a?time(a)+"  -  "+time(b)+" s    /    "+time(b-a)+" s":"Drag on waveform to assign",564,322,318,32,accent,15);
        g.setColour(Colour(0xff1c2134));g.fillRoundedRectangle(12,476,876,117,9);
        label("MASTER   /   ADSR",30,492,270,24,white,17);
        label(linked?"MIDI   /   Follow selected zone":"MIDI   /   Per zone",30,525,280,20,linked?accent:grey,13);
        label("MIDI Learn: hold a dial or button 3 s",30,549,280,20,grey,13);
    }
};
