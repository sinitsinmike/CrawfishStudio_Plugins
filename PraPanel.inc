    std::array<TextButton,18> pages;
    ComboBox programs,storeTo;
    TextButton write{"Store"},recall{"Recall"};
    int page=0;
    std::function<void(int)> onPage;
    std::function<void()> onProgram;
    void showPage(int n){
        page=n;
        if(onPage)onPage(page);
        for(int i=0;i<18;i++)pages[i].setToggleState(i==page,dontSendNotification);
        for(int i=0;i<PraPatch::count;i++)dials[i].setVisible(PraPatch::params[i].page==page);
        resized();repaint();
    }
    void loadPra(const PraPatch& p,NotificationType notify=dontSendNotification){
        wave.pra=p;
        programs.setSelectedId(p.selected+1,dontSendNotification);
        for(int i=0;i<PraPatch::count;i++){
            dials[i].setDoubleClickReturnValue(true,p.selected<8?PraPatch::params[i].initial[p.selected]:p.users[p.selected-8][i]);
            dials[i].setValue(p.current[i],notify);
        }
        repaint();
    }
    void initPra(){
        accent=Colour(0xffffb261);
        for(int i=0;i<18;i++){
            auto& b=pages[i];addAndMakeVisible(b);
            b.setButtonText(String(PraPatch::pages[i]));
            b.setColour(TextButton::buttonColourId,Colour(0xff303946));
            b.setColour(TextButton::buttonOnColourId,accent);
            b.setColour(TextButton::textColourOnId,Colour(0xff1a2028));
            b.onClick=[this,i]{showPage(i);};
        }
        for(int i=0;i<16;i++)programs.addItem(String(i<8?"Factory ":"User ")+String(i),i+1);
        for(int i=0;i<8;i++)storeTo.addItem("User "+String(i+8),i+1);
        programs.setSelectedId(1,dontSendNotification);storeTo.setSelectedId(1,dontSendNotification);
        addAndMakeVisible(programs);addAndMakeVisible(storeTo);
        addAndMakeVisible(write);addAndMakeVisible(recall);
        recall.onClick=programs.onChange=[this]{
            auto patch=wave.pra;
            patch.recall(jlimit(0,15,programs.getSelectedId()-1));
            loadPra(patch,sendNotificationSync);
            if(onProgram)onProgram();
        };
        write.onClick=[this]{
            updateWave();wave.pra.store(storeTo.getSelectedId()-1);
            loadPra(wave.pra);if(onProgram)onProgram();
        };
        for(auto& p:PraPatch::params)knob(p.label,"",0,127,p.initial[0]);
        showPage(0);
    }
    void layoutPra(){
        int width=getWidth()-32;
        auto buttons=Rectangle<int>(16,52,width,96);
        for(int i=0;i<18;i++)pages[i].setBounds(buttons.getX()+i%6*width/6+2,52+i/6*32,width/6-4,28);
        auto line=Rectangle<int>(16,154,width,32);
        programs.setBounds(line.removeFromLeft(140));recall.setBounds(line.removeFromLeft(80).reduced(4,0));
        write.setBounds(line.removeFromRight(72));storeTo.setBounds(line.removeFromRight(110).reduced(4,0));
        int n=count>PraPatch::count?1:0;
        for(auto& p:PraPatch::params)if(p.page==page)++n;
        auto area=Rectangle<int>(16,getHeight()-135,width,124).withSizeKeepingCentre(jmin(width,n*158),124);
        for(int i=0;i<count;i++)if(dials[i].isVisible())dials[i].setBounds(area.removeFromLeft(area.getWidth()/(n--)));
    }
    void paintPra(Graphics& g){
        Rectangle<int> area(16,195,getWidth()-32,jmax(10,getHeight()-338));
        g.setColour(Colour(0xff10161d));g.fillRoundedRectangle(area.toFloat(),7);
        g.setColour(accent);g.setFont(FontOptions(15,Font::bold));
        auto title=area.removeFromTop(26).reduced(12,0);
        g.drawText(String(page+1).paddedLeft('0',2)+" / 18     "+PraPatch::pages[page],title,Justification::centredLeft);
        String cc;
        for(auto& p:PraPatch::params)if(p.page==page)cc+="   CC "+String(p.cc);
        g.drawText(cc,title,Justification::centredRight);
        area.reduce(12,6);
        float y[601],peak=.0001f;
        if(page==1||page==2){
            Hardware::oscPreview(wave.pra.current,page,y);
        }else{
            Hardware preview;preview.setup(4,0,0);preview.configure(wave.pra.current);preview.midi(144,60,110);
            float r;
            for(int i=0;i<4800;i++)preview.tick(48000,y[0],r);
            for(auto& v:y)preview.tick(48000,v,r);
        }
        for(auto v:y)peak=jmax(peak,std::abs(v));
        Path path;
        for(int i=0;i<=600;i++){
            float x=area.getX()+area.getWidth()*i/600.f,h=area.getCentreY()-y[i]*area.getHeight()*.46f/peak;
            if(i)path.lineTo(x,h);else path.startNewSubPath(x,h);
        }
        g.strokePath(path,PathStrokeType(1.6f));
    }
