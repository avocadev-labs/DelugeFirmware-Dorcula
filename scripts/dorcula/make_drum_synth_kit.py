"""Generates the example drum-synth kit (contrib/dorcula/KITS) and a C++ header of the same presets for the demo
renderer (tests/lxr_bench/demo.cpp). One list, so the kit and the demo sounds can't drift apart.

Each preset is a model and the 0-127 drum-synth values that differ from that model's LXR init values
(dsp::lxr::Patch::init). The six macro fields go into the sound's params, the rest into the oscillator's
drumSynthPatch attribute, exactly as the firmware saves them."""

import sys

# Patch::Id order (src/deluge/dsp/lxr/lxr_voice.h). Append-only, like the firmware.
IDS = [
    "oscWave",
    "oscCoarse",
    "oscFine",
    "modWave",
    "modCoarse",
    "mod2Wave",
    "mod2Coarse",
    "fmAmount",
    "fm2Amount",
    "mixMode",
    "pitchDecay",
    "pitchSlope",
    "pitchAmount",
    "attack",
    "decay",
    "slope",
    "repeat",
    "openDecay",
    "hatOpen",
    "transWave",
    "transVolume",
    "transPitch",
    "filterType",
    "filterFreq",
    "filterReso",
    "filterDrive",
    "noiseFreq",
    "snareMix",
    "drive",
    "decimation",
    "pwm",
    "veloToVol",
]
SINE, TRI, SAW, REC, NOISE, PWM = range(6)
LP, HP, BP, UBP, NOTCH, PEAK, LP2, OFF = range(8)

INIT_COMMON = {
    "oscFine": 63,
    "filterFreq": 127,
    "drive": 63,
    "decimation": 127,
    "mod2Wave": NOISE,
}
INIT = {  # Patch::init(), from the LXR's init kit
    "drum": {
        "oscWave": SINE,
        "oscCoarse": 31,
        "modWave": SINE,
        "modCoarse": 0,
        "pitchDecay": 26,
        "pitchSlope": 22,
        "pitchAmount": 44,
        "decay": 21,
        "slope": 46,
        "filterType": LP,
    },
    "snare": {
        "oscWave": TRI,
        "oscCoarse": 45,
        "oscFine": 64,
        "pitchDecay": 14,
        "pitchSlope": 15,
        "pitchAmount": 81,
        "decay": 10,
        "slope": 10,
        "noiseFreq": 127,
        "snareMix": 61,
        "filterType": LP,
    },
    "cymbal": {
        "oscWave": NOISE,
        "oscCoarse": 127,
        "modWave": SINE,
        "mod2Wave": SINE,
        "decay": 107,
        "slope": 0,
        "filterType": HP,
        "filterFreq": 68,
    },
    "hihat": {
        "oscWave": SINE,
        "oscCoarse": 50,
        "modWave": SINE,
        "modCoarse": 56,
        "mod2Wave": SINE,
        "mod2Coarse": 127,
        "fmAmount": 127,
        "fm2Amount": 127,
        "decay": 5,
        "openDecay": 17,
        "slope": 6,
        "filterType": HP,
        "filterFreq": 104,
    },
}

