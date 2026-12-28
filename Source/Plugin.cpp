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
      state (*this, nullptr, "SouthernSteel", layout())
{
    for (int i = 0; i < numP; ++i) raw[(size_t) i] = state.getRawParameterValue (kParams[i].id);
    state.state.setProperty ("album", 4, nullptr);
}

bool SteelProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto in = b.getMainInputChannelSet();
    return b.getMainOutputChannelSet() == AudioChannelSet::stereo() && (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo());
}

void SteelProcessor::prepareToPlay (double sr, int block)
{
    maxBlock = jmax (32, block);
    mono.assign ((size_t) maxBlock, 0); l = r = mono;
    engine.prepare (sr, maxBlock);
    conv.prepare ({ sr, (uint32) maxBlock, 1 });
    setLatencySamples (engine.latency());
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
        engine.process (mono.data(), l.data(), r.data(), n, t, irReady ? &conv : nullptr);
        buf.copyFrom (0, o, l.data(), n); buf.copyFrom (1, o, r.data(), n);
        po = jmax (po, buf.getMagnitude (o, n));
    }
    inPeak = jmax (pi, inPeak.load() * 0.93f); outPeak = jmax (po, outPeak.load() * 0.93f);
}

void SteelProcessor::applyPreset (int n)
{
    if (! isPositiveAndBelow (n, (int) presets().size())) return;
    for (int i = 0; i < numP; ++i)
    {
        if (i == inTrim || i == inChan || i == cabMode) continue;   // these belong to the player's setup, not the album
        auto* q = state.getParameter (kParams[i].id);
        q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (presetValue (n, i))); q->endChangeGesture();
    }
    state.state.setProperty ("album", n, nullptr);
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

void SteelProcessor::getStateInformation (MemoryBlock& m) { if (auto x = state.copyState().createXml()) copyXmlToBinary (*x, m); }
void SteelProcessor::setStateInformation (const void* d, int n)
{
    auto x = getXmlFromBinary (d, n);
    if (x == nullptr || ! x->hasTagName (state.state.getType())) return;
    state.replaceState (ValueTree::fromXml (*x));
    const String ir = state.state.getProperty ("ir", "").toString();
    if (ir.isNotEmpty()) loadIr (File (ir)); else irReady = false;
}

//==============================================================================
namespace col { const Colour bg (0xff17191b), panel (0xff222528), line (0xff363b3f), text (0xffe6e2d8), dim (0xff9a9c9a), hot (0xffd9622b); }

struct Look : LookAndFeel_V4
{
    Look()
    {
        setColour (ComboBox::backgroundColourId, col::panel); setColour (ComboBox::outlineColourId, col::line); setColour (ComboBox::textColourId, col::text);
        setColour (PopupMenu::backgroundColourId, col::panel); setColour (PopupMenu::textColourId, col::text); setColour (PopupMenu::highlightedBackgroundColourId, col::hot);
        setColour (TextButton::buttonColourId, col::panel); setColour (TextButton::textColourOffId, col::text);
        setColour (Slider::textBoxTextColourId, col::dim); setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (Label::textColourId, col::text);
    }
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&) override
    {
        const auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre(); const float r = jmin (w, h) * 0.5f - 3, a = a0 + pos * (a1 - a0);
        Path track, val;
        track.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true); val.addCentredArc (c.x, c.y, r, r, 0, a0, a, true);
        g.setColour (col::line); g.strokePath (track, PathStrokeType (3));
        g.setColour (col::hot);  g.strokePath (val, PathStrokeType (3));
        g.setColour (Colour (0xff0e0f10)); g.fillEllipse (Rectangle<float> (2 * r - 9, 2 * r - 9).withCentre (c));
        g.setColour (col::text); g.drawLine ({ c.getPointOnCircumference (r * 0.25f, a), c.getPointOnCircumference (r - 7, a) }, 2.2f);
    }
    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&) override
    {
        const float cx = x + w * 0.5f, mid = y + h * 0.5f;
        g.setColour (col::line); g.fillRect (cx - 1.5f, (float) y, 3.0f, (float) h); g.fillRect (cx - 9, mid, 18.0f, 1.0f);
        g.setColour (col::hot);  g.fillRect (cx - 1.5f, jmin (pos, mid), 3.0f, std::abs (pos - mid));
        g.setColour (col::text); g.fillRoundedRectangle (cx - 10, pos - 4, 20, 8, 2);
    }
};

