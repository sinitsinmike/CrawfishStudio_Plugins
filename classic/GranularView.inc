    // Slow C4 preview. Runs only on the message thread, independently of audio playback.
    static constexpr int granularHeight=456;
    std::unique_ptr<Slider::ScopedDragNotification> scrub;
    std::weak_ptr<const CrawSynth::Sample> plotted;
    std::vector<std::pair<float,float>> extrema;
    double previewAge=0;
    bool russian=false;
    void localiseGranular(){
        russian=true;
        const char* names[]={"Позиция","Зерно","Разброс","Атака","Спад","Уровень","Затухание"};
        for(int i=0;i<7;i++){
            dials[i].caption=String::fromUTF8(names[i]);
            dials[i].setTitle(dials[i].caption);
            if(dials[i].unit==" ms")dials[i].unit=String::fromUTF8(" мс");
        }
    }
    Rectangle<int> scope()const{return {30,94,getWidth()-60,116};}
    void timerCallback()override{
        if(!isShowing()||!wave.source)return;
        previewAge+=.004;
        repaint(16,87,getWidth()-32,163);
    }
    void scrubAt(float x){
        const auto box=scope();
        dials[0].setValue(jlimit(0.,100.,100.*(x-box.getX())/box.getWidth()),sendNotificationSync);
    }
    void mouseUp(const MouseEvent&)override{scrub.reset();}
    void grainLayout(){
        const int half=getWidth()/2;
        const int n=count==8?4:3;
        for(int i=0;i<n;++i)
            dials[i==3?7:i].setBounds(20+i*(half-30)/n,303,(half-30)/n,132);
        for(int i=0;i<4;++i)dials[3+i].setBounds(half+10+i*(half-30)/4,303,(half-30)/4,132);
    }
    void paintGranular(Graphics& g){
        const int w=getWidth(),half=w/2;
        const Colour mint(0xff60ead2),ice(0xffeef0ff),soft(0xffa4afc8),ink(0xff0d1020);
        const Colour palette[]={mint,accent,Colour(0xffffb774),Colour(0xffff86b7)};
        auto label=[&](String s,int x,int y,int width,float size,Colour c,bool bold=false){
            g.setColour(c);g.setFont(FontOptions(size,bold?Font::bold:Font::plain));
            g.drawText(s,x,y,width,20,Justification::centredLeft);
        };
        g.fillAll(Colour(0xff141727));
        for(int i=0;i<7;i++){
            int h=6+int(21*std::pow(std::sin(.52*i),2));
            g.setColour(accent.interpolatedWith(mint,i/6.f));
            g.fillRoundedRectangle(19.f+4*i,28.f-h*.5f,2.7f,float(h),1.3f);
        }
        label("Crawfish",58,18,87,20,ice,true);
        label("Granular",146,18,96,20,accent,true);
        label(context,249,18,load.getX()-256,13,soft);
        auto card=[&](int x,int y,int width,int h,Colour c){
            g.setColour(c);g.fillRoundedRectangle(float(x),float(y),float(width),float(h),10);
            g.setColour(Colour(0xff34394f));g.drawRoundedRectangle(x+.5f,y+.5f,width-1.f,h-1.f,10,1);
        };
        card(16,55,w-32,193,ink);
        label(russian?String::fromUTF8("СЭМПЛ"):"SOURCE",30,65,58,12,mint,true);
        label(sample,96,64,w-323,15,ice,true);
        auto box=scope();
        if(wave.source&&!wave.source->data.empty()){
            const auto& data=wave.source->data;
            const int n=int(data.size()),cols=box.getWidth();
            double seconds=n/wave.source->hz;
            label(String(seconds,3)+(russian?String::fromUTF8(" с     /     "):" s     /     ")+String(wave.source->hz/1000.,1)+(russian?String::fromUTF8(" кГц"):" kHz"),w-182,65,162,13,soft);
            Graphics::ScopedSaveState save(g);
            g.reduceClipRegion(box);
            for(int i=0;i<=16;i++){
                g.setColour(Colour(i%4?0xff1a2032:0xff2a3046));
                g.drawVerticalLine(30+i*cols/16,94,210);
            }
            const float p=wave.position*.01f;
            const float cursor=30+(cols-1)*p;
            g.setColour(accent.withAlpha(.11f));
            for(int i=-1;i<=1;i++)
                g.fillRect(cursor+i*cols-cols*wave.spread*.01f,94.f,cols*wave.spread*.02f,116.f);
            g.setGradientFill(ColourGradient(accent,30,152,mint,float(w-30),152,false));
            if(plotted.lock()!=wave.source||int(extrema.size())!=cols){
                plotted=wave.source;
                extrema.resize(cols);
                for(int i=0;i<cols;i++){
                    int a=int(int64(i)*n/cols),b=jmax(a+1,int(int64(i+1)*n/cols));
                    auto peaks=std::minmax_element(data.begin()+a,data.begin()+b);
                    extrema[i]={*peaks.first,*peaks.second};
                }
            }
            for(int i=0;i<cols;i++)
                g.drawVerticalLine(30+i,128.5f-33*extrema[i].second,129.5f-33*extrema[i].first);
            g.setColour(Colour(0xff282e43));g.drawHorizontalLine(164,30,30+cols);
            double tick=previewAge*4000/wave.duration;
            for(int j=0;j<4;j++){
                double id=std::floor(tick)-j,u=(tick-id)*.25;
                double start=p+wave.spread*.01*std::sin(id*78.233+1.7);
                double span=wave.duration*.001/seconds;
                float px=30+float(CrawSynth::wrap(start+span*u)*cols);
                float y=171.f+10*j,energy=float(std::pow(std::sin(u*3.14159265),2));
                auto c=palette[j];
                g.setColour(c.withAlpha(.42f));
                float a=float(CrawSynth::wrap(start)*cols),length=float(jmin(1.,span)*cols);
                g.fillRect(30+a,y-1,length,2.f);
                if(a+length>cols)g.fillRect(30.f,y-1,a+length-cols,2.f);
                g.setColour(c.withAlpha(.08f+.16f*energy));g.fillEllipse(px-8,y-8,16,16);
                g.setColour(c);g.fillEllipse(px-2-energy,y-2-energy,4+2*energy,4+2*energy);
            }
            g.setColour(ice);
            g.drawVerticalLine(int(cursor),94,210);
            Path marker;marker.addTriangle(cursor-6,94,cursor+6,94,cursor,101);g.fillPath(marker);
        }
        label(russian?String::fromUTF8("C4   /   ПРЕДПРОСМОТР"):"C4   /   GRAIN PREVIEW",30,218,162,12,soft,true);
        label(String(wave.duration)+(russian?String::fromUTF8(" мс   ×  4"):String::fromUTF8(" ms   ×  4")),198,218,123,13,accent,true);
        label(russian?String::fromUTF8("Выберите позицию на волне"):"Drag waveform to set position",w-220,218,205,13,soft);
        card(16,260,half-22,182,Colour(0xff1d2135));
        card(half+6,260,half-22,182,Colour(0xff1b2532));
        label(russian?String::fromUTF8("ГРАНУЛЫ"):"GRAIN ENGINE",32,273,135,13,accent,true);
        label(russian?String::fromUTF8("ОГИБАЮЩАЯ"):"ENVELOPE",half+21,273,100,13,mint,true);
        float x=half+116.f,end=w-34.f;
        float a=x+12+44*std::sqrt(wave.attackMs/2000.f);
        float d=a+12+44*std::sqrt(wave.decayMs/3000.f);
        float y=296-wave.sustainPct*.25f,r=end-12-44*std::sqrt(wave.releaseMs/4000.f);
        Path line;line.startNewSubPath(x,296);line.lineTo(a,271);line.lineTo(d,y);line.lineTo(r,y);line.lineTo(end,296);
        g.setColour(mint);g.strokePath(line,PathStrokeType(1.7f));
        line.closeSubPath();g.setColour(mint.withAlpha(.12f));g.fillPath(line);
        g.setColour(mint);
        for(auto point:{Point<float>(a,271),Point<float>(d,y),Point<float>(r,y)})
            g.fillEllipse(point.x-2,point.y-2,4,4);
    }
