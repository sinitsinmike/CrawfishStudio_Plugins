#pragma once
// Shared by the track editor and the three Audio Unit editors.
struct SynthPanel : Component {
    struct Dial : Slider {
        Colour accent;
        String caption,unit;
        bool power=false;
        Dial():Slider(RotaryHorizontalVerticalDrag,NoTextBox){
            setMouseDragSensitivity(160);
        }
        void paint(Graphics& g)override{
            auto r=getLocalBounds().toFloat();
            auto centre=r.getCentre();
            float radius=jmin(r.getWidth()*.36f,(r.getHeight()-44)*.5f);
            auto arc=[&](float angle,Colour colour){
                Path p;
                p.addCentredArc(centre.x,centre.y,radius,radius,0,-2.42f,angle,true);
                g.setColour(colour);
                g.strokePath(p,PathStrokeType(4,PathStrokeType::curved,PathStrokeType::rounded));
            };
            float theta=float(valueToProportionOfLength(getValue())*4.84-2.42);
            arc(2.42f,Colour(0xff424955));arc(theta,accent);
            g.setColour(Colour(isMouseOverOrDragging()?0xff454d59:0xff303742));
            g.fillEllipse(Rectangle<float>(2*radius-10,2*radius-10).withCentre(centre));
            g.setColour(Colours::white);
            g.drawLine({centre.getPointOnCircumference(radius*.36f,theta),centre.getPointOnCircumference(radius-8,theta)},2.5f);
            g.setFont(FontOptions(14,Font::bold));
            g.drawText(caption,r.removeFromTop(20),Justification::centred);
            g.setColour(accent);
            int val=int(getValue());
            String value=String(power?1<<val:val)+unit;
            if(caption=="Filter")value=StringArray{"Off","LP","HP","BP"}[jlimit(0,3,val)];
            if(caption=="LFO rate"||caption=="Q")value=String(val*.1,1)+unit;
            if(caption=="Detune")value=String(1+val*.001,3)+"x";
            g.drawText(value,r.removeFromBottom(21),Justification::centred);
        }
    };
    ComboBox bank;
    void setBank(const CrawSynth& w,const String& title){
        wave.source=w.source;sample=title;
        bank.changeItemText(17,title.isEmpty()?"User WAV":title);
        bank.setItemEnabled(17,w.source!=nullptr&&!title.isEmpty()&&title!="Factory / Tide");
        bank.setSelectedId(w.qt.bank+1,dontSendNotification);
        wave.qt.bank=w.qt.bank;repaint();
    }
    std::array<Dial,50> dials;
    #include "PraPanel.inc"
    int count=0,mode;
    Colour accent;
    TextButton load{"Load WAV"},close{String::fromUTF8("×")},assign;
    String context;
    CrawSynth wave;
    String sample;
    ComponentDragger dragger;
    ComponentBoundsConstrainer bounds;
    SynthPanel(int m,bool plugin):mode(m),accent(m==1?0xffffb461:m==2?0xff53dfcf:0xffc4a1ff){
        setOpaque(true);
        wave.mode=m;
        if(m==5){
            accent=Colour(0xff66e2ca);
            for(int i=0;i<17;i++)bank.addItem(QtPatch::names[i],i+1);
            bank.setSelectedId(15,dontSendNotification);
            bank.setColour(ComboBox::backgroundColourId,Colour(0xff283b43));
            bank.setColour(ComboBox::textColourId,accent);
            addAndMakeVisible(bank);addAndMakeVisible(load);
            for(auto& param:QtPatch::params)knob(param.name,param.unit,param.low,param.high,param.initial);
            dials[QtPatch::Frame].power=true;
        }else if(m==4){initPra();
        }else if(m==1){
            knob("Detune"," ct",0,50,7);knob("Pulse width"," %",10,90,50);
        }else{
            knob("Position"," %",0,100,25);
            if(m==2){
                knob("Scan"," / 8 s",0,16,2);
                knob("Frame","",6,11,8).power=true;
            }else{
                knob("Grain"," ms",10,500,80);knob("Spread"," %",0,100,20);
            }
            addAndMakeVisible(load);
        }
        if(plugin&&m>=4){knob("Level"," %",0,100,65);}else if(plugin){
            knob("Attack"," ms",1,2000,6);knob("Release"," ms",5,4000,140);knob("Level"," %",0,100,65);
        }else{
            addAndMakeVisible(close);addChildComponent(assign);
            bounds.setMinimumOnscreenAmounts(300,620,300,620);
        }
        for(auto* button:{&load,&assign,&close}){
            button->setColour(TextButton::buttonColourId,Colour(0xff343d48));
            button->setColour(TextButton::textColourOffId,accent);
        }
        setSize(660,m>=4?454:324);
    }
    Dial& knob(String label,String unit,int low,int high,int initial){
        auto& d=dials[count++];
        d.accent=accent;d.caption=label;d.unit=unit;
        d.setName(label);d.setTitle(label);d.setRange(low,high,1);
        d.setDoubleClickReturnValue(true,initial);d.setValue(initial,dontSendNotification);
        addAndMakeVisible(d);
        return d;
    }
    void mouseDown(const MouseEvent& e)override{
        if(close.isVisible())dragger.startDraggingComponent(this,e);
    }
    void mouseDrag(const MouseEvent& e)override{
        if(close.isVisible())dragger.dragComponent(this,e,&bounds);
    }
    void resized()override{
        auto r=getLocalBounds().reduced(16,10);
        auto bar=r.removeFromTop(36);
        if(close.isVisible())close.setBounds(bar.removeFromRight(32).reduced(0,2));
        if(assign.isVisible())assign.setBounds(bar.removeFromRight(145).reduced(4,2));
        if(mode==4){layoutPra();return;}
        if(mode!=1)load.setBounds(bar.removeFromRight(117).reduced(4,2));
        if(mode==5){
            bar.removeFromLeft(184);
            bank.setBounds(bar.reduced(5,2));
            for(int row=1;row>=0;--row){
                auto line=r.removeFromBottom(120);
                int n=row?count-5:5;
                line=line.withSizeKeepingCentre(jmin(line.getWidth(),n*126),120);
                for(int i=0;i<n;++i)dials[5*row+i].setBounds(line.removeFromLeft(line.getWidth()/(n-i)));
            }
            return;
        }
        auto controls=r.removeFromBottom(120);
        controls=controls.withSizeKeepingCentre(jmin(controls.getWidth(),count*152),120);
        for(int i=0;i<count;i++)dials[i].setBounds(controls.removeFromLeft(controls.getWidth()/(count-i)));
    }
    void updateWave(){
        int x=int(dials[0].getValue()),y=int(dials[1].getValue()),z=int(dials[2].getValue());
        if(mode==5){
            wave.qt.bank=jlimit(0,16,bank.getSelectedId()-1);
            for(int i=0;i<QtPatch::Count;i++)wave.qt.v[i]=int(dials[i].getValue());
            dials[QtPatch::Frame].setEnabled(wave.qt.bank==16);
            dials[QtPatch::Depth].setEnabled(wave.qt.bank>=4);
            dials[QtPatch::Speed].setEnabled(wave.qt.bank>=4);
        }else if(mode==4){for(int i=0;i<PraPatch::count;i++)wave.pra.current[i]=int(dials[i].getValue());}else if(mode==1){wave.detune=x;wave.width=y;}
        else{
            wave.position=x;
            if(mode==2){
                wave.scan=y;wave.frame=1<<z;
                if(wave.source)while(wave.frame>int(wave.source->data.size()))wave.frame/=2;
            }else{wave.duration=y;wave.spread=z;}
        }
        repaint();
    }
    void paint(Graphics& g)override{
        g.fillAll(Colour(0xff1b2028));
        g.setColour(accent);g.fillRect(0,0,getWidth(),3);
        g.setFont(FontOptions(23,Font::bold));
        g.drawText(mode==4?"PRA32-U":mode==5?"WavetableSynth":mode==1?"Analog":mode==2?"Wavetable":"Granular",20,10,184,36,Justification::centredLeft);
        g.setColour(Colour(0xffc0c8d4));g.setFont(FontOptions(14));
        if(mode!=5)g.drawText(context,209,10,176,36,Justification::centredLeft);
        if(mode==4){paintPra(g);return;}
        Rectangle<float> screen(16,54,float(getWidth()-32),float(getHeight()-(mode==5?316:196)));
        g.setColour(Colour(0xff0e141a));g.fillRoundedRectangle(screen,7);
        auto area=screen.reduced(14,8);
        g.setColour(accent);g.setFont(FontOptions(12,Font::bold));
        g.drawText(mode==4?"PRA32-U    /    48 kHz    /    Cutoff 0 = preset":mode==5?String("QT PY   /   RP2040       ")+context+"       "+String(wave.table().frames())+" waves    /    "+String(wave.table().length())+" samples":mode==1?"SAW   +   PULSE   +   SUB":sample,area.removeFromTop(17),Justification::centredLeft);
        area.reduce(0,5);
        g.setColour(accent.withAlpha(.11f));
        for(int i=0;i<=24;i++)g.drawVerticalLine(int(area.getX()+area.getWidth()*i/24),area.getY(),area.getBottom());
        for(int i=0;i<=4;i++)g.drawHorizontalLine(int(area.getY()+area.getHeight()*i/4),area.getX(),area.getRight());
        auto trace=[&](auto value,float opacity,float weight){
            Path p;
            for(int i=0;i<=600;i++){
                double u=i/600.;
                float x=area.getX()+float(u)*area.getWidth(),y=area.getCentreY()-float(value(u))*area.getHeight()*.47f;
                if(i)p.lineTo(x,y);else p.startNewSubPath(x,y);
            }
            g.setColour(accent.withAlpha(opacity));g.strokePath(p,PathStrokeType(weight,PathStrokeType::curved));
        };
        if(mode==5){
            auto t=wave.table();
            for(int i=0;i<=10;i++)trace([&](double u){return .58*t.read(u,i*.1)+.078*(i-5);},.19f,1);
            double pos=t.v[QtPatch::Mix]*.01;
            trace([&](double u){return .58*t.read(u,pos)+.78*(pos-.5);},1,2.4f);
        }else if(mode>=4){
            Hardware preview;
            preview.setup(mode,wave.preset,wave.amount);
            preview.midi(144,60,110);
            float y[601],r,peak=.0001f;
            for(int i=0;i<4800;++i)preview.tick(48000,y[0],r);
            for(auto& v:y){preview.tick(48000,v,r);peak=jmax(peak,std::abs(v));}
            trace([&](double u){return y[roundToInt(600*u)]/peak;},1,2);
        }else if(mode==1){
            trace([&](double u){return wave.render(.02+u*.02,200,48000);},1,2);
        }else if(wave.source){
            if(mode==2){
                auto w=wave;w.scan=0;
                for(int k=0;k<=8;k++){
                    w.position=k*100/8;
                    trace([&](double u){return .52*w.render(u*.009999,200,48000)+.10*(k-4);},.23f,1);
                }
                w.position=wave.position;
                trace([&](double u){return .52*w.render(u*.009999,200,48000)+.008*(w.position-50);},1,2);
            }else{
                auto& a=wave.source->data;
                trace([&](double u){return a[size_t(u*(a.size()-1))];},.55f,1.4f);
                for(int k=0;k<4;k++){
                    double start=CrawSynth::wrap((wave.position+wave.spread*sin(k*78.233+1.7))*.01);
                    double span=wave.duration*.001*wave.source->hz/a.size();
                    trace([&](double u){double x=CrawSynth::wrap(u-start)/span;return x<1?-.84*sin(x*3.14159265):0.;},.86f,1.6f);
                }
            }
        }
        g.setColour(Colour(0xff434c59));g.drawRect(getLocalBounds(),1);
    }
};
