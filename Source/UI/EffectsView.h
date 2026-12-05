#pragma once

// The Effects tab: pick a chain, four slots each. Drag a slot's title onto another to reorder.
#include "Theme.h"
#include "../Core/Fx.h"

namespace ui
{
// Drawn volume curve of the shaper. Click adds a point, drag moves it, double-click removes it.
struct CurveEditor : juce::Component
{
    Context& ctx;
    int chain = 0, slot = 0, dragging = -1;

    explicit CurveEditor (Context& c) : ctx (c) {}

    const cs::FxSlot& fx() const { return ctx.view.chains[(size_t) chain].slots[(size_t) slot]; }
    bool editable() const        { return fx().mode == cs::fxModeCount (cs::FxType::Shaper) - 1; }
    const std::vector<cs::ShapePoint>& points() const { return editable() ? fx().points : cs::shaperPreset (fx().mode); }

    juce::Point<float> toScreen (cs::ShapePoint p) const
    {
        return { 3.f + p.x * (float) (getWidth() - 6), 3.f + (1.f - p.y) * (float) (getHeight() - 6) };
    }
    cs::ShapePoint fromScreen (juce::Point<float> p) const
    {
        return { juce::jlimit (0.f, 1.f, (p.x - 3.f) / (float) (getWidth() - 6)),
                 juce::jlimit (0.f, 1.f, 1.f - (p.y - 3.f) / (float) (getHeight() - 6)) };
    }
    int pointAt (juce::Point<float> p) const
    {
        for (int i = 0; i < (int) points().size(); ++i)
            if (toScreen (points()[(size_t) i]).getDistanceFrom (p) < 7.f) return i;
        return -1;
    }
    void write (const std::function<void (std::vector<cs::ShapePoint>&)>& fn, bool gesture)
    {
        auto change = [this, &fn] (cs::Project& p)
        {
            auto& pts = p.chains[(size_t) chain].slots[(size_t) slot].points;
            fn (pts);
            std::stable_sort (pts.begin(), pts.end(), [] (const cs::ShapePoint& a, const cs::ShapePoint& b) { return a.x < b.x; });
        };
        if (gesture) ctx.gestureEdit (change);
        else ctx.edit (change);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        // as the design: a dark field with a 4 x 3 grid, the curve, pink points
        const auto r = getLocalBounds().toFloat();
        rbox (g, r, col::lane, col::line, 3.f);
        g.setColour (col::grid);
        for (int i = 1; i < 4; ++i) g.fillRect (r.getX() + r.getWidth() * (float) i / 4.f, r.getY() + 1.f, 1.f, r.getHeight() - 2.f);
        for (int i = 1; i < 3; ++i) g.fillRect (r.getX() + 1.f, r.getY() + r.getHeight() * (float) i / 3.f, r.getWidth() - 2.f, 1.f);
        const auto& pts = points();
        if (pts.empty()) return;
        juce::Path path;
        path.startNewSubPath (toScreen ({ 0.f, pts.front().y }));
        for (auto& p : pts) path.lineTo (toScreen (p));
        path.lineTo (toScreen ({ 1.f, pts.back().y }));
        g.setColour (col::accent);
        g.strokePath (path, juce::PathStrokeType (1.5f));
        g.setColour (col::warn);
        for (auto& p : pts)
            g.fillEllipse (juce::Rectangle<float> (editable() ? 5.f : 4.f, editable() ? 5.f : 4.f).withCentre (toScreen (p)));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = -1;
        if (! editable()) return;
        ctx.beginGesture();
        dragging = pointAt (e.position);
        if (dragging < 0 && e.getNumberOfClicks() == 1 && (int) points().size() < cs::kMaxShapePoints)
        {
            const auto p = fromScreen (e.position);
            write ([p] (std::vector<cs::ShapePoint>& pts) { pts.push_back (p); }, true);
            dragging = pointAt (e.position);
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0 || dragging >= (int) points().size()) return;
        auto p = fromScreen (e.position);
        const int i = dragging;
        const float lo = i > 0 ? points()[(size_t) i - 1].x : 0.f;
        const float hi = i + 1 < (int) points().size() ? points()[(size_t) i + 1].x : 1.f;
        p.x = juce::jlimit (lo, hi, p.x);
        write ([i, p] (std::vector<cs::ShapePoint>& pts) { pts[(size_t) i] = p; }, true);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = pointAt (e.position);
        if (editable() && i >= 0 && points().size() > 2)
            write ([i] (std::vector<cs::ShapePoint>& pts) { pts.erase (pts.begin() + i); }, false);
    }
};

//==============================================================================
// Where each parameter sits on a card (1.8, the original's layout): rings in the knob row, small sliders
// above it, and the button in the header. A parameter the slot's mode leaves unnamed is not shown;
// the cuts of Delay and Reverb are handles on their graphs (Task 9), the rest of the parameters have no control.
// A new effect, or a new graph, adds or changes its row here.
struct CardLayout
{
    std::vector<int> rings, strips;
    int button = -1;   // the parameter the header's button switches, or -1
};

inline const CardLayout& cardLayout (cs::FxType t)
{
    using namespace cs;
    static const std::array<CardLayout, kFxTypes> table = []
    {
        std::array<CardLayout, kFxTypes> l;
        const std::vector<int> all { 0, 1, 2, 3, 4, 5, 6, 7 };
        l[(size_t) FxType::Delay]      = { { delayp::time, delayp::feedback, delayp::flutter, delayp::noise, delayp::mix },
                                           { delayp::duck, delayp::drop }, delayp::sync };
        l[(size_t) FxType::Reverb]     = { { reverbp::preDelay, reverbp::decay, reverbp::size, reverbp::damping, reverbp::mix },
                                           { reverbp::duck }, -1 };
        l[(size_t) FxType::Distortion] = { { distp::drive, distp::tone, crushp::tone, distp::output, distp::mix }, { distp::jitter }, -1 };
        l[(size_t) FxType::Shaper]     = { { shaperp::rate, shaperp::depth }, {}, shaperp::retrig };
        for (auto t_ : { FxType::Dynamics, FxType::Filter, FxType::Glitch, FxType::Grains })
            l[(size_t) t_] = { all, {}, -1 };
        return l;
    }();
    return table[(size_t) t];
}

//==============================================================================
// One effect slot as a card (docs/ui-layout.md, Effects tab). An empty card offers "+ Add effect",
// which turns it into a picker of the eight effects. Drag the card's grip onto another card to reorder.
// Header, y 5-30: power, the effect's name (its menu), the grip, ‹ mode ›, the effect's button, ×.
struct FxSlotView : juce::Component
{
    Context& ctx;
    int& chain;
    const int slot;
    Btn power, title, modePrev, modeName, modeNext, button, close;
    std::array<Btn, cs::kFxTypes - 1> picks;      // every effect but None
    std::array<Drag, cs::kFxParams> knobs;
    CurveEditor curve;
    bool picking = false;

