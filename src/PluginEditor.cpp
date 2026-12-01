#include "PluginEditor.h"

using namespace juce;
using namespace OV;

// ======================= Fonts =======================
Font OV::font (bool extraBold, float size)
{
    static Typeface::Ptr bold  = Typeface::createSystemTypefaceFor (BinaryData::Baloo2Bold_ttf,      BinaryData::Baloo2Bold_ttfSize);
    static Typeface::Ptr xbold = Typeface::createSystemTypefaceFor (BinaryData::Baloo2ExtraBold_ttf, BinaryData::Baloo2ExtraBold_ttfSize);
    return Font (extraBold ? xbold : bold).withHeight (size);
}

static String minusSign (String s) { return s.replace ("-", String::fromUTF8 ("\xe2\x88\x92")); }

// ======================= Look and feel =======================
static AttributedString tipText (const String& tip)
{
    AttributedString a;
    a.setWordWrap (AttributedString::byWord);
    const int colon = tip.indexOfChar (':');
    if (colon > 0 && colon < 24)
    {
        a.append (tip.substring (0, colon + 1), font (true, 13.0f), blueLt);
        a.append (tip.substring (colon + 1), font (false, 13.0f), Colours::white);
    }
    else a.append (tip, font (false, 13.0f), Colours::white);
    return a;
}

Rectangle<int> OVLook::getTooltipBounds (const String& tip, Point<int> pos, Rectangle<int> area)
{
    TextLayout tl; tl.createLayout (tipText (tip), 190.0f);
    const int w = (int) std::ceil (tl.getWidth()) + 22, h = (int) std::ceil (tl.getHeight()) + 16;
    return Rectangle<int> (pos.x > area.getCentreX() ? pos.x - (w + 10) : pos.x + 12,
                           pos.y > area.getCentreY() ? pos.y - (h + 8) : pos.y + 16, w, h).constrainedWithin (area);
}

void OVLook::drawTooltip (Graphics& g, const String& tip, int w, int h)
{
    const auto r = Rectangle<float> (0, 0, (float) w, (float) h);
    g.setGradientFill (ColourGradient (Colour (0xf522366a), 0, 0, Colour (0xf50e1834), 0, (float) h, false));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (Colour (0x55ffffff));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    TextLayout tl; tl.createLayout (tipText (tip), 190.0f);
    tl.draw (g, r.reduced (11.0f, 8.0f));
}

void OVLook::drawCornerResizer (Graphics& g, int w, int h, bool over, bool drag)
{
    const float s = (float) jmin (w, h);
    g.setColour (dim.withAlpha (over || drag ? 0.9f : 0.5f));
    g.drawLine (s * 0.9f, s * 0.35f, s * 0.35f, s * 0.9f, 1.4f);
    g.drawLine (s * 0.9f, s * 0.64f, s * 0.64f, s * 0.9f, 1.4f);
}

// ======================= Shared drawing =======================
static void drawTrack (Graphics& g, Rectangle<float> t)
{
    const float rr = t.getWidth() * 0.5f;
    g.setColour (Colours::white.withAlpha (0.9f));                       // lower rim light
    g.fillRoundedRectangle (t.translated (0, 1.0f), rr);
    g.setGradientFill (ColourGradient (Colour (0xff0b1430), t.getX(), 0, Colour (0xff16244a), t.getRight(), 0, false));
    g.fillRoundedRectangle (t, rr);
    g.setColour (Colours::black.withAlpha (0.55f));                       // inner top shadow
    g.drawRoundedRectangle (t.reduced (0.5f).withTrimmedBottom (1.0f), rr, 1.2f);
}

static void drawMeterBar (Graphics& g, Rectangle<float> b)
{
    if (b.getHeight() < 1.0f) return;
    const float rr = jmin (b.getWidth() * 0.5f, 3.0f);
    g.setColour (blueLt.withAlpha (0.25f));                               // glow
    g.fillRoundedRectangle (b.expanded (2.0f, 1.0f), rr + 2.0f);
    ColourGradient cg (Colour (0xff2b4890), b.getX(), 0, Colour (0xff3a5aa8), b.getRight(), 0, false);
    cg.addColour (0.5, Colour (0xff9fb6ec));
    g.setGradientFill (cg);
    g.fillRoundedRectangle (b, rr);
}

