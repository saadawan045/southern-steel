#include "Plugin.h"
#include <map>
using namespace juce;

namespace
{
const Colour kBlack (0xff151413), kPaper (0xffe9e2cf), kMarker (0xffb3231c), kSteel (0xffb4b2ac), kTape (0xffe3dcc6);

Font face (std::initializer_list<const char*> names, float h, int style = Font::plain)
{
    // Ask for each face by name and see what comes back. Listing every installed font can take seconds.
    static std::map<String, bool> known;
    for (auto* n : names)
    {
        auto it = known.find (n); if (it == known.end()) { const auto t = Font (FontOptions (n, h, Font::plain)).getTypefacePtr(); it = known.emplace (n, t != nullptr && t->getName().equalsIgnoreCase (n)).first; }
        if (it->second) return Font (FontOptions (n, h, style));
    }
    return Font (FontOptions (h, style));
}
Font silk (float h)   { return face ({ "Franklin Gothic Medium", "Arial Narrow", "Arial" }, h); }           // printed panel lettering
Font hand (float h)   { return face ({ "Ink Free", "Segoe Print", "Comic Sans MS" }, h, Font::bold); }       // marker pen
Font typed (float h)  { return face ({ "Courier New", "Consolas" }, h, Font::bold); }                        // typewriter

// Grain is what stops flat colour looking computer-made, so nearly every surface gets some.
// Owned by open editors and never by a static: freeing graphics objects while a host unloads the DLL can deadlock.
struct Grain
{
    Image soft { SoftwareImageType().create (Image::ARGB, 256, 256, true) }, im;      // one for building textures, one for the screen
    Grain() { paint(); im = NativeImageType().convert (soft); }
    void paint() { Image::BitmapData d (soft, Image::BitmapData::writeOnly); Random r (21); for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x) { const float v = r.nextFloat(); d.setPixelColour (x, y, (v > 0.5f ? Colours::white : Colours::black).withAlpha (std::abs (v - 0.5f) * 0.22f)); } }
};
Image grain() { return SharedResourcePointer<Grain>()->im; }
void rub (Graphics& g, const Path& p, float amount = 1) { g.saveState(); g.reduceClipRegion (p); g.setTiledImageFill (grain(), 0, 0, amount); g.fillAll(); g.restoreState(); }
Path boxPath (Rectangle<float> r, float c = 0) { Path p; if (c > 0) p.addRoundedRectangle (r, c); else p.addRectangle (r); return p; }
void shadow (Graphics& g, const Path& p, float drop) { for (int i = 3; i > 0; --i) { g.setColour (Colours::black.withAlpha (0.16f)); g.fillPath (p, AffineTransform::translation (drop * i / 3, drop * 1.2f * i / 3)); } }

// Painted metal: flat colour, a lit top edge, a dark bottom edge, chips where it gets kicked.
void metal (Graphics& g, Rectangle<float> r, Colour c, float corner, int seed, float wear = 1, float drop = 6)
{
    auto p = boxPath (r, corner); shadow (g, p, drop); g.setColour (c); g.fillPath (p); rub (g, p, 0.8f);
    g.setColour (Colours::white.withAlpha (0.28f)); g.drawLine (r.getX() + corner, r.getY() + 1, r.getRight() - corner, r.getY() + 1, 1.6f); g.drawLine (r.getX() + 1, r.getY() + corner, r.getX() + 1, r.getBottom() - corner, 1.0f);
    g.setColour (Colours::black.withAlpha (0.4f)); g.drawLine (r.getX() + corner, r.getBottom() - 1, r.getRight() - corner, r.getBottom() - 1, 2.4f); g.drawLine (r.getRight() - 1, r.getY() + corner, r.getRight() - 1, r.getBottom() - corner, 1.8f);
    Random rn (seed); g.saveState(); g.reduceClipRegion (p); const int chips = (int) (wear * (r.getWidth() + r.getHeight()) / 26);
    for (int i = 0; i < chips; ++i)
    {
        const bool side = rn.nextBool(); const float s = 1.2f + rn.nextFloat() * 3.6f; const float x = side ? (rn.nextBool() ? r.getX() : r.getRight() - s * 0.7f) : r.getX() + rn.nextFloat() * r.getWidth(), y = side ? r.getY() + rn.nextFloat() * r.getHeight() : (rn.nextFloat() < 0.35f ? r.getY() : r.getBottom() - s * 0.7f);
        Path q; q.startNewSubPath (x, y); for (int k = 0; k < 4; ++k) q.lineTo (x + (rn.nextFloat() - 0.2f) * s * 1.8f, y + (rn.nextFloat() - 0.4f) * s * 1.3f); q.closeSubPath(); g.setColour (Colour (0xffa9a69e).withAlpha (0.8f)); g.fillPath (q);
    }
    for (int i = 0; i < (int) (wear * 5); ++i) { const float x = r.getX() + rn.nextFloat() * r.getWidth(), y = r.getY() + rn.nextFloat() * r.getHeight(), a = rn.nextFloat() * 3, l = 8 + rn.nextFloat() * 26; g.setColour (Colours::white.withAlpha (0.13f)); g.drawLine (x, y, x + std::cos (a) * l, y + std::sin (a) * l, 0.7f); }
    g.restoreState();
}
void brushed (Graphics& g, Rectangle<float> r, Colour c, int seed) { g.setColour (c); g.fillRect (r); Random rn (seed); for (float y = r.getY(); y < r.getBottom(); y += 1) { g.setColour ((rn.nextBool() ? Colours::white : Colours::black).withAlpha (rn.nextFloat() * 0.09f)); g.fillRect (r.getX(), y, r.getWidth(), 1.0f); } g.setColour (Colours::black.withAlpha (0.55f)); g.drawRect (r, 1.0f); }
void screw (Graphics& g, float x, float y, float r, float turn = 0.5f) { g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (x - r, y - r + 1, 2 * r, 2 * r); g.setColour (Colour (0xff97948d)); g.fillEllipse (x - r, y - r, 2 * r, 2 * r); g.setColour (Colour (0xff2b2a28)); for (int k = 0; k < 2; ++k) { const float a = turn + k * MathConstants<float>::halfPi; g.drawLine (x - std::cos (a) * r * 0.65f, y - std::sin (a) * r * 0.65f, x + std::cos (a) * r * 0.65f, y + std::sin (a) * r * 0.65f, jmax (0.8f, r * 0.26f)); } }
void tolex (Graphics& g, Rectangle<float> r, Colour c, float corner, float drop = 9)
{
    auto p = boxPath (r, corner); shadow (g, p, drop); g.setColour (c); g.fillPath (p); g.saveState(); g.reduceClipRegion (p); Random rn (5);
    for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 15); ++i) { const float x = r.getX() + rn.nextFloat() * r.getWidth(), y = r.getY() + rn.nextFloat() * r.getHeight(), l = 1.5f + rn.nextFloat() * 3; g.setColour ((i % 3 ? Colours::black : Colours::white).withAlpha (i % 3 ? 0.22f : 0.08f)); g.drawLine (x, y, x + l, y + (rn.nextFloat() - 0.5f) * 3, 0.9f); }
    g.setColour (Colours::white.withAlpha (0.12f)); g.fillRect (r.withHeight (2)); g.setColour (Colours::black.withAlpha (0.4f)); g.fillRect (r.withTop (r.getBottom() - 3)); g.restoreState();
}
void corner (Graphics& g, float x, float y, float s, bool right, bool low) { Path p; p.addRoundedRectangle (0, 0, s, s, s * 0.35f, s * 0.35f, true, false, false, true); auto t = AffineTransform::scale (right ? -1.0f : 1.0f, low ? -1.0f : 1.0f).translated (x, y); g.setColour (Colour (0xff232220)); g.fillPath (p, t); g.setColour (Colours::white.withAlpha (0.2f)); g.strokePath (p, PathStrokeType (0.8f), t); screw (g, x + (right ? -s : s) * 0.5f, y + (low ? -s : s) * 0.5f, s * 0.14f, x); }
void corners (Graphics& g, Rectangle<float> r, float s) { corner (g, r.getX() - 1, r.getY() - 1, s, false, false); corner (g, r.getRight() + 1, r.getY() - 1, s, true, false); corner (g, r.getX() - 1, r.getBottom() + 1, s, false, true); corner (g, r.getRight() + 1, r.getBottom() + 1, s, true, true); }
void cloth (Graphics& g, Rectangle<float> r, Colour c) { g.setColour (c); g.fillRect (r); g.saveState(); g.reduceClipRegion (r.toNearestInt()); for (float y = r.getY(); y < r.getBottom(); y += 3) for (float x = r.getX() + ((int) (y / 3) % 2 ? 0.0f : 2.0f); x < r.getRight(); x += 4) { g.setColour (c.brighter (0.38f)); g.fillRect (x, y, 2.0f, 1.0f); } rub (g, boxPath (r), 1.0f); g.setColour (Colours::black.withAlpha (0.5f)); g.fillRect (r.withHeight (4)); g.fillRect (r.withWidth (3)); g.restoreState(); }
void tape (Graphics& g, Rectangle<float> r, Colour c, int seed) { Random rn (seed); Path p; p.startNewSubPath (r.getX(), r.getY()); p.lineTo (r.getRight(), r.getY()); for (float y = r.getY(); y < r.getBottom(); y += 3) p.lineTo (r.getRight() + (rn.nextFloat() - 0.5f) * 3, y); p.lineTo (r.getRight(), r.getBottom()); p.lineTo (r.getX(), r.getBottom()); for (float y = r.getBottom(); y > r.getY(); y -= 3) p.lineTo (r.getX() + (rn.nextFloat() - 0.5f) * 3, y); p.closeSubPath(); g.setColour (Colours::black.withAlpha (0.25f)); g.fillPath (p, AffineTransform::translation (1, 1.6f)); g.setColour (c); g.fillPath (p); rub (g, p, 0.6f); }
void lamp (Graphics& g, Point<float> c, float r, bool on) { g.setColour (Colour (0xff2a2826)); g.fillEllipse (Rectangle<float> (2 * r + 3, 2 * r + 3).withCentre (c)); g.setColour (on ? Colour (0xffe8321f) : Colour (0xff4a1613)); g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c)); g.setColour (Colours::white.withAlpha (on ? 0.75f : 0.22f)); g.fillEllipse (c.x - r * 0.5f, c.y - r * 0.6f, r * 0.7f, r * 0.55f); }
void stomp (Graphics& g, Point<float> c, float r) { g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (Rectangle<float> (2.5f * r, 2.5f * r).withCentre (c.translated (1, 2))); Path hex; hex.addPolygon (c, 6, r * 1.22f, 0.3f); g.setColour (Colour (0xff8b8881)); g.fillPath (hex); g.setColour (Colour (0xff45433f)); g.strokePath (hex, PathStrokeType (0.8f)); g.setColour (Colour (0xffc9c6be)); g.fillEllipse (Rectangle<float> (1.7f * r, 1.7f * r).withCentre (c)); g.setColour (Colours::white.withAlpha (0.6f)); g.fillEllipse (c.x - r * 0.5f, c.y - r * 0.6f, r * 0.7f, r * 0.4f); g.setColour (Colour (0xff5d5a55)); g.drawEllipse (Rectangle<float> (1.7f * r, 1.7f * r).withCentre (c), 0.8f); }

