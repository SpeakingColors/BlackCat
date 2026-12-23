#include "PluginEditor.h"
#include "ui/Studio87Link.h"
using namespace bc::ui;
namespace L = bc::layout;
using juce::Graphics; using juce::String; using juce::Colour; using juce::Rectangle; using juce::Justification;

static const char* kVersion = "1.0.2";

// ====================================================================== wood and window
static void paintWood (Graphics& g, Rectangle<float> r, bool left)
{
    // The walnut wood from cat-ui (Pawphet-800 look): one JPEG per side, stretched to the cheek, thin black edge.
    // Files in assets/wood are copied from cat-ui by tools/sync_wood.sh.
    static const Image imgL = juce::ImageFileFormat::loadFrom (BinaryData::woodleft_jpg, (size_t) BinaryData::woodleft_jpgSize);
    static const Image imgR = juce::ImageFileFormat::loadFrom (BinaryData::woodright_jpg, (size_t) BinaryData::woodright_jpgSize);
    const Image& img = left ? imgL : imgR;
    if (img.isValid()) g.drawImage (img, r, juce::RectanglePlacement::stretchToFit);
    else { g.setColour (Colour (0xff5a3419)); g.fillRect (r); }
    g.setColour (Colours::black.withAlpha (0.6f)); g.drawRect (r, 1.f);
}

void BlackCatEditor::Content::paint (Graphics& g)
{
    const auto& t = ed.ctx.th();
    g.fillAll (t.bg);
    // header
    if (auto svg = juce::XmlDocument::parse (juce::String::fromUTF8 (BinaryData::blackcatlogo_svg, BinaryData::blackcatlogo_svgSize)))
        if (auto d = juce::Drawable::createFromSVG (*svg)) d->drawWithin (g, rf (L::logo), juce::RectanglePlacement::centred, 1.f);
    drawText (g, "BLACK CAT", { L::title.x, L::title.y, L::title.w, 26.f }, fCond (26.f, 0.1f), t.acc, Justification::centredLeft);
    drawText (g, "STUDIO 87", { L::title.x, L::title.y + 28.f, L::title.w, 14.f }, fCond (11.f, 0.18f), t.dim, Justification::centredLeft);
    paintWood (g, rf (L::cheekL), true); paintWood (g, rf (L::cheekR), false);
}
void BlackCatEditor::Content::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (L::cheekL.x <= e.x && e.x < L::cheekL.x + L::cheekL.w) ed.applyScale (1.f);
    else if (e.x >= L::cheekR.x) ed.applyScale (1.f);
}

// ====================================================================== module card
void ModuleCard::paint (Graphics& g)
{
    const auto& t = ctx.th(); auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool isT = which == Tube;
    if (dragging) { g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r.translated (0, 10).expanded (4), 12.f); }
    g.setColour (t.pnl); g.fillRoundedRectangle (r, 8.f);
    g.setColour (armed ? t.acc : (dragging ? t.edge : t.line)); g.drawRoundedRectangle (r, 8.f, 1.f);
    const L::Cont me = isT ? L::Tube : L::Eq;
    // grip
    const auto gr = isT ? L::gripTube : L::gripEq;
    g.setColour (t.dim);
    for (int cx = 0; cx < 2; ++cx) for (int cy = 0; cy < 3; ++cy) g.fillEllipse (gr.x + gr.w / 2 - 5.f + cx * 7.f - 1.5f + 1.f, gr.y + gr.h / 2 - 8.f + cy * 7.f, 3.f, 3.f);
    drawText (g, isT ? "TUBE" : "EQ", rf (isT ? L::tubeH2 : L::eqH2), fCond (22.f, 0.12f), t.txt, Justification::centredLeft);
    drawText (g, isT ? "2 gain tubes + parallel 12AX7" : "3 tube boosts, 3 clean cuts", rf (isT ? L::tubeSub : L::eqSub), fMonoL (11.f), t.dim, Justification::centredLeft);
    drawText (g, "STAGE " + String (stage), rf (isT ? L::tubeStg : L::eqStg), fMono (12.f), t.dim, Justification::centredRight);
    for (auto& c : L::caps) if (c.c == me) drawText (g, String::fromUTF8 (c.t), rf (c.r), fCond (10.f, 0.1f), t.dim, Justification::centredLeft);
    if (isT)
    {
        const String tg[3] = { String::fromUTF8 ("ODD \xC2\xB7 BITE"), String::fromUTF8 ("EVEN \xC2\xB7 WARM"), String::fromUTF8 ("12AX7 \xC2\xB7 GRIT") }; const Colour col[3] = { t.acc, t.tri, t.sat };
        for (int i = 0; i < 3; ++i) drawText (g, tg[i], rf (L::tubeTags[i]).expanded (30, 0), fMono (10.f), col[i]);
    }
    else
    {
        const char* nm[6] = { "B1", "B2", "B3", "C1", "C2", "C3" };
        const L::R leds[6] = { L::led_b1, L::led_b2, L::led_b3, L::led_c1, L::led_c2, L::led_c3 }, picks[6] = { L::pick_b1, L::pick_b2, L::pick_b3, L::pick_c1, L::pick_c2, L::pick_c3 };
        for (int i = 0; i < 6; ++i)
        {
            const bool sel = owner.selectedBand() == i; const Colour c = i < 3 ? t.acc : t.acc2;
            Rectangle<float> chip (leds[i].x - 7.f, leds[i].y + leds[i].h / 2 - 11.f, picks[i].x + picks[i].w + 6.f - (leds[i].x - 7.f), 22.f);
            g.setColour (sel ? t.trk : t.pnl2); g.fillRoundedRectangle (chip, 4.f);
            g.setColour (sel ? c : t.line); g.drawRoundedRectangle (chip.reduced (0.5f), 4.f, 1.f);
            drawText (g, nm[i], rf (picks[i]).expanded (2, 4), fCond (12.f, 0.08f), t.txt);
        }
    }
}
void ModuleCard::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown()) return;
    dragging = true; startX = (float) e.getScreenX(); dragDx = 0; owner.moduleDragStarted (*this); repaint();
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}
void ModuleCard::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    owner.moduleDragMoved (*this, ((float) e.getScreenX() - startX));
}
void ModuleCard::mouseUp (const juce::MouseEvent&)
{
    if (! dragging) return;
    dragging = false; owner.moduleDragEnded (*this, armed);
}