static void drawCap (Graphics& g, Rectangle<float> c)
{
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (c.translated (0, 3.5f).expanded (0.5f), 5.0f);
    ColourGradient cg (Colours::white, 0, c.getY(), Colour (0xffa9a9a4), 0, c.getBottom(), false);
    cg.addColour (0.30, Colour (0xffe9e9e6));
    cg.addColour (0.48, Colour (0xffb9b9b4));
    cg.addColour (0.52, Colour (0xfff2f2ef));
    cg.addColour (0.80, Colour (0xffcfcfca));
    g.setGradientFill (cg);
    g.fillRoundedRectangle (c, 4.0f);
    g.setColour (Colour (0xff9a9a95));
    g.drawRoundedRectangle (c.reduced (0.5f), 4.0f, 1.0f);
    g.setColour (Colours::white);
    g.drawHorizontalLine ((int) c.getY() + 1, c.getX() + 3, c.getRight() - 3);
    auto line = Rectangle<float> (c.getX() + 5, c.getCentreY() - 1.0f, c.getWidth() - 10, 2.0f);
    g.setColour (blue.withAlpha (0.35f));
    g.fillRoundedRectangle (line.expanded (1.5f), 2.0f);
    g.setColour (blue);
    g.fillRoundedRectangle (line, 1.0f);
}

// ======================= Fader =======================
Fader::Fader (OneVoxProcessor& p, const char* id, Kind k, const String& tip)
    : param (*p.apvts.getParameter (id)),
      att (param, [this] (float) { repaint(); }, nullptr),
      kind (k)
{
    setTooltip (tip);
    att.sendInitialUpdate();
    setMouseCursor (MouseCursor::UpDownResizeCursor);
}

Rectangle<float> Fader::track() const
{
    const float w = kind == Gain ? 22.0f : 12.0f;
    return { getWidth() * 0.5f - w * 0.5f, 11.0f, w, getHeight() - 22.0f };
}

void Fader::paint (Graphics& g)
{
    const auto t = track();
    drawTrack (g, t);
    const auto in = t.reduced (3.0f, 3.0f);
    if (kind == Gate)
        drawMeterBar (g, in.withTrimmedTop (in.getHeight() * (1.0f - meterA)));
    else
    {
        const float mw = (in.getWidth() - 2.0f) * 0.5f;
        drawMeterBar (g, Rectangle<float> (in.getX(), in.getY(), mw, in.getHeight()).withTrimmedTop (in.getHeight() * (1.0f - meterA)));
        drawMeterBar (g, Rectangle<float> (in.getRight() - mw, in.getY(), mw, in.getHeight()).withTrimmedTop (in.getHeight() * (1.0f - meterB)));
    }
    const float y = t.getBottom() - t.getHeight() * norm();
    drawCap (g, Rectangle<float> (34.0f, 22.0f).withCentre ({ t.getCentreX(), y }));
}

void Fader::mouseDown (const MouseEvent&)   { dragStart = norm(); att.beginGesture(); }
void Fader::mouseUp (const MouseEvent&)     { att.endGesture(); }
void Fader::mouseDrag (const MouseEvent& e)
{
    const float sens = e.mods.isShiftDown() || e.mods.isCommandDown() ? 0.2f : 1.0f;
    const float v = jlimit (0.0f, 1.0f, dragStart - sens * (float) e.getDistanceFromDragStartY() / track().getHeight());
    att.setValueAsPartOfGesture (param.convertFrom0to1 (v));
}
void Fader::mouseDoubleClick (const MouseEvent&) { att.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); }
void Fader::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    att.setValueAsCompleteGesture (param.convertFrom0to1 (jlimit (0.0f, 1.0f, norm() + w.deltaY * 0.05f)));
}

// ======================= Comp window =======================
CompWindow::CompWindow (OneVoxProcessor& p)
    : param (*p.apvts.getParameter ("comp")),
      att (param, [this] (float) { repaint(); }, nullptr)
{
    setTooltip ("Comp: drag the line down for more compression. The red block shows how hard it is hitting. "
                "Auto gain is built in, so deeper settings also get louder: trim with Gain.");
    att.sendInitialUpdate();
    setMouseCursor (MouseCursor::UpDownResizeCursor);
}

