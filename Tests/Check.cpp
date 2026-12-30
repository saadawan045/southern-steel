// SteelCheck <Southern Steel.vst3> <output folder>: measures every tone and exercises the built plugin.
#include "../Source/Plugin.h"
#include <iostream>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();
void selectUnitForTest (AudioProcessorEditor&, int);
AudioProcessorEditor& dragUnitForTest (AudioProcessorEditor&, int, int);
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

static AudioBuffer<float> run (AudioProcessor& p, const std::vector<float>& in, double sr, int block, bool vary = false, std::function<void()> ready = {})
{
    p.setRateAndBufferSizeDetails (sr, block); p.prepareToPlay (sr, block); if (ready) ready();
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

// Real recordings. Files are only ever opened for reading.
static AudioBuffer<float> readWav (const File& f, double& sr, double start = 0, double len = 1e9)
{
    AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f)); AudioBuffer<float> b;
    if (r == nullptr) return b;
    sr = r->sampleRate; const auto s0 = (int64) (start * sr); const int n = (int) jmax ((int64) 0, jmin (r->lengthInSamples - s0, (int64) (len * sr)));
    b.setSize ((int) r->numChannels, n); r->read (&b, 0, n, s0, true, true); return b;
}
static std::vector<double> frames (const float* x, int n, int hop) { std::vector<double> v; for (int o = 0; o + hop <= n; o += hop) { double e = 0; for (int i = 0; i < hop; ++i) e += (double) x[o + i] * x[o + i]; v.push_back (10 * std::log10 (e / hop + 1e-14)); } return v; }
static double pct (std::vector<double> v, double q) { if (v.empty()) return -140; std::sort (v.begin(), v.end()); return v[(size_t) (q * (v.size() - 1))]; }

static int scan (int argc, char** argv)
{
    std::cout << "   sec    sr ch   peak  crest  floor |  60-150 150-400 400-1k 1k-2.5k 2.5-6k 6-12k | busiest 20 s starts\n";
    for (int a = 2; a < argc; ++a)
    {
        double sr = 0; const File f (String::fromUTF8 (argv[a])); auto b = readWav (f, sr); const int n = b.getNumSamples(); if (n < 48000) { std::cout << "unreadable or short: " << f.getFileName() << "\n"; continue; }
        const float* x = b.getReadPointer (0); auto fr = frames (x, n, (int) (sr * 0.05)); std::vector<double> act, cr;
        for (int o = 0; o + (int) (sr * 0.05) <= n; o += (int) (sr * 0.05)) { double e = 0; float pk = 0; for (int i = 0; i < (int) (sr * 0.05); ++i) { e += x[o + i] * x[o + i]; pk = jmax (pk, std::abs (x[o + i])); } cr.push_back (db (pk) - 10 * std::log10 (e / (sr * 0.05) + 1e-14)); }
        const double top = pct (fr, 0.98); std::vector<double> c2; for (size_t i = 0; i < fr.size(); ++i) if (fr[i] > top - 20) c2.push_back (cr[i]);
        size_t best = 0; double bv = -1; const size_t W = 400; for (size_t i = 0; i + W <= fr.size(); i += 20) { double k = 0; for (size_t j = i; j < i + W; ++j) k += fr[j] > top - 20; if (k > bv) { bv = k; best = i; } }
        auto s = spectrum (b, (int) (best * 0.05 * sr), 12, 400); const double tot = band (s, sr, 30, 20000);
        std::cout << String (n / sr, 1).paddedLeft (' ', 6) << String ((int) sr).paddedLeft (' ', 7) << String (b.getNumChannels()).paddedLeft (' ', 3) << String (db (b.getMagnitude (0, 0, n)), 1).paddedLeft (' ', 7) << String (pct (c2, 0.5), 1).paddedLeft (' ', 7) << String (pct (fr, 0.03), 0).paddedLeft (' ', 7) << " |";
        const double e[] = { 60, 150, 400, 1000, 2500, 6000, 12000 }; for (int k = 0; k < 6; ++k) std::cout << String (band (s, sr, e[k], e[k + 1]) - tot, 1).paddedLeft (' ', 7);
        std::cout << " | " << String (best * 0.05, 1) << "  " << f.getParentDirectory().getParentDirectory().getFileName() << "/" << f.getFileName() << std::endl;
    }
    return 0;
}