// ====================================================================== mid panel
void MidPanel::paint (Graphics& g)
{
    const auto& t = ctx.th(); auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (t.pnl2); g.fillRoundedRectangle (r, 8.f); g.setColour (t.line); g.drawRoundedRectangle (r, 8.f, 1.f);
    for (auto& c : L::caps) if (c.c == L::Mid) drawText (g, String::fromUTF8 (c.t), rf (c.r).expanded (20, 0), fCond (10.f, 0.1f), t.dim);
    auto chip = rf (L::orderChip);
    g.setColour (t.bg); g.fillRoundedRectangle (chip, 4.f); g.setColour (t.edge); g.drawRoundedRectangle (chip.reduced (0.5f), 4.f, 1.f);
    drawText (g, chipText, chip, fCond (13.f, 0.08f), t.acc);
    drawText (g, hint, rf (L::orderHint), fMonoL (9.f), t.dim);
    g.setColour (t.line);
    for (float y : { 120.f, 204.f, 300.f }) g.drawLine (7.f, y, 153.f, y, 1.f);
    drawText (g, verdict, { 0, L::turboVerdict.y, (float) getWidth(), 13.f }, fMono (11.f), verdictCol);
    drawText (g, notch, { 0, L::turboNotch.y, (float) getWidth(), 12.f }, fMonoL (9.f), t.dim);
}