Rectangle<float> CompWindow::glass() const { return getLocalBounds().toFloat().reduced (9.0f, 11.0f); }

void CompWindow::paint (Graphics& g)
{
    auto w = getLocalBounds().toFloat();
    // bezel
    g.setColour (Colours::white);
    g.fillRoundedRectangle (w.translated (0, 1.0f), 14.0f);
    g.setGradientFill (ColourGradient (Colour (0xff0a1128), 0, 0, navy, 0, w.getHeight(), false));
    g.fillRoundedRectangle (w, 14.0f);
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (w.reduced (0.5f), 14.0f, 1.0f);

    const auto gl = glass();
    Path clip; clip.addRoundedRectangle (gl, 9.0f);
    g.saveState();
    g.reduceClipRegion (clip);
    g.setColour (Colour (0xff0e1a38));
    g.fillRect (gl);
    g.setColour (Colours::white.withAlpha (0.06f));
    for (int d = 6; d < 36; d += 6)
        g.drawHorizontalLine ((int) (gl.getY() + gl.getHeight() * d / 36.0f), gl.getX(), gl.getRight());

    // gain reduction block
    const float grH = gl.getHeight() * jlimit (0.0f, 1.0f, grShown / 36.0f);
    if (grH > 0.5f)
    {
        auto b = gl.withHeight (grH);
        ColourGradient cg (Colour (0xff5e1616), 0, b.getY(), Colour (0xffc2453d), 0, b.getBottom(), false);
        cg.addColour (0.7, Colour (0xff9a2e2e));
        g.setGradientFill (cg);
        g.fillRect (b);
        g.setColour (Colour (0xffff7a6a));
        g.fillRect (b.withTop (b.getBottom() - 2.0f));
        g.setColour (Colour (0x33ff7a6a));
        g.fillRect (b.withTop (b.getBottom()).withHeight (6.0f));
    }
    // glass highlight
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), 0, gl.getY(), Colours::transparentWhite, 0, gl.getY() + gl.getHeight() * 0.4f, false));
    g.fillRect (gl.withHeight (gl.getHeight() * 0.4f));
    g.restoreState();
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (gl, 9.0f, 1.2f);

    // threshold line + pill
    const float th = param.convertFrom0to1 (param.getValue());
    const float y = gl.getY() + gl.getHeight() * (-th / 36.0f);
    g.setGradientFill (ColourGradient (Colours::transparentWhite, w.getX() + 2, 0, Colours::transparentWhite, w.getRight() - 2, 0, false));
    {
        ColourGradient lg (Colours::transparentWhite, w.getX() + 2, 0, Colours::transparentWhite, w.getRight() - 2, 0, false);
        lg.addColour (0.15, Colours::white); lg.addColour (0.85, Colours::white);
        g.setGradientFill (lg);
        g.fillRect (Rectangle<float> (w.getX() + 2, y - 1.0f, w.getWidth() - 4, 2.0f));
        g.setColour (blueLt.withAlpha (0.35f));
        g.fillRect (Rectangle<float> (w.getX() + 8, y - 3.0f, w.getWidth() - 16, 6.0f));
    }
    auto pill = Rectangle<float> (60.0f, 24.0f).withCentre ({ w.getCentreX(), jlimit (gl.getY() + 10.0f, gl.getBottom() - 10.0f, y) });
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (pill.translated (0, 3.0f).expanded (1.0f), 12.0f);
    g.setColour (navy);
    g.fillRoundedRectangle (pill.expanded (2.0f), 14.0f);
    g.setGradientFill (ColourGradient (Colours::white, 0, pill.getY(), Colour (0xffd9dbe2), 0, pill.getBottom(), false));
    g.fillRoundedRectangle (pill, 12.0f);
    g.setColour (navy);
    g.setFont (font (true, 15.0f));
    g.drawText (minusSign (String (th, 1)), pill.translated (0, 1.0f), Justification::centred);
}

