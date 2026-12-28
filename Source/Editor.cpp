#include "Plugin.h"
using namespace juce;

namespace
{
const Colour kText (0xfff1ece0), kDim (0xffa7a39a), kInk (0xff0d0d0f);
const Colour kAccent[11] = { Colour (0xffc9a227), Colour (0xff4fa86b), Colour (0xff6d7fe0), Colour (0xffd84f8a), Colour (0xffe08a2b), Colour (0xffd23b34), Colour (0xff35b5b0), Colour (0xff93b836), Colour (0xffe3602a), Colour (0xff8aa0b4), Colour (0xffd9b98a) };

enum Kind { pedal, rack, ampK, cabK };
struct BlockInfo { const char* name; const char* title; Kind kind; uint32 colour; std::vector<int> ids; std::vector<const char*> names; const char* tip; };
const BlockInfo& info (int b)
{
    static const BlockInfo t[numB] = {
        { "Pitch", "PITCH PEDAL", pedal, 0xffb3202a, { whPitch, whMix }, { "Shift", "Mix" }, "Automate Shift in REAPER to get dive-bombs and octave squeals." },
        { "Wah", "WAH PEDAL", pedal, 0xff3a3d42, { waPos, waRes }, { "Pedal", "Resonance" }, "Automate Pedal, or map it to a MIDI expression pedal in REAPER." },
        { "Drive", "OVERDRIVE", pedal, 0xff2f8f4e, { drDrive, drTone, drLevel }, { "Drive", "Tone", "Level" }, "Low drive and high level in front of the amp tightens palm mutes." },
        { "Para EQ", "PARAMETRIC EQUALISER", rack, 0xff2a2d33, { pqLoF, pqLoG, pqLoQ, pqMidF, pqMidG, pqMidQ, pqHiF, pqHiG, pqHiQ }, { "Low Hz", "Low dB", "Low Q", "Mid Hz", "Mid dB", "Mid Q", "High Hz", "High dB", "High Q" }, "His tech said the two EQs worked as a giant gain stage. Move this after the amp and it shapes tone instead." },
        { "Six Band", "SIX BAND EQ", pedal, 0xff2d62b8, { m100, m200, m400, m800, m1k6, m3k2, mxrLvl }, { "100", "200", "400", "800", "1.6k", "3.2k", "Push" }, "Boosting into the amp adds gain at that frequency." },
        { "Amp", "AMPLIFIER", ampK, 0xff1b1c1f, { ampModel, gain, bass, mid, treble, pres, hotAmp, wetAmp, flMix, flRate }, { "Model", "Gain", "Bass", "Mid", "Treble", "Presence", "Hot Amp", "Flanged Amp", "Flange Depth", "Flange Rate" }, "Hot Amp and Flanged Amp blend in a second and third head, as on Far Beyond Driven." },
        { "Gate", "NOISE GATE", rack, 0xff24262b, { inTrim, gateThr, gateRel, inChan }, { "Input", "Threshold", "Release", "Channel" }, "The gate listens to your clean guitar, so it stays tight wherever you place it." },
        { "Flanger", "FLANGER / DOUBLER", pedal, 0xff8c8f94, { fpRate, fpDepth, fpFb, fpMix }, { "Speed", "Width", "Regen", "Mix" }, "After the amp it sweeps the distortion. Before the amp it is subtler." },
        { "Cabinet", "CABINET + MIC", cabK, 0xff202125, { cabModel, cabMode, mic, micPos, room, lowCut, highCut, outLvl }, { "Cabinet", "Source", "Mic", "Off Centre", "Room", "Low Cut", "High Cut", "Output" }, "You can also drag the microphone across the speaker in the picture." },
        { "Match", "RECORD MATCH", rack, 0xff2b2622, { mqAmt }, { "Amount" }, "" },
        { "Chorus", "CHORUS ENSEMBLE", pedal, 0xff6f8fa8, { chRate, chMix }, { "Rate", "Mix" }, "Spreads one take across the speakers." },
        { "Delay", "DELAY", pedal, 0xffd8d2c0, { dlTime, dlFb, dlMix }, { "Time", "Repeats", "Mix" }, "Best after the cabinet." },
        { "Reverb", "REVERB", rack, 0xff2c2a34, { rvSize, rvMix }, { "Size", "Mix" }, "Best near the end of the chain." },
        { "Doubler", "DOUBLE TRACK", rack, 0xff2a3030, { dblMs, outLvl }, { "Delay", "Output" }, "Turn this off if you record two takes and pan them yourself." } };
    return t[b];
}

void screw (Graphics& g, float x, float y, float r) { g.setGradientFill (ColourGradient (Colour (0xffc8c8c8), x - r, y - r, Colour (0xff55565a), x + r, y + r, false)); g.fillEllipse (x - r, y - r, 2 * r, 2 * r); g.setColour (Colours::black.withAlpha (0.6f)); g.drawLine (x - r * 0.6f, y - r * 0.4f, x + r * 0.6f, y + r * 0.4f, r * 0.35f); }
void tolex (Graphics& g, Rectangle<float> r, Colour c, float corner)
{
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r.translated (0, 5).expanded (2), corner);
    g.setGradientFill (ColourGradient (c.brighter (0.12f), r.getX(), r.getY(), c.darker (0.45f), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle (r, corner);
    Random rn (11); g.saveState(); Path p; p.addRoundedRectangle (r, corner); g.reduceClipRegion (p);
    for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 26); ++i) { const float x = r.getX() + rn.nextFloat() * r.getWidth(), y = r.getY() + rn.nextFloat() * r.getHeight(); g.setColour ((rn.nextBool() ? Colours::white : Colours::black).withAlpha (0.07f)); g.fillRect (x, y, 1.6f, 1.2f); }
    g.restoreState(); g.setColour (Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (r.reduced (0.7f), corner, 1.2f);
}
void corners (Graphics& g, Rectangle<float> r, float s)
{
    for (int i = 0; i < 4; ++i) { const float x = i % 2 ? r.getRight() - s : r.getX(), y = i / 2 ? r.getBottom() - s : r.getY(); g.setGradientFill (ColourGradient (Colour (0xff6d6f74), x, y, Colour (0xff1d1e20), x + s, y + s, false)); g.fillRoundedRectangle (x, y, s, s, s * 0.3f); screw (g, x + s * 0.5f, y + s * 0.5f, s * 0.14f); }
}
void weave (Graphics& g, Rectangle<float> r, Colour c)
{
    g.setColour (c); g.fillRect (r); g.saveState(); g.reduceClipRegion (r.toNearestInt());
    g.setColour (c.brighter (0.25f).withAlpha (0.55f)); for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 5) g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 0.8f);
    g.setColour (Colours::black.withAlpha (0.5f)); for (float x = r.getX(); x < r.getRight() + r.getHeight(); x += 5) g.drawLine (x, r.getBottom(), x - r.getHeight(), r.getY(), 0.8f);
    g.restoreState();
}
void speaker (Graphics& g, Point<float> c, float r)
{
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c));
    g.setGradientFill (ColourGradient (Colour (0xff4a4a4d).withAlpha (0.85f), c.x, c.y, Colour (0xff101012).withAlpha (0.85f), c.x + r * 0.9f, c.y, true)); g.fillEllipse (Rectangle<float> (1.84f * r, 1.84f * r).withCentre (c));
    for (float k : { 0.9f, 0.72f, 0.56f }) { g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (Rectangle<float> (2 * r * k, 2 * r * k).withCentre (c), 1.6f); }
    g.setGradientFill (ColourGradient (Colour (0xff85868a), c.x - r * 0.1f, c.y - r * 0.12f, Colour (0xff1c1c1f), c.x + r * 0.25f, c.y + r * 0.25f, true)); g.fillEllipse (Rectangle<float> (0.6f * r, 0.6f * r).withCentre (c));
}