enum Cap { skirted, chicken, ribbed, pointer };
void knob (Graphics& g, Point<float> c, float r, float a, int cap, Colour tint)
{
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c.translated (r * 0.12f, r * 0.2f)));
    if (cap == chicken)
    {
        g.setColour (Colour (0xff1c1815)); g.fillEllipse (Rectangle<float> (1.5f * r, 1.5f * r).withCentre (c)); Path p; p.startNewSubPath (0, -r * 1.05f); p.lineTo (r * 0.34f, -r * 0.1f); p.lineTo (r * 0.42f, r * 0.75f); p.quadraticTo (0, r * 0.98f, -r * 0.42f, r * 0.75f); p.lineTo (-r * 0.34f, -r * 0.1f); p.closeSubPath();
        const auto t = AffineTransform::rotation (a).translated (c.x, c.y); g.setColour (Colour (0xffddcfae)); g.fillPath (p, t); g.setColour (Colour (0xff6b5f45)); g.strokePath (p, PathStrokeType (1.0f), t); g.setColour (Colour (0xff2a2119)); g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.2f, a), c.getPointOnCircumference (r * 0.95f, a)), 1.8f); return;
    }
    const Colour body (cap == pointer ? 0xff3a3a3b : 0xff1b1a19); g.setColour (body); g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c));
    if (cap == ribbed) { for (int i = 0; i < 30; ++i) { const float t = a + i * MathConstants<float>::twoPi / 30; g.setColour (std::sin (t - 0.8f) > 0 ? Colour (0xff0c0b0b) : Colour (0xff4a4846)); g.drawLine ({ c.getPointOnCircumference (r * 0.8f, t), c.getPointOnCircumference (r * 0.99f, t) }, r * 0.08f); } }
    g.setColour (Colours::white.withAlpha (0.25f)); Path lit; lit.addCentredArc (c.x, c.y, r - 1, r - 1, 0, -2.0f, 0.4f, true); g.strokePath (lit, PathStrokeType (1.2f));
    const float in = cap == skirted ? 0.62f : 0.74f; g.setColour (cap == skirted ? Colour (0xffaeaba3) : tint); g.fillEllipse (Rectangle<float> (2 * r * in, 2 * r * in).withCentre (c));
    if (cap == skirted) for (int i = 1; i < 6; ++i) { g.setColour (Colours::black.withAlpha (i % 2 ? 0.10f : 0.05f)); g.drawEllipse (Rectangle<float> (2 * r * in * i / 6, 2 * r * in * i / 6).withCentre (c), 1.0f); }
    g.setColour (Colours::black.withAlpha (0.55f)); g.drawEllipse (Rectangle<float> (2 * r * in, 2 * r * in).withCentre (c), 1.0f);
    g.setColour (Colour (0xfff2eee2)); if (cap == skirted) g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.66f, a), c.getPointOnCircumference (r * 0.98f, a)), jmax (1.4f, r * 0.10f)); else g.drawLine (Line<float> (c.getPointOnCircumference (r * 0.15f, a), c.getPointOnCircumference (r * 0.95f, a)), jmax (1.4f, r * 0.11f));
}

struct AmpArt { const char* name; uint32 shell, cloth, plate, ink; int cap; };
const AmpArt kAmpArt[5] = { { "Combo Eighty", 0xff3a3a3b, 0xff57534b, 0xffc3c0b8, 0xff1a1918, ribbed }, { "One Hundred", 0xff1f1e1d, 0xff2c2b2a, 0xff1d1c1b, 0xffe7e1d2, skirted }, { "Century 200", 0xff232221, 0xff201f1f, 0xffaaa8a2, 0xff161514, skirted }, { "Model 300", 0xff1b1b1d, 0xff26262a, 0xff6f1a17, 0xfff0e8d8, ribbed }, { "Tube 120", 0xff4a1c18, 0xff8c7753, 0xffc9ad6d, 0xff22180d, chicken } };

enum Kind { pedal, rack, ampK, cabK };
struct Paint { const char* name; const char* title; Kind kind; uint32 body, ink; int cap; uint32 tint; std::vector<int> ids; std::vector<const char*> names; const char* tip; };
const Paint& info (int b)
{
    static const Paint t[numB] = {
        { "pitch", "PITCH PEDAL", pedal, 0xffa3201b, 0xfff4ecda, ribbed, 0xff1b1a19, { whPitch, whMix }, { "SHIFT", "MIX" }, "Automate Shift in REAPER for dive-bombs and octave squeals." },
        { "wah", "WAH", pedal, 0xff2b2a28, 0xffe9e2cf, ribbed, 0xff1b1a19, { waPos, waRes }, { "TREADLE", "Q" }, "Automate Treadle, or map it to a MIDI expression pedal in REAPER." },
        { "drive", "OVERDRIVE", pedal, 0xff4f7d3d, 0xff15190f, ribbed, 0xff24221f, { drDrive, drTone, drLevel }, { "DRIVE", "TONE", "LEVEL" }, "Low drive with high level in front of the amp tightens palm mutes." },
        { "eq", "PARAMETRIC EQ", rack, 0xff1c1c1c, 0xffece6d6, pointer, 0xff8f2a22, { pqLoF, pqLoG, pqLoQ, pqMidF, pqMidG, pqMidQ, pqHiF, pqHiG, pqHiQ }, { "FREQ", "LEVEL", "WIDTH", "FREQ", "LEVEL", "WIDTH", "FREQ", "LEVEL", "WIDTH" }, "Before the amp it changes how it distorts. After the amp it shapes the tone." },
        { "6 band", "SIX BAND EQ", pedal, 0xff2f5a94, 0xfff1ecdd, ribbed, 0, { m100, m200, m400, m800, m1k6, m3k2, mxrLvl }, { "100", "200", "400", "800", "1.6K", "3.2K", "VOL" }, "Boosting into the amp adds gain at that frequency." },
        { "amp", "", ampK, 0, 0, skirted, 0, { gain, bass, mid, treble, pres, squeal, ampModel, hotAmp, wetAmp, flMix, flRate }, { "GAIN", "BASS", "MIDDLE", "TREBLE", "PRESENCE", "SQUEAL", "HEAD", "HOT AMP", "FLANGED", "DEPTH", "SPEED" }, "Squeal lifts pinch harmonics and leaves ordinary notes alone. Hot Amp and Flanged blend in a second and third amp, as on Far Beyond Driven." },
        { "gate", "NOISE GATE", rack, 0xff34424d, 0xffeae6da, pointer, 0xff2a2a2a, { inTrim, gateThr, gateRel, humMode, inChan }, { "INPUT", "THRESHOLD", "RELEASE", "HUM FILTER", "CHANNEL" }, "Stop playing for a moment and the hum filter finds steady noise and notches it out. Hum + Squeal also catches a lone, loud, steady whistle." },
        { "flanger", "FLANGER", pedal, 0xff8d8b85, 0xff171615, skirted, 0, { fpRate, fpDepth, fpFb, fpMix }, { "SPEED", "WIDTH", "REGEN", "MIX" }, "After the amp it sweeps the distortion. Before the amp it is subtler." },
        { "cab", "", cabK, 0xff1f1e1d, 0xff161514, skirted, 0, { micPos, room, lowCut, highCut, outLvl, cabModel, cabMode, mic }, { "OFF CENTRE", "ROOM", "LOW CUT", "HIGH CUT", "OUTPUT", "CABINET", "SOURCE", "MIC" }, "You can also drag the microphone across the speaker in the picture." },
        { "match", "RECORD MATCH", rack, 0xff9c9a93, 0xff161514, skirted, 0, { mqAmt }, { "AMOUNT" }, "Load a song from the album and the tone is fitted to its guitars at once. Refine fits it to your own guitar: press it and play the same riff." },
        { "chorus", "CHORUS", pedal, 0xff9fb0b3, 0xff18201f, ribbed, 0xff24221f, { chRate, chMix }, { "RATE", "MIX" }, "Spreads one take across the speakers." },
        { "delay", "ECHO", pedal, 0xffcf9b2c, 0xff1d1608, ribbed, 0xff24221f, { dlTime, dlFb, dlMix }, { "TIME", "REPEATS", "MIX" }, "Best after the cabinet." },
        { "reverb", "DIGITAL REVERB", rack, 0xffbdb49b, 0xff211d15, pointer, 0xff4b4b4b, { rvSize, rvMix }, { "SIZE", "MIX" }, "Best near the end of the chain." },
        { "doubler", "DOUBLE TRACK", rack, 0xff262523, 0xffece6d6, pointer, 0xffb98d2c, { dblMs, outLvl }, { "DELAY", "OUTPUT" }, "Switch this off if you record two takes and pan them yourself." } };
    return t[b];
}