// ====================================================================== overlay (guide, settings, about)
static float paragraphs (Graphics* g, Rectangle<float> r, const std::vector<std::pair<String, String>>& items, bool bullets, const Ctx& ctx)
{
    float y = r.getY();
    for (auto& it : items)
    {
        juce::AttributedString a; a.setJustification (Justification::topLeft);
        const float x0 = r.getX() + (bullets ? 14.f : 0.f);
        if (it.first.isNotEmpty()) a.append (it.first + " ", fCond (14.f), ctx.th().txt);
        a.append (it.second, fCondM (14.f), ctx.th().txt);
        juce::TextLayout tl; tl.createLayout (a, r.getRight() - x0);
        if (g) { if (bullets) drawText (*g, String::fromUTF8 ("\xE2\x80\xA2"), { r.getX() + 2.f, y, 10.f, 18.f }, fCondM (14.f), ctx.th().dim, Justification::topLeft); tl.draw (*g, { x0, y, r.getRight() - x0, tl.getHeight() }); }
        y += tl.getHeight() + 3.f;
    }
    return y - r.getY();
}
void Overlay::paint (Graphics& g)
{
    if (page == None) return;
    const auto& t = ctx.th();
    g.fillAll (Colours::black.withAlpha (0.62f));
    const float W = 640.f, X = (L::WinW - W) / 2;
    std::vector<std::pair<String, String>> left, right, ab;
    for (auto& i : bc::text::guideLeft) left.push_back ({ String::fromUTF8 (i.bold), String::fromUTF8 (i.body) });
    for (auto& i : bc::text::guideRight) right.push_back ({ String::fromUTF8 (i.bold), String::fromUTF8 (i.body) });
    float H = 200.f; String title;
    const float cw = (W - 44.f - 22.f) / 2;
    if (page == Guide)
    {
        title = "GUIDE";
        const float hl = paragraphs (nullptr, { 0, 0, cw, 0 }, left, true, ctx), hr = paragraphs (nullptr, { 0, 0, cw, 0 }, right, true, ctx);
        juce::AttributedString n; n.append (String::fromUTF8 (bc::text::guideNote), fMonoL (12.f), t.dim); juce::TextLayout nl; nl.createLayout (n, W - 44.f);
        H = 18.f + 30.f + jmax (hl, hr) + 10.f + nl.getHeight() + 18.f;
    }
    else if (page == Settings) { title = "SETTINGS"; H = 18.f + 30.f + 3 * 50.f + 22.f; }
    else
    {
        title = "ABOUT AND SUPPORT";
        for (int i = 0; i < 6; ++i) { String p = String::fromUTF8 (bc::text::about[i]); if (i == 1) p = "Version " + String (kVersion); ab.push_back ({ String(), p }); }
        H = 18.f + 30.f + paragraphs (nullptr, { 0, 0, W - 44.f, 0 }, ab, false, ctx) + 36.f + (noUpdater ? 42.f : 0.f) + 22.f;
    }
    const float Y = jmax (10.f, (L::WinH - H) / 2);
    box = { X, Y, W, H };
    g.setColour (t.pnl); g.fillRoundedRectangle (box, 10.f); g.setColour (t.edge); g.drawRoundedRectangle (box.reduced (0.5f), 10.f, 1.f);
    drawText (g, title, { X + 22, Y + 14, 400, 28 }, fCond (22.f, 0.12f), t.acc, Justification::centredLeft);
    closeBtn = { X + W - 22 - 64, Y + 15, 64, 26 };
    g.setColour (t.pnl); g.fillRoundedRectangle (closeBtn, 4.f); g.setColour (t.edge); g.drawRoundedRectangle (closeBtn.reduced (0.5f), 4.f, 1.f);
    drawText (g, "CLOSE", closeBtn, fCond (12.f, 0.06f), t.txt);
    const float cy = Y + 52.f;
    if (page == Guide)
    {
        paragraphs (&g, { X + 22, cy, cw, 0 }, left, true, ctx);
        paragraphs (&g, { X + 22 + cw + 22, cy, cw, 0 }, right, true, ctx);
        const float hl = paragraphs (nullptr, { 0, 0, cw, 0 }, left, true, ctx), hr = paragraphs (nullptr, { 0, 0, cw, 0 }, right, true, ctx);
        juce::AttributedString n; n.append (String::fromUTF8 (bc::text::guideNote), fMonoL (12.f), t.dim); juce::TextLayout nl; nl.createLayout (n, W - 44.f);
        nl.draw (g, { X + 22, cy + jmax (hl, hr) + 10.f, W - 44.f, nl.getHeight() });
    }
    else if (page == About)
    {
        const float by = cy + paragraphs (&g, { X + 22, cy, W - 44.f, 0 }, ab, false, ctx) + 10.f;
        updBtn = { X + 22, by, 190, 26 }; gitBtn = { X + 220, by, 116, 26 };
        for (auto* b : { &updBtn, &gitBtn })
        {
            g.setColour (t.pnl); g.fillRoundedRectangle (*b, 4.f); g.setColour (t.edge); g.drawRoundedRectangle (b->reduced (0.5f), 4.f, 1.f);
            drawText (g, b == &updBtn ? studio87link::buttonText() : studio87link::githubButtonText(), *b, fCond (12.f, 0.06f), t.txt);
        }
        if (noUpdater) paragraphs (&g, { X + 22, by + 32.f, W - 44.f, 0 }, { { String(), studio87link::fallbackNote() } }, false, ctx);
    }
    else
    {
        struct Row { const char* n; const char* sub; } rows[3] = { { "Info bubbles", "Hover a control for about a second to see what it does" }, { "Power saving", "Meters and displays redraw less often" }, { "Colour scheme", "Three looks, same layout" } };
        for (int i = 0; i < 3; ++i)
        {
            const float y = cy + i * 50.f;
            drawText (g, rows[i].n, { X + 22, y + 4, 360, 20 }, fCond (15.f, 0.04f), t.txt, Justification::centredLeft);
            drawText (g, rows[i].sub, { X + 22, y + 24, 400, 16 }, fCondM (12.f), t.dim, Justification::centredLeft);
            g.setColour (t.line); g.drawLine (X + 22, y + 46, X + W - 22, y + 46, 1.f);
        }
        auto seg2 = [&] (Rectangle<float> r, bool on) {
            g.setColour (t.pnl2); g.fillRoundedRectangle (r, 4.f);
            g.setColour (on ? t.acc : t.pnl2); g.fillRect (r.withWidth (r.getWidth() / 2).translated (0, 0)); // placeholder, overwritten below
            const auto a = r.withWidth (r.getWidth() / 2), b = a.translated (a.getWidth(), 0);
            g.setColour (t.pnl2); g.fillRect (r.reduced (1)); g.setColour (! on ? t.acc : t.pnl2); g.fillRect (a.reduced (1, 1)); g.setColour (on ? t.acc : t.pnl2); g.fillRect (b.reduced (1, 1));
            drawText (g, "Off", a, fCond (12.f), ! on ? t.ink : t.dim); drawText (g, "On", b, fCond (12.f), on ? t.ink : t.dim);
            g.setColour (t.edge); g.drawRoundedRectangle (r.reduced (0.5f), 4.f, 1.f);
        };
        tipsBtn = { X + W - 22 - 90, cy + 10, 90, 26 }; powBtn = { X + W - 22 - 90, cy + 60, 90, 26 };
        seg2 (tipsBtn, ctx.tips); seg2 (powBtn, ctx.power);
        const char* ln[3] = { "Noir Amber", "Purple Soda Pop", "Neon Navy" };
        float x = X + W - 22;
        for (int i = 2; i >= 0; --i)
        {
            const float w = i == 1 ? 120.f : 100.f; x -= w; lookBtn[i] = { x, cy + 110, w, 26 }; x -= 4;
            g.setColour (ctx.look == i ? t.acc : t.pnl2); g.fillRoundedRectangle (lookBtn[i], 4.f); g.setColour (t.edge); g.drawRoundedRectangle (lookBtn[i].reduced (0.5f), 4.f, 1.f);
            drawText (g, ln[i], lookBtn[i], fCond (13.f), ctx.look == i ? t.ink : t.txt);
        }
    }
}
void Overlay::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (page == Settings)
    {
        if (tipsBtn.contains (p)) { settingCb (p.x < tipsBtn.getCentreX() ? 10 : 11); repaint(); return; }
        if (powBtn.contains (p)) { settingCb (p.x < powBtn.getCentreX() ? 20 : 21); repaint(); return; }
        for (int i = 0; i < 3; ++i) if (lookBtn[i].contains (p)) { settingCb (30 + i); repaint(); return; }
    }
    if (page == About)
    {
        if (updBtn.contains (p)) { noUpdater = ! studio87link::openUpdater ("BlackCat", false); repaint(); return; }   // no handler: the GitHub page opened, the note is drawn below
        if (gitBtn.contains (p)) { studio87link::openGitHub ("BlackCat"); return; }
    }
    if (closeBtn.contains (p) || ! box.contains (p)) { noUpdater = false; if (closeCb) closeCb(); }
}
String Overlay::getTooltip()
{
    const auto p = getMouseXYRelative().toFloat();
    if (page != About || ! ctx.tips) return {};
    return updBtn.contains (p) ? studio87link::tipText() : gitBtn.contains (p) ? studio87link::githubTipText() : "";
}

