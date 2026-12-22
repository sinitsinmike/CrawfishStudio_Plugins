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
    return b.getMagnitude(0,4096)>.001?0:5;
}
