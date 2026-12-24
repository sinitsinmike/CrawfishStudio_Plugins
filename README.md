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

### Crawfish Granular V2 (B55, Mac ARM64)

Standalone and Audio Unit (Crwf / CfG2) coexist with Granular V1 (Crwf / CfGr).
Load Sample accepts WAV or AIFF. For longer recordings, preview a selection or use the entire file within import limits.
All eight zones reference one source. Replacing it keeps relative zone positions.

* Zone 1 starts full. Click a numbered pad and drag over the waveform. Release to commit. A star marks an assigned zone.
* Drag inside to move or drag either edge to trim. Draw replaces the range. Clear empties the selected range. Fit restores the full view.
* Layer combines assigned zones. Solo overrides the selection and Layer. Mute silences a zone even when soloed.
* Direction controls scanning. Reverse grain flips playback within each grain. Freeze holds the scan position. Set Spread to zero for a fixed start.
* Hold a dial or button for three seconds or right-click it. Send a continuous CC for a dial. For buttons use a MIDI note or a momentary CC (nonzero on press, zero on release). The learning press only assigns the button. Repeat the gesture and choose Unlearn to remove a mapping. Each channel and note or CC combination controls one target. Assigned notes are reserved for control. Zone dials, Reverse grain, Mute and Solo have individual mappings per zone. UI commands such as Draw and Fit require the editor to be open. Preview commands only apply during import. The envelope and output level are shared.
* High densities, long grains and layered chords increase CPU use.

After building both AU targets, run `python3 test-granular.py arm64` and `python3 test-granular.py arm64 v2`.

### Shared settings (B56, macOS)

Standalone has File, View, Settings and Help on the macOS menu bar. Command-comma opens the settings popup when the editor has focus. Audio and MIDI devices share one dialog. AU uses the Settings button and leaves device selection to the host.

MIDI Learn selects a target. MIDI Mapping lists existing channel and controller assignments and offers Relearn and Unlearn. Save MIDI Map and Load MIDI Map transfer only assignments, without sample data or sound parameters. Set as Default writes Default.midimap for new instances. Existing sessions restore their saved maps first in priority. Use Load Default to apply the default to an existing instance. Clear MIDI Map affects only the current instance. Profiles are specific to an instrument and shared across its standalone and AU formats when both have access to the same folder.

Profiles are under ~/Documents/Crawfish Studio/MIDI Maps/<instrument name>/. Menu Language selects Russian or English for settings and MIDI Learn. The host and native audio device dialog use their own localization.

### Granular V2 playheads (B57)

The waveform shows the current read positions of live grains at 30 Hz. Colours match the zone pads. Overlapping positions in a zone share one pixel. Increase Spread or zoom in to separate nearby positions. Very short grains may fall between frames. The editor reads the most recent available block snapshot without blocking audio.

### Granular V2 MIDI Mode (B58)

Settings → MIDI Mode → Follow Selected Zone lets one bank of eight CC knobs and three switches (Reverse grain, Mute, Solo) control whichever zone is selected, including in Layer mode. Each zone retains its own sound values. The first switch copies the selected zone's assignments. Learn on any zone to change the shared mapping. Per Zone restores independent assignments and remains the default for older projects. Master Level, ADSR, zone selection and Layer stay global. Assigning a CC to a global control reserves it in both modes. Profiles and saved sessions store both sets of assignments and the selected mode. Clear MIDI Map clears global and currently active mappings.

### Granular V2 audition (B59)

Play holds the note set in Settings → Play Note (C4 / MIDI 60 initially). Choose another octave and note during playback to retune. This base note is stored with instrument state. Pitch transposes each zone independently by up to 24 semitones either way. Stop fades the audition voice without silencing external notes. Both buttons accept MIDI Learn. In AU the host must be processing audio.

Show or hide Virtual Keyboard in View on macOS standalone, or Settings → View in AU. Standalone opens with keys visible, AU with keys hidden.

### PRA32-U MIDI Mode (B62)

In Settings → MIDI Mode choose Knobs per Screen to use four physical controllers. Knobs 1–3 follow the visible page parameters from left to right. Unused positions do nothing. Knob 4 always controls Level. Learn on Osc 1 or Osc 2 to see all four controls. The first switch copies the current page's assignments. Unique MIDI CC per Knob restores the separate assignments for all 50 controls. Level is shared between modes. Both maps and the mode are saved in MIDI profiles. Plugin state also remembers the current page.

### Crawfish Scope V1 (B63, macOS ARM64)

Insert Crawfish Scope as an AU effect on a mono or stereo channel. It passes audio through unchanged. In PRA32-U standalone use View → Oscilloscope or O. In PRA32-U AU use Settings → View → Oscilloscope. The floating window shows the final instrument output. Close with the window button or Escape. The top right button switches between Russian and English.

Time/div sets the time per horizontal division (0.5–20 ms). Gain scales the trace only. Select left or right to monitor one channel. Trigger aligns the start to a rising zero crossing when available. Freeze holds the displayed history while playback continues. The AU saves display settings with the project. Run `python3 test-scope.py arm64` and `python3 test-pra.py arm64` after building.

Установите Crawfish Scope как AU-эффект на моно- или стереодорожку. В приложении PRA32-U выберите «Вид → Осциллограф» или нажмите O. В плагине PRA32-U откройте «Настройки → Вид → Осциллограф». Окно показывает выходной сигнал инструмента. Кнопка вверху справа меняет язык. «Время/дел.» задаёт длительность одного деления. «Усиление» меняет только высоту графика. «Триггер» совмещает начало графика с переходом сигнала через ноль снизу вверх. «Стоп-кадр» фиксирует изображение, звук продолжает играть.
