"""The drum-synth factory preset library (Project Dorcula): 104 presets in eight categories.

Each preset is a name, a category, a style, a model and the 0-127 drum-synth values that differ from that model's
LXR init values (dsp::lxr::Patch::init). make_drum_synth_kit.py turns them into the firmware's factory table, the
example kit and the drum machine; validate_presets.py renders and checks every one.

Styles are descriptions of the sound, not copies of any machine's presets."""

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
# Transients (TRANS_WAVE): 0 snap (a pitch blip), 1 phase offset, then the PCM clicks
SNAP, OFFSET, CLK, CLK2, TICK, KIK, RIM, DRIP, HAT, CLP, KIK2, SNR, TOM, SNAP2 = range(
    14
)

MODELS = ["drum", "snare", "cymbal", "hihat"]  # dsp::lxr::Model order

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

# Category file names, in the firmware's order (drum_synth::Category)
CATEGORIES = ["kick", "snare", "clap", "closedHat", "openHat", "tom", "perc", "cymbal"]
COUNTS = {
    "kick": 16,
    "snare": 16,
    "clap": 12,
    "closedHat": 12,
    "openHat": 12,
    "tom": 12,
    "perc": 12,
    "cymbal": 12,
}
STYLES = [
    "808",
    "909",
    "techno",
    "industrial",
    "electro",
    "breakbeat",
    "ukbass",
    "darkdisco",
    "fm",
    "glitch",
]


def P(name, category, style, model, **changes):
    return {
        "name": name,
        "category": category,
        "style": style,
        "model": model,
        "changes": changes,
    }


