#pragma once
// Shared by the track editor and the three Audio Unit editors.
struct SynthPanel : Component, private Timer {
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
            g.drawText(String(power?1<<val:val)+unit,r.removeFromBottom(21),Justification::centred);
        }
    };
    std::array<Dial,9> dials;
    std::array<ComboBox,3> shapes;
    static String oscLabel(int i){return i==0?"OSC 1":i==1?"OSC 2":"SUB";}
    int count=0,mode,envStart=0;
    Colour accent;
    TextButton load{"Load WAV"},close{String::fromUTF8("×")},assign;
    String context;
    CrawSynth wave;
    String sample;
    #include "GranularView.inc"
    ComponentDragger dragger;
    ComponentBoundsConstrainer bounds;
    SynthPanel(int m,bool plugin):mode(m),accent(m==1?0xffffb461:m==2?0xff53dfcf:0xffc4a1ff){
        setOpaque(true);
        wave.mode=m;
        if(m==1){
            for(int i=0;i<3;i++){
                auto& box=shapes[i];
                box.addItemList({"Saw","Pulse","Sine","Triangle"},1);
                box.setSelectedItemIndex(wave.shape[i],dontSendNotification);
                box.setTitle(oscLabel(i)+" waveform");
                box.setColour(ComboBox::backgroundColourId,Colour(0xff28313c));
                box.setColour(ComboBox::outlineColourId,Colour(0xff46505b));
                box.setColour(ComboBox::arrowColourId,accent);
                box.setColour(ComboBox::textColourId,Colours::white);
                addAndMakeVisible(box);
                knob(oscLabel(i)+" Tune"," ct",-50,50,i==1?7:0);
            }
            knob("Pulse width"," %",10,90,50);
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
        envStart=count;
        knob("Attack"," ms",1,2000,6);
        knob("Decay"," ms",1,3000,180);
        knob("Sustain"," %",0,100,100);
        knob("Release"," ms",5,4000,plugin?140:25);
        if(plugin)knob("Level"," %",0,100,65);
        else{
            addAndMakeVisible(close);addChildComponent(assign);
            bounds.setMinimumOnscreenAmounts(300,620,300,620);
        }
        for(auto* button:{&load,&assign,&close}){
            button->setColour(TextButton::buttonColourId,Colour(0xff343d48));
            button->setColour(TextButton::textColourOffId,accent);
        }
        if(m==3){
            for(int i=3;i<7;i++)dials[i].accent=Colour(0xff60ead2);
            if(plugin)dials[7].accent=Colour(0xffffb774);
            load.setButtonText("Load WAV / AIF");
            load.setColour(TextButton::buttonColourId,Colour(0xff433667));
            load.setColour(TextButton::textColourOffId,Colours::white);
            setSize(760,granularHeight);
            startTimerHz(25);
        }else setSize(660,324);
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
        if(mode==3&&scope().contains(e.getPosition())){
            scrub=std::make_unique<Slider::ScopedDragNotification>(dials[0]);
            scrubAt(e.position.x);return;
        }
        if(close.isVisible())dragger.startDraggingComponent(this,e);
    }
    void mouseDrag(const MouseEvent& e)override{
        if(scrub){scrubAt(e.position.x);return;}
        if(close.isVisible())dragger.dragComponent(this,e,&bounds);
    }
    void resized()override{
        auto r=getLocalBounds().reduced(16,10);
        auto bar=r.removeFromTop(36);
        if(close.isVisible())close.setBounds(bar.removeFromRight(32).reduced(0,2));
        if(assign.isVisible())assign.setBounds(bar.removeFromRight(145).reduced(4,2));
        if(mode!=1)load.setBounds(bar.removeFromRight(mode==3?164:100).reduced(4,2));
        if(mode==3){grainLayout();return;}
        if(mode==1)for(int i=0;i<3;i++){
            int w=(getWidth()-32)/3;
            shapes[i].setBounds(16+i*w+66,61,w-76,30);
        }
        auto controls=r.removeFromBottom(106);
        auto env=controls.removeFromRight(300);
        for(int i=0;i<4;i++)dials[envStart+i].setBounds(env.removeFromLeft(75));
        controls.removeFromRight(10);
        int sources=count-4;
        for(int i=0;i<sources;i++){
            auto& dial=dials[i<envStart?i:count-1];
            if(mode==1)dial.caption=i<3?oscLabel(i):i==3?"Width":"Level";
            dial.setBounds(controls.removeFromLeft(controls.getWidth()/(sources-i)));
        }
    }
    void updateWave(){
        wave.attackMs=int(dials[envStart].getValue());
        wave.decayMs=int(dials[envStart+1].getValue());
        wave.sustainPct=int(dials[envStart+2].getValue());
        wave.releaseMs=int(dials[envStart+3].getValue());
        int x=int(dials[0].getValue()),y=int(dials[1].getValue()),z=int(dials[2].getValue());
        if(mode==1){
            wave.firstTune=x;wave.detune=y;wave.subTune=z;wave.width=int(dials[3].getValue());
            for(int i=0;i<3;i++)wave.shape[i]=shapes[i].getSelectedItemIndex();
        }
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
        if(mode==3){paintGranular(g);return;}
        g.fillAll(Colour(0xff1b2028));
        g.setColour(accent);g.fillRect(0,0,getWidth(),3);
        g.setFont(FontOptions(23,Font::bold));
        g.drawText(mode==1?"Analog":mode==2?"Wavetable":"Granular",20,10,140,36,Justification::centredLeft);
        g.setColour(Colour(0xffc0c8d4));g.setFont(FontOptions(14));
        g.drawText(context,160,10,200,36,Justification::centredLeft);
        float split=float(getWidth()-321),y=float(getHeight()-154);
        g.setColour(accent.withAlpha(.08f));
        g.fillRoundedRectangle(split+4,y,297,148,8);
        g.setColour(accent);g.setFont(FontOptions(13,Font::bold));
        g.drawText("ADSR",int(split)+14,int(y),44,36,Justification::centredLeft);
        g.drawText(mode==1?"OSCILLATOR TUNING    /    PULSE WIDTH":"SOURCE",20,int(y),290,36,Justification::centredLeft);
        float x=split+66;
        float a=14+48*std::sqrt(wave.attackMs/2000.f);
        float d=14+48*std::sqrt(wave.decayMs/3000.f);
        float r=14+48*std::sqrt(wave.releaseMs/4000.f);
        float s=y+30-wave.sustainPct*.23f;
        Path line;
        line.startNewSubPath(x,y+30);line.lineTo(x+a,y+7);line.lineTo(x+a+d,s);
        line.lineTo(split+289-r,s);line.lineTo(split+289,y+30);
        g.strokePath(line,PathStrokeType(1.8f));
        for(auto p:{Point<float>(x+a,y+7),Point<float>(x+a+d,s),Point<float>(split+289-r,s)})
            g.fillEllipse(p.x-2.5f,p.y-2.5f,5,5);
        Rectangle<float> screen(16,54,float(getWidth()-32),float(getHeight()-214));
        g.setColour(Colour(0xff0e141a));g.fillRoundedRectangle(screen,7);
        auto area=screen.reduced(14,8);
        g.setColour(accent);g.setFont(FontOptions(12,Font::bold));
        if(mode==1){
            int w=(getWidth()-32)/3;
            for(int i=0;i<3;i++){
                int left=16+i*w;
                g.setColour(accent);g.setFont(FontOptions(14,Font::bold));
                g.drawText(oscLabel(i),left+10,61,54,30,Justification::centredLeft);
                auto plot=Rectangle<float>(left+10,98,w-20,screen.getBottom()-107);
                g.setColour(accent.withAlpha(.15f));
                if(i)g.drawVerticalLine(left,61,screen.getBottom()-7);
                for(int n=0;n<=8;n++)g.drawVerticalLine(int(plot.getX()+plot.getWidth()*n/8),plot.getY(),plot.getBottom());
                for(int n=0;n<=4;n++)g.drawHorizontalLine(int(plot.getY()+plot.getHeight()*n/4),plot.getX(),plot.getRight());
                Path p;
                for(int n=0;n<=400;n++){
                    float x=plot.getX()+plot.getWidth()*n/400;
                    double value=wave.oscillator(i,.01+.02*n/400,200,48000);
                    float y=plot.getCentreY()-float(value)*plot.getHeight()*(wave.shape[i]==CrawSynth::Pulse?.255f:.445f);
                    if(n)p.lineTo(x,y);else p.startNewSubPath(x,y);
                }
                g.setColour(accent);g.strokePath(p,PathStrokeType(2,PathStrokeType::curved));
            }
            return;
        }
        g.drawText(sample,area.removeFromTop(17),Justification::centredLeft);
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
        if(wave.source){
            if(mode==2){
                auto w=wave;w.scan=0;
                for(int k=0;k<=8;k++){
                    w.position=k*100/8;
                    trace([&](double u){return .52*w.render(u*.009999,200,48000)+.10*(k-4);},.23f,1);
                }
                w.position=wave.position;
                trace([&](double u){return .52*w.render(u*.009999,200,48000)+.008*(w.position-50);},1,2);
            }
        }
        g.setColour(Colour(0xff434c59));g.drawRect(getLocalBounds(),1);
    }
};