// ====================================================================== preset popup
PresetPop::PresetPop (BlackCatProcessor& p, Ctx& c, std::function<void()> onLoaded) : proc (p), ctx (c), loaded (std::move (onLoaded))
{
    for (auto* te : { &nameBox, &xfer })
    {
        addAndMakeVisible (*te); te->setFont (fMonoL (12.f)); te->setColour (juce::TextEditor::backgroundColourId, ctx.th().pnl2);
        te->setColour (juce::TextEditor::textColourId, ctx.th().txt); te->setColour (juce::TextEditor::outlineColourId, ctx.th().edge); te->setColour (juce::TextEditor::focusedOutlineColourId, ctx.th().acc);
    }
    nameBox.setInputRestrictions (24, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ._-");
    xfer.setMultiLine (true, true); xfer.setReturnKeyStartsNewLine (true); xfer.setTextToShowWhenEmpty ("Copy or paste a preset here", ctx.th().dim);
    setSize (320, 416); reload();
}
void PresetPop::resized() { nameBox.setBounds (10, 226, 300, 26); xfer.setBounds (10, 292, 300, 54); }
void PresetPop::reload()
{
    String keep = cur >= 0 && cur < count() ? all[(size_t) cur].name : String();
    all = bc::factoryPresets(); for (auto& u : bc::userPresets()) all.push_back (u);
    for (int i = 0; i < count(); ++i) if (all[(size_t) i].name == keep) cur = i;
    if (cur >= count()) cur = 0;
    nameBox.setText (currentName(), false); repaint();
}
std::map<String, float> PresetPop::snapshot() const
{
    std::map<String, float> m;
    for (auto& d : bc::par::defs) if (bc::inPreset (d.id)) { auto* p = proc.apvts.getParameter (d.id); m[d.id] = p->convertFrom0to1 (p->getValue()); }
    return m;
}
void PresetPop::load (int i)
{
    if (i < 0 || i >= count()) return;
    cur = i; const auto& pr = all[(size_t) i];
    for (auto& d : bc::par::defs)
    {
        if (! bc::inPreset (d.id)) continue;
        auto it = pr.v.find (d.id); const float v = it != pr.v.end() ? it->second : d.def;
        auto* p = proc.apvts.getParameter (d.id); p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
    }
    nameBox.setText (pr.name, false); if (loaded) loaded(); repaint();
}
void PresetPop::step (int d) { if (count() > 0) load ((cur + count() + d) % count()); }
void PresetPop::paint (Graphics& g)
{
    const auto& t = ctx.th(); auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (t.pnl); g.fillRoundedRectangle (r, 8.f); g.setColour (t.edge); g.drawRoundedRectangle (r, 8.f, 1.f);
    drawText (g, "PRESETS", { 10, 8, 200, 14 }, fCond (10.f, 0.1f), t.dim, Justification::centredLeft);
    listR = { 10, 28, 300, 190 };
    const int rows = 7, first = jlimit (0, jmax (0, count() - rows), cur - rows / 2);
    for (int k = 0; k < rows && first + k < count(); ++k)
    {
        const int i = first + k; Rectangle<float> rr (10, 28.f + k * 26.f, 300, 24);
        if (i == cur) { g.setColour (t.trk); g.fillRoundedRectangle (rr, 4.f); }
        drawText (g, all[(size_t) i].name, rr.reduced (8, 0), fCond (14.f, 0.04f), i == cur ? t.acc : t.txt, Justification::centredLeft);
        drawText (g, all[(size_t) i].user ? "USER" : "FACTORY", rr.reduced (8, 0), fMonoL (9.f), t.dim, Justification::centredRight);
    }
    const char* b1[3] = { "Save", "Rename", "Delete" }; const char* b2[2] = { "Copy", "Import" };
    for (int i = 0; i < 3; ++i) { btn[i] = { 10.f + i * 102.f, 258, 96, 26 }; g.setColour (t.pnl); g.fillRoundedRectangle (btn[i], 4.f); g.setColour (t.edge); g.drawRoundedRectangle (btn[i].reduced (0.5f), 4.f, 1.f); drawText (g, b1[i], btn[i], fCond (12.f, 0.06f), t.txt); }
    for (int i = 0; i < 2; ++i) { btn[3 + i] = { 10.f + i * 153.f, 352, 147, 26 }; g.setColour (t.pnl); g.fillRoundedRectangle (btn[3 + i], 4.f); g.setColour (t.edge); g.drawRoundedRectangle (btn[3 + i].reduced (0.5f), 4.f, 1.f); drawText (g, b2[i], btn[3 + i], fCond (12.f, 0.06f), t.txt); }
    drawText (g, msg, { 10, 386, 300, 24 }, fCondM (12.f), t.dim, Justification::topLeft);
}
void PresetPop::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (listR.contains (p))
    {
        const int rows = 7, first = jlimit (0, jmax (0, count() - rows), cur - rows / 2), i = first + (int) ((p.y - 28.f) / 26.f);
        pendOver = {}; pendDel = false; load (i); return;
    }
    for (int i = 0; i < 5; ++i) if (btn[i].contains (p)) { if (i == 0) doSave(); else if (i == 1) doRename(); else if (i == 2) doDelete(); else if (i == 3) doCopy(); else doImport(); return; }
}
void PresetPop::doSave()
{
    const auto n = nameBox.getText().trim();
    if (! bc::validPresetName (n)) return say ("Use 1 to 24 letters, digits, space . _ -");
    for (auto& f : bc::factoryPresets()) if (f.name == n) return say ("Factory presets stay as they are. Pick another name.");
    const bool exists = bc::presetDir().getChildFile (n + ".bcpreset").existsAsFile();
    if (exists && pendOver != n) { pendOver = n; return say ("Preset exists. Press Save again to overwrite."); }
    if (! bc::writePreset (n, snapshot())) return say ("Could not write the preset file.");
    pendOver = {}; reload(); for (int i = 0; i < count(); ++i) if (all[(size_t) i].name == n) cur = i; if (loaded) loaded(); say ("Saved.");
}
void PresetPop::doRename()
{
    if (cur < 0 || ! all[(size_t) cur].user) return say ("Only your own presets can be renamed.");
    const auto n = nameBox.getText().trim(); if (! bc::validPresetName (n)) return say ("Use 1 to 24 letters, digits, space . _ -");
    for (auto& a : all) if (a.name == n) return say ("That name is taken.");
    auto from = bc::presetDir().getChildFile (all[(size_t) cur].name + ".bcpreset");
    if (! from.moveFileTo (bc::presetDir().getChildFile (n + ".bcpreset"))) return say ("Could not rename the file.");
    reload(); for (int i = 0; i < count(); ++i) if (all[(size_t) i].name == n) cur = i; if (loaded) loaded(); say ("Renamed.");
}
void PresetPop::doDelete()
{
    if (cur < 0 || ! all[(size_t) cur].user) return say ("Factory presets cannot be deleted.");
    if (! pendDel) { pendDel = true; return say ("Press Delete again to remove " + all[(size_t) cur].name + "."); }
    bc::presetDir().getChildFile (all[(size_t) cur].name + ".bcpreset").deleteFile(); pendDel = false; cur = 0; reload(); load (0); say ("Deleted.");
}
void PresetPop::doCopy()
{
    if (cur < 0) return;
    const auto txt = bc::presetToJson (all[(size_t) cur].name, snapshot()); xfer.setText (txt, false); xfer.selectAll();
    juce::SystemClipboard::copyTextToClipboard (txt); say ("Copied.");
}
void PresetPop::doImport()
{
    auto j = juce::JSON::parse (xfer.getText()); auto* o = j.getDynamicObject();
    if (o == nullptr || o->getProperty ("plugin").toString() != "Black Cat" || ! o->getProperty ("name").isString()) return say ("That is not a Black Cat preset.");
    auto* pr = o->getProperty ("params").getDynamicObject(); if (pr == nullptr) return say ("That is not a Black Cat preset.");
    std::map<String, float> m;
    for (auto& kv : pr->getProperties())
    {
        auto* d = bc::par::find (kv.name.toString());
        if (d == nullptr || ! bc::inPreset (kv.name.toString()) || ! (kv.value.isDouble() || kv.value.isInt())) return say ("Preset has unknown or invalid values.");
        float v = (float) (double) kv.value; if (! std::isfinite (v)) return say ("Preset has unknown or invalid values.");
        m[kv.name.toString()] = d->kind == bc::par::Kind::Float ? jlimit (d->mn, d->mx, v) : v;
    }
    auto n = o->getProperty ("name").toString().retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ._-").substring (0, 20).trim();
    if (n.isEmpty()) n = "Imported";
    const auto base = n; int c = 2; auto taken = [&] (const String& s) { for (auto& a : all) if (a.name == s) return true; return false; };
    while (taken (n)) n = base + " " + String (c++);
    if (! bc::writePreset (n, m)) return say ("Could not write the preset file.");
    reload(); for (int i = 0; i < count(); ++i) if (all[(size_t) i].name == n) { load (i); break; } say ("Imported as " + n + ".");
}