void CompWindow::mouseDown (const MouseEvent&) { dragStart = param.getValue(); att.beginGesture(); }
void CompWindow::mouseUp (const MouseEvent&)   { att.endGesture(); }
void CompWindow::mouseDrag (const MouseEvent& e)
{
    const float sens = e.mods.isShiftDown() || e.mods.isCommandDown() ? 0.2f : 1.0f;
    const float v = jlimit (0.0f, 1.0f, dragStart - sens * (float) e.getDistanceFromDragStartY() / glass().getHeight());
    att.setValueAsPartOfGesture (param.convertFrom0to1 (v));
}
void CompWindow::mouseDoubleClick (const MouseEvent&) { att.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); }
void CompWindow::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    att.setValueAsCompleteGesture (param.convertFrom0to1 (jlimit (0.0f, 1.0f, param.getValue() + w.deltaY * 0.04f)));
}

// ======================= Panel =======================
OneVoxPanel::OneVoxPanel (OneVoxProcessor& p)
    : proc (p),
      gate (p, "gate", Fader::Gate, "Gate: mutes noise and breaths between phrases. All the way down is off. "
                                    "The blue bar inside shows your input level: set the fader just above the noise."),
      gain (p, "gain", Fader::Gain, "Gain: final output level. Auto gain makes deeper Comp settings louder, so pull this down to match. "
                                    "The bars inside show the output level (a soft clipper keeps peaks safe)."),
      comp (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (gate);
    addAndMakeVisible (gain);
    addAndMakeVisible (comp);
    setSize (baseW, baseH);
    tips = (bool) proc.apvts.state.getProperty ("tips", true);
    setTips (tips);
    startTimerHz (30);
}

OneVoxPanel::~OneVoxPanel() { tipWindow.reset(); setLookAndFeel (nullptr); }

void OneVoxPanel::setTips (bool on)
{
    tips = on;
    proc.apvts.state.setProperty ("tips", on, nullptr);
    if (on && tipWindow == nullptr) tipWindow = std::make_unique<TooltipWindow> (tipParent != nullptr ? tipParent : this, 500);
    if (! on) tipWindow.reset();
    if (tipWindow != nullptr) tipWindow->setLookAndFeel (&look);
    repaint();
}

void OneVoxPanel::resized()
{
    header    = { 10, 10, 280, 38 };
    abBtn     = { 118, 18, 32, 22 };
    presetBtn = { 153, 18, 52, 22 };
    tipsSw    = { 232, 22, 26, 14 };
    powerBtn  = { 263, 17, 24, 24 };
    cGate = { 12, 58, 72, 318 };
    cComp = { 92, 58, 116, 318 };
    cGain = { 216, 58, 72, 318 };
    gate.setBounds (cGate.toNearestInt().withTrimmedTop (60).withTrimmedBottom (6).reduced (12, 0));
    gain.setBounds (cGain.toNearestInt().withTrimmedTop (60).withTrimmedBottom (6).reduced (12, 0));
    comp.setBounds (cComp.toNearestInt().withTrimmedTop (38).reduced (9, 0).withTrimmedBottom (9));
}

void OneVoxPanel::drawCard (Graphics& g, Rectangle<float> r)
{
    DropShadow (Colours::black.withAlpha (0.22f), 10, { 0, 4 }).drawForRectangle (g, r.toNearestInt());
    ColourGradient cg (Colours::white, r.getX(), r.getY(), Colour (0xffd9d9d4), r.getRight(), r.getBottom(), false);
    cg.addColour (0.4, Colour (0xfff0f0ed));
    g.setGradientFill (cg);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (Colour (0xffcfcfca));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (Colours::white);
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 8, r.getRight() - 8);
}