struct Control : Component
{
    Control (SteelProcessor& p, int i, const String& label, bool vertical = false) : name (label)
    {
        if (kParams[i].choices)
        {
            box.addItemList (StringArray::fromTokens (kParams[i].choices, "|", ""), 1); addAndMakeVisible (box); box.setTitle (kParams[i].name);
            boxA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, kParams[i].id, box);
        }
        else
        {
            slider.setSliderStyle (vertical ? Slider::LinearVertical : Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (Slider::TextBoxBelow, false, 64, 16); slider.setTitle (kParams[i].name);
            addAndMakeVisible (slider);
            sliderA = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.state, kParams[i].id, slider);
            slider.setTextValueSuffix (vertical || String (kParams[i].unit).isEmpty() ? String() : " " + String (kParams[i].unit));
            slider.setDoubleClickReturnValue (true, kParams[i].def);
        }
    }
    void paint (Graphics& g) override { g.setColour (col::text); g.setFont (FontOptions (13.0f)); g.drawText (name, getLocalBounds().removeFromTop (18), Justification::centred); }
    void resized() override
    {
        auto b = getLocalBounds().withTrimmedTop (18);
        if (boxA) box.setBounds (b.withSizeKeepingCentre (b.getWidth() - 6, 26)); else slider.setBounds (b);
    }
    String name; Slider slider; ComboBox box;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> sliderA; std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> boxA;
};

