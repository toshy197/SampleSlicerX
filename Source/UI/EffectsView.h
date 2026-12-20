#pragma once

// The Effects tab: pick a chain, four slots each. Drag a slot's title onto another to reorder.
#include "Theme.h"
#include "../Core/Fx.h"

namespace ui
{
// A live display draws only where it can be seen: it and every parent below the window are visible
// (the host shows the window; its timer stops when it closes).
inline bool canBeSeen (const juce::Component& from)
{
    for (const juce::Component* c = &from; c->getParentComponent() != nullptr; c = c->getParentComponent())
        if (! c->isVisible()) return false;
    return true;
}

// The shaper's volume curve on the card's graph box (1.8). Click adds a point, drag moves it, double-click
// removes it; a click on a point selects it for the Curve knob. Editing a preset's points copies the preset
// into Custom and switches the mode, in one undo step. With Animations on, a line shows where the shape plays.
struct CurveEditor : juce::Component
{
    Context& ctx;
    int chain = 0, slot = 0, dragging = -1;
    int selected = -1;                     // the point whose segment the Curve knob bends; -1: none
    std::function<void()> onSelect;        // the card follows the selection
    std::function<float()> readPhase;      // for tests; otherwise the processor's display
    float shownPhase = -1.f;               // the phase drawn; -1: none
    int repaintsAsked = 0;                 // repaints the timer asked for (the UI test counts them)

    explicit CurveEditor (Context& c) : ctx (c) {}

    static int customMode()      { return cs::fxModeCount (cs::FxType::Shaper) - 1; }
    const cs::FxSlot& fx() const { return ctx.view.chains[(size_t) chain].slots[(size_t) slot]; }
    const std::vector<cs::ShapePoint>& points() const { return fx().mode == customMode() ? fx().points : cs::shaperPreset (fx().mode); }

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
    float playheadX() const { return shownPhase >= 0.f ? toScreen ({ shownPhase, 0.f }).x : -1.f; }

    // Changes the points; a preset becomes Custom first, in the same step. `view` waits while a button is
    // down, so the slot may hold another effect or fewer points than shown (the DAW loading a state).
    void editPoints (const std::function<void (std::vector<cs::ShapePoint>&)>& fn, bool gesture)
    {
        const int c = chain, sl = slot, custom = customMode();
        auto change = [c, sl, custom, &fn] (cs::Project& p)
        {
            auto& s = p.chains[(size_t) c].slots[(size_t) sl];
            if (s.type != cs::FxType::Shaper) return;
            if (s.mode != custom)
            {
                s.points = cs::shaperPreset (s.mode);
                s.mode = custom;
            }
            fn (s.points);
            std::stable_sort (s.points.begin(), s.points.end(), [] (const cs::ShapePoint& a, const cs::ShapePoint& b) { return a.x < b.x; });
        };
        if (gesture) ctx.gestureEdit (change);
        else ctx.edit (change);
        repaint();
    }
    void select (int i)
    {
        selected = i;
        repaint();
        if (onSelect) onSelect();
    }

