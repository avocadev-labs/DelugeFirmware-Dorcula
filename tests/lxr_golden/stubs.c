/* No-op stand-ins for LXR functions and globals outside the sound engine (sequencer, menu, FX bus, LFO, mod
 * matrix, UART/USB) that the voice and CC-handler code reference. None of them affect the voice DSP under test:
 * level, pan, LFO and modulation routing are left to the Deluge. */
#include <stdint.h>
char fxBus[8192];
uint8_t activeParameters[1024];
uint8_t frontParser_activeTrack;
uint8_t menu_activePage;
uint8_t mixer_audioRouting[8];
char velocityModulators[8192];
volatile uint32_t systick_ticks;
#define STUB(name) int name() { return 0; }
STUB(Compressor_setRatio) STUB(FxBus_prepareFxChange) STUB(FxBus_setParameter) STUB(FxBus_updateParameter)
STUB(Ringmod_setWave) STUB(lfo_init) STUB(lfo_retrigger) STUB(lfo_setFreq) STUB(lfo_setSync)
STUB(menu_getActiveVoice) STUB(menu_getSubPage) STUB(menu_getViewedPattern) STUB(menu_repaint) STUB(menu_switchSubPage)
STUB(modNode_originalValueChanged) STUB(modNode_updateValue) STUB(seq_addNote) STUB(seq_getExtSync) STUB(seq_isRunning)
STUB(seq_isTrackMuted) STUB(seq_midiNoteOff) STUB(seq_patternSet) STUB(seq_recordAutomation) STUB(seq_sendMidiNoteOn)
STUB(seq_setMute) STUB(seq_setNextPattern) STUB(seq_setRunning) STUB(seq_sync) STUB(sync_midiResetPosition)
STUB(sync_midiStartStop) STUB(uart_sendFrontpanelByte) STUB(uart_sendMidi) STUB(usb_sendMidi) STUB(voiceControl_noteOn)