// ====================================================================== tooltip look
juce::Rectangle<int> BlackCatEditor::Tip::getTooltipBounds (const String& text, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    juce::AttributedString a; a.append (text, fCondM (13.f), Colours::white);
    juce::TextLayout tl; tl.createLayout (a, 280.f);
    const int w = (int) std::ceil (tl.getWidth()) + 18, h = (int) std::ceil (tl.getHeight()) + 12;
    return Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - w - 12 : pos.x + 14, pos.y + 18, w, h).constrainedWithin (parent);
}
void BlackCatEditor::Tip::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    const auto& t = ctx.th();
    g.setColour (Colours::black); g.fillRoundedRectangle (0, 0, (float) w, (float) h, 5.f);
    g.setColour (t.edge); g.drawRoundedRectangle (0.5f, 0.5f, w - 1.f, h - 1.f, 5.f, 1.f);
    juce::AttributedString a; a.append (text, fCondM (13.f), t.txt); juce::TextLayout tl; tl.createLayout (a, 280.f); tl.draw (g, { 9.f, 6.f, (float) w - 18.f, (float) h - 12.f });
}

// ====================================================================== editor
BlackCatEditor::BlackCatEditor (BlackCatProcessor& p)
    : AudioProcessorEditor (&p), proc (p), ctx { p.apvts }, reader (p.apvts), tubeCard (ModuleCard::Tube, ctx, *this), eqCard (ModuleCard::Eq, ctx, *this), mid (ctx), overlay (ctx)
{
    auto& st = proc.apvts.state;
    ctx.look = juce::jlimit (0, 2, (int) st.getProperty ("look", 0)); ctx.tips = (bool) st.getProperty ("tips", true); ctx.power = (bool) st.getProperty ("power", false);
    scale = juce::jlimit (0.6f, 2.0f, (float) (double) st.getProperty ("uiScale", 1.0));
    tipLnF = std::make_unique<Tip> (ctx);
    addAndMakeVisible (content); content.setBounds (0, 0, L::WinW, L::WinH);
    content.addAndMakeVisible (tubeCard); content.addAndMakeVisible (eqCard); content.addAndMakeVisible (mid);
    tubeCard.setBounds (ri (L::modTube)); eqCard.setBounds (ri (L::modEq)); mid.setBounds (ri (L::modMid));
    buildTube(); buildEq(); buildMid(); buildHeader();
    pop = std::make_unique<PresetPop> (proc, ctx, [this] { timerCallback(); });
    pop->setTopLeftPosition (L::WinW - 200 - 320, 58); pop->setVisible (false); content.addChildComponent (*pop);
    content.addChildComponent (overlay); overlay.setBounds (0, 0, L::WinW, L::WinH);
    overlay.closeCb = [this] { showOverlay (Overlay::None); };
    overlay.settingCb = [this] (int c) {
        if (c == 10 || c == 11) ctx.tips = c == 11; else if (c == 20 || c == 21) { ctx.power = c == 21; startTimerHz (ctx.power ? 16 : 30); } else if (c >= 30) { ctx.look = c - 30; applyLook(); }
        saveUi(); repaint(); };
    tipWin = std::make_unique<juce::TooltipWindow> (this, 900); tipWin->setLookAndFeel (tipLnF.get());
    constrainer.setFixedAspectRatio ((double) L::WinW / L::WinH); constrainer.setSizeLimits ((int) (L::WinW * 0.6), (int) (L::WinH * 0.6), L::WinW * 2, L::WinH * 2);
    setConstrainer (&constrainer); setResizable (true, true);
    setSize (juce::roundToInt (L::WinW * scale), juce::roundToInt (L::WinH * scale));
    setWantsKeyboardFocus (true);
    content.addMouseListener (this, true);
    applyLook(); timerCallback(); startTimerHz (ctx.power ? 16 : 30);
}
BlackCatEditor::~BlackCatEditor() { stopTimer(); if (tipWin) tipWin->setLookAndFeel (nullptr); setConstrainer (nullptr); }