float val (SteelProcessor& p, int i) { return p.state.getRawParameterValue (kParams[i].id)->load(); }
float norm (SteelProcessor& p, int i) { return p.state.getParameter (kParams[i].id)->getValue(); }
void setVal (SteelProcessor& p, int i, float v) { auto* q = p.state.getParameter (kParams[i].id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
const AmpArt& ampArt (SteelProcessor& p) { return kAmpArt[jlimit (0, 4, (int) val (p, ampModel))]; }

struct Look : LookAndFeel_V4
{
    Look()
    {
        setColour (PopupMenu::backgroundColourId, kPaper); setColour (PopupMenu::textColourId, kBlack); setColour (PopupMenu::highlightedBackgroundColourId, kBlack); setColour (PopupMenu::highlightedTextColourId, kPaper);
        setColour (TooltipWindow::backgroundColourId, kPaper); setColour (TooltipWindow::textColourId, kBlack); setColour (TooltipWindow::outlineColourId, kBlack);
        setColour (Label::outlineColourId, Colours::transparentBlack); setColour (Label::backgroundWhenEditingColourId, kPaper); setColour (Label::textWhenEditingColourId, kBlack); setColour (TextEditor::highlightColourId, kMarker.withAlpha (0.4f));
    }
    Font getPopupMenuFont() override { return silk (17); }
    Font getLabelFont (Label&) override { return silk (15); }
    void drawPopupMenuBackground (Graphics& g, int w, int h) override { g.fillAll (kPaper); g.setColour (kBlack); g.drawRect (0, 0, w, h, 2); }
    void drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& b) override      // a printed window with a sliding legend
    {
        const Rectangle<float> r (0, 0, (float) w, (float) h); g.setColour (Colour (0xff100f0e)); g.fillRect (r); auto in = r.reduced (3); g.setColour (kPaper); g.fillRect (in); g.setColour (Colours::black.withAlpha (0.3f)); g.fillRect (in.withHeight (3));
        Path a; a.addTriangle (w - 15.0f, h * 0.44f, w - 7.0f, h * 0.44f, w - 11.0f, h * 0.62f); g.setColour (kBlack); g.fillPath (a); if (b.hasKeyboardFocus (true)) { g.setColour (kMarker); g.drawRect (r, 2); }
    }
    void positionComboBoxText (ComboBox& b, Label& l) override { l.setBounds (4, 1, b.getWidth() - 20, b.getHeight() - 1); l.setFont (silk (14.5f)); l.setColour (Label::textColourId, kBlack); l.setMinimumHorizontalScale (0.75f); }
    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) override   // embossed label-maker strip
    {
        auto r = b.getLocalBounds().toFloat().reduced (1, 2); if (down) r = r.translated (1, 1); else { g.setColour (Colours::black.withAlpha (0.3f)); g.fillRect (r.translated (1.5f, 2)); }
        g.setColour (Colour (over ? 0xff3b1210 : 0xff1a1918)); g.fillRect (r); g.setColour (Colours::white.withAlpha (0.18f)); g.fillRect (r.withHeight (1.5f)); if (b.hasKeyboardFocus (true)) { g.setColour (kPaper); g.drawRect (r, 1.5f); }
    }
    void drawButtonText (Graphics& g, TextButton& b, bool, bool down) override { g.setFont (typed (15.0f)); auto r = b.getLocalBounds().translated (down ? 1 : 0, down ? 1 : 0); const auto t = b.getButtonText().toUpperCase(); g.setColour (Colours::white.withAlpha (b.isEnabled() ? 0.94f : 0.4f)); g.drawFittedText (t, r, Justification::centred, 1); }
    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) override
    {
        const auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre().translated (0, 2); const float r = jmin (w, h) * 0.5f - 13; const Colour ink ((uint32) (int64) s.getProperties()["ink"]);
        g.setColour (ink); g.setFont (silk (11.5f)); for (int i = 0; i <= 10; ++i) { const float t = a0 + i * 0.1f * (a1 - a0); const auto q = c.getPointOnCircumference (r + 8.5f, t); if (i % 5 == 0) g.drawText (String (i), Rectangle<float> (18, 12).withCentre (q), Justification::centred); else g.drawLine (Line<float> (c.getPointOnCircumference (r + 4, t), c.getPointOnCircumference (r + 8, t)), 1.1f); }
        knob (g, c, r, a0 + pos * (a1 - a0), (int) s.getProperties()["cap"], Colour ((uint32) (int64) s.getProperties()["tint"])); if (s.hasKeyboardFocus (true)) { g.setColour (kMarker); g.drawEllipse (Rectangle<float> (2 * r + 5, 2 * r + 5).withCentre (c), 1.5f); }
    }
    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s) override
    {
        const float cx = x + w * 0.5f; const Colour ink ((uint32) (int64) s.getProperties()["ink"]); for (int i = 0; i <= 12; ++i) { const float l = i % 6 == 0 ? 15.0f : i % 2 ? 7.0f : 10.0f; g.setColour (ink.withAlpha (0.85f)); g.fillRect (cx - l, y + h * i / 12.0f - 0.5f, 2 * l, 1.1f); }
        g.setColour (Colour (0xff0d0c0b)); g.fillRect (cx - 3, (float) y - 4, 6.0f, h + 8.0f); const Rectangle<float> t (cx - 10, pos - 13, 20, 26); g.setColour (Colours::black.withAlpha (0.4f)); g.fillRect (t.translated (2, 3)); g.setColour (Colour (0xff242220)); g.fillRect (t); for (int i = 0; i < 7; ++i) { g.setColour (Colours::white.withAlpha (0.16f)); g.fillRect (t.getX() + 1, t.getY() + 3 + i * 3.4f, 18.0f, 1.0f); } g.setColour (Colour (0xfff2eee2)); g.fillRect (t.getX(), pos - 1.2f, 20.0f, 2.4f); if (s.hasKeyboardFocus (true)) { g.setColour (kMarker); g.drawRect (t.expanded (2), 1.5f); }
    }
    void drawToggleButton (Graphics& g, ToggleButton& b, bool, bool down) override                    // footswitch with its lamp
    {
        const float h = (float) b.getHeight(); const Colour ink ((uint32) (int64) b.getProperties()["ink"]); stomp (g, { b.getWidth() * 0.5f, h * 0.5f + (down ? 1.0f : 0.0f) }, h * 0.33f); lamp (g, { b.getWidth() * 0.5f - h * 0.95f, h * 0.5f }, 5, b.getToggleState());
        g.setColour (ink); g.setFont (silk (14)); g.drawText (b.getToggleState() ? "ON" : "OFF", (int) (b.getWidth() * 0.5f + h * 0.6f), 0, 40, (int) h, Justification::centredLeft); if (b.hasKeyboardFocus (true)) { g.setColour (kMarker); g.drawRect (b.getLocalBounds(), 1); }
    }
};

struct Control : Component
{
    Control (SteelProcessor& p, int i, const String& label, bool vertical, Colour inkC, int cap, uint32 tint) : name (label), ink (inkC)
    {
        const auto& k = kParams[i];
        if (k.choices) { box.addItemList (StringArray::fromTokens (k.choices, "|", ""), 1); addAndMakeVisible (box); box.setTitle (k.name); boxA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, k.id, box); return; }
        slider.setSliderStyle (vertical ? Slider::LinearVertical : Slider::RotaryHorizontalVerticalDrag); slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 17); slider.setTitle (k.name);
        slider.getProperties().set ("ink", (int64) ink.getARGB()); slider.getProperties().set ("cap", cap); slider.getProperties().set ("tint", (int64) tint);
        slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack); slider.setColour (Slider::textBoxTextColourId, ink);
        addAndMakeVisible (slider); sliderA = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.state, k.id, slider);
        slider.setTextValueSuffix (vertical || String (k.unit).isEmpty() ? String() : " " + String (k.unit)); slider.setDoubleClickReturnValue (true, k.def);
    }
    void paint (Graphics& g) override { g.setColour (ink); g.setFont (silk (14.5f)); g.drawFittedText (name, getLocalBounds().removeFromTop (17), Justification::centred, 1); }
    void resized() override { auto b = getLocalBounds().withTrimmedTop (17); if (boxA) box.setBounds (b.withSizeKeepingCentre (b.getWidth() - 4, 28).translated (0, -8)); else slider.setBounds (b); }
    String name; Colour ink; Slider slider; ComboBox box;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> sliderA; std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> boxA;
};

//============================================================================== the board on the floor
struct Chain : Component, SettableTooltipClient
{
    Chain (SteelProcessor& p) : proc (p) { setTitle ("Pedalboard"); setTooltip ("Drag a unit to move it. The footswitches along the top turn units on and off."); }
    static constexpr float side = 66;            // room for the guitar on the left and the speakers on the right
    float w() const { return (getWidth() - 2 * side) / (float) numB; }
    float left (int i) const { return side + i * w(); }
    int slotAt (float x) const { return jlimit (0, numB - 1, (int) ((x - side) / w())); }
    std::function<void (int)> onSelect; int selected = bAmp; static constexpr float rail = 42;