    // The editor's timer: repaint only when the phase moved, and only where it can be seen.
    void tick()
    {
        if (! ui::animations || ! canBeSeen (*this)) return;
        const float phase = readPhase ? readPhase() : ctx.proc.fxDisplay (chain, slot).phase.load (std::memory_order_relaxed);
        if (std::abs (phase - shownPhase) < 1.0e-4f) return;
        shownPhase = phase;
        ++repaintsAsked;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        rbox (g, r, col::field, col::line, 3.f);
        g.setColour (col::faint.withAlpha (0.5f));
        for (int i = 1; i < 4; ++i) g.fillRect (r.getX() + r.getWidth() * (float) i / 4.f, r.getY() + 1.f, 1.f, r.getHeight() - 2.f);
        for (int i = 1; i < 3; ++i) g.fillRect (r.getX() + 1.f, r.getY() + r.getHeight() * (float) i / 3.f, r.getWidth() - 2.f, 1.f);
        const auto& pts = points();
        if (pts.empty()) return;
        juce::Path path;
        const float w = (float) getWidth() - 6.f;
        for (float x = 0.f; x <= w; x += 1.f)
        {
            const auto p = toScreen ({ x / w, cs::shapeAt (pts, x / w) });
            if (x == 0.f) path.startNewSubPath (p); else path.lineTo (p);
        }
        g.setColour (col::accent);
        g.strokePath (path, juce::PathStrokeType (1.5f));
        for (int i = 0; i < (int) pts.size(); ++i)
        {
            const auto box = juce::Rectangle<float> (6.f, 6.f).withCentre (toScreen (pts[(size_t) i]));
            g.setColour (col::warn);
            if (i == selected) g.fillEllipse (box);
            else g.drawEllipse (box.reduced (0.5f), 1.2f);
        }
        if (ui::animations && shownPhase >= 0.f)
        {
            g.setColour (col::text.withAlpha (0.7f));
            g.fillRect (playheadX() - 0.5f, r.getY() + 2.f, 1.f, r.getHeight() - 4.f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        ctx.beginGesture();
        dragging = pointAt (e.position);
        if (dragging >= 0) { select (dragging); return; }
        if (e.getNumberOfClicks() == 1 && (int) points().size() < cs::kMaxShapePoints)
        {
            const auto p = fromScreen (e.position);
            editPoints ([p] (std::vector<cs::ShapePoint>& pts) { pts.push_back (p); }, true);
            dragging = pointAt (e.position);
            select (dragging);
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0 || dragging >= (int) points().size()) return;
        auto p = fromScreen (e.position);
        const int i = dragging;
        const auto& pts = points();
        p.x = juce::jlimit (i > 0 ? pts[(size_t) i - 1].x : 0.f, i + 1 < (int) pts.size() ? pts[(size_t) i + 1].x : 1.f, p.x);
        p.curve = pts[(size_t) i].curve;
        editPoints ([i, p] (std::vector<cs::ShapePoint>& v) { if (i < (int) v.size()) v[(size_t) i] = p; }, true);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = pointAt (e.position);
        if (i < 0 || points().size() <= 2) return;
        editPoints ([i] (std::vector<cs::ShapePoint>& v) { if (i < (int) v.size() && v.size() > 2) v.erase (v.begin() + i); }, false);
        select (-1);
    }
};

//==============================================================================
// The graphs of the 1.8 cards. Each reads its slot from `ctx.view` and is repainted by the card's refresh(),
// that is only when the project changes; nothing here runs on a timer.

// Gain in dB at f of a one-pole high-pass at `low` Hz and low-pass at `high` Hz (0: none), as the effects filter.
inline float onePoleDb (float f, float low, float high)
{
    float g = 1.f;
    if (low > 0.f)  { const float r = f / low;  g *= r / std::sqrt (1.f + r * r); }
    if (high > 0.f) { const float r = f / high; g /= std::sqrt (1.f + r * r); }
    return juce::Decibels::gainToDecibels (g, -60.f);
}

// A graph's field and the frequency axis, 20 Hz to 20 kHz, log; 0 dB under the text row at the top,
// -24 dB at the bottom.
struct FreqAxis
{
    static constexpr float kInset = 7.f;   // a handle at 20 Hz or 20 kHz stays inside the field
    juce::Rectangle<float> r;
    float xOf (float hz) const { return r.getX() + kInset + (r.getWidth() - 2.f * kInset) * std::log (juce::jlimit (20.f, 20000.f, hz) / 20.f) / std::log (1000.f); }
    float hzAt (float x) const { return 20.f * std::pow (1000.f, juce::jlimit (0.f, 1.f, (x - r.getX() - kInset) / (r.getWidth() - 2.f * kInset))); }
    float yOf (float db) const { return r.getY() + 18.f + (r.getHeight() - 21.f) * juce::jlimit (0.f, 1.f, -db / 24.f); }

    void drawGrid (juce::Graphics& g) const
    {
        g.setColour (col::faint.withAlpha (0.5f));
        for (float hz : { 100.f, 1000.f, 10000.f }) g.fillRect (xOf (hz), r.getY() + 1.f, 1.f, r.getHeight() - 2.f);
    }
    void drawResponse (juce::Graphics& g, float low, float high) const
    {
        juce::Path line;
        for (float x = r.getX() + 2.f; x <= r.getRight() - 2.f; x += 2.f)
        {
            const float y = yOf (onePoleDb (hzAt (x), low, high));
            if (x == r.getX() + 2.f) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }
        auto area = line;
        area.lineTo (r.getRight() - 2.f, r.getBottom() - 1.f);
        area.lineTo (r.getX() + 2.f, r.getBottom() - 1.f);
        area.closeSubPath();
        g.setColour (col::accent.withAlpha (0.14f));
        g.fillPath (area);
        g.setColour (col::accent);
        g.strokePath (line, juce::PathStrokeType (1.5f));
    }
};

struct SlotGraph : juce::Component
{
    Context& ctx;
    int chain = 0, slot = 0;
    explicit SlotGraph (Context& c) : ctx (c) {}
    const cs::FxSlot& fx() const { return ctx.view.chains[(size_t) chain].slots[(size_t) slot]; }
    void setKnob (int index, float v, bool gesture)
    {
        const int c = chain, s = slot;
        auto change = [c, s, index, v] (cs::Project& p) { p.chains[(size_t) c].slots[(size_t) s].p[(size_t) index] = juce::jlimit (0.f, 1.f, v); };
        if (gesture) ctx.gestureEdit (change); else ctx.edit (change);
        repaint();
    }
};

// Delay's Tone and Reverb's Pre-EQ: the response of the low and high cut, a handle on each; the handles never cross.
struct RangeGraph : SlotGraph
{
    int lowIndex = 0, highIndex = 0;        // the knobs of the two cuts
    juce::Range<float> lowHz, highHz;       // their ranges, exponential
    int dragging = -1;                      // 0 low, 1 high

    using SlotGraph::SlotGraph;

    static juce::String hzText (float hz)
    {
        if (hz < 999.5f)  return juce::String (juce::roundToInt (hz)) + " Hz";
        if (hz < 9950.f)  return juce::String (hz / 1000.f, 1) + "k Hz";
        return juce::String (juce::roundToInt (hz / 1000.f)) + "k Hz";
    }
    static float toHz (float v, juce::Range<float> r)  { return r.getStart() * std::pow (r.getEnd() / r.getStart(), v); }
    static float toKnob (float hz, juce::Range<float> r) { return std::log (hz / r.getStart()) / std::log (r.getEnd() / r.getStart()); }
    float lowCut() const  { return toHz (fx().p[(size_t) lowIndex], lowHz); }
    float highCut() const { return toHz (fx().p[(size_t) highIndex], highHz); }
    juce::String rangeText() const { return hzText (lowCut()) + " - " + hzText (highCut()); }
    FreqAxis axis() const { return { getLocalBounds().toFloat() }; }
    juce::Point<float> handle (bool high) const
    {
        const float f = high ? highCut() : lowCut();
        return { axis().xOf (f), axis().yOf (onePoleDb (f, lowCut(), highCut())) };
    }

    void paint (juce::Graphics& g) override
    {
        const auto a = axis();
        rbox (g, a.r, col::field, col::line, 3.f);
        a.drawGrid (g);
        a.drawResponse (g, lowCut(), highCut());
        for (int h = 0; h < 2; ++h)
        {
            const auto c = handle (h == 1);
            g.setColour (dragging == h ? col::hot : col::text);
            g.fillEllipse (juce::Rectangle<float> (7.f, 7.f).withCentre (c));
            g.setColour (col::accent);
            g.drawEllipse (juce::Rectangle<float> (7.f, 7.f).withCentre (c), 1.2f);
        }
        drawLabel (g, rangeText(), { 0, 2, getWidth() - 6, 12 }, col::soft, 9.f, juce::Justification::centredRight);
    }

    // the handle nearer the mouse; where they meet, the side the mouse is on
    int handleAt (float x) const
    {
        const float lo = handle (false).x, hi = handle (true).x;
        if (std::abs (hi - lo) < 1.f) return x >= hi ? 1 : 0;
        return std::abs (x - hi) < std::abs (x - lo) ? 1 : 0;
    }
    void moveHandle (int h, float hz, bool gesture)
    {
        if (h == 0) setKnob (lowIndex,  toKnob (juce::jlimit (lowHz.getStart(), juce::jmin (lowHz.getEnd(), highCut()), hz), lowHz), gesture);
        else        setKnob (highIndex, toKnob (juce::jlimit (juce::jmax (highHz.getStart(), lowCut()), highHz.getEnd(), hz), highHz), gesture);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        ctx.beginGesture();
        dragging = handleAt (e.position.x);
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging >= 0) moveHandle (dragging, axis().hzAt (e.position.x), true);
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = -1; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int h = handleAt (e.position.x);
        const int index = h == 0 ? lowIndex : highIndex;
        moveHandle (h, toHz (cs::fxParam (fx(), index).def, h == 0 ? lowHz : highHz), false);
    }
};

// A graph that also shows what the audio thread plays (1.9): its tick() reads the slot's display on the editor's
// timer and repaints only with Animations on, where it can be seen, and when what it shows moved.
struct LiveGraph : SlotGraph
{
    int repaintsAsked = 0;   // the UI test counts them
    using SlotGraph::SlotGraph;
    bool canBeSeen() const   { return ui::canBeSeen (*this); }
    bool live() const        { return ui::animations && canBeSeen(); }
    void askRepaint()        { ++repaintsAsked; repaint(); }
    virtual void tick() {}
};

// Filter: the response at the current Morph and Res, a line at the Cutoff knob and a point on the curve.
// Dragging the point sets Cutoff (across) and Res (up); double-click resets both. With Animations on the curve
// and the point follow the cutoff the envelope and the LFO play.
struct FilterGraph : LiveGraph
{
    std::function<float()> readCutoff;   // for tests; otherwise the processor's display
    float shownCutoff = -1.f;            // Hz; -1: the knob's
    float downRes = 0.f, downY = 0.f, downX = 0.f, downKnobX = 0.f;
    bool dragging = false;

    using LiveGraph::LiveGraph;