void BlackCatEditor::saveUi()
{
    auto& st = proc.apvts.state;
    st.setProperty ("look", ctx.look, nullptr); st.setProperty ("tips", ctx.tips, nullptr); st.setProperty ("power", ctx.power, nullptr); st.setProperty ("uiScale", (double) scale, nullptr);
}
void BlackCatEditor::applyLook()
{
    auto* pn = pop.get(); juce::ignoreUnused (pn);
    repaint(); content.repaint(); for (auto* c : { (juce::Component*) &tubeCard, (juce::Component*) &eqCard, (juce::Component*) &mid, (juce::Component*) &overlay }) c->repaint();
    for (auto& o : owned) o->repaint();
    if (pop) { const auto& t = ctx.th(); for (auto* te : { (juce::TextEditor*) nullptr }) juce::ignoreUnused (te); pop->repaint(); juce::ignoreUnused (t); }
}
void BlackCatEditor::resized()
{
    scale = (float) getWidth() / (float) L::WinW;
    content.setTransform (juce::AffineTransform::scale (scale));
    if (! borderHandles) { borderHandles = std::make_unique<juce::ResizableBorderComponent> (this, &constrainer); addAndMakeVisible (*borderHandles); borderHandles->setBorderThickness (juce::BorderSize<int> (5)); }
    borderHandles->setBounds (getLocalBounds());
    if (bZoom) bZoom->setText (String (juce::roundToInt (scale * 100.f)) + "%");
    saveUi();
}
void BlackCatEditor::applyScale (float s) { setSize (juce::roundToInt (L::WinW * s), juce::roundToInt (L::WinH * s)); }
void BlackCatEditor::stepZoom()
{
    const float steps[] = { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f }; float next = steps[0];
    for (float s : steps) if (s > scale + 0.01f) { next = s; break; }
    applyScale (next);
}
bool BlackCatEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { if (overlay.page != Overlay::None) showOverlay (Overlay::None); else pop->setVisible (false); return true; }
    if (k.getTextCharacter() == '[') { pop->step (-1); return true; }
    if (k.getTextCharacter() == ']') { pop->step (1); return true; }
    return false;
}
void BlackCatEditor::mouseDown (const juce::MouseEvent& e)
{
    if (pop->isVisible() && ! pop->isParentOf (e.eventComponent) && e.eventComponent != pop.get() && e.eventComponent != bName) pop->setVisible (false);
    grabKeyboardFocus();
}
void BlackCatEditor::showOverlay (Overlay::Page pg) { overlay.page = pg; overlay.setVisible (pg != Overlay::None); overlay.toFront (false); if (pg != Overlay::None) pop->setVisible (false); overlay.repaint(); }