# fmt: off
PRESETS = [
    # ------------------------------------------------------------------------------------------------------- kick (16)
    P("Boom 808", "kick", "808", "drum", oscCoarse=29, pitchAmount=40, pitchDecay=30, pitchSlope=30, decay=74, slope=40, drive=40),
    P("Tight 808", "kick", "808", "drum", oscCoarse=32, pitchAmount=46, pitchDecay=24, decay=40, slope=55, drive=55, transWave=OFFSET, transVolume=30),
    P("Punch 909", "kick", "909", "drum", oscCoarse=33, pitchAmount=72, pitchDecay=22, pitchSlope=34, decay=38, slope=60, transWave=CLK, transVolume=62, transPitch=25, filterType=LP2, filterFreq=112, filterReso=14, drive=76),
    P("Hard 909", "kick", "909", "drum", oscWave=TRI, oscCoarse=34, pitchAmount=80, pitchDecay=20, decay=33, slope=64, transWave=KIK, transVolume=74, transPitch=28, filterFreq=100, filterReso=20, drive=88),
    P("Warehouse", "kick", "techno", "drum", oscCoarse=33, pitchAmount=54, pitchDecay=28, decay=48, slope=30, filterFreq=58, filterReso=76, filterDrive=40, drive=80, transWave=TICK, transVolume=60, transPitch=25),
    P("Iron Kick", "kick", "industrial", "drum", oscCoarse=28, modCoarse=52, fmAmount=70, pitchAmount=95, pitchDecay=40, pitchSlope=30, decay=55, slope=60, transWave=CLK, transVolume=70, transPitch=34, filterType=LP2, filterFreq=110, filterReso=20, filterDrive=40, drive=70),
    P("Furnace Kick", "kick", "industrial", "drum", oscWave=TRI, oscCoarse=24, modWave=SAW, modCoarse=36, fmAmount=100, pitchAmount=110, pitchDecay=30, decay=70, drive=80, filterFreq=90, filterReso=40, filterDrive=60, transWave=KIK, transVolume=90, transPitch=34),
    P("Zap Kick", "kick", "electro", "drum", oscCoarse=36, pitchAmount=120, pitchDecay=12, pitchSlope=8, decay=32, slope=64, modWave=SAW, modCoarse=72, fmAmount=70, transWave=SNAP, transVolume=80, transPitch=70, filterType=OFF, drive=72),
    P("Break Kick", "kick", "breakbeat", "drum", oscWave=TRI, oscCoarse=38, pitchAmount=56, pitchDecay=18, decay=26, slope=70, transWave=KIK2, transVolume=84, transPitch=25, filterFreq=96, filterReso=22, decimation=92, drive=72),
    P("Sub Weight", "kick", "ukbass", "drum", oscCoarse=26, pitchAmount=30, pitchDecay=42, pitchSlope=40, decay=84, slope=35, drive=70, transWave=TICK, transVolume=42, transPitch=30),
    P("Disco Thump", "kick", "darkdisco", "drum", oscCoarse=38, pitchAmount=50, pitchDecay=26, decay=30, slope=40, filterFreq=66, filterReso=90, transWave=CLK2, transVolume=70, transPitch=22, drive=62),
    P("FM Thud", "kick", "fm", "drum", oscCoarse=31, modWave=TRI, modCoarse=67, fmAmount=127, pitchAmount=46, pitchDecay=44, decay=26, slope=70, filterType=OFF, drive=58),
    P("Distorted", "kick", "industrial", "drum", oscWave=TRI, oscCoarse=40, modWave=SAW, modCoarse=52, fmAmount=60, pitchAmount=84, pitchDecay=24, decay=44, slope=48, drive=100, transWave=KIK, transVolume=60, transPitch=25, filterType=PEAK, filterFreq=80, filterReso=70),
    P("Crushed Kick", "kick", "glitch", "drum", oscWave=PWM, oscCoarse=33, pwm=58, pitchAmount=90, pitchDecay=22, decay=30, slope=62, decimation=34, drive=80, filterFreq=96),
    P("Dub Kick", "kick", "ukbass", "drum", oscWave=TRI, oscCoarse=36, pitchAmount=64, pitchDecay=16, decay=34, slope=80, filterType=BP, filterFreq=70, filterReso=60, transWave=CLK2, transVolume=60, transPitch=25, drive=60),
    P("Noise Kick", "kick", "glitch", "drum", mixMode=1, oscCoarse=30, modWave=NOISE, modCoarse=96, fmAmount=24, pitchAmount=64, pitchDecay=26, decay=40, slope=58, filterFreq=88, filterReso=26, drive=78),
    # ------------------------------------------------------------------------------------------------------ snare (16)
    P("Snare 808", "snare", "808", "snare", oscCoarse=50, pitchAmount=40, pitchDecay=18, snareMix=80, noiseFreq=118, decay=26, slope=24, filterType=HP, filterFreq=50, drive=50),
    P("Snare 909", "snare", "909", "snare", oscCoarse=52, pitchAmount=60, pitchDecay=16, snareMix=84, noiseFreq=120, decay=30, slope=20, filterType=HP, filterFreq=60, transWave=SNR, transVolume=50, transPitch=25, drive=64),
    P("Rust Snare", "snare", "industrial", "snare", oscCoarse=50, noiseFreq=100, snareMix=85, pitchAmount=90, pitchDecay=20, decay=45, slope=30, filterType=BP, filterFreq=95, filterReso=50, filterDrive=80, drive=115, decimation=70, transWave=RIM, transVolume=80, transPitch=34),
    P("Rave Snare", "snare", "techno", "snare", oscCoarse=55, pitchAmount=50, pitchDecay=12, snareMix=96, noiseFreq=118, decay=34, slope=28, filterType=HP, filterFreq=72, filterReso=20, drive=84),
    P("Electro Snap", "snare", "electro", "snare", oscCoarse=58, pitchAmount=96, pitchDecay=10, snareMix=78, noiseFreq=124, decay=22, slope=18, transWave=SNAP, transVolume=80, transPitch=70, filterType=HP, filterFreq=64, drive=70),
    P("Break Snare", "snare", "breakbeat", "snare", oscCoarse=54, pitchAmount=56, pitchDecay=16, snareMix=88, noiseFreq=108, decay=36, slope=26, transWave=SNR, transVolume=70, transPitch=22, filterType=BP, filterFreq=98, filterReso=24, decimation=96, drive=74),
    P("Ghost Snare", "snare", "breakbeat", "snare", oscCoarse=60, pitchAmount=30, pitchDecay=8, snareMix=92, noiseFreq=116, decay=14, slope=16, filterType=HP, filterFreq=80, drive=44),
    P("Garage Snare", "snare", "ukbass", "snare", oscCoarse=62, pitchAmount=44, pitchDecay=10, snareMix=104, noiseFreq=126, decay=24, slope=14, filterType=HP, filterFreq=88, filterReso=30, transWave=CLP, transVolume=40, transPitch=30, drive=58),
    P("Disco Snare", "snare", "darkdisco", "snare", oscCoarse=49, pitchAmount=38, pitchDecay=20, snareMix=100, noiseFreq=110, decay=52, slope=36, filterType=BP, filterFreq=90, filterReso=50, drive=66),
    P("Grind Snare", "snare", "industrial", "snare", oscWave=SAW, oscCoarse=46, pitchAmount=70, pitchDecay=22, snareMix=90, noiseFreq=70, decay=30, slope=34, filterType=PEAK, filterFreq=70, filterReso=90, filterDrive=100, drive=104, decimation=40),
    P("Metal Snare", "snare", "fm", "snare", oscWave=SAW, oscCoarse=66, pitchAmount=24, pitchDecay=12, snareMix=60, noiseFreq=110, decay=32, slope=22, filterType=BP, filterFreq=108, filterReso=96, drive=70),
    P("Lofi Snare", "snare", "breakbeat", "snare", oscCoarse=51, pitchAmount=48, pitchDecay=18, snareMix=92, noiseFreq=104, decay=30, slope=26, filterFreq=100, decimation=40, drive=60, transWave=SNR, transVolume=50, transPitch=18),
    P("Brush", "snare", "darkdisco", "snare", oscCoarse=56, pitchAmount=10, snareMix=124, noiseFreq=80, attack=14, decay=40, slope=50, filterType=BP, filterFreq=100, filterReso=16, drive=30),
    P("Piccolo", "snare", "909", "snare", oscCoarse=64, pitchAmount=52, pitchDecay=12, snareMix=72, noiseFreq=126, decay=20, slope=14, filterType=HP, filterFreq=70, drive=56),
    P("Fat Snare", "snare", "808", "snare", oscCoarse=43, pitchAmount=64, pitchDecay=24, snareMix=90, noiseFreq=112, decay=44, slope=30, filterType=BP, filterFreq=104, filterReso=20, drive=76),
    P("Glitch Snare", "snare", "glitch", "snare", oscWave=REC, oscCoarse=57, pitchAmount=82, pitchDecay=10, snareMix=88, noiseFreq=114, repeat=2, attack=6, decay=28, slope=24, decimation=28, filterType=NOTCH, filterFreq=96, filterReso=60, drive=78),
    # ------------------------------------------------------------------------------------------------------- clap (12)
    P("Clap 808", "clap", "808", "snare", repeat=3, attack=24, decay=44, slope=30, snareMix=124, noiseFreq=110, filterType=BP, filterFreq=96, filterReso=40, drive=56),
    P("Clap 909", "clap", "909", "snare", repeat=4, attack=20, decay=38, slope=26, snareMix=120, noiseFreq=120, filterType=BP, filterFreq=104, filterReso=36, transWave=CLP, transVolume=50, transPitch=25, drive=66),
    P("Shrapnel Clap", "clap", "industrial", "snare", repeat=4, attack=30, decay=50, snareMix=120, noiseFreq=115, filterType=BP, filterFreq=100, filterReso=60, drive=90),
    P("Tight Clap", "clap", "techno", "snare", repeat=2, attack=14, decay=24, slope=18, snareMix=122, noiseFreq=124, filterType=BP, filterFreq=110, filterReso=30, drive=70),
    P("Hall Clap", "clap", "darkdisco", "snare", repeat=4, attack=26, decay=60, slope=46, snareMix=126, noiseFreq=104, filterType=BP, filterFreq=92, filterReso=46, drive=50),
    P("Grit Clap", "clap", "industrial", "snare", repeat=5, attack=18, decay=40, slope=30, snareMix=118, noiseFreq=96, filterType=PEAK, filterFreq=94, filterReso=74, filterDrive=60, drive=92, decimation=64),
    P("Lofi Clap", "clap", "breakbeat", "snare", repeat=3, attack=22, decay=36, slope=28, snareMix=124, noiseFreq=108, filterType=BP, filterFreq=98, filterReso=30, decimation=44, drive=60),
    P("Snap Clap", "clap", "electro", "snare", repeat=3, attack=12, decay=30, slope=20, snareMix=110, noiseFreq=124, oscCoarse=70, pitchAmount=90, pitchDecay=8, transWave=SNAP, transVolume=70, transPitch=80, filterType=HP, filterFreq=82, drive=72),
    P("Stutter Clap", "clap", "glitch", "snare", repeat=12, attack=6, decay=34, slope=26, snareMix=124, noiseFreq=118, filterType=BP, filterFreq=106, filterReso=50, decimation=80, drive=66),
    P("Metal Clap", "clap", "fm", "snare", repeat=3, attack=20, decay=40, slope=30, snareMix=92, oscWave=SAW, oscCoarse=76, pitchAmount=10, noiseFreq=118, filterType=BP, filterFreq=112, filterReso=88, drive=72),
    P("Garage Clap", "clap", "ukbass", "snare", repeat=2, attack=18, decay=32, slope=22, snareMix=126, noiseFreq=126, filterType=HP, filterFreq=90, filterReso=40, drive=60),
    P("Wide Clap", "clap", "electro", "snare", repeat=6, attack=16, decay=56, slope=36, snareMix=124, noiseFreq=90, filterType=UBP, filterFreq=80, filterReso=70, drive=62),
    # ------------------------------------------------------------------------------------------------- closed hat (12)
    P("Hat 808", "closedHat", "808", "hihat", oscWave=REC, oscCoarse=88, modWave=REC, modCoarse=95, fmAmount=100, mod2Wave=REC, mod2Coarse=102, fm2Amount=90, decay=6, filterFreq=108, filterReso=20, drive=60),
    P("Hat 909", "closedHat", "909", "hihat", oscWave=REC, oscCoarse=92, modWave=NOISE, modCoarse=127, fmAmount=110, mod2Wave=REC, mod2Coarse=99, fm2Amount=60, decay=5, filterFreq=112, filterReso=30, transWave=HAT, transVolume=30, transPitch=25, drive=66),
    P("Foundry Hat", "closedHat", "industrial", "hihat", oscWave=REC, oscCoarse=90, modWave=REC, modCoarse=101, fmAmount=110, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=80, filterFreq=105, filterReso=30, decay=6, drive=80),
    P("Tick Hat", "closedHat", "techno", "hihat", oscWave=SINE, oscCoarse=96, modWave=SINE, modCoarse=118, fmAmount=120, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=100, decay=4, slope=8, filterFreq=116, filterReso=10, drive=70),
    P("Electro Hat", "closedHat", "electro", "hihat", oscWave=SAW, oscCoarse=84, modWave=REC, modCoarse=91, fmAmount=90, mod2Wave=SAW, mod2Coarse=107, fm2Amount=70, decay=7, slope=10, filterFreq=100, filterReso=56, drive=64),
    P("Break Hat", "closedHat", "breakbeat", "hihat", oscWave=NOISE, oscCoarse=127, modWave=REC, modCoarse=88, fmAmount=60, mod2Wave=NOISE, mod2Coarse=120, fm2Amount=80, decay=8, slope=12, filterType=BP, filterFreq=112, filterReso=26, decimation=90, drive=60),
    P("Shuffle Hat", "closedHat", "ukbass", "hihat", oscWave=SINE, oscCoarse=100, modWave=NOISE, modCoarse=127, fmAmount=127, mod2Wave=SINE, mod2Coarse=113, fm2Amount=60, decay=4, slope=4, filterFreq=118, filterReso=18, drive=56),
    P("Disco Hat", "closedHat", "darkdisco", "hihat", oscWave=REC, oscCoarse=86, modWave=SINE, modCoarse=97, fmAmount=100, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=90, decay=10, slope=16, filterFreq=102, filterReso=36, drive=60),
    P("FM Chip Hat", "closedHat", "fm", "hihat", oscWave=SINE, oscCoarse=82, modWave=SINE, modCoarse=107, fmAmount=127, mod2Wave=SINE, mod2Coarse=121, fm2Amount=110, decay=5, slope=6, filterFreq=96, filterReso=40, drive=62),
    P("Crush Hat", "closedHat", "glitch", "hihat", oscWave=PWM, oscCoarse=96, pwm=80, modWave=REC, modCoarse=104, fmAmount=100, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=70, decay=5, decimation=70, filterFreq=104, drive=72),
    P("Rust Hat", "closedHat", "industrial", "hihat", oscWave=SAW, oscCoarse=78, modWave=SAW, modCoarse=93, fmAmount=120, mod2Wave=REC, mod2Coarse=110, fm2Amount=100, decay=9, slope=8, filterType=PEAK, filterFreq=106, filterReso=70, filterDrive=60, drive=96),
    P("Pedal Hat", "closedHat", "909", "hihat", oscWave=REC, oscCoarse=94, modWave=NOISE, modCoarse=127, fmAmount=96, mod2Wave=REC, mod2Coarse=97, fm2Amount=70, attack=6, decay=12, slope=20, filterFreq=104, filterReso=20, drive=54),
    # --------------------------------------------------------------------------------------------------- open hat (12)
    P("Open 808", "openHat", "808", "hihat", hatOpen=1, oscWave=REC, oscCoarse=88, modWave=REC, modCoarse=95, fmAmount=100, mod2Wave=REC, mod2Coarse=102, fm2Amount=90, openDecay=36, slope=20, filterFreq=108, filterReso=20, drive=60),
    P("Open 909", "openHat", "909", "hihat", hatOpen=1, oscWave=REC, oscCoarse=92, modWave=NOISE, modCoarse=127, fmAmount=110, mod2Wave=REC, mod2Coarse=99, fm2Amount=60, openDecay=44, slope=24, filterFreq=112, filterReso=30, transWave=HAT, transVolume=30, transPitch=25, drive=66),
    P("Foundry Open", "openHat", "industrial", "hihat", hatOpen=1, oscWave=REC, oscCoarse=90, modWave=REC, modCoarse=101, fmAmount=110, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=80, filterFreq=105, filterReso=30, decay=6, openDecay=40, drive=80),
    P("Techno Open", "openHat", "techno", "hihat", hatOpen=1, oscWave=SINE, oscCoarse=96, modWave=SINE, modCoarse=118, fmAmount=120, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=100, openDecay=30, slope=10, filterFreq=116, filterReso=14, drive=72),
    P("Electro Open", "openHat", "electro", "hihat", hatOpen=1, oscWave=SAW, oscCoarse=84, modWave=REC, modCoarse=91, fmAmount=90, mod2Wave=SAW, mod2Coarse=107, fm2Amount=70, openDecay=40, slope=28, filterFreq=100, filterReso=60, drive=64),
    P("Break Open", "openHat", "breakbeat", "hihat", hatOpen=1, oscWave=NOISE, oscCoarse=127, modWave=REC, modCoarse=88, fmAmount=60, mod2Wave=NOISE, mod2Coarse=120, fm2Amount=80, openDecay=38, slope=26, filterType=BP, filterFreq=112, filterReso=26, decimation=88, drive=60),
    P("Sizzle", "openHat", "ukbass", "hihat", hatOpen=1, oscWave=SINE, oscCoarse=100, modWave=NOISE, modCoarse=127, fmAmount=127, mod2Wave=SINE, mod2Coarse=113, fm2Amount=60, openDecay=26, slope=8, filterFreq=120, filterReso=24, drive=58),
    P("Disco Open", "openHat", "darkdisco", "hihat", hatOpen=1, oscWave=REC, oscCoarse=86, modWave=SINE, modCoarse=97, fmAmount=100, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=90, openDecay=52, slope=34, filterFreq=102, filterReso=36, drive=60),
    P("FM Open", "openHat", "fm", "hihat", hatOpen=1, oscWave=SINE, oscCoarse=82, modWave=SINE, modCoarse=107, fmAmount=127, mod2Wave=SINE, mod2Coarse=121, fm2Amount=110, openDecay=42, slope=20, filterFreq=96, filterReso=44, drive=62),
    P("Crush Open", "openHat", "glitch", "hihat", hatOpen=1, oscWave=PWM, oscCoarse=96, pwm=80, modWave=REC, modCoarse=104, fmAmount=100, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=70, openDecay=34, slope=16, decimation=70, filterFreq=104, drive=72),
    P("Steam Open", "openHat", "industrial", "hihat", hatOpen=1, oscWave=NOISE, oscCoarse=127, modWave=SAW, modCoarse=86, fmAmount=80, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=110, attack=20, openDecay=46, slope=40, filterType=HP, filterFreq=96, filterReso=50, filterDrive=60, drive=90),
    P("Swell Open", "openHat", "darkdisco", "hihat", hatOpen=1, oscWave=REC, oscCoarse=94, modWave=NOISE, modCoarse=127, fmAmount=96, mod2Wave=REC, mod2Coarse=97, fm2Amount=70, attack=34, openDecay=40, slope=30, filterFreq=106, filterReso=26, drive=56),
    # -------------------------------------------------------------------------------------------------------- tom (12)
    P("Low Tom 808", "tom", "808", "drum", oscCoarse=38, pitchAmount=34, pitchDecay=46, pitchSlope=40, decay=56, slope=40, drive=46),
    P("Mid Tom 808", "tom", "808", "drum", oscCoarse=45, pitchAmount=24, pitchDecay=34, pitchSlope=40, decay=44, slope=48, transWave=OFFSET, transVolume=30, drive=50),
    P("Hi Tom 808", "tom", "808", "drum", oscCoarse=53, pitchAmount=20, pitchDecay=28, pitchSlope=40, decay=36, slope=54, transWave=TICK, transVolume=30, transPitch=25, filterFreq=112, filterReso=20, drive=46),
    P("Tom 909", "tom", "909", "drum", oscWave=TRI, oscCoarse=45, pitchAmount=42, pitchDecay=30, decay=40, slope=50, transWave=TOM, transVolume=60, transPitch=25, filterFreq=104, filterReso=16, drive=66),
    P("Girder Tom", "tom", "industrial", "drum", mixMode=1, oscWave=REC, oscCoarse=40, modWave=SAW, modCoarse=47, fmAmount=50, pitchAmount=60, pitchDecay=50, decay=60, filterType=BP, filterFreq=80, filterReso=70, drive=90),
    P("Syn Tom", "tom", "electro", "drum", oscWave=TRI, oscCoarse=43, pitchAmount=70, pitchDecay=56, pitchSlope=60, decay=52, slope=40, drive=60),
    P("Hex Tom", "tom", "electro", "drum", mixMode=1, oscCoarse=48, modWave=NOISE, modCoarse=110, fmAmount=30, pitchAmount=50, pitchDecay=44, decay=40, slope=50, filterFreq=96, filterReso=40, drive=62),
    P("Rave Tom", "tom", "techno", "drum", oscWave=SAW, oscCoarse=42, pitchAmount=48, pitchDecay=34, decay=44, slope=52, filterFreq=82, filterReso=60, filterDrive=50, drive=74),
    P("Dub Tom", "tom", "ukbass", "drum", oscCoarse=36, pitchAmount=34, pitchDecay=60, pitchSlope=70, decay=66, slope=40, filterFreq=64, filterReso=76, drive=54),
    P("FM Tom", "tom", "fm", "drum", oscCoarse=44, modCoarse=58, fmAmount=84, pitchAmount=40, pitchDecay=36, decay=42, slope=50, drive=58),
    P("Disco Tom", "tom", "darkdisco", "drum", oscWave=TRI, oscCoarse=50, pitchAmount=58, pitchDecay=48, pitchSlope=52, decay=48, slope=46, filterFreq=94, filterReso=46, drive=58),
    P("Bit Tom", "tom", "glitch", "drum", oscWave=REC, oscCoarse=47, pitchAmount=54, pitchDecay=40, decay=36, slope=56, decimation=36, filterFreq=90, filterReso=30, drive=66),
    # ------------------------------------------------------------------------------------------------- rim / perc (12)
    P("Rim 808", "perc", "808", "snare", oscWave=TRI, oscCoarse=79, pitchAmount=20, pitchDecay=6, snareMix=24, noiseFreq=120, decay=7, slope=6, filterType=HP, filterFreq=90, transWave=RIM, transVolume=70, transPitch=25, drive=64),
    P("Piston Rim", "perc", "industrial", "snare", snareMix=20, oscWave=SAW, oscCoarse=70, pitchAmount=70, pitchDecay=15, decay=20, filterType=HP, filterFreq=70, filterReso=60, transWave=RIM, transVolume=100, transPitch=34, drive=100),
    P("Cowbell", "perc", "808", "drum", mixMode=1, oscWave=REC, oscCoarse=73, modWave=REC, modCoarse=80, fmAmount=64, pitchAmount=0, decay=24, slope=30, filterType=BP, filterFreq=104, filterReso=40, drive=60),
    P("Clave", "perc", "909", "drum", oscCoarse=88, pitchAmount=12, pitchDecay=6, decay=8, slope=10, transWave=CLK, transVolume=30, transPitch=40, drive=56),
    P("Static Zap", "perc", "electro", "drum", oscWave=NOISE, oscCoarse=100, pitchAmount=127, pitchDecay=25, decay=35, filterFreq=90, filterReso=100, drive=110, decimation=50),
    P("Bitgrinder", "perc", "glitch", "drum", oscWave=PWM, oscCoarse=33, pwm=70, modWave=NOISE, modCoarse=80, fmAmount=60, pitchAmount=80, pitchDecay=35, decay=50, decimation=25, drive=96, transWave=CLP, transVolume=70, transPitch=34),
    P("Anvil", "perc", "fm", "cymbal", oscWave=SINE, oscCoarse=70, modWave=SINE, modCoarse=83, fmAmount=90, mod2Wave=SINE, mod2Coarse=94, fm2Amount=70, decay=60, filterType=HP, filterFreq=55, filterReso=40, drive=70, transWave=CLK, transVolume=60, transPitch=34),
    P("Shaker", "perc", "breakbeat", "hihat", oscWave=NOISE, oscCoarse=127, modWave=NOISE, modCoarse=127, fmAmount=100, mod2Wave=NOISE, mod2Coarse=110, fm2Amount=100, attack=18, decay=10, slope=30, filterType=BP, filterFreq=114, filterReso=20, drive=50),
    P("Conga", "perc", "darkdisco", "drum", oscCoarse=57, pitchAmount=24, pitchDecay=18, decay=24, slope=40, transWave=OFFSET, transVolume=40, filterFreq=110, drive=52),
    P("Block", "perc", "techno", "drum", oscWave=TRI, oscCoarse=76, modCoarse=88, fmAmount=40, pitchAmount=30, pitchDecay=8, decay=12, slope=20, filterType=BP, filterFreq=110, filterReso=50, drive=60),
    P("Blip", "perc", "ukbass", "drum", oscCoarse=84, pitchAmount=60, pitchDecay=10, pitchSlope=10, decay=14, slope=30, drive=50),
    P("Drip", "perc", "glitch", "drum", oscCoarse=64, pitchAmount=100, pitchDecay=16, pitchSlope=4, decay=20, slope=34, filterType=BP, filterFreq=100, filterReso=90, transWave=DRIP, transVolume=50, transPitch=25, drive=56),
    # ----------------------------------------------------------------------------------------------------- cymbal (12)
    P("Crash 808", "cymbal", "808", "cymbal", oscWave=REC, oscCoarse=88, modWave=REC, modCoarse=95, fmAmount=100, mod2Wave=REC, mod2Coarse=102, fm2Amount=70, decay=96, slope=10, filterFreq=88, filterReso=40, drive=60),
    P("Crash 909", "cymbal", "909", "cymbal", oscWave=NOISE, oscCoarse=127, modWave=REC, modCoarse=92, fmAmount=100, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=110, decay=100, slope=6, filterFreq=70, filterReso=24, transWave=HAT, transVolume=40, transPitch=20, drive=64),
    P("Sheet Metal", "cymbal", "industrial", "cymbal", oscWave=SINE, oscCoarse=80, modWave=SINE, modCoarse=99, fmAmount=115, mod2Wave=REC, mod2Coarse=87, fm2Amount=95, filterFreq=85, filterReso=45, decay=78, slope=20, drive=85),
    P("Ride Bell", "cymbal", "fm", "cymbal", oscWave=SINE, oscCoarse=84, modWave=SINE, modCoarse=103, fmAmount=70, mod2Wave=SINE, mod2Coarse=110, fm2Amount=50, decay=84, slope=24, filterType=BP, filterFreq=96, filterReso=30, drive=56),
    P("Ride Ping", "cymbal", "techno", "cymbal", oscWave=REC, oscCoarse=90, modWave=SINE, modCoarse=101, fmAmount=90, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=40, decay=80, slope=30, filterFreq=88, filterReso=34, transWave=TICK, transVolume=40, transPitch=30, drive=60),
    P("China", "cymbal", "industrial", "cymbal", oscWave=SAW, oscCoarse=76, modWave=SAW, modCoarse=89, fmAmount=120, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=110, decay=90, slope=14, filterType=PEAK, filterFreq=92, filterReso=64, filterDrive=60, drive=96),
    P("Electro Crash", "cymbal", "electro", "cymbal", oscWave=NOISE, oscCoarse=127, modWave=SAW, modCoarse=96, fmAmount=110, mod2Wave=REC, mod2Coarse=108, fm2Amount=70, decay=82, slope=20, filterType=BP, filterFreq=96, filterReso=70, drive=66),
    P("Splash", "cymbal", "breakbeat", "cymbal", oscWave=NOISE, oscCoarse=127, modWave=REC, modCoarse=100, fmAmount=90, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=100, decay=72, slope=4, filterFreq=90, filterReso=20, decimation=96, drive=60),
    P("Reverse", "cymbal", "ukbass", "cymbal", oscWave=NOISE, oscCoarse=127, modWave=SINE, modCoarse=97, fmAmount=80, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=90, attack=86, decay=30, slope=60, filterFreq=82, filterReso=30, drive=58),
    P("Gong", "cymbal", "darkdisco", "cymbal", oscWave=SINE, oscCoarse=66, modWave=SINE, modCoarse=77, fmAmount=100, mod2Wave=NOISE, mod2Coarse=127, fm2Amount=30, decay=104, slope=30, filterType=LP, filterFreq=110, filterReso=30, drive=58),
    P("Trash Crash", "cymbal", "glitch", "cymbal", oscWave=PWM, oscCoarse=86, pwm=90, modWave=NOISE, modCoarse=127, fmAmount=120, mod2Wave=REC, mod2Coarse=99, fm2Amount=80, decay=88, slope=16, decimation=64, filterFreq=84, drive=76),
    P("Bell Ring", "cymbal", "fm", "cymbal", oscWave=SINE, oscCoarse=79, modWave=SINE, modCoarse=91, fmAmount=60, mod2Wave=SINE, mod2Coarse=106, fm2Amount=40, decay=92, slope=40, filterType=LP, filterFreq=110, filterReso=20, drive=50),
]
# fmt: on


