// Colours, fonts and small helpers that follow the approved mockup (docs/mockup).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>
#include "Layout.h"

namespace bc::ui
{
using namespace juce;

struct Theme { Colour bg, pnl, pnl2, line, edge, txt, dim, trk, body, glass, acc, acc2, tri, sat, turbo, ink; };

inline const Theme& theme (int look)
{
    static const Theme t[3] = {
        { Colour (0xff070708), Colour (0xff121214), Colour (0xff0d0d0f), Colour (0xff26262b), Colour (0xff3a3a42), Colour (0xffECE7DD), Colour (0xff9a948a), Colour (0xff26262b), Colour (0xff17171a), Colour (0xff6b6b75),
          Colour (0xffFFB020), Colour (0xff4DD0E1), Colour (0xffFF7A3C), Colour (0xffFF5FA2), Colour (0xffB388FF), Colour (0xff070708) },
        { Colour (0xff0b0b0d), Colour (0xff15161a), Colour (0xff0f1013), Colour (0xff2a2c33), Colour (0xff3b3e48), Colour (0xfff4f5f7), Colour (0xffa9adb8), Colour (0xff2a2c33), Colour (0xff1c1d22), Colour (0xff6b6b75),
          Colour (0xff02EBBA), Colour (0xffFF1383), Colour (0xffA43DFF), Colour (0xffFFD100), Colour (0xff6CC9F5), Colour (0xff06080a) },
        { Colour (0xff0a0a20), Colour (0xff1c1c4a), Colour (0xff14143a), Colour (0xff33336e), Colour (0xff46468a), Colour (0xffe8e6e1), Colour (0xffa8a6c4), Colour (0xff14143a), Colour (0xff222256), Colour (0xff6b6b75),
          Colour (0xffFFA600), Colour (0xff6CC9F5), Colour (0xffFF1383), Colour (0xff02EBBA), Colour (0xffE1CBF4), Colour (0xff0c0c26) } };
    return t[jlimit (0, 2, look)];
}
inline const Colour meterBlue { 0xff6CC9F5 }, meterPurple { 0xffA43DFF }, meterPink { 0xffFF1383 };

inline Typeface::Ptr tfCondensed() { static Typeface::Ptr t = Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedBold_ttf, BinaryData::BarlowCondensedBold_ttfSize); return t; }
inline Typeface::Ptr tfCondMed()   { static Typeface::Ptr t = Typeface::createSystemTypefaceFor (BinaryData::BarlowCondensedMedium_ttf, BinaryData::BarlowCondensedMedium_ttfSize); return t; }
inline Typeface::Ptr tfMono()      { static Typeface::Ptr t = Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMonoBold_ttf, BinaryData::JetBrainsMonoBold_ttfSize); return t; }
inline Typeface::Ptr tfMonoLight() { static Typeface::Ptr t = Typeface::createSystemTypefaceFor (BinaryData::JetBrainsMonoMedium_ttf, BinaryData::JetBrainsMonoMedium_ttfSize); return t; }
// px = CSS pixel size in the design space
inline Font fCond (float px, float tracking = 0.0f) { return Font (FontOptions (tfCondensed()).withPointHeight (px).withKerningFactor (tracking)); }
inline Font fCondM (float px) { return Font (FontOptions (tfCondMed()).withPointHeight (px)); }
inline Font fMono (float px) { return Font (FontOptions (tfMono()).withPointHeight (px)); }
inline Font fMonoL (float px) { return Font (FontOptions (tfMonoLight()).withPointHeight (px)); }

inline Rectangle<float> rf (const layout::R& r) { return { r.x, r.y, r.w, r.h }; }
inline Rectangle<int> ri (const layout::R& r) { return { (int) std::round (r.x), (int) std::round (r.y), (int) std::round (r.w), (int) std::round (r.h) }; }

// Shared state handed to every widget.
struct Ctx
{
    AudioProcessorValueTreeState& apvts;
    int look = 0;
    bool tips = true, power = false;
    std::function<void()> changed;  // look or settings changed
    const Theme& th() const { return theme (look); }
    RangedAudioParameter* P (const char* id) const { return apvts.getParameter (id); }
    float get (const char* id) const { auto* p = apvts.getParameter (id); return p ? p->convertFrom0to1 (p->getValue()) : 0.f; }
};

inline void drawText (Graphics& g, const String& t, Rectangle<float> r, const Font& f, Colour c, Justification j = Justification::centred)
{
    g.setColour (c); g.setFont (f); g.drawText (t, r, j, false);
}
}  // namespace bc::ui