void BlackCatEditor::buildHeader()
{
    auto mk = [&] (const String& t, const L::R& r, std::function<void()> f, const String& tip, bool big = false) { auto* b = add<HeaderButton> (content, ctx, t, r, std::move (f), tip, big); return b; };
    auto togglePop = [this] { if (pop->isVisible()) pop->setVisible (false); else { showOverlay (Overlay::None); pop->reload(); pop->setVisible (true); pop->toFront (true); } };
    mk (String::fromUTF8 ("\xE2\x80\xB9"), L::prev, [this] { pop->step (-1); }, "Previous preset", true);
    mk (String::fromUTF8 ("\xE2\x80\xBA"), L::next, [this] { pop->step (1); }, "Next preset", true);
    bName = mk ("Init", L::name, togglePop, "Preset list. Click to open, save, rename, delete, copy and import presets");
    mk ("SAVE", L::btnSave, togglePop, "Save the current sound as your own preset");
    mk ("GUIDE", L::btnGuide, [this] { showOverlay (Overlay::Guide); }, "A short guide to every part of Black Cat");
    mk ("SETTINGS", L::btnSettings, [this] { showOverlay (Overlay::Settings); }, "Info bubbles, power saving and colour scheme");
    bZoom = mk ("100%", L::btnZoom, [this] { stepZoom(); }, "Window size as a percent of the default. Click to step, double click a wood cheek to reset");
    mk ("i", L::btnInfo, [this] { showOverlay (Overlay::About); }, "About, support and where your presets live");
}

void BlackCatEditor::buildTube()
{
    auto& c = tubeCard;
    gP = add<TubeGlass> (c, ctx, 'P'); gP->setBounds (ri (L::tube_P)); gT = add<TubeGlass> (c, ctx, 'T'); gT->setBounds (ri (L::tube_T)); gS = add<TubeGlass> (c, ctx, 'S'); gS->setBounds (ri (L::tube_S));
    tubeScope = add<TubeScope> (c, ctx); tubeScope->setBounds (ri (L::tubeScope));
    auto* led = add<Led> (c, ctx, "tubeOn", &Theme::acc, "Turns the Tube module on or off", 18); led->setBounds (ri (L::ledTube));
    for (auto& k : L::knobs) if (k.c == L::Tube) knobs.push_back (add<Knob> (c, ctx, k));
    for (auto& s : L::segs)
        if (s.c == L::Tube) { auto* sg = add<Seg> (c, ctx, s, (juce::String (s.key) == "cal") ? &Theme::acc : &Theme::sat); juce::ignoreUnused (sg); }
}
void BlackCatEditor::buildEq()
{
    auto& c = eqCard;
    eqScope = add<EqScope> (c, ctx, [this] (int i) { selBand = i; eqCard.repaint(); }, [this] { return selBand; }, proc.sampleRateNow()); eqScope->setBounds (ri (L::eqScope));
    auto* led = add<Led> (c, ctx, "eqOn", &Theme::acc, "Turns the EQ module on or off", 18); led->setBounds (ri (L::ledEq));
    auto x2fn = [this] { return proc.apvts.getRawParameterValue ("x2")->load() > 0.5f; };
    for (auto& k : L::knobs) if (k.c == L::Eq) knobs.push_back (add<Knob> (c, ctx, k, x2fn));
    const char* ids[6] = { "b1on", "b2on", "b3on", "c1on", "c2on", "c3on" };
    const L::R ledR[6] = { L::led_b1, L::led_b2, L::led_b3, L::led_c1, L::led_c2, L::led_c3 }, pickR[6] = { L::pick_b1, L::pick_b2, L::pick_b3, L::pick_c1, L::pick_c2, L::pick_c3 };
    for (int i = 0; i < 6; ++i)
    {
        auto* l = add<Led> (c, ctx, ids[i], i < 3 ? &Theme::acc : &Theme::acc2, String (i < 3 ? "Boost band " : "Cut band ") + String (i % 3 + 1) + " on or off", 11); l->setBounds (ri (ledR[i]));
        struct Pick : juce::Component { std::function<void()> f; void mouseDown (const juce::MouseEvent&) override { f(); } };
        auto* pk = add<Pick> (c); pk->f = [this, i] { selBand = i; eqCard.repaint(); eqScope->repaint(); }; pk->setBounds (ri (pickR[i]).expanded (2, 4)); pickBtn[i] = pk;
    }
    for (auto& s : L::segs)
        if (s.c == L::Eq)
        {
            const bool isRange = String (s.key) == "x2";
            add<Seg> (c, ctx, s, &Theme::acc2, [this, isRange] {
                if (! isRange || proc.apvts.getRawParameterValue ("x2")->load() > 0.5f) return;
                for (auto* id : { "b1g", "b2g", "b3g", "c1g", "c2g", "c3g" }) { auto* p = proc.apvts.getParameter (id); const float v = p->convertFrom0to1 (p->getValue()); const float cl = juce::jlimit (-8.f, 8.f, v); if (cl != v) p->setValueNotifyingHost (p->convertTo0to1 (cl)); }
            });
        }
}
void BlackCatEditor::buildMid()
{
    for (auto& k : L::knobs) if (k.c == L::Mid) { auto* kn = add<Knob> (mid, ctx, k); knobs.push_back (kn); const String key (k.key); if (key == "turbo") turboKnob = kn; else msBoxKnobs[key == "mid" ? 0 : (key == "side" ? 1 : 2)] = kn; }
    for (auto& s : L::segs) if (s.c == L::Mid) add<Seg> (mid, ctx, s, &Theme::acc);
    mIn = add<Meter> (mid, ctx, "IN", &proc.mIn[0], &proc.mIn[1]); mIn->setBounds (ri (L::meterIn));
    mOut = add<Meter> (mid, ctx, "OUT", &proc.mOut[0], &proc.mOut[1]); mOut->setBounds (ri (L::meterOut));
}