PRESETS = [
    (
        "Iron Kick",
        "drum",
        {
            "oscCoarse": 28,
            "modCoarse": 52,
            "fmAmount": 70,
            "pitchAmount": 95,
            "pitchDecay": 40,
            "pitchSlope": 30,
            "decay": 55,
            "slope": 60,
            "transWave": 2,
            "transVolume": 70,
            "transPitch": 34,
            "filterType": LP2,
            "filterFreq": 110,
            "filterReso": 20,
            "filterDrive": 70,
            "drive": 105,
        },
    ),
    (
        "Furnace Kick",
        "drum",
        {
            "oscWave": TRI,
            "oscCoarse": 24,
            "modWave": SAW,
            "modCoarse": 36,
            "fmAmount": 100,
            "pitchAmount": 110,
            "pitchDecay": 30,
            "decay": 70,
            "drive": 120,
            "filterFreq": 90,
            "filterReso": 40,
            "filterDrive": 100,
            "transWave": 5,
            "transVolume": 90,
            "transPitch": 34,
        },
    ),
    (
        "Girder Tom",
        "drum",
        {
            "mixMode": 1,
            "oscWave": REC,
            "oscCoarse": 40,
            "modWave": SAW,
            "modCoarse": 47,
            "fmAmount": 50,
            "pitchAmount": 60,
            "pitchDecay": 50,
            "decay": 60,
            "filterType": BP,
            "filterFreq": 80,
            "filterReso": 70,
            "drive": 90,
        },
    ),
    (
        "Rust Snare",
        "snare",
        {
            "oscCoarse": 50,
            "noiseFreq": 100,
            "snareMix": 85,
            "pitchAmount": 90,
            "pitchDecay": 20,
            "decay": 45,
            "slope": 30,
            "filterType": BP,
            "filterFreq": 95,
            "filterReso": 50,
            "filterDrive": 80,
            "drive": 115,
            "decimation": 70,
            "transWave": 6,
            "transVolume": 80,
            "transPitch": 34,
        },
    ),
    (
        "Shrapnel Clap",
        "snare",
        {
            "repeat": 4,
            "attack": 30,
            "decay": 50,
            "snareMix": 120,
            "noiseFreq": 115,
            "filterType": BP,
            "filterFreq": 100,
            "filterReso": 60,
            "drive": 90,
        },
    ),
    (
        "Foundry Hat",
        "hihat",
        {
            "oscWave": REC,
            "oscCoarse": 90,
            "modWave": REC,
            "modCoarse": 101,
            "fmAmount": 110,
            "mod2Wave": NOISE,
            "mod2Coarse": 127,
            "fm2Amount": 80,
            "filterFreq": 105,
            "filterReso": 30,
            "decay": 6,
            "drive": 80,
        },
    ),
    (
        "Foundry Open",
        "hihat",
        {
            "oscWave": REC,
            "oscCoarse": 90,
            "modWave": REC,
            "modCoarse": 101,
            "fmAmount": 110,
            "mod2Wave": NOISE,
            "mod2Coarse": 127,
            "fm2Amount": 80,
            "filterFreq": 105,
            "filterReso": 30,
            "decay": 6,
            "hatOpen": 1,
            "openDecay": 40,
            "drive": 80,
        },
    ),
    (
        "Sheet Metal",
        "cymbal",
        {
            "oscWave": SINE,
            "oscCoarse": 80,
            "modWave": SINE,
            "modCoarse": 99,
            "fmAmount": 115,
            "mod2Wave": REC,
            "mod2Coarse": 87,
            "fm2Amount": 95,
            "filterFreq": 85,
            "filterReso": 45,
            "decay": 78,
            "slope": 20,
            "drive": 85,
        },
    ),
    (
        "Static Zap",
        "drum",
        {
            "oscWave": NOISE,
            "oscCoarse": 100,
            "pitchAmount": 127,
            "pitchDecay": 25,
            "decay": 35,
            "filterFreq": 90,
            "filterReso": 100,
            "drive": 110,
            "decimation": 50,
        },
    ),
    (
        "Bitgrinder",
        "drum",
        {
            "oscWave": PWM,
            "oscCoarse": 33,
            "pwm": 70,
            "modWave": NOISE,
            "modCoarse": 80,
            "fmAmount": 60,
            "pitchAmount": 80,
            "pitchDecay": 35,
            "decay": 50,
            "decimation": 25,
            "drive": 120,
            "transWave": 9,
            "transVolume": 70,
            "transPitch": 34,
        },
    ),
    (
        "Anvil",
        "cymbal",
        {
            "oscWave": SINE,
            "oscCoarse": 70,
            "modWave": SINE,
            "modCoarse": 83,
            "fmAmount": 90,
            "mod2Wave": SINE,
            "mod2Coarse": 94,
            "fm2Amount": 70,
            "decay": 60,
            "filterType": HP,
            "filterFreq": 55,
            "filterReso": 40,
            "drive": 70,
            "transWave": 2,
            "transVolume": 60,
            "transPitch": 34,
        },
    ),
    (
        "Piston Rim",
        "snare",
        {
            "snareMix": 20,
            "oscWave": SAW,
            "oscCoarse": 70,
            "pitchAmount": 70,
            "pitchDecay": 15,
            "decay": 20,
            "filterType": HP,
            "filterFreq": 70,
            "filterReso": 60,
            "transWave": 6,
            "transVolume": 100,
            "transPitch": 34,
            "drive": 100,
        },
    ),
]

# The macros (processing/drum_synth/drum_synth.h kMacroSlots, macroField) and the files' names for their params
MACROS = [
    ("fm", "oscAPulseWidth"),
    ("pitchAmount", "carrier1Feedback"),
    ("decay", "oscAWavetablePosition"),
    ("filterFreq", "modulator1Feedback"),
    ("transVolume", "modulator2Feedback"),
    ("drive", "carrier2Feedback"),
]


def values(model, changes):
    v = {k: 0 for k in IDS}
    v.update(INIT_COMMON)
    v.update(INIT[model])
    v.update(changes)
    return v


def macro_field(name, model, v):
    if name == "fm":
        return "snareMix" if model == "snare" else "fmAmount"
    if name == "decay" and model == "hihat" and v["hatOpen"]:
        return "openDecay"  # an open hat's Decay macro plays its open decay
    return name


