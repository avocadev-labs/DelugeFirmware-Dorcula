/* Reference side of the golden test: the unmodified LXR-02 voice code, driven through its own MIDI CC handler. */
#include "Soundengine/DSPAudio/CymbalVoice.h"
#include "Soundengine/DSPAudio/DrumVoice.h"
#include "Soundengine/DSPAudio/HiHat.h"
#include "Soundengine/DSPAudio/Snare.h"
#include "Soundengine/MIDI/MidiMessages.h"
#include "Soundengine/MIDI/MidiParser.h"

float mixer_decimation_rate[7];
static float decCnt;
static int16_t decHeld;

/* copy of mixer.c mixer_decimateBlock (mixer.c itself drags in the whole output stage) */
static void decimateBlock(int voiceNr, int16_t* buffer) {
	float phaseInc = mixer_decimation_rate[voiceNr] * mixer_decimation_rate[6];
	for (int i = 0; i < OUTPUT_DMA_SIZE; i++) {
		decCnt += phaseInc;
		if (decCnt >= 1.f) {
			decCnt -= 1.f;
			decHeld = buffer[i];
		}
		buffer[i] = decHeld;
	}
}

void ref_reset(void) {
	/* the voices live in zero-initialised DTCM (INDTCMZ): start each case from power-on state */
	memset(voiceArray, 0, sizeof voiceArray);
	memset(&snareVoice, 0, sizeof snareVoice);
	memset(&cymbalVoice, 0, sizeof cymbalVoice);
	memset(&hatVoice, 0, sizeof hatVoice);
	initDrumVoice();
	Snare_init();
	Cymbal_init();
	HiHat_init();
	for (int i = 0; i < 7; i++) mixer_decimation_rate[i] = 1;
	decCnt = 0; decHeld = 0;
}

void ref_cc(int isCc2, int num, int val) {
	MidiMsg m;
	memset(&m, 0, sizeof m);
	m.status = isCc2 ? MIDI_CC2 : MIDI_CC;
	m.data1 = num;
	m.data2 = val;
	midiParser_ccHandler(m, 1, 0, 0.f);
}

/* unity level, settled smoothers: level and pan are the Deluge's job, so the comparison leaves them out */
void ref_prepare(int voice, int repeat) {
	switch (voice) {
	case 0:
		voiceArray[0].vol = 1.f;
		voiceArray[0].MixerPageFilter[0].b = 1.f;
		voiceArray[0].FaderVolumeFilter.b = 1.f;
		voiceArray[0].distortion.DriveParamFilter.b = voiceArray[0].distortion.shape;
		voiceArray[0].oscVolEg.repeat = repeat;
		break;
	case 3: snareVoice.vol = 1.f; snareVoice.FaderVolumeFilter.b = 1.f; break;
	case 4: cymbalVoice.vol = 1.f; cymbalVoice.FaderVolumeFilter.b = 1.f; break;
	default: hatVoice.vol = 1.f; hatVoice.FaderVolumeFilter.b = 1.f; break;
	}
}

void ref_trigger(int voice, int vel, int hatOpen) {
	switch (voice) {
	case 0: Drum_trigger(0, vel, 60); break;
	case 3: Snare_trigger(vel, 60); break;
	case 4: Cymbal_trigger(vel, 60); break;
	default: HiHat_trigger(vel, hatOpen, 60); break;
	}
}

/* one 64-sample block, in mixer.c's order: filter coefficients, async (control rate), sync (audio), decimation */
void ref_block(int voice, int16_t* out) {
	switch (voice) {
	case 0:
		SVF_recalcFreq(&voiceArray[0].filter);
		calcDrumVoiceAsync(0);
		calcDrumVoiceSyncBlock(0, out, OUTPUT_DMA_SIZE);
		break;
	case 3:
		SVF_recalcFreq(&snareVoice.filter);
		Snare_calcAsync();
		Snare_calcSyncBlock(out, OUTPUT_DMA_SIZE);
		break;
	case 4:
		SVF_recalcFreq(&cymbalVoice.filter);
		Cymbal_calcAsync();
		Cymbal_calcSyncBlock(out, OUTPUT_DMA_SIZE);
		break;
	default:
		SVF_recalcFreq(&hatVoice.filter);
		HiHat_calcAsync();
		HiHat_calcSyncBlock(out, OUTPUT_DMA_SIZE);
		break;
	}
	decimateBlock(voice, out);
}

/* same xorshift as deluge::dsp::lxr::nextRandom(), own state */
static uint32_t rngState = 0x2545F491u;
RNG_HandleTypeDef hrng;
uint32_t HAL_RNG_GetRandomNumber(RNG_HandleTypeDef* h) {
	(void)h;
	uint32_t x = rngState;
	x ^= x << 13; x ^= x >> 17; x ^= x << 5;
	rngState = x;
	return x;
}
void ref_seed(uint32_t s) { rngState = s ? s : 0x2545F491u; }
float adc_getFaderVolume(uint8_t voice) { (void)voice; return 1.f; }
