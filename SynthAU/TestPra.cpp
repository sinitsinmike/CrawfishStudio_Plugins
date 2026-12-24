#include "Instrument.cpp"
int main(){
    ScopedJuceInitialiser_GUI init;
    MemoryBlock state;
    {
        Instrument src;
        Instrument::Editor ui(src);
        auto& p=ui.panel;
        for(int n=0;n<18;n++){
            p.showPage(n);
            for(int i=0;i<PraPatch::count;i++)if(p.dials[i].isVisible()!=(PraPatch::params[i].page==n))return 1;
        }
        auto capture=[&](int page){
            p.showPage(page);
            return p.createComponentSnapshot({28,227,p.getWidth()-56,p.getHeight()-376});
        };
        auto same=[](Image a, Image b){
            for(int x=0;x<a.getWidth();++x)for(int y=0;y<a.getHeight();++y)
                if(a.getPixelAt(x,y)!=b.getPixelAt(x,y))return false;
            return true;
        };
        auto osc1=capture(1),osc2=capture(2);
        if(same(osc1,osc2))return 6;
        for(int n:{1,2}){
            p.showPage(n);
            FileOutputStream out(File::getCurrentWorkingDirectory().getChildFile("PRA-Osc"+String(n)+".png"));
            out.setPosition(0);out.truncate();
            PNGImageFormat().writeImageToStream(p.createComponentSnapshot(p.getLocalBounds()),out);
        }
        p.dials[3].setValue(1,sendNotificationSync);
        if(same(osc1,capture(1))||!same(osc2,capture(2)))return 7;
        auto changed=capture(1);
        p.dials[6].setValue(4,sendNotificationSync);
        if(!same(changed,capture(1))||same(osc2,capture(2)))return 8;
        p.showPage(4);
        p.dials[11].setValue(88,sendNotificationSync);
        p.write.onClick();p.programs.setSelectedId(2,sendNotificationSync);
        if(src.praControls[11]->get()==88)return 2;
        p.programs.setSelectedId(9,sendNotificationSync);
        if(src.praControls[11]->get()!=88)return 3;
        src.getStateInformation(state);
    }
    Instrument dst;
    dst.setStateInformation(state.getData(),int(state.getSize()));
    if(dst.patch.pra.users[0][11]!=88||dst.praControls[11]->get()!=88)return 4;
    Instrument::Editor ui(dst);
    ui.panel.showPage(15);
    FileOutputStream png(File::getCurrentWorkingDirectory().getChildFile("PRA-AU.png"));png.setPosition(0);png.truncate();
    PNGImageFormat().writeImageToStream(ui.createComponentSnapshot(ui.getLocalBounds()),png);
    dst.setRateAndBufferSizeDetails(48000,4096);dst.prepareToPlay(48000,4096);
    MidiBuffer midi;midi.addEvent(MidiMessage::noteOn(1,60,(uint8)100),0);
    AudioBuffer<float> b(2,4096);dst.processBlock(b,midi);
    printf("PRA32-U 18 pages, user slot restored, peak %.5f\n",b.getMagnitude(0,4096));
    if(b.getMagnitude(0,4096)<=.001)return 5;
    for(auto& code:dst.learn.codes)code=0;
    auto send=[&](int cc,int value){
        midi.addEvent(MidiMessage::controllerEvent(2,cc,value),0);
        dst.processBlock(b,midi);
    };
    auto teach=[&](int id,int cc){
        ui.learnUI.pressed=id;ui.learnUI.arm();send(cc,0);ui.learnUI.timerCallback();
    };
    ui.panel.showPage(1);
    teach(3,40);teach(PraPatch::count,43);
    ui.settings.menuItemSelected(13,2);
    if(!dst.learn.follow||dst.learn.codes[DialLearn::Shared]!=169)return 9;
    teach(4,41);teach(5,42);
    if(ui.settings.assignments(false).getNumItems()!=4)return 10;
    for(int page=0;page<18;page++){
        ui.panel.pages[page].onClick();
        int before[PraPatch::count];
        for(int i=0;i<PraPatch::count;i++)before[i]=dst.praControls[i]->get();
        for(int k=0;k<3;k++)send(40+k,10+page+k);
        send(43,page%2?127:0);
        if(dst.gain->get()!=(page%2?100:0))return 11;
        int col=0;
        for(int i=0;i<PraPatch::count;i++){
            int expected=PraPatch::params[i].page==page?10+page+col++:before[i];
            if(dst.praControls[i]->get()!=expected)return 12;
        }
        if(col>3)return 13;
    }
    TemporaryFile file(".midimap");
    if(!dst.learn.saveProfile(file.getFile()))return 14;
    ui.settings.menuItemSelected(12,2);
    send(40,92);
    if(dst.praControls[3]->get()!=92||dst.learn.follow)return 15;
    if(!dst.learn.loadProfile(file.getFile())||!dst.learn.follow)return 16;
    ui.panel.showPage(2);send(40,33);
    if(dst.praControls[6]->get()!=33||dst.praControls[3]->get()!=92)return 17;
    dst.getStateInformation(state);
    ui.panel.showPage(1);ui.settings.menuItemSelected(12,2);
    dst.setStateInformation(state.getData(),int(state.getSize()));
    ui.timerCallback();
    if(ui.panel.page!=2||!dst.learn.follow)return 18;
    ui.settings.menuItemSelected(15,1);
    if(!ui.settings.scopeOpen())return 19;
    auto& scope=ui.scopeWindow->display;
    scope.timerCallback();
    if(!dst.scope.watching)return 20;
    dst.processBlock(b,midi);scope.pull();
    if(scope.available!=b.getNumSamples())return 21;
    scope.lang.onClick();
    ui.scopeWindow->closeButtonPressed();
    if(ui.settings.scopeOpen()||dst.scope.watching)return 22;
    std::puts("18 pages, four CC controls, independent mode, state and profile passed");
    return 0;
}
