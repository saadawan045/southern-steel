#include "Plugin.h"
using namespace juce;

static float presetValue (int preset, int i)
{
    float x = i == outLvl ? kTrim[preset] : kParams[i].def;
    for (auto& [k, val] : presets()[(size_t) preset].v) if (k == i) x = val;
    return x;
}

AudioProcessorValueTreeState::ParameterLayout SteelProcessor::layout()
{
    AudioProcessorValueTreeState::ParameterLayout out;
    for (int i = 0; i < numP; ++i)
    {
        const auto& k = kParams[i]; const float def = presetValue (4, i);
        if (k.choices) { out.add (std::make_unique<AudioParameterChoice> (ParameterID (k.id, 1), k.name, StringArray::fromTokens (k.choices, "|", ""), (int) def)); continue; }
        NormalisableRange<float> range (k.lo, k.hi);
        if (k.log) range.setSkewForCentre (std::sqrt (k.lo * k.hi));
        const float hi = jmax (std::abs (k.lo), std::abs (k.hi));
        out.add (std::make_unique<AudioParameterFloat> (ParameterID (k.id, 1), k.name, range, def,
            AudioParameterFloatAttributes().withLabel (k.unit).withStringFromValueFunction ([hi] (float v, int) { return String (v, hi > 100 ? 0 : hi > 5 ? 1 : 2); })));
    }
    return out;
}

SteelProcessor::SteelProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo()).withOutput ("Output", AudioChannelSet::stereo())),
      juce::Thread ("Southern Steel hum filter"), state (*this, nullptr, "SouthernSteel", layout())
{
    for (int i = 0; i < numP; ++i) raw[(size_t) i] = state.getRawParameterValue (kParams[i].id);
    state.state.setProperty ("album", 4, nullptr);
    setOrder (packOrder (kDefaultOrder)); useFactoryCurve(); loadLibrary();
}

bool SteelProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto in = b.getMainInputChannelSet();
    return b.getMainOutputChannelSet() == AudioChannelSet::stereo() && (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo());
}

void SteelProcessor::prepareToPlay (double sr, int block)
{
    stopThread (4000); maxBlock = jmax (32, block);
    mono.assign ((size_t) maxBlock, 0); l = r = mono;
    rate = sr; learning = false; stopTimer(); engine.prepare (sr);
    conv.prepare ({ sr, (uint32) Engine::sub, 2 });
    setLatencySamples (engine.latency()); startThread (Priority::low);
}

void SteelProcessor::processBlock (AudioBuffer<float>& buf, MidiBuffer&)
{
    ScopedNoDenormals nd;
    const int total = buf.getNumSamples();
    if (total == 0 || mono.empty() || buf.getNumChannels() < 2) return;
    std::array<float, numP> t;
    for (size_t i = 0; i < numP; ++i) t[i] = raw[i]->load();
    const bool stereoIn = getMainBusNumInputChannels() > 1;
    const int src = stereoIn ? (int) t[inChan] : 0;
    float pi = 0, po = 0;
    for (int o = 0; o < total; o += maxBlock)          // hosts may exceed the promised block size
    {
        const int n = jmin (maxBlock, total - o);
        const float* a = buf.getReadPointer (0, o); const float* b = buf.getReadPointer (1, o);
        for (int i = 0; i < n; ++i)
        {
            mono[(size_t) i] = src == 0 ? a[i] : src == 1 ? b[i] : 0.5f * (a[i] + b[i]);
            if (! std::isfinite (mono[(size_t) i])) mono[(size_t) i] = 0;   // one bad sample must not stick in the meter
            pi = jmax (pi, std::abs (mono[(size_t) i]));
        }
        engine.process (mono.data(), l.data(), r.data(), n, t, order.load(), irReady ? &conv : nullptr);
        buf.copyFrom (0, o, l.data(), n); buf.copyFrom (1, o, r.data(), n);
        po = jmax (po, buf.getMagnitude (o, n));
    }
    if (isNonRealtime() && engine.hum.due()) hunt();             // renders must not depend on thread timing
    inPeak = jmax (pi, inPeak.load() * 0.93f); outPeak = jmax (po, outPeak.load() * 0.93f);
}

void SteelProcessor::applyPreset (int n)
{
    if (! isPositiveAndBelow (n, (int) presets().size())) return;
    for (int i = 0; i < numP; ++i)
    {
        if (i == inTrim || i == inChan || i == cabMode || i == humMode || i == squeal) continue;   // these belong to the player's setup, not the album
        auto* q = state.getParameter (kParams[i].id);
        q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (presetValue (n, i))); q->endChangeGesture();
    }
    state.state.setProperty ("album", n, nullptr);
    setOrder (packOrder (kDefaultOrder)); useAlbumCurve();
}

bool SteelProcessor::loadIr (const File& f)
{
    AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> rd (f.existsAsFile() ? fm.createReaderFor (f) : nullptr);
    if (rd == nullptr || rd->lengthInSamples < 8) { irReady = false; return false; }
    conv.loadImpulseResponse (f, dsp::Convolution::Stereo::no, dsp::Convolution::Trim::yes, (size_t) (rd->sampleRate * 0.5));
    state.state.setProperty ("ir", f.getFullPathName(), nullptr);
    irReady = true; return true;
}