def values(model, changes):
    """The preset's full Patch::Id-ordered values: the model's init values with the preset's changes"""
    v = {k: 0 for k in IDS}
    v.update(INIT_COMMON)
    v.update(INIT[model])
    v.update(changes)
    return v


def value_list(preset):
    v = values(preset["model"], preset["changes"])
    return [v[k] for k in IDS]


# Drum machines (SHIFT + SELECT on a drum-synth sound, src/deluge/processing/drum_synth/machines.h): browse order.
# Each machine is one factory preset, chosen because its synthesis differs from the other machines of its family:
# waveforms, FM or mix, transient type, filter type, repeat count or decimation (the unit tests check this). Machines
# that would need DSP the engine doesn't have (acoustic models, resonators, FM snare) aren't listed.
# (id, name, 4-letter name, preset). Ids go into saved files: never reuse or renumber one, only append.
# fmt: off
MACHINES = [
    (0, "BD CLASSIC", "BDCL", "Boom 808"),
    (1, "BD PUNCH", "BDPN", "Punch 909"),
    (2, "BD HARD", "BDHD", "Hard 909"),
    (3, "BD FM", "BDFM", "FM Thud"),
    (4, "BD SUB", "BDSB", "Sub Weight"),
    (5, "BD METAL", "BDMT", "Furnace Kick"),
    (6, "BD NOISE", "BDNZ", "Noise Kick"),
    (7, "BD CRUSH", "BDCR", "Crushed Kick"),
    (8, "SD ANALOG", "SDAN", "Snare 808"),
    (9, "SD PCM", "SDPC", "Snare 909"),
    (10, "SD NOISE", "SDNZ", "Brush"),
    (11, "SD METAL", "SDMT", "Metal Snare"),
    (12, "SD INDUST", "SDIN", "Grind Snare"),
    (13, "SD GLITCH", "SDGL", "Glitch Snare"),
    (14, "CP ANALOG", "CPAN", "Clap 808"),
    (15, "CP SNAP", "CPSN", "Snap Clap"),
    (16, "CP MULTI", "CPMU", "Stutter Clap"),
    (17, "CP DIGITAL", "CPDG", "Lofi Clap"),
    (18, "CP METAL", "CPMT", "Metal Clap"),
    (19, "CH ANALOG", "CHAN", "Hat 808"),
    (20, "CH METAL", "CHMT", "Foundry Hat"),
    (21, "CH FM", "CHFM", "FM Chip Hat"),
    (22, "CH NOISE", "CHNZ", "Break Hat"),
    (23, "CH DIGITAL", "CHDG", "Crush Hat"),
    (24, "OH ANALOG", "OHAN", "Open 808"),
    (25, "OH METAL", "OHMT", "Foundry Open"),
    (26, "OH FM", "OHFM", "FM Open"),
    (27, "OH NOISE", "OHNZ", "Steam Open"),
    (28, "OH DIGITAL", "OHDG", "Crush Open"),
    (29, "LT ANALOG", "LTAN", "Low Tom 808"),
    (30, "LT PERC", "LTPC", "Tom 909"),
    (31, "LT METAL", "LTMT", "Girder Tom"),
    (32, "LT NOISE", "LTNZ", "Hex Tom"),
    (33, "LT DIGITAL", "LTDG", "Bit Tom"),
    (34, "RS ANALOG", "RSAN", "Rim 808"),
    (35, "RS WOOD", "RSWD", "Block"),
    (36, "RS CLICK", "RSCK", "Clave"),
    (37, "RS METAL", "RSMT", "Anvil"),
    (38, "RS BELL", "RSBL", "Cowbell"),
    (39, "CY METAL", "CYMT", "Sheet Metal"),
    (40, "CY ANALOG", "CYAN", "Crash 808"),
    (41, "CY FM", "CYFM", "Ride Bell"),
    (42, "CY NOISE", "CYNZ", "Splash"),
    (43, "CY CHINA", "CYCH", "China"),
    (44, "CY DIGITAL", "CYDG", "Trash Crash"),
]
# fmt: on