    void unit (Graphics& g, int b, Rectangle<float> cell)
    {
        const auto& f = info (b); const auto c = cell.getCentre(); g.saveState(); g.addTransform (AffineTransform::rotation ((float) ((b * 37) % 7 - 3) * 0.008f, c.x, c.y));
        if (f.kind == pedal)
        {
            const bool treadle = b == bWah || b == bPitch; auto r = cell.withSizeKeepingCentre (treadle ? 46.0f : b == bSix || b == bFlanger ? 64.0f : b == bChorus ? 68.0f : 50.0f, treadle ? 98.0f : b == bChorus ? 74.0f : 84.0f); metal (g, r, Colour (f.body), treadle ? 7.0f : 3.0f, b + 3, 0.8f, 5);
            if (treadle) { auto t = r.reduced (5, 9); g.setColour (Colour (0xff111010)); g.fillRoundedRectangle (t, 4); for (float y = t.getY() + 6; y < t.getBottom() - 4; y += 5) { g.setColour (Colour (0xff3a3836)); g.fillRect (t.getX() + 3, y, t.getWidth() - 6, 2.2f); } }
            else
            {
                if (b == bSix) for (int i = 0; i < 7; ++i) { const float x = r.getX() + 9 + i * 7.7f, y = r.getY() + 10; g.setColour (kBlack); g.fillRect (x - 0.8f, y, 1.8f, 32.0f); g.setColour (Colour (0xfff2eee2)); g.fillRect (x - 2.6f, y + 30 - norm (proc, m100 + i) * 28, 5.4f, 3.4f); }
                else { const int n = (int) f.ids.size(); const float s = n > 3 ? 6.0f : 7.5f, gap = r.getWidth() / (n > 3 ? 4.0f : (float) n); for (int i = 0; i < n; ++i) knob (g, { r.getX() + gap * (i + 0.5f), r.getY() + 17 + (n == 3 && i == 1 ? 6.0f : 0.0f) }, s, (norm (proc, f.ids[(size_t) i]) - 0.5f) * 4.7f, f.cap, Colour (f.tint)); }
                g.setColour (Colour (f.ink)); g.setFont (silk (11)); g.drawFittedText (f.title, r.reduced (4, 0).withTop (r.getBottom() - 38).withHeight (13).toNearestInt(), Justification::centred, 1, 0.6f); stomp (g, { r.getCentreX(), r.getBottom() - 14 }, 6.5f);
            }
        }
        else if (f.kind == rack)
        {
            auto r = cell.withSizeKeepingCentre (70, 40); metal (g, r, Colour (f.body), 1, b + 9, 0.6f, 5); for (float x : { r.getX() + 4, r.getRight() - 4 }) for (float y : { r.getY() + 8, r.getBottom() - 8 }) screw (g, x, y, 1.8f, x + y);
            if (b == bMatch) { auto q = r.reduced (11, 7); g.setColour (kPaper); g.fillRect (q); Path l; for (int i = 0; i < kBands; ++i) { const Point<float> pt (q.getX() + 2 + i * (q.getWidth() - 4) / (kBands - 1), q.getCentreY() - proc.curve[(size_t) i] * 0.75f); i ? l.lineTo (pt) : l.startNewSubPath (pt); } g.setColour (kMarker); g.strokePath (l, PathStrokeType (1.2f)); }
            else { const int n = jmin (4, (int) f.ids.size()); for (int i = 0; i < n; ++i) knob (g, { r.getX() + 13 + i * (n > 2 ? 14.0f : 22.0f), r.getCentreY() + 4 }, n > 2 ? 5.5f : 7.0f, (norm (proc, f.ids[(size_t) i]) - 0.5f) * 4.7f, f.cap, Colour (f.tint)); g.setColour (Colour (f.ink)); g.setFont (silk (9.5f)); g.drawFittedText (f.title, r.reduced (9, 3).removeFromTop (10).toNearestInt(), Justification::centredLeft, 1, 0.7f); }
        }
        else if (f.kind == ampK) { const auto& a = ampArt (proc); auto r = cell.withSizeKeepingCentre (71, 50); tolex (g, r, Colour (a.shell).brighter (0.22f), 4, 5); g.setColour (Colour (0xffc9c4b6).withAlpha (0.55f)); g.drawRect (r.reduced (4), 1.0f); cloth (g, r.reduced (5).removeFromTop (20), Colour (a.cloth)); auto pl = r.reduced (5).removeFromBottom (15); brushed (g, pl, Colour (a.plate), 3); for (int i = 0; i < 5; ++i) knob (g, { pl.getX() + 8 + i * 11.2f, pl.getCentreY() }, 4.4f, (norm (proc, gain + i) - 0.5f) * 4.7f, a.cap, kBlack); }
        else { auto r = cell.withSizeKeepingCentre (68, 82); tolex (g, r, Colour (ampArt (proc).shell).brighter (0.22f), 4, 5); auto q = r.reduced (6); cloth (g, q, Colour (ampArt (proc).cloth).brighter (0.2f)); g.setColour (Colour (0xffc9c4b6).withAlpha (0.55f)); g.drawRect (q.expanded (1), 1.0f); const bool two = (int) val (proc, cabModel) == 0; for (int i = 0; i < (two ? 2 : 4); ++i) { g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (Rectangle<float> (24, 24).withCentre ({ r.getX() + (i % 2 ? 47.0f : 21.0f), two ? r.getCentreY() : r.getY() + (i / 2 ? 56.0f : 26.0f) })); } }
        g.restoreState();
    }
    void paint (Graphics& g) override
    {
        auto b = getLocalBounds().toFloat(); auto board = b.withTrimmedTop (4); g.setColour (Colours::black.withAlpha (0.35f)); g.fillRect (b.withHeight (8)); g.setColour (Colour (0xff2a2622)); g.fillRect (board);
        Random rn (31); for (int i = 0; i < 420; ++i) { g.setColour ((rn.nextInt (4) ? Colours::black : Colours::white).withAlpha (0.03f + rn.nextFloat() * 0.05f)); g.fillRect (rn.nextFloat() * b.getWidth(), rail + rn.nextFloat() * b.getHeight(), 30 + rn.nextFloat() * 190, 1.0f); }   // carpet nap
        rub (g, boxPath (board), 1.3f);
        const float cy = rail + 62; for (int i = -1; i < numB; ++i) { const float x0 = i < 0 ? 34.0f : left (i) + w() * 0.5f, x1 = i == numB - 1 ? b.getWidth() - 34 : left (i + 1) + w() * 0.5f, sag = 40 + (float) ((i * 53) % 17); Path c; c.startNewSubPath (x0, cy); c.cubicTo (x0 + 20, cy + sag, x1 - 20, cy + sag, x1, cy); g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (c, PathStrokeType (6), AffineTransform::translation (2, 4)); g.setColour (Colour (0xff0e0d0d)); g.strokePath (c, PathStrokeType (4.4f)); g.setColour (Colours::white.withAlpha (0.13f)); g.strokePath (c, PathStrokeType (1), AffineTransform::translation (-0.8f, -1)); }
        arrowsAt = cy;
        const Rectangle<float> rl (6, 8, b.getWidth() - 12, rail - 8); metal (g, rl, Colour (0xff5b5953), 1, 77, 1.2f, 4);
        for (int i = 0; i < numB; ++i) { const bool on = val (proc, kOnParam[proc.blockAt (i)]) > 0.5f; const float cx = left (i) + w() * 0.5f; stomp (g, { cx + 9, rl.getCentreY() }, 10); lamp (g, { cx - 14, rl.getCentreY() }, 4.2f, on); g.setColour (kPaper); g.setFont (silk (15)); g.drawText (String (i + 1), Rectangle<float> (cx - 38, rl.getY(), 18, rl.getHeight()), Justification::centredRight); }
        ends (g, cy); zones (g);
        for (int i = 0; i < numB; ++i) if (i != drag) slot (g, i, left (i), 0);
        for (int i = 0; i <= numB; ++i) { const float x = left (i); Path h; h.addTriangle (x - 5, arrowsAt + 24, x + 6, arrowsAt + 31, x - 5, arrowsAt + 38); g.setColour (Colours::black.withAlpha (0.5f)); g.fillPath (h, AffineTransform::translation (1.5f, 2)); g.setColour (Colour (0xfff0d264)); g.fillPath (h); }      // which way the signal runs
        if (drag >= 0) { const int t = slotAt (mx); g.setColour (kMarker); g.fillRect (left (t) + (t > drag ? w() - 2 : 0), rail + 6, 3.0f, b.getHeight() - rail - 40); slot (g, drag, mx - w() * 0.5f, -7); }
        if (hasKeyboardFocus (true)) { g.setColour (kPaper.withAlpha (0.8f)); g.drawRect (b.reduced (1), 1.0f); }
    }
    void ends (Graphics& g, float cy)
    {
        const float R = (float) getWidth(); g.setColour (kPaper); g.setFont (silk (15)); g.drawText ("IN", Rectangle<float> (8, 8, 48, rail - 8), Justification::centred); g.drawText ("OUT", Rectangle<float> (R - 56, 8, 48, rail - 8), Justification::centred);
        { g.saveState(); g.addTransform (AffineTransform::rotation (-0.10f, 34, cy)); Path body; body.startNewSubPath (34, cy + 2); body.lineTo (14, cy + 44); body.lineTo (30, cy + 32); body.lineTo (34, cy + 40); body.lineTo (38, cy + 32); body.lineTo (54, cy + 44); body.closeSubPath();      // a pointy guitar
          shadow (g, body, 4); g.setColour (Colour (0xff7a2a1c)); g.fillPath (body); g.setColour (Colour (0xfff2dcae)); g.strokePath (body, PathStrokeType (1.3f)); g.setColour (Colour (0xff3a2414)); g.fillRect (31.5f, cy - 48, 5.0f, 66.0f); g.setColour (Colour (0xffc9c4b6)); for (int i = 0; i < 9; ++i) g.fillRect (31.5f, cy - 40 + i * 6.2f, 5.0f, 0.9f); Path hs; hs.addTriangle (28, cy - 46, 34, cy - 60, 41, cy - 46); g.setColour (Colour (0xff7a2a1c)); g.fillPath (hs); g.setColour (kBlack); g.fillRect (28.0f, cy + 18, 12.0f, 4.5f); g.restoreState(); }
        { const Rectangle<float> c (R - 60, cy - 40, 50, 78); tolex (g, c, Colour (0xff34332f), 4, 4); cloth (g, c.reduced (5), Colour (0xff4a4640)); for (float y : { cy - 20, cy + 18 }) { g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (Rectangle<float> (32, 32).withCentre ({ c.getCentreX(), y })); } }
        for (auto [x, t] : { std::pair<float, const char*> { 4.0f, "guitar" }, { R - 64, "speakers" } }) { const Rectangle<float> l (x, (float) getHeight() - 57, 60, 21); tape (g, l, Colour (0xfff0d264), 90); g.setColour (kBlack); g.setFont (hand (16)); g.drawFittedText (t, l.toNearestInt(), Justification::centred, 1, 0.8f); }
    }
    // Painted on the board: what a position means. It follows the amp when the amp is moved.
    void zones (Graphics& g)
    {
        int at = 0; for (int i = 0; i < numB; ++i) if (proc.blockAt (i) == bAmp) at = i; const float y = (float) getHeight() - 17, a = left (at), z = left (at) + w(), l = side - 4, r = getWidth() - side + 4;
        auto arrow = [&] (float x0, float x1, const char* longText, const char* shortText, Colour c)
        {
            if (x1 - x0 < 24) return; g.setColour (c); const bool big = x1 - x0 > 330; const String t (big ? longText : x1 - x0 > 140 ? shortText : ""); const Font f = silk (15.5f); GlyphArrangement ga; ga.addLineOfText (f, t, 0, 0); const float tw = t.isEmpty() ? 0 : ga.getBoundingBox (0, -1, true).getWidth() + 18, m = (x0 + x1) * 0.5f;
            if (tw > 0) { g.setFont (f); g.drawText (t, Rectangle<float> (m - tw / 2, y - 11, tw, 22), Justification::centred); } g.fillRect (x0, y - 1.2f, m - tw / 2 - x0, 2.4f); g.fillRect (m + tw / 2, y - 1.2f, x1 - 9 - m - tw / 2, 2.4f); Path h; h.addTriangle (x1 - 11, y - 6, x1, y, x1 - 11, y + 6); g.fillPath (h);
        };
        arrow (l, a - 3, "BEFORE THE AMP: changes how it distorts", "BEFORE THE AMP", Colour (0xffe9b949)); arrow (z + 3, r, "AFTER THE AMP: shapes the finished sound", "AFTER THE AMP", Colour (0xff8fb8c9));
        g.setColour (kPaper); g.setFont (silk (15.5f)); g.drawText ("AMP", Rectangle<float> (a, y - 11, w(), 22), Justification::centred);
    }
    void slot (Graphics& g, int i, float x, float lift)
    {
        const int b = proc.blockAt (i); const bool sel = b == selected, on = val (proc, kOnParam[b]) > 0.5f; unit (g, b, { x, rail + 6 + lift, w(), 112 });
        const Rectangle<float> t (x + 5, (float) getHeight() - 57 + lift, w() - 10, 21); tape (g, t, sel ? kMarker : on ? kTape : kTape.darker (0.35f), b + 50); g.setColour (sel ? Colour (0xfffbf5e6) : kBlack); g.setFont (hand (17)); g.drawFittedText (info (b).name, t.toNearestInt(), Justification::centred, 1, 0.8f);
    }
    void mouseDown (const MouseEvent& e) override { grabKeyboardFocus(); down = slotAt (e.position.x); const int b = proc.blockAt (down); if (e.position.y < rail) { toggle (b); down = -1; } else choose (b); }
    void mouseDrag (const MouseEvent& e) override { if (down >= 0 && e.getDistanceFromDragStart() > 6) { drag = down; mx = e.position.x; repaint(); } }
    void mouseUp (const MouseEvent& e) override { if (drag >= 0) proc.moveBlock (drag, slotAt (e.position.x)); drag = down = -1; repaint(); }
    void mouseDoubleClick (const MouseEvent& e) override { if (e.position.y >= rail) toggle (proc.blockAt (slotAt (e.position.x))); }
    void mouseMove (const MouseEvent& e) override { setMouseCursor (e.position.y < rail ? MouseCursor::PointingHandCursor : MouseCursor::DraggingHandCursor); }
    bool keyPressed (const KeyPress& k) override
    {
        int at = 0; for (int i = 0; i < numB; ++i) if (proc.blockAt (i) == selected) at = i; const int d = k.getKeyCode() == KeyPress::leftKey ? -1 : k.getKeyCode() == KeyPress::rightKey ? 1 : 0;
        if (d != 0) { const int to = jlimit (0, numB - 1, at + d); if (k.getModifiers().isShiftDown()) proc.moveBlock (at, to); else choose (proc.blockAt (to)); repaint(); return true; }
        if (k.getKeyCode() == KeyPress::spaceKey) { toggle (selected); return true; } return false;
    }
    void toggle (int b) { setVal (proc, kOnParam[b], val (proc, kOnParam[b]) > 0.5f ? 0.0f : 1.0f); repaint(); }
    void choose (int b) { selected = b; if (onSelect) onSelect (b); repaint(); }
    SteelProcessor& proc; int down = -1, drag = -1; float mx = 0, arrowsAt = 0;
};

