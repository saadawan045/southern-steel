#pragma once
#include "Params.h"
#include <vector>
#include <utility>

// "Documented" lists only what a source states. "Voiced" marks what was set by ear-style judgement, not by a source.
struct Preset { const char* name; const char* year; const char* evidence; const char* note; std::vector<std::pair<P, float>> v; };

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = {
    { "Metal Magic", "1983", "Evidence: weak",
      "No recording rig is documented. Voiced as a bright, moderate-gain early 80s solid-state combo.",
      {{ampModel,0},{gain,5.6f},{bass,4.5f},{mid,6},{treble,6},{pres,5.5f},{m400,2},{m800,4},{m1k6,2},{pqOn,0},
       {gateThr,-68},{gateRel,150},{micPos,4},{room,0.35f},{lowCut,95},{highCut,8000},{dblMs,22},
       {gain,4.6f},{cabModel,0},{rvOn,1},{rvSize,0.35f},{rvMix,0.28f}} },
    { "Projects in the Jungle", "1984", "Evidence: weak",
      "No recording rig is documented. Voiced a little hotter and wetter than the debut.",
      {{ampModel,0},{gain,6.4f},{bass,5},{mid,5.8f},{treble,6.4f},{pres,6},{m400,2},{m800,5},{m1k6,3},{pqOn,0},
       {gateThr,-66},{gateRel,130},{micPos,3.5f},{room,0.3f},{lowCut,90},{highCut,8500},{dblMs,21},
       {gain,5.6f},{cabModel,0},{rvOn,1},{rvSize,0.5f},{rvMix,0.3f},{chOn,1},{chMix,0.35f}} },
    { "I Am the Night", "1985", "Evidence: weak",
      "No recording rig is documented. Voiced with more gain and upper-mid bite.",
      {{ampModel,0},{gain,7.4f},{bass,5},{mid,5.2f},{treble,6.8f},{pres,6.4f},{m400,3},{m800,6},{m1k6,4},{m3k2,1},{pqOn,0},
       {gateThr,-64},{gateRel,110},{micPos,3},{room,0.26f},{lowCut,88},{highCut,9000},{dblMs,20},
       {gain,6.8f},{cabModel,2},{rvOn,1},{rvSize,0.65f},{rvMix,0.32f},{dlOn,1},{dlTime,290},{dlFb,0.15f},{dlMix,0.1f}} },
    { "Power Metal", "1988", "Evidence: weak",
      "No recording rig is documented. Voiced as the bridge between the 80s records and the RG100 sound.",
      {{ampModel,1},{gain,5.6f},{bass,5},{mid,5},{treble,6.4f},{pres,6.2f},{m200,1},{m400,3},{m800,5},{m1k6,4},{m3k2,2},{pqMidF,650},{pqMidG,-2},
       {gateThr,-62},{gateRel,90},{micPos,2.8f},{room,0.18f},{lowCut,85},{highCut,9500},{dblMs,19},
       {gain,5.8f},{cabModel,2},{drOn,1},{drDrive,2.5f},{drTone,6},{drLevel,3},{rvOn,1},{rvSize,0.4f},{rvMix,0.16f}} },
    { "Cowboys from Hell", "1990", "Evidence: amp good, rest thin",
      "Documented: Randall RG100 head. The tight gate, EQ push and bright scooped voicing are judgement.",
      {{ampModel,1},{gain,7.2f},{bass,6},{mid,2.8f},{treble,7.6f},{pres,7.2f},{m200,2},{m400,4},{m800,7},{m1k6,5},{m3k2,3},
       {pqLoF,110},{pqLoG,2},{pqMidF,650},{pqMidG,-6},{pqHiF,4200},{pqHiG,3},
       {gateThr,-56},{gateRel,40},{micPos,1.8f},{room,0.08f},{lowCut,80},{highCut,10500},{dblMs,17},
       {cabModel,1},{flOn,1},{fpRate,0.12f},{fpDepth,0.35f},{fpFb,0.15f},{fpMix,0.22f},{rvOn,1},{rvSize,0.3f},{rvMix,0.12f}} },
    { "Vulgar Display of Power", "1992", "Evidence: fair (gear writers)",
      "Reported by gear writers: Randall Century 200. Voiced drier, tighter and harder in the low mids.",
      {{ampModel,2},{gain,7.6f},{bass,6.6f},{mid,2.6f},{treble,7.2f},{pres,6.8f},{m200,3},{m400,5},{m800,8},{m1k6,5},{m3k2,3},
       {pqLoF,95},{pqLoG,3},{pqMidF,700},{pqMidG,-7},{pqHiF,3600},{pqHiG,3},
       {gateThr,-54},{gateRel,28},{micPos,2.2f},{room,0.03f},{lowCut,72},{highCut,9800},{dblMs,14},
       {cabModel,1}} },
    { "Far Beyond Driven", "1994", "Evidence: strong (Dime, 1994)",
      "Documented: three Randalls at once - one flanged, one dry, one dry with more gain. Models and settings are not.",
      {{ampModel,2},{gain,7.8f},{bass,7},{mid,2},{treble,7.8f},{pres,7.6f},{m200,3},{m400,5},{m800,8},{m1k6,6},{m3k2,4},
       {pqLoF,85},{pqLoG,3.5f},{pqMidF,750},{pqMidG,-8},{pqHiF,4500},{pqHiG,4},
       {wetAmp,0.45f},{hotAmp,0.6f},{flMix,0.6f},{flRate,0.08f},
       {gateThr,-52},{gateRel,25},{micPos,1.4f},{room,0.03f},{lowCut,65},{highCut,11000},{dblMs,15},
       {cabModel,3}} },
    { "The Great Southern Trendkill", "1996", "Evidence: fair",
      "Reported: back to the old RG100, CE-1 chorus in the studio, occasional MXR flanger. Voiced raw and abrasive.",
      {{ampModel,1},{gain,8.6f},{bass,6.6f},{mid,3.2f},{treble,7.6f},{pres,8},{m200,2},{m400,5},{m800,9},{m1k6,7},{m3k2,4},
       {pqLoF,90},{pqLoG,3},{pqMidF,800},{pqMidG,-6},{pqHiF,4800},{pqHiG,4},{wetAmp,0.2f},{flMix,0.45f},{flRate,0.1f},
       {gateThr,-54},{gateRel,35},{micPos,1.2f},{room,0.07f},{lowCut,68},{highCut,11500},{dblMs,18},
       {gain,9.2f},{cabModel,1},{chOn,1},{chMix,0.15f}} },
    { "Reinventing the Steel", "2000", "Evidence: strong (producer)",
      "Documented: RG100, one SM58 about an inch from the cloth, Furman PQ4, MXR EQ. Goal: thicker, warmer, less fry.",
      {{ampModel,1},{gain,7.2f},{bass,6.8f},{mid,4.6f},{treble,5.8f},{pres,5},{m100,1},{m200,3},{m400,5},{m800,7},{m1k6,4},{m3k2,1},
       {pqLoF,120},{pqLoG,3},{pqMidF,600},{pqMidG,-4},{pqHiF,3400},{pqHiG,1.5f},{mic,1},
       {gateThr,-54},{gateRel,35},{micPos,3},{room,0.06f},{lowCut,62},{highCut,9000},{dblMs,16},
       {cabModel,3}} },
    { "New Found Power (Damageplan)", "2004", "Evidence: weak, sources conflict",
      "Sources disagree on the amp. Voiced as a late Randall: big lows, more mids. Try Tube Head for his late-2004 live amp.",
      {{ampModel,3},{gain,7.8f},{bass,7.2f},{mid,4.4f},{treble,6.4f},{pres,6},{m100,1},{m200,2},{m400,4},{m800,6},{m1k6,4},{m3k2,2},
       {pqLoF,95},{pqLoG,3},{pqMidF,580},{pqMidG,-4},{pqHiF,3800},{pqHiG,2},
       {gateThr,-54},{gateRel,30},{micPos,2.2f},{room,0.04f},{lowCut,58},{highCut,10000},{dblMs,16},
       {cabModel,3},{hotAmp,0.3f}} },
    { "Rebel Meets Rebel", "2006", "Evidence: weak",
      "No recording rig is documented. Voiced looser, with less gain and more mids to suit the country-metal material.",
      {{ampModel,1},{gain,5.8f},{bass,5.6f},{mid,5.6f},{treble,6},{pres,5.4f},{m400,3},{m800,5},{m1k6,3},{m3k2,1},
       {pqLoF,120},{pqLoG,1.5f},{pqMidF,600},{pqMidG,-2},{gateThr,-62},{gateRel,80},{mic,1},{micPos,2.8f},{room,0.14f},
       {lowCut,75},{highCut,9500},{dblMs,18},
       {gain,4.8f},{cabModel,2},{rvOn,1},{rvSize,0.45f},{rvMix,0.14f}} },
    };
    return list;
}

// Third-octave balance each album is voiced toward, at 80 160 320 640 1250 2500 5000 9000 Hz (dB).
// These are estimates of how the records sound, NOT measurements of them. The Match block replaces them with a real clip.
inline constexpr float kTarget[11][8] = {
    { -14, -6, -1,   0,  0, -3, -10, -24 }, { -12, -5, -3,  -2,  0, -1,  -6, -19 }, { -11, -4, -4,  -3, -1,  1,  -3, -15 }, { -9, -3, -5,  -6, -2,  2, -1, -13 },
    {  -8, -2, -6, -12, -6,  2,   2,  -7 }, {  -3,  1, -2,  -8, -3,  1,  -3, -15 }, {   1,  0, -8, -15, -8,  0,   2,  -9 }, { -5, -1, -3,  -5,  1,  2,  1,  -8 },
    {   0,  2,  1,  -3, -3, -4, -10, -23 }, {   2,  0, -4,  -6, -3, -2,  -5, -17 }, {  -8,  0,  1,  -1,  0, -2,  -8, -20 } };
#include "Curves.h"