struct SteelEditor : AudioProcessorEditor, private Timer
{
    struct Panel { String title; Rectangle<int> area; std::vector<int> ids; };
    SteelEditor (SteelProcessor& s) : AudioProcessorEditor (s), proc (s)
    {
        setLookAndFeel (&look);
        for (int i = 0; i < (int) presets().size(); ++i) albums.addItem (String (presets()[(size_t) i].name) + "  (" + presets()[(size_t) i].year + ")", i + 1);
        albums.setTitle ("Album"); addAndMakeVisible (albums);
        albums.onChange = [this] { const int n = albums.getSelectedId() - 1; if (n >= 0 && n != proc.album()) { proc.applyPreset (n); repaint(); } };
        for (auto* b : { &prev, &next, &reset, &ir }) addAndMakeVisible (*b);
        prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); };
        reset.onClick = [this] { proc.applyPreset (proc.album()); };
        ir.onClick = [this]
        {
            SafePointer<SteelEditor> self (this);
            chooser = std::make_unique<FileChooser> ("Choose a cabinet impulse response", File(), "*.wav;*.aif;*.aiff;*.flac");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = self] (const FileChooser& c)
            {
                if (safe == nullptr || c.getResult() == File()) return;
                if (safe->proc.loadIr (c.getResult())) { auto* q = safe->proc.state.getParameter ("cabMode"); q->setValueNotifyingHost (q->convertTo0to1 (1)); }
                else AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Impulse response", "That file could not be read as audio.");
            });
        };
        add ("INPUT + GATE", { 12, 92, 228, 186 }, { inTrim, gateThr, gateRel, inChan }, { "Input", "Threshold", "Release", "Channel" }, 3);
        add ("PARAMETRIC EQ", { 248, 92, 404, 186 }, { pqLoF, pqLoG, pqLoQ, pqMidF, pqMidG, pqMidQ, pqHiF, pqHiG, pqHiQ, pqOn }, { "Low Hz", "Low dB", "Low Q", "Mid Hz", "Mid dB", "Mid Q", "High Hz", "High dB", "High Q", "Power" }, 5);
        add ("SIX BAND EQ", { 660, 92, 408, 186 }, { m100, m200, m400, m800, m1k6, m3k2, mxrLvl, mxrOn }, { "100", "200", "400", "800", "1.6k", "3.2k", "Push", "Power" }, 8, true);
        add ("AMP", { 12, 288, 640, 118 }, { ampModel, gain, bass, mid, treble, pres }, { "Model", "Gain", "Bass", "Mid", "Treble", "Presence" }, 6);
        add ("AMP BLEND", { 660, 288, 408, 118 }, { wetAmp, hotAmp, flMix, flRate }, { "Flanged Amp", "Hot Amp", "Flange Depth", "Flange Rate" }, 4);
        add ("CABINET + MIC", { 12, 416, 640, 118 }, { cabMode, mic, micPos, room, lowCut, highCut }, { "Cabinet", "Mic", "Off Centre", "Room", "Low Cut", "High Cut" }, 6);
        add ("WIDTH + OUTPUT", { 660, 416, 408, 118 }, { dblOn, dblMs, chMix, outLvl }, { "Doubler", "Delay", "Chorus", "Output" }, 4);
        setSize (1080, 546); timerCallback(); startTimerHz (24);
    }
    ~SteelEditor() override { setLookAndFeel (nullptr); }

    void add (String title, Rectangle<int> area, std::vector<int> ids, StringArray names, int cols, bool vertical = false)
    {
        panels.push_back ({ title, area, ids });
        auto b = area.reduced (6, 4).withTrimmedTop (20); const int rows = ((int) ids.size() + cols - 1) / cols;
        const int w = vertical ? 45 : b.getWidth() / cols, h = b.getHeight() / rows;
        for (int i = 0; i < (int) ids.size(); ++i)
        {
            const bool choice = kParams[ids[(size_t) i]].choices != nullptr;
            auto* c = controls.add (new Control (proc, ids[(size_t) i], names[i], vertical && ! choice));
            addAndMakeVisible (c);
            const bool wide = ids[(size_t) i] == inChan;
            c->setBounds (b.getX() + (i % cols) * w, b.getY() + (i / cols) * h, wide ? w * 2 : vertical && choice ? b.getWidth() - 7 * w : w, h);
        }
    }
    void step (int d) { const int n = (int) presets().size(); albums.setSelectedId ((proc.album() + d + n) % n + 1); }
    void resized() override
    {
        prev.setBounds (250, 14, 30, 30); albums.setBounds (284, 14, 330, 30); next.setBounds (618, 14, 30, 30);
        reset.setBounds (660, 14, 100, 30); ir.setBounds (768, 14, 140, 30);
    }
    void timerCallback() override
    {
        if (albums.getSelectedId() != proc.album() + 1) { albums.setSelectedId (proc.album() + 1, dontSendNotification); repaint(); }
        const auto nm = proc.irName(); ir.setButtonText (nm.isEmpty() ? "Load cab IR..." : nm.substring (0, 18));
        repaint (920, 10, 150, 40);
    }
    void paint (Graphics& g) override
    {
        g.fillAll (col::bg);
        g.setColour (col::text); g.setFont (FontOptions (25.0f, Font::bold)); g.drawText ("SOUTHERN STEEL", 14, 10, 230, 36, Justification::centredLeft);
        const auto& p = presets()[(size_t) jlimit (0, (int) presets().size() - 1, proc.album())];
        g.setFont (FontOptions (14.0f, Font::bold)); g.setColour (col::hot); g.drawText (p.evidence, 14, 58, 226, 22, Justification::centredLeft);
        g.setFont (FontOptions (14.0f)); g.setColour (col::text); g.drawFittedText (p.note, 250, 52, 818, 34, Justification::centredLeft, 2);
        for (auto& q : panels)
        {
            g.setColour (col::panel); g.fillRoundedRectangle (q.area.toFloat(), 5);
            g.setColour (col::dim); g.setFont (FontOptions (12.0f, Font::bold)); g.drawText (q.title, q.area.reduced (10, 5).removeFromTop (16), Justification::centredLeft);
        }
        meter (g, "IN", 14, proc.inPeak); meter (g, "OUT", 32, proc.outPeak);
    }
    void meter (Graphics& g, const char* t, int y, float v)
    {
        const float dB = Decibels::gainToDecibels (v, -60.0f);
        g.setColour (col::dim); g.setFont (FontOptions (12.0f)); g.drawText (t, 922, y - 2, 30, 14, Justification::centredLeft);
        g.setColour (col::line); g.fillRect (954, y, 112, 9);
        g.setColour (dB > -1 ? Colours::red : col::hot); g.fillRect (954.0f, (float) y, 112 * jlimit (0.0f, 1.0f, (dB + 60) / 60), 9.0f);
        if (t[0] == 'I') { g.setColour (col::text); g.fillRect (954 + 112 * 52 / 60, y - 2, 2, 13); }   // aim for -8 dB peaks
    }
    SteelProcessor& proc; Look look; ComboBox albums; TextButton prev { "<" }, next { ">" }, reset { "Reset tone" }, ir { "Load cab IR..." };
    OwnedArray<Control> controls; std::vector<Panel> panels; std::unique_ptr<FileChooser> chooser;
};

AudioProcessorEditor* SteelProcessor::createEditor() { return new SteelEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SteelProcessor(); }