// --di out start seconds left.wav [right.wav]
static int di (int argc, char** argv)
{
    if (argc < 6) return 2;
    const File dir (String::fromUTF8 (argv[2])); dir.createDirectory(); const double start = String (argv[3]).getDoubleValue(), len = String (argv[4]).getDoubleValue();
    std::vector<std::vector<float>> in; double sr = 48000;
    for (int a = 5; a < argc; ++a) { auto b = readWav (File (String::fromUTF8 (argv[a])), sr, start, len); if (b.getNumSamples() == 0) return 3; in.emplace_back (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples()); }
    if (in.size() > 1) { const size_t n = jmin (in[0].size(), in[1].size()); in[0].resize (n); in[1].resize (n); }
    std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own); const int hop = (int) (sr * 0.05);
    auto fi = frames (in[0].data(), (int) in[0].size(), hop); const double top = pct (fi, 0.98);
    std::cout << "input loudest " << String (top, 1) << " dB RMS, quietest 3% " << String (pct (fi, 0.03), 1) << " dB, take " << String (in[0].size() / sr, 1) << " s\n";
    std::cout << "TONE                              RMS   peak | 60-150 150-400 400-1k 1k-2.5k 2.5-6k 6-12k | note range  cut-off%  width\n";
    for (int i = 0; i < (int) presets().size(); ++i)
    {
        p.applyPreset (i); auto o = run (p, in[0], sr, 256);
        if (in.size() > 1) { auto* q = p.state.getParameter ("dblOn"); q->setValueNotifyingHost (0); auto l = run (p, in[0], sr, 256), r = run (p, in[1], sr, 256); wav (dir.getChildFile (String (i + 1).paddedLeft ('0', 2) + " " + presets()[(size_t) i].name + " - both takes.wav"), [&] { AudioBuffer<float> m (2, l.getNumSamples()); m.copyFrom (0, 0, l, 0, 0, l.getNumSamples()); m.copyFrom (1, 0, r, 0, 0, l.getNumSamples()); return m; }(), sr); }
        wav (dir.getChildFile (String (i + 1).paddedLeft ('0', 2) + " " + presets()[(size_t) i].name + ".wav"), o, sr);
        auto s = spectrum (o, 0, 12, 100000); const double tot = band (s, sr, 30, 20000); auto fo = frames (o.getReadPointer (0), o.getNumSamples(), hop);
        const double ot = pct (fo, 0.98); int play = 0, cut = 0; std::vector<double> lv; for (size_t k = 0; k < fo.size(); ++k) if (fi[k] > top - 30) { ++play; lv.push_back (fo[k]); cut += fo[k] < ot - 35; }
        double lr = 0, ll = 0, rr = 0; for (int n = 0; n < o.getNumSamples(); ++n) { const double a = o.getSample (0, n), b = o.getSample (1, n); lr += a * b; ll += a * a; rr += b * b; }
        std::cout << String (presets()[(size_t) i].name).paddedRight (' ', 30) << String (db (o.getRMSLevel (0, 0, o.getNumSamples())), 1).paddedLeft (' ', 7) << String (db (o.getMagnitude (0, o.getNumSamples())), 1).paddedLeft (' ', 7) << " |";
        const double e[] = { 60, 150, 400, 1000, 2500, 6000, 12000 }; for (int k = 0; k < 6; ++k) std::cout << String (band (s, sr, e[k], e[k + 1]) - tot, 1).paddedLeft (' ', 7);
        std::cout << " |" << String (pct (lv, 0.9) - pct (lv, 0.1), 1).paddedLeft (' ', 9) << String (100.0 * cut / jmax (1, play), 1).paddedLeft (' ', 10) << String (lr / std::sqrt (ll * rr + 1e-20), 2).paddedLeft (' ', 9) << "  trim " << String (-17.0 - db (o.getRMSLevel (0, 0, o.getNumSamples())) + p.state.getRawParameterValue ("outLvl")->load(), 1) << std::endl;
    }
    return 0;
}