    FreqAxis axis() const { return { getLocalBounds().toFloat() }; }
    // +24 dB at the top to -24 dB at the bottom, 4 px in
    float yOf (float db) const
    {
        const auto r = getLocalBounds().toFloat();
        return r.getY() + 4.f + (r.getHeight() - 8.f) * juce::jlimit (0.f, 1.f, (24.f - db) / 48.f);
    }
    float knobHz() const
    {
        const auto& pi = cs::fxParam (fx(), cs::filterp::cutoff);
        return pi.lo * std::pow (pi.hi / pi.lo, fx().p[cs::filterp::cutoff]);
    }
    float playedHz() const { return ui::animations && shownCutoff > 0.f ? shownCutoff : knobHz(); }
    float dbAt (float hz) const
    {
        return cs::filterResponseDb (fx().p[cs::filterp::morph], fx().p[cs::filterp::res], playedHz(), hz);
    }
    juce::Point<float> handle() const
    {
        const float hz = playedHz();
        return { axis().xOf (hz), yOf (dbAt (hz)) };
    }

    void tick() override
    {
        if (! live()) return;
        const float c = readCutoff ? readCutoff() : ctx.proc.fxDisplay (chain, slot).cutoff.load (std::memory_order_relaxed);
        const bool moved = (c > 0.f) != (shownCutoff > 0.f) || (c > 0.f && std::abs (c / shownCutoff - 1.f) > 0.005f);
        if (! moved) return;
        shownCutoff = c > 0.f ? c : -1.f;
        askRepaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto a = axis();
        const auto r = a.r;
        rbox (g, r, col::field, col::line, 3.f);
        a.drawGrid (g);
        g.setColour (col::faint);   // 0 dB, dotted
        for (float x = r.getX() + 3.f; x < r.getRight() - 3.f; x += 4.f) g.fillRect (x, yOf (0.f), 1.5f, 1.f);
        g.setColour (col::faint.withAlpha (0.8f));   // the Cutoff knob
        g.fillRect (a.xOf (knobHz()), r.getY() + 1.f, 1.f, r.getHeight() - 2.f);
        juce::Path line;
        for (float x = r.getX() + 2.f; x <= r.getRight() - 2.f; x += 2.f)
        {
            const float y = yOf (dbAt (a.hzAt (x)));
            if (x == r.getX() + 2.f) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }
        auto area = line;
        area.lineTo (r.getRight() - 2.f, r.getBottom() - 1.f);
        area.lineTo (r.getX() + 2.f, r.getBottom() - 1.f);
        area.closeSubPath();
        g.setColour (col::accent.withAlpha (0.14f));
        g.fillPath (area);
        g.setColour (col::accent);
        g.strokePath (line, juce::PathStrokeType (1.5f));
        const auto box = juce::Rectangle<float> (7.f, 7.f).withCentre (handle());
        g.setColour (dragging ? col::hot : col::text);
        g.fillEllipse (box);
        g.setColour (col::accent);
        g.drawEllipse (box, 1.2f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        ctx.beginGesture();
        dragging = true;
        downRes = fx().p[cs::filterp::res];
        downY = e.position.y;
        downX = e.position.x;
        downKnobX = axis().xOf (knobHz());   // Cutoff moves by the mouse's travel, as Res (1.10)
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto& pi = cs::fxParam (fx(), cs::filterp::cutoff);
        const float hz = juce::jlimit (pi.lo, pi.hi, axis().hzAt (downKnobX + e.position.x - downX));
        const float cut = std::log (hz / pi.lo) / std::log (pi.hi / pi.lo);
        const float res = juce::jlimit (0.f, 1.f, downRes + (downY - e.position.y) / 120.f);
        const int c = chain, sl = slot;
        ctx.gestureEdit ([c, sl, cut, res] (cs::Project& p)
        {
            auto& s = p.chains[(size_t) c].slots[(size_t) sl];
            s.p[cs::filterp::cutoff] = cut;
            s.p[cs::filterp::res] = res;
        });
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        const auto& info = cs::fxInfo (cs::FxType::Filter, fx().mode);
        const float cut = info.params[cs::filterp::cutoff].def, res = info.params[cs::filterp::res].def;
        const int c = chain, sl = slot;
        ctx.edit ([c, sl, cut, res] (cs::Project& p)
        {
            auto& s = p.chains[(size_t) c].slots[(size_t) sl];
            s.p[cs::filterp::cutoff] = cut;
            s.p[cs::filterp::res] = res;
        });
        repaint();
    }
};

// Dynamics: the compressor's gain reduction over the last 4 s (0 dB at the top, -24 dB at the bottom), or
// OTT's three bands, each a bar up or down from its centre for the band's gain change.
struct DynamicsGraph : LiveGraph
{
    std::array<float, 120> history {};       // dB of reduction, read at 30 Hz, newest last
    std::array<float, 3> shownBands {};      // dB
    int shownChain = -1;                     // the chain the history was read from
    std::function<float (int)> readDisplay;  // for tests: -1 the reduction, 0..2 a band; otherwise the processor's display

    using LiveGraph::LiveGraph;

    bool ottShown() const { return fx().mode == 1; }
    static juce::String dbText (float db)
    {
        const float r = std::round (db * 10.f) / 10.f;
        if (r == 0.f) return "0.0 dB";
        return (r > 0.f ? "+" : "") + juce::String (r, 1) + " dB";
    }
    float read (int what) const
    {
        if (readDisplay) return readDisplay (what);
        const auto& d = ctx.proc.fxDisplay (chain, slot);
        return what < 0 ? d.reduction.load (std::memory_order_relaxed) : d.bands[(size_t) what].load (std::memory_order_relaxed);
    }

    // The history is what this card read while it could be seen: hidden, with Animations off or after a
    // switch to another chain it starts again (1.10).
    void forget()
    {
        history.fill (0.f);
        shownBands.fill (0.f);
    }