static bool readCurve (const String& text, Curve& c) { const auto tk = StringArray::fromTokens (text, ",", ""); if (tk.size() != kBands) return false; for (int i = 0; i < kBands; ++i) c[(size_t) i] = jlimit (-14.0f, 14.0f, tk[i].getFloatValue()); return true; }
void SteelProcessor::getStateInformation (MemoryBlock& m) { if (auto x = state.copyState().createXml()) copyXmlToBinary (*x, m); }
void SteelProcessor::setStateInformation (const void* d, int n)
{
    auto x = getXmlFromBinary (d, n);
    if (x == nullptr || ! x->hasTagName (state.state.getType())) return;
    state.replaceState (ValueTree::fromXml (*x));
    const String ir = state.state.getProperty ("ir", "").toString();
    if (ir.isNotEmpty()) loadIr (File (ir)); else irReady = false;

    auto tk = StringArray::fromTokens (state.state.getProperty ("order", "").toString(), ",", ""); int o[numB] = {}; int seen = 0;
    if (tk.size() == numB) for (int i = 0; i < numB; ++i) { o[i] = jlimit (0, numB - 1, tk[i].getIntValue()); seen |= 1 << o[i]; }
    setOrder (packOrder (seen == (1 << numB) - 1 ? o : kDefaultOrder));      // a damaged order falls back to the standard one

    // A project always sounds as it was saved, whatever has been matched since.
    Curve c; if (matchName().isNotEmpty() && readCurve (state.state.getProperty ("matchCurve", "").toString(), c)) { cancelLearning(); setCurve (c); } else useFactoryCurve();
    loadLibrary();
}

void SteelProcessor::setOrder (unsigned long long v)
{
    order = v; StringArray a; for (int i = 0; i < numB; ++i) a.add (String (slotOf (v, i)));
    state.state.setProperty ("order", a.joinIntoString (","), nullptr);
}
void SteelProcessor::moveBlock (int from, int to)
{
    if (from == to || ! isPositiveAndBelow (from, (int) numB) || ! isPositiveAndBelow (to, (int) numB)) return;
    Array<int> a; for (int i = 0; i < numB; ++i) a.add (blockAt (i));
    a.move (from, to); setOrder (packOrder (a.begin())); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void SteelProcessor::setCurve (const Curve& c)
{
    curve = c; const auto g = solveBands (c); for (size_t i = 0; i < kBands; ++i) engine.bandGain[i] = g[i];
}
File& SteelProcessor::libraryFile() { static File f = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Southern Steel").getChildFile ("matches.xml"); return f; }
void SteelProcessor::loadLibrary() { library = ValueTree ("Matches"); if (auto x = parseXMLIfTagMatches (libraryFile(), "Matches")) library = ValueTree::fromXml (*x); }
static Identifier slotId (int n) { return Identifier ("a" + String (n)); }
bool SteelProcessor::albumHasMatch (int n) const { return library.getChildWithName (slotId (n)).isValid(); }

void SteelProcessor::useFactoryCurve() { cancelLearning(); state.state.setProperty ("matchName", "", nullptr); Curve c; std::copy_n (kCurve[album()], kBands, c.begin()); setCurve (c); }
void SteelProcessor::useAlbumCurve()
{
    loadLibrary(); const auto v = library.getChildWithName (slotId (album())); Curve c; if (! v.isValid() || ! readCurve (v["curve"].toString(), c)) { useFactoryCurve(); return; }
    cancelLearning(); state.state.setProperty ("matchCurve", v["curve"], nullptr); state.state.setProperty ("matchName", v["name"], nullptr); setCurve (c);
}
void SteelProcessor::keepMatch (const Curve& c, const String& name)
{
    StringArray a; for (auto v : c) a.add (String (v, 2)); state.state.setProperty ("matchCurve", a.joinIntoString (","), nullptr); state.state.setProperty ("matchName", name, nullptr); setCurve (c);
    loadLibrary(); library.getOrCreateChildWithName (slotId (album()), nullptr).setProperty ("name", name, nullptr).setProperty ("curve", a.joinIntoString (","), nullptr);
    libraryFile().getParentDirectory().createDirectory(); if (auto x = library.createXml()) x->writeTo (libraryFile());
}
void SteelProcessor::forgetMatch() { loadLibrary(); library.removeChild (library.getChildWithName (slotId (album())), nullptr); if (libraryFile().existsAsFile()) if (auto x = library.createXml()) x->writeTo (libraryFile()); useFactoryCurve(); }
void SteelProcessor::matchTo (const SongBalance& s, const String& name)
{
    ref = s.balance; refReady = true; refName = name; Curve now; std::copy_n (kNow[album()], kBands, now.begin()); keepMatch (curveFor (ref, now), refName);
}
bool SteelProcessor::loadReference (const File& f) { const auto s = guitarFromSong (f); if (! s.ok) return false; matchTo (s, f.getFileNameWithoutExtension()); return true; }
void SteelProcessor::startLearning() { if (refReady && ! engine.capture.empty()) { learning = true; engine.capturePos = 0; startTimerHz (10); } }
bool SteelProcessor::finishLearning()
{
    const int n = jmin (engine.capturePos.load(), (int) engine.capture.size()); cancelLearning(); Curve now;
    if (! refReady || n <= 0 || ! balanceOf (engine.capture.data(), n, rate, now)) return false;
    keepMatch (curveFor (ref, now), refName); return true;
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SteelProcessor(); }