static Curve balance (const AudioBuffer<float>& b, double sr) { Curve c {}; AudioBuffer<float> m (1, b.getNumSamples()); m.copyFrom (0, 0, b, 0, 0, b.getNumSamples()); balanceOf (m.getReadPointer (0), m.getNumSamples(), sr, c); return c; }
static double apart (const Curve& a, const Curve& b) { double e = 0; for (int i = 0; i < 20; ++i) e += std::pow (a[(size_t) i] - b[(size_t) i], 2) / 20; return std::sqrt (e); }
static Curve target (int n) { const double f[] = { 80, 160, 320, 640, 1250, 2500, 5000, 9000 }; Curve c; for (int i = 0; i < kBands; ++i) { const double x = bandHz (i); int k = 0; while (k < 6 && x > f[k + 1]) ++k; const double t = jlimit (0.0, 1.2, std::log (x / f[k]) / std::log (f[k + 1] / f[k])); c[(size_t) i] = (float) (kTarget[n][k] + t * (kTarget[n][k + 1] - kTarget[n][k])); } centre (c); return c; }

// --calibrate Curves.h start1 a.wav start2 b.wav : fits the album curves and loudness on real playing
static int calibrate (char** argv)
{
    double srs[2]; std::vector<std::vector<float>> in; for (int k = 0; k < 2; ++k) { auto b = readWav (File (String::fromUTF8 (argv[4 + 2 * k])), srs[k], String (argv[3 + 2 * k]).getDoubleValue(), 14); if (b.getNumSamples() == 0) return 3; in.emplace_back (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples()); }
    std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own); String trims, curves, nows;
    for (int i = 0; i < (int) presets().size(); ++i)
    {
        p.applyPreset (i); Curve now {}; for (size_t w = 0; w < 2; ++w) { auto& x = in[w]; const double sr = srs[w]; run (p, x, sr, 256, false, [&] { p.engine.capturePos = 0; }); Curve c {}; if (! balanceOf (p.engine.capture.data(), p.engine.capturePos.load(), sr, c)) return 4; for (size_t k = 0; k < kBands; ++k) now[k] += c[k] * 0.5f; }
        const auto want = curveFor (target (i), now); p.setCurve (want); double lv = 0; for (size_t w = 0; w < 2; ++w) { auto& x = in[w]; const double sr = srs[w]; auto o = run (p, x, sr, 256); lv += 0.5 * loudnessDb (o.getReadPointer (0), o.getNumSamples(), sr); }
        trims << (i ? ", " : "") << String (p.state.getRawParameterValue ("outLvl")->load() - 17.0 - lv, 1) << "f"; curves << "    {"; for (auto v : want) curves << " " << String (v, 1) << "f,"; curves << " },\n"; nows << "    {"; for (auto v : now) nows << " " << String (v, 1) << "f,"; nows << " },\n";
        std::cout << String (presets()[(size_t) i].name).paddedRight (' ', 30) << " off target before " << String (apart (now, target (i)), 1) << " dB, largest correction " << String (*std::max_element (want.begin(), want.end()), 1) << " / " << String (*std::min_element (want.begin(), want.end()), 1) << std::endl;
    }
    File (String::fromUTF8 (argv[2])).replaceWithText ("// Generated by \"SteelCheck --calibrate\" from two real dry takes.\ninline constexpr float kTrim[11] = { " + trims + " };\ninline constexpr float kCurve[11][kBands] = {\n" + curves + "};\n// Balance of each album tone before its curve, on typical playing. Lets a song be matched without playing anything.\ninline constexpr float kNow[11][kBands] = {\n" + nows + "};\n", false, false, "\n"); return 0;
}

// --distinct start a.wav : how far apart the albums are, in dB, on real playing
static int distinct (char** argv)
{
    double sr = 48000; auto b = readWav (File (String::fromUTF8 (argv[3])), sr, String (argv[2]).getDoubleValue(), 20); std::vector<float> x (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own); std::vector<Curve> c; double all = 0, least = 99, lo = 99, hi = -99; int n = 0; String pair;
    for (int i = 0; i < (int) presets().size(); ++i) { p.applyPreset (i); auto o = run (p, x, sr, 256); c.push_back (balance (o, sr)); { const double v = loudnessDb (o.getReadPointer (0), o.getNumSamples(), sr); lo = jmin (lo, v); hi = jmax (hi, v); } std::cout << String (presets()[(size_t) i].name).paddedRight (' ', 30) << String (db (o.getRMSLevel (0, 0, o.getNumSamples())), 1).paddedLeft (' ', 7) << String (db (o.getMagnitude (0, o.getNumSamples())), 1).paddedLeft (' ', 7) << "  off target " << String (apart (c.back(), target (i)), 1) << std::endl; }
    for (size_t i = 0; i < c.size(); ++i) for (size_t k = i + 1; k < c.size(); ++k) { const double d = apart (c[i], c[k]); all += d; ++n; if (d < least) { least = d; pair = String (presets()[i].name) + " / " + presets()[k].name; } }
    std::cout << "average distance between albums " << String (all / n, 1) << " dB; closest pair " << pair << " " << String (least, 1) << " dB" << std::endl; check (hi - lo < 2.5, "real playing: loudness spread " + String (hi - lo, 1) + " dB"); check (least > 1.5, "real playing: every album is clearly separate"); return fails;
}