    void tick() override
    {
        if (! live()) { forget(); return; }   // nothing drawn from it now: no repaint
        if (chain != shownChain) { forget(); shownChain = chain; }
        if (ottShown())
        {
            bool moved = false;
            for (int b = 0; b < 3; ++b)
            {
                const float v = read (b);
                moved = moved || std::abs (v - shownBands[(size_t) b]) > 0.05f;
                shownBands[(size_t) b] = v;
            }
            if (moved) askRepaint();
            return;
        }
        const float v = juce::jmax (0.f, read (-1));
        bool any = v > 0.05f;
        for (float h : history) any = any || h > 0.05f;
        std::copy (history.begin() + 1, history.end(), history.begin());
        history.back() = v;
        if (any) askRepaint();   // something on screen scrolls; a flat line stays as it is
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        rbox (g, r, col::field, col::line, 3.f);
        if (ottShown())
        {
            const char* names[] { "Low", "Mid", "High" };
            const float w = (r.getWidth() - 8.f) / 3.f;
            for (int b = 0; b < 3; ++b)
            {
                const juce::Rectangle<float> p (r.getX() + (w + 4.f) * (float) b, r.getY(), w, r.getHeight());
                if (b > 0)
                {
                    g.setColour (col::line);
                    g.fillRect (p.getX() - 2.5f, r.getY() + 1.f, 1.f, r.getHeight() - 2.f);
                }
                const float cy = p.getCentreY(), half = p.getHeight() * 0.5f - 3.f;
                g.setColour (col::faint.withAlpha (0.5f));
                g.fillRect (p.getX() + 6.f, cy, p.getWidth() - 12.f, 1.f);
                const float db = ui::animations ? shownBands[(size_t) b] : 0.f;
                const float h = half * juce::jlimit (-1.f, 1.f, db / 24.f);
                if (std::abs (h) >= 0.5f)
                {
                    g.setColour (col::accent.withAlpha (0.6f));
                    g.fillRect (juce::Rectangle<float> (p.getX() + 10.f, h > 0.f ? cy - h : cy, p.getWidth() - 20.f, std::abs (h)));
                }
                drawLabel (g, names[b], p.withTrimmedLeft (5.f).withHeight (13.f).toNearestInt(), col::dim, 9.f);
                drawLabel (g, dbText (db), p.withTrimmedRight (5.f).withTrimmedTop (p.getHeight() - 13.f).toNearestInt(),
                           col::soft, 9.f, juce::Justification::centredRight);
            }
            return;
        }
        g.setColour (col::faint.withAlpha (0.5f));
        for (int i = 1; i < 3; ++i) g.fillRect (r.getX() + 1.f, r.getY() + r.getHeight() * (float) i / 3.f, r.getWidth() - 2.f, 1.f);
        const float top = r.getY() + 2.f, h = r.getHeight() - 4.f;
        const float x0 = r.getX() + 2.f, dx = (r.getWidth() - 4.f) / (float) (history.size() - 1);
        juce::Path line;
        for (size_t i = 0; i < history.size(); ++i)
        {
            const float v = ui::animations ? history[i] : 0.f;
            const float y = top + h * juce::jlimit (0.f, 1.f, v / 24.f);
            if (i == 0) line.startNewSubPath (x0, y); else line.lineTo (x0 + dx * (float) i, y);
        }
        auto area = line;
        area.lineTo (x0 + dx * (float) (history.size() - 1), top);
        area.lineTo (x0, top);
        area.closeSubPath();
        g.setColour (col::accent.withAlpha (0.14f));
        g.fillPath (area);
        g.setColour (col::accent);
        g.strokePath (line, juce::PathStrokeType (1.5f));
        const auto text = r.reduced (6.f, 2.f).withTrimmedTop (r.getHeight() - 17.f).toNearestInt();
        drawLabel (g, "Gain reduction", text, col::soft, 9.f);
        drawLabel (g, dbText (ui::animations ? -history.back() : 0.f), text, col::soft, 9.f, juce::Justification::centredRight);
    }
};

// Glitch (1.10): four lanes, Stutter, Drop, Reverse, Octave, with a block for each event in its lane. The events
// are the effect's own hashed schedule, so the lanes show what plays and what will. Playing (Animations on): the
// newest event at the right, scrolling with the song; otherwise the song's first 16 events, still.
struct GlitchGraph : LiveGraph
{
    static constexpr int kColumns = 16, kNameW = 48;
    std::function<double()> readPosition;   // for tests; otherwise the processor's display
    double shownEvent = -1.0;               // the newest event on screen, with its fraction; -1: still

    using LiveGraph::LiveGraph;

    const cs::FxDisplay& display() const { return ctx.proc.fxDisplay (chain, slot); }
    double period() const
    {
        const auto& d = display();
        return cs::glitchPeriod (fx(), (double) d.sampleRate.load (std::memory_order_relaxed),
                                 (double) d.bpm.load (std::memory_order_relaxed));
    }
    int64_t firstEvent() const { return shownEvent < 0.0 ? 0 : (int64_t) std::floor (shownEvent) - kColumns + 1; }
    int actionAt (int64_t event) const { return event < 0 ? 0 : cs::glitchAction (fx(), event, cs::fxSeed (chain, slot)); }
    bool eventAt (int lane, int column) const { return actionAt (firstEvent() + column) == lane + 1; }

    void tick() override
    {
        if (! live()) { shownEvent = -1.0; return; }   // drawn still when it shows again
        const double pos = readPosition ? readPosition() : display().position.load (std::memory_order_relaxed);
        const double event = pos < 0.0 ? -1.0 : pos / period();
        const bool moved = (event < 0.0) != (shownEvent < 0.0) || std::abs (event - shownEvent) > 1.0 / 32.0;
        if (! moved) return;
        shownEvent = event;
        askRepaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        rbox (g, r, col::field, col::line, 3.f);
        const char* names[] { "Stutter", "Drop", "Reverse", "Octave" };
        const float laneH = (r.getHeight() - 4.f) / 4.f, x0 = r.getX() + (float) kNameW;
        const float w = (r.getRight() - 3.f - x0) / (float) kColumns;
        const float scroll = shownEvent < 0.0 ? 0.f : (float) (shownEvent - std::floor (shownEvent));
        g.setColour (col::faint.withAlpha (0.35f));
        for (int lane = 1; lane < 4; ++lane) g.fillRect (r.getX() + 1.f, r.getY() + 2.f + laneH * (float) lane, r.getWidth() - 2.f, 1.f);
        const auto first = firstEvent();
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<float> (x0, r.getY(), r.getRight() - 3.f - x0, r.getHeight()).toNearestInt());
        // one extra column at the right while scrolling: the next event slides in
        for (int lane = 0; lane < 4; ++lane)
        {
            const float y = r.getY() + 2.f + laneH * (float) lane + 2.f;
            for (int c = 0; c <= kColumns; ++c)
            {
                if (actionAt (first + c) != lane + 1) continue;
                int end = c;
                while (end + 1 <= kColumns && actionAt (first + end + 1) == lane + 1) ++end;
                const float a = x0 + w * ((float) c - scroll), b = x0 + w * ((float) end + 1.f - scroll);
                g.setColour (col::accent.withAlpha (0.7f));
                g.fillRoundedRectangle (juce::Rectangle<float> (a + 1.f, y, b - a - 2.f, laneH - 4.f), 1.5f);
                c = end;
            }
        }
        g.restoreState();
        for (int lane = 0; lane < 4; ++lane)
            drawLabel (g, names[lane], juce::Rectangle<float> (r.getX() + 5.f, r.getY() + 2.f + laneH * (float) lane, (float) kNameW - 6.f, laneH).toNearestInt(),
                       col::faint, 8.5f);
    }
};

// Grains (1.10): each grain a line as long as it sounds, brightest in its middle, in the first of six rows free
// when it starts. As Glitch: the effect's own hashed schedule; playing, about 2 s up to now; otherwise the song's
// first 2 s, still.
struct GrainGraph : LiveGraph
{
    static constexpr int kRows = 6, kLookBack = 24;
    static constexpr double kWindowSeconds = 2.0;
    struct Line { int row = 0; float x0 = 0.f, x1 = 0.f; };
    std::function<double()> readPosition;   // for tests; otherwise the processor's display
    double shownPos = -1.0;                 // the song position at the right edge; -1: still

    using LiveGraph::LiveGraph;

