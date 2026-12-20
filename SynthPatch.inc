    struct Slot : CrawSynth {
        String title;
        std::shared_ptr<const MemoryBlock> wav;
        void factoryWave(){
            auto wave=std::make_shared<Sample>();
            for(int i=0;i<16384;i++){
                double p=MathConstants<double>::twoPi*i/256, x=i/16384.;
                wave->data.push_back(float(.6*sin(p)+.25*sin(2*p+x*5)+.15*x*sin(7*p)));
            }
            source=wave;title="Factory / Tide";
        }
        bool decode(const MemoryBlock& bytes){
            if(bytes.getSize()>512*1024)return false;
            WavAudioFormat format;
            std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(new MemoryInputStream(bytes,false),true));
            if(!reader||reader->lengthInSamples<256||reader->lengthInSamples>262144||
               reader->numChannels<1||reader->numChannels>2||!(reader->sampleRate>=8000&&reader->sampleRate<=192000))return false;
            int n=int(reader->lengthInSamples);
            AudioBuffer<float> b(2,n);
            if(!reader->read(&b,0,n,0,true,true))return false;
            auto s=std::make_shared<Sample>();
            s->hz=reader->sampleRate;
            for(int i=0;i<n;++i){
                float v=(b.getSample(0,i)+b.getSample(int(reader->numChannels)-1,i))*.5f;
                if(!std::isfinite(v))return false;
                if(v!=0)s->used=i+1;
                s->data.push_back(jlimit(-1.f,1.f,v));
            }
            source=s;wav=std::make_shared<MemoryBlock>(bytes);
            return true;
        }
        void save(XmlElement& row)const{
            if(!mode&&!wav)return;
            row.setAttribute("engine",mode);
            if(mode==4){
                row.setAttribute("praProgram",pra.selected);
                row.setAttribute("praCurrent",Base64::toBase64(pra.current.data(),pra.current.size()));
                for(int i=0;i<8;i++)row.setAttribute("praUser"+String(i),Base64::toBase64(pra.users[i].data(),pra.current.size()));
            }
            if(mode==5){
                row.setAttribute("qtSource",qt.bank);
                for(int i=0;i<QtPatch::Count;i++)row.setAttribute(QtPatch::params[i].id,qt.v[i]);
            }
            if(mode>=4){row.setAttribute("programIndex",preset);row.setAttribute("modAmount",amount);}
            row.setAttribute("synthParams",String(frame)+" "+String(detune)+" "+String(width)+" "+String(position)+" "+String(scan)+" "+String(duration)+" "+String(spread));
            if(source&&!wav)row.setAttribute("factoryWave",true);
            if(wav){
                row.setAttribute("waveName",title);
                row.setAttribute("waveData",Base64::toBase64(wav->getData(),wav->getSize()));
            }
        }
        bool load(const XmlElement& row){
            mode=row.getIntAttribute("engine");
            if(!isPositiveAndBelow(mode,6))return false;
            preset=jlimit(0,mode==4?7:3,row.getIntAttribute("programIndex"));
            amount=jlimit(0,mode==4?128:127,row.getIntAttribute("modAmount"));
            if(mode==4){
                pra.legacy(preset,amount);
                if(row.hasAttribute("praCurrent")){
                    auto unpack=[&](String name,PraPatch::Values& v){
                        MemoryOutputStream buf;
                        auto data=row.getStringAttribute(name);
                        if(data.length()>128||!Base64::convertFromBase64(buf,data)||buf.getDataSize()!=v.size())return false;
                        std::memcpy(v.data(),buf.getData(),v.size());
                        return *std::max_element(v.begin(),v.end())<=127;
                    };
                    pra.selected=jlimit(0,15,row.getIntAttribute("praProgram"));
                    if(!unpack("praCurrent",pra.current))return false;
                    for(int i=0;i<8;i++)if(!unpack("praUser"+String(i),pra.users[i]))return false;
                }
            }
            if(row.hasAttribute("waveData")){
                MemoryOutputStream bytes;
                auto data=row.getStringAttribute("waveData");
                if(data.length()>700000||!Base64::convertFromBase64(bytes,data)||!decode(bytes.getMemoryBlock()))return false;
                title=row.getStringAttribute("waveName").substring(0,80);
            }
            if(mode==5){
                qt.bank=jlimit(0,wav?16:15,row.getIntAttribute("qtSource",14));
                for(int i=0;i<QtPatch::Count;i++){
                    auto& p=QtPatch::params[i];
                    qt.v[i]=jlimit(p.low,p.high,row.getIntAttribute(p.id,p.initial));
                }
            }
            if(!source&&row.getBoolAttribute("factoryWave"))factoryWave();
            if((mode==Table||mode==Grain)&&!source)return false;
            auto p=StringArray::fromTokens(row.getStringAttribute("synthParams")," ","");
            if(p.size()==7){
                frame=jlimit(64,2048,p[0].getIntValue());
                detune=jlimit(0,50,p[1].getIntValue());
                width=jlimit(10,90,p[2].getIntValue());
                position=jlimit(0,100,p[3].getIntValue());
                scan=jlimit(0,16,p[4].getIntValue());
                duration=jlimit(10,500,p[5].getIntValue());
                spread=jlimit(0,100,p[6].getIntValue());
            }
            return !source||frame<=int(source->data.size());
        }
    };
