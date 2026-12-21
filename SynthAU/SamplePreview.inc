// Lives inside the existing panel so standalone scaling also applies to the preview.
struct SamplePreview final : Component, private Timer, private ScrollBar::Listener {
    Instrument& processor;
    AudioFormatManager formats;
    AudioThumbnailCache cache{1};
    AudioThumbnail thumb{512,formats,cache};
    std::unique_ptr<AudioFormatReader> reader;
    File file;
    PanelButton play{"Play"},stop{"Stop"},loop{"Loop"},cancel{"Cancel"},all{"Load Entire File"},use{"Load Selection"};
    std::array<PanelButton*,6> controls(){return {&play,&stop,&loop,&cancel,&all,&use};}
    Slider zoom{Slider::LinearHorizontal,Slider::NoTextBox};
    ScrollBar scroll{false};
    Rectangle<int> plot{24,75,712,170};
    double total=0,start=0,end=0,offset=0,width=0,anchor=0,initial=0;
    int drag=0;
    String error;
    bool ru=SystemStats::getUserLanguage().startsWithIgnoreCase("ru");
    String tr(const char* r,const char* e)const{return String::fromUTF8(ru?r:e);}
    explicit SamplePreview(Instrument& p):processor(p){
        formats.registerBasicFormats();
        setOpaque(true);
        for(auto* b:{&play,&stop,&loop,&cancel,&all,&use}){
            addAndMakeVisible(b);b->setWantsKeyboardFocus(false);
            b->setColour(TextButton::buttonColourId,Colour(0xff303951));
            b->setColour(TextButton::buttonOnColourId,Colour(0xff63619b));
        }
        use.setColour(TextButton::buttonColourId,Colour(0xff6746aa));
        play.setButtonText(tr("Пуск","Play"));stop.setButtonText(tr("Стоп","Stop"));
        loop.setButtonText(tr("Цикл","Loop"));cancel.setButtonText(tr("Отмена","Cancel"));
        use.setButtonText(tr("Загрузить выделение","Load Selection"));
        all.setButtonText(tr("Загрузить целиком","Load Entire File"));
        loop.setClickingTogglesState(true);
        loop.onClick=[this]{processor.previewLoop=loop.getToggleState();};
        stop.onClick=[this]{silence();};
        cancel.onClick=[this]{dismiss();};
        play.onClick=[this]{load(false,true);};
        use.onClick=[this]{load(false,false);};
        all.onClick=[this]{load(true,false);};
        play.setBounds(24,308,82,36);stop.setBounds(112,308,82,36);loop.setBounds(200,308,82,36);
        cancel.setBounds(24,397,110,39);all.setBounds(314,397,198,39);use.setBounds(520,397,216,39);
        addAndMakeVisible(zoom);zoom.setBounds(508,308,228,36);
        zoom.onValueChange=[this]{
            width=total/zoom.getValue();
            offset=jlimit(0.,total-width,(start+end)*.5-width*.5);
            scroll.setCurrentRange(offset,width,dontSendNotification);repaint();
        };
        addAndMakeVisible(scroll);scroll.setBounds(24,252,712,14);
        scroll.setAutoHide(false);
        scroll.addListener(this);
    }
    void scrollBarMoved(ScrollBar*,double pos)override{offset=pos;repaint();}
    ~SamplePreview()override{scroll.removeListener(this);silence();}
    void silence(){processor.previewPlaying=false;}
    void dismiss(){
        silence();stopTimer();setVisible(false);thumb.clear();reader.reset();
        std::shared_ptr<const CrawSynth::Sample> old;
        ScopedLock guard(processor.getCallbackLock());old.swap(processor.preview);
    }
    void open(File f){
        file=f;reader.reset(formats.createReaderFor(file));error.clear();
        if(!reader||reader->numChannels<1||reader->numChannels>2||reader->lengthInSamples<256||
           !(reader->sampleRate>=8000&&reader->sampleRate<=192000)){
            AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"Granular",
                tr("Не удалось открыть файл. Нужен моно или стерео WAV / AIFF, 8–192 кГц.","Use mono or stereo WAV / AIFF, 8–192 kHz."));return;
        }
        width=total=reader->lengthInSamples/reader->sampleRate;
        offset=start=0;end=jmin(10.,total);
        if(total<=10&&load(true,false))return;
        zoom.setRange(1,jmax(2.,total*4));zoom.setValue(1,dontSendNotification);
        scroll.setRangeLimits(0,total);scroll.setCurrentRange(0,total,dontSendNotification);
        loop.setToggleState(processor.previewLoop.load(),dontSendNotification);
        thumb.setSource(new FileInputSource(file));setVisible(true);toFront(false);startTimerHz(24);
    }
    bool fits(double seconds)const{
        return std::llround(seconds*reader->sampleRate)<=(Slot::maxBytes-4096)/3;
    }
    bool load(bool whole,bool audition){
        silence();
        const auto hz=reader->sampleRate;
        int64 first=whole?0:std::llround(start*hz);
        int64 last=whole?reader->lengthInSamples:std::llround(end*hz);
        Slot next;next.mode=3;next.title=file.getFileNameWithoutExtension();
        MemoryBlock bytes;
        bool original=first==0&&last==reader->lengthInSamples&&file.getSize()<=Slot::maxBytes;
        error=tr("Не удалось прочитать сэмпл.","Could not read sample.");
        if(original){
            if(!file.loadFileAsData(bytes))return false;
        }else{
            if(last-first<256||!fits((last-first)/hz)){
                error=tr("Измените длину выделения. Минимум 256 кадров, максимум 32 МиБ.","Adjust selection length. Minimum 256 frames, maximum 32 MiB.");return false;
            }
            // Match the synth's mono downmix and save only the chosen frames.
            WavAudioFormat wav;
            std::unique_ptr<OutputStream> stream=std::make_unique<MemoryOutputStream>(bytes,false);
            auto writer=wav.createWriterFor(stream,AudioFormatWriterOptions{}.withSampleRate(hz).withNumChannels(1).withBitsPerSample(24));
            if(!writer)return false;
            AudioBuffer<float> block(2,8192);
            while(first<last){
                int n=int(jmin<int64>(8192,last-first));
                if(!reader->read(&block,0,n,first,true,true))return false;
                if(reader->numChannels==2){
                    block.addFrom(0,0,block,1,0,n);block.applyGain(0,0,n,.5f);
                }
                if(!writer->writeFromAudioSampleBuffer(block,0,n))return false;
                first+=n;
            }
        }
        if(!next.decode(bytes))return false;
        error.clear();
        if(audition){
            ScopedLock guard(processor.getCallbackLock());
            processor.preview.swap(next.source);processor.previewFrame=0;processor.previewProgress=0;
            processor.previewPlaying=true;
        }else{
            dismiss();
            {ScopedLock guard(processor.getCallbackLock());std::swap(processor.patch,next);}
            processor.updateHostDisplay(AudioProcessor::ChangeDetails{}.withNonParameterStateChanged(true));
        }
        return true;
    }
    double timeAt(int x)const{return jlimit(0.,total,offset+width*(x-plot.getX())/plot.getWidth());}
    int pixel(double t)const{return plot.getX()+roundToInt((t-offset)*plot.getWidth()/width);}
    void mouseDown(const MouseEvent& e)override{
        if(!plot.contains(e.getPosition()))return;
        silence();error.clear();anchor=timeAt(e.x);initial=start;
        int l=std::abs(e.x-pixel(start)),r=std::abs(e.x-pixel(end));
        drag=jmin(l,r)<=10?(l<r?1:2):anchor>start&&anchor<end?3:4;
        if(drag==4){double len=end-start;start=jlimit(0.,total-len,anchor-len*.5);end=start+len;}
        repaint();
    }
    void mouseDrag(const MouseEvent& e)override{
        if(!drag)return;
        double t=timeAt(e.x),minLen=256./reader->sampleRate;
        if(drag==1)start=jlimit(0.,end-minLen,t);
        if(drag==2)end=jlimit(start+minLen,total,t);
        if(drag==3){double len=end-start;start=jlimit(0.,total-len,initial+t-anchor);end=start+len;}
        if(drag==4&&std::abs(t-anchor)>=minLen){start=jmin(t,anchor);end=jmax(t,anchor);}
        repaint();
    }
    void mouseUp(const MouseEvent&)override{drag=0;}
    void timerCallback()override{repaint();}
    static String stamp(double t){
        auto ms=std::llround(t*1000);
        return String(ms/60000)+":"+String(ms/1000%60).paddedLeft('0',2)+"."+String(ms%1000).paddedLeft('0',3);
    }
    void paint(Graphics& g)override{
        if(!reader)return;
        Colour mint(0xff66ebcf),purple(0xffc5a2ff);
        g.fillAll(Colour(0xff151929));
        auto text=[&](String s,int x,int y,int w,Colour c,int size=15){
            g.setColour(c);g.setFont(FontOptions(float(size),Font::bold));
            g.drawText(s,x,y,w,26,Justification::centredLeft);
        };
        text(tr("Предпросмотр сэмпла","Sample Preview"),24,12,510,purple,21);
        text(file.getFileName(),24,41,560,Colours::white);
        text(stamp(total),615,41,120,mint);
        g.setColour(Colour(0xff0b1020));g.fillRect(plot);
        {
            Graphics::ScopedSaveState save(g);g.reduceClipRegion(plot);
            int a=pixel(start),b=pixel(end);
            g.setColour(purple.withAlpha(.22f));g.fillRect(a,75,b-a,170);
            g.setColour(Colour(0xff94a7c9));thumb.drawChannels(g,plot.reduced(0,7),offset,offset+width,1);
            for(int x:{a,b}){
                g.setColour(mint);g.fillRect(x-1,75,2,170);
                g.fillRoundedRectangle(float(x==a?x:x-8),139,8,42,3);
            }
            if(processor.previewPlaying){
                g.setColour(Colours::white);g.fillRect(pixel(start+(end-start)*processor.previewProgress.load()),75,2,170);
            }
        }
        text(tr("Начало   ","Start   ")+stamp(start),24,273,219,mint);
        text(tr("Конец   ","End   ")+stamp(end),270,273,216,mint);
        text(tr("Длина   ","Length   ")+stamp(end-start),514,273,222,purple);
        text(tr("Масштаб","Zoom"),426,313,82,Colours::white);
        text(error.isNotEmpty()?error:tr("Тяните за края или перемещайте выделение целиком.","Drag an edge to trim or move the selection from its centre."),24,355,709,error.isEmpty()?Colour(0xffadb9d2):Colour(0xffffad88),14);
    }
};