    const cs::FxDisplay& display() const { return ctx.proc.fxDisplay (chain, slot); }
    double sampleRate() const    { return (double) display().sampleRate.load (std::memory_order_relaxed); }
    double interval() const      { return cs::grainInterval (fx(), sampleRate(), (double) display().bpm.load (std::memory_order_relaxed)); }
    double windowSamples() const { return kWindowSeconds * sampleRate(); }
    double windowStart() const   { return shownPos < 0.0 ? 0.0 : shownPos - windowSamples(); }
    float xOf (double at) const
    {
        const auto r = getLocalBounds().toFloat();
        return r.getX() + 2.f + (r.getWidth() - 4.f) * (float) ((at - windowStart()) / windowSamples());
    }

    // The grains in the window. Rows: each grain takes the first row free when it starts, counted from
    // kLookBack grains before the window so a row does not jump while the window scrolls.
    const std::vector<Line>& lines() const
    {
        cache.clear();
        const double t0 = windowStart(), t1 = t0 + windowSamples(), step = interval(), sr = sampleRate();
        const auto seed = cs::fxSeed (chain, slot);
        const double longest = 0.4 * 1.8 * sr;   // Size 400 ms, Rnd +80 %
        std::array<int64_t, kRows> freeAt;
        freeAt.fill (std::numeric_limits<int64_t>::min());
        const auto from = juce::jmax ((int64_t) 0, (int64_t) std::floor ((t0 - longest) / step) - kLookBack);
        const auto to = (int64_t) std::floor (t1 / step);
        for (auto k = from; k <= to; ++k)
        {
            const auto e = cs::grainAt (fx(), k, seed, step, sr);
            int row = -1;
            for (int i = 0; i < kRows && row < 0; ++i)
                if (freeAt[(size_t) i] <= e.start) row = i;
            if (row < 0) row = (int) (k % kRows);   // all six busy: share one
            freeAt[(size_t) row] = e.start + e.length;
            if ((double) e.start < t1 && (double) (e.start + e.length) > t0)
                cache.push_back ({ row, xOf ((double) e.start), xOf ((double) (e.start + e.length)) });
        }
        return cache;
    }

    void tick() override
    {
        if (! live()) { shownPos = -1.0; return; }
        const double pos = readPosition ? readPosition() : display().position.load (std::memory_order_relaxed);
        const double at = pos < 0.0 ? -1.0 : pos;
        const bool moved = (at < 0.0) != (shownPos < 0.0) || std::abs (at - shownPos) > windowSamples() / 500.0;
        if (! moved) return;
        shownPos = at;
        askRepaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        rbox (g, r, col::field, col::line, 3.f);
        const float rowH = (r.getHeight() - 6.f) / (float) kRows;
        g.saveState();
        g.reduceClipRegion (r.reduced (2.f).toNearestInt());
        for (const auto& l : lines())
        {
            const float y = r.getY() + 3.f + rowH * ((float) l.row + 0.5f);
            juce::ColourGradient fill (col::accent.withAlpha (0.2f), l.x0, y, col::accent.withAlpha (0.2f), l.x1, y, false);
            fill.addColour (0.5, col::accent.withAlpha (0.95f));
            g.setGradientFill (fill);
            g.fillRect (juce::Rectangle<float> (l.x0, y - 1.f, juce::jmax (1.5f, l.x1 - l.x0), 2.f));
        }
        g.restoreState();
    }

private:
    mutable std::vector<Line> cache;
};

// Distortion: the transfer curve of the mode at the current Drive (Bitcrush: the staircase of its Bits),
// with the straight line dotted behind it; or, on the Tone tab, the tone filter's response.
struct DistortionGraph : SlotGraph
{
    bool showTone = false;
    Btn curveTab, toneTab;

    explicit DistortionGraph (Context& c) : SlotGraph (c)
    {
        for (auto* t : { &curveTab, &toneTab })
        {
            const bool tone = t == &toneTab;
            t->look = Btn::Look::bare;
            t->label = tone ? "Tone" : "Curve";
            t->text (9.f, col::dim);
            t->onClick = [this, tone] { showTone = tone; syncTabs(); repaint(); };
            addAndMakeVisible (*t);
        }
        syncTabs();
    }
    void syncTabs()
    {
        curveTab.ink = showTone ? &col::dim : &col::text;
        toneTab.ink = showTone ? &col::text : &col::dim;
        curveTab.repaint();
        toneTab.repaint();
    }
    bool crush() const { return fx().mode == cs::fxModeCount (cs::FxType::Distortion) - 1; }
    float toneHz() const
    {
        const auto& pi = cs::fxParam (fx(), crush() ? cs::crushp::tone : cs::distp::tone);
        return pi.lo * std::pow (pi.hi / pi.lo, fx().p[(size_t) (crush() ? cs::crushp::tone : cs::distp::tone)]);
    }

    void resized() override
    {
        toneTab.setBounds (getWidth() - 36, 1, 34, 14);
        curveTab.setBounds (getWidth() - 76, 1, 40, 14);
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        rbox (g, r, col::field, col::line, 3.f);
        if (showTone)
        {
            const FreqAxis a { r };
            a.drawGrid (g);
            a.drawResponse (g, 0.f, toneHz());
            return;
        }
        const float cy = r.getCentreY(), half = r.getHeight() * 0.5f - 4.f;
        const float x0 = r.getX() + 3.f, w = r.getWidth() - 6.f;
        g.setColour (col::faint.withAlpha (0.5f));
        g.fillRect (r.getCentreX(), r.getY() + 1.f, 1.f, r.getHeight() - 2.f);
        g.fillRect (r.getX() + 1.f, cy, r.getWidth() - 2.f, 1.f);
        // the straight line, dotted
        g.setColour (col::faint);
        for (float t = 0.f; t <= 1.f; t += 0.025f)
            g.fillRect (x0 + w * t, cy + half - 2.f * half * t, 1.5f, 1.5f);
        const int mode = fx().mode;
        const float drive = fx().p[(size_t) (crush() ? cs::crushp::bits : cs::distp::drive)];
        juce::Path curve;
        const int n = (int) w;
        for (int i = 0; i < n; ++i)
        {
            const float in = -1.f + 2.f * ((float) i + 0.5f) / (float) n;   // never exactly 0
            const float out = juce::jlimit (-1.f, 1.f, cs::distortionCurve (mode, drive, in));
            const juce::Point<float> p (x0 + (float) i + 0.5f, cy - out * half);
            if (i == 0) curve.startNewSubPath (p); else curve.lineTo (p);
        }
        g.setColour (col::accent);
        g.strokePath (curve, juce::PathStrokeType (1.5f));
        if (toneTab.isVisible()) rbox (g, { r.getRight() - 78.f, 2.f, 75.f, 13.f }, col::field, juce::Colours::transparentBlack, 2.f);   // under the tabs
    }
};

// Convolve's impulse responses: five rows of six; click chooses, the wheel scrolls.
struct ImpulseList : SlotGraph
{
    static constexpr int kRows = 5, kCount = 6, kRowH = 14;
    int first = 0;

    using SlotGraph::SlotGraph;