    static constexpr int kHeadY = 7, kHeadH = 20;

    FxSlotView (Context& c, int& chainRef, int index) : ctx (c), chain (chainRef), slot (index), curve (c)
    {
        power.look = Btn::Look::bare;
        power.icon = [this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour)
        {
            // the power sign: an open ring and a bar through its gap
            const auto cen = r.getCentre();
            juce::Path p;
            p.addCentredArc (cen.x, cen.y + 0.5f, 5.5f, 5.5f, 0.f, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
            p.startNewSubPath (cen.x, cen.y - 6.5f);
            p.lineTo (cen.x, cen.y - 0.5f);
            g.setColour (fx().on ? col::accent : col::dim);
            g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        power.onClick = [this] { editSlot ([] (cs::FxSlot& s) { s.on = ! s.on; }); power.repaint(); };
        power.setTooltip ("Effect on / off");

        title.look = Btn::Look::bare;
        title.text (11.f, col::text);
        title.align = juce::Justification::centredLeft;
        title.padLeft = title.padRight = 2;
        title.onClick = [this] { chooseTypeMenu(); };
        title.setTooltip ("The effect in this slot; change or remove it");

        for (auto* arrow : { &modePrev, &modeNext })
        {
            const bool back = arrow == &modePrev;
            arrow->look = Btn::Look::bare;
            arrow->icon = [arrow, back] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour)
            {
                const auto cen = r.getCentre();
                const float d = back ? 1.f : -1.f;
                juce::Path p;
                p.startNewSubPath (cen.x + 1.5f * d, cen.y - 3.5f);
                p.lineTo (cen.x - 1.5f * d, cen.y);
                p.lineTo (cen.x + 1.5f * d, cen.y + 3.5f);
                g.setColour (arrow->isMouseOver() ? col::text : col::soft);
                g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            };
            arrow->onClick = [this, back] { stepMode (back ? -1 : 1); };
        }
        modePrev.setTooltip ("Previous mode");
        modeNext.setTooltip ("Next mode");
        modeName.look = Btn::Look::bare;
        modeName.text (10.f, col::soft);
        modeName.onClick = [this] { chooseModeMenu(); };
        modeName.setTooltip ("How this effect works: pick a mode");

        button.look = Btn::Look::chip;
        button.text (9.5f, col::soft);
        button.isOn = [this] { const int b = cardLayout (fx().type).button; return b >= 0 && fx().p[(size_t) b] >= 0.5f; };
        button.onClick = [this]
        {
            const int b = cardLayout (fx().type).button;
            if (b >= 0) editSlot ([b] (cs::FxSlot& s) { s.p[(size_t) b] = s.p[(size_t) b] >= 0.5f ? 0.f : 1.f; });
            refresh();
        };

        close.look = Btn::Look::bare;
        close.glyph = &icons::close;
        close.glyphScale = 9.f / iconSize (icons::close).x;
        close.onClick = [this] { chooseType (cs::FxType::None); };
        close.setTooltip ("Remove this effect");

        for (int t = 1; t < cs::kFxTypes; ++t)
        {
            auto& b = picks[(size_t) t - 1];
            b.label = cs::fxName ((cs::FxType) t);
            b.text (10.5f, col::soft);
            b.onClick = [this, t] { chooseType ((cs::FxType) t); };
            addChildComponent (b);
        }

        for (int i = 0; i < cs::kFxParams; ++i)
        {
            auto& k = knobs[(size_t) i];
            k.style = Drag::Style::ring;
            k.get = [this, i] { return fx().p[(size_t) i]; };
            k.show = [this, i] (float v) { return cs::fxValueText (fx(), i, v).replace (" %", "%"); };
            k.begin = [this] { ctx.beginGesture(); };
            k.set = [this, i] (float v, const juce::ModifierKeys&)
            {
                const int c_ = chain, s_ = slot;
                ctx.gestureEdit ([c_, s_, i, v] (cs::Project& p) { p.chains[(size_t) c_].slots[(size_t) s_].p[(size_t) i] = v; });
            };
            addChildComponent (k);
        }
        for (auto* b : { &power, &title, &modePrev, &modeName, &modeNext, &button, &close })
            addChildComponent (b);
        addChildComponent (curve);
    }

    const cs::FxSlot& fx() const { return ctx.view.chains[(size_t) chain].slots[(size_t) slot]; }
    bool used() const            { return fx().type != cs::FxType::None; }

    // The graph's box under the header (the shaper's editor; Delay's and Reverb's cuts, Distortion's curve in Task 9).
    juce::Rectangle<int> graphArea() const { return { 13, 34, 252, 48 }; }
    // The grip: drag it onto another card to reorder.
    juce::Rectangle<int> gripArea() const  { return { title.getRight() + 2, 10, 8, 14 }; }

    void editSlot (const std::function<void (cs::FxSlot&)>& fn)
    {
        const int c = chain, s = slot;
        ctx.edit ([&] (cs::Project& p) { fn (p.chains[(size_t) c].slots[(size_t) s]); });
    }

    // A new effect with its defaults; None empties the slot.
    void chooseType (cs::FxType t)
    {
        picking = false;
        const bool wet = chain < 2;
        editSlot ([t, wet] (cs::FxSlot& s) { s = cs::defaultSlot (t, 0, wet); });
        refresh();
    }
    // A knob both modes name keeps its value; the others take the new mode's defaults, so a knob the
    // old mode hid (Tape's Noise) never comes back with a value nobody set.
    void chooseMode (int m)
    {
        const bool wet = chain < 2;
        editSlot ([m, wet] (cs::FxSlot& s)
        {
            const int to = juce::jlimit (0, cs::fxModeCount (s.type) - 1, m);
            const auto fresh = cs::defaultSlot (s.type, to, wet);
            const auto& from = cs::fxInfo (s.type, s.mode);
            const auto& next = cs::fxInfo (s.type, to);
            for (int i = 0; i < cs::kFxParams; ++i)
            {
                // an unused knob has no name (a null pointer): such a knob is never "the same" (1.4.0 crashed on it)
                const char* a = from.params[(size_t) i].name;
                const char* b = next.params[(size_t) i].name;
                const bool same = a != nullptr && b != nullptr && juce::String (a) == juce::String (b);
                if (! same) s.p[(size_t) i] = fresh.p[(size_t) i];
            }
            s.mode = to;
        });
        refresh();
    }
    void stepMode (int step)
    {
        const int n = cs::fxModeCount (fx().type);
        if (n > 0) chooseMode ((fx().mode + step + n) % n);
    }

    void chooseTypeMenu()
    {
        juce::PopupMenu m;
        for (int t = 1; t < cs::kFxTypes; ++t) m.addItem (t + 1, cs::fxName ((cs::FxType) t), true, (int) fx().type == t);
        m.addSeparator();
        m.addItem (1, "Remove effect");
        const juce::Component::SafePointer<FxSlotView> self (this);
        m.setLookAndFeel (&getLookAndFeel());   // the theme's colours, not JUCE's default
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&title), [self] (int r)
        {
            if (self != nullptr && r > 0) self->chooseType ((cs::FxType) (r - 1));
        });
    }
    void chooseModeMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < cs::fxModeCount (fx().type); ++i) m.addItem (i + 1, cs::fxInfo (fx().type, i).name, true, fx().mode == i);
        const juce::Component::SafePointer<FxSlotView> self (this);
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modeName), [self] (int r)
        {
            if (self != nullptr && r > 0) self->chooseMode (r - 1);
        });
    }

    void refresh()
    {
        const auto& f = fx();
        const bool has = used();
        if (has) picking = false;
        const auto& layout = cardLayout (f.type);
        title.label = cs::fxName (f.type);
        modeName.label = has ? juce::String (cs::fxInfo (f.type, f.mode).name) : juce::String();
        button.label = layout.button >= 0 && has ? juce::String (cs::fxParam (f, layout.button).name) : juce::String();
        for (auto* b : { &power, &title, &modePrev, &modeName, &modeNext, &close }) b->setVisible (has);
        button.setVisible (has && layout.button >= 0);
        for (auto& b : picks) b.setVisible (picking);
        layoutHeader();

        for (auto& k : knobs) k.setVisible (false);
        std::vector<int> rings, strips;
        auto named = [&f] (int i) { return cs::fxParam (f, i).name != nullptr; };
        if (has)
        {
            for (int i : layout.rings)  if (named (i)) rings.push_back (i);
            for (int i : layout.strips) if (named (i)) strips.push_back (i);
        }
        auto setUp = [this, &f] (int i, Drag::Style style)
        {
            auto& k = knobs[(size_t) i];
            const auto& pi = cs::fxParam (f, i);
            k.style = style;
            k.name = pi.name;
            k.def = pi.def;
            k.pixels = style == Drag::Style::strip ? 100.f : 160.f;
            k.setVisible (true);
            k.repaint();
        };
        // rings: one row of up to five under the sliders; six or more (the effects without a graph yet)
        // split in two rows, the first in the graph's box
        const int n = (int) rings.size();
        const int perRow = n >= 6 ? (n + 1) / 2 : n;
        const int cell = 252 / juce::jmax (4, perRow);
        for (int j = 0; j < n; ++j)
        {
            setUp (rings[(size_t) j], Drag::Style::ring);
            const int row = n >= 6 && j >= perRow ? 1 : 0;
            const int y = n >= 6 && row == 0 ? 34 : 106;
            knobs[(size_t) rings[(size_t) j]].setBounds (13 + cell * (j - row * perRow), y, cell, 47);
        }
        // sliders: right-aligned on y 84-96, the name before each bar
        int right = 265;
        for (int j = (int) strips.size() - 1; j >= 0; --j)
        {
            const int i = strips[(size_t) j];
            setUp (i, Drag::Style::strip);
            const auto font = pt (9.f);
            const float label = juce::jmax (juce::GlyphArrangement::getStringWidth (font, knobs[(size_t) i].name),
                                            juce::GlyphArrangement::getStringWidth (font, "100%"));
            const int w = 46 + (int) std::ceil (label) + 2;
            knobs[(size_t) i].setBounds (right - w, 84, w, 12);
            right -= w + 10;
        }
        curve.chain = chain;
        curve.slot = slot;
        curve.setVisible (f.type == cs::FxType::Shaper);
        curve.repaint();
        for (auto* b : { &power, &title, &modePrev, &modeName, &modeNext, &button, &close }) b->repaint();
        repaint();
    }

    // The header from both ends: power and name at the left, × and the button at the right, the mode centred
    // in what is left between the grip and the button.
    void layoutHeader()
    {
        power.setBounds (7, kHeadY, 20, kHeadH);
        const float nameW = juce::GlyphArrangement::getStringWidth (pt (11.f), title.label);
        title.setBounds (27, kHeadY, (int) std::ceil (nameW) + 8, kHeadH);
        close.setBounds (getWidth() - 27, kHeadY, 20, kHeadH);
        const int right = button.isVisible() ? close.getX() - 4 - 46 : close.getX();
        if (button.isVisible()) button.setBounds (right, kHeadY + 1, 46, kHeadH - 2);
        const int left = gripArea().getRight() + 4, room = right - 4 - left;
        const float modeW = juce::GlyphArrangement::getStringWidth (pt (10.f), modeName.label);
        const int w = juce::jmin ((int) std::ceil (modeW) + 8, room - 28);
        const int x = left + (room - (w + 28)) / 2;
        modePrev.setBounds (x, kHeadY, 14, kHeadH);
        modeName.setBounds (x + 14, kHeadY, w, kHeadH);
        modeNext.setBounds (x + 14 + w, kHeadY, 14, kHeadH);
    }

    void resized() override
    {
        curve.setBounds (graphArea());
        for (int i = 0; i < (int) picks.size(); ++i)
            picks[(size_t) i].setBounds (10 + 132 * (i % 2), 40 + 31 * (i / 2), 126, 25);
        refresh();
    }

    void paint (juce::Graphics& g) override
    {
        rbox (g, getLocalBounds().toFloat(), col::panel, col::frame, 6.f);
        if (used())
        {
            g.setColour (col::dim);   // the grip: two columns of three dots
            const auto grip = gripArea().toFloat();
            for (int i = 0; i < 6; ++i)
                g.fillEllipse (grip.getX() + 1.f + 4.f * (float) (i % 2), grip.getY() + 2.f + 4.f * (float) (i / 2), 2.f, 2.f);
        }
        else if (picking)
            drawLabel (g, "Add effect", { 96, 9, 120, 16 }, col::text, 10.5f, juce::Justification::centredLeft, Weight::semibold);
        else
        {
            drawLabel (g, "+ Add effect", { 0, 76, getWidth(), 16 }, col::soft, 11.f, juce::Justification::centred);
            drawLabel (g, "Empty slot", { 0, 98, getWidth(), 14 }, col::dim, 9.5f, juce::Justification::centred);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (used() || e.getDistanceFromDragStart() > 6) return;
        picking = ! picking;   // an empty card opens the picker; a click beside its buttons closes it
        refresh();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this);
        if (dnd != nullptr && ! dnd->isDragAndDropActive() && e.getDistanceFromDragStart() > 6 && e.getMouseDownY() < 32)
            dnd->startDragging ("fx:" + juce::String (slot), this);
    }
};

