# Crawfish Studio Plugins

Five MIDI instruments for macOS. Each builds as an Audio Unit and a standalone application.

| Instrument | CMake target | Engine |
| --- | --- | --- |
| Crawfish Analog | Analog | Oscillators, sub oscillator and ADSR |
| Crawfish Wavetable | Wavetable | Frame scanning with a built-in wave or a user WAV |
| Crawfish Granular | Granular | Grain position, duration and spread |
| Crawfish PRA32U | PRA32U | PRA32-U synthesizer with editable programs |
| Crawfish WavetableSynth | PicoSynth | QT Py wavetable engine with banks and user WAV |

## Build

Use macOS with Xcode command line tools, CMake 3.22 or newer and Ninja. CMake fetches the pinned JUCE revision on the first build.

```sh
./build.sh arm64
./build.sh x86_64
```

The deployment targets are macOS 11 for Apple Silicon and 10.13 for Intel. The script places locally signed bundles in `out/arm64` or `out/x86_64`. Copy the matching `.component` bundles into `~/Library/Audio/Plug-Ins/Components/` and rescan instruments in your host. Open the `.app` bundles directly for standalone use.

## Source layout

- `SynthAU/` contains the JUCE plug-in wrappers and standalone controls.
- `classic/` contains the three original Crawfish engines and editors.
- `Hardware.cpp`, `pra/` and `qtpy/` provide the two ported instruments.
- `integration/` contains reference code for embedding the ports in Crawfish Studio. The standalone and AU builds do not require the DAW.

## Credits

PRA32-U by Ryo Ishigaki / ISGK Instruments, see [CC0](pra/LICENSE). QT Py wavetable material by Tod Kurt, see [MIT](qtpy/LICENSE). JUCE is fetched separately and retains its own licensing terms.
