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
       {gateThr,-68},{gateRel,150},{micPos,4},{room,0.35f},{lowCut,95},{highCut,8000},{dblMs,22}} },
    { "Projects in the Jungle", "1984", "Evidence: weak",
      "No recording rig is documented. Voiced a little hotter and wetter than the debut.",
      {{ampModel,0},{gain,6.4f},{bass,5},{mid,5.8f},{treble,6.4f},{pres,6},{m400,2},{m800,5},{m1k6,3},{pqOn,0},
       {gateThr,-66},{gateRel,130},{micPos,3.5f},{room,0.3f},{chMix,0.12f},{lowCut,90},{highCut,8500},{dblMs,21}} },
    { "I Am the Night", "1985", "Evidence: weak",
      "No recording rig is documented. Voiced with more gain and upper-mid bite.",
      {{ampModel,0},{gain,7.4f},{bass,5},{mid,5.2f},{treble,6.8f},{pres,6.4f},{m400,3},{m800,6},{m1k6,4},{m3k2,1},{pqOn,0},
       {gateThr,-64},{gateRel,110},{micPos,3},{room,0.26f},{chMix,0.08f},{lowCut,88},{highCut,9000},{dblMs,20}} },
    { "Power Metal", "1988", "Evidence: weak",
      "No recording rig is documented. Voiced as the bridge between the 80s records and the RG100 sound.",
      {{ampModel,1},{gain,5.6f},{bass,5},{mid,5},{treble,6.4f},{pres,6.2f},{m200,1},{m400,3},{m800,5},{m1k6,4},{m3k2,2},{pqMidF,650},{pqMidG,-2},
       {gateThr,-62},{gateRel,90},{micPos,2.8f},{room,0.18f},{lowCut,85},{highCut,9500},{dblMs,19}} },
    { "Cowboys from Hell", "1990", "Evidence: amp good, rest thin",
      "Documented: Randall RG100 head. The tight gate, EQ push and bright scooped voicing are judgement.",
      {{ampModel,1},{gain,7.2f},{bass,6},{mid,2.8f},{treble,7.6f},{pres,7.2f},{m200,2},{m400,4},{m800,7},{m1k6,5},{m3k2,3},
       {pqLoF,110},{pqLoG,2},{pqMidF,650},{pqMidG,-6},{pqHiF,4200},{pqHiG,3},
       {gateThr,-56},{gateRel,40},{micPos,1.8f},{room,0.08f},{lowCut,80},{highCut,10500},{dblMs,17}} },
    { "Vulgar Display of Power", "1992", "Evidence: fair (gear writers)",
      "Reported by gear writers: Randall Century 200. Voiced drier, tighter and harder in the low mids.",
      {{ampModel,2},{gain,7.6f},{bass,6.6f},{mid,2.6f},{treble,7.2f},{pres,6.8f},{m200,3},{m400,5},{m800,8},{m1k6,5},{m3k2,3},
       {pqLoF,95},{pqLoG,3},{pqMidF,700},{pqMidG,-7},{pqHiF,3600},{pqHiG,3},
       {gateThr,-54},{gateRel,28},{micPos,2.2f},{room,0.03f},{lowCut,72},{highCut,9800},{dblMs,14}} },
    { "Far Beyond Driven", "1994", "Evidence: strong (Dime, 1994)",
      "Documented: three Randalls at once - one flanged, one dry, one dry with more gain. Models and settings are not.",
      {{ampModel,2},{gain,7.8f},{bass,7},{mid,2},{treble,7.8f},{pres,7.6f},{m200,3},{m400,5},{m800,8},{m1k6,6},{m3k2,4},
       {pqLoF,85},{pqLoG,3.5f},{pqMidF,750},{pqMidG,-8},{pqHiF,4500},{pqHiG,4},
       {wetAmp,0.45f},{hotAmp,0.6f},{flMix,0.6f},{flRate,0.08f},
       {gateThr,-52},{gateRel,25},{micPos,1.4f},{room,0.03f},{lowCut,65},{highCut,11000},{dblMs,15}} },
    { "The Great Southern Trendkill", "1996", "Evidence: fair",
      "Reported: back to the old RG100, CE-1 chorus in the studio, occasional MXR flanger. Voiced raw and abrasive.",
      {{ampModel,1},{gain,8.6f},{bass,6.6f},{mid,3.2f},{treble,7.6f},{pres,8},{m200,2},{m400,5},{m800,9},{m1k6,7},{m3k2,4},
       {pqLoF,90},{pqLoG,3},{pqMidF,800},{pqMidG,-6},{pqHiF,4800},{pqHiG,4},{wetAmp,0.2f},{flMix,0.45f},{flRate,0.1f},{chMix,0.06f},
       {gateThr,-54},{gateRel,35},{micPos,1.2f},{room,0.07f},{lowCut,68},{highCut,11500},{dblMs,18}} },
    { "Reinventing the Steel", "2000", "Evidence: strong (producer)",
      "Documented: RG100, one SM58 about an inch from the cloth, Furman PQ4, MXR EQ. Goal: thicker, warmer, less fry.",
      {{ampModel,1},{gain,7.2f},{bass,6.8f},{mid,4.6f},{treble,5.8f},{pres,5},{m100,1},{m200,3},{m400,5},{m800,7},{m1k6,4},{m3k2,1},
       {pqLoF,120},{pqLoG,3},{pqMidF,600},{pqMidG,-4},{pqHiF,3400},{pqHiG,1.5f},{mic,1},
       {gateThr,-54},{gateRel,35},{micPos,3},{room,0.06f},{lowCut,62},{highCut,9000},{dblMs,16}} },
    { "New Found Power (Damageplan)", "2004", "Evidence: weak, sources conflict",
      "Sources disagree on the amp. Voiced as a late Randall: big lows, more mids. Try Tube Head for his late-2004 live amp.",
      {{ampModel,3},{gain,7.8f},{bass,7.2f},{mid,4.4f},{treble,6.4f},{pres,6},{m100,1},{m200,2},{m400,4},{m800,6},{m1k6,4},{m3k2,2},
       {pqLoF,95},{pqLoG,3},{pqMidF,580},{pqMidG,-4},{pqHiF,3800},{pqHiG,2},
       {gateThr,-54},{gateRel,30},{micPos,2.2f},{room,0.04f},{lowCut,58},{highCut,10000},{dblMs,16}} },
    { "Rebel Meets Rebel", "2006", "Evidence: weak",
      "No recording rig is documented. Voiced looser, with less gain and more mids to suit the country-metal material.",
      {{ampModel,1},{gain,5.8f},{bass,5.6f},{mid,5.6f},{treble,6},{pres,5.4f},{m400,3},{m800,5},{m1k6,3},{m3k2,1},
       {pqLoF,120},{pqLoG,1.5f},{pqMidF,600},{pqMidG,-2},{gateThr,-62},{gateRel,80},{mic,1},{micPos,2.8f},{room,0.14f},
       {lowCut,75},{highCut,9500},{dblMs,18}} },
    };
    return list;
}
// Output trims that match the presets for loudness, measured with SteelCheck on two real dry takes.
inline constexpr float kTrim[11] = { -5.9f,-7.2f,-7.8f,-8.4f,-8.7f,-8.8f,-10.5f,-9.8f,-10.2f,-10.1f,-9.3f };