def preset_value(v127):  # drum_synth::macroPresetValue
    p = (v127 / 127.0 - 0.5) * 4294967296.0
    p = int(max(-2147483648, min(2147483647, p)))
    return "0x%08X" % (p & 0xFFFFFFFF)


def sound_xml(name, model, v):
    patch_hex = "".join(f"{v[k]:02X}" for k in IDS)
    choke = model == "hihat"
    macros = "\n".join(
        f'\t\t\t\t\t\t{param}="{preset_value(v[macro_field(m, model, v)])}"'
        for m, param in MACROS
    )
    return f'''			<sound
				name="{name}"
				polyphonic="{"choke" if choke else "mono"}"
				voicePriority="1"
				mode="subtractive"
				lpfMode="24dB"
				hpfMode="HPLadder"
				filterRoute="H2L"
				maxVoices="4">
				<osc1
					type="drumSynth"
					transpose="0"
					cents="0"
					retrigPhase="-1"
					drumSynthModel="{model}"
					drumSynthPatch="{patch_hex}" />
				<osc2
					type="sine"
					transpose="0"
					cents="0"
					retrigPhase="-1" />
				<unison num="1" detune="8" spread="0" />
				<defaultParams
					oscAVolume="0x7FFFFFFF"
					oscBVolume="0x80000000"
					noiseVolume="0x80000000"
					volume="0x4CCCCCA8"
					pan="0x00000000"
					lpfFrequency="0x7FFFFFFF"
					lpfResonance="0x80000000"
					hpfFrequency="0x80000000"
					hpfResonance="0x80000000"
					pitchAdjust="0x00000000"
					oscAPitchAdjust="0x00000000"
{macros}>
					<envelope1
						attack="0x80000000"
						decay="0xE6666654"
						sustain="0x7FFFFFFF"
						release="0x7FFFFFFF" />
					<patchCables>
						<patchCable
							source="velocity"
							destination="volume"
							amount="0x3FFFFFE8" />
					</patchCables>
				</defaultParams>
				<modKnobs>
					<modKnob controlsParam="pan" />
					<modKnob controlsParam="volumePostFX" />
					<modKnob controlsParam="lpfResonance" />
					<modKnob controlsParam="lpfFrequency" />
					<modKnob controlsParam="oscAWavetablePosition" />
					<modKnob controlsParam="carrier1Feedback" />
					<modKnob controlsParam="delayFeedback" />
					<modKnob controlsParam="delayRate" />
					<modKnob controlsParam="reverbAmount" />
					<modKnob controlsParam="volumePostReverbSend" patchAmountFromSource="compressor" />
					<modKnob controlsParam="oscAPhaseWidth" />
					<modKnob controlsParam="modulator1Feedback" />
					<modKnob controlsParam="modulator2Feedback" />
					<modKnob controlsParam="stutterRate" />
					<modKnob controlsParam="bitcrushAmount" />
					<modKnob controlsParam="volume" patchAmountFromSource="velocity" />
				</modKnobs>
			</sound>
'''


def kit_xml():
    sounds = "".join(sound_xml(n, m, values(m, c)) for n, m, c in PRESETS)
    return f"""<?xml version="1.0" encoding="UTF-8"?>
<!-- Example kit for the drum-synth oscillator type (Project Dorcula). DSP ported from the Erica Synths LXR-02
     firmware, GPL-3.0. Generated by scripts/dorcula/make_drum_synth_kit.py. -->
<kit
	firmwareVersion="c1.3.0"
	earliestCompatibleFirmware="4.1.0-alpha"
	lpfMode="24dB"
	hpfMode="HPLadder"
	filterRoute="H2L"
	modFXType="none">
	<soundSources>
{sounds}	</soundSources>
</kit>
"""


def header():
    rows = []
    for n, m, c in PRESETS:
        v = values(m, c)
        model = {
            "drum": "DRUM",
            "snare": "SNARE",
            "cymbal": "CYMBAL",
            "hihat": "HIHAT",
        }[m]
        rows.append(
            f'    {{"{n}", Model::{model}, {{{", ".join(str(v[k]) for k in IDS)}}}}},'
        )
    return (
        "// Generated by scripts/dorcula/make_drum_synth_kit.py: the example kit's presets\n// clang-format off\n#pragma once\n"
        '#include "dsp/lxr/lxr_voice.h"\nstruct DemoPreset { const char* name; deluge::dsp::lxr::Model model; '
        "uint8_t values[deluge::dsp::lxr::Patch::kNumParams]; };\nusing deluge::dsp::lxr::Model;\n"
        "inline const DemoPreset kDemoPresets[] = {\n" + "\n".join(rows) + "\n};\n"
    )


if __name__ == "__main__":
    assert len(IDS) == 32
    with open(sys.argv[1], "w") as f:
        f.write(kit_xml())
    with open(sys.argv[2], "w") as f:
        f.write(header())
    print(f"{len(PRESETS)} presets")