struct AmpArt { const char* name; uint32 shell, cloth, plate, ink; };
const AmpArt kAmpArt[5] = { { "EIGHTIES COMBO 80", 0xff2b2a2c, 0xff3c3a38, 0xffb9bcc0, 0xff17181a }, { "SOLID STATE 100", 0xff19191b, 0xff26272a, 0xff141416, 0xffe6e2d8 }, { "CENTURY 200", 0xff222326, 0xff1b1c1e, 0xff3d4147, 0xffffffff }, { "WAR MACHINE 300", 0xff141518, 0xff202226, 0xff8b1d1d, 0xffffffff }, { "TUBE HEAD 120", 0xff3a1512, 0xff15110f, 0xffc7a35a, 0xff1a1208 } };

struct Look : LookAndFeel_V4
{
    Colour accent { kAccent[4] };
    Look()
    {
        setColour (PopupMenu::backgroundColourId, Colour (0xff1d1e22)); setColour (PopupMenu::textColourId, kText); setColour (PopupMenu::highlightedTextColourId, kInk);
        setColour (ComboBox::textColourId, kText); setColour (ComboBox::arrowColourId, kText); setColour (TextButton::textColourOffId, kText); setColour (Label::textColourId, kText);
        setColour (Slider::textBoxTextColourId, kText); setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack); setColour (Label::outlineColourId, Colours::transparentBlack);
    }
    void setAccent (Colour c) { accent = c; setColour (PopupMenu::highlightedBackgroundColourId, c); }
    void drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& b) override
    {
        auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1); g.setGradientFill (ColourGradient (Colour (0xff101114), 0, 0, Colour (0xff25262b), 0, (float) h, false)); g.fillRoundedRectangle (r, 5);
        g.setColour (b.hasKeyboardFocus (true) ? accent : Colours::white.withAlpha (0.22f)); g.drawRoundedRectangle (r, 5, 1.2f);
        Path a; a.addTriangle (w - 18.0f, h * 0.42f, w - 8.0f, h * 0.42f, w - 13.0f, h * 0.62f); g.setColour (accent); g.fillPath (a);
    }
    void positionComboBoxText (ComboBox& b, Label& l) override { l.setBounds (6, 0, b.getWidth() - 26, b.getHeight()); l.setFont (FontOptions (14.0f)); }
    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1); g.setGradientFill (ColourGradient (Colour (0xff3a3c43).brighter (over ? 0.15f : 0), 0, 0, Colour (0xff1c1d21), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 5);
        g.setColour (down || over || b.hasKeyboardFocus (true) ? accent : Colours::white.withAlpha (0.2f)); g.drawRoundedRectangle (r, 5, 1.2f);
    }
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) override
    {
        const auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre(); const float r = jmin (w, h) * 0.5f - 7, a = a0 + pos * (a1 - a0);
        for (int i = 0; i <= 10; ++i) { const float t = a0 + i * 0.1f * (a1 - a0); g.setColour (i * 0.1f <= pos + 0.001f ? accent : Colours::white.withAlpha (0.28f)); g.drawLine ({ c.getPointOnCircumference (r + 2.5f, t), c.getPointOnCircumference (r + 6.5f, t) }, 2.0f); }
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c.translated (0, 3)));
        Path sk; for (int i = 0; i < 48; ++i) { const float t = i * MathConstants<float>::twoPi / 48 + a; const auto q = c.getPointOnCircumference (i % 2 ? r : r - 2.2f, t); i ? sk.lineTo (q) : sk.startNewSubPath (q); } sk.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0xff3b3c41), c.x - r, c.y - r, Colour (0xff08080a), c.x + r, c.y + r, false)); g.fillPath (sk);
        g.setGradientFill (ColourGradient (Colour (0xffd9dade), c.x - r * 0.5f, c.y - r * 0.6f, Colour (0xff6c6e74), c.x + r * 0.5f, c.y + r * 0.6f, false)); g.fillEllipse (Rectangle<float> (1.24f * r, 1.24f * r).withCentre (c));
        g.setColour (kInk); g.drawLine ({ c.getPointOnCircumference (r * 0.12f, a), c.getPointOnCircumference (r * 0.6f, a) }, 3.0f); g.setColour (Colours::white); g.drawLine ({ c.getPointOnCircumference (r * 0.68f, a), c.getPointOnCircumference (r - 2, a) }, 2.4f);
        if (s.hasKeyboardFocus (true)) { g.setColour (accent.withAlpha (0.6f)); g.drawEllipse (Rectangle<float> (2 * r + 16, 2 * r + 16).withCentre (c), 1.0f); }
    }
    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&) override
    {
        const float cx = x + w * 0.5f; g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (cx - 3, (float) y, 6, (float) h, 3);
        for (int i = 0; i <= 6; ++i) { g.setColour (Colours::white.withAlpha (i == 3 ? 0.6f : 0.25f)); g.fillRect (cx - 14, y + h * i / 6.0f, 28.0f, 1.0f); }
        const Rectangle<float> t (cx - 13, pos - 9, 26, 18); g.setGradientFill (ColourGradient (Colour (0xffe8e8ea), 0, t.getY(), Colour (0xff75777c), 0, t.getBottom(), false)); g.fillRoundedRectangle (t, 3); g.setColour (accent); g.fillRect (cx - 13, pos - 1.5f, 26.0f, 3.0f);
    }
    void drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool) override
    {
        const float h = (float) b.getHeight(); const bool on = b.getToggleState(); const Point<float> c (h * 0.5f, h * 0.5f);
        g.setGradientFill (ColourGradient (Colour (0xffe0e0e2), c.x - 9, c.y - 9, Colour (0xff5b5d62), c.x + 9, c.y + 9, false)); g.fillEllipse (Rectangle<float> (h - 6, h - 6).withCentre (c)); g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (Rectangle<float> (h - 14, h - 14).withCentre (c), 1.5f);
        const Rectangle<float> led (h + 4, c.y - 6, 12, 12); if (on) { g.setGradientFill (ColourGradient (accent.withAlpha (0.7f), led.getCentreX(), led.getCentreY(), accent.withAlpha (0.0f), led.getCentreX() + 14, led.getCentreY(), true)); g.fillEllipse (led.expanded (8)); } g.setColour (on ? accent.brighter (0.5f) : Colour (0xff35161a)); g.fillEllipse (led);
        g.setColour (over || b.hasKeyboardFocus (true) ? Colours::white : kText); g.setFont (FontOptions (15.0f, Font::bold)); g.drawText (on ? "ON" : "BYPASSED", (int) h + 24, 0, 100, (int) h, Justification::centredLeft);
    }
};