// --compare a.wav b.wav ... : the same distance score for finished audio files
static int compare (int argc, char** argv)
{
    std::vector<Curve> c; double all = 0, least = 99; int n = 0; for (int a = 2; a < argc; ++a) { double sr = 0; auto b = readWav (File (String::fromUTF8 (argv[a])), sr); c.push_back (balance (b, sr)); }
    for (size_t i = 0; i < c.size(); ++i) for (size_t k = i + 1; k < c.size(); ++k) { const double d = apart (c[i], c[k]); all += d; ++n; least = jmin (least, d); }
    std::cout << c.size() << " files, average distance " << String (all / jmax (1, n), 1) << " dB, closest pair " << String (least, 1) << " dB" << std::endl; return 0;
}

// --song takeL.wav takeR.wav start drums.wav bass.wav : can the guitar tone be recovered from a finished mix?
static int songTest (char** argv)
{
    double sr = 48000, sd = 0, sb = 0; const double at = String (argv[4]).getDoubleValue(); auto a = readWav (File (String::fromUTF8 (argv[2])), sr, at, 50), b = readWav (File (String::fromUTF8 (argv[3])), sr, at, 50), d = readWav (File (String::fromUTF8 (argv[5])), sd, 5, 50), e = readWav (File (String::fromUTF8 (argv[6])), sb, 5, 50); if (a.getNumSamples() * b.getNumSamples() == 0 || d.getNumSamples() == 0 || e.getNumSamples() == 0) return 3;
    auto vec = [] (const AudioBuffer<float>& q) { return std::vector<float> (q.getReadPointer (0), q.getReadPointer (0) + q.getNumSamples()); }; std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own); auto set = [&] (const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }; auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("steel_mix.wav");
    for (auto [rec, from] : { std::pair<int, int> { 8, 6 }, { 5, 0 }, { 4, 9 } })
    {
        p.applyPreset (rec); set ("dblOn", 0); set ("rvOn", 0); auto L = run (p, vec (a), sr, 256), R = run (p, vec (b), sr, 256); const int n = jmin (L.getNumSamples(), R.getNumSamples(), (int) (d.getNumSamples() * sr / sd) - 2, (int) (e.getNumSamples() * sr / sb) - 2); AudioBuffer<float> m (2, n); const float g = L.getRMSLevel (0, 0, n), gd = 1.6f * g / d.getRMSLevel (0, 0, d.getNumSamples()), gb = 1.0f * g / e.getRMSLevel (0, 0, e.getNumSamples());
        for (int i = 0; i < n; ++i) { const float c = gd * d.getSample (0, (int) (i * sd / sr)) + gb * e.getSample (0, (int) (i * sb / sr)); m.setSample (0, i, 0.4f * (L.getSample (0, i) + 0.25f * R.getSample (0, i) + c)); m.setSample (1, i, 0.4f * (R.getSample (0, i) + 0.25f * L.getSample (0, i) + c)); }   // guitars panned most of the way, not fully
        wav (f, m, sr); const auto truth = balance (L, sr), whole = balance (m, sr); const auto s = guitarFromSong (f); check (s.ok && s.sides, String (presets()[(size_t) rec].name) + " as the record: uses the sides of the mix"); std::cout << "      off the real guitar by " << String (apart (s.balance, truth), 1) << " dB (the plain mix is off by " << String (apart (whole, truth), 1) << ")" << std::endl;
        p.applyPreset (from); set ("dblOn", 0); const double before = apart (balance (run (p, vec (a), sr, 256), sr), truth); p.loadReference (f); const double after = apart (balance (run (p, vec (a), sr, 256), sr), truth); check (after < before * 0.75, "starting from " + String (presets()[(size_t) from].name) + ", loading the song takes the tone from " + String (before, 1) + " to " + String (after, 1) + " dB away");
        check (p.albumHasMatch (from), "the match is remembered"); p.applyPreset (from == 0 ? 1 : 0); p.applyPreset (from); check (p.matchName() == "steel_mix", "and comes back with the album"); p.forgetMatch(); check (p.matchName().isEmpty() && ! p.albumHasMatch (from), "undo removes it"); f.deleteFile();
    }
    return fails;
}
int stage (int, char**); int pinch (int, char**);
int main (int argc, char** argv)
{
    SteelProcessor::libraryFile() = File::getSpecialLocation (File::tempDirectory).getChildFile ("steelcheck_matches_" + String (Time::getHighResolutionTicks()) + ".xml"); SteelProcessor::libraryFile().deleteFile();      // never the real one
    if (argc > 3 && String (argv[1]) == "--stage") return stage (argc, argv);
    ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && String (argv[1]) == "--pinch") return pinch (argc, argv);
    if (argc > 2 && String (argv[1]) == "--scan") return scan (argc, argv);
    if (argc == 3 && String (argv[1]) == "--photos")
    {
        const File d (String::fromUTF8 (argv[2])); d.createDirectory(); std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own); std::unique_ptr<AudioProcessorEditor> ed;
        auto shot = [&] (const String& n) { const auto t = Time::getMillisecondCounterHiRes(); auto im = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f); std::cout << n << " drawn in " << roundToInt (Time::getMillisecondCounterHiRes() - t) << " ms\n"; auto f = d.getChildFile (n + ".png"); f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (im, os); };
        p.applyPreset (6); ed.reset (p.createEditor()); for (int b = 0; b < numB; ++b) { selectUnitForTest (*ed, b); shot ("unit" + String (b)); } for (int a : { 0, 2, 8, 9 }) { p.applyPreset (a); if (a == 9) p.state.getParameter ("ampModel")->setValueNotifyingHost (1); ed.reset (p.createEditor()); shot ("album" + String (a)); } return 0;
    }
    if (argc == 7 && String (argv[1]) == "--song") return songTest (argv);
    if (argc > 3 && String (argv[1]) == "--compare") return compare (argc, argv);
    if (argc == 7 && String (argv[1]) == "--calibrate") return calibrate (argv);
    if (argc == 4 && String (argv[1]) == "--distinct") return distinct (argv);
    if (argc > 2 && String (argv[1]) == "--di") return di (argc, argv);
    if (argc < 3) { std::cout << "usage: SteelCheck plugin.vst3 outdir\n"; return 2; }
    const File vst (String::fromUTF8 (argv[1])), dir (String::fromUTF8 (argv[2])); dir.createDirectory();
    std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own);
    const double sr = 48000; const auto dry = guitar (sr); const int np = (int) presets().size();

    std::cout << "\nTONE                              RMS   peak | 60-150 150-400 400-1k 1k-2.5k 2.5-6k 6-12k (dB vs total) | gap dB  corr\n";
    std::vector<std::array<double, 6>> shapes; std::vector<double> rmsAll;
    for (int i = 0; i < np; ++i)
    {
        p.applyPreset (i); const auto t0 = Time::getMillisecondCounterHiRes(); auto o = run (p, dry, sr, 256); const double cpu = (Time::getMillisecondCounterHiRes() - t0) / (dry.size() / sr * 10);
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
    double closest = 99; String pair; for (int a = 0; a < np; ++a) for (int b = a + 1; b < np; ++b) { double d = 0; for (size_t k = 0; k < 6; ++k) d += std::abs (shapes[(size_t) a][k] - shapes[(size_t) b][k]); if (d < closest) { closest = d; pair = String (presets()[(size_t) a].name) + " / " + presets()[(size_t) b].name; } }
    check (closest > 1.5, "every tone has its own spectrum (closest: " + pair + ", " + String (closest, 1) + " dB summed)");

    // Aliasing: bright cabless signal from a high note; anything off the harmonic grid is aliasing or noise.
    p.applyPreset (7); auto set = [&] (const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("dblOn", 0); set ("room", 0); set ("chMix", 0); set ("wetAmp", 0); set ("gateThr", -90); set ("rvOn", 0); set ("chOn", 0); set ("flOn", 0); set ("mqOn", 0);
    std::vector<float> sine ((size_t) sr * 3); for (size_t i = 0; i < sine.size(); ++i) sine[i] = 0.3f * (float) std::sin (MathConstants<double>::twoPi * 1244.5 * i / sr);
    { auto s = spectrum (run (p, sine, sr, 256), (int) sr, 14, 6); double h = 0, x = 0; for (size_t i = 2; i < s.size(); ++i) { const double f = i * sr / (2.0 * s.size()), r = std::abs (f / 1244.5 - std::round (f / 1244.5)) * 1244.5; (r < 25 && f > 600 ? h : x) += s[i]; } const double a = 10 * std::log10 (x / h); check (a < -50, "aliasing at the highest gain, D#6: " + String (a, 1) + " dB"); }

    p.applyPreset (5); { auto a = run (p, dry, sr, 512), b = run (p, dry, sr, 512, true); check (sane (a) && sane (b), "varying block sizes stay finite"); }
    for (double r : { 44100.0, 96000.0, 192000.0 }) check (sane (run (p, guitar (r), r, 128), 1.2f), "runs at " + String (r, 0) + " Hz, latency " + String (p.getLatencySamples()));
    { std::vector<float> q (dry.size()); Random rn (1); for (auto& x : q) x = 0.0003f * (rn.nextFloat() * 2 - 1); auto o = run (p, q, sr, 256); check (db (o.getRMSLevel (0, 0, o.getNumSamples())) < -80, "gate silences hiss at -70 dBFS"); }
    { auto bad = dry; bad[1000] = std::numeric_limits<float>::quiet_NaN(); bad[2000] = std::numeric_limits<float>::infinity(); check (sane (run (p, bad, sr, 256)), "recovers from invalid input samples"); check (std::isfinite (p.inPeak.load()), "input meter recovers too"); }
    { Random rn (5); bool ok = true; for (int k = 0; k < 12; ++k) { for (int i = 0; i < numP; ++i) if (i != cabMode) p.state.getParameter (kParams[i].id)->setValueNotifyingHost (rn.nextFloat()); std::vector<float> shortDi (dry.begin(), dry.begin() + (int) sr); ok = ok && sane (run (p, shortDi, sr, 256), 40); } check (ok, "random knob settings stay stable"); }

    { p.applyPreset (6); set ("gain", 3.3f); MemoryBlock m; p.getStateInformation (m); p.applyPreset (0); p.setStateInformation (m.getData(), (int) m.getSize()); check (p.album() == 6 && std::abs (p.state.getRawParameterValue ("gain")->load() - 3.3f) < 0.01f, "saved projects restore the album and edited knobs"); }
    { AudioBuffer<float> i (1, 1024); i.clear(); i.setSample (0, 0, 1); i.setSample (0, 9, -0.5f); auto f = dir.getChildFile ("test_ir.wav"); f.deleteFile(); { WavAudioFormat w; std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (new FileOutputStream (f), sr, 1, 24, {}, 0)); wr->writeFromAudioSampleBuffer (i, 0, 1024); }
      p.applyPreset (5); auto a = run (p, dry, sr, 256); check (p.loadIr (f), "loads a cabinet impulse response"); set ("cabMode", 1); p.prepareToPlay (sr, 256); Thread::sleep (300); auto b = run (p, dry, sr, 256); check (sane (b) && b.getRMSLevel (0, 0, b.getNumSamples()) > 0.001f && std::abs (a.getRMSLevel (0, 0, 90000) - b.getRMSLevel (0, 0, 90000)) > 1e-4f, "impulse response changes the sound"); check (! p.loadIr (dir.getChildFile ("missing.wav")), "missing impulse response is rejected"); set ("cabMode", 0); f.deleteFile(); }

    // Movable chain
    { bool ok = true; for (int k = 0; k < np; ++k) { p.moveBlock (2, 11); p.applyPreset (k); int at[numB] {}; for (int i = 0; i < numB; ++i) at[p.blockAt (i)] = i; ok = ok && at[bWah] < at[bPq] && at[bPitch] < at[bPq] && at[bPq] < at[bSix] && at[bSix] < at[bGate] && at[bGate] == at[bAmp] - 1 && at[bAmp] < at[bFlanger] && at[bFlanger] < at[bCab] && at[bChorus] < at[bCab] && at[bCab] < at[bDouble] && at[bDouble] < at[bDelay] && at[bDelay] < at[bReverb]; } check (ok, "every album puts the documented chain back: wah, EQs, gate, amp, flanger in the loop, cabinet, then delay and reverb"); }
    { p.applyPreset (5); auto a = balance (run (p, dry, sr, 256), sr); p.moveBlock (3, 9); check (p.blockAt (9) == bPq && p.blockAt (3) == bSix, "moving a unit changes the order"); auto b = balance (run (p, dry, sr, 256), sr); check (apart (a, b) > 0.5, "moving the parametric EQ after the amp changes the tone by " + String (apart (a, b), 1) + " dB");
      MemoryBlock m; p.getStateInformation (m); p.applyPreset (0); p.setStateInformation (m.getData(), (int) m.getSize()); check (p.blockAt (9) == bPq, "saved projects restore the order"); }
    { Random rn (8); bool ok = true; std::vector<float> d1 (dry.begin(), dry.begin() + (int) sr); for (int k = 0; k < 16; ++k) { p.applyPreset (k % np); for (int i = 0; i < 20; ++i) p.moveBlock (rn.nextInt (numB), rn.nextInt (numB)); for (int b = 0; b < numB; ++b) set (kParams[kOnParam[b]].id, k < 4 ? 1.0f : (float) rn.nextInt (2)); ok = ok && sane (run (p, d1, sr, 256), 40); } check (ok, "16 random chain orders and switch settings stay stable"); }
    for (int b = 0; b < numB; ++b) { if (b == bMatch) continue; p.applyPreset (5); const char* id = kParams[kOnParam[b]].id; set (id, 1); auto on = run (p, dry, sr, 256); set (id, 0); auto off = run (p, dry, sr, 256); double d = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < on.getNumSamples(); ++i) d = jmax (d, (double) std::abs (on.getSample (c, i) - off.getSample (c, i))); check (d > 0.01, "unit " + String (id) + " does something when switched on"); }
    { p.applyPreset (5); for (int b = 0; b < numB; ++b) set (kParams[kOnParam[b]].id, 0); set ("outLvl", 0); std::vector<float> imp (4800, 0.0f); imp[1000] = 0.5f; auto o = run (p, imp, sr, 256); int at = 0; for (int i = 0; i < 4800; ++i) if (std::abs (o.getSample (0, i)) > std::abs (o.getSample (0, at))) at = i; check (at - 1000 == p.getLatencySamples(), "reported latency is true when everything is bypassed (" + String (at - 1000) + ")"); }
    { double worstAll = 0; for (int trial = 0; trial < 10; ++trial) { const double hz = 82.4 * std::pow (2.0, trial * 0.23); const int ch = trial % 2; p.applyPreset (trial % np); p.setRateAndBufferSizeDetails (sr, 256); p.prepareToPlay (sr, 256); MidiBuffer mb; std::vector<float> st; float last = 0;
      for (int k = 0; k < 500; ++k) { if (k >= 100 && k % 40 == 0) { if (trial % 3 == 2) set (kParams[kOnParam[k / 40 % 5]].id, (float) (k / 40 % 2)); else p.moveBlock (k / 40 % numB, (k / 40 + 5 + trial) % numB); } AudioBuffer<float> b (2, 256); for (int i = 0; i < 256; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, 0.1f * (float) std::sin (MathConstants<double>::twoPi * hz * (k * 256 + i) / sr)); p.processBlock (b, mb); float m = 0; for (int i = 0; i < 256; ++i) { const float v = b.getSample (ch, i); m = jmax (m, std::abs (v - last)); last = v; } st.push_back (m); }
      double worst = 0; for (int k = 120; k < 480; k += 40) { float steady = 0, at = 0; for (int i = 5; i < 20; ++i) steady = jmax (steady, st[(size_t) (k - i)], st[(size_t) (k + 15 + i)]); for (int i = 0; i < 6; ++i) at = jmax (at, st[(size_t) (k + i)]); if (at - steady > 0.01f) worst = jmax (worst, (double) at / (steady + 1e-6)); } worstAll = jmax (worstAll, worst); } check (worstAll < 1.5, "90 unit moves and switches on held notes, none clicks (largest step is " + String (worstAll, 2) + "x the steady sound)"); }

    // Record matching, using another album's output as the stand-in record
    { p.applyPreset (8); set ("dblOn", 0); auto rec = run (p, dry, sr, 256); auto f = dir.getChildFile ("ref.wav"); wav (f, rec, sr); const auto want = balance (rec, sr); p.applyPreset (6); set ("dblOn", 0); set ("mqOn", 0); const double before = apart (balance (run (p, dry, sr, 256), sr), want); set ("mqOn", 1);
      check (p.loadReference (f), "loads a record clip"); auto twice = dry; twice.insert (twice.end(), dry.begin(), dry.end()); run (p, twice, sr, 256, false, [&] { p.startLearning(); }); check (p.finishLearning() && p.matchName() == "ref", "learns from playing"); const double after = apart (balance (run (p, dry, sr, 256), sr), want);
      check (after < before * 0.35, "matching closes the gap to the clip: " + String (before, 1) + " dB to " + String (after, 1) + " dB"); MemoryBlock m; p.getStateInformation (m); const auto cv = p.curve; p.applyPreset (0); check (p.matchName().isEmpty(), "choosing an album returns to its own curve"); p.setStateInformation (m.getData(), (int) m.getSize()); check (p.matchName() == "ref" && std::abs (p.curve[5] - cv[5]) < 0.02f, "saved projects restore the match"); check (! p.loadReference (dir.getChildFile ("none.wav")), "missing clip is rejected"); f.deleteFile(); }

    { p.applyPreset (6); std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); auto shot = [&] (const String& nm) { auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f); auto f = dir.getChildFile (nm + ".png"); f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os); };
      const int was = p.blockAt (3); dragUnitForTest (*ed, 3, 8); check (p.blockAt (8) == was, "dragging a unit in the interface moves it"); p.applyPreset (6); ed.reset (p.createEditor()); shot ("interface"); for (int b = 0; b < numB; ++b) { selectUnitForTest (*ed, b); shot ("unit " + String (b).paddedLeft ('0', 2)); }
      for (int a : { 0, 2, 9 }) { p.applyPreset (a); if (a == 9) set ("ampModel", 4); ed.reset (p.createEditor()); shot ("album " + String (a)); } }

    { AudioPluginFormatManager fm; fm.addFormat (new VST3PluginFormat()); OwnedArray<PluginDescription> types; fm.getFormat (0)->findAllTypesForFile (types, vst.getFullPathName()); check (types.size() == 1, "host finds the built VST3");
      if (types.size()) { String err; auto inst = fm.createPluginInstance (*types[0], sr, 256, err); check (inst != nullptr, "host loads the built VST3 " + err); if (inst) { auto o = run (*inst, dry, sr, 256); check (sane (o, 1.0f) && db (o.getRMSLevel (0, 0, o.getNumSamples())) > -40, "built VST3 makes sound: " + String (db (o.getRMSLevel (0, 0, o.getNumSamples())), 1) + " dB RMS"); check (inst->hasEditor(), "built VST3 has its interface"); inst->releaseResources(); } } }
    for (int k = 0; k < 3; ++k)
    {
        AudioPluginFormatManager fm; fm.addFormat (new VST3PluginFormat()); OwnedArray<PluginDescription> types; fm.getFormat (0)->findAllTypesForFile (types, vst.getFullPathName()); String err; if (types.isEmpty()) break;
        auto inst = fm.createPluginInstance (*types[0], sr, 256, err); std::unique_ptr<AudioProcessorEditor> ed (inst != nullptr ? inst->createEditorIfNeeded() : nullptr); const bool ok = ed != nullptr && ed->getWidth() == 1180 && ed->getHeight() == 786;
        if (ed) { ed->addToDesktop (0); ed->setVisible (true); MessageManager::getInstance()->runDispatchLoopUntil (400); } ed.reset(); inst.reset(); MessageManager::getInstance()->runDispatchLoopUntil (50); check (ok, "host opens the window, closes it and unloads the plugin, round " + String (k + 1));
    }
    std::cout << "\n" << (fails ? String (fails) + " FAILED" : String ("ALL PASSED")) << std::endl; return fails ? 1 : 0;
}
