#pragma once
// One table drives the engine, the host parameters, the presets and the interface.
enum P {
    inTrim, inChan, gateThr, gateRel,
    pqOn, pqLoF, pqLoG, pqLoQ, pqMidF, pqMidG, pqMidQ, pqHiF, pqHiG, pqHiQ,
    mxrOn, m100, m200, m400, m800, m1k6, m3k2, mxrLvl,
    ampModel, gain, bass, mid, treble, pres,
    wetAmp, hotAmp, flMix, flRate, chMix,
    cabMode, mic, micPos, room, lowCut, highCut,
    dblOn, dblMs, outLvl,
    gateOn, ampOn, cabOn, cabModel,
    whOn, whPitch, whMix, waOn, waPos, waRes, drOn, drDrive, drTone, drLevel,
    flOn, fpRate, fpDepth, fpFb, fpMix, mqOn, mqAmt, chOn, chRate, dlOn, dlTime, dlFb, dlMix, rvOn, rvSize, rvMix, humMode, squeal,
    numP
};

struct ParamInfo { const char* id; const char* name; float lo, hi, def; const char* unit; const char* choices; bool log; };

inline constexpr ParamInfo kParams[numP] = {
    {"inTrim","Input",-24,24,0,"dB",nullptr,false},
    {"inChan","Input Channel",0,2,0,"","Left|Right|Sum",false},
    {"gateThr","Gate Threshold",-90,-20,-58,"dB",nullptr,false},
    {"gateRel","Gate Release",10,400,60,"ms",nullptr,true},
    {"pqOn","Parametric On",0,1,1,"","Off|On",false},
    {"pqLoF","PQ Low Freq",40,500,110,"Hz",nullptr,true},
    {"pqLoG","PQ Low Gain",-18,18,0,"dB",nullptr,false},
    {"pqLoQ","PQ Low Q",0.3f,5,0.8f,"",nullptr,true},
    {"pqMidF","PQ Mid Freq",200,3000,700,"Hz",nullptr,true},
    {"pqMidG","PQ Mid Gain",-18,18,0,"dB",nullptr,false},
    {"pqMidQ","PQ Mid Q",0.3f,5,0.8f,"",nullptr,true},
    {"pqHiF","PQ High Freq",1000,10000,4000,"Hz",nullptr,true},
    {"pqHiG","PQ High Gain",-18,18,0,"dB",nullptr,false},
    {"pqHiQ","PQ High Q",0.3f,5,0.8f,"",nullptr,true},
    {"mxrOn","Six Band On",0,1,1,"","Off|On",false},
    {"m100","100 Hz",-18,18,0,"dB",nullptr,false},
    {"m200","200 Hz",-18,18,0,"dB",nullptr,false},
    {"m400","400 Hz",-18,18,0,"dB",nullptr,false},
    {"m800","800 Hz",-18,18,0,"dB",nullptr,false},
    {"m1k6","1.6 kHz",-18,18,0,"dB",nullptr,false},
    {"m3k2","3.2 kHz",-18,18,0,"dB",nullptr,false},
    {"mxrLvl","EQ Push",-12,18,0,"dB",nullptr,false},
    {"ampModel","Amp",0,4,1,"","Early 80s Combo|RG100|Century 200|Late Randall|Tube Head",false},
    {"gain","Gain",0,10,7,"",nullptr,false},
    {"bass","Bass",0,10,5,"",nullptr,false},
    {"mid","Mid",0,10,5,"",nullptr,false},
    {"treble","Treble",0,10,5,"",nullptr,false},
    {"pres","Presence",0,10,5,"",nullptr,false},
    {"wetAmp","Flanged Amp",0,1,0,"",nullptr,false},
    {"hotAmp","Hot Amp",0,1,0,"",nullptr,false},
    {"flMix","Flanger Depth",0,1,0.5f,"",nullptr,false},
    {"flRate","Flanger Rate",0.03f,5,0.12f,"Hz",nullptr,true},
    {"chMix","Chorus Mix",0,1,0.4f,"",nullptr,false},
    {"cabMode","Cabinet Source",0,1,0,"","Built-in|Loaded IR",false},
    {"mic","Mic",0,1,0,"","Dynamic 57|Dynamic 58",false},
    {"micPos","Mic Position",0,10,3,"",nullptr,false},
    {"room","Room",0,1,0.05f,"",nullptr,false},
    {"lowCut","Low Cut",30,200,70,"Hz",nullptr,true},
    {"highCut","High Cut",3000,16000,9000,"Hz",nullptr,true},
    {"dblOn","Doubler",0,1,1,"","Off|On",false},
    {"dblMs","Double Delay",5,35,17,"ms",nullptr,false},
    {"outLvl","Output",-30,18,0,"dB",nullptr,false},
    {"gateOn","Gate On",0,1,1,"","Off|On",false},
    {"ampOn","Amp On",0,1,1,"","Off|On",false},
    {"cabOn","Cabinet On",0,1,1,"","Off|On",false},
    {"cabModel","Cabinet",0,3,1,"","2x12 Combo|4x12 Solid State|4x12 Vintage|4x12 Oversized",false},
    {"whOn","Pitch On",0,1,0,"","Off|On",false},
    {"whPitch","Pitch Shift",-12,24,12,"st",nullptr,false},
    {"whMix","Pitch Mix",0,1,1,"",nullptr,false},
    {"waOn","Wah On",0,1,0,"","Off|On",false},
    {"waPos","Wah Pedal",0,10,5,"",nullptr,false},
    {"waRes","Wah Resonance",0,10,5,"",nullptr,false},
    {"drOn","Drive On",0,1,0,"","Off|On",false},
    {"drDrive","Drive",0,10,3,"",nullptr,false},
    {"drTone","Drive Tone",0,10,5,"",nullptr,false},
    {"drLevel","Drive Level",-12,18,4,"dB",nullptr,false},
    {"flOn","Flanger On",0,1,0,"","Off|On",false},
    {"fpRate","Flanger Speed",0.03f,5,0.15f,"Hz",nullptr,true},
    {"fpDepth","Flanger Width",0,1,0.6f,"",nullptr,false},
    {"fpFb","Flanger Regen",0,0.9f,0.4f,"",nullptr,false},
    {"fpMix","Flanger Mix",0,1,0.4f,"",nullptr,false},
    {"mqOn","Match On",0,1,1,"","Off|On",false},
    {"mqAmt","Match Amount",0,1,1,"",nullptr,false},
    {"chOn","Chorus On",0,1,0,"","Off|On",false},
    {"chRate","Chorus Rate",0.1f,6,0.7f,"Hz",nullptr,true},
    {"dlOn","Delay On",0,1,0,"","Off|On",false},
    {"dlTime","Delay Time",40,900,320,"ms",nullptr,true},
    {"dlFb","Delay Repeats",0,0.85f,0.25f,"",nullptr,false},
    {"dlMix","Delay Mix",0,1,0.2f,"",nullptr,false},
    {"rvOn","Reverb On",0,1,0,"","Off|On",false},
    {"rvSize","Reverb Size",0,1,0.4f,"",nullptr,false},
    {"rvMix","Reverb Mix",0,1,0.15f,"",nullptr,false},
    {"humMode","Hum Filter",0,2,1,"","Off|Hum|Hum + Squeal",false},
    {"squeal","Squeal",0,10,5,"",nullptr,false},
};