struct Control : Component
{
    Control (SteelProcessor& p, int i, const String& label, bool vertical, bool darkText) : name (label), dark (darkText)
    {
        const auto& k = kParams[i];
        if (k.choices) { box.addItemList (StringArray::fromTokens (k.choices, "|", ""), 1); addAndMakeVisible (box); box.setTitle (k.name); boxA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, k.id, box); return; }
        slider.setSliderStyle (vertical ? Slider::LinearVertical : Slider::RotaryHorizontalVerticalDrag); slider.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18); slider.setTitle (k.name);
        slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack); slider.setColour (Slider::textBoxTextColourId, dark ? kInk : kText);
        addAndMakeVisible (slider); sliderA = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.state, k.id, slider);
        slider.setTextValueSuffix (vertical || String (k.unit).isEmpty() ? String() : " " + String (k.unit)); slider.setDoubleClickReturnValue (true, k.def);
    }
    void paint (Graphics& g) override { g.setColour (dark ? kInk : kText); g.setFont (FontOptions (14.0f, Font::bold)); g.drawText (name, getLocalBounds().removeFromTop (18), Justification::centred); }
    void resized() override { auto b = getLocalBounds().withTrimmedTop (18); if (boxA) box.setBounds (b.withSizeKeepingCentre (b.getWidth() - 8, 30)); else slider.setBounds (b); }
    String name; bool dark; Slider slider; ComboBox box;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> sliderA; std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> boxA;
};

