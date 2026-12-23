#pragma once
#include "PluginProcessor.h"
#include "ui/Widgets.h"
#include "ui/Presets.h"
#include "ui/Text.h"

class BlackCatEditor;

// One of the two draggable modules. Everything inside is positioned relative to the card, so it can sit on either side.
class ModuleCard : public juce::Component
{
public:
    enum Which { Tube, Eq };
    ModuleCard (Which w, bc::ui::Ctx& c, BlackCatEditor& ed) : which (w), ctx (c), owner (ed) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    Which which; bc::ui::Ctx& ctx; BlackCatEditor& owner;
    bool onLeft = true, dragging = false, armed = false, dimmed = false, moduleOn = true;
    int stage = 1; float dragDx = 0, startX = 0;
};

class MidPanel : public juce::Component
{
public:
    explicit MidPanel (bc::ui::Ctx& c) : ctx (c) {}
    void paint (juce::Graphics&) override;
    bc::ui::Ctx& ctx; juce::String chipText = "TUBE > EQ", hint = "DRAG A MODULE TO SWAP", verdict, notch; juce::Colour verdictCol;
    juce::Rectangle<float> turboRect;
};

class Overlay : public juce::Component, public juce::TooltipClient
{
public:
    enum Page { None, Guide, Settings, About };
    explicit Overlay (bc::ui::Ctx& c) : ctx (c) { setVisible (false); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    Page page = None; std::function<void()> closeCb; std::function<void (int)> settingCb; bc::ui::Ctx& ctx;
    juce::String getTooltip() override;
    juce::Rectangle<float> box, closeBtn, tipsBtn, powBtn, lookBtn[3], updBtn, gitBtn; bool noUpdater = false;
};

class PresetPop : public juce::Component
{
public:
    PresetPop (BlackCatProcessor&, bc::ui::Ctx&, std::function<void()> onLoaded);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void resized() override;
    void reload();
    void load (int i);
    void step (int d);
    int count() const { return (int) all.size(); }
    juce::String currentName() const { return cur >= 0 && cur < count() ? all[(size_t) cur].name : juce::String ("Custom"); }
    std::map<juce::String, float> snapshot() const;
    int cur = 0;
private:
    void doSave(), doRename(), doDelete(), doCopy(), doImport(); void say (const juce::String& m) { msg = m; repaint(); }
    BlackCatProcessor& proc; bc::ui::Ctx& ctx; std::function<void()> loaded; std::vector<bc::Preset> all;
    juce::TextEditor nameBox, xfer; juce::Rectangle<float> listR, btn[5]; juce::String msg, pendOver; bool pendDel = false;
};

class BlackCatEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BlackCatEditor (BlackCatProcessor&);
    ~BlackCatEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int selectedBand() const { return selBand; }

    // module drag support
    void moduleDragStarted (ModuleCard&);
    void moduleDragMoved (ModuleCard&, float dx);
    void moduleDragEnded (ModuleCard&, bool swap);
    void setOrder (int o);
    int order() const { return (int) std::round (proc.apvts.getRawParameterValue ("order")->load()); }

private:
    struct Content : juce::Component
    {
        Content (BlackCatEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
        BlackCatEditor& ed;
    };
    class Tip : public juce::LookAndFeel_V4
    {
    public:
        explicit Tip (bc::ui::Ctx& c) : ctx (c) {}
        juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
        void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
        bc::ui::Ctx& ctx;
    };

    void timerCallback() override;
    void buildTube(), buildEq(), buildMid(), buildHeader();
    void applyLook();
    void saveUi();
    void showOverlay (Overlay::Page);
    void stepZoom();
    void applyScale (float s);
    template <class T, class... A> T* add (juce::Component& parent, A&&... a)
    {
        auto c = std::make_unique<T> (std::forward<A> (a)...); auto* raw = c.get(); parent.addAndMakeVisible (*raw); owned.push_back (std::move (c)); return raw;
    }

    BlackCatProcessor& proc;
    bc::ui::Ctx ctx;
    bc::par::Reader reader;
    Content content { *this };
    std::unique_ptr<Tip> tipLnF;
    std::unique_ptr<juce::TooltipWindow> tipWin;
    ModuleCard tubeCard, eqCard;
    MidPanel mid;
    Overlay overlay;
    std::unique_ptr<PresetPop> pop;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<bc::ui::Knob*> knobs;
    bc::ui::TubeGlass *gP = nullptr, *gT = nullptr, *gS = nullptr;
    bc::ui::TubeScope* tubeScope = nullptr; bc::ui::EqScope* eqScope = nullptr;
    bc::ui::Meter *mIn = nullptr, *mOut = nullptr;
    bc::ui::HeaderButton *bName = nullptr, *bZoom = nullptr;
    juce::Component* msBoxKnobs[3] {}; juce::Component* turboKnob = nullptr;
    juce::Component* pickBtn[6] {};
    juce::ComponentBoundsConstrainer constrainer;
    std::unique_ptr<juce::ResizableBorderComponent> borderHandles;
    bc::Params last; bool haveLast = false; int selBand = 0; float scale = 1.f; float zoomPct = 100.f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlackCatEditor)
};