    int rowsShown() const { return kRows; }
    // scroll so the chosen impulse is in view
    void reveal()
    {
        const int chosen = cs::impulseIndex (fx().p[cs::reverbp::impulse]);
        first = juce::jlimit (0, kCount - kRows, juce::jlimit (chosen - kRows + 1, chosen, first));
    }
    juce::Rectangle<int> rowArea (int row) const { return { 0, row * kRowH, getWidth(), kRowH }; }

    void paint (juce::Graphics& g) override
    {
        rbox (g, getLocalBounds().toFloat(), col::field, col::line, 3.f);
        const int chosen = cs::impulseIndex (fx().p[cs::reverbp::impulse]);
        for (int row = 0; row < kRows; ++row)
        {
            const int index = first + row;
            const auto a = rowArea (row);
            if (index == chosen) rbox (g, a.reduced (2, 1).toFloat(), col::chosen, juce::Colours::transparentBlack, 2.f);
            drawLabel (g, cs::impulseName (index), a.withTrimmedLeft (8), index == chosen ? col::text : col::soft, 9.5f);
        }
        // where the five rows sit in the six
        const float h = (float) getHeight() - 4.f;
        g.setColour (col::faint);
        g.fillRoundedRectangle ((float) getWidth() - 4.f, 2.f + h * (float) first / kCount, 2.f, h * (float) kRows / kCount, 1.f);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int row = e.y / kRowH;
        if (row < 0 || row >= kRows || ! getLocalBounds().contains (e.getPosition())) return;
        setKnob (cs::reverbp::impulse, cs::impulseValue (first + row), false);
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (w.deltaY == 0.f) return;
        first = juce::jlimit (0, kCount - kRows, first + (w.deltaY < 0.f ? 1 : -1));
        repaint();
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
    bool graph = true; // a graph fills the box under the header: one ring row; without one, six or more split in two
    int box = -1;      // a knob shown as a value box in the header (Grains' Time), or -1
    std::vector<int> over;   // per slider, the ring column it sits over; empty: right-aligned
};

inline const CardLayout& cardLayout (cs::FxType t)
{
    using namespace cs;
    static const std::array<CardLayout, kFxTypes> table = []
    {
        std::array<CardLayout, kFxTypes> l;
        l[(size_t) FxType::Delay]      = { { delayp::time, delayp::feedback, delayp::flutter, delayp::noise, delayp::mix },
                                           { delayp::duck, delayp::drop }, delayp::sync };
        l[(size_t) FxType::Reverb]     = { { reverbp::preDelay, reverbp::decay, reverbp::size, reverbp::damping, reverbp::mix },
                                           { reverbp::duck }, -1 };
        l[(size_t) FxType::Distortion] = { { distp::drive, distp::tone, crushp::tone, distp::output, distp::mix }, { distp::jitter }, -1 };
        l[(size_t) FxType::Shaper]     = { { shaperp::rate, shaperp::depth }, {}, shaperp::retrig };
        l[(size_t) FxType::Filter]     = { { filterp::cutoff, filterp::res, filterp::morph, filterp::env, filterp::lfo },
                                           { filterp::decay, filterp::rate }, filterp::sync };
        // Compressor: Style, Compress, Makeup, Amount; OTT: Depth, Time, Up, Down, Makeup, Amount (unnamed ones are skipped)
        l[(size_t) FxType::Dynamics]   = { { 0, 1, dynp::up, dynp::down, dynp::makeup, dynp::mix }, { dynp::limit }, -1 };
        l[(size_t) FxType::Glitch]     = { { glitchp::stutter, glitchp::drop, glitchp::reverse, glitchp::octave, glitchp::mix },
                                           { glitchp::rate }, glitchp::sync };
        l[(size_t) FxType::Grains]     = { { grainp::rate, grainp::size, grainp::pitch, grainp::feedback, grainp::mix },
                                           { grainp::rateRnd, grainp::sizeRnd, grainp::octave, grainp::duck }, grainp::sync, true,
                                           grainp::time, { 0, 1, 2, 4 } };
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
    std::array<Btn, 3> toggles;                   // Dynamics: OTT, Auto, Clip in place of the mode box (1.9)
    std::array<Btn, cs::kFxTypes - 1> picks;      // every effect but None
    std::array<Drag, cs::kFxParams> knobs;
    CurveEditor curve;
    Drag bend;          // the shaper's Curve knob: the bend of the selected point's segment
    RangeGraph range;
    DistortionGraph shape;
    ImpulseList impulses;
    FilterGraph filter;
    DynamicsGraph dynamics;
    GlitchGraph glitch;
    GrainGraph grains;
    bool picking = false;

    static constexpr int kHeadY = 7, kHeadH = 20;

    FxSlotView (Context& c, int& chainRef, int index) : ctx (c), chain (chainRef), slot (index), curve (c), range (c), shape (c), impulses (c), filter (c), dynamics (c), glitch (c), grains (c)
    {
        power.look = Btn::Look::bare;
        power.icon = [this] (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour)
        {
            // 1.13, the owner's references: a square key around the power sign. On: filled with the
            // accent, the sign cut out in the card's colour. Off: hollow, a thin frame, the sign dim.
            const bool on = fx().on;
            const auto key = juce::Rectangle<float> (18.f, 18.f).withCentre (r.getCentre());
            if (on)
            {
                g.setColour (col::accent);
                g.fillRoundedRectangle (key, 4.f);
            }
            else
            {
                g.setColour (col::well);
                g.fillRoundedRectangle (key, 4.f);
                g.setColour (col::line);
                g.drawRoundedRectangle (key.reduced (0.5f), 4.f, 1.f);
            }
            // the power sign: an open ring and a bar through its gap
            const auto cen = key.getCentre();
            juce::Path p;
            p.addCentredArc (cen.x, cen.y + 0.5f, 4.8f, 4.8f, 0.f, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
            p.startNewSubPath (cen.x, cen.y - 5.8f);
            p.lineTo (cen.x, cen.y - 0.5f);
            g.setColour (on ? col::panel : col::dim);
            g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        power.onClick = [this] { editSlot ([] (cs::FxSlot& s) { s.on = ! s.on; }); power.repaint(); showPower(); };
        showPower();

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

        const char* toggleNames[] { "OTT", "Auto", "Clip" };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = toggles[(size_t) i];
            b.look = Btn::Look::chip;
            b.text (9.5f, col::soft);
            b.label = toggleNames[i];
            b.padLeft = b.padRight = 2;
            if (i == 0)
            {
                b.isOn = [this] { return fx().mode == 1; };
                b.onClick = [this] { chooseMode (fx().mode == 1 ? 0 : 1); };
                b.setTooltip ("OTT: three bands squashed from above and below; off: a compressor");
            }
            else
            {
                const int param = i == 1 ? cs::dynp::autoGain : cs::dynp::clip;
                b.isOn = [this, param] { return fx().p[(size_t) param] >= 0.5f; };
                b.onClick = [this, param]
                {
                    editSlot ([param] (cs::FxSlot& s) { s.p[(size_t) param] = s.p[(size_t) param] >= 0.5f ? 0.f : 1.f; });
                    refresh();
                };
                b.setTooltip (i == 1 ? "Auto: make up the level the compression takes" : "Clip: clip the output at 0 dB");
            }
            addChildComponent (b);
        }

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
            // 1.13: a value typed in the knob's unit ("250 ms", "2.5k"); not for note values, menus or switches
            k.typed = [this, i] (const juce::String& t) { return cs::fxValueFromText (cs::fxParam (fx(), i), t); };
            k.typable = [this, i] { return cs::fxValueFromText (cs::fxParam (fx(), i), "1") >= 0.f; };
            k.set = [this, i] (float v, const juce::ModifierKeys&)
            {
                const int c_ = chain, s_ = slot;
                ctx.gestureEdit ([c_, s_, i, v] (cs::Project& p) { p.chains[(size_t) c_].slots[(size_t) s_].p[(size_t) i] = v; });
            };
            addChildComponent (k);
        }
        for (auto* b : { &power, &title, &modePrev, &modeName, &modeNext, &button, &close })
            addChildComponent (b);
        bend.style = Drag::Style::ring;
        bend.def = 0.5f;
        bend.get = [this]
        {
            const auto& pts = curve.points();
            const int i = curve.selected;
            return i >= 0 && i < (int) pts.size() ? pts[(size_t) i].curve * 0.5f + 0.5f : 0.5f;
        };
        bend.show = [] (float v)
        {
            const int c = juce::roundToInt ((v * 2.f - 1.f) * 100.f);
            return (c > 0 ? "+" : "") + juce::String (c) + "%";
        };
        bend.begin = [this] { ctx.beginGesture(); };
        bend.set = [this] (float v, const juce::ModifierKeys&)
        {
            const int i = curve.selected;
            if (i >= 0)
                curve.editPoints ([i, v] (std::vector<cs::ShapePoint>& pts) { if (i < (int) pts.size()) pts[(size_t) i].curve = v * 2.f - 1.f; }, true);
        };
        bend.setTooltip ("The bend of the segment after the selected point");
        curve.onSelect = [this] { updateBend(); };
        addChildComponent (bend);
        addChildComponent (curve);
        addChildComponent (range);
        addChildComponent (shape);
        addChildComponent (impulses);
        addChildComponent (filter);
        addChildComponent (dynamics);
        addChildComponent (glitch);
        addChildComponent (grains);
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

    // the power key's tooltip says the state in words too
    void showPower()
    {
        power.setTooltip (fx().on ? "Effect on (filled key): click to bypass it" : "Effect off, bypassed (hollow key): click to switch it on");
    }

    // A new effect with its defaults; None empties the slot.
    void chooseType (cs::FxType t)
    {
        picking = false;
        const bool wet = chain < 2;
        editSlot ([t, wet] (cs::FxSlot& s) { s = cs::defaultSlot (t, 0, wet); });
        curve.selected = -1;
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
        curve.selected = -1;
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
        showPower();
        power.repaint();
        const auto& layout = cardLayout (f.type);
        title.label = cs::fxName (f.type);
        const bool dyn = has && f.type == cs::FxType::Dynamics, lfo = has && f.type == cs::FxType::Filter;
        // the Filter's mode is its LFO's shape: "LFO" and the shape drawn after it
        modeName.label = lfo ? juce::String ("LFO") : has ? juce::String (cs::fxInfo (f.type, f.mode).name) : juce::String();
        modeName.icon = nullptr;
        if (lfo)
        {
            const int shape = f.mode;
            auto* self = &modeName;
            modeName.icon = [shape, self] (juce::Graphics& g, juce::Rectangle<float>, juce::Colour)
            {
                const auto r = self->getLocalBounds().toFloat().reduced (4.f, 0.f);   // the whole button, not the icon square
                const auto text = r.withTrimmedRight (20.f).toNearestInt();
                drawLabel (g, "LFO", text, col::soft, 10.f, juce::Justification::centredRight);
                const juce::Rectangle<float> box (r.getRight() - 18.f, r.getCentreY() - 4.f, 14.f, 8.f);
                juce::Path p;
                for (int i = 0; i <= 28; ++i)
                {
                    const float t = (float) i / 28.f;
                    const float y = shape == 0 ? std::sin (t * juce::MathConstants<float>::twoPi)
                                  : shape == 1 ? 1.f - 4.f * std::abs (std::fmod (t + 0.25f, 1.f) - 0.5f)
                                  : shape == 2 ? 1.f - 2.f * std::fmod (t * 2.f, 1.f)
                                               : (t < 0.5f ? 1.f : -1.f);
                    const juce::Point<float> pt (box.getX() + t * box.getWidth(), box.getCentreY() - y * box.getHeight() * 0.5f);
                    if (i == 0) p.startNewSubPath (pt);
                    else if (shape == 3 && i == 14) { p.lineTo (pt.x, box.getY()); p.lineTo (pt); }
                    else if (shape == 2 && i == 14) { p.lineTo (pt.x, box.getBottom()); p.lineTo (pt.x, box.getY()); }
                    else p.lineTo (pt);
                }
                g.setColour (col::soft);
                g.strokePath (p, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            };
        }
        modeName.setTooltip (lfo ? juce::String ("The LFO's shape: ") + cs::fxInfo (f.type, f.mode).name : juce::String ("How this effect works: pick a mode"));
        button.label = layout.button >= 0 && has ? juce::String (cs::fxParam (f, layout.button).name) : juce::String();
        for (auto* b : { &power, &title, &close }) b->setVisible (has);
        // one mode (Glitch, Grains since 1.10): no mode box
        for (auto* b : { &modePrev, &modeName, &modeNext }) b->setVisible (has && ! dyn && cs::fxModeCount (f.type) > 1);
        for (auto& b : toggles) { b.setVisible (dyn); b.repaint(); }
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
        const bool shaper = f.type == cs::FxType::Shaper;
        const bool twoRows = n >= 6 && ! layout.graph;
        const int perRow = twoRows ? (n + 1) / 2 : n;
        const int cell = 252 / juce::jmax (shaper ? 3 : 4, perRow + (shaper ? 1 : 0));   // the shaper's Curve knob needs 84 px for "Select a point"
        for (int j = 0; j < n; ++j)
        {
            setUp (rings[(size_t) j], Drag::Style::ring);
            const int row = twoRows && j >= perRow ? 1 : 0;
            const int y = twoRows && row == 0 ? 34 : 106;
            knobs[(size_t) rings[(size_t) j]].setBounds (13 + cell * (j - row * perRow), y, cell, 47);
        }
        // sliders on y 84-96, the name before each bar: right-aligned, or each over its knob (Grains)
        int right = 265;
        for (int j = (int) strips.size() - 1; j >= 0; --j)
        {
            const int i = strips[(size_t) j];
            setUp (i, Drag::Style::strip);
            const auto font = pt (9.f);
            // the name or the widest value it shows while dragged
            float label = juce::jmax (juce::GlyphArrangement::getStringWidth (font, knobs[(size_t) i].name),
                                      juce::GlyphArrangement::getStringWidth (font, "100%"));
            for (float v : { 0.f, 0.5f, 1.f })
                label = juce::jmax (label, juce::GlyphArrangement::getStringWidth (font, knobs[(size_t) i].show (v)));
            auto& k = knobs[(size_t) i];
            const auto at = std::find (layout.strips.begin(), layout.strips.end(), i) - layout.strips.begin();
            if (! layout.over.empty() && at < (std::ptrdiff_t) layout.over.size())
            {
                // over its knob: room for the name only; the value takes the whole strip while held
                const int w = cell;
                const float name = juce::GlyphArrangement::getStringWidth (font, k.name);
                k.barWidth = (float) juce::jmax (10, w - 6 - (int) std::ceil (name) - 1);
                k.wholeValue = true;
                k.setBounds (13 + cell * layout.over[(size_t) at], 84, w, 12);
                continue;
            }
            k.barWidth = 40.f;
            k.wholeValue = false;
            const int w = 46 + (int) std::ceil (label) + 2;
            k.setBounds (right - w, 84, w, 12);
            right -= w + 10;
        }
        // the header's value box (Grains' Time)
        if (has && layout.box >= 0)
        {
            setUp (layout.box, Drag::Style::box);
            auto& b = knobs[(size_t) layout.box];
            b.points = 9.5f;
            b.pixels = 160.f;
            layoutHeader();
        }
        curve.chain = chain;
        curve.slot = slot;
        curve.setVisible (shaper);
        if (curve.selected >= (int) curve.points().size()) curve.selected = -1;
        curve.repaint();
        bend.setVisible (has && shaper);
        bend.setBounds (13 + cell * n, 106, cell, 47);
        updateBend();
        for (SlotGraph* graph : { (SlotGraph*) &range, (SlotGraph*) &shape, (SlotGraph*) &impulses, (SlotGraph*) &filter, (SlotGraph*) &dynamics, (SlotGraph*) &glitch, (SlotGraph*) &grains })
        {
            graph->chain = chain;
            graph->slot = slot;
        }
        const bool delay = f.type == cs::FxType::Delay, reverb = f.type == cs::FxType::Reverb;
        if (delay || reverb)
        {
            range.lowIndex = delay ? cs::delayp::lowCut : cs::reverbp::lowCut;
            range.highIndex = delay ? cs::delayp::highCut : cs::reverbp::highCut;
            const auto& lo = cs::fxParam (f, range.lowIndex);
            const auto& hi = cs::fxParam (f, range.highIndex);
            range.lowHz = { lo.lo, lo.hi };
            range.highHz = { hi.lo, hi.hi };
        }
        range.setVisible (delay || reverb);
        shape.setVisible (f.type == cs::FxType::Distortion);
        impulses.setVisible (reverb && cs::fxParam (f, cs::reverbp::impulse).name != nullptr);
        if (impulses.isVisible()) impulses.reveal();
        filter.setVisible (f.type == cs::FxType::Filter);
        filter.repaint();
        dynamics.setVisible (f.type == cs::FxType::Dynamics);
        dynamics.repaint();
        glitch.setVisible (f.type == cs::FxType::Glitch);
        glitch.repaint();
        grains.setVisible (f.type == cs::FxType::Grains);
        grains.repaint();
        for (auto* graph : { (juce::Component*) &range, (juce::Component*) &shape, (juce::Component*) &impulses }) graph->repaint();
        for (auto* b : { &power, &title, &modePrev, &modeName, &modeNext, &button, &close }) b->repaint();
        repaint();
    }

    void updateBend()
    {
        const bool on = curve.selected >= 0;
        bend.name = on ? "Curve" : "Select a point";
        bend.setEnabled (on);   // a disabled ring draws itself dimmed
        bend.repaint();
    }

    // The header from both ends: power and name at the left, × and the button at the right, the mode centred
    // in what is left between the grip and the button.
    void layoutHeader()
    {
        power.setBounds (7, kHeadY, 20, kHeadH);
        const float nameW = juce::GlyphArrangement::getStringWidth (pt (11.f), title.label);
        title.setBounds (27, kHeadY, (int) std::ceil (nameW) + 8, kHeadH);
        close.setBounds (getWidth() - 27, kHeadY, 20, kHeadH);
        if (toggles[0].isVisible())   // Dynamics: OTT, Auto, Clip from × leftwards
        {
            int x = close.getX() - 2;
            for (int i = 2; i >= 0; --i)
            {
                auto& b = toggles[(size_t) i];
                const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (pt (9.5f), b.label)) + 14;
                x -= w;
                b.setBounds (x, kHeadY + 1, w, kHeadH - 2);
                x -= 4;
            }
            return;
        }
        const int buttonW = juce::jmax (46, (int) std::ceil (juce::GlyphArrangement::getStringWidth (pt (9.5f), button.label)) + 14);
        int right = button.isVisible() ? close.getX() - 4 - buttonW : close.getX();
        if (button.isVisible()) button.setBounds (right, kHeadY + 1, buttonW, kHeadH - 2);
        const int boxIndex = cardLayout (fx().type).box;
        if (boxIndex >= 0 && knobs[(size_t) boxIndex].isVisible())
        {
            auto& b = knobs[(size_t) boxIndex];
            float widest = 0.f;   // the name and the widest value it shows
            for (float v : { 0.f, 0.5f, 1.f })
                widest = juce::jmax (widest, juce::GlyphArrangement::getStringWidth (pt (b.points), b.name + "  " + b.show (v)));
            const int w = (int) std::ceil (widest) + 14;
            right -= 4 + w;
            b.setBounds (right, kHeadY + 1, w, kHeadH - 2);
        }
        const int left = gripArea().getRight() + 4, room = right - 4 - left;
        const float modeW = juce::GlyphArrangement::getStringWidth (pt (10.f), modeName.label) + (modeName.icon ? 20.f : 0.f);
        const int w = juce::jmin ((int) std::ceil (modeW) + 8, room - 28);
        const int x = left + (room - (w + 28)) / 2;
        modePrev.setBounds (x, kHeadY, 14, kHeadH);
        modeName.setBounds (x + 14, kHeadY, w, kHeadH);
        modeNext.setBounds (x + 14 + w, kHeadY, 14, kHeadH);
    }

    void resized() override
    {
        curve.setBounds (graphArea());
        range.setBounds (graphArea());
        shape.setBounds (graphArea());
        impulses.setBounds (147, 99, 118, ImpulseList::kRows * ImpulseList::kRowH);
        filter.setBounds (graphArea());
        dynamics.setBounds (graphArea());
        glitch.setBounds (graphArea());
        grains.setBounds (graphArea());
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

    // the shapers' playheads (Animations on, this tab showing)
    void tick()
    {
        for (auto& s : slots)
        {
            if (s->curve.isVisible()) s->curve.tick();
            if (s->filter.isVisible()) s->filter.tick();
            if (s->dynamics.isVisible()) s->dynamics.tick();
            if (s->glitch.isVisible()) s->glitch.tick();
            if (s->grains.isVisible()) s->grains.tick();
        }
    }

    // Hidden, the graphs are not ticked: what they read before is stale when the tab shows again (1.10).
    void visibilityChanged() override
    {
        for (auto& s : slots)
        {
            s->dynamics.forget();
            s->glitch.shownEvent = -1.0;
            s->grains.shownPos = -1.0;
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