float val (SteelProcessor& p, int i) { return p.state.getRawParameterValue (kParams[i].id)->load(); }
void setVal (SteelProcessor& p, int i, float v) { auto* q = p.state.getParameter (kParams[i].id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }

//============================================================================== signal chain
struct Chain : Component, SettableTooltipClient
{
    Chain (SteelProcessor& p, Look& l) : proc (p), look (l) { setTitle ("Signal chain"); setTooltip ("Drag a unit to move it. Click its light to switch it on or off."); }
    float w() const { return getWidth() / (float) numB; }
    int slotAt (float x) const { return jlimit (0, numB - 1, (int) (x / w())); }
    std::function<void (int)> onSelect; int selected = bAmp;

    void icon (Graphics& g, int b, Rectangle<float> r, bool on)
    {
        const auto& f = info (b); const Colour c = Colour (f.colour).withMultipliedSaturation (on ? 1.0f : 0.35f).withMultipliedBrightness (on ? 1.0f : 0.6f);
        if (f.kind == pedal)
        {
            r = r.withSizeKeepingCentre (44, 62); g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (r.translated (2, 4), 5); g.setGradientFill (ColourGradient (c.brighter (0.35f), r.getX(), r.getY(), c.darker (0.35f), r.getRight(), r.getBottom(), false)); g.fillRoundedRectangle (r, 5);
            if (b == bWah || b == bPitch) { auto t = r.reduced (7, 6); g.setColour (Colour (0xff17181a)); g.fillRoundedRectangle (t, 3); g.setColour (Colours::white.withAlpha (0.22f)); for (float y = t.getY() + 5; y < t.getBottom() - 2; y += 6) g.fillRect (t.getX() + 3, y, t.getWidth() - 6, 2.0f); }
            else if (b == bSix) { for (int i = 0; i < 6; ++i) { const float x = r.getX() + 6 + i * 5.8f; g.setColour (Colours::black.withAlpha (0.6f)); g.fillRect (x, r.getY() + 8, 2.0f, 28.0f); g.setColour (Colours::white); g.fillRect (x - 1.5f, r.getY() + 22 - val (proc, m100 + i) * 0.8f, 5.0f, 3.5f); } }
            else { for (int i = 0; i < 2; ++i) { g.setColour (kInk); g.fillEllipse (r.getX() + 7 + i * 17, r.getY() + 8, 13, 13); g.setColour (Colours::white); g.fillRect (r.getX() + 12.7f + i * 17, r.getY() + 9, 1.8f, 6.0f); } }
            g.setGradientFill (ColourGradient (Colour (0xffeeeeee), r.getCentreX() - 5, r.getBottom() - 16, Colour (0xff66686c), r.getCentreX() + 5, r.getBottom() - 6, false)); if (b != bWah && b != bPitch) g.fillEllipse (r.getCentreX() - 5.5f, r.getBottom() - 17, 11, 11);
        }
        else if (f.kind == rack)
        {
            r = r.withSizeKeepingCentre (64, 34); g.setColour (Colours::black.withAlpha (0.5f)); g.fillRect (r.translated (2, 4)); g.setGradientFill (ColourGradient (c.brighter (0.5f), 0, r.getY(), c, 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 2);
            for (float y : { r.getY() + 7, r.getBottom() - 7 }) { screw (g, r.getX() + 5, y, 2); screw (g, r.getRight() - 5, y, 2); }
            if (b == bMatch) { Path q; for (int i = 0; i < kBands; ++i) { const Point<float> pt (r.getX() + 11 + i * 2, r.getCentreY() - proc.curve[(size_t) i] * 0.8f); i ? q.lineTo (pt) : q.startNewSubPath (pt); } g.setColour (on ? look.accent : kDim); g.strokePath (q, PathStrokeType (1.8f)); }
            else for (int i = 0; i < 4; ++i) { g.setColour (kInk); g.fillEllipse (r.getX() + 12 + i * 11, r.getCentreY() - 4.5f, 9, 9); g.setColour (on ? look.accent : kDim); g.fillRect (r.getX() + 15.8f + i * 11, r.getCentreY() - 4, 1.6f, 4.0f); }
        }
        else if (f.kind == ampK) { r = r.withSizeKeepingCentre (68, 40); const auto& a = kAmpArt[(int) val (proc, ampModel)]; tolex (g, r, Colour (a.shell).withMultipliedBrightness (on ? 1.3f : 0.7f), 4); weave (g, r.reduced (5).removeFromTop (16), Colour (a.cloth)); auto pl = r.reduced (5).removeFromBottom (11); g.setColour (Colour (a.plate)); g.fillRect (pl); g.setColour (Colour (a.ink)); for (int i = 0; i < 6; ++i) g.fillEllipse (pl.getX() + 5 + i * 9, pl.getCentreY() - 2.5f, 5, 5); }
        else { r = r.withSizeKeepingCentre (56, 60); tolex (g, r, Colour (0xff242529).withMultipliedBrightness (on ? 1.2f : 0.7f), 4); weave (g, r.reduced (5), Colour (0xff1c1d20)); const bool two = (int) val (proc, cabModel) == 0; for (int i = 0; i < (two ? 2 : 4); ++i) speaker (g, { r.getX() + 17 + (i % 2) * 22, two ? r.getCentreY() : r.getY() + 19 + (i / 2) * 22 }, 10); }
    }
    void paint (Graphics& g) override
    {
        auto b = getLocalBounds().toFloat(); g.setGradientFill (ColourGradient (Colour (0xff1b1612), 0, 0, Colour (0xff0e0c0b), 0, b.getBottom(), false)); g.fillRoundedRectangle (b, 8);
        Random rn (4); for (int i = 0; i < 26; ++i) { g.setColour (Colours::white.withAlpha (0.012f + 0.012f * rn.nextFloat())); g.fillRect (0.0f, rn.nextFloat() * b.getHeight(), b.getWidth(), 1.0f + rn.nextFloat() * 2); }
        const float cy = 58; Path cable; cable.startNewSubPath (0, cy); for (int i = 0; i < numB; ++i) { const float x = i * w(); cable.cubicTo (x + 4, cy + 12, x + w() - 4, cy + 12, x + w(), cy); }
        g.setColour (Colours::black.withAlpha (0.6f)); g.strokePath (cable, PathStrokeType (7), AffineTransform::translation (0, 3)); g.setColour (look.accent.darker (0.3f)); g.strokePath (cable, PathStrokeType (4)); g.setColour (Colours::white.withAlpha (0.25f)); g.strokePath (cable, PathStrokeType (1), AffineTransform::translation (0, -1));
        for (int i = 0; i < numB; ++i) if (i != drag) slot (g, i, i * w(), 1.0f);
        if (drag >= 0) { const int t = slotAt (mx); g.setColour (look.accent); g.fillRoundedRectangle (t * w() + (t > drag ? w() - 3 : 0), 6, 4, b.getHeight() - 12, 2); slot (g, drag, mx - w() * 0.5f, 0.85f); }
        if (hasKeyboardFocus (true)) { g.setColour (look.accent.withAlpha (0.7f)); g.drawRoundedRectangle (b.reduced (1), 8, 1.2f); }
    }
    void slot (Graphics& g, int i, float x, float alpha)
    {
        const int b = proc.blockAt (i); const bool on = val (proc, kOnParam[b]) > 0.5f; Rectangle<float> r (x, 0, w(), (float) getHeight()); g.saveState(); if (alpha < 1) g.setOpacity (alpha);
        if (b == selected) { g.setColour (look.accent.withAlpha (0.20f)); g.fillRoundedRectangle (r.reduced (3, 5), 6); g.setColour (look.accent); g.drawRoundedRectangle (r.reduced (3, 5), 6, 1.6f); }
        icon (g, b, r.withTrimmedTop (18).withHeight (78), on);
        const Point<float> l (r.getCentreX(), 17); if (on) { g.setGradientFill (ColourGradient (look.accent.withAlpha (0.8f), l.x, l.y, look.accent.withAlpha (0.0f), l.x + 11, l.y, true)); g.fillEllipse (Rectangle<float> (22, 22).withCentre (l)); } g.setColour (on ? look.accent.brighter (0.6f) : Colour (0xff3b2022)); g.fillEllipse (Rectangle<float> (9, 9).withCentre (l));
        g.setColour (on ? kText : kDim); g.setFont (FontOptions (14.0f, Font::bold)); g.drawText (info (b).name, r.withTop (98).withHeight (20), Justification::centred); g.restoreState();
    }
    void mouseDown (const MouseEvent& e) override { grabKeyboardFocus(); down = slotAt (e.position.x); const int b = proc.blockAt (down); if (e.position.y < 28) { toggle (b); down = -1; } else choose (b); }
    void mouseDrag (const MouseEvent& e) override { if (down >= 0 && e.getDistanceFromDragStart() > 6) { drag = down; mx = e.position.x; repaint(); } }
    void mouseUp (const MouseEvent& e) override { if (drag >= 0) proc.moveBlock (drag, slotAt (e.position.x)); drag = down = -1; repaint(); }
    void mouseDoubleClick (const MouseEvent& e) override { if (e.position.y >= 28) toggle (proc.blockAt (slotAt (e.position.x))); }
    void mouseMove (const MouseEvent& e) override { setMouseCursor (e.position.y < 28 ? MouseCursor::PointingHandCursor : MouseCursor::DraggingHandCursor); }
    bool keyPressed (const KeyPress& k) override
    {
        int at = 0; for (int i = 0; i < numB; ++i) if (proc.blockAt (i) == selected) at = i; const int d = k.getKeyCode() == KeyPress::leftKey ? -1 : k.getKeyCode() == KeyPress::rightKey ? 1 : 0;
        if (d != 0) { const int to = jlimit (0, numB - 1, at + d); if (k.getModifiers().isShiftDown()) proc.moveBlock (at, to); else choose (proc.blockAt (to)); repaint(); return true; }
        if (k.getKeyCode() == KeyPress::spaceKey) { toggle (selected); return true; } return false;
    }
    void toggle (int b) { setVal (proc, kOnParam[b], val (proc, kOnParam[b]) > 0.5f ? 0.0f : 1.0f); repaint(); }
    void choose (int b) { selected = b; if (onSelect) onSelect (b); repaint(); }
    SteelProcessor& proc; Look& look; int down = -1, drag = -1; float mx = 0;
};

//============================================================================== the amp, cabinet and microphone picture
struct Stage : Component, SettableTooltipClient
{
    Stage (SteelProcessor& p, Look& l) : proc (p), look (l) { setTitle ("Amp and cabinet"); setTooltip ("Click the amp or cabinet to edit it. Drag the microphone to move it."); }
    std::function<void (int)> onSelect;
    Rectangle<float> head() const { return { 46, 34, 348, 104 }; }
    Rectangle<float> box() const { return (int) val (proc, cabModel) == 0 ? Rectangle<float> (46, 146, 348, 196) : (int) val (proc, cabModel) == 3 ? Rectangle<float> (32, 144, 376, 262) : Rectangle<float> (46, 144, 348, 256); }
    float radius() const { return (int) val (proc, cabModel) == 0 ? 72.0f : 54.0f; }
    Point<float> target() const { auto b = box(); return (int) val (proc, cabModel) == 0 ? Point<float> (b.getX() + b.getWidth() * 0.73f, b.getCentreY()) : Point<float> (b.getX() + b.getWidth() * 0.73f, b.getY() + b.getHeight() * 0.28f); }
    Point<float> micTip() const { const float d = val (proc, micPos) / 10 * radius() * 0.95f; return target().translated (d * 0.8f, d * 0.6f); }
    void paint (Graphics& g) override
    {
        auto b = getLocalBounds().toFloat(); g.setGradientFill (ColourGradient (look.accent.withAlpha (0.30f).overlaidWith (Colour (0x30000000)), 220, 110, Colour (0xff0c0c0e), 220, 460, true)); g.fillRoundedRectangle (b, 8);
        g.setGradientFill (ColourGradient (Colour (0xff2a211b), 0, 392, Colour (0xff100c0a), 0, b.getBottom(), false)); g.fillRect (b.withTop (392)); for (int i = 0; i < 9; ++i) { g.setColour (Colours::black.withAlpha (0.4f)); g.drawLine (220 + (i - 4) * 60.0f, 392, 220 + (i - 4) * 105.0f, b.getBottom(), 1.0f); }
        const bool aOn = val (proc, ampOn) > 0.5f, cOn = val (proc, cabOn) > 0.5f; const auto& a = kAmpArt[jlimit (0, 4, (int) val (proc, ampModel))]; const int cm = (int) val (proc, cabModel);
        auto cb = box(); tolex (g, cb, Colour (a.shell), 9); auto gr = cb.reduced (14); g.setColour (Colours::black); g.fillRect (gr.expanded (2)); weave (g, gr, Colour (a.cloth));
        if (cm == 0) for (int i = 0; i < 2; ++i) speaker (g, { cb.getX() + cb.getWidth() * (i ? 0.73f : 0.27f), cb.getCentreY() }, radius()); else for (int i = 0; i < 4; ++i) speaker (g, { cb.getX() + cb.getWidth() * (i % 2 ? 0.73f : 0.27f), cb.getY() + cb.getHeight() * (i / 2 ? 0.72f : 0.28f) }, radius());
        g.saveState(); g.reduceClipRegion (gr.toNearestInt()); g.setColour (Colours::black.withAlpha (0.28f)); for (float x = gr.getX(); x < gr.getRight(); x += 4) g.fillRect (x, gr.getY(), 1.0f, gr.getHeight()); for (float y = gr.getY(); y < gr.getBottom(); y += 4) g.fillRect (gr.getX(), y, gr.getWidth(), 1.0f); if (! cOn) { g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (gr); } g.restoreState();
        corners (g, cb, 20);

        auto h = head(); g.setColour (Colour (0xff0b0b0c)); g.fillRoundedRectangle (h.getCentreX() - 58, h.getY() - 13, 116, 18, 8); g.setColour (Colour (0xff3b3c40)); g.drawRoundedRectangle (h.getCentreX() - 58, h.getY() - 13, 116, 18, 8, 1.5f);
        tolex (g, h, Colour (a.shell), 9); auto in = h.reduced (13, 11); auto top = in.removeFromTop (42); weave (g, top, Colour (a.cloth));
        if ((int) val (proc, ampModel) == 4) for (int i = 0; i < 4; ++i) { const Point<float> t (top.getX() + 62 + i * 66, top.getCentreY()); const Colour glow (0xffff8a2b); if (aOn) { g.setGradientFill (ColourGradient (glow.withAlpha (0.85f), t.x, t.y, glow.withAlpha (0.0f), t.x + 26, t.y, true)); g.fillEllipse (Rectangle<float> (52, 52).withCentre (t)); } g.setColour (Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (Rectangle<float> (15, 34).withCentre (t), 7, 1.4f); }
        else { const Rectangle<float> badge = top.withSizeKeepingCentre (182, 26); g.setGradientFill (ColourGradient (Colour (0xffd8d9dc), 0, badge.getY(), Colour (0xff6d6f75), 0, badge.getBottom(), false)); g.fillRoundedRectangle (badge, 3); g.setColour (kInk); g.setFont (FontOptions (15.0f, Font::bold | Font::italic)); g.drawText (a.name, badge, Justification::centred); }
        auto pl = in.withTrimmedTop (4); g.setGradientFill (ColourGradient (Colour (a.plate).brighter (0.25f), 0, pl.getY(), Colour (a.plate).darker (0.2f), 0, pl.getBottom(), false)); g.fillRoundedRectangle (pl, 2);
        const int ks[] = { gain, bass, mid, treble, pres, hotAmp, wetAmp }; for (int i = 0; i < 7; ++i) { const Point<float> c (pl.getX() + 34 + i * 38.0f, pl.getCentreY()); const auto& k = kParams[ks[i]]; const float t = (val (proc, ks[i]) - k.lo) / (k.hi - k.lo), an = (t - 0.5f) * 4.7f; g.setColour (Colour (a.ink).withAlpha (0.5f)); g.drawEllipse (Rectangle<float> (25, 25).withCentre (c), 1.0f); g.setColour (kInk); g.fillEllipse (Rectangle<float> (21, 21).withCentre (c)); g.setColour (Colours::white); g.drawLine ({ c, c.getPointOnCircumference (9.5f, an) }, 2.0f); }
        const Point<float> jl (pl.getRight() - 17, pl.getCentreY()); if (aOn) { g.setGradientFill (ColourGradient (look.accent, jl.x, jl.y, look.accent.withAlpha (0.0f), jl.x + 16, jl.y, true)); g.fillEllipse (Rectangle<float> (32, 32).withCentre (jl)); } g.setColour (aOn ? look.accent.brighter (0.8f) : Colour (0xff3b2022)); g.fillEllipse (Rectangle<float> (10, 10).withCentre (jl)); corners (g, h, 17);

        const auto m = micTip(); const float ang = 0.62f; g.setColour (Colours::black.withAlpha (0.45f)); g.drawLine (m.x + 24, m.y + 24, 424, b.getBottom(), 7); g.setColour (Colour (0xff55575d)); g.drawLine (m.x + 20, m.y + 18, 420, b.getBottom(), 4);
        g.saveState(); g.addTransform (AffineTransform::rotation (ang, m.x, m.y)); const bool m58 = val (proc, mic) > 0.5f;
        g.setGradientFill (ColourGradient (Colour (0xff62646b), m.x, m.y - 9, Colour (0xff17181b), m.x, m.y + 9, false)); g.fillRoundedRectangle (m.x + 12, m.y - 7, 62, 14, 5);
        if (m58) { g.setGradientFill (ColourGradient (Colour (0xffd3d4d8), m.x, m.y - 13, Colour (0xff5b5d63), m.x + 20, m.y + 13, false)); g.fillEllipse (m.x - 8, m.y - 13, 28, 26); g.setColour (Colours::black.withAlpha (0.35f)); for (int i = 0; i < 6; ++i) { g.drawLine (m.x - 6 + i * 4.6f, m.y - 11, m.x - 6 + i * 4.6f, m.y + 11, 0.8f); g.drawLine (m.x - 7, m.y - 9 + i * 3.8f, m.x + 19, m.y - 9 + i * 3.8f, 0.8f); } }
        else { g.setColour (Colour (0xff2b2c30)); g.fillRoundedRectangle (m.x - 6, m.y - 9, 24, 18, 4); g.setColour (Colour (0xff9b9da3)); g.fillRect (m.x + 13, m.y - 9, 3.0f, 18.0f); for (int i = 0; i < 3; ++i) g.drawLine (m.x - 3 + i * 5.0f, m.y - 6, m.x - 3 + i * 5.0f, m.y + 6, 1.0f); }
        g.restoreState();
        g.setColour (kDim); g.setFont (FontOptions (14.0f)); g.drawText (String (StringArray::fromTokens (kParams[cabModel].choices, "|", "")[cm]) + (val (proc, cabMode) > 0.5f ? "  -  IR: " + (proc.irName().isEmpty() ? String ("none loaded") : proc.irName()) : String()), 14, getHeight() - 26, 330, 20, Justification::centredLeft);
    }
    void mouseDown (const MouseEvent& e) override { mv = e.position.getDistanceFrom (micTip()) < 34; if (mv) { proc.state.getParameter ("micPos")->beginChangeGesture(); if (onSelect) onSelect (bCab); } else if (onSelect && head().contains (e.position)) onSelect (bAmp); else if (onSelect && box().contains (e.position)) onSelect (bCab); }
    void mouseDrag (const MouseEvent& e) override { if (mv) { setVal (proc, micPos, jlimit (0.0f, 10.0f, 10 * e.position.getDistanceFrom (target()) / (radius() * 0.95f))); repaint(); } }
    void mouseUp (const MouseEvent&) override { if (mv) proc.state.getParameter ("micPos")->endChangeGesture(); mv = false; }
    void mouseMove (const MouseEvent& e) override { setMouseCursor (e.position.getDistanceFrom (micTip()) < 34 ? MouseCursor::DraggingHandCursor : MouseCursor::PointingHandCursor); }
    SteelProcessor& proc; Look& look; bool mv = false;
};

//============================================================================== the selected unit, drawn as hardware
struct Unit : Component
{
    Unit (SteelProcessor& p, Look& l) : proc (p), look (l)
    {
        for (auto* b : { &left, &right, &ir, &ref, &learn, &album }) addChildComponent (*b); addAndMakeVisible (power);
        left.onClick = [this] { shift (-1); }; right.onClick = [this] { shift (1); };
        ir.onClick = [this] { pick ("Choose a cabinet impulse response", [this] (const File& f) { if (proc.loadIr (f)) setVal (proc, cabMode, 1); else warn(); }); };
        ref.onClick = [this] { pick ("Choose a clip where the guitar plays alone", [this] (const File& f) { if (! proc.loadReference (f)) warn(); refresh(); }); };
        learn.onClick = [this] { if (proc.isLearning()) proc.cancelLearning(); else proc.startLearning(); refresh(); };
        album.onClick = [this] { proc.useAlbumCurve(); refresh(); };
        power.setTitle ("Power");
    }
    std::function<void()> onMove; int block = bAmp;
    bool light() const { return block == bDelay || block == bFlanger || block == bChorus; }
    Rectangle<int> body() const { return getLocalBounds().reduced (14).withTrimmedTop (34).withTrimmedBottom (28); }
    void show (int b)
    {
        block = b; const auto& f = info (b); controls.clear(); powerA.reset(); powerA = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, kParams[kOnParam[b]].id, power);
        for (size_t i = 0; i < f.ids.size(); ++i) addAndMakeVisible (controls.add (new Control (proc, f.ids[i], f.names[i], b == bSix, light())));
        left.setVisible (true); right.setVisible (true); ir.setVisible (b == bCab); for (auto* x : { &ref, &learn, &album }) x->setVisible (b == bMatch); resized(); refresh(); repaint();
    }
    void refresh()
    {
        if (block == bMatch) { learn.setEnabled (proc.hasReference()); learn.setAlpha (proc.hasReference() ? 1.0f : 0.45f); learn.setButtonText (proc.isLearning() ? "Cancel" : "2. Learn my playing"); repaint(); }
    }
    void resized() override
    {
        auto top = getLocalBounds().reduced (14, 10).removeFromTop (30); right.setBounds (top.removeFromRight (96)); top.removeFromRight (6); left.setBounds (top.removeFromRight (96)); top.removeFromRight (16); power.setBounds (top.removeFromRight (140));
        auto b = body().reduced (26, 14).withTrimmedTop (30); const int n = controls.size(); if (n == 0) return;
        if (block == bMatch) { controls[0]->setBounds (b.removeFromRight (120).withSizeKeepingCentre (112, 136)); auto r = b.removeFromBottom (34); ref.setBounds (r.removeFromLeft (176)); r.removeFromLeft (8); learn.setBounds (r.removeFromLeft (176)); r.removeFromLeft (8); album.setBounds (r.removeFromLeft (146)); return; }
        if (block == bCab) ir.setBounds (b.removeFromBottom (34).withSizeKeepingCentre (220, 32));
        const int cols = block == bPq ? 9 : n > 5 && block != bSix ? (n + 1) / 2 : n, rows = (n + cols - 1) / cols, w = jmin (cols > 7 ? 74 : 132, b.getWidth() / cols), h = jmin (block == bSix ? 240 : 136, b.getHeight() / rows), x0 = b.getX() + (b.getWidth() - w * cols) / 2, y0 = b.getY() + (b.getHeight() - h * rows) / 2;
        for (int i = 0; i < n; ++i) controls[i]->setBounds (x0 + (i % cols) * w, y0 + (i / cols) * h, w, h);
    }
    void paint (Graphics& g) override
    {
        auto all = getLocalBounds().toFloat(); g.setColour (Colour (0xff141518)); g.fillRoundedRectangle (all, 8); const auto& f = info (block); auto r = body().toFloat(); Colour c (f.colour);
        g.setColour (kText); g.setFont (FontOptions (19.0f, Font::bold)); g.drawText (f.title, 18, 10, 330, 30, Justification::centredLeft);
        if (f.kind == pedal)
        {
            g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (r.translated (0, 6), 14); g.setGradientFill (ColourGradient (c.brighter (0.25f), r.getX(), r.getY(), c.darker (0.4f), r.getRight(), r.getBottom(), false)); g.fillRoundedRectangle (r, 14);
            Random rn (9); g.setColour (Colours::white.withAlpha (0.10f)); for (int i = 0; i < 900; ++i) g.fillRect (r.getX() + 6 + rn.nextFloat() * (r.getWidth() - 12), r.getY() + 6 + rn.nextFloat() * (r.getHeight() - 12), 1.3f, 1.3f);
            g.setColour (Colours::white.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (1.5f), 13, 1.5f); for (float x : { r.getX() + 16, r.getRight() - 16 }) for (float y : { r.getY() + 16, r.getBottom() - 16 }) screw (g, x, y, 6);
        }
        else if (f.kind == rack)
        {
            g.setColour (Colours::black.withAlpha (0.5f)); g.fillRect (r.translated (0, 6)); g.setGradientFill (ColourGradient (c.brighter (0.35f), 0, r.getY(), c.darker (0.3f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 4); g.setColour (Colours::white.withAlpha (0.025f)); for (float y = r.getY(); y < r.getBottom(); y += 2) g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
            for (float x : { r.getX() + 13, r.getRight() - 13 }) for (float y : { r.getY() + 26, r.getBottom() - 26 }) { g.setColour (Colours::black); g.fillRoundedRectangle (x - 6, y - 9, 12, 18, 6); screw (g, x, y, 5); } g.setColour (Colours::white.withAlpha (0.18f)); g.drawRoundedRectangle (r, 4, 1.2f);
        }
        else { const auto& a = kAmpArt[jlimit (0, 4, (int) val (proc, ampModel))]; tolex (g, r, Colour (a.shell), 12); corners (g, r, 26); auto p = r.reduced (16, 30); g.setGradientFill (ColourGradient (Colour (0xff2a2c31), 0, p.getY(), Colour (0xff141518), 0, p.getBottom(), false)); g.fillRoundedRectangle (p, 4); g.setColour (look.accent); g.fillRect (p.getX(), p.getY(), p.getWidth(), 3.0f); }
        g.setColour (light() ? kInk : kText.withAlpha (0.85f)); g.setFont (FontOptions (15.0f, Font::bold | Font::italic)); g.drawText (f.kind == ampK ? kAmpArt[jlimit (0, 4, (int) val (proc, ampModel))].name : f.title, r.withHeight (f.kind == ampK || f.kind == cabK ? 30.0f : 40.0f), Justification::centred);
        if (block == bMatch) graph (g, r.reduced (30, 0).withTrimmedTop (40).withTrimmedRight (128).withTrimmedBottom (58));
        g.setColour (kDim); g.setFont (FontOptions (14.0f)); g.drawText (f.tip, 18, getHeight() - 34, getWidth() - 36, 24, Justification::centredLeft);
    }
    void graph (Graphics& g, Rectangle<float> r)
    {
        String s = proc.isLearning() ? "Play the same riff: " + String (roundToInt (proc.learnProgress() * 100)) + "% heard" : proc.matchName().isNotEmpty() ? "Matched to: " + proc.matchName() : proc.hasReference() ? "Loaded " + proc.refName + ". Now press Learn and play the same riff." : "Using the estimated album curve. Load a clip for a real match.";
        g.setColour (proc.isLearning() || proc.matchName().isNotEmpty() ? look.accent.brighter (0.3f) : kText); g.setFont (FontOptions (15.0f)); g.drawFittedText (s, r.removeFromTop (24).toNearestInt(), Justification::centredLeft, 1); r.removeFromBottom (16);
        g.setColour (Colour (0xff0a0b0c)); g.fillRoundedRectangle (r, 5); auto X = [&] (double f) { return r.getX() + 10 + (float) (std::log (f / 80) / std::log (128.0)) * (r.getWidth() - 20); }; auto Y = [&] (float d) { return r.getCentreY() - d / 16 * r.getHeight() * 0.5f; };
        g.setFont (FontOptions (12.0f)); for (int d = -12; d <= 12; d += 6) { g.setColour (Colours::white.withAlpha (d == 0 ? 0.3f : 0.1f)); g.fillRect (r.getX(), Y ((float) d), r.getWidth(), 1.0f); } for (auto [fz, t] : { std::pair<double, const char*> { 100, "100" }, { 300, "300" }, { 1000, "1k" }, { 3000, "3k" }, { 9000, "9k" } }) { g.setColour (Colours::white.withAlpha (0.12f)); g.fillRect (X (fz), r.getY(), 1.0f, r.getHeight()); g.setColour (kDim); g.drawText (t, Rectangle<float> (40, 14).withCentre ({ X (fz), r.getBottom() + 9 }), Justification::centred); }
        Path q; for (int i = 0; i < kBands; ++i) { const Point<float> pt (X (bandHz (i)), Y (proc.curve[(size_t) i] * val (proc, mqAmt))); i ? q.lineTo (pt) : q.startNewSubPath (pt); } auto line = q.createPathWithRoundedCorners (8); Path fill (line); fill.lineTo (X (bandHz (kBands - 1)), Y (0)); fill.lineTo (X (80), Y (0)); fill.closeSubPath(); g.setColour (look.accent.withAlpha (0.25f)); g.fillPath (fill); g.setColour (look.accent); g.strokePath (line, PathStrokeType (2.5f));
        if (proc.isLearning()) { g.setColour (look.accent.withAlpha (0.35f)); g.fillRect (r.withWidth (r.getWidth() * proc.learnProgress()).withTop (r.getBottom() - 6)); }
    }
    void shift (int d) { for (int i = 0; i < numB; ++i) if (proc.blockAt (i) == block) { proc.moveBlock (i, jlimit (0, numB - 1, i + d)); break; } if (onMove) onMove(); }
    void pick (const String& title, std::function<void (const File&)> fn) { chooser = std::make_unique<FileChooser> (title, File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg"); SafePointer<Unit> self (this); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [self, fn] (const FileChooser& c) { if (self != nullptr && c.getResult() != File()) fn (c.getResult()); }); }
    void warn() { AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Could not use that file", "It could not be read, or it is too short or silent."); }
    SteelProcessor& proc; Look& look; OwnedArray<Control> controls; ToggleButton power; std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> powerA;
    TextButton left { "< Earlier" }, right { "Later >" }, ir { "Load cabinet IR..." }, ref { "1. Load record clip..." }, learn { "2. Learn my playing" }, album { "Use album curve" }; std::unique_ptr<FileChooser> chooser;
};

struct SteelEditor : AudioProcessorEditor, private Timer
{
    SteelEditor (SteelProcessor& s) : AudioProcessorEditor (s), proc (s), chain (s, look), stage (s, look), unit (s, look)
    {
        setLookAndFeel (&look); look.setAccent (kAccent[proc.album()]); setWantsKeyboardFocus (false);
        for (int i = 0; i < (int) presets().size(); ++i) albums.addItem (String (presets()[(size_t) i].name) + "  (" + presets()[(size_t) i].year + ")", i + 1); albums.setTitle ("Album"); albums.setSelectedId (proc.album() + 1, dontSendNotification);
        albums.onChange = [this] { const int n = albums.getSelectedId() - 1; if (n >= 0 && n != proc.album()) proc.applyPreset (n); changed(); };
        prev.onClick = [this] { step (-1); }; next.onClick = [this] { step (1); }; reset.onClick = [this] { proc.applyPreset (proc.album()); changed(); };
        for (Component* c : std::initializer_list<Component*> { &albums, &prev, &next, &reset, &chain, &stage, &unit }) addAndMakeVisible (c);
        chain.onSelect = [this] (int b) { unit.show (b); }; stage.onSelect = [this] (int b) { chain.choose (b); }; unit.onMove = [this] { chain.repaint(); };
        unit.show (bAmp); setSize (1180, 740); startTimerHz (24);
    }
    ~SteelEditor() override { setLookAndFeel (nullptr); }
    void step (int d) { const int n = (int) presets().size(); albums.setSelectedId ((proc.album() + d + n) % n + 1); }
    void changed() { look.setAccent (kAccent[proc.album()]); shown = proc.album(); repaint(); unit.refresh(); }
    void resized() override { prev.setBounds (330, 17, 34, 34); albums.setBounds (370, 17, 350, 34); next.setBounds (726, 17, 34, 34); reset.setBounds (774, 17, 104, 34); chain.setBounds (14, 108, 1152, 126); stage.setBounds (14, 246, 440, 480); unit.setBounds (466, 246, 700, 480); }
    void timerCallback() override
    {
        if (shown != proc.album()) { albums.setSelectedId (proc.album() + 1, dontSendNotification); changed(); }
        double h = 0; for (int i = 0; i < numP; ++i) h = h * 1.000123 + val (proc, i) * (i + 1); for (int i = 0; i < numB; ++i) h += proc.blockAt (i) * (i + 3.7) * 1000; for (auto c : proc.curve) h = h * 1.01 + c;
        if (h != last) { last = h; chain.repaint(); stage.repaint(); if (unit.block == bMatch || unit.block == bAmp) unit.repaint(); }
        if (unit.block == bMatch && (proc.isLearning() || was)) unit.refresh(); was = proc.isLearning(); repaint (896, 12, 272, 48);
    }
    void paint (Graphics& g) override
    {
        const Colour a = look.accent; g.fillAll (Colour (0xff0b0b0d)); g.setGradientFill (ColourGradient (a.withAlpha (0.38f), 120, 0, a.withAlpha (0.0f), 620, 120, true)); g.fillRect (0, 0, getWidth(), 110);
        g.setColour (Colours::black.withAlpha (0.35f)); for (int i = -60; i < getWidth(); i += 7) g.drawLine ((float) i, 100, i + 60.0f, 0, 1.0f);
        const Font f (FontOptions (33.0f, Font::bold | Font::italic)); g.setFont (f); g.setColour (Colours::black); g.drawText ("SOUTHERN STEEL", 18, 15, 300, 40, Justification::centredLeft); g.setGradientFill (ColourGradient (Colours::white, 0, 16, Colour (0xff8d9096), 0, 50, false)); g.drawText ("SOUTHERN STEEL", 16, 13, 300, 40, Justification::centredLeft);
        const auto& p = presets()[(size_t) proc.album()]; g.setColour (a.brighter (0.35f)); g.setFont (FontOptions (15.0f, Font::bold)); g.drawText (p.evidence, 18, 72, 300, 26, Justification::centredLeft); g.setColour (kText); g.setFont (FontOptions (15.0f)); g.drawFittedText (p.note, 330, 66, 836, 38, Justification::centredLeft, 2);
        meter (g, "IN", 20, proc.inPeak); meter (g, "OUT", 40, proc.outPeak);
    }
    void meter (Graphics& g, const char* t, int y, float v)
    {
        const float dB = Decibels::gainToDecibels (v, -60.0f); g.setColour (kText); g.setFont (FontOptions (13.0f, Font::bold)); g.drawText (t, 896, y - 3, 34, 16, Justification::centredLeft);
        for (int i = 0; i < 30; ++i) { const float at = -60 + i * 2.0f; const Colour c = at >= -4 ? Colour (0xffff4433) : at >= -14 ? Colour (0xfff2c230) : look.accent; g.setColour (dB > at ? c : Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (932 + i * 7.8f, (float) y, 6, 10, 1.5f); }
        if (t[0] == 'I') { g.setColour (kText); g.fillRect (932 + 26 * 7.8f - 1.5f, y - 3.0f, 2.0f, 16.0f); }     // aim for -8 dB peaks
    }
    SteelProcessor& proc; Look look; TooltipWindow tips { this, 600 }; ComboBox albums; TextButton prev { "<" }, next { ">" }, reset { "Reset tone" }; Chain chain; Stage stage; Unit unit; int shown = -1; double last = -1; bool was = false;
};
}
AudioProcessorEditor* SteelProcessor::createEditor() { return new SteelEditor (*this); }

// Used by SteelCheck to photograph the interface.
void selectUnitForTest (AudioProcessorEditor& e, int block) { dynamic_cast<SteelEditor&> (e).chain.choose (block); }
AudioProcessorEditor& dragUnitForTest (AudioProcessorEditor& e, int from, int to)
{
    auto& c = dynamic_cast<SteelEditor&> (e).chain; auto src = Desktop::getInstance().getMainMouseSource(); const auto now = Time::getCurrentTime(); const Point<float> a ((from + 0.5f) * c.w(), 60), b ((to + 0.5f) * c.w(), 60);
    auto ev = [&] (Point<float> p) { return MouseEvent (src, p, ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &c, &c, now, a, now, 1, true); };
    c.mouseDown (ev (a)); c.mouseDrag (ev (b)); c.mouseUp (ev (b)); return e;
}
