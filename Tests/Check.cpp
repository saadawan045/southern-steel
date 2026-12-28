// SteelCheck <Southern Steel.vst3> <output folder>: measures every tone and exercises the built plugin.
#include "../Source/Plugin.h"
#include <iostream>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static int fails = 0;
static void check (bool ok, const String& s) { std::cout << (ok ? "PASS  " : "FAIL  ") << s << std::endl; if (! ok) ++fails; }

// Plucked-string test guitar: open-E chugs, power chords, then a lead line.
static std::vector<float> guitar (double sr)
{
    std::vector<float> out ((size_t) (sr * 7), 0.0f); Random rnd (7);
    auto pluck = [&] (double t, double f, double len, double damp, float amp)
    {
        const int n = (int) (sr / f); const double frac = sr / f - n; std::vector<double> d ((size_t) n + 1); double lp = 0, last = 0;
        for (auto& x : d) { lp += 0.55 * ((rnd.nextDouble() * 2 - 1) - lp); x = lp; }
        size_t k = 0; const size_t s0 = (size_t) (t * sr), cnt = (size_t) (len * sr); std::vector<double> comb ((size_t) jmax (1, n / 7), 0.0);
        for (size_t i = 0; i < cnt && s0 + i < out.size(); ++i)
        {
            const size_t k1 = (k + 1) % d.size(), k2 = (k + 2) % d.size();
            const double y = d[k]; const double z = (1 - frac) * d[k1] + frac * y; ignoreUnused (k2);
            d[k] = damp * (0.62 * z + 0.38 * last); last = z; k = k1;
            const double c = y - 0.8 * comb[i % comb.size()]; comb[i % comb.size()] = y;
            const double fade = jmin (1.0, (double) (cnt - i) / (0.005 * sr));
            out[s0 + i] += (float) (amp * c * fade);
        }
    };
    for (int i = 0; i < 12; ++i) { pluck (i * 0.16, 82.41, 0.11, 0.965, 0.5f); pluck (i * 0.16, 123.47, 0.11, 0.955, 0.3f); }
    for (int i = 0; i < 2; ++i) { const double r = i ? 98.0 : 82.41; pluck (2.1 + i * 1.1, r, 1.05, 0.9985, 0.4f); pluck (2.1 + i * 1.1, r * 1.4983, 1.05, 0.9985, 0.35f); pluck (2.1 + i * 1.1, r * 2, 1.05, 0.998, 0.3f); }
    const double lead[] = { 329.63, 392, 440, 493.88, 587.33, 659.26 };
    for (int i = 0; i < 6; ++i) pluck (4.4 + i * 0.25, lead[i], 0.25, 0.9992, 0.5f);
    float pk = 0; for (auto x : out) pk = jmax (pk, std::abs (x)); for (auto& x : out) x *= 0.4f / pk;   // about -8 dBFS peak
    return out;
}

static AudioBuffer<float> run (AudioProcessor& p, const std::vector<float>& in, double sr, int block, bool vary = false)
{
    p.setRateAndBufferSizeDetails (sr, block); p.prepareToPlay (sr, block);
    AudioBuffer<float> out (2, (int) in.size()); MidiBuffer m; Random r (3);
    for (int o = 0; o < (int) in.size();)
    {
        const int n = jmin ((int) in.size() - o, vary ? 1 + r.nextInt (block) : block);
        AudioBuffer<float> b (2, n); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in.data() + o, n);
        p.processBlock (b, m); for (int c = 0; c < 2; ++c) out.copyFrom (c, o, b, c, 0, n); o += n;
    }
    return out;
}
static bool sane (const AudioBuffer<float>& b, float lim = 4) { for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > lim) return false; return true; }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }

static std::vector<float> spectrum (const AudioBuffer<float>& b, int from, int order, int hops)   // average power
{
    const int N = 1 << order; dsp::FFT fft (order); dsp::WindowingFunction<float> win ((size_t) N, dsp::WindowingFunction<float>::blackmanHarris, false);
    std::vector<float> acc ((size_t) N / 2, 0.0f), t ((size_t) N * 2);
    for (int h = 0; h < hops; ++h)
    {
        const int o = from + h * N / 2; if (o + N > b.getNumSamples()) break;
        std::fill (t.begin(), t.end(), 0.0f); std::copy_n (b.getReadPointer (0, o), N, t.begin());
        win.multiplyWithWindowingTable (t.data(), (size_t) N); fft.performFrequencyOnlyForwardTransform (t.data());
        for (int i = 0; i < N / 2; ++i) acc[(size_t) i] += t[(size_t) i] * t[(size_t) i];
    }
    return acc;
}
static double band (const std::vector<float>& s, double sr, double lo, double hi)
{ double e = 0; for (size_t i = 1; i < s.size(); ++i) { const double f = i * sr / (2.0 * s.size()); if (f >= lo && f < hi) e += s[i]; } return 10 * std::log10 (e + 1e-20); }
static void wav (const File& f, const AudioBuffer<float>& b, double sr)
{ f.deleteFile(); WavAudioFormat w; std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (new FileOutputStream (f), sr, 2, 24, {}, 0)); if (wr) wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc < 3) { std::cout << "usage: SteelCheck plugin.vst3 outdir\n"; return 2; }
    const File vst (String::fromUTF8 (argv[1])), dir (String::fromUTF8 (argv[2])); dir.createDirectory();
    std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own);
    const double sr = 48000; const auto di = guitar (sr); const int np = (int) presets().size();

    std::cout << "\nTONE                              RMS   peak | 60-150 150-400 400-1k 1k-2.5k 2.5-6k 6-12k (dB vs total) | gap dB  corr\n";
    std::vector<std::array<double, 6>> shapes; std::vector<double> rmsAll;
    for (int i = 0; i < np; ++i)
    {
        p.applyPreset (i); const auto t0 = Time::getMillisecondCounterHiRes(); auto o = run (p, di, sr, 256); const double cpu = (Time::getMillisecondCounterHiRes() - t0) / (di.size() / sr * 10);
        auto s = spectrum (o, 0, 12, 100); const double tot = band (s, sr, 30, 20000);
        const double e[] = { 60, 150, 400, 1000, 2500, 6000, 12000 }; std::array<double, 6> v; for (int k = 0; k < 6; ++k) v[(size_t) k] = band (s, sr, e[k], e[k + 1]) - tot;
        const double rms = db (o.getRMSLevel (0, 0, (int) (sr * 5.8))), pk = db (o.getMagnitude (0, o.getNumSamples()));
        const double gap = db (o.getRMSLevel (0, (int) (sr * 6.5), (int) (sr * 0.4))) - rms;
        double lr = 0, ll = 0, rr = 0; for (int n = 0; n < o.getNumSamples(); ++n) { const double a = o.getSample (0, n), b = o.getSample (1, n); lr += a * b; ll += a * a; rr += b * b; }
        std::cout << String (presets()[(size_t) i].name).paddedRight (' ', 30) << String (rms, 1).paddedLeft (' ', 7) << String (pk, 1).paddedLeft (' ', 7) << " |";
        for (auto x : v) std::cout << String (x, 1).paddedLeft (' ', 7); std::cout << " |" << String (gap, 0).paddedLeft (' ', 6) << String (lr / std::sqrt (ll * rr + 1e-20), 2).paddedLeft (' ', 7) << "  cpu " << String (cpu, 1) << "%  trim " << String (-17.0 - rms + p.state.getRawParameterValue ("outLvl")->load(), 1) << std::endl;
        shapes.push_back (v); rmsAll.push_back (rms); if (! sane (o, 1.0f)) check (false, String (presets()[(size_t) i].name) + " clips or is not finite");
        wav (dir.getChildFile (String (i + 1).paddedLeft ('0', 2) + " " + presets()[(size_t) i].name + ".wav"), o, sr);
    }
    const auto mm = std::minmax_element (rmsAll.begin(), rmsAll.end()); check (*mm.second - *mm.first < 1.0, "tones are loudness matched within 1 dB (spread " + String (*mm.second - *mm.first, 2) + ")");
    double closest = 99; String pair; for (int a = 0; a < np; ++a) for (int b = a + 1; b < np; ++b) { double d = 0; for (size_t k = 0; k < 6; ++k) d += std::abs (shapes[(size_t) a][k] - shapes[(size_t) b][k]); if (d < closest) { closest = d; pair = String (presets()[(size_t) a].name) + " / " + presets()[(size_t) b].name; } }
    check (closest > 1.5, "every tone has its own spectrum (closest: " + pair + ", " + String (closest, 1) + " dB summed)");

    // Aliasing: bright cabless signal from a high note; anything off the harmonic grid is aliasing or noise.
    p.applyPreset (7); auto set = [&] (const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("dblOn", 0); set ("room", 0); set ("chMix", 0); set ("wetAmp", 0); set ("gateThr", -90);
    std::vector<float> sine ((size_t) sr * 3); for (size_t i = 0; i < sine.size(); ++i) sine[i] = 0.3f * (float) std::sin (MathConstants<double>::twoPi * 1244.5 * i / sr);
    { auto s = spectrum (run (p, sine, sr, 256), (int) sr, 14, 6); double h = 0, x = 0; for (size_t i = 2; i < s.size(); ++i) { const double f = i * sr / (2.0 * s.size()), r = std::abs (f / 1244.5 - std::round (f / 1244.5)) * 1244.5; (r < 25 && f > 600 ? h : x) += s[i]; } const double a = 10 * std::log10 (x / h); check (a < -50, "aliasing at the highest gain, D#6: " + String (a, 1) + " dB"); }

    p.applyPreset (5); { auto a = run (p, di, sr, 512), b = run (p, di, sr, 512, true); check (sane (a) && sane (b), "varying block sizes stay finite"); }
    for (double r : { 44100.0, 96000.0, 192000.0 }) check (sane (run (p, guitar (r), r, 128), 1.2f), "runs at " + String (r, 0) + " Hz, latency " + String (p.getLatencySamples()));
    { std::vector<float> q (di.size()); Random rn (1); for (auto& x : q) x = 0.0003f * (rn.nextFloat() * 2 - 1); auto o = run (p, q, sr, 256); check (db (o.getRMSLevel (0, 0, o.getNumSamples())) < -80, "gate silences hiss at -70 dBFS"); }
    { auto bad = di; bad[1000] = std::numeric_limits<float>::quiet_NaN(); bad[2000] = std::numeric_limits<float>::infinity(); check (sane (run (p, bad, sr, 256)), "recovers from invalid input samples"); check (std::isfinite (p.inPeak.load()), "input meter recovers too"); }
    { Random rn (5); bool ok = true; for (int k = 0; k < 12; ++k) { for (int i = 0; i < numP; ++i) if (i != cabMode) p.state.getParameter (kParams[i].id)->setValueNotifyingHost (rn.nextFloat()); std::vector<float> shortDi (di.begin(), di.begin() + (int) sr); ok = ok && sane (run (p, shortDi, sr, 256), 40); } check (ok, "random knob settings stay stable"); }

    { p.applyPreset (6); set ("gain", 3.3f); MemoryBlock m; p.getStateInformation (m); p.applyPreset (0); p.setStateInformation (m.getData(), (int) m.getSize()); check (p.album() == 6 && std::abs (p.state.getRawParameterValue ("gain")->load() - 3.3f) < 0.01f, "saved projects restore the album and edited knobs"); }
    { AudioBuffer<float> i (1, 1024); i.clear(); i.setSample (0, 0, 1); i.setSample (0, 9, -0.5f); auto f = dir.getChildFile ("test_ir.wav"); f.deleteFile(); { WavAudioFormat w; std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (new FileOutputStream (f), sr, 1, 24, {}, 0)); wr->writeFromAudioSampleBuffer (i, 0, 1024); }
      p.applyPreset (5); auto a = run (p, di, sr, 256); check (p.loadIr (f), "loads a cabinet impulse response"); set ("cabMode", 1); p.prepareToPlay (sr, 256); Thread::sleep (300); auto b = run (p, di, sr, 256); check (sane (b) && b.getRMSLevel (0, 0, b.getNumSamples()) > 0.001f && std::abs (a.getRMSLevel (0, 0, 90000) - b.getRMSLevel (0, 0, 90000)) > 1e-4f, "impulse response changes the sound"); check (! p.loadIr (dir.getChildFile ("missing.wav")), "missing impulse response is rejected"); set ("cabMode", 0); f.deleteFile(); }

    p.applyPreset (6); { std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f); auto f = dir.getChildFile ("interface.png"); f.deleteFile(); FileOutputStream os (f); check (PNGImageFormat().writeImageToStream (img, os), "interface draws"); }

    { AudioPluginFormatManager fm; fm.addFormat (new VST3PluginFormat()); OwnedArray<PluginDescription> types; fm.getFormat (0)->findAllTypesForFile (types, vst.getFullPathName()); check (types.size() == 1, "host finds the built VST3");
      if (types.size()) { String err; auto inst = fm.createPluginInstance (*types[0], sr, 256, err); check (inst != nullptr, "host loads the built VST3 " + err); if (inst) { auto o = run (*inst, di, sr, 256); check (sane (o, 1.0f) && db (o.getRMSLevel (0, 0, o.getNumSamples())) > -40, "built VST3 makes sound: " + String (db (o.getRMSLevel (0, 0, o.getNumSamples())), 1) + " dB RMS"); check (inst->hasEditor(), "built VST3 has its interface"); inst->releaseResources(); } } }
    std::cout << "\n" << (fails ? String (fails) + " FAILED" : String ("ALL PASSED")) << std::endl; return fails ? 1 : 0;
}
