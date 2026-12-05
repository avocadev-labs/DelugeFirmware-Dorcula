"""Generates, from the factory preset library (drum_presets.py): the example drum-synth kit (contrib/dorcula/KITS), a
C++ header of its presets for the demo renderer (tests/lxr_bench/demo.cpp), the rows of a new drum machine
(src/deluge/processing/drum_synth/drum_machine_rows.h), the firmware's factory presets
(src/deluge/processing/drum_synth/factory_presets.h) and the SHIFT + SELECT drum machines
(src/deluge/processing/drum_synth/machine_table.h). One library, so none of them can drift apart.

Usage: make_drum_synth_kit.py KIT.XML demo_presets.h drum_machine_rows.h factory_presets.h machine_table.h

Each preset is a model and the 0-127 drum-synth values that differ from that model's LXR init values
(dsp::lxr::Patch::init). In the kit the six macro fields go into the sound's params, the rest into the oscillator's
drumSynthPatch attribute, exactly as the firmware saves them."""

import sys

from drum_presets import IDS, MACHINES, PRESETS, values

# The example kit, in its row order (the demo's pattern follows it)
EXAMPLE_KIT = [
    "Iron Kick",
    "Furnace Kick",
    "Girder Tom",
    "Rust Snare",
    "Shrapnel Clap",
    "Foundry Hat",
    "Foundry Open",
    "Sheet Metal",
    "Static Zap",
    "Bitgrinder",
    "Anvil",
    "Piston Rim",
]
BY_NAME = {p["name"]: p for p in PRESETS}

# A new drum machine's rows, bottom to top: (row name, preset). Hats choke each other, like the LXR's shared hat voice.
DRUM_MACHINE = [
    ("KICK", "Iron Kick"),
    ("SNARE", "Rust Snare"),
    ("CLAP", "Shrapnel Clap"),
    ("CL HAT", "Foundry Hat"),
    ("OP HAT", "Foundry Open"),
    ("TOM", "Girder Tom"),
    ("RIM", "Piston Rim"),
    ("CYMBAL", "Sheet Metal"),
]

# The macros (processing/drum_synth/drum_synth.h kMacroParams, macroField) and the files' names for their params
MACROS = [
    ("fm", "drumFm"),
    ("pitchAmount", "drumSweep"),
    ("decay", "drumDecay"),
    ("filterFreq", "drumTone"),
    ("transVolume", "drumClick"),
    ("drive", "drumDrive"),
]


def preset_values(name):
    p = BY_NAME[name]
    return p["model"], values(p["model"], p["changes"])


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
					<modKnob controlsParam="drumFm" />
					<modKnob controlsParam="drumTone" />
					<modKnob controlsParam="drumDecay" />
					<modKnob controlsParam="drumSweep" />
					<modKnob controlsParam="delayFeedback" />
					<modKnob controlsParam="delayRate" />
					<modKnob controlsParam="reverbAmount" />
					<modKnob controlsParam="volumePostReverbSend" patchAmountFromSource="compressor" />
					<modKnob controlsParam="pitch" patchAmountFromSource="lfo1" />
					<modKnob controlsParam="lfo1Rate" />
					<modKnob controlsParam="drumClick" />
					<modKnob controlsParam="stutterRate" />
					<modKnob controlsParam="bitcrushAmount" />
					<modKnob controlsParam="volume" patchAmountFromSource="velocity" />
				</modKnobs>
			</sound>
