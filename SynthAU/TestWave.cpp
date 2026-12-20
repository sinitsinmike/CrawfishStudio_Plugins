#include "Instrument.cpp"
int main(){
    ScopedJuceInitialiser_GUI init;
    MemoryBlock bytes,state;
    if(!File::getCurrentWorkingDirectory().getChildFile("../../qtpy/wav/303.WAV").loadFileAsData(bytes))return 1;
    {
        Instrument src;
        if(!src.patch.decode(bytes))return 2;
        src.patch.qt.bank=16;src.patch.title="303";
        *src.controls[QtPatch::Mix]=57;
        src.getStateInformation(state);
    }
    Instrument dst;
    dst.setStateInformation(state.getData(),int(state.getSize()));
    if(!dst.patch.wav||*dst.patch.wav!=bytes||dst.patch.qt.bank!=16||dst.controls[0]->get()!=57)return 3;
    std::unique_ptr<Instrument::Editor> ui(new Instrument::Editor(dst));
    if(ui->panel.bank.getSelectedId()!=17||!ui->panel.load.isVisible())return 4;
    FileOutputStream png(File::getCurrentWorkingDirectory().getChildFile("AU.png"));png.setPosition(0);png.truncate();
    PNGImageFormat().writeImageToStream(ui->createComponentSnapshot(ui->getLocalBounds()),png);
    dst.setRateAndBufferSizeDetails(48000,4096);dst.prepareToPlay(48000,4096);
    MidiBuffer midi;midi.addEvent(MidiMessage::noteOn(1,60,(uint8)100),0);
    AudioBuffer<float> b(2,4096);dst.processBlock(b,midi);
    printf("WAV %zu, restored %.4f\n",bytes.getSize(),b.getMagnitude(0,4096));
    return b.getMagnitude(0,4096)>.001?0:5;
}