void OneVoxPanel::drawLed (Graphics& g, Rectangle<float> centreArea, const String& text)
{
    const auto f = font (true, 12.0f);
    const float w = f.getStringWidthFloat (text) + 20.0f;
    auto r = Rectangle<float> (w, 18.0f).withCentre (centreArea.getCentre());
    g.setColour (Colours::white);
    g.fillRoundedRectangle (r.translated (0, 1.0f), 4.0f);
    g.setGradientFill (ColourGradient (Colour (0xff060b1a), 0, r.getY(), Colour (0xff0f1a36), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    g.setFont (f);
    const auto tr = r.translated (0, 1.0f);
    g.setColour (Colour (0x553a7fff)); g.drawText (text, tr.translated (0, 0.6f), Justification::centred);
    g.setColour (Colour (0x665fb0ff)); g.drawText (text, tr.translated (0.6f, 0), Justification::centred);
    g.setColour (led); g.drawText (text, tr, Justification::centred);
}

void OneVoxPanel::drawButton (Graphics& g, Rectangle<float> r, const String& text, bool on)
{
    g.setColour (Colours::black.withAlpha (0.2f));
    g.fillRoundedRectangle (r.translated (0, 1.5f), 6.0f);
    if (on) g.setGradientFill (ColourGradient (blue, 0, r.getY(), navy, 0, r.getBottom(), false));
    else    g.setGradientFill (ColourGradient (Colours::white, 0, r.getY(), Colour (0xffd2d2cd), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? navy : Colour (0xffc4c4bf));
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    g.setColour (on ? Colours::white : Colour (0xff3a4056));
    g.setFont (font (true, 11.5f));
    g.drawText (text, r.translated (0, 1.0f), Justification::centred);
}

void OneVoxPanel::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat();
    // body: lit from the top
    ColourGradient bg (Colours::white, all.getCentreX(), 0, Colour (0xffcfcfca), all.getCentreX(), all.getBottom(), false);
    bg.addColour (0.45, Colour (0xffececea));
    g.setGradientFill (bg);
    g.fillAll();

    // header strip
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.8f), 0, header.getY(), Colour (0xaae6e6e2), 0, header.getBottom(), false));
    g.fillRoundedRectangle (header, 9.0f);
    g.setColour (Colours::black.withAlpha (0.08f));
    g.drawRoundedRectangle (header.reduced (0.5f), 9.0f, 1.0f);

    // logo
    {
        const auto f = font (true, 24.0f);
        const float x = 20.0f, wOne = f.getStringWidthFloat ("ONE");
        auto lr = Rectangle<float> (x, 15.0f, 110.0f, 30.0f);
        g.setFont (f);
        g.setColour (Colours::white); g.drawText ("ONE", lr.translated (0, 1.0f), Justification::centredLeft);
        g.setColour (ink);            g.drawText ("ONE", lr, Justification::centredLeft);
        auto vr = lr.withTrimmedLeft (wOne + 1.0f);
        g.setColour (Colours::black.withAlpha (0.15f)); g.drawText ("VOX", vr.translated (0, 1.5f), Justification::centredLeft);
        g.setGradientFill (ColourGradient (Colour (0xff5b7fd6), 0, vr.getY() + 6, navy, 0, vr.getBottom() - 6, false));
        g.drawText ("VOX", vr, Justification::centredLeft);
    }

    drawButton (g, abBtn, activeSlot == 0 ? "A" : "B", false);
    {
        // show which slot is active: A/B with the active letter highlighted
        g.setGradientFill (ColourGradient (Colours::white, 0, abBtn.getY(), Colour (0xffd2d2cd), 0, abBtn.getBottom(), false));
        g.fillRoundedRectangle (abBtn.reduced (1.0f), 5.0f);
        g.setFont (font (true, 11.5f));
        auto l = abBtn.withWidth (abBtn.getWidth() * 0.5f).translated (2.0f, 1.0f), r = l.translated (abBtn.getWidth() * 0.5f - 4.0f, 0);
        g.setColour (activeSlot == 0 ? blue : Colour (0xffa0a6b8)); g.drawText ("A", l, Justification::centred);
        g.setColour (activeSlot == 1 ? blue : Colour (0xffa0a6b8)); g.drawText ("B", r, Justification::centred);
        g.setColour (Colour (0xffb8bcc8)); g.drawText ("/", abBtn.translated (0, 1.0f), Justification::centred);
    }
    drawButton (g, presetBtn.withTrimmedRight (0), {}, false);
    {
        g.setColour (Colour (0xff3a4056));
        g.setFont (font (true, 11.5f));
        g.drawText ("Preset", presetBtn.withTrimmedRight (17).translated (0, 1.0f), Justification::centredRight);
        Path tri; const float cx = presetBtn.getRight() - 9.0f, cy = presetBtn.getCentreY() + 0.5f;
        tri.addTriangle (cx - 3.5f, cy - 2.0f, cx + 3.5f, cy - 2.0f, cx, cy + 2.5f);
        g.fillPath (tri);
    }

    // tips label + switch
    g.setFont (font (true, 11.0f));
    g.setColour (Colour (0xff8a94ad));
    g.drawText ("Tips", Rectangle<float> (208, 17, 24, 24), Justification::centredLeft);
    g.setGradientFill (tips ? ColourGradient (navy, 0, tipsSw.getY(), blue, 0, tipsSw.getBottom(), false)
                            : ColourGradient (Colour (0xffb5b9c4), 0, tipsSw.getY(), Colour (0xffcfd2da), 0, tipsSw.getBottom(), false));
    g.fillRoundedRectangle (tipsSw, 7.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawRoundedRectangle (tipsSw.reduced (0.5f), 7.0f, 1.0f);
    auto knob = Rectangle<float> (10.0f, 10.0f).withCentre ({ tips ? tipsSw.getRight() - 7.0f : tipsSw.getX() + 7.0f, tipsSw.getCentreY() });
    g.setColour (Colours::white); g.fillEllipse (knob);

    // power
    const bool on = proc.apvts.getRawParameterValue ("bypass")->load() < 0.5f;
    drawButton (g, powerBtn, {}, on);
    {
        const auto c = powerBtn.getCentre();
        Path pw; pw.addCentredArc (c.x, c.y + 0.5f, 6.0f, 6.0f, 0, 0.75f, MathConstants<float>::twoPi - 0.75f, true);
        g.setColour (on ? Colours::white : Colour (0xff6c7390));
        g.strokePath (pw, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        g.drawLine (c.x, c.y - 7.0f, c.x, c.y - 1.0f, 1.8f);
    }

    // cards
    for (auto r : { cGate, cComp, cGain }) drawCard (g, r);
    drawLed (g, cGate.withHeight (38).withTrimmedTop (2), "GATE");
    drawLed (g, cComp.withHeight (38).withTrimmedTop (2), "COMP");
    drawLed (g, cGain.withHeight (38).withTrimmedTop (2), "GAIN");

    // values
    auto val = [&] (Rectangle<float> card, const String& s)
    {
        auto r = card.withTrimmedTop (34).withHeight (26);
        g.setFont (font (true, 21.0f));
        g.setColour (Colours::white); g.drawText (s, r.translated (0, 1.0f), Justification::centred);
        g.setColour (ink);            g.drawText (s, r, Justification::centred);
    };
    const float gv = proc.apvts.getRawParameterValue ("gate")->load();
    val (cGate, gv <= OneVoxProcessor::gateOff + 0.05f ? String::fromUTF8 ("\xe2\x88\x92\xe2\x88\x9e") : minusSign (String (roundToInt (gv))));
    val (cGain, minusSign (String (proc.apvts.getRawParameterValue ("gain")->load(), 1)));

    // credits
    g.setFont (font (false, 10.5f));
    auto cr = Rectangle<float> (0, 382, (float) baseW, 15);
    AttributedString a;
    a.setJustification (Justification::centred);
    a.append ("Developed by ", font (false, 10.5f), dim);
    a.append ("Ewin", font (true, 10.5f), navy);
    a.draw (g, cr);
    g.setColour (dim);
    g.drawText ("Made with Claude, inspired by Waves Renaissance Vox", cr.translated (0, 14), Justification::centred);
}

void OneVoxPanel::paintOverChildren (Graphics& g)
{
    if (proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f)
    {
        g.setColour (Colour (0x66e8e8e4));
        for (auto r : { cGate, cComp, cGain }) g.fillRoundedRectangle (r, 10.0f);
    }
}

void OneVoxPanel::setParam (const char* id, float plain)
{
    if (auto* prm = proc.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
}

void OneVoxPanel::toggleAB()
{
    const char* ids[] = { "gate", "comp", "gain" };
    for (int i = 0; i < 3; ++i) slot[activeSlot][(size_t) i] = proc.apvts.getRawParameterValue (ids[i])->load();
    slotUsed[activeSlot] = true;
    activeSlot = 1 - activeSlot;
    if (slotUsed[activeSlot])
        for (int i = 0; i < 3; ++i) setParam (ids[i], slot[activeSlot][(size_t) i]);
    repaint();
}

void OneVoxPanel::showPresets()
{
    struct P { const char* name; float gate, comp, gain; };
    static const P presets[] = {
        { "Default",        OneVoxProcessor::gateOff, -10.0f,  0.0f },
        { "Gentle Polish",  OneVoxProcessor::gateOff,  -6.0f,  0.0f },
        { "Pop Lead",       -60.0f,                   -16.0f, -3.0f },
        { "Rap / Spoken",   -55.0f,                   -20.0f, -4.0f },
        { "Live Mic",       -48.0f,                   -14.0f, -2.5f },
        { "Heavy Glue",     -60.0f,                   -28.0f, -7.0f },
    };
    PopupMenu m;
    m.setLookAndFeel (&look);
    for (int i = 0; i < (int) std::size (presets); ++i) m.addItem (i + 1, presets[i].name);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (
                         localAreaToGlobal (presetBtn.toNearestInt())),
                     [this] (int r)
                     {
                         if (r <= 0) return;
                         const auto& p = presets[r - 1];
                         setParam ("gate", p.gate); setParam ("comp", p.comp); setParam ("gain", p.gain);
                         repaint();
                     });
}

void OneVoxPanel::mouseDown (const MouseEvent& e)
{
    const auto pos = e.position;
    if (abBtn.contains (pos)) toggleAB();
    else if (presetBtn.contains (pos)) showPresets();
    else if (tipsSw.expanded (4.0f).contains (pos) || Rectangle<float> (208, 17, 24, 24).contains (pos)) setTips (! tips);
    else if (powerBtn.contains (pos))
    {
        auto* b = proc.apvts.getParameter ("bypass");
        b->setValueNotifyingHost (b->getValue() > 0.5f ? 0.0f : 1.0f);
        repaint();
    }
}

String OneVoxPanel::getTooltip()
{
    const auto pos = getMouseXYRelative().toFloat();
    if (abBtn.contains (pos))     return "A/B: compare two settings. Click to switch; each side remembers its own Gate, Comp and Gain.";
    if (presetBtn.contains (pos)) return "Preset: quick starting points for common vocal styles.";
    if (tipsSw.expanded (4.0f).contains (pos) || Rectangle<float> (208, 17, 24, 24).contains (pos))
        return "Tips: turn these pop-up explanations on or off.";
    if (powerBtn.contains (pos))  return "Power: turns OneVox on or off (bypass).";
    return {};
}

void OneVoxPanel::timerCallback()
{
    auto ease = [] (float& shown, float target, float up, float down) { shown += (target - shown) * (target > shown ? up : down); };
    // gate meter uses the gate fader's own dB scale so input and threshold line up
    const float inN = jlimit (0.0f, 1.0f, (proc.inDb.load() - OneVoxProcessor::gateOff) / -OneVoxProcessor::gateOff);
    auto outN = [] (float db) { return jlimit (0.0f, 1.0f, (db + 48.0f) / 54.0f); };
    ease (inShown, inN, 0.6f, 0.25f);
    ease (oLShown, outN (proc.outL.load()), 0.6f, 0.25f);
    ease (oRShown, outN (proc.outR.load()), 0.6f, 0.25f);
    ease (comp.grShown, proc.grDb.load(), 0.6f, 0.3f);
    gate.meterA = inShown;
    gain.meterA = oLShown; gain.meterB = oRShown;
    gate.repaint(); gain.repaint(); comp.repaint();
    repaint (cGate.withHeight (60).toNearestInt());
    repaint (cGain.withHeight (60).toNearestInt());
}

// ======================= Resizable editor =======================
OneVoxEditor::OneVoxEditor (OneVoxProcessor& p) : AudioProcessorEditor (&p), proc (p), panel (p)
{
    const int w = jlimit (baseW * 8 / 10, baseW * 3, (int) proc.apvts.state.getProperty ("uiWidth", baseW));
    addAndMakeVisible (panel);
    panel.setTipParent (this);
    setResizable (true, true);
    setResizeLimits (baseW * 8 / 10, baseH * 8 / 10, baseW * 3, baseH * 3);
    getConstrainer()->setFixedAspectRatio ((double) baseW / baseH);
    setSize (w, roundToInt (w * (double) baseH / baseW));
}

void OneVoxEditor::resized()
{
    panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) baseW));
    proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}