//==============================================================================
struct EffectsView : juce::Component, juce::DragAndDropTarget
{
    Context& ctx;
    int chain = 2;
    std::array<Btn, cs::kChains> tabs;
    Drag level;
    std::array<std::unique_ptr<FxSlotView>, cs::kFxSlots> slots;

    explicit EffectsView (Context& c) : ctx (c)
    {
        const char* names[] { "Bus 1", "Bus 2", "Master" };
        for (int i = 0; i < cs::kChains; ++i)
        {
            auto& t = tabs[(size_t) i];
            t.label = names[i];
            t.text (10.5f, col::soft);
            t.isOn = [this, i] { return chain == i; };
            t.onClick = [this, i] { chain = i; for (auto& s : slots) s->picking = false; refresh(); };
            addAndMakeVisible (t);
        }
        level.style = Drag::Style::mini;
        level.disc = 26.f;
        level.name = "Level";
        level.def = 0.5f;
        level.get = [this] { return ctx.view.chains[(size_t) chain].level * 0.5f; };
        level.show = [] (float v)
        {
            const float gain = v * 2.f;
            return gain <= 0.001f ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (gain), 1) + " dB";
        };
        level.begin = [this] { ctx.beginGesture(); };
        level.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int i = chain;
            ctx.gestureEdit ([i, v] (cs::Project& p) { p.chains[(size_t) i].level = v * 2.f; });
        };
        level.setTooltip ("Chain level");
        addAndMakeVisible (level);
        for (int i = 0; i < cs::kFxSlots; ++i)
        {
            slots[(size_t) i] = std::make_unique<FxSlotView> (ctx, chain, i);
            addAndMakeVisible (*slots[(size_t) i]);
        }
    }

    void refresh()
    {
        for (auto& s : slots) s->refresh();
        for (auto& t : tabs) t.repaint();
        level.repaint();
        repaint();
    }

    void resized() override
    {
        for (int i = 0; i < cs::kChains; ++i) tabs[(size_t) i].setBounds (16, 10 + 29 * i, 96, 25);
        level.setBounds (24, 105, 82, 58);
        for (int i = 0; i < cs::kFxSlots; ++i) slots[(size_t) i]->setBounds (128 + 286 * i, 10, 278, 176);
    }
    void paint (juce::Graphics& g) override
    {
        drawLabel (g, chain < 2 ? "WET CHAIN" : "OUTPUT", { 16, 167, 96, 12 }, col::faint, 8.5f, juce::Justification::centred,
                   Weight::semibold, 0.08f);
    }

    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("fx:"); }
    void itemDropped (const SourceDetails& d) override
    {
        const int from = d.description.toString().substring (3).getIntValue();
        for (int to = 0; to < cs::kFxSlots; ++to)
            if (to != from && slots[(size_t) to]->getBounds().contains (d.localPosition))
            {
                move (from, to);
                return;
            }
    }
    void move (int from, int to)
    {
        const int c = chain;
        ctx.edit ([c, from, to] (cs::Project& p)
        {
            auto& s = p.chains[(size_t) c].slots;
            const auto moved = s[(size_t) from];
            const int step = to > from ? 1 : -1;
            for (int i = from; i != to; i += step)
                s[(size_t) i] = s[(size_t) (i + step)];
            s[(size_t) to] = moved;
        });
    }
};
}