//============================================================================== the stack
struct Stage : Component, SettableTooltipClient
{
    Stage (SteelProcessor& p) : proc (p) { setTitle ("Amp and cabinet"); setTooltip ("Click the amp or cabinet to edit it. Drag the microphone to move it."); }
    std::function<void (int)> onSelect;
    int cm() const { return (int) val (proc, cabModel); }
    Rectangle<float> box() const { return cm() == 0 ? Rectangle<float> (34, 306, 336, 214) : cm() == 3 ? Rectangle<float> (18, 182, 368, 340) : Rectangle<float> (32, 200, 340, 320); }
    Rectangle<float> head() const { return { 40, box().getY() - 112, 324, 108 }; }
    float radius() const { return cm() == 0 ? 74.0f : cm() == 3 ? 74.0f : 68.0f; }
    Point<float> spk (int i) const { auto b = box(); return { b.getX() + b.getWidth() * (i % 2 ? 0.735f : 0.265f), cm() == 0 ? b.getCentreY() : b.getY() + b.getHeight() * (i / 2 ? 0.735f : 0.265f) }; }
    Point<float> target() const { return spk (1); }
    Point<float> micTip() const { const float d = val (proc, micPos) / 10 * radius() * 0.95f; return target().translated (d * 0.8f, d * 0.6f); }
    void paint (Graphics& g) override
    {
        const auto& a = ampArt (proc); auto cb = box(); g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (cb.getX() - 6, cb.getBottom() - 8, cb.getWidth() + 30, 22);
        tolex (g, cb, Colour (a.shell), 7, 12); auto gr = cb.reduced (15); g.setColour (Colour (0xff0b0a0a)); g.fillRect (gr.expanded (3)); cloth (g, gr, Colour (a.cloth));
        g.saveState(); g.reduceClipRegion (gr.toNearestInt()); for (int i = 0; i < (cm() == 0 ? 2 : 4); ++i) { const auto c = spk (i); const float r = radius(); for (float k : { 1.0f, 0.93f }) { g.setColour (Colours::black.withAlpha (0.26f)); g.fillEllipse (Rectangle<float> (2 * r * k, 2 * r * k).withCentre (c)); } g.setColour (Colours::white.withAlpha (0.05f)); g.fillEllipse (Rectangle<float> (0.62f * r, 0.62f * r).withCentre (c.translated (-2, -2))); g.setColour (Colours::black.withAlpha (0.22f)); g.drawEllipse (Rectangle<float> (0.62f * r, 0.62f * r).withCentre (c), 2.0f); } g.restoreState();
        g.setColour (Colour (0xffc9c4b6).withAlpha (0.75f)); g.drawRect (gr.expanded (3), 1.6f); corners (g, cb, 26); { const Rectangle<float> bd (gr.getX() + 10, gr.getBottom() - 26, 74, 17); g.setColour (Colour (0xffb9b5aa)); g.fillRect (bd); g.setColour (kBlack); g.drawRect (bd, 1.0f); g.setFont (silk (13)); g.drawText (cm() == 0 ? "2 x 12" : "4 x 12", bd, Justification::centred); }

        auto h = head(); Path strap; strap.startNewSubPath (h.getCentreX() - 62, h.getY() + 3); strap.cubicTo (h.getCentreX() - 40, h.getY() - 17, h.getCentreX() + 40, h.getY() - 17, h.getCentreX() + 62, h.getY() + 3); g.setColour (Colour (0xff100f0e)); g.strokePath (strap, PathStrokeType (10, PathStrokeType::curved, PathStrokeType::rounded)); for (float s : { -62.0f, 62.0f }) { g.setColour (kSteel); g.fillRect (h.getCentreX() + s - 9, h.getY() - 5, 18.0f, 8.0f); }
        tolex (g, h, Colour (a.shell), 7, 8); auto in = h.reduced (14, 12); auto top = in.removeFromTop (40); cloth (g, top, Colour (a.cloth));
        { g.setFont (face ({ "Georgia", "Times New Roman" }, 25, Font::bold | Font::italic)); g.setColour (Colours::black.withAlpha (0.7f)); g.drawText ("Southern Steel", top.translated (1.5f, 2), Justification::centred); g.setColour (Colour (0xffd6d1c4)); g.drawText ("Southern Steel", top, Justification::centred); }
        auto pl = in.withTrimmedTop (5); brushed (g, pl, Colour (a.plate), 8); const int ks[] = { gain, bass, mid, treble, pres }; for (int i = 0; i < 5; ++i) { const Point<float> c (pl.getX() + 22 + i * 34.0f, pl.getCentreY()); for (int t = 0; t <= 10; t += 2) { g.setColour (Colour (a.ink)); const float an = (t / 10.0f - 0.5f) * 4.7f; g.drawLine (Line<float> (c.getPointOnCircumference (12, an), c.getPointOnCircumference (14.5f, an)), 1.0f); } knob (g, c, 10.5f, (norm (proc, ks[i]) - 0.5f) * 4.7f, a.cap, kBlack); }
        g.setColour (Colour (a.ink)); g.setFont (silk (13.5f)); g.drawFittedText (a.name, pl.withTrimmedLeft (188).withTrimmedRight (30).toNearestInt(), Justification::centred, 1); lamp (g, { pl.getRight() - 15, pl.getCentreY() }, 5.5f, val (proc, ampOn) > 0.5f); corners (g, h, 20);

        const auto m = micTip(); Path boom; boom.startNewSubPath (m.x + 46, m.y + 34); boom.lineTo (388, 562); g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (boom, PathStrokeType (6), AffineTransform::translation (4, 5)); g.setColour (Colour (0xff55524c)); g.strokePath (boom, PathStrokeType (5.5f)); g.setColour (Colour (0xffb4b1a8)); g.strokePath (boom, PathStrokeType (1.8f), AffineTransform::translation (-1.0f, 0));
        g.saveState(); g.addTransform (AffineTransform::rotation (0.62f, m.x, m.y)); g.setColour (Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (m.x - 2, m.y - 3, 82, 17, 5); g.setColour (Colour (0xff3a3937)); g.fillRoundedRectangle (m.x + 14, m.y - 7, 66, 14, 3); g.setColour (Colours::white.withAlpha (0.25f)); g.fillRect (m.x + 18, m.y - 5, 58.0f, 1.6f);
        if (val (proc, mic) > 0.5f) { g.setColour (Colour (0xffa3a19a)); g.fillEllipse (m.x - 8, m.y - 13, 29, 26); g.saveState(); Path ball; ball.addEllipse (m.x - 8, m.y - 13, 29, 26); g.reduceClipRegion (ball); g.setColour (Colour (0xff45433f)); for (int i = -8; i < 9; ++i) { g.drawLine (m.x + 6 + i * 4 - 14, m.y - 14, m.x + 6 + i * 4 + 14, m.y + 14, 0.8f); g.drawLine (m.x + 6 + i * 4 + 14, m.y - 14, m.x + 6 + i * 4 - 14, m.y + 14, 0.8f); } g.restoreState(); g.setColour (Colour (0xff6f6d67)); g.fillRect (m.x + 17, m.y - 11, 4.0f, 22.0f); }
        else { g.setColour (Colour (0xff232220)); g.fillRoundedRectangle (m.x - 6, m.y - 9, 24, 18, 3); g.setColour (Colour (0xffa3a19a)); g.fillRect (m.x + 14, m.y - 9, 3.0f, 18.0f); g.setColour (Colour (0xff77756f)); for (int i = 0; i < 4; ++i) g.fillRect (m.x - 3 + i * 4.0f, m.y - 6, 1.2f, 12.0f); }
        g.restoreState();
    }
    void mouseDown (const MouseEvent& e) override { mv = e.position.getDistanceFrom (micTip()) < 34; if (mv) { proc.state.getParameter ("micPos")->beginChangeGesture(); if (onSelect) onSelect (bCab); } else if (onSelect && head().contains (e.position)) onSelect (bAmp); else if (onSelect && box().contains (e.position)) onSelect (bCab); }
    void mouseDrag (const MouseEvent& e) override { if (mv) { setVal (proc, micPos, jlimit (0.0f, 10.0f, 10 * e.position.getDistanceFrom (target()) / (radius() * 0.95f))); repaint(); } }
    void mouseUp (const MouseEvent&) override { if (mv) proc.state.getParameter ("micPos")->endChangeGesture(); mv = false; }
    void mouseMove (const MouseEvent& e) override { setMouseCursor (e.position.getDistanceFrom (micTip()) < 34 ? MouseCursor::DraggingHandCursor : MouseCursor::PointingHandCursor); }
    SteelProcessor& proc; bool mv = false;
};

//============================================================================== the setlist: pick an album
struct Setlist : Component, SettableTooltipClient
{
    Setlist (SteelProcessor& p) : proc (p) { setTitle ("Album"); setTooltip ("Click an album to load its tone."); setWantsKeyboardFocus (true); }
    std::function<void (int)> onPick; static constexpr float top = 58, row = 27.4f;
    void paint (Graphics& g) override
    {
        g.addTransform (AffineTransform::rotation (0.012f, 110, 20)); const Rectangle<float> r (6, 10, 222, 364); auto p = boxPath (r); shadow (g, p, 5); g.setColour (kPaper); g.fillPath (p); rub (g, p, 0.7f);
        g.setColour (Colours::black.withAlpha (0.07f)); g.fillRect (r.getX(), r.getY() + 121, r.getWidth(), 1.5f); g.fillRect (r.getX(), r.getY() + 243, r.getWidth(), 1.5f); g.setColour (Colours::white.withAlpha (0.4f)); g.fillRect (r.getX(), r.getY() + 122.5f, r.getWidth(), 1.0f);
        tape (g, { 82, 2, 70, 20 }, Colour (0xffcfc5a4).withAlpha (0.92f), 2); g.setColour (kBlack); g.setFont (hand (25)); g.drawText ("TONES", 20, 26, 120, 28, Justification::centredLeft); g.drawLine (20, 53, 98, 51, 2.0f);
        for (int i = 0; i < (int) presets().size(); ++i)
        {
            static const char* shortName[] = { "Metal Magic", "Projects in the Jungle", "I Am the Night", "Power Metal", "Cowboys from Hell", "Vulgar Display", "Far Beyond Driven", "Southern Trendkill", "Reinventing the Steel", "New Found Power", "Rebel Meets Rebel" };
            const Rectangle<float> q (20, top + i * row, 200, row); const bool sel = i == proc.album(); g.setColour (i == hover && ! sel ? kMarker : kBlack); g.setFont (hand (18)); g.drawFittedText (shortName[i], q.withTrimmedRight (42).toNearestInt(), Justification::centredLeft, 1, 0.75f); g.setFont (hand (15)); g.setColour (Colour (0xff4d4942)); g.drawText (String ("'") + String (presets()[(size_t) i].year).substring (2), q.withLeft (188), Justification::centredLeft, false);
            if (proc.albumHasMatch (i)) { Path k; k.startNewSubPath (7, q.getCentreY()); k.lineTo (11, q.getCentreY() + 5); k.lineTo (18, q.getCentreY() - 8); g.setColour (Colour (0xff2c6e34)); g.strokePath (k, PathStrokeType (2.6f)); }      // ticked off: matched to a real song
            if (sel) { Path m; const auto c = q.withTrimmedRight (42).getCentre(); Random rn (i + 2); for (int k = 0; k <= 40; ++k) { const float t = -2.2f + k * MathConstants<float>::twoPi * 1.07f / 40, wob = 1 + (rn.nextFloat() - 0.5f) * 0.025f + k * 0.0016f; const Point<float> pt (c.x + std::cos (t) * 84 * wob, c.y + std::sin (t) * 14.5f * wob); k ? m.lineTo (pt) : m.startNewSubPath (pt); } g.setColour (kMarker.withAlpha (0.9f)); g.strokePath (m.createPathWithRoundedCorners (6), PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded)); }
        }
        if (hasKeyboardFocus (true)) { g.setColour (kMarker); g.drawRect (r.reduced (3), 1.0f); }
    }
    int at (float y) const { const int i = (int) std::floor ((y - top) / row); return isPositiveAndBelow (i, (int) presets().size()) ? i : -1; }
    void mouseMove (const MouseEvent& e) override { const int h = at (e.position.y); setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const MouseEvent& e) override { grabKeyboardFocus(); if (const int i = at (e.position.y); i >= 0 && onPick) onPick (i); }
    bool keyPressed (const KeyPress& k) override { const int d = k.getKeyCode() == KeyPress::upKey ? -1 : k.getKeyCode() == KeyPress::downKey ? 1 : 0; if (d == 0) return false; if (onPick) onPick (jlimit (0, (int) presets().size() - 1, proc.album() + d)); return true; }
    void focusGained (FocusChangeType) override { repaint(); } void focusLost (FocusChangeType) override { repaint(); }
    SteelProcessor& proc; int hover = -1;
};