'''


def kit_xml():
    # No XML comments and a kit-level <defaultParams>: the Deluge's XML reader doesn't understand comments, and a kit
    # without kit params fails to load. Either way the Deluge reports FILE CORRUPTED.
    sounds = "".join(sound_xml(n, *preset_values(n)) for n in EXAMPLE_KIT)
    return f"""<?xml version="1.0" encoding="UTF-8"?>
<kit
	firmwareVersion="c1.3.0"
	earliestCompatibleFirmware="4.1.0-alpha"
	lpfMode="24dB"
	hpfMode="HPLadder"
	filterRoute="H2L"
	modFXType="none">
	<defaultParams>
	</defaultParams>
	<soundSources>
{sounds}	</soundSources>
</kit>
"""


MODEL_ENUM = {"drum": "DRUM", "snare": "SNARE", "cymbal": "CYMBAL", "hihat": "HIHAT"}


def header():
    rows = []
    for n in EXAMPLE_KIT:
        m, v = preset_values(n)
        rows.append(
            f'    {{"{n}", Model::{MODEL_ENUM[m]}, {{{", ".join(str(v[k]) for k in IDS)}}}}},'
        )
    return (
        "// Generated by scripts/dorcula/make_drum_synth_kit.py: the example kit's presets\n// clang-format off\n#pragma once\n"
        '#include "dsp/lxr/lxr_voice.h"\nstruct DemoPreset { const char* name; deluge::dsp::lxr::Model model; '
        "uint8_t values[deluge::dsp::lxr::Patch::kNumParams]; };\nusing deluge::dsp::lxr::Model;\n"
        "inline const DemoPreset kDemoPresets[] = {\n" + "\n".join(rows) + "\n};\n"
    )


def machine_header():
    rows = []
    for row_name, preset in DRUM_MACHINE:
        m, v = preset_values(preset)
        choke = "true" if m == "hihat" else "false"
        rows.append(
            f'    {{"{row_name}", dsp::lxr::Model::{MODEL_ENUM[m]},{choke}, {{{", ".join(str(v[k]) for k in IDS)}}}}},'
        )
    return (
        "// Generated by scripts/dorcula/make_drum_synth_kit.py: the rows of a new drum machine, bottom to top\n"
        '// clang-format off\n#pragma once\n#include "dsp/lxr/lxr_voice.h"\n#include <array>\n\n'
        "namespace deluge::drum_synth {\n\n"
        "struct DrumMachineRow {\n\tconst char* name;\n\tdsp::lxr::Model model;\n"
        "\tbool choke; // hats cut each other\n\tstd::array<uint8_t, dsp::lxr::Patch::kNumParams> values;\n};\n\n"
        "inline constexpr DrumMachineRow kDrumMachineRows[] = {\n"
        + "\n".join(rows)
        + "\n};\n\n} // namespace deluge::drum_synth\n"
    )


CATEGORY_ENUM = {
    "kick": "KICK",
    "snare": "SNARE",
    "clap": "CLAP",
    "closedHat": "CLOSED_HAT",
    "openHat": "OPEN_HAT",
    "tom": "TOM",
    "perc": "PERC",
    "cymbal": "CYMBAL",
}


def factory_header():
    rows = []
    for (
        cat,
        enum,
    ) in CATEGORY_ENUM.items():  # grouped by category, in drum_synth::Category order
        for p in (p for p in PRESETS if p["category"] == cat):
            v = values(p["model"], p["changes"])
            rows.append(
                f'    {{"{p["name"]}", Category::{enum}, dsp::lxr::Model::{MODEL_ENUM[p["model"]]}, '
                f"{{{', '.join(str(v[k]) for k in IDS)}}}}},"
            )
    return (
        "// Generated by scripts/dorcula/make_drum_synth_kit.py from drum_presets.py: the factory presets, grouped by\n"
        "// category. They live in the firmware, so nothing on the SD card can overwrite them.\n"
        '// clang-format off\n#pragma once\n#include "processing/drum_synth/presets.h"\n\n'
        "namespace deluge::drum_synth {\n\n"
        "inline constexpr FactoryPreset kFactoryPresets[] = {\n"
        + "\n".join(rows)
        + "\n};\n\n} // namespace deluge::drum_synth\n"
    )


# A machine's family prefix and the preset category it must come from
MACHINE_FAMILY = {
    "BD": "kick",
    "SD": "snare",
    "CP": "clap",
    "CH": "closedHat",
    "OH": "openHat",
    "LT": "tom",
    "RS": "perc",
    "CY": "cymbal",
}


def machine_table_header():
    rows = []
    for machine_id, name, short, preset in MACHINES:
        category = BY_NAME[preset]["category"]
        assert MACHINE_FAMILY[name[:2]] == category, (name, preset)
        in_category = [p["name"] for p in PRESETS if p["category"] == category]
        rows.append(
            f'    {{{machine_id}, "{name}", "{short}", Category::{CATEGORY_ENUM[category]}, '
            f"{in_category.index(preset)}}}, // {preset}"
        )
    return (
        "// Generated by scripts/dorcula/make_drum_synth_kit.py from drum_presets.py: the SHIFT + SELECT drum machines,\n"
        "// in browse order. Each is a factory preset: its index within its category's factoryPresets().\n"
        '// clang-format off\n#pragma once\n#include "processing/drum_synth/presets.h"\n\n'
        "namespace deluge::drum_synth {\n\n"
        "struct MachineDef {\n\tuint8_t id; // saved in files: stable\n\tconst char* name;\n"
        "\tconst char* shortName; // 7-segment\n\tCategory category;\n\tuint8_t preset;\n};\n\n"
        "inline constexpr MachineDef kMachineTable[] = {\n"
        + "\n".join(rows)
        + "\n};\n\n"
        "} // namespace deluge::drum_synth\n"
    )


def write(path, text):
    with open(path, "w") as f:
        f.write(text)


if __name__ == "__main__":
    assert len(IDS) == 32
    write(sys.argv[1], kit_xml())
    write(sys.argv[2], header())
    write(sys.argv[3], machine_header())
    write(sys.argv[4], factory_header())
    write(sys.argv[5], machine_table_header())
    print(f"{len(EXAMPLE_KIT)} kit presets, {len(PRESETS)} factory presets")