// Movable blocks of the signal chain. An order is packed four bits per slot so the audio thread reads it in one go.
enum B { bPitch, bWah, bDrive, bPq, bSix, bAmp, bGate, bFlanger, bCab, bMatch, bChorus, bDelay, bReverb, bDouble, numB };
inline constexpr int kOnParam[numB] = { whOn, waOn, drOn, pqOn, mxrOn, ampOn, gateOn, flOn, cabOn, mqOn, chOn, dlOn, rvOn, dblOn };
inline constexpr unsigned long long packOrder (const int* o) { unsigned long long v = 0; for (int i = 0; i < numB; ++i) v |= (unsigned long long) o[i] << (4 * i); return v; }
inline constexpr int slotOf (unsigned long long v, int i) { return (int) ((v >> (4 * i)) & 15); }
// Dime, after Vulgar: "I run my guitar out into a Furman PQ-4, MXR Blue six-band EQ, into my Rocktron Hush 2-B noise gate, and into the amps."
// Wah and Whammy sat between guitar and rig, the MXR flanger/doubler in the amp's loop, and delay was added by the soundman, after the
// microphone. The order never changed; what changed from album to album is which units were in use, and the presets switch those.
inline constexpr int kDefaultOrder[numB] = { bWah, bPitch, bDrive, bPq, bSix, bGate, bAmp, bFlanger, bChorus, bCab, bMatch, bDouble, bDelay, bReverb };
inline constexpr int kBands = 22;                      // third octaves from 80 Hz to 10 kHz
inline double bandHz (int i) { double f = 80; for (int k = 0; k < i; ++k) f *= 1.2599210498948732; return f; }