//============================================================================== needle meters
struct Meters : Component
{
    Meters (SteelProcessor& p) : proc (p) { setTitle ("Level meters"); }
    void tick() { auto go = [] (float& n, float v) { const float t = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (v, -60.0f) + 40) / 43); n += (t - n) * (t > n ? 0.55f : 0.16f); }; const float a = in, b = out; go (in, proc.inPeak); go (out, proc.outPeak); if (std::abs (a - in) + std::abs (b - out) > 0.002f) repaint(); }
    void paint (Graphics& g) override
    {
        const Rectangle<float> r (2, 2, (float) getWidth() - 10, (float) getHeight() - 12); metal (g, r, Colour (0xff45443f), 1, 14, 1, 5); for (float x : { r.getX() + 9, r.getRight() - 9 }) for (float y : { r.getY() + 12, r.getBottom() - 12 }) screw (g, x, y, 4, x * y);
        face (g, { r.getX() + 26, r.getY() + 8, 140, r.getHeight() - 16 }, in, "IN", true); face (g, { r.getX() + 176, r.getY() + 8, 140, r.getHeight() - 16 }, out, "OUT", false);
    }
    void face (Graphics& g, Rectangle<float> f, float n, const char* t, bool aim)
    {
        g.setColour (Colour (0xff0e0d0c)); g.fillRect (f.expanded (3)); g.setColour (Colour (0xffe6d9b4)); g.fillRect (f); rub (g, boxPath (f), 0.4f); g.saveState(); g.reduceClipRegion (f.toNearestInt()); const Point<float> c (f.getCentreX(), f.getBottom() + 40); const float R = f.getHeight() + 22; auto ang = [] (float dB) { return ((dB + 40) / 43 - 0.5f) * 1.25f; };
        Path arc, hot; arc.addCentredArc (c.x, c.y, R, R, 0, ang (-40), ang (-4), true); hot.addCentredArc (c.x, c.y, R, R, 0, ang (-4), ang (3), true); g.setColour (kBlack); g.strokePath (arc, PathStrokeType (1.4f)); g.setColour (kMarker); g.strokePath (hot, PathStrokeType (3.4f));
        g.setFont (silk (11)); for (float d : { -40.0f, -30.0f, -20.0f, -10.0f, 0.0f }) { const float a = ang (d); g.setColour (d < 0 ? kBlack : kMarker); g.drawLine (Line<float> (c.getPointOnCircumference (R, a), c.getPointOnCircumference (R + 4, a)), 1.2f); g.drawText (String ((int) -d), Rectangle<float> (22, 12).withCentre (c.getPointOnCircumference (R - 9, a)), Justification::centred); }
        if (aim) { Path v; const auto q = c.getPointOnCircumference (R + 2, ang (-8)); v.addTriangle (q.x - 4, q.y - 8, q.x + 5, q.y - 7, q.x, q.y); g.setColour (Colour (0xff2c6e34)); g.fillPath (v); }     // play up to this mark
        g.setColour (kBlack); g.setFont (silk (14)); g.drawText (t, f.withTop (f.getBottom() - 19), Justification::centred); const float a = (n - 0.5f) * 1.25f; g.setColour (Colours::black.withAlpha (0.25f)); g.drawLine (Line<float> (c.translated (3, 2), c.getPointOnCircumference (R + 3, a).translated (3, 2)), 1.4f); g.setColour (kBlack); g.drawLine (Line<float> (c, c.getPointOnCircumference (R + 3, a)), 1.5f); g.restoreState(); g.setColour (Colours::white.withAlpha (0.10f)); Path gl; gl.addQuadrilateral (f.getX(), f.getY(), f.getX() + 52, f.getY(), f.getX() + 20, f.getBottom(), f.getX(), f.getBottom()); g.fillPath (gl);
    }
    SteelProcessor& proc; float in = 0, out = 0;
};