// ---- drag to swap
void BlackCatEditor::moduleDragStarted (ModuleCard& c) { c.toFront (false); mid.hint = "DRAG FURTHER TO SWAP"; mid.repaint(); }
void BlackCatEditor::moduleDragMoved (ModuleCard& c, float dxScreen)
{
    constexpr float TH = 230.f;
    float dx = dxScreen / scale; dx = c.onLeft ? juce::jlimit (-20.f, 660.f, dx) : juce::jlimit (-660.f, 20.f, dx);
    c.armed = c.onLeft ? dx > TH : dx < -TH; c.dragDx = dx;
    auto& other = (&c == &tubeCard) ? eqCard : tubeCard; other.dimmed = c.armed; other.setAlpha (c.armed ? 0.45f : (other.moduleOn ? 0.6f + 0.4f * 0.f : 0.6f));
    const float base = c.onLeft ? L::modTube.x : L::modEq.x; c.setTopLeftPosition (juce::roundToInt (base + dx), c.getY());
    mid.hint = c.armed ? "RELEASE TO SWAP" : "DRAG FURTHER TO SWAP"; mid.repaint(); c.repaint();
}
void BlackCatEditor::moduleDragEnded (ModuleCard& c, bool swap)
{
    c.armed = false; c.dragDx = 0; mid.hint = "DRAG A MODULE TO SWAP"; mid.repaint();
    if (swap) setOrder (order() == 0 ? 1 : 0);
    timerCallback(); c.repaint();
}
void BlackCatEditor::setOrder (int o)
{
    auto* p = proc.apvts.getParameter ("order"); p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) o)); p->endChangeGesture();
}

void BlackCatEditor::timerCallback()
{
    const auto p = reader.read();
    const bool changed = ! haveLast || std::memcmp (&p, &last, sizeof (p)) != 0;
    const int ord = p.order;
    // card positions and states
    auto place = [&] (ModuleCard& c, bool tube) {
        c.moduleOn = tube ? p.tubeOn != 0 : p.eqOn != 0;
        const bool left = tube == (ord == 0); c.onLeft = left; c.stage = left ? 1 : 2;
        if (! c.dragging) c.setTopLeftPosition (juce::roundToInt (left ? L::modTube.x : L::modEq.x), juce::roundToInt (L::modTube.y));
        if (! tubeCard.armed && ! eqCard.armed) c.setAlpha (c.moduleOn ? 1.f : 0.6f);
    };
    place (tubeCard, true); place (eqCard, false);
    if (changed)
    {
        last = p; haveLast = true;
        tubeScope->setParams (p); eqScope->setParams (p);
        auto glow = [] (bool on, float v) { return on ? 0.15f + 0.85f * juce::jmin (1.f, v / 10.f) : 0.03f; };
        gP->setGlow (glow (p.tubeOn, p.pent)); gT->setGlow (glow (p.tubeOn, p.tri)); gS->setGlow (glow (p.tubeOn && p.satOn, p.sat));
        mid.chipText = ord == 0 ? String::fromUTF8 ("TUBE \xE2\x80\xBA EQ") : String::fromUTF8 ("EQ \xE2\x80\xBA TUBE");
        const bool mono = p.mode == 0; const float tau = p.turbo;
        mid.verdict = "OFF"; mid.verdictCol = ctx.th().dim;
        if (mono) mid.verdict = "MONO MODE"; else if (tau > 0.f) { if (tau <= 3.f) { mid.verdict = "MONO SAFE"; mid.verdictCol = ctx.th().acc2; } else if (tau <= 7.f) { mid.verdict = "CHECK MONO"; mid.verdictCol = ctx.th().acc; } else { mid.verdict = "PHASE RISK"; mid.verdictCol = ctx.th().sat; } }
        mid.notch = tau > 0.f && ! mono ? "MONO NOTCH " + String (juce::roundToInt (1000.f / (2.f * tau))) + " Hz" : String();
        if (turboKnob) turboKnob->setAlpha (mono ? 0.45f : 1.f);
        for (auto* k : msBoxKnobs) if (k) k->setAlpha (p.mode == 2 ? 1.f : 0.4f);
        const char* ch[4] = { "M | M", "L | R", "M | S", "L | R" }; mIn->channelText = mOut->channelText = ch[juce::jlimit (0, 3, p.mode)];
        if (bName) bName->setText (pop->currentName());
        tubeCard.repaint(); eqCard.repaint(); mid.repaint();
    }
    mIn->tick(); mOut->tick();
}
