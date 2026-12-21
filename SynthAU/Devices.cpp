// Only linked to the standalone client. The AU never opens host devices.
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
extern void (*crawfishDevices)();
namespace {
struct ConnectDevices {
    ConnectDevices(){
        crawfishDevices=[]{
            if(auto* holder=juce::StandalonePluginHolder::getInstance())
                holder->showAudioSettingsDialog();
        };
    }
} connectDevices;
}