//============================================================================== the unit you are working on
struct Unit : Component, SettableTooltipClient
{
    Unit (SteelProcessor& p) : proc (p)
    {
        for (auto* b : { &ir, &ref, &learn, &album }) addChildComponent (*b); for (Component* c : std::initializer_list<Component*> { &power, &left, &right }) addAndMakeVisible (c);
        left.onClick = [this] { shift (-1); }; right.onClick = [this] { shift (1); }; left.setTooltip ("Move this unit earlier in the chain"); right.setTooltip ("Move this unit later in the chain");
        ir.onClick = [this] { pick ("Choose a cabinet impulse response", [this] (const File& f) { if (proc.loadIr (f)) setVal (proc, cabMode, 1); else warn(); repaint(); }); };
        ref.onClick = [this] { if (! listening) pick ("Choose a song from this album, or a clip of just the guitar", [this] (const File& f)
        {
            listening = true; refresh(); SafePointer<Unit> self (this); const int a = proc.album();       // decoding a song takes a moment, so it happens off to the side
            jobs.addJob ([self, f, a, stop = &quit] { const auto s = guitarFromSong (f, stop); if (*stop) return; MessageManager::callAsync ([self, f, s, a] { if (self == nullptr) return; self->listening = false; if (! s.ok) self->warn(); else if (self->proc.album() == a) { self->proc.matchTo (s, f.getFileNameWithoutExtension()); self->sides = s.sides; } self->refresh(); if (self->onMove) self->onMove(); }); });
        }); };
        learn.onClick = [this] { if (proc.isLearning()) proc.cancelLearning(); else proc.startLearning(); refresh(); };
        album.onClick = [this] { proc.forgetMatch(); refresh(); if (onMove) onMove(); }; power.setTitle ("Power");
    }
    ~Unit() override { quit = true; jobs.removeAllJobs (true, 8000); }
    std::function<void()> onMove; int block = bAmp; bool listening = false, sides = true; std::atomic<bool> quit { false }; ThreadPool jobs { 1 };
    Colour ink() const { const auto& f = info (block); return f.kind == ampK ? Colour (ampArt (proc).ink) : Colour (f.ink); }
    Rectangle<float> body() const
    {
        const auto k = info (block).kind; const int n = (int) info (block).ids.size(); const float W = (float) getWidth() - 12, H = (float) getHeight() - 44;
        if (k == pedal) { const float w = block == bSix ? 440.0f : n == 4 ? 420.0f : n == 3 ? 340.0f : 280.0f; return Rectangle<float> (0, 0, W, H).withSizeKeepingCentre (w, block == bSix ? 350.0f : 372.0f); }
        if (k == rack) return Rectangle<float> (0, 0, W, H).withSizeKeepingCentre (W, block == bPq || block == bMatch ? 372.0f : block == bGate ? 262.0f : 230.0f);
        return Rectangle<float> (0, 0, W, H).withSizeKeepingCentre (W, 372);
    }
    void show (int b)
    {
        block = b; const auto& f = info (b); setTooltip (f.tip); build(); powerA.reset(); power.getProperties().set ("ink", (int64) ink().getARGB()); powerA = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, kParams[kOnParam[b]].id, power);
        ir.setVisible (b == bCab); for (auto* x : { &ref, &learn, &album }) x->setVisible (b == bMatch); resized(); refresh(); repaint();
    }
    void build() { const auto& f = info (block); controls.clear(); model = (int) val (proc, ampModel); for (size_t i = 0; i < f.ids.size(); ++i) addAndMakeVisible (controls.add (new Control (proc, f.ids[i], f.names[i], block == bSix, ink(), f.kind == ampK ? ampArt (proc).cap : f.cap, f.tint))); }
    void refresh()
    {
        if (block == bAmp && model != (int) val (proc, ampModel)) { MessageManager::callAsync ([self = SafePointer<Unit> (this)] { if (self != nullptr && self->block == bAmp) self->show (bAmp); }); }
        if (block == bMatch) { learn.setEnabled (proc.hasReference()); learn.setButtonText (proc.isLearning() ? "Cancel" : "Refine"); } repaint();
    }
    void resized() override
    {
        auto foot = getLocalBounds().removeFromBottom (34); const int mid = (getWidth() - 12) / 2; left.setBounds (mid - 126, foot.getY(), 120, 28); right.setBounds (mid + 6, foot.getY(), 120, 28);
        const auto b = body().toNearestInt(); const auto k = info (block).kind; const int n = controls.size(); if (n == 0) return; power.setBounds (k == pedal ? Rectangle<int> (b.getCentreX() - 80, b.getBottom() - 62, 160, 48) : k == rack ? Rectangle<int> (b.getRight() - 172, b.getY() + 8, 150, 32) : Rectangle<int> (b.getRight() - 168, b.getY() + 20, 146, 32));
        auto lay = [&] (int from, int to, int x, int y, int w, int h, int cols) { for (int i = from; i < to; ++i) controls[i]->setBounds (x + (i - from) % cols * w, y + (i - from) / cols * h, w, h); };
        if (block == bPq)          lay (0, 9, b.getX() + 116, b.getY() + 51, 124, 102, 3);
        else if (block == bSix)    lay (0, 7, b.getX() + 24, b.getY() + 48, 56, 226, 7);
        else if (block == bMatch)  { controls[0]->setBounds (b.getRight() - 128, b.getY() + 130, 104, 120); ref.setBounds (b.getX() + 30, b.getBottom() - 46, 126, 30); learn.setBounds (b.getX() + 164, b.getBottom() - 46, 96, 30); album.setBounds (b.getX() + 268, b.getBottom() - 46, 126, 30); }
        else if (block == bAmp)    { lay (0, 6, b.getX() + 24, b.getY() + 66, 77, 124, 6); controls[6]->setBounds (b.getX() + 24, b.getY() + 212, 138, 124); lay (7, 11, b.getX() + 162, b.getY() + 212, 80, 124, 4); }
        else if (block == bCab)    { lay (0, 5, b.getX() + 24, b.getY() + 66, 92, 124, 5); lay (5, 8, b.getX() + 30, b.getY() + 204, 150, 82, 3); ir.setBounds (b.getCentreX() - 95, b.getY() + 296, 190, 30); }
        else if (block == bGate)   { lay (0, 3, b.getX() + 28, b.getY() + 62, 92, 138, 3); lay (3, 5, b.getX() + 306, b.getY() + 62, 94, 100, 2); }
        else if (k == rack)        lay (0, n, b.getX() + (b.getWidth() - n * 112) / 2, b.getY() + 62, 112, 138, n);
        else if (n == 4)           lay (0, 4, b.getX() + 18, b.getY() + 74, 96, 132, 4);
        else if (n == 3)           lay (0, 3, b.getX() + 20, b.getY() + 74, 100, 132, 3);
        else                       lay (0, n, b.getX() + 20, b.getY() + 74, 120, 140, n);
    }
    void paint (Graphics& g) override
    {
        const auto& f = info (block); auto r = body(); const Colour c (f.body), k = ink();
        if (f.kind == pedal)
        {
            metal (g, r, c, block == bWah || block == bPitch ? 16.0f : 6.0f, block + 3, 1.5f, 10); for (float x : { r.getX() + 13, r.getRight() - 13 }) for (float y : { r.getY() + 13, r.getBottom() - 13 }) screw (g, x, y, 5.5f, x + y);
            g.setColour (k); if (block != bSix) { g.setFont (silk (30)); g.drawText (f.title, r.withTop (r.getBottom() - 122).withHeight (40), Justification::centred); g.fillRect (r.getX() + 30, r.getBottom() - 126, r.getWidth() - 60, 2.0f); g.fillRect (r.getX() + 30, r.getBottom() - 78, r.getWidth() - 60, 2.0f); }
            else { g.setFont (silk (22)); g.drawText (f.title, r.withHeight (44), Justification::centred); }
        }
        else if (f.kind == rack)
        {
            metal (g, r, c, 1, block + 3, 1.2f, 10); for (float x : { r.getX() + 11, r.getRight() - 11 }) for (float y : { r.getY() + 30, r.getBottom() - 30 }) { g.setColour (Colour (0xff0b0a0a)); g.fillRoundedRectangle (x - 9, y - 6, 18, 12, 6); screw (g, x, y, 5, x + y); }
            g.setColour (k); g.setFont (silk (20)); g.drawText (f.title, r.withTrimmedLeft (32).withHeight (48), Justification::centredLeft);
            if (block == bPq) for (int i = 0; i < 3; ++i) { const float y = r.getY() + 47 + i * 104; g.setColour (k.withAlpha (0.8f)); g.fillRect (r.getX() + 30, y, r.getWidth() - 60, 1.2f); g.setFont (silk (20)); g.drawText (i == 0 ? "LOW" : i == 1 ? "MID" : "HIGH", Rectangle<float> (r.getX() + 34, y + 36, 80, 30), Justification::centredLeft); }
            else if (block == bMatch) chart (g, { r.getX() + 30, r.getY() + 50, 348, 262 });
            else { g.setColour (k.withAlpha (0.8f)); g.fillRect (r.getX() + 30, r.getY() + 48, r.getWidth() - 60, 1.2f); }
            if (block == bGate) { const Rectangle<float> t (r.getX() + 32, r.getBottom() - 46, r.getWidth() - 64, 26); tape (g, t, kTape, 8); g.setColour (kBlack); g.setFont (hand (17)); g.drawFittedText (humText(), t.reduced (8, 0).toNearestInt(), Justification::centredLeft, 1, 0.7f); }
        }
        else
        {
            const auto& a = ampArt (proc); tolex (g, r, Colour (a.shell), 8, 12); auto p = r.reduced (16, 14); const Colour plate (f.kind == ampK ? a.plate : 0xffaaa8a2); brushed (g, p, plate, 8); for (float x : { p.getX() + 8, p.getRight() - 8 }) for (float y : { p.getY() + 8, p.getBottom() - 8 }) screw (g, x, y, 3.5f, x + y);
            g.setColour (k); g.setFont (silk (22)); g.drawText (f.kind == ampK ? String (a.name).toUpperCase() : String ("CABINET / MICROPHONE"), p.withTrimmedLeft (22).withHeight (44), Justification::centredLeft); g.fillRect (p.getX() + 20, p.getY() + 45, p.getWidth() - 40, 1.4f);
            if (f.kind == ampK) g.fillRect (p.getX() + 20, p.getY() + 188, p.getWidth() - 40, 1.4f); else { const auto nm = proc.irName(); if (nm.isNotEmpty()) { g.setFont (silk (14)); g.drawFittedText ("IR: " + nm, p.withTop (p.getBottom() - 22).withHeight (18).toNearestInt(), Justification::centred, 1); } }
        }
    }
    String humText() const
    {
        if (val (proc, humMode) < 0.5f) return "hum filter off"; std::vector<int> hz; for (int i = 0; i < HumHunter::slots; ++i) if (proc.engine.hum.depth[(size_t) i] > 0) hz.push_back (roundToInt (proc.engine.hum.freq[(size_t) i].load()));
        if (hz.empty()) return "listening... no hum found"; std::sort (hz.begin(), hz.end()); String s ("cutting "); for (size_t i = 0; i < hz.size() && i < 7; ++i) s << (i ? ", " : "") << hz[i]; return s + (hz.size() > 7 ? "... Hz" : " Hz");
    }
    void chart (Graphics& g, Rectangle<float> r)      // pen on chart paper
    {
        g.setColour (Colour (0xff0d0c0b)); g.fillRect (r.expanded (3)); g.setColour (kPaper); g.fillRect (r); auto X = [&] (double f) { return r.getX() + 14 + (float) (std::log (f / 80) / std::log (128.0)) * (r.getWidth() - 28); }; const float cy = r.getCentreY() + 14; auto Y = [&] (float d) { return cy - d / 16 * (r.getHeight() * 0.5f - 34); };
        for (int i = 0; i * 9 < r.getWidth(); ++i) { g.setColour (Colour (0xff7a9a86).withAlpha (i % 5 ? 0.22f : 0.5f)); g.fillRect (r.getX() + i * 9, r.getY(), 1.0f, r.getHeight()); } for (int i = 0; i * 9 < r.getHeight(); ++i) { g.setColour (Colour (0xff7a9a86).withAlpha (i % 5 ? 0.22f : 0.5f)); g.fillRect (r.getX(), r.getY() + i * 9, r.getWidth(), 1.0f); } rub (g, boxPath (r), 0.5f);
        g.setColour (kBlack.withAlpha (0.7f)); g.fillRect (r.getX(), Y (0), r.getWidth(), 1.2f); g.setFont (silk (12.5f)); for (auto [fz, t] : { std::pair<double, const char*> { 100, "100" }, { 300, "300" }, { 1000, "1K" }, { 3000, "3K" }, { 9000, "9K" } }) g.drawText (t, Rectangle<float> (40, 14).withCentre ({ X (fz), r.getBottom() - 9 }), Justification::centred); for (int d : { -12, 12 }) g.drawText ((d > 0 ? "+" : "") + String (d), Rectangle<float> (r.getX() + 3, Y ((float) d) - 7, 30, 14), Justification::centredLeft);
        Path q; for (int i = 0; i < kBands; ++i) { const Point<float> pt (X (bandHz (i)), Y (proc.curve[(size_t) i] * val (proc, mqAmt))); i ? q.lineTo (pt) : q.startNewSubPath (pt); } g.setColour (kMarker); g.strokePath (q.createPathWithRoundedCorners (8), PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded));
        const String s = proc.isLearning() ? "Play the same riff... " + String (roundToInt (proc.learnProgress() * 100)) + "%" : listening ? String ("Listening to the song...") : proc.matchName().isNotEmpty() ? "Matched: " + proc.matchName() : String ("Estimated tone. Load a song!"); g.setColour (kBlack); g.setFont (hand (20)); g.drawFittedText (s, r.reduced (10, 5).removeFromTop (28).toNearestInt(), Justification::centredLeft, 1, 0.7f);
    }
    void shift (int d) { for (int i = 0; i < numB; ++i) if (proc.blockAt (i) == block) { proc.moveBlock (i, jlimit (0, numB - 1, i + d)); break; } if (onMove) onMove(); }
    void pick (const String& title, std::function<void (const File&)> fn) { chooser = std::make_unique<FileChooser> (title, File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg"); SafePointer<Unit> self (this); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [self, fn] (const FileChooser& c) { if (self != nullptr && c.getResult() != File()) fn (c.getResult()); }); }
    void warn() { AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Could not use that file", "It could not be read, or it is too short or silent."); }
    SteelProcessor& proc; OwnedArray<Control> controls; ToggleButton power; std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> powerA; int model = -1;
    TextButton left { "< Earlier" }, right { "Later >" }, ir { "Load cab IR" }, ref { "Load song" }, learn { "Refine" }, album { "Undo match" }; std::unique_ptr<FileChooser> chooser;
};

struct SteelEditor : AudioProcessorEditor, private Timer
{
    SteelEditor (SteelProcessor& s) : AudioProcessorEditor (s), proc (s), chain (s), stage (s), unit (s), list (s), meters (s)
    {
        setLookAndFeel (&look); setWantsKeyboardFocus (false); setOpaque (true); for (Component* c : std::initializer_list<Component*> { &stage, &meters, &unit, &list, &reset, &chain }) addAndMakeVisible (c);
        reset.onClick = [this] { proc.applyPreset (proc.album()); changed(); }; reset.setTooltip ("Put this album's tone and chain back to standard");
        list.onPick = [this] (int n) { if (n != proc.album()) proc.applyPreset (n); changed(); }; chain.onSelect = [this] (int b) { unit.show (b); }; stage.onSelect = [this] (int b) { chain.choose (b); }; unit.onMove = [this] { chain.repaint(); list.repaint(); };
        unit.show (bAmp); setSize (1180, 786); startTimerHz (24);
    }
    ~SteelEditor() override { setLookAndFeel (nullptr); }
    void changed() { shown = proc.album(); list.repaint(); unit.refresh(); repaint (946, 392, 234, 170); }
    void resized() override { stage.setBounds (0, 0, 402, 562); meters.setBounds (410, 14, 346, 84); reset.setBounds (780, 40, 140, 30); unit.setBounds (410, 104, 528, 452); list.setBounds (938, 8, 240, 386); chain.setBounds (0, 562, 1180, 224); makeRoom(); }
    void makeRoom()                                    // painted block wall, drawn once
    {
        room = Image (SoftwareImageType().create (Image::RGB, getWidth(), getHeight(), true)); Graphics g (room); g.fillAll (Colour (0xff6f6d61)); Random rn (12); const float bw = 118, bh = 56;
        for (int y = 0; y * bh < 540; ++y) for (int x = -1; x * bw < getWidth(); ++x) { const Rectangle<float> b (x * bw + (y % 2 ? bw / 2 : 0) + 1.5f, y * bh + 1.5f, bw - 3, bh - 3); const Colour c = Colour (0xff8f8c7d).withMultipliedBrightness (0.95f + rn.nextFloat() * 0.09f); g.setColour (c); g.fillRect (b); g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (b.withHeight (1.5f)); g.setColour (Colours::black.withAlpha (0.16f)); g.fillRect (b.withTop (b.getBottom() - 2)); for (int i = 0; i < 9; ++i) { g.setColour (Colours::black.withAlpha (0.10f)); const float s = 1 + rn.nextFloat() * 2.4f; g.fillEllipse (b.getX() + rn.nextFloat() * bw, b.getY() + rn.nextFloat() * bh, s, s); } }
        for (int i = 0; i < 16; ++i) { const float x = rn.nextFloat() * getWidth(), y = rn.nextFloat() * 520; g.setColour (Colours::black.withAlpha (0.10f)); g.drawLine (x, y, x + (rn.nextFloat() - 0.5f) * 80, y + rn.nextFloat() * 14, 1.4f); }
        g.setColour (Colour (0xff3a342d)); g.fillRect (0, 518, getWidth(), 60); g.setColour (Colour (0xff2a2520)); g.fillRect (0, 510, getWidth(), 9); g.setTiledImageFill (SharedResourcePointer<Grain>()->soft, 0, 0, 1.0f); g.fillAll(); g.setGradientFill (ColourGradient (Colours::transparentBlack, getWidth() * 0.5f, 200, Colours::black.withAlpha (0.34f), 0, 620, true)); g.fillAll();
        room = NativeImageType().convert (room);
    }
    void timerCallback() override
    {
        if (shown != proc.album()) changed(); double h = 0; for (int i = 0; i < numP; ++i) h = h * 1.000123 + val (proc, i) * (i + 1); for (int i = 0; i < numB; ++i) h += proc.blockAt (i) * (i + 3.7) * 1000; for (auto c : proc.curve) h = h * 1.01 + c;
        if (h != last) { last = h; chain.repaint(); stage.repaint(); if (unit.block == bMatch || unit.block == bAmp) unit.refresh(); }
        if (unit.block == bMatch && (proc.isLearning() || was)) unit.refresh(); was = proc.isLearning(); meters.tick();
        if (unit.block == bGate) if (const auto t = unit.humText(); t != humShown) { humShown = t; unit.repaint(); }
        if (const int f = proc.engine.faults.load() * 100 + proc.engine.resting.load(); f != faultShown) { faultShown = f; repaint (770, 72, 164, 30); }
    }
    void paint (Graphics& g) override
    {
        g.drawImageAt (room, 0, 0);
        if (const int n = proc.engine.faults.load(); n > 0) { const Rectangle<float> t (776, 74, 150, 22); tape (g, t, kTape, 5); const int b = jlimit (0, numB - 1, proc.engine.lastFault.load()); g.setColour (kMarker); g.setFont (hand (15)); g.drawFittedText (String (info (b).name) + (proc.engine.resting.load() > 0 ? " resting" : " recovered") + (n > 1 ? " x" + String (n) : String()), t.toNearestInt(), Justification::centred, 1, 0.7f); }
        const auto& p = presets()[(size_t) proc.album()];       // index card: what is actually known about this record's rig
        g.saveState(); g.addTransform (AffineTransform::rotation (-0.014f, 1060, 470)); const Rectangle<float> r (956, 400, 208, 148); auto q = boxPath (r); shadow (g, q, 5); g.setColour (Colour (0xfff0ead9)); g.fillPath (q); g.setColour (Colour (0xff6e8fa8).withAlpha (0.35f)); for (float y = 442; y < 545; y += 15) g.fillRect (r.getX(), y, r.getWidth(), 1.0f); g.setColour (kMarker.withAlpha (0.5f)); g.fillRect (r.getX(), 427.0f, r.getWidth(), 1.2f); rub (g, q, 0.6f);
        g.setColour (kMarker); g.setFont (typed (13)); g.drawFittedText (String (p.evidence), Rectangle<int> (964, 407, 194, 18), Justification::centredLeft, 1, 0.7f); g.setColour (kBlack); g.setFont (typed (13.5f)); g.drawFittedText (p.note, Rectangle<int> (964, 430, 194, 114), Justification::topLeft, 7, 0.85f); g.restoreState();
    }
    SharedResourcePointer<Grain> grainOwner; SteelProcessor& proc; Look look; TooltipWindow tips { this, 600 }; Chain chain; Stage stage; Unit unit; Setlist list; Meters meters; TextButton reset { "Reset tone" }; Image room; int shown = -1, faultShown = 0; double last = -1; bool was = false; String humShown;
};
}
AudioProcessorEditor* SteelProcessor::createEditor() { return new SteelEditor (*this); }

// Used by SteelCheck to photograph and exercise the interface.
void selectUnitForTest (AudioProcessorEditor& e, int block) { dynamic_cast<SteelEditor&> (e).chain.choose (block); }
AudioProcessorEditor& dragUnitForTest (AudioProcessorEditor& e, int from, int to)
{
    auto& c = dynamic_cast<SteelEditor&> (e).chain; auto src = Desktop::getInstance().getMainMouseSource(); const auto now = Time::getCurrentTime(); const Point<float> a (c.left (from) + c.w() * 0.5f, 100), b (c.left (to) + c.w() * 0.5f, 100);
    auto ev = [&] (Point<float> p) { return MouseEvent (src, p, ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &c, &c, now, a, now, 1, true); };
    c.mouseDown (ev (a)); c.mouseDrag (ev (b)); c.mouseUp (ev (b)); return e;
}
