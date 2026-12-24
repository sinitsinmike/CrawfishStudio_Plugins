#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace crawscope {
using namespace juce;

// One audio writer, one editor reader. Only a bounded copy runs on the audio thread.
struct Probe {
    static constexpr int capacity=32768;
    AbstractFifo fifo{capacity};
    AudioBuffer<float> data{2,capacity};
    std::atomic<bool> watching{false};
    std::atomic<int> rate{48000},timeIndex{2},gainIndex{2},channel{0};
    std::atomic<bool> trigger{true},ru{SystemStats::getUserLanguage().startsWithIgnoreCase("ru")};
    void capture(const AudioBuffer<float>& audio){
        if(!watching.load(std::memory_order_relaxed)||!audio.getNumChannels())return;
        int a,n,b,m;
        fifo.prepareToWrite(audio.getNumSamples(),a,n,b,m);
        for(int c=0;c<2;c++){
            auto* src=audio.getReadPointer(jmin(c,audio.getNumChannels()-1));
            if(n)data.copyFrom(c,a,src,n);
            if(m)data.copyFrom(c,b,src+n,m);
        }
        fifo.finishedWrite(n+m);
    }
    void discard(){fifo.finishedRead(fifo.getNumReady());}
};

struct Display final : Component,private Timer {
    Probe& probe;
    static constexpr int length=65536;
    AudioBuffer<float> history{2,length};
    int cursor=0,available=0,hz=48000;
    bool frozen=false,live=false;
    inline static constexpr float times[]={.5f,1,2,5,10,20};
    inline static constexpr float gains[]={.25f,.5f,1,2,4,8,16};
    ComboBox time,gain,channel;
    TextButton trigger,freeze,lang;
    std::function<void()> changed;
    String tr(const char* r,const char* e)const{return String::fromUTF8(probe.ru?r:e);}
    explicit Display(Probe& p):probe(p){
        setOpaque(true);
        for(auto* box:{&time,&gain,&channel}){
            addAndMakeVisible(box);
            box->setColour(ComboBox::backgroundColourId,Colour(0xff202d3c));
            box->setColour(ComboBox::outlineColourId,Colour(0xff415268));
        }
        for(auto* btn:{&trigger,&freeze,&lang}){
            addAndMakeVisible(btn);
            btn->setColour(TextButton::buttonColourId,Colour(0xff223244));
            btn->setColour(TextButton::buttonOnColourId,Colour(0xff64e6cb));
            btn->setColour(TextButton::textColourOnId,Colour(0xff101921));
        }
        freeze.setColour(TextButton::buttonOnColourId,Colour(0xffffbf65));
        time.onChange=[this]{probe.timeIndex=time.getSelectedItemIndex();notify();};
        gain.onChange=[this]{probe.gainIndex=gain.getSelectedItemIndex();notify();};
        channel.onChange=[this]{probe.channel=channel.getSelectedItemIndex();notify();};
        trigger.onClick=[this]{probe.trigger=!probe.trigger;sync();notify();};
        freeze.onClick=[this]{frozen=!frozen;watch(live);sync();};
        lang.onClick=[this]{probe.ru=!probe.ru;sync();notify();};
        setSize(740,420);sync();startTimerHz(30);
    }
    ~Display()override{stopTimer();watch(false);}
    void notify(){repaint();if(changed)changed();}
    void watch(bool on){
        live=on;probe.watching=on&&!frozen;
        if(!probe.watching)probe.discard();
    }
    void visibilityChanged()override{watch(isShowing());}
    void sync(){
        if(lang.getButtonText()!=(probe.ru?"EN":"RU")){
            lang.setButtonText(probe.ru?"EN":"RU");
            time.clear(dontSendNotification);gain.clear(dontSendNotification);channel.clear(dontSendNotification);
            for(float v:times)time.addItem(String(v)+tr(" мс"," ms"),time.getNumItems()+1);
            for(float v:gains)gain.addItem(String(v)+"x",gain.getNumItems()+1);
            channel.addItem(tr("Левый","Left"),1);channel.addItem(tr("Правый","Right"),2);
            trigger.setButtonText(tr("Триггер","Trigger"));
            freeze.setButtonText(tr("Стоп-кадр","Freeze"));
        }
        time.setSelectedItemIndex(probe.timeIndex,dontSendNotification);
        gain.setSelectedItemIndex(probe.gainIndex,dontSendNotification);
        channel.setSelectedItemIndex(probe.channel,dontSendNotification);
        trigger.setToggleState(probe.trigger,dontSendNotification);
        freeze.setToggleState(frozen,dontSendNotification);
        repaint();
    }
    void pull(){
        if(frozen)return;
        if(hz!=probe.rate){available=cursor=0;hz=probe.rate;}
        int a,n,b,m;
        probe.fifo.prepareToRead(Probe::capacity,a,n,b,m);
        auto append=[&](int offset,int count){
            int first=jmin(count,length-cursor);
            for(int c=0;c<2;c++){
                if(first)history.copyFrom(c,cursor,probe.data,c,offset,first);
                if(count>first)history.copyFrom(c,0,probe.data,c,offset+first,count-first);
            }
            cursor=(cursor+count)%length;available=jmin(length,available+count);
        };
        append(a,n);append(b,m);
        probe.fifo.finishedRead(n+m);
        if(n+m)repaint();
    }
    void timerCallback()override{
        if(isShowing()!=live)watch(isShowing());
        if(!live)return;
        if(trigger.getToggleState()!=probe.trigger||time.getSelectedItemIndex()!=probe.timeIndex||
           gain.getSelectedItemIndex()!=probe.gainIndex||channel.getSelectedItemIndex()!=probe.channel||
           (lang.getButtonText()=="EN")!=probe.ru)sync();
        pull();
    }
    void resized()override{
        int w=getWidth();
        lang.setBounds(w-72,12,54,28);
        auto controls=Rectangle<int>(14,getHeight()-49,w-28,33);
        for(Component* c:std::array<Component*,5>{&time,&gain,&channel,&trigger,&freeze})
            c->setBounds(controls.removeFromLeft((w-28)/5).reduced(4,0));
    }
    float at(int ch,int relative)const{
        if(relative< -available||relative>=0)return 0;
        auto v=history.getSample(ch,(cursor+length+relative)%length);
        return std::isfinite(v)?v:0.f;
    }
    int firstSample(int ch,int span)const{
        if(probe.trigger){
            for(int i=-span;i>jmax(-available,-span-hz/20);--i)
                if(at(ch,i-1)<=0&&at(ch,i)>0)return i;
        }
        return -span;
    }
    void paint(Graphics& g)override{
        g.fillAll(Colour(0xff111924));
        auto mint=Colour(0xff64e6cb),muted=Colour(0xffa6bcd1);
        auto label=[&](String text,int x,int y,int w,int size,Colour col){
            g.setColour(col);g.setFont(FontOptions(float(size),Font::bold));
            g.drawText(text,x,y,w,24,Justification::centredLeft);
        };
        label("CRAWFISH",18,14,120,19,Colours::white);
        label("SCOPE",132,14,85,19,mint);
        label(frozen?tr("ПАУЗА","FROZEN"):String(hz)+tr(" Гц"," Hz"),getWidth()-165,14,92,14,frozen?Colour(0xffffbf65):muted);
        auto plot=Rectangle<int>(18,52,getWidth()-36,getHeight()-138);
        g.setColour(Colour(0xff081117));g.fillRoundedRectangle(plot.toFloat(),7);
        auto r=plot.reduced(10);
        for(int i=0;i<=10;i++){
            g.setColour(Colour(i==5?0xff344b58:0xff1b303b));
            g.drawVerticalLine(r.getX()+i*r.getWidth()/10,r.getY(),r.getBottom());
        }
        for(int i=0;i<=8;i++){
            g.setColour(Colour(i==4?0xff496874:0xff1b303b));
            g.drawHorizontalLine(r.getY()+i*r.getHeight()/8,r.getX(),r.getRight());
        }
        int channelIndex=probe.channel;
        int span=jlimit(2,length-1,roundToInt(hz*times[probe.timeIndex]*.01));
        int start=firstSample(channelIndex,span);
        float scale=gains[probe.gainIndex]*r.getHeight()*.5f;
        auto y=[&](float v){return r.getCentreY()-jlimit(-.5f*r.getHeight(),.5f*r.getHeight(),v*scale);};
        Path line;
        for(int x=0;x<r.getWidth();++x){
            int a=x*span/r.getWidth(),b=(x+1)*span/r.getWidth();
            float lo=at(channelIndex,start+a),hi=lo;
            for(int j=a+1;j<b;j++){
                float v=at(channelIndex,start+j);lo=jmin(lo,v);hi=jmax(hi,v);
            }
            float px=float(r.getX()+x);
            if(!x)line.startNewSubPath(px,y(hi));else line.lineTo(px,y(hi));
            if(lo<hi)line.lineTo(px,y(lo));
        }
        g.setColour(mint.withAlpha(.15f));g.strokePath(line,PathStrokeType(4));
        g.setColour(mint);g.strokePath(line,PathStrokeType(1.5f));
        for(int i=0;i<3;++i)label(i==0?tr("Время/дел.","Time/div"):i==1?tr("Усиление","Gain"):tr("Канал","Channel"),
            20+i*(getWidth()-28)/5,getHeight()-76,(getWidth()-28)/5,14,muted);
    }
};
}
