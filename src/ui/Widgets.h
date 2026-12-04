// Knob, segmented switch, LED, button, tubes, meters. Every size and position comes from Layout.h.
#pragma once
#include "Look.h"
#include "../Parameters.h"
#include "blackcat/Display.h"

namespace bc::ui
{
using namespace juce;

// ---------------------------------------------------------------- Knob
class Knob : public Component, public SettableTooltipClient
{
public:
    Knob (Ctx& c, const layout::KnobL& d, std::function<bool()> x2 = nullptr) : ctx (c), def (d), x2fn (std::move (x2))
    {
        param = ctx.P (d.key); meta = par::find (d.key);
        att = std::make_unique<ParameterAttachment> (*param, [this] (float) { repaint(); });
        setTooltip (String::fromUTF8 (d.tip));
        setBounds (ri (d.wrap));
        isBand = (d.key[0] == 'b' || d.key[0] == 'c') && d.key[1] >= '1' && d.key[1] <= '3' && d.key[2] == 'g';
        isFreq = meta && meta->logScale;
        setRepaintsOnMouseActivity (false);
    }
    String getTooltip() override { return ctx.tips ? SettableTooltipClient::getTooltip() : String(); }

    float value() const { return param->convertFrom0to1 (param->getValue()); }
    std::pair<float, float> range() const
    {
        if (isBand) { const float R = (x2fn && x2fn()) ? 16.f : 8.f; return def.key[0] == 'b' ? std::pair<float, float> { 0.f, R } : std::pair<float, float> { -R, 0.f }; }
        return { meta->mn, meta->mx };
    }
    float tOf (float v) const
    {
        auto r = range();
        if (isFreq) return jlimit (0.f, 1.f, std::log (jmax (v, r.first) / r.first) / std::log (r.second / r.first));
        return jlimit (0.f, 1.f, (v - r.first) / (r.second - r.first));
    }
    float vOf (float t) const
    {
        auto r = range(); float v = isFreq ? r.first * std::pow (r.second / r.first, t) : r.first + t * (r.second - r.first);
        const float q = meta->dec == 0 ? 1.f : (meta->dec == 1 ? 0.1f : 0.01f);
        return jlimit (meta->mn, meta->mx, std::round (v / q) * q);
    }
    String text() const
    {
        const float v = value();
        const String u (meta->unit);
        if (u == "Hz") return v >= 1000 ? String (v / 1000.f, v >= 10000 ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz";
        auto r = range(); const bool bip = r.first < 0 && r.second > 0;
        return (bip && v > 0 ? "+" : "") + String (v, meta->dec) + u;
    }
    Colour accent() const
    {
        const auto& t = ctx.th(); const String k (def.key);
        if (k == "tri") return t.tri; if (k == "sat") return t.sat; if (k == "turbo" || k == "mid" || k == "side" || k == "bass") return t.turbo;
        if (k[0] == 'c' || k == "hp" || k == "lp" || k == "esat" || k == "eout") return t.acc2;
        return t.acc;
    }
    void paint (Graphics& g) override
    {
        const auto& t = ctx.th(); const auto o = Point<float> (def.wrap.x, def.wrap.y);
        auto lb = rf (def.lb).translated (-o.x, -o.y).expanded (14, 1);
        drawText (g, String::fromUTF8 (def.label).toUpperCase(), lb, fCond (10.f, 0.08f), t.dim);
        const float sz = def.dial.w, cx = def.dial.x - o.x + sz / 2, cy = def.dial.y - o.y + sz / 2, rr = sz / 2 - 4, bodyR = rr - 6;
        auto arc = [&] (float a1, float a2) { Path p; p.addCentredArc (cx, cy, rr, rr, 0.f, degreesToRadians (a1), degreesToRadians (a2), true); return p; };
        const PathStrokeType st (3.f, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour (t.trk); g.strokePath (arc (-135, 135), st);
        const float v = jlimit (std::get<0> (range()) < std::get<1> (range()) ? range().first : range().second, jmax (range().first, range().second), value());
        const float tt = tOf (v); auto r = range(); const bool bip = ! isFreq && r.first < 0 && r.second > 0; const float t0 = bip ? tOf (0.f) : 0.f;
        const float a = -135.f + 270.f * tt, a0 = -135.f + 270.f * t0;
        if (std::abs (a - a0) > 0.5f) { g.setColour (accent()); g.strokePath (arc (jmin (a, a0), jmax (a, a0)), st); }
        g.setColour (t.body); g.fillEllipse (cx - bodyR, cy - bodyR, bodyR * 2, bodyR * 2);
        g.setColour (t.edge); g.drawEllipse (cx - bodyR, cy - bodyR, bodyR * 2, bodyR * 2, 1.f);
        const float ar = degreesToRadians (a);
        g.setColour (t.txt); g.drawLine (cx + std::sin (ar) * bodyR * 0.35f, cy - std::cos (ar) * bodyR * 0.35f, cx + std::sin (ar) * (bodyR - 1), cy - std::cos (ar) * (bodyR - 1), 2.f);
        drawText (g, text(), rf (def.rd).translated (-o.x, -o.y).expanded (16, 1), fMono (11.f), t.txt);
    }
    void mouseDown (const MouseEvent&) override { t0 = tOf (value()); att->beginGesture(); }
    void mouseDrag (const MouseEvent& e) override
    {
        const float nt = jlimit (0.f, 1.f, t0 - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.f : 170.f));
        att->setValueAsPartOfGesture (vOf (nt));
    }
    void mouseUp (const MouseEvent&) override { att->endGesture(); }
    void mouseDoubleClick (const MouseEvent&) override { att->setValueAsCompleteGesture (meta->def); }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const float d = (w.deltaY > 0 ? 1.f : (w.deltaY < 0 ? -1.f : 0.f)) / (e.mods.isShiftDown() ? 200.f : 50.f);
        att->setValueAsCompleteGesture (vOf (jlimit (0.f, 1.f, tOf (value()) + d)));
    }
    bool hitTest (int x, int y) override { return def.dial.w > 0 && Rectangle<float> (0, 0, (float) getWidth(), (float) getHeight()).contains ((float) x, (float) y); }
    Ctx& ctx; const layout::KnobL& def; std::function<bool()> x2fn;
    RangedAudioParameter* param = nullptr; const par::Def* meta = nullptr; std::unique_ptr<ParameterAttachment> att;
    bool isBand = false, isFreq = false; float t0 = 0;
};

// ---------------------------------------------------------------- Segmented switch (choice parameter)
class Seg : public Component, public SettableTooltipClient
{
public:
    Seg (Ctx& c, const layout::SegL& d, Colour (Theme::*accent), std::function<void()> onChange = nullptr) : ctx (c), def (d), acc (accent), cb (std::move (onChange))
    {
        labels = StringArray::fromTokens (String::fromUTF8 (d.labels), "|", ""); param = ctx.P (d.key);
        att = std::make_unique<ParameterAttachment> (*param, [this] (float) { repaint(); if (cb) cb(); });
        setTooltip (String::fromUTF8 (d.tip)); setBounds (ri (d.r));
    }
    String getTooltip() override { return ctx.tips ? SettableTooltipClient::getTooltip() : String(); }
    int current() const { return roundToInt (param->convertFrom0to1 (param->getValue())); }
    void paint (Graphics& g) override
    {
        const auto& t = ctx.th(); auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (t.pnl2); g.fillRoundedRectangle (r, 4.f);
        const int n = labels.size(); const float w = r.getWidth() / n;
        {
            Graphics::ScopedSaveState ss (g); Path clip; clip.addRoundedRectangle (r, 4.f); g.reduceClipRegion (clip);
            for (int i = 0; i < n; ++i)
            {
                auto b = Rectangle<float> (r.getX() + i * w, r.getY(), w, r.getHeight());
                const bool on = i == current();
                if (on) { g.setColour (t.*acc); g.fillRect (b); }
                drawText (g, labels[i], b, fCond (n > 3 ? 11.f : 12.f, n > 3 ? 0.f : 0.03f), on ? t.ink : (hover == i ? t.txt : t.dim));
            }
        }
        g.setColour (t.edge); g.drawRoundedRectangle (r, 4.f, 1.f);
    }
    int at (Point<int> p) const { return jlimit (0, labels.size() - 1, (int) (p.x / ((float) getWidth() / labels.size()))); }
    void mouseDown (const MouseEvent& e) override { att->setValueAsCompleteGesture ((float) at (e.getPosition())); }
    void mouseMove (const MouseEvent& e) override { const int h = at (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const MouseEvent&) override { hover = -1; repaint(); }
    Ctx& ctx; const layout::SegL& def; Colour (Theme::*acc); std::function<void()> cb;
    StringArray labels; RangedAudioParameter* param = nullptr; std::unique_ptr<ParameterAttachment> att; int hover = -1;
};

// ---------------------------------------------------------------- LED (bool parameter)
class Led : public Component, public SettableTooltipClient
{
public:
    Led (Ctx& c, const char* id, Colour (Theme::*accent), const String& tip, int size = 18) : ctx (c), acc (accent)
    {
        param = ctx.P (id); att = std::make_unique<ParameterAttachment> (*param, [this] (float) { repaint(); });
        setTooltip (tip); setSize (size, size);
    }
    String getTooltip() override { return ctx.tips ? SettableTooltipClient::getTooltip() : String(); }
    bool on() const { return param->getValue() > 0.5f; }
    void paint (Graphics& g) override
    {
        const auto& t = ctx.th(); auto r = getLocalBounds().toFloat().reduced (1.f);
        if (on())
        {
            for (int i = 3; i >= 1; --i) { g.setColour ((t.*acc).withAlpha (0.10f)); g.fillEllipse (r.expanded ((float) i * 1.6f)); }
            g.setColour (t.*acc);
        }
        else g.setColour (t.edge);
        g.fillEllipse (r); g.setColour (Colours::black); g.drawEllipse (r, 1.f);
    }
    void mouseDown (const MouseEvent&) override { att->setValueAsCompleteGesture (on() ? 0.f : 1.f); }
    Ctx& ctx; Colour (Theme::*acc); RangedAudioParameter* param = nullptr; std::unique_ptr<ParameterAttachment> att;
};

// ---------------------------------------------------------------- Header button
class HeaderButton : public Component, public SettableTooltipClient
{
public:
    HeaderButton (Ctx& c, const String& text, const layout::R& r, std::function<void()> click, const String& tip = {}, bool big = false) : ctx (c), label (text), cb (std::move (click)), large (big)
    {
        setBounds (ri (r)); if (tip.isNotEmpty()) setTooltip (tip);
    }
    String getTooltip() override { return ctx.tips ? SettableTooltipClient::getTooltip() : String(); }
    void setText (const String& t) { label = t; repaint(); }
    void paint (Graphics& g) override
    {
        const auto& t = ctx.th(); auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (t.pnl); g.fillRoundedRectangle (r, 4.f);
        g.setColour (hover ? t.acc : t.edge); g.drawRoundedRectangle (r, 4.f, 1.f);
        drawText (g, label, r, large ? fCond (18.f) : fCond (12.f, 0.06f), t.txt);
    }
    void mouseEnter (const MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const MouseEvent&) override { hover = false; repaint(); }
    void mouseUp (const MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && cb) cb(); }
    Ctx& ctx; String label; std::function<void()> cb; bool large = false, hover = false;
};

// ---------------------------------------------------------------- Level meter (dB scale, three zones)
class Meter : public Component
{
public:
    Meter (Ctx& c, const String& n, std::atomic<float>* l, std::atomic<float>* r) : ctx (c), name (n), pl (l), pr (r) {}
    void tick()
    {
        auto step = [] (std::atomic<float>* a, float& lv, float& pk) {
            const float peak = a->exchange (0.f);
            const float db = peak > 1e-6f ? 20.f * std::log10 (peak) : -90.f;
            lv = db > lv ? db : jmax (db, lv - 1.4f);
            pk = jmax (lv, pk - 0.35f);
        };
        step (pl, l, pkl); step (pr, r, pkr); repaint();
    }
    String channelText;
    void paint (Graphics& g) override
    {
        const auto& t = ctx.th();
        drawText (g, name, Rectangle<float> (0, 0, (float) getWidth(), 11), fCond (11.f, 0.12f), t.dim);
        const float top = 14.f + 10.f, bot = top + 124.f; auto Y = [&] (float db) { return top + (6.f - jlimit (-60.f, 6.f, db)) / 66.f * (bot - top); };
        auto bar = [&] (float x, float lv, float pk) {
            g.setColour (Colours::black); g.fillRect (x, top, 16.f, bot - top);
            if (lv > -60.f) { g.setColour (meterBlue); const float y = Y (jmin (lv, -12.f)); g.fillRect (x, y, 16.f, Y (-60.f) - y); }
            if (lv > -12.f) { g.setColour (meterPurple); const float y = Y (jmin (lv, 0.f)); g.fillRect (x, y, 16.f, Y (-12.f) - y); }
            if (lv > 0.f) { g.setColour (meterPink); const float y = Y (lv); g.fillRect (x, y, 16.f, Y (0.f) - y); }
            g.setColour (pk >= 0.f ? meterPink : (pk >= -12.f ? meterPurple : meterBlue)); g.fillRect (x, Y (pk), 16.f, 2.f);
        };
        bar (4.f, l, pkl); bar (24.f, r, pkr);
        for (int db : { 6, 0, -12, -24, -36, -48, -60 })
        {
            g.setColour (t.dim); g.drawLine (42.f, Y ((float) db), 47.f, Y ((float) db), 1.f);
            drawText (g, (db > 0 ? "+" : "") + String (db), Rectangle<float> (50.f, Y ((float) db) - 6.f, 22.f, 12.f), fMonoL (9.f), t.dim, Justification::centredLeft);
        }
        const float pk = jmax (pkl, pkr);
        drawText (g, pk <= -60.f ? String ("-inf") : String (pk, 1), Rectangle<float> (0, bot + 4.f, (float) getWidth(), 12.f), fMono (10.f), pk >= 0.f ? meterPink : (pk >= -12.f ? meterPurple : meterBlue));
        drawText (g, channelText, Rectangle<float> (0, bot + 17.f, (float) getWidth(), 12.f), fCond (10.f, 0.1f), t.dim);
    }
    Ctx& ctx; String name; std::atomic<float>* pl; std::atomic<float>* pr; float l = -90, r = -90, pkl = -90, pkr = -90;
};

// ---------------------------------------------------------------- Glowing tubes (same shapes as the mockup, viewBox 100 x 130)
class TubeGlass : public Component, public SettableTooltipClient
{
public:
    TubeGlass (Ctx& c, char kindChar) : ctx (c), kind (kindChar) { setInterceptsMouseClicks (true, false); }
    void setGlow (float v) { if (std::abs (v - glow) > 0.003f) { glow = v; repaint(); } }
    void paint (Graphics& g) override
    {
        const auto& t = ctx.th(); const Colour col = kind == 'P' ? t.acc : (kind == 'T' ? t.tri : t.sat);
        g.addTransform (AffineTransform::scale ((float) getWidth() / 100.f, (float) getHeight() / 130.f));
        Path shell; shell.startNewSubPath (18, 118); shell.lineTo (18, 46); shell.quadraticTo (18, 6, 50, 6); shell.quadraticTo (82, 6, 82, 46); shell.lineTo (82, 118); shell.closeSubPath();
        g.setColour (Colour (0xff0d0d0f)); g.fillPath (shell);
        g.setGradientFill (ColourGradient (col.withAlpha (glow * 0.55f), 50.f, 80.f, col.withAlpha (0.f), 50.f, 80.f + 78.f, true)); g.fillPath (shell);
        g.setColour (t.edge); g.strokePath (shell, PathStrokeType (2.f));
        g.setColour (Colour (0xff26262b)); g.fillRoundedRectangle (14.f, 118.f, 72.f, 8.f, 2.f);
        const PathStrokeType thin (1.5f, PathStrokeType::mitered); g.setColour (t.glass);
        auto fil = [&] (float x, float y1, float y2) {
            g.setColour (col.withAlpha (jlimit (0.f, 1.f, glow) * 0.35f)); g.drawLine (x, y1, x, y2, 7.f);
            g.setColour (col.withAlpha (jlimit (0.f, 1.f, glow))); g.drawLine (x, y1, x, y2, 2.f);
        };
        if (kind == 'P')
        {
            g.setColour (t.glass); g.drawRoundedRectangle (34.f, 34.f, 32.f, 70.f, 3.f, 1.5f);
            for (float y : { 52.f, 68.f, 84.f }) for (float x = 30.f; x < 70.f; x += 6.f) g.drawLine (x, y, jmin (x + 3.f, 70.f), y, 1.5f);
            fil (50.f, 40.f, 98.f);
        }
        else if (kind == 'T')
        {
            g.setColour (t.glass); g.drawRoundedRectangle (34.f, 34.f, 32.f, 70.f, 3.f, 1.5f);
            Path z; z.startNewSubPath (40, 46); for (auto pt : { Point<float> (60, 54), { 40, 62 }, { 60, 70 }, { 40, 78 }, { 60, 86 }, { 40, 94 } }) z.lineTo (pt);
            g.strokePath (z, thin); fil (50.f, 40.f, 98.f);
        }
        else
        {
            g.setColour (t.glass); g.drawRoundedRectangle (27.f, 42.f, 19.f, 58.f, 3.f, 1.5f); g.drawRoundedRectangle (54.f, 42.f, 19.f, 58.f, 3.f, 1.5f);
            fil (36.5f, 48.f, 94.f); fil (63.5f, 48.f, 94.f);
        }
    }
    Ctx& ctx; char kind; float glow = 0.1f;
};

// ---------------------------------------------------------------- Tube display: transfer curve and harmonics
class TubeScope : public Component, public SettableTooltipClient
{
public:
    TubeScope (Ctx& c) : ctx (c) { setTooltip ("Left: how loud the sound comes out for each input level. The dashed line is a straight wire. Right: how loud each harmonic is, compared with the main note. Orange is even (warm), amber is odd (bite)"); }
    String getTooltip() override { return ctx.tips ? SettableTooltipClient::getTooltip() : String(); }
    void setParams (const bc::Params& np) { p = np; repaint(); }
    void paint (Graphics& g) override
    {
        const auto& t = ctx.th(); const float W = 440.f, H = 170.f;
        g.setColour (t.bg); g.fillRoundedRectangle (0, 0, W, H, 6.f);
        bc::Params q = p; if (! q.tubeOn) { q.pent = q.tri = 0; q.satOn = 0; }
        const float x0 = 40, y0 = 24, pw = std::round (W * 0.4f), ph = H - 24 - 30;
        auto xd = [&] (float db) { return x0 + (db + 48.f) / 48.f * pw; };
        auto yd = [&] (float db) { return y0 + (12.f - jlimit (-48.f, 12.f, db)) / 60.f * ph; };
        auto ln = [&] (float a, float b, float c2, float d2) { g.setColour (t.line); g.drawLine (a, b, c2, d2, 1.f); };
        for (int db : { -48, -36, -24, -12, 0 }) { ln (xd ((float) db), y0, xd ((float) db), y0 + ph); drawText (g, String (db), { xd ((float) db) - 15, y0 + ph + 3, 30, 12 }, fMonoL (9.f), t.dim); }
        for (int db : { 12, 0, -12, -24, -36, -48 }) { ln (x0, yd ((float) db), x0 + pw, yd ((float) db)); drawText (g, (db > 0 ? "+" : "") + String (db), { x0 - 36, yd ((float) db) - 6, 31, 12 }, fMonoL (9.f), t.dim, Justification::centredRight); }
        { Path d; d.startNewSubPath (xd (-48), yd (-48)); d.lineTo (xd (0), yd (0)); Path dash; const float dl[] = { 4.f, 4.f }; PathStrokeType (1.f).createDashedStroke (dash, d, dl, 2); g.setColour (t.dim); g.fillPath (dash); }
        Path cv; for (int i = 0; i <= 48; ++i) { const float xdb = -48.f + (float) i, o = (float) bc::tubeCurveDb (q, xdb); if (i == 0) cv.startNewSubPath (xd (xdb), yd (o)); else cv.lineTo (xd (xdb), yd (o)); }
        g.setColour (t.txt); g.strokePath (cv, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
        const float opo = (float) bc::tubeCurveDb (q, -12.0);
        g.setColour (t.txt); g.fillEllipse (xd (-12) - 4.5f, yd (opo) - 4.5f, 9.f, 9.f); g.setColour (t.bg); g.drawEllipse (xd (-12) - 4.5f, yd (opo) - 4.5f, 9.f, 9.f, 1.5f);
        const float hx0 = std::round (W * 0.5f) + 36, hw = W - hx0 - 12; auto hy = [&] (float db) { return y0 + (0.f - jlimit (-80.f, 0.f, db)) / 80.f * ph; };
        for (int db : { 0, -20, -40, -60, -80 }) { ln (hx0, hy ((float) db), hx0 + hw, hy ((float) db)); drawText (g, String (db), { hx0 - 36, hy ((float) db) - 6, 31, 12 }, fMonoL (9.f), t.dim, Justification::centredRight); }
        double hd[8]; bc::tubeHarmonicsDb (q, -12.0, hd); const float bw = hw / 8;
        for (int k = 2; k <= 9; ++k)
        {
            const float top = hy ((float) hd[k - 2]), base = hy (-80.f), bx = hx0 + (float) (k - 2) * bw + bw * 0.2f;
            g.setColour (k % 2 == 0 ? t.tri : t.acc); g.fillRect (bx, top, bw * 0.6f, jmax (0.f, base - top));
            drawText (g, "H" + String (k), { bx - 4, y0 + ph + 3, bw * 0.6f + 8, 12 }, fMonoL (9.f), t.dim);
        }
        drawText (g, "TRANSFER, dB", { x0, 5, 120, 14 }, fCond (11.f, 0.11f), t.txt, Justification::centredLeft);
        drawText (g, "HARMONICS", { hx0, 5, 100, 14 }, fCond (11.f, 0.11f), t.txt, Justification::centredLeft);
        g.setColour (t.tri); g.fillRect (W - 96, 8.f, 8.f, 8.f); drawText (g, "even", { W - 85, 5, 34, 14 }, fMonoL (9.f), t.dim, Justification::centredLeft);
        g.setColour (t.acc); g.fillRect (W - 54, 8.f, 8.f, 8.f); drawText (g, "odd", { W - 43, 5, 34, 14 }, fMonoL (9.f), t.dim, Justification::centredLeft);
    }
    Ctx& ctx; bc::Params p;
};

// ---------------------------------------------------------------- EQ display with draggable nodes
class EqScope : public Component, public SettableTooltipClient
{
public:
    static constexpr float EL = 34, ET = 10, ER = 428, EB = 180, EZ = (ET + EB) / 2, EDB = 18;
    EqScope (Ctx& c, std::function<void (int)> select, std::function<int()> selected, double rate) : ctx (c), sel (std::move (select)), cur (std::move (selected)), fs (rate)
    { setTooltip ("The EQ curve you hear. Drag a dot to move a band: left and right is frequency, up and down is gain. B dots boost through the tubes, C dots cut cleanly"); }
    String getTooltip() override { return ctx.tips ? SettableTooltipClient::getTooltip() : String(); }
    void setParams (const bc::Params& np) { p = np; repaint(); }
    static float fx (float f) { return EL + (ER - EL) * std::log10 (f / 20.f) / 3.f; }
    static float gy (float g) { return EZ - (jlimit (-EDB, EDB, g) / EDB) * (EZ - ET); }
    void paint (Graphics& g) override
    {
        const auto& t = ctx.th();
        g.setColour (t.bg); g.fillRoundedRectangle (0, 0, 440, 200, 6.f);
        const int fr[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 }; const char* fl[] = { "20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k" };
        for (int i = 0; i < 10; ++i) { g.setColour (t.line); g.drawLine (fx ((float) fr[i]), ET, fx ((float) fr[i]), EB, 1.f); drawText (g, fl[i], { fx ((float) fr[i]) - 15, 194.f - 12, 30, 12 }, fMonoL (9.f), t.dim); }
        for (int db : { 18, 12, 6, 0, -6, -12, -18 }) { g.setColour (db == 0 ? t.edge : t.line); g.drawLine (EL, gy ((float) db), ER, gy ((float) db), db == 0 ? 1.5f : 1.f); drawText (g, (db > 0 ? "+" : "") + String (db), { EL - 34, gy ((float) db) - 6, 30, 12 }, fMonoL (9.f), t.dim, Justification::centredRight); }
        Path d; const int N = 180;
        for (int i = 0; i < N; ++i) { const float f = 20.f * std::pow (1000.f, (float) i / (N - 1)); const float y = gy ((float) bc::eqResponseDb (p, fs, f)); if (i == 0) d.startNewSubPath (fx (f), y); else d.lineTo (fx (f), y); }
        Path fill (d); fill.lineTo (ER, EZ); fill.lineTo (EL, EZ); fill.closeSubPath();
        g.setColour (t.acc.withAlpha (0.10f)); g.fillPath (fill);
        g.setColour (t.txt.withAlpha (p.eqOn ? 1.f : 0.35f)); g.strokePath (d, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
        auto mark = [&] (float hz, const char* s) { g.setColour (t.dim); g.drawLine (fx (hz), ET, fx (hz), EB, 1.f); drawText (g, s, { fx (hz) - 10, ET, 20, 9 }, fMonoL (9.f), t.txt); };
        if (p.hp > 20.5f) mark (p.hp, "HP");
        if (p.lp < 19900.f) mark (p.lp, "LP");
        static const char* names[] = { "B1", "B2", "B3", "C1", "C2", "C3" };
        for (int i = 0; i < 6; ++i)
        {
            const float cx = fx (p.f[i]), cy = gy (p.g[i]); const Colour col = i < 3 ? t.acc : t.acc2;
            if (cur() == i) { g.setColour (t.txt); g.drawEllipse (cx - 12, cy - 12, 24, 24, 1.5f); }
            g.setColour (col.withAlpha (p.on[i] ? 1.f : 0.35f)); g.fillEllipse (cx - 8, cy - 8, 16, 16); g.setColour (t.bg); g.drawEllipse (cx - 8, cy - 8, 16, 16, 1.5f);
            drawText (g, names[i], { cx - 9, cy - 5, 18, 10 }, fMono (8.f), Colour (0xff0b0b0d));
        }
    }
    int nodeAt (Point<float> pt) const
    {
        int best = -1; float bd = 14.f * 14.f;
        for (int i = 0; i < 6; ++i) { const float dx = pt.x - fx (p.f[i]), dy = pt.y - gy (p.g[i]), d2 = dx * dx + dy * dy; if (d2 <= bd) { bd = d2; best = i; } }
        return best;
    }
    void mouseDown (const MouseEvent& e) override
    {
        drag = nodeAt (e.position); if (drag < 0) return;
        sel (drag); fa = std::make_unique<ParameterAttachment> (*ctx.P (idOf (drag, 'f').toRawUTF8()), [] (float) {}); ga = std::make_unique<ParameterAttachment> (*ctx.P (idOf (drag, 'g').toRawUTF8()), [] (float) {});
        fa->beginGesture(); ga->beginGesture();
    }
    static String idOf (int i, char what) { return String (i < 3 ? "b" : "c") + String (i % 3 + 1) + String::charToString (what); }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag < 0) return;
        const float f = jlimit (20.f, 20000.f, 20.f * std::pow (10.f, 3.f * (e.position.x - EL) / (ER - EL)));
        const float R = p.x2 ? 16.f : 8.f; const float lo = drag < 3 ? 0.f : -R, hi = drag < 3 ? R : 0.f;
        const float g = jlimit (lo, hi, (EZ - e.position.y) / (EZ - ET) * EDB);
        fa->setValueAsPartOfGesture (std::round (f)); ga->setValueAsPartOfGesture (std::round (g * 10.f) / 10.f);
    }
    void mouseUp (const MouseEvent&) override { if (drag >= 0) { fa->endGesture(); ga->endGesture(); fa.reset(); ga.reset(); } drag = -1; }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const int n = nodeAt (e.position); if (n < 0) return; sel (n);
        for (char w : { 'f', 'g' }) { auto* pp = ctx.P (idOf (n, w).toRawUTF8()); auto* d = par::find (idOf (n, w)); pp->beginChangeGesture(); pp->setValueNotifyingHost (pp->convertTo0to1 (d->def)); pp->endChangeGesture(); }
    }
    Ctx& ctx; std::function<void (int)> sel; std::function<int()> cur; double fs; bc::Params p; int drag = -1;
    std::unique_ptr<ParameterAttachment> fa, ga;
};
}  // namespace bc::ui
