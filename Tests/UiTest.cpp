// Drives the editor without a window: synthetic mouse events, drops, and PNG snapshots.
//   ChopShopUiTest [snapshot-folder]
#include "TestUtil.h"
#include "Core/AudioFiles.h"
#include "UI/Editor.h"

constexpr int KeyboardViewMaxFirst = ui::KeyboardView::kMaxFirst;

using namespace cs;
using juce::File;
using juce::ModifierKeys;

constexpr double kSr = 48000.0;
static File shots;

static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> at, juce::Point<float> down,
                               ModifierKeys mods = ModifierKeys::leftButtonModifier, int clicks = 1)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), at, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
             &c, &c, now, down, now, clicks, at.getDistanceFrom (down) > 2.f };
}
static void click (juce::Component& c, juce::Point<float> at, ModifierKeys mods = ModifierKeys::leftButtonModifier)
{
    c.mouseDown (mouse (c, at, at, mods));
    c.mouseUp (mouse (c, at, at, mods));
}
static void click (juce::Component& c) { click (c, c.getLocalBounds().toFloat().getCentre()); }
static void doubleClick (juce::Component& c, juce::Point<float> at)
{
    c.mouseDoubleClick (mouse (c, at, at, ModifierKeys::leftButtonModifier, 2));
}
static void drag (juce::Component& c, juce::Point<float> from, juce::Point<float> to,
                  ModifierKeys mods = ModifierKeys::leftButtonModifier)
{
    c.mouseDown (mouse (c, from, from, mods));
    c.mouseDrag (mouse (c, to, from, mods));
    c.mouseUp (mouse (c, to, from, mods));
}
static void drop (juce::DragAndDropTarget& target, const juce::var& what, juce::Point<int> at)
{
    target.itemDropped ({ what, nullptr, at });
}

// For the user manual: SSX_SHOT_THEME draws the snapshots in that theme (the checks keep theirs),
// SSX_SHOT_SCALE at that many pixels a point (2 for print)
static void snapshot (ChopShopEditor& editor, const char* name)
{
    if (shots == File()) return;
    const auto theme = juce::SystemStats::getEnvironmentVariable ("SSX_SHOT_THEME", {});
    const float scale = juce::jlimit (1.f, 4.f, juce::SystemStats::getEnvironmentVariable ("SSX_SHOT_SCALE", "1").getFloatValue());
    const auto kept = ui::activeTheme.name;
    if (theme.isNotEmpty()) editor.setTheme (theme);
    const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, scale);
    if (theme.isNotEmpty()) editor.setTheme (kept);
    const auto file = shots.getChildFile (juce::String (name) + ".png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (image, out);
}

static void writeImage (const juce::Image& image, const juce::String& name)
{
    if (shots == File()) return;
    const auto file = shots.getChildFile (name + ".png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (image, out);
}

// WCAG contrast ratio of two colours, 1 to 21
static double contrast (juce::Colour a, juce::Colour b)
{
    auto luminance = [] (juce::Colour c)
    {
        auto lin = [] (double v) { return v <= 0.03928 ? v / 12.92 : std::pow ((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin (c.getFloatRed()) + 0.7152 * lin (c.getFloatGreen()) + 0.0722 * lin (c.getFloatBlue());
    };
    const double x = luminance (a), y = luminance (b);
    return (std::max (x, y) + 0.05) / (std::min (x, y) + 0.05);
}

// the backdrop alone, at `scale` times its logical size
static juce::Image paintBackdrop (ui::Backdrop& back, float scale = 1.f)
{
    juce::Image image (juce::Image::RGB, juce::roundToInt ((float) back.getWidth() * scale),
                       juce::roundToInt ((float) back.getHeight() * scale), true, juce::SoftwareImageType());
    juce::Graphics g (image);
    g.addTransform (juce::AffineTransform::scale (scale));
    back.paintEntireComponent (g, false);
    return image;
}

// the share of pixels in `area` more than 8 levels away from `c` in some channel
static double offShare (const juce::Image& image, juce::Rectangle<int> area, juce::Colour c)
{
    int off = 0;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
        {
            const auto p = image.getPixelAt (x, y);
            off += (std::abs (p.getRed() - c.getRed()) > 8 || std::abs (p.getGreen() - c.getGreen()) > 8
                    || std::abs (p.getBlue() - c.getBlue()) > 8) ? 1 : 0;
        }
    return (double) off / (double) juce::jmax (1, area.getWidth() * area.getHeight());
}

static void makeLibrary (const File& root)
{
    auto write = [&] (const char* path, std::shared_ptr<Sample> s)
    {
        const auto f = root.getChildFile (path);
        f.getParentDirectory().createDirectory();
        writeWav (f, s->audio, kSr);
    };
    write ("Perc/Clicks 120.wav", makeHits (8, 2.0, kSr));
    write ("Perc/Rolls.wav", makeHits (16, 2.0, kSr));
    write ("Bass/Low Stabs.wav", makeHits (6, 240.0 / 150.0, kSr));
    write ("Melody/Chords.wav", makeChord ({ 50, 53, 57 }, 240.0 / 128.0, kSr));
    write ("Melody/Clicks 120.wav", makeHits (4, 2.0, kSr));   // the same name as a file in Perc
}

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1)
    {
        shots = File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        shots.createDirectory();
    }
    {
        // every icon file loads, and a contact sheet: each icon at its own size and at 3x
        bool loaded = true;
        for (const auto* icon : ui::icons::all)
        {
            const auto& l = ui::icons::load (*icon);
            const bool ok = ! l.shapes.empty() && l.w > 0.f && l.h > 0.f;
            if (! ok) std::printf ("  icon %s did not load\n", icon->file);
            loaded = loaded && ok;
        }
        CHECK (loaded, "every icon file loads");
        if (shots != File())
        {
            constexpr int cols = 8, cw = 150, ch = 90;
            const int count = (int) std::size (ui::icons::all);
            juce::Image sheet (juce::Image::ARGB, cols * cw, (count + cols - 1) / cols * ch, true);
            {   // the drawing reaches the image when the context ends
            juce::Graphics g (sheet);
            g.fillAll (ui::col::space);
            for (int i = 0; i < count; ++i)
            {
                const auto& icon = *ui::icons::all[i];
                const auto cell = juce::Rectangle<float> ((float) (i % cols * cw), (float) (i / cols * ch), (float) cw, (float) ch);
                const auto size = ui::iconSize (icon);
                ui::drawIconAt (g, icon, cell.getTopLeft().translated (20.f, 26.f), ui::col::accent);
                const auto big = juce::Rectangle<float> (size.x * 3.f, size.y * 3.f).withCentre (cell.getTopLeft().translated (95.f, 34.f));
                g.setColour (ui::col::panel);
                g.fillRect (big);
                ui::drawIcon (g, icon, big, ui::col::text);
                ui::drawLabel (g, juce::String (icon.file).upToFirstOccurrenceOf (".", false, false), cell.withTrimmedTop (68.f).toNearestInt(),
                               ui::col::dim, 9.f, juce::Justification::centred);
            }
            }
            const auto file = shots.getChildFile ("00_icons.png");
            file.deleteFile();
            juce::FileOutputStream out (file);
            juce::PNGImageFormat().writeImageToStream (sheet, out);
        }
    }

    {
        // 1.7.1: titles (17 pt and up) in Pixelify Sans, every other text in Departure Mono, tooltips in Inter
        auto face = [] (const juce::Font& f) { return f.getTypefacePtr() != nullptr ? f.getTypefacePtr()->getName() : juce::String(); };
        CHECK (face (ui::pt (19.f, ui::Weight::semibold)).startsWith ("Pixelify Sans") && face (ui::pt (17.f)).startsWith ("Pixelify Sans")
                   && face (ui::pt (16.f)).startsWith ("Departure Mono") && face (ui::pt (9.5f, ui::Weight::bold)).startsWith ("Departure Mono")
                   && face (ui::font (13.f)).startsWith ("Departure Mono"),
               "titles in Pixelify Sans, other text in Departure Mono");
        ui::LookAndFeel look;
        CHECK (face (juce::Font (juce::FontOptions (look.getTypefaceForFont (juce::Font (juce::FontOptions (12.f)))))).startsWith ("Departure Mono"),
               "JUCE's own widgets (menus, text boxes) in Departure Mono");
        CHECK (face (ui::LookAndFeel::tooltipFont()) == "Inter", "tooltips stay in Inter");

        // the wordmark in square pixels: its C stays open where the O is closed
        CHECK (ui::pixelTextCells ("CHOPCORN") == 54 && ui::pixelTextCells ({}) == 0, "the wordmark is 5 cells a letter, 2 between");
        {
            // 1.11.1: "SampleSlicerX" as written, in Departure Mono (the owner's pick: the loop names' face),
            // centred where the old one was, between the tabs and Undo
            const auto font = ui::Root::wordmarkFont();
            const auto area = ui::Root::wordmarkArea();
            const float w = juce::GlyphArrangement::getStringWidth (font, ui::kWordmark);
            std::printf ("wordmark: %s, %.1f px wide in %d..%d, %.1f px high\n", font.getTypefaceName().toRawUTF8(), w, area.getX(), area.getRight(),
                         font.getHeight());
            CHECK (juce::String (ui::kWordmark) == "SampleSlicerX" && font.getTypefaceName().contains ("Departure")
                       && w <= (float) area.getWidth() && area.getX() >= 357 + 40 && area.getRight() <= 1086 - 40
                       && std::abs (area.getCentreX() - 597) <= 1,
                   "the wordmark reads SampleSlicerX in Departure Mono and fits the footer");
        }
        juce::Image mark (juce::Image::RGB, 200, 40, true);
        {
            juce::Graphics g (mark);
            g.fillAll (juce::Colours::black);
            ui::drawPixelText (g, "CO", { 10.f, 20.f }, 3.f, juce::Colours::white);
        }
        // C from x 10 to 25, O from 31 to 46; rows 2 to 4 of 7 are y 16.5 to 25.5
        const bool cOpen = mark.getPixelAt (23, 20).getBrightness() < 0.1f && mark.getPixelAt (11, 20).getBrightness() > 0.9f;
        const bool oClosed = mark.getPixelAt (44, 20).getBrightness() > 0.9f && mark.getPixelAt (32, 20).getBrightness() > 0.9f;
        CHECK (cOpen && oClosed, "the wordmark's C is open on the right, the O closed");
        writeImage (mark, "00_wordmark_check");
    }

    {
        // a knob's gestures come in pairs, one at a time: the host records them
        ui::Drag d;
        float v = 0.2f;
        int open = 0, most = 0, begun = 0;
        d.get = [&] { return v; };
        d.set = [&] (float x, const ModifierKeys&) { v = x; };
        d.begin = [&] { ++begun; most = juce::jmax (most, ++open); };
        d.end = [&] { --open; };
        d.def = 0.5f;
        d.setBounds (0, 0, 40, 40);
        const juce::Point<float> at (20.f, 20.f);
        juce::MouseWheelDetails up {};
        up.deltaY = 0.1f;
        d.mouseDown (mouse (d, at, at));
        d.mouseWheelMove (mouse (d, at, at), up);
        CHECK (most == 1 && open == 1 && v == 0.2f, "the wheel waits while a knob is held");
        d.mouseUp (mouse (d, at, at));
        d.mouseWheelMove (mouse (d, at, at, {}), up);
        CHECK (most == 1 && open == 0 && begun == 2 && v > 0.2f, "and then turns it");
        // a double click as JUCE sends it: the second mouseUp comes before mouseDoubleClick
        most = 0;
        click (d, at);
        click (d, at);
        doubleClick (d, at);
        CHECK (most == 1 && open == 0 && v == 0.5f, "a double-click's gestures do not overlap");
    }

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("chopshop_ui_" + juce::Uuid().toString());
    const auto libDir = temp.getChildFile ("lib");
    makeLibrary (libDir);

    ChopShopEditor::rememberSettings = false;   // the size and theme the user picked stay out of the tests
    ui::recordOverflow = true;                  // every label drawn from here on is checked for fitting its box
    {
        ChopShopProcessor proc (temp.getChildFile ("settings"));
        proc.setPlayConfigDetails (0, 2, kSr, 256);
        proc.prepareToPlay (kSr, 256);
        std::unique_ptr<ChopShopEditor> editor (dynamic_cast<ChopShopEditor*> (proc.createEditor()));
        CHECK (editor != nullptr, "editor created");
        if (editor == nullptr) return testResult();
        auto& root = *editor->root;
        auto& view = root.ctx.view;
        auto& cells = view.pattern.cells;
        auto& grid = root.sequence.grid;

        CHECK (root.orbs.choose.isVisible(), "empty state offers a loop");
        {
            // 1.7.1: Drag Audio's text stops short of its icon, for one pass and for eight
            auto& drag = root.top.drag;
            const bool clear = drag.labelArea().getRight() + 4 <= drag.iconArea().getX();
            drag.laps = 8;
            drag.createComponentSnapshot (drag.getLocalBounds());   // the fit check sees the "x8" text
            drag.laps = 1;
            CHECK (clear && ! ui::overflowed.joinIntoString ("|").contains ("Drag"), "Drag Audio's text clears its icon");
        }
        snapshot (*editor, "01_empty");

        {
            // Space plays and stops while the DAW is stopped
            const float was = root.ctx.param (ids::play);
            CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)) && root.ctx.param (ids::play) != was, "Space starts the sequence");
            CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)) && root.ctx.param (ids::play) == was, "Space again stops it");
            CHECK (! editor->keyPressed (juce::KeyPress ('a')), "other keys are left to the host");

            // the settings button (1.11: a gear): interface size in fixed steps
            CHECK (root.top.settingsBtn.glyph == &ui::icons::gear && root.top.settingsBtn.getTooltip() == "Settings", "the settings button is a gear");
            click (root.top.settingsBtn);
            auto* settings = root.overlay != nullptr ? dynamic_cast<ui::SettingsPanel*> (root.overlay->content.get()) : nullptr;
            CHECK (settings != nullptr && settings->sizes[2].isOn(), "the settings button opens Settings, at 100 %");
            CHECK (juce::String (CHOPSHOP_VERSION).matchesWildcard ("*.*.*", true)
                       && ui::versionText() == "SampleSlicerX " + juce::String (CHOPSHOP_VERSION),
                   "Settings names the version");
            CHECK (ChopShopEditor::settingsFile().getDefaultFile().getFileName() == "SampleSlicerX.settings"
                       && ChopShopEditor::settingsFile().getDefaultFile().getParentDirectory().getFileName() == "SampleSlicerX",
                   "the window's settings live in the SampleSlicerX folder");
            if (settings != nullptr)
            {
                snapshot (*editor, "01a_settings");
                // 1.8: three tabs, Display first; the panel keeps one height
                using Tab = ui::SettingsPanel::Tab;
                CHECK (settings->tab == Tab::display && settings->sizes[0].isVisible() && settings->animate.isVisible()
                           && ! settings->themeChips[0]->isVisible(),
                       "settings opens on Display");
                click (settings->tabs[1]);
                int chips = 0;
                for (auto* c : settings->themeChips) chips += c->isVisible() ? 1 : 0;
                CHECK (settings->tab == Tab::theme && chips == 11 && ! settings->sizes[0].isVisible() && ! settings->animate.isVisible(),
                       "the Theme tab shows 11 themes");
                snapshot (*editor, "01b_settings_theme");
                click (settings->tabs[2]);
                // 1.11: the version alone; the font licences travel as files in the plugin's Resources folder
                CHECK (settings->tab == Tab::about && ui::SettingsPanel::aboutLines() == juce::StringArray { ui::versionText() }
                           && ! settings->sizes[0].isVisible() && ! settings->themeChips[0]->isVisible(),
                       "About shows the version alone");
                snapshot (*editor, "01c_settings_about");
                bool fits = settings->getHeight() == ui::SettingsPanel::preferredHeight() && settings->getBottom() < ui::kHeight;
                for (int t = 0; t < 3; ++t)
                {
                    click (settings->tabs[(size_t) t]);
                    (void) settings->createComponentSnapshot (settings->getLocalBounds());   // the fit check sees every label
                    for (auto* c : settings->getChildren())
                        fits = fits && (! c->isVisible() || c->getBottom() <= settings->getHeight() - 8);
                    fits = fits && settings->contentBottom() <= settings->getHeight() - 8;
                }
                CHECK (fits, "the panel's height fits every tab");
                click (settings->tabs[2]);
                root.closeOverlay();
                click (root.top.settingsBtn);
                settings = root.overlay != nullptr ? dynamic_cast<ui::SettingsPanel*> (root.overlay->content.get()) : nullptr;
                CHECK (settings != nullptr && settings->tab == Tab::about, "the tab last used opens again");
                if (settings == nullptr) return testResult();
                click (settings->tabs[0]);
                {
                    const auto file = temp.getChildFile ("animations.settings");
                    ChopShopEditor::testSettings = file;
                    ChopShopEditor::rememberSettings = true;
                    click (settings->animate);
                    juce::PropertiesFile saved (file, ChopShopEditor::settingsFile());
                    CHECK (! ui::animations && ! settings->animate.isOn() && saved.containsKey ("animations")
                               && ! saved.getBoolValue ("animations", true),
                           "Animations off is saved");
                    click (settings->animate);
                    ChopShopEditor::rememberSettings = false;
                    ChopShopEditor::testSettings = juce::File();
                    CHECK (ui::animations, "and on again");
                }
                click (settings->sizes[0]);
                CHECK (editor->getWidth() == 640 && editor->getHeight() == 380 && settings->sizes[0].isOn(), "interface at 50 %");
                click (settings->sizes[8]);
                CHECK (editor->getWidth() == 3840 && editor->getHeight() == 2280, "interface at 300 %");
                click (settings->sizes[2]);
                CHECK (editor->getWidth() == 1280, "and back to 100 %");

                // themes: every one listed, a click repaints everything in it, the default comes back
                CHECK (settings->themeChips.size() == (int) ui::themes().size() && settings->themeChips[0]->isOn(),
                       "Settings lists the themes, the active one chosen");
                CHECK (settings->getHeight() == ui::SettingsPanel::preferredHeight() && settings->getBottom() < ui::kHeight,
                       "the theme list fits in the panel and the window");
                {
                    // 1.11: Koke, Ruri, Plum ember and Leaf blur removed; the others keep their order
                    const char* names[] { "Original", "Akane", "Kyoto dusk", "Moss light", "Aurora field", "Low tide",
                                          "Fuji morning", "Shrine gate", "Riso halftone", "Halftone cyan", "Night halftone" };
                    bool same = ui::themes().size() == std::size (names);
                    for (size_t i = 0; same && i < std::size (names); ++i) same = ui::themes()[i].name == names[i];
                    CHECK (same, "eleven themes, the halftone ones last");
                    int dotted = 0;
                    for (const auto& t : ui::themes()) dotted += (! t.dots.empty() && t.dotAlpha > 0.f) ? 1 : 0;
                    CHECK (dotted == 3 && ui::themes()[8].dots.size() >= 2 && ui::themes()[7].dots.empty(),
                           "the three halftone themes draw dots; the others stars");
                }
                const auto defaultSpace = ui::col::space;
                click (*settings->themeChips[1]);
                const auto shot = editor->createComponentSnapshot (editor->getLocalBounds());
                const bool backdrop = shot.getPixelAt (1276, 250) == ui::col::space || shot.getPixelAt (1250, 262) == ui::col::space;
                CHECK (ui::activeTheme.name == "Akane" && ui::col::space != defaultSpace && settings->themeChips[1]->isOn()
                           && ! settings->themeChips[0]->isOn() && backdrop,
                       "a theme chip switches the colours on screen");
                CHECK (root.strip.startBox.findColour (juce::TextEditor::backgroundColourId) == ui::col::lane,
                       "the strip's start box takes the theme too");
                click (*settings->themeChips[0]);
                CHECK (ui::activeTheme.name == "Original" && ui::col::space == defaultSpace, "and back to the original");
                // 1.7: Fuji morning is the default: for a first start, an unknown name and the old name "Default"
                CHECK (! ui::setTheme ({}) && ui::activeTheme.name == "Fuji morning", "no saved theme gives Fuji morning");
                CHECK (! ui::setTheme ("No such theme") && ui::activeTheme.name == "Fuji morning", "an unknown theme name gives Fuji morning");
                CHECK (! ui::setTheme ("Default") && ui::activeTheme.name == "Fuji morning", "the 1.4 to 1.6 name Default gives Fuji morning");
                bool gone = true;
                for (const char* removed : { "Koke", "Ruri", "Plum ember", "Leaf blur" })
                    gone = gone && ! ui::setTheme (removed) && ui::activeTheme.name == "Fuji morning";
                CHECK (gone, "a theme removed in 1.11 opens Fuji morning");
                editor->setTheme ("Original");   // the screens below are checked in the design's colours
            }
            root.closeOverlay();
        }
        click (root.orbs.choose);
        CHECK (root.overlay != nullptr, "library opens");
        snapshot (*editor, "02_library_no_folder");
        root.closeOverlay();

        proc.setLibraryFolder (libDir);
        CHECK (proc.library.waitUntilAnalysed (30000), "library analysed");
        click (root.top.library);
        auto* lib = root.overlay != nullptr ? dynamic_cast<ui::LibraryPanel*> (root.overlay->content.get()) : nullptr;
        CHECK (lib != nullptr && lib->rows.size() == 5, "library lists the folder");
        snapshot (*editor, "03_library");
        if (lib != nullptr)
        {
            click (*lib, lib->categoryRow (1).getCentre().toFloat());
            CHECK (lib->rows.size() == 1 && lib->rows[0].category == "Bass", "category filter");
        }
        root.closeOverlay();

        proc.loadLoop (libDir.getChildFile ("Perc/Clicks 120.wav"));
        root.ctx.sync();
        CHECK (view.loadedCount() == 1 && ! cells.empty() && ! root.orbs.choose.isVisible(), "loop shown with a sequence");
        CHECK (root.addSample.isVisible() && root.info.slot() == 0
                   && root.addSample.getRight() + 43 == juce::roundToInt (root.orbs.orbBounds (0).getX()) + root.orbs.getX(),
               "the loop column shows the loop; Add a sample sits left of the circle");
        {
            const auto label = ui::AddSample::labelArea();
            CHECK (label.getY() >= ui::AddSample::kCircle
                       && juce::GlyphArrangement::getStringWidth (ui::pt (ui::AddSample::kLabelPoints), "Add a sample") <= (float) label.getWidth()
                       && root.addSample.getHeight() >= label.getBottom(),
                   "Add a sample: the label sits under the circle and fits");
            CHECK (root.addSample.getY() + ui::AddSample::kCircle / 2
                       == juce::roundToInt (root.orbs.orbBounds (0).getCentreY() + (float) root.orbs.getY()) + 6,
                   "the circle keeps its place");
            click (root.addSample, label.getCentre().toFloat());
            CHECK (dynamic_cast<ui::LibraryPanel*> (root.overlay != nullptr ? root.overlay->content.get() : nullptr) != nullptr,
                   "a click on the label opens the library too");
            root.closeOverlay();
        }
        click (root.addSample);
        CHECK (dynamic_cast<ui::LibraryPanel*> (root.overlay != nullptr ? root.overlay->content.get() : nullptr) != nullptr,
               "+ Add loop opens the library");
        if (auto* again = dynamic_cast<ui::LibraryPanel*> (root.overlay != nullptr ? root.overlay->content.get() : nullptr))
        {
            CHECK (std::count_if (again->rows.begin(), again->rows.end(), [&] (const LibraryEntry& e) { return again->isAdded (e); }) == 1,
                   "the loaded loop shows as Added, not another file of the same name");
            const auto broken = temp.getChildFile ("broken.wav");
            broken.replaceWithText ("not audio");
            CHECK (! again->load (broken) && again->notice.isNotEmpty() && root.overlay != nullptr,
                   "a file that cannot be loaded says so, and the library stays open");
        }
        root.closeOverlay();
        while (view.pattern.bars > 1) click (root.sequence.half);   // the first random pattern may be two bars

        // 1.7.2: the pattern is picked at random, so which name the chooser shows differs from run to run;
        // draw every one of them
        {
            auto& choose = root.sequence.choose;
            juce::StringArray cut;
            for (int i = 0; i < patterns::kPresets; ++i)
            {
                const int before = ui::overflowed.size();
                choose.label = patterns::presetName (i);
                (void) choose.createComponentSnapshot (choose.getLocalBounds());
                if (ui::overflowed.size() > before) cut.add (choose.label);
            }
            root.sequence.refresh();
            if (! cut.isEmpty()) std::printf ("  names cut in the chooser: %s\n", cut.joinIntoString (", ").toRawUTF8());
            CHECK (cut.isEmpty(), "the pattern chooser shows every pattern's name whole");
        }

        // sequence editing
        click (root.sequence.choose);
        auto* presets = root.overlay != nullptr ? dynamic_cast<ui::PresetPanel*> (root.overlay->content.get()) : nullptr;
        CHECK (presets != nullptr, "preset picker opens");
        snapshot (*editor, "04_presets");
        if (presets != nullptr)
        {
            click (presets->slicesTab);
            CHECK (presets->groups[0].isVisible() && ! presets->density.isVisible(), "slice patterns tab");
            snapshot (*editor, "04a_presets_slices");
            click (presets->groups[6]);
            CHECK (presets->section == 6, "a group button jumps to its section");
            click (presets->rhythmsTab);
            click (*presets, presets->item (0).getCentre().toFloat());   // four on the floor
        }
        root.closeOverlay();
        CHECK (cells.size() == 4 && view.pattern.preset == 0, "preset applied");

        click (root.sequence.choose);
        auto* presetPanel = dynamic_cast<ui::PresetPanel*> (root.overlay->content.get());
        if (presetPanel != nullptr)
            click (*presetPanel, presetPanel->item (2).getCentre().toFloat());   // sixteenths
        root.closeOverlay();
        CHECK (cells.size() == 16, "sixteenths for the zoom checks");
        {
            juce::MouseWheelDetails notch {};
            notch.deltaY = 0.1f;
            const auto at = grid.cellBounds (5).getCentre();
            const double stepUnder = grid.stepPos (at.x);
            for (int i = 0; i < 3; ++i) grid.mouseWheelMove (mouse (grid, at, at, {}), notch);
            CHECK (grid.zoomed() && std::abs (grid.stepPos (at.x) - stepUnder) < 0.01, "wheel zooms the sequence around the pointer");
            const double before = grid.firstStep();
            grid.mouseWheelMove (mouse (grid, at, at, ModifierKeys::shiftModifier), notch);
            CHECK (grid.firstStep() < before, "shift-wheel scrolls the sequence");
            const auto r = grid.cellBounds (6);
            click (grid, r.getCentre());
            CHECK (root.ctx.selectedCell == 6, "clicks find the right cell while zoomed");
            snapshot (*editor, "04c_sequence_zoom");
            grid.setView (0.0, 1.0e9);
            CHECK (! grid.zoomed(), "and back to the whole pattern");
        }
        click (root.undo);
        CHECK (cells.size() == 4 && view.pattern.preset == 0, "and undo brings the preset back");
        {
            // a cell's waveform is whole and mirrored round one line, as the keyboard strip: below the
            // tags and the <> tab, clear of the lane's bottom edge
            const auto shot = grid.createComponentSnapshot (grid.getLocalBounds());
            const auto ref = patterns::refOf (view, cells[2]);
            const auto colour = ui::sliceColour (ref.loop, (float) ref.slice / (float) view.loops[(size_t) ref.loop].starts.size());
            const auto r = grid.cellBounds (2).toNearestInt();
            int top = shot.getHeight(), bottom = -1, columns = 0;
            float lowCentre = 1.0e9f, highCentre = -1.0e9f;
            for (int x = r.getX() + 4; x < r.getRight() - 4; ++x)
            {
                int t = -1, b = -1;
                for (int y = 0; y < shot.getHeight(); ++y)
                {
                    const auto p = shot.getPixelAt (x, y);
                    if (std::abs (p.getRed() - colour.getRed()) <= 24 && std::abs (p.getGreen() - colour.getGreen()) <= 24
                        && std::abs (p.getBlue() - colour.getBlue()) <= 24)
                    {
                        if (t < 0) t = y;
                        b = y;
                    }
                }
                if (t < 0) continue;
                ++columns;
                top = juce::jmin (top, t);
                bottom = juce::jmax (bottom, b);
                lowCentre = juce::jmin (lowCentre, (float) (t + b) * 0.5f);
                highCentre = juce::jmax (highCentre, (float) (t + b) * 0.5f);
            }
            CHECK (columns > 10 && top >= (int) ui::CellGrid::kTop + 15 && bottom <= shot.getHeight() - 4
                       && highCentre - lowCentre <= 1.5f,
                   "a cell's waveform is whole and balanced round its middle");
            if (columns <= 10 || bottom > shot.getHeight() - 4 || highCentre - lowCentre > 1.5f)
                std::printf ("  wave columns %d, top %d, bottom %d of %d, centres %.1f..%.1f\n",
                             columns, top, bottom, shot.getHeight(), lowCentre, highCentre);
        }
        {
            // Tight (1.8): its text, and its fade drawn on the cells from the player's own numbers
            auto& tight = root.macros.knobs[3];
            CHECK (tight.show (0.3f) == "OUT 40%" && tight.show (0.81f) == "IN 62%" && tight.show (0.5f) == "0%",
                   "Tight reads OUT 40% and IN 62%");

            const auto ref = patterns::refOf (view, cells[2]);
            const auto colour = ui::sliceColour (ref.loop, (float) ref.slice / (float) view.loops[(size_t) ref.loop].starts.size());
            const auto r = grid.cellBounds (2).toNearestInt();
            // contrast against the empty lane above the wave, in each column of the wave's band
            const int bandTop = (int) ui::CellGrid::kTop + 16, bandBottom = grid.getHeight() - 5;
            auto ink = [&] (const juce::Image& shot, int x)
            {
                const auto bg = shot.getPixelAt (x, bandTop - 3);
                int sum = 0;
                for (int y = bandTop; y < bandBottom; ++y)
                {
                    const auto p = shot.getPixelAt (x, y);
                    sum += std::abs (p.getRed() - bg.getRed()) + std::abs (p.getGreen() - bg.getGreen()) + std::abs (p.getBlue() - bg.getBlue());
                }
                return sum;
            };
            root.ctx.setParam (ids::tight, 0.5f);
            root.tick();
            const auto plain = grid.createComponentSnapshot (grid.getLocalBounds());
            int first = -1, last = -1;   // the columns the wave covers, its thin tail included
            for (int x = r.getX() + 3; x < r.getRight() - 1; ++x)
                if (ink (plain, x) > 60) { if (first < 0) first = x; last = x; }
            root.ctx.setParam (ids::tight, 0.3f);   // -0.4: the last 0.6 x 0.4 of the hit goes
            root.tick();
            const auto cut = grid.createComponentSnapshot (grid.getLocalBounds());
            const int from = last - juce::roundToInt (0.6f * 0.4f * (float) (last - first)) + 2;
            int before = 0, after = 0;
            for (int x = from; x < last; ++x) { before += ink (plain, x); after += ink (cut, x); }
            std::printf ("Tight -0.4: contrast in the cut part %d, was %d (columns %d..%d)\n", after, before, from, last);
            CHECK (first >= 0 && last - from > 4 && after < before * 7 / 10, "a cell shows Tight's fade");

            root.ctx.setParam (ids::tight, 0.5f);
            root.tick();
            const auto back = grid.createComponentSnapshot (grid.getLocalBounds());
            bool same = back.getWidth() == plain.getWidth();
            for (int y = 0; same && y < back.getHeight(); ++y)
                for (int x = 0; same && x < back.getWidth(); ++x)
                    same = back.getPixelAt (x, y) == plain.getPixelAt (x, y);
            CHECK (same, "at Tight 0 the cell is as in 1.7.2");
        }

        const float h = (float) grid.getHeight();
        auto mid = [&] (int cell, float x = 0.5f) { const auto r = grid.cellBounds (cell); return juce::Point<float> (r.getX() + r.getWidth() * x, h * 0.55f); };

        click (grid, mid (1));
        CHECK (root.ctx.selectedCell == 1 && root.sequence.bar.isVisible(), "click selects a cell");

        {
            // 1.13.4: the right button locks; twice, it neither cuts a cell nor adds one
            const auto at = mid (0, 0.3f);
            const auto right = ModifierKeys (ModifierKeys::rightButtonModifier);
            const bool undo = root.ctx.proc.shared.canUndo();
            grid.mouseDoubleClick (mouse (grid, at, at, right, 2));
            CHECK (cells.size() == 4 && root.ctx.proc.shared.canUndo() == undo, "a right double-click cuts no cell");
            // no undo while a mouse button is down: a drag holds on to its cell
            const auto keys = ModifierKeys::currentModifiers;
            root.ctx.edit ([] (Project& p) { patterns::deleteCell (p, 3); });
            ModifierKeys::currentModifiers = ModifierKeys::leftButtonModifier;
            CHECK (editor->keyPressed (juce::KeyPress ('z', ModifierKeys::commandModifier, 0)) && cells.size() == 3, "Ctrl+Z waits until a drag is over");
            ModifierKeys::currentModifiers = keys;
            const auto r = grid.cellBounds (2);
            const juce::Point<float> gap (r.getRight() + r.getWidth() * 0.5f, r.getCentreY());
            grid.mouseDoubleClick (mouse (grid, gap, gap, right, 2));
            CHECK (cells.size() == 3, "a right double-click adds no cell in a gap");
            editor->keyPressed (juce::KeyPress ('z', ModifierKeys::commandModifier, 0));
            CHECK (cells.size() == 4, "and then Ctrl+Z works");
            // nor Delete: the drag would go on with the cell after the one removed
            grid.mouseDown (mouse (grid, mid (1), mid (1)));
            ModifierKeys::currentModifiers = ModifierKeys::leftButtonModifier;
            CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)) && cells.size() == 4, "Delete waits until a drag is over");
            ModifierKeys::currentModifiers = keys;
            grid.mouseUp (mouse (grid, mid (1), mid (1)));
            CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)) && cells.size() == 3, "and then Delete works");
            while (cells.size() < 4 && root.ctx.proc.shared.canUndo()) click (root.undo);
            // the DAW loads a state with fewer cells while an edge is dragged
            for (const bool right : { true, false })
            {
                const auto last = grid.cellBounds (3);
                const juce::Point<float> edge (right ? last.getRight() - 2.f : last.getX() + 2.f, h * 0.55f);
                root.ctx.selectedCell = 1;
                grid.mouseDown (mouse (grid, edge, edge));
                CHECK (grid.zone == (right ? ui::CellGrid::Zone::rightEdge : ui::CellGrid::Zone::leftEdge), "an edge is held");
                root.ctx.proc.shared.edit ([] (Project& p) { p.pattern.cells.resize (2); });
                const auto to = edge.translated (right ? -last.getWidth() * 0.5f : last.getWidth() * 0.5f, 0.f);
                grid.mouseDrag (mouse (grid, to, edge));
                grid.mouseUp (mouse (grid, to, edge));
                CHECK (cells.size() == 2, "an edge whose cell went away: nothing happens");
                while (cells.size() < 4 && root.ctx.proc.shared.canUndo()) click (root.undo);
            }
            root.ctx.selectedCell = 1;
        }

        const auto slicesBefore = view.loops[0].starts.size();
        const auto firstSlice = patterns::refOf (view, cells[0]);
        doubleClick (grid, mid (0, 0.3f));                   // 1.2 steps in: the nearest line is step 1
        CHECK (cells.size() == 5 && cells[0].length == 1 && cells[1].start == 1 && cells[1].length == 3,
               "double-click cuts a cell on the nearest grid line");
        CHECK (patterns::refOf (view, cells[1]) == firstSlice && cells[1].skip > 0.f && view.loops[0].starts.size() == slicesBefore
                   && root.ctx.selectedCell == 1,
               "the second part plays on from the cut, the loop keeps its slices, the part is selected");
        snapshot (*editor, "04b_cut");
        click (root.undo);
        CHECK (cells.size() == 4, "undo");
        click (root.redo);
        CHECK (cells.size() == 5, "redo");
        click (root.undo);

        // the handles belong to the selected cell
        auto handle = grid.fadeInHandle (0);
        {
            click (grid, mid (1));
            int under = -1;
            CHECK (grid.hit (handle, under) != ui::CellGrid::Zone::fadeIn && grid.hit (grid.gateHandle (0), under) != ui::CellGrid::Zone::gate,
                   "an unselected cell has no handles");
        }
        click (grid, mid (0));
        drag (grid, handle, { grid.cellBounds (0).getCentreX(), handle.y });
        CHECK (std::abs (cells[0].fadeIn - 0.5f) < 0.05f && cells[1].fadeIn == 0.f, "drag fade-in handle");
        click (grid, mid (1));
        handle = grid.fadeOutHandle (1);
        drag (grid, handle, { grid.cellBounds (1).getX() + grid.cellBounds (1).getWidth() * 0.4f, handle.y },
              ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::commandModifier));
        CHECK (cells[0].fadeOut > 0.4f && cells[3].fadeOut > 0.5f, "ctrl-drag applies to every cell");
        click (grid, mid (0));
        doubleClick (grid, grid.fadeInHandle (0));
        CHECK (cells[0].fadeIn == 0.f, "double-click resets a handle");
        {
            // 1.11, as the original: Tight moves the cells' own fade handles; a handle then sets the cell's own share
            doubleClick (grid, grid.fadeOutHandle (0));
            const auto r = grid.cellBounds (0);
            const float atRest = grid.fadeOutHandle (0).x;
            root.ctx.setParam (ids::tight, 0.3f);   // -0.4: keeps 0.76 of the hit, fades out its last 0.2
            root.tick();
            const auto moved = grid.fadeOutHandle (0);
            std::printf ("fade-out handle: %.1f at Tight 0, %.1f at Tight -0.4\n", atRest, moved.x);
            CHECK (cells[0].fadeOut == 0.f && std::abs (moved.x - (r.getX() + r.getWidth() * 0.76f * 0.8f - 3.f)) < 0.5f && moved.x < atRest - 10.f,
                   "turning Tight moves a cell's fade-out handle");
            drag (grid, moved, { r.getX() + r.getWidth() * 0.76f * 0.5f + 3.f, moved.y });   // half the kept part
            CHECK (std::abs (cells[0].fadeOut - 0.3f) < 0.03f && std::abs (grid.fadeOutHandle (0).x - (r.getX() + r.getWidth() * 0.76f * 0.5f)) < 4.f,
                   "a dragged handle stores the cell's own share and lands where it was dropped");
            int under = -1;
            CHECK (grid.hit (grid.fadeOutHandle (0), under) == ui::CellGrid::Zone::fadeOut, "the moved handle is the one the mouse finds");
            doubleClick (grid, grid.fadeOutHandle (0));
            root.ctx.setParam (ids::tight, 0.5f);
            root.tick();
            CHECK (cells[0].fadeOut == 0.f && grid.fadeOutHandle (0).x == atRest, "at Tight 0 the handle is back at the cell's end");
        }

        click (grid, mid (2));
        handle = grid.gateHandle (2);
        drag (grid, handle, { grid.cellBounds (2).getX() + grid.cellBounds (2).getWidth() * 0.5f, handle.y });
        CHECK (std::abs (cells[2].gate - 0.5f) < 0.05f, "drag gate handle");

        const auto edge = juce::Point<float> (grid.cellBounds (3).getRight() - 2.f, h * 0.5f);
        drag (grid, edge, { grid.cellBounds (3).getCentreX(), h * 0.5f });
        CHECK (cells[3].length == 2, "drag right edge resizes");

        const auto first = patterns::refOf (view, cells[0]), second = patterns::refOf (view, cells[1]);
        drag (grid, mid (0), mid (1));
        CHECK (patterns::refOf (view, view.pattern.cells[0]) == second && patterns::refOf (view, view.pattern.cells[1]) == first,
               "drag moves a cell onto another");
        {
            // 1.13.3: the body follows the pointer by whole steps over its own place; Ctrl copies;
            // Ctrl+Z, Ctrl+Y and Ctrl+Shift+Z undo and redo
            const int at = cells[3].start, len = cells[3].length;
            const size_t count = cells.size();
            const float one = grid.stepWidth();
            drag (grid, mid (3), mid (3).translated (one, 0.f));
            CHECK (cells[3].start == at + 1 && cells[3].length == len, "drag a cell one step: it moves one step");
            const auto ref = patterns::refOf (view, cells[3]);
            drag (grid, mid (3), mid (3).translated (-one, 0.f), ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::commandModifier));
            CHECK (cells.size() == count + 1 && cells[3].start == at && cells[4].start == at + 1
                       && patterns::refOf (view, cells[3]) == ref && patterns::refOf (view, cells[4]) == ref,
                   "ctrl-drag copies the cell, the cell stays");
            const auto ctrl = ModifierKeys::commandModifier;
            CHECK (editor->keyPressed (juce::KeyPress ('z', ctrl, 0)) && cells.size() == count, "Ctrl+Z undoes");
            CHECK (editor->keyPressed (juce::KeyPress ('y', ctrl, 0)) && cells.size() == count + 1, "Ctrl+Y redoes");
            editor->keyPressed (juce::KeyPress ('z', ctrl, 0));
            CHECK (editor->keyPressed (juce::KeyPress ('z', ModifierKeys (ctrl | ModifierKeys::shiftModifier), 0)) && cells.size() == count + 1,
                   "Ctrl+Shift+Z redoes");
            editor->keyPressed (juce::KeyPress ('z', ctrl, 0));
            editor->keyPressed (juce::KeyPress ('z', ctrl, 0));
            CHECK (cells.size() == count && cells[3].start == at, "undo puts the cell back");
            grid.mouseMove (mouse (grid, mid (3), mid (3), {}));
            CHECK (grid.getTooltip().contains ("Ctrl-drag: copy"), "the cell says Ctrl copies");
        }
        {
            // the <> tab on the selected cell: drag slides the audio, Alt every cell, Ctrl moves the slice
            click (grid, mid (1));
            const auto tab = grid.slideTab (1).getCentre();
            int under = -1;
            CHECK (grid.hit (tab, under) == ui::CellGrid::Zone::slide && under == 1, "the selected cell has a <> tab");
            CHECK (grid.slideTab (1).getBottom() <= ui::CellGrid::kTop + 1.f && grid.slideTab (1).getY() >= 0.f,
                   "1.13: the tab stands in the bar.beat row above the cell, off the waveform");
            grid.mouseMove (mouse (grid, tab, tab, {}));
            CHECK (grid.getTooltip().contains ("slide the audio"), "the tab says what it does");
            float lo = 0.f, hi = 0.f;
            patterns::slideRange (view, view.pattern.cells[1], lo, hi);
            const float way = hi > 0.f ? -1.f : 1.f;          // left brings later audio in
            drag (grid, tab, tab.translated (way * grid.stepWidth(), 0.f));
            CHECK (view.pattern.cells[1].slide != 0.f && view.pattern.cells[0].slide == 0.f, "drag the tab: the cell's audio slides");
            snapshot (*editor, "04d_slide");
            click (root.undo);
            CHECK (view.pattern.cells[1].slide == 0.f, "and undo puts it back");

            click (grid, mid (1));
            drag (grid, tab, tab.translated (-0.5f * grid.stepWidth(), 0.f), ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::altModifier));
            int slid = 0;
            for (auto& c : view.pattern.cells) slid += c.slide != 0.f ? 1 : 0;
            CHECK (slid >= 2, "alt-drag: every cell slides together");
            click (grid, mid (1));
            grid.mouseDoubleClick (mouse (grid, tab, tab, ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::altModifier), 2));
            slid = 0;
            for (auto& c : view.pattern.cells) slid += c.slide != 0.f ? 1 : 0;
            CHECK (slid == 0, "alt-double-click: every cell back in place");

            click (grid, mid (1));
            const auto a = patterns::refOf (view, view.pattern.cells[1]), b = patterns::refOf (view, view.pattern.cells[3]);
            drag (grid, tab, mid (3), ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::commandModifier));
            CHECK (patterns::refOf (view, view.pattern.cells[3]) == a && patterns::refOf (view, view.pattern.cells[1]) == b
                       && root.ctx.selectedCell == 3,
                   "ctrl-drag the tab: the slice moves to the other cell");
            click (root.undo);
        }

        click (grid, mid (0), ModifierKeys::rightButtonModifier);
        CHECK (view.pattern.cells[0].locked, "right-click locks");
        click (root.top.randomize);
        CHECK (! cells.empty() && cells[0].locked && cells[0].start == 0, "randomize keeps the locked cell");

        click (root.sequence.choose);
        presets = dynamic_cast<ui::PresetPanel*> (root.overlay->content.get());
        click (*presets, presets->item (1).getCentre().toFloat());       // eighths
        root.closeOverlay();

        drop (grid, ui::sliceDrag ({ 0, 7 }), { (int) grid.cellBounds (2).getCentreX(), 40 });
        CHECK (patterns::refOf (view, view.pattern.cells[2]) == (SliceRef { 0, 7 }), "drop a slice on a cell");

        click (grid, mid (3));
        auto& bar = root.sequence.bar;
        click (bar.bus1);
        CHECK (view.pattern.cells[3].bus1, "cell bar: bus 1");
        drag (bar.pitch, { 30.f, 12.f }, { 30.f, -23.f });
        CHECK (view.pattern.cells[3].pitch > 0, "cell bar: pitch drag");
        doubleClick (bar.pitch, { 30.f, 12.f });
        CHECK (view.pattern.cells[3].pitch == 0, "cell bar: double-click resets");
        {
            juce::MouseWheelDetails notch {};
            notch.deltaY = 0.1f;
            auto wheel = [&] (juce::Component& c) { c.mouseWheelMove (mouse (c, { 10.f, 10.f }, { 10.f, 10.f }, {}), notch); };
            wheel (bar.pitch);
            wheel (bar.repeats);
            CHECK (view.pattern.cells[3].pitch == 1 && view.pattern.cells[3].repeats == 2, "wheel: one step per notch");
            wheel (root.sequence.division);
            CHECK (view.pattern.division == 24, "wheel: the grid moves one step (1/16 to 1/16T)");
            notch.deltaY = -0.1f;
            wheel (root.sequence.division);
            wheel (bar.pitch);
            wheel (bar.repeats);
            CHECK (view.pattern.division == 16 && view.pattern.cells[3].pitch == 0 && view.pattern.cells[3].repeats == 1,
                   "wheel: and back down");
        }
        click (bar.lock);
        CHECK (view.pattern.cells[3].locked && bar.lock.isOn(), "cell bar: lock icon");
        click (bar.lock);
        CHECK (! view.pattern.cells[3].locked, "and unlock");
        const auto count = cells.size();
        click (bar.remove);
        CHECK (view.pattern.cells.size() == count - 1 && root.ctx.selectedCell == -1, "cell bar: delete");
        {
            click (grid, mid (1));
            const auto before = cells.size();
            grid.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
            CHECK (cells.size() == before - 1 && root.ctx.selectedCell == 1, "Delete removes the selected cell and selects the next");
            grid.keyPressed (juce::KeyPress (juce::KeyPress::backspaceKey));
            CHECK (cells.size() == before - 2, "and again");
            click (root.undo);
            click (root.undo);
            CHECK (cells.size() == before, "undo brings them back");
        }

        click (root.sequence.rndClear);
        auto* rnd = dynamic_cast<ui::RndClearPanel*> (root.overlay->content.get());
        CHECK (rnd != nullptr, "rnd / clear opens");
        if (rnd != nullptr)
        {
            click (rnd->rnd[2]);
            click (rnd->rnd[1]);
            click (rnd->rnd[0]);
            snapshot (*editor, "05_rnd_clear");
            click (rnd->clear[2]);
            bool single = true;
            for (auto& c : view.pattern.cells) single = single && (c.repeats == 1 || c.locked);
            CHECK (single, "clear repeats");
            click (rnd->rnd[0]);
            click (rnd->rnd[2]);
            click (rnd->rnd[4]);
        }
        root.closeOverlay();

        click (root.sequence.gridSettings);
        CHECK (! root.sequence.swing.isVisible() && ! root.sequence.lock.isVisible() && root.sequence.rndClear.isVisible()
                   && ! root.sequence.gridSettings.isOn(), "the sliders button hides the grid settings");
        snapshot (*editor, "05b_grid_settings_hidden");
        click (root.sequence.gridSettings);
        CHECK (root.sequence.swing.isVisible() && root.sequence.unit.isVisible() && root.sequence.gridSettings.isOn(), "and shows them again");

        {
            // x2 / /2 change the speed, as in the original; the bar count has its own box
            const auto before = view.pattern.cells;
            const int total = view.pattern.totalSteps();
            click (root.sequence.twice);
            CHECK (view.pattern.bars == 2 && view.pattern.totalSteps() == 2 * total && view.pattern.cells.size() == before.size()
                       && view.pattern.cells.back().length == 2 * before.back().length,
                   "x2: half speed, everything twice as long");
            CHECK (root.sequence.twice.getTooltip().startsWith ("Half speed"), "x2 says what it does");
            click (root.sequence.half);
            CHECK (view.pattern.bars == 1 && view.pattern.cells.size() == before.size() && view.pattern.cells.back().start == before.back().start,
                   "/2: double speed brings it back");
            auto& barsBox = root.sequence.bars;
            barsBox.mouseWheelMove (mouse (barsBox, { 10.f, 10.f }, { 10.f, 10.f }, {}), juce::MouseWheelDetails { 0.f, 1.f, false, false, false });
            CHECK (view.pattern.bars == 2 && view.pattern.cells.size() == 2 * before.size(), "the bars box: more bars repeat the pattern");
            click (root.undo);
            CHECK (view.pattern.bars == 1, "and undo");
        }

        auto& seq = root.sequence;
        {
            const auto before = view.pattern.cells;
            click (seq.shiftMode);
            CHECK (seq.shiftBySlice && seq.shiftMode.label == "Slice" && seq.gridRight.getTooltip().startsWith ("Slice:"),
                   "shift mode switches to slice");
            snapshot (*editor, "05a_shift_slice");
            click (seq.gridRight);
            std::vector<int> free;
            for (int i = 0; i < (int) before.size(); ++i)
                if (! before[(size_t) i].locked) free.push_back (i);
            bool places = view.pattern.cells.size() == before.size();
            for (size_t i = 0; places && i < before.size(); ++i)
                places = view.pattern.cells[i].start == before[i].start && view.pattern.cells[i].length == before[i].length;
            CHECK (places && free.size() > 1 && view.pattern.cells[(size_t) free[1]].pid == before[(size_t) free[0]].pid,
                   "shift by slice keeps the rhythm");
            click (root.undo);
            click (seq.shiftMode);
            CHECK (! seq.shiftBySlice && seq.shiftMode.label == "Grid", "and back to grid");
        }

        const auto cellCount = view.pattern.cells.size();
        drag (seq.unit, { 17.f, 13.f }, { 17.f, 160.f });
        CHECK (view.pattern.beatUnit == 1, "time signature unit goes down to 1");
        drag (seq.unit, { 17.f, 13.f }, { 17.f, -160.f });
        CHECK (view.pattern.beatUnit == 16, "and up to 16");
        doubleClick (seq.unit, { 17.f, 13.f });
        CHECK (view.pattern.beatUnit == 4, "double-click resets it to 4");
        for (int i = 0; i < 3; ++i) click (root.undo);
        CHECK (view.pattern.beatUnit == 4 && view.pattern.cells.size() == cellCount, "undo brings back the clipped cells");

        // macros, guide, global pitch
        drag (root.macros.knobs[3], { 20.f, 30.f }, { 20.f, -18.f });
        CHECK (proc.macros().tight > 0.2f, "macro knob drives its parameter");
        auto& rndPitch = root.macros.knobs[4];
        CHECK (rndPitch.getTooltip().isNotEmpty() && rndPitch.show (0.f).endsWith ("0 st"), "macro knobs explain themselves");
        root.macros.knobs[3].mouseEnter (mouse (root.macros.knobs[3], { 20.f, 30.f }, { 20.f, 30.f }, {}));
        snapshot (*editor, "06a_macro_hover");
        root.macros.knobs[3].mouseExit (mouse (root.macros.knobs[3], { -5.f, 30.f }, { -5.f, 30.f }, {}));
        click (root.macros.options);
        auto* scalePanel = root.overlay != nullptr ? dynamic_cast<ui::ScalePanel*> (root.overlay->content.get()) : nullptr;
        CHECK (scalePanel != nullptr && proc.macros().scale == patterns::kOctaves, "scale panel opens on Octaves");
        if (scalePanel != nullptr)
        {
            click (scalePanel->scales[1]);
            CHECK (proc.macros().scale == 1, "choose a scale");
            snapshot (*editor, "06_scales");
            click (*scalePanel, scalePanel->keyBounds (1).getCentre().toFloat());
            CHECK (proc.macros().scale == patterns::kCustomScale
                       && patterns::scaleMask (patterns::kCustomScale, proc.macros().notes) == (patterns::scaleMask (1) | 2),
                   "clicking a key adds that note");
            click (*scalePanel, scalePanel->keyBounds (1).getCentre().toFloat());
            CHECK (proc.macros().notes == patterns::scaleMask (1), "and removes it again");
            click (scalePanel->upOnly);
            CHECK (! proc.macros().bipolar, "up only");
            click (scalePanel->upDown);
            snapshot (*editor, "06b_scale_custom");
        }
        root.closeOverlay();
        click (root.top.guide);
        auto* guide = dynamic_cast<ui::GuidePanel*> (root.overlay->content.get());
        if (guide != nullptr) click (guide->types[4]);
        snapshot (*editor, "07_guide");
        root.closeOverlay();
        CHECK (view.guide.type == GuideType::Dubstep, "guide chosen");
        click (root.top.guide);
        guide = dynamic_cast<ui::GuidePanel*> (root.overlay->content.get());
        if (guide != nullptr)
        {
            click (guide->types[8]);
            CHECK (view.guide.type == GuideType::Metronome, "last guide in the menu");
            click (guide->types[4]);
        }
        root.closeOverlay();
        drag (root.top.pitch, { 30.f, 20.f }, { 30.f, -5.f });
        CHECK (view.globalPitch == 3, "global pitch knob");
        click (root.top.midiOnly);
        CHECK (! proc.macros().sequence && root.top.midiOnly.isOn(), "MIDI only button");
        click (root.top.midiOnly);
        CHECK (proc.macros().sequence, "and off again");

        // 1.12: with no tempo from a host (Standalone) the tempo under Play is a box for the internal tempo
        {
            auto& box = root.top.tempo;
            auto internal = [&] { return proc.apvts.getRawParameterValue (ids::bpm)->load(); };
            const juce::MouseWheelDetails up { 0.f, 1.f, false, false, false };
            root.top.tick();
            CHECK (box.isVisible() && box.getBounds() == root.top.bpmArea() && box.valueText() == "130 BPM"
                   && box.getTooltip().isNotEmpty(), "the tempo box shows the internal tempo");
            box.mouseWheelMove (mouse (box, { 20.f, 8.f }, { 20.f, 8.f }, {}), up);
            CHECK (std::abs (internal() - 131.f) < 0.01f && box.valueText() == "131 BPM", "the wheel moves the tempo one BPM");
            drag (box, { 60.f, 8.f }, { 60.f, -12.f });
            const float dragged = internal();
            CHECK (std::abs (dragged - 141.f) < 0.01f, "dragging up 20 px adds 10 BPM, in whole BPM");
            drag (box, { 60.f, 8.f }, { 60.f, -3.f }, ModifierKeys (ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier));
            CHECK (std::abs (internal() - 142.4f) < 0.01f && box.valueText() == "142.4 BPM", "Shift drags in tenths");
            doubleClick (box, { 60.f, 8.f });
            CHECK (std::abs (internal() - 130.f) < 0.01f, "a double-click puts 130 back");

            // 1.13: right-click types a tempo; Enter applies (tenths kept), Esc and text without a number do nothing
            CHECK (box.getTooltip().contains ("Right-click to type"), "the tooltip says a value can be typed");
            click (box, { 60.f, 8.f }, ModifierKeys::rightButtonModifier);
            CHECK (box.typing() && box.entry->isVisible() && box.entry->getText() == "130 BPM" && std::abs (internal() - 130.f) < 0.01f,
                   "right-click opens a text field with the tempo, and changes nothing");
            box.entry->setText ("142,4");
            box.entry->onReturnKey();
            CHECK (! box.typing() && std::abs (internal() - 142.4f) < 0.01f && box.valueText() == "142.4 BPM", "typing 142,4 sets 142.4 BPM");
            click (box, { 60.f, 8.f }, ModifierKeys::rightButtonModifier);
            box.entry->setText ("200");
            box.entry->onEscapeKey();
            CHECK (! box.typing() && std::abs (internal() - 142.4f) < 0.01f, "Esc leaves the tempo as it was");
            click (box, { 60.f, 8.f }, ModifierKeys::rightButtonModifier);
            box.entry->setText ("fast");
            box.entry->onReturnKey();
            CHECK (std::abs (internal() - 142.4f) < 0.01f, "text without a number changes nothing");
            click (box, { 60.f, 8.f }, ModifierKeys::rightButtonModifier);
            box.entry->setText ("999");
            box.entry->onReturnKey();
            CHECK (std::abs (internal() - 240.f) < 0.01f, "a tempo past the range is held at 240");
            doubleClick (box, { 60.f, 8.f });

            struct TempoHead : juce::AudioPlayHead
            {
                juce::Optional<PositionInfo> getPosition() const override
                {
                    PositionInfo p;
                    p.setBpm (150.0);
                    return p;
                }
            } head;
            juce::AudioBuffer<float> b (2, 256);
            juce::MidiBuffer none;
            proc.setPlayHead (&head);
            proc.processBlock (b, none);
            root.top.tick();
            CHECK (! box.isVisible() && root.top.shownBpm == 150, "a host's tempo is shown, not edited");
            proc.setPlayHead (nullptr);
            proc.processBlock (b, none);
            root.top.tick();
            CHECK (box.isVisible() && box.valueText() == "130 BPM", "and the box comes back without one");
        }

        // three loops, then play a bit so the playhead and highlight show
        proc.loadLoop (libDir.getChildFile ("Bass/Low Stabs.wav"));
        proc.loadLoop (libDir.getChildFile ("Melody/Chords.wav"));
        root.ctx.sync();

        // 1.10: three circles as a triangle (one at the top centre, two below), four as a 2 x 2 grid
        {
            auto& orbs = root.orbs;
            // 1.11, as the original: no line under any circle while nothing is pointed at
            auto inkUnder = [&orbs]
            {
                const auto shot = orbs.createComponentSnapshot (orbs.getLocalBounds());
                int n = 0;
                for (int slot : orbs.loadedSlots())
                {
                    const auto b = orbs.orbBounds (slot).toNearestInt();   // away from the corner marks
                    for (int y = b.getBottom() + 4; y < b.getBottom() + 26; ++y)
                        for (int x = b.getX() + b.getWidth() / 5; x < b.getX() + b.getWidth() * 4 / 5; ++x)
                            n += shot.getPixelAt (x, y).getAlpha() > 40 ? 1 : 0;
                }
                return n;
            };
            auto apart = [&orbs] (const juce::Array<int>& used)
            {
                bool ok = true;
                for (int a : used)
                {
                    const auto r = orbs.orbBounds (a);
                    ok = ok && r.getWidth() >= 160.f && r.getX() >= 0.f && r.getRight() <= (float) orbs.getWidth()
                         && r.getY() >= 0.f && r.getBottom() + 24.f <= (float) orbs.getHeight()
                         && orbs.orbAt (r.getCentre()) == a && r.getWidth() == orbs.orbBounds (used[0]).getWidth();
                    for (int b : used)
                        if (b != a)
                            ok = ok && r.getCentre().getDistanceFrom (orbs.orbBounds (b).getCentre()) >= r.getWidth()
                                    && ! orbs.orbBounds (b).withY (orbs.orbBounds (b).getBottom()).withHeight (24.f).intersects (r);   // nor its line
                }
                return ok;
            };
            const auto three = orbs.loadedSlots();
            const auto t0 = orbs.orbBounds (three[0]), t1 = orbs.orbBounds (three[1]), t2 = orbs.orbBounds (three[2]);
            CHECK (three.size() == 3 && std::abs (t0.getCentreX() - (float) orbs.getWidth() * 0.5f) < 1.f
                       && t1.getY() == t2.getY() && t1.getY() > t0.getBottom() && t1.getX() < t2.getX()
                       && std::abs ((t1.getCentreX() + t2.getCentreX()) * 0.5f - t0.getCentreX()) < 1.f,
                   "three circles: one at the top centre, two below");
            CHECK (apart (three), "three circles: apart, inside, each with room for its line, at least 160 px");
            CHECK (orbs.hoverSlot < 0 && inkUnder() == 0, "three circles: nothing written under them");
            snapshot (*editor, "07c_three_circles");
            proc.loadLoop (libDir.getChildFile ("Perc/Rolls.wav"));
            root.ctx.sync();
            const auto four = orbs.loadedSlots();
            const auto f0 = orbs.orbBounds (four[0]), f1 = orbs.orbBounds (four[1]), f2 = orbs.orbBounds (four[2]), f3 = orbs.orbBounds (four[3]);
            CHECK (four.size() == 4 && f0.getY() == f1.getY() && f2.getY() == f3.getY() && f2.getY() > f0.getBottom()
                       && f0.getX() == f2.getX() && f1.getX() == f3.getX() && f0.getX() < f1.getX(),
                   "four circles: a 2 x 2 grid in loop order");
            CHECK (apart (four), "four circles: apart, inside, each with room for its line, at least 160 px");
            CHECK (inkUnder() == 0, "four circles: nothing written under them");
            snapshot (*editor, "07d_four_circles");
            proc.shared.removeLoop (four[3]);
            root.ctx.sync();
        }
        click (root.top.randomize);
        click (root.top.slices);
        click (root.top.play);
        {
            juce::AudioBuffer<float> buf (2, 256);
            juce::MidiBuffer midi;
            for (int i = 0; i < 130; ++i) proc.processBlock (buf, midi);
        }
        root.ctx.selectedCell = view.pattern.cells.empty() ? -1 : 0;
        root.tick();
        root.ctx.sync();
        snapshot (*editor, "08_sequence_three_loops");
        {
            // drawing cost on the software renderer (a snapshot adds a large fixed cost of its own)
            juce::Image sw (juce::Image::ARGB, ui::kWidth, ui::kHeight, true, juce::SoftwareImageType());
            auto timeIt = [&] (juce::Component& c, juce::Rectangle<int> clip, int runs)
            {
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int i = 0; i < runs; ++i)
                {
                    juce::Graphics gg (sw);
                    gg.reduceClipRegion (clip);
                    c.paintEntireComponent (gg, false);
                }
                return (juce::Time::getMillisecondCounterHiRes() - t0) / runs;
            };
            auto& g = root.sequence.grid;
            std::printf ("paint ms: whole %.2f, circles %.2f, sequence %.2f, playhead strip %.3f\n",
                         timeIt (root, root.getLocalBounds(), 20), timeIt (root.orbs, root.orbs.getLocalBounds(), 20),
                         timeIt (g, g.getLocalBounds(), 50), timeIt (g, { g.getWidth() / 2, 0, 6, g.getHeight() }, 200));

            // before 0.4 this was redrawn 30 times a second even when nothing moved
            juce::RectangleList<int> everyFrame;
            everyFrame.add (root.orbs.getBounds());
            everyFrame.add (root.top.getBounds());
            everyFrame.add (root.getLocalArea (&g, g.getLocalBounds()));
            everyFrame.add (root.macros.getBounds());
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int i = 0; i < 20; ++i)
            {
                juce::Graphics gg (sw);
                gg.reduceClipRegion (everyFrame);
                root.paintEntireComponent (gg, false);
            }
            std::printf ("paint ms: circles + top bar + grid + macros %.2f\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 20.0);

        }

        // pointing at slices and circles
        auto& orbs = root.orbs;
        auto move = [&] (juce::Point<float> p) { orbs.mouseMove (mouse (orbs, p, p, {})); };
        const SliceRef pointed { 0, 2 };
        move (orbs.dotPosition (pointed));
        CHECK (orbs.hoverRef == pointed && orbs.hoverSlot == 0, "pointing at a dot highlights it");
        CHECK (orbs.sliceInfo (pointed).contains (view.loops[0].name) && orbs.sliceInfo (pointed).contains ("Slice 3"), "and names it");
        CHECK (orbs.tools[ui::Orbs::toolMute].isVisible(), "the loop tools appear");
        snapshot (*editor, "08a_hover_slice");
        click (orbs.tools[ui::Orbs::toolMute]);
        CHECK (view.loops[0].mute, "hover tools: mute");
        click (orbs.tools[ui::Orbs::toolMute]);
        click (orbs.tools[ui::Orbs::toolSolo]);
        CHECK (view.loops[0].solo, "hover tools: solo");
        click (orbs.tools[ui::Orbs::toolSolo]);
        move (orbs.toolArea (0).getCentre().toFloat().translated (0.f, 16.f));
        CHECK (orbs.hoverSlot == 0 && ! orbs.hoverRef.valid(), "tools stay while the pointer is below the circle");
        {
            // 1.11, as the original: the name, tempo and key in a box under the tools, only while pointing at the circle
            const auto box = orbs.nameBox (0);
            CHECK (box.getY() > orbs.toolArea (0).getBottom() && std::abs (box.getCentreX() - orbs.toolArea (0).getCentreX()) <= 1
                       && box.getRight() <= orbs.getWidth() && box.getX() >= 0,
                   "the name box sits under the tools");
            CHECK (orbs.shownName (0) == view.loops[0].name && orbs.nameDetails (0).contains ("BPM"), "it holds the name, tempo and key");
            {
                // 1.11.1, as the original: the slices keep off the bottom of each circle, where the tools and the
                // name appear, and the tools are no wider than the circle
                bool clear = true, inside = true;
                for (int slot : orbs.loadedSlots())
                {
                    const auto b = orbs.orbBounds (slot);
                    const auto tools = orbs.toolArea (slot).toFloat().expanded (4.f);
                    for (int i = 0; i < (int) view.loops[(size_t) slot].starts.size(); ++i)
                    {
                        const auto p = orbs.dotPosition ({ slot, i });
                        inside = inside && p.getDistanceFrom (b.getCentre()) <= b.getWidth() * 0.47f;
                        clear = clear && p.y <= b.getBottom() - b.getWidth() * 0.17f && ! tools.contains (p);
                        for (int other : orbs.loadedSlots())   // nor under another circle's name
                            clear = clear && ! orbs.nameBox (other).toFloat().expanded (4.f).contains (p);
                    }
                }
                CHECK (inside && clear, "no slice dot under any circle's tools or name; every dot inside its circle");
                CHECK (orbs.toolArea (0).getWidth() <= juce::roundToInt (orbs.orbBounds (0).getWidth()) && orbs.toolArea (0).getHeight() <= 26,
                       "the tools are no wider than a circle of three and at most 26 px high");
                const auto name = view.loops[0].name;
                root.ctx.edit ([] (cs::Project& p) { p.loops[0].name = "AETH_Resonate_DnB_Bass_Loop_175BPM_Bmin"; });
                root.ctx.sync();
                const auto longBox = orbs.nameBox (0);
                CHECK (orbs.shownName (0).endsWith ("...") && longBox.getWidth() <= ui::Orbs::kNameBoxMax,
                       "a long name is shortened; the name box stays at most 260 px");
                root.ctx.edit ([name] (cs::Project& p) { p.loops[0].name = name; });
                root.ctx.sync();
            }
            move (box.getCentre().toFloat());
            CHECK (orbs.hoverSlot == 0, "pointing at the name box keeps the tools");
            auto ink = [&orbs] (juce::Rectangle<int> r)
            {
                const auto shot = orbs.createComponentSnapshot (orbs.getLocalBounds());
                int n = 0;
                for (int y = r.getY(); y < r.getBottom(); ++y)
                    for (int x = r.getX(); x < r.getRight(); ++x)
                        n += shot.getPixelAt (x, y).getAlpha() > 40 ? 1 : 0;
                return n;
            };
            const int shown = ink (box.reduced (2));
            move ({ 2.f, 2.f });
            const int after = ink (box.reduced (2));
            std::printf ("name box: %d pixels while pointing, %d after\n", shown, after);
            CHECK (orbs.hoverSlot == -1 && shown > 100 && after < shown / 4, "pointing away hides the tools and the name");
        }
        {
            // 1.11: delete asks first, in the tools' place
            move (orbs.orbBounds (0).getCentre().translated (0.f, orbs.orbBounds (0).getHeight() * 0.3f));
            click (orbs.tools[ui::Orbs::toolDelete]);
            CHECK (view.loadedCount() == 3 && orbs.confirming == 0 && orbs.confirmDelete.isVisible() && orbs.cancelDelete.isVisible()
                       && ! orbs.tools[ui::Orbs::toolMute].isVisible() && orbs.confirmText (0).contains (view.loops[0].name),
                   "delete asks: Delete \"name\"? Cancel / Delete");
            CHECK (orbs.confirmArea (0).getCentreY() == orbs.toolArea (0).getCentreY(), "the question stands where the tools were");
            snapshot (*editor, "08b_delete_question");
            click (orbs.cancelDelete);
            CHECK (view.loadedCount() == 3 && orbs.confirming == -1 && orbs.tools[ui::Orbs::toolMute].isVisible(), "Cancel keeps the loop");
            click (orbs.tools[ui::Orbs::toolDelete]);
            move ({ 2.f, 2.f });
            move (orbs.orbBounds (0).getCentre().translated (0.f, orbs.orbBounds (0).getHeight() * 0.3f));
            CHECK (orbs.confirming == -1 && view.loadedCount() == 3, "leaving the circle drops the question");
            click (orbs.tools[ui::Orbs::toolDelete]);
            click (orbs.confirmDelete);
            CHECK (view.loadedCount() == 2 && orbs.hoverSlot == -1 && orbs.confirming == -1, "Delete removes the loop");
        }
        click (root.undo);
        move (orbs.orbBounds (1).getCentre());
        click (orbs.tools[ui::Orbs::toolReplace]);
        CHECK (root.overlay != nullptr, "hover tools: replace opens the library");
        root.closeOverlay();
        click (orbs.tools[ui::Orbs::toolSettings]);
        CHECK (root.ctx.selectedLoop == 1, "hover tools: settings opens the loop panel");
        {
            // 1.11.1: a click anywhere above the lower panel but outside the loop panel goes back, right of it too
            bool back = true;
            for (auto p : { juce::Point<float> (1220.f, 300.f), juce::Point<float> (1220.f, 540.f), juce::Point<float> (100.f, 300.f) })
            {
                root.selectLoop (1);
                auto* under = root.getComponentAt (p.toInt());
                if (under == nullptr) { back = false; continue; }
                const auto local = under->getLocalPoint (&root, p);
                under->mouseUp (mouse (*under, local, local, {}));
                back = back && root.ctx.selectedLoop == -1;
                if (root.ctx.selectedLoop != -1) std::printf ("click at %.0f,%.0f stayed in loop settings\n", p.x, p.y);
            }
            CHECK (back, "a click outside the loop panel closes it, on the right too");
            root.selectLoop (1);
            const auto inside = root.loopPanel.getBounds().getCentre();
            auto* under = root.getComponentAt (inside);
            if (under != nullptr)
            {
                const auto local = under->getLocalPoint (&root, inside.toFloat());
                under->mouseUp (mouse (*under, local, local, {}));
            }
            CHECK (root.ctx.selectedLoop == 1, "a click inside the loop panel keeps it open");
        }

        // key: naming is free, matching follows the first loop
        click (root.loopPanel.close);
        root.selectLoop (0);
        auto& keys = root.loopPanel;
        keys.setKey (3, true);                                                     // D# Maj
        CHECK (view.loops[0].key == 0 && view.loops[0].keyMajor, "D# major is stored as C minor");
        CHECK (keyName (view.loops[0].key, view.loops[0].keyMajor) == "D# Maj", "and still reads D# Maj");
        root.selectLoop (1);
        keys.setKey (10, false);                                                   // A# Min
        CHECK (view.loops[1].key == 10 && totalSemitones (view, 1) - (float) (view.globalPitch + view.loops[1].pitch) == 2.f,
               "a corrected key moves the loop to match the first");
        {
            SharedProject copy;
            copy.fromValueTree (proc.shared.toValueTree());
            CHECK (copy.snapshot().loops[0].keyMajor && copy.snapshot().loops[1].key == 10, "key is saved");
        }
        snapshot (*editor, "08b_key");
        keys.setKey (-1, false);
        CHECK (view.loops[1].key == -1, "key can be set to unknown");
        click (keys.autoKey);
        CHECK (view.loops[1].key == keys.detectedKey && keys.autoKey.isOn()
                   && keys.keyRoot.label == ui::LoopPanel::rootName (keys.shownRoot()), "auto detects again");
        click (root.loopPanel.close);

        // loop panel and slice editor
        click (root.orbs, root.orbs.orbBounds (0).getCentre().translated (0.f, root.orbs.orbBounds (0).getHeight() * 0.47f));
        CHECK (root.ctx.selectedLoop == 0 && root.loopPanel.isVisible() && root.strip.isVisible(), "clicking a circle opens its panel");
        CHECK (root.orbs.loadedSlots().size() == 1 && ! root.orbs.tools[0].isVisible(), "loop settings show that loop alone");
        auto& panel = root.loopPanel;
        {
            // Play in loop settings: a second click stops the loop instead of starting it again
            juce::AudioBuffer<float> buf (2, 256);
            juce::MidiBuffer midi;
            click (panel.play);
            proc.processBlock (buf, midi);
            root.tick();
            CHECK (proc.engine.player.previewingLoop() == 0 && panel.shownPlaying, "loop Play plays the loop and shows pause");
            click (panel.play);
            proc.processBlock (buf, midi);
            proc.processBlock (buf, midi);
            root.tick();
            CHECK (proc.engine.player.previewingLoop() == -1 && ! panel.shownPlaying, "a second click stops it");
        }
        {
            // 1.13: the trash button asks first, as the circles do
            click (panel.remove);
            CHECK (panel.confirming && panel.confirmDelete.isVisible() && panel.cancelDelete.isVisible() && ! panel.remove.isVisible()
                       && view.loops[0].loaded(), "Remove asks first: Delete \"name\"? Cancel / Delete");
            snapshot (*editor, "09a_loop_remove_question");
            click (panel.cancelDelete);
            CHECK (! panel.confirming && panel.remove.isVisible() && view.loops[0].loaded() && root.loopPanel.isVisible(),
                   "Cancel keeps the loop");
            click (panel.remove);
            click (panel.confirmDelete);
            CHECK (! view.loops[0].loaded() && ! root.loopPanel.isVisible(), "Delete removes it and closes loop settings");
            click (root.undo);
            CHECK (view.loops[0].loaded(), "and undo brings it back");
            root.selectLoop (0);
            CHECK (root.loopPanel.isVisible() && ! panel.confirming, "the question is gone when loop settings open again");
        }
        snapshot (*editor, "09_loop_transient");
        click (panel.modes[2]);
        CHECK (panel.pendingCount == 16 && view.loops[0].starts.size() == 8, "pending slicing previews the count");
        snapshot (*editor, "10_loop_fixed");
        click (panel.apply);
        CHECK (view.loops[0].starts.size() == 16, "apply slicing");
        CHECK (! root.loopPanel.isVisible() && root.ctx.selectedLoop == -1 && root.sequence.isVisible(),
               "1.13: Apply Slicing closes loop settings");
        root.selectLoop (0);
        CHECK (root.loopPanel.isVisible() && panel.pending.mode == SliceMode::Fixed, "and they open again on the applied settings");
        click (panel.modes[3]);
        snapshot (*editor, "11_loop_grid");
        if (shots != File())   // the other two modes, for the manual; back on Grid after
        {
            click (panel.modes[1]);
            snapshot (*editor, "11c_loop_rms");
            click (panel.modes[4]);
            snapshot (*editor, "11d_loop_oneshot");
            click (panel.modes[3]);
        }
        click (panel.mute);
        CHECK (view.loops[0].mute, "mute");
        click (panel.mute);
        click (panel.twice);
        CHECK (std::abs (view.loops[0].tempo - 240.0) < 1.0, "tempo x2");
        click (panel.half);

        auto& strip = root.strip;
        const auto where = juce::Point<float> ((strip.xOf (view.loops[0].starts[3]) + strip.xOf (view.loops[0].starts[4])) * 0.5f, strip.area().getCentreY());
        doubleClick (strip, where);
        CHECK (view.loops[0].starts.size() == 17, "double-click adds a marker");
        doubleClick (strip, where);
        CHECK (view.loops[0].starts.size() == 16, "double-click removes it");
        for (const auto off : { strip.overviewBar().getCentre(), juce::Point<float> (where.x, strip.area().getY() - 12.f),
                                strip.handle (true).getCentre() })
            doubleClick (strip, off);
        CHECK (view.loops[0].starts.size() == 16, "a double-click off the waveform adds no marker");
        {
            click (strip, where);
            CHECK (strip.selected == 3 && strip.startBox.isVisible(), "click selects a slice");
            const int was = view.loops[0].starts[3];
            const double sr = view.loops[0].source->sampleRate;
            strip.startBox.setText (juce::String ((was + 2000) / sr, 4));
            strip.startBox.onReturnKey();
            CHECK (std::abs (view.loops[0].starts[3] - (was + 2000)) <= 3, "typing a start moves the slice");
            snapshot (*editor, "11a_slice_start");
            strip.startBox.setText ("10 ms");
            strip.startBox.onReturnKey();
            CHECK (view.loops[0].starts[3] == view.loops[0].starts[2] + kMinSliceSamples, "a typed start stays after the previous slice");
            strip.startBox.setText ("60000");   // seconds: past what an int holds in samples
            strip.startBox.onReturnKey();
            CHECK (view.loops[0].starts[3] == view.loops[0].starts[4] - kMinSliceSamples, "a start typed past the end stops before the next slice");
            click (root.undo);
            strip.select (3);
            strip.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey));
            CHECK (view.loops[0].starts.size() == 15 && strip.selected == 2, "Delete removes the selected marker");
            click (root.undo);
            click (root.undo);
            click (root.undo);
            CHECK (view.loops[0].starts.size() == 16 && view.loops[0].starts[3] == was, "and it all undoes");
            juce::MouseWheelDetails in {};
            in.deltaY = 0.1f;
            for (int i = 0; i < 6; ++i) strip.mouseWheelMove (mouse (strip, where, where, {}), in);
            CHECK (strip.viewEnd - strip.viewStart < 0.3 && strip.viewStart > 0.0, "the wheel zooms the slice strip around the pointer");
            snapshot (*editor, "11b_strip_zoom");
            strip.setView (0.0, 1.0);
        }
        {
            // a marker dragged moves on release, in one undo step
            const int was = view.loops[0].starts[5];
            const auto at = juce::Point<float> (strip.xOf (was), strip.area().getCentreY());
            drag (strip, at, at.translated ((strip.xOf (view.loops[0].starts[6]) - at.x) * 0.5f, 0.f));
            CHECK (view.loops[0].starts[5] > was && strip.selected == 5, "drag a marker");
            click (root.undo);
            CHECK (view.loops[0].starts[5] == was, "and undo puts it back");

            // 1.13.4: the marker goes away under the drag (undo, the DAW loading a state)
            const auto last = juce::Point<float> ((strip.xOf (view.loops[0].starts.back()) + strip.xOf (view.loops[0].end)) * 0.5f, at.y);
            const auto before = view.loops[0].starts;
            doubleClick (strip, last);
            const auto marker = juce::Point<float> (strip.xOf (view.loops[0].starts.back()), at.y);
            CHECK (view.loops[0].starts.size() == before.size() + 1, "a marker after the last one");
            strip.mouseDown (mouse (strip, marker, marker));
            strip.mouseDrag (mouse (strip, marker.translated (4.f, 0.f), marker));
            click (root.undo);
            strip.mouseDrag (mouse (strip, marker.translated (8.f, 0.f), marker));
            strip.mouseUp (mouse (strip, marker.translated (8.f, 0.f), marker));
            CHECK (view.loops[0].starts == before, "a marker that went away under the drag: the drag ends");
        }
        click (panel.drum);
        CHECK (view.loops[0].drum && panel.drum.isOn(), "Drum switches on at once");
        click (panel.drum);
        CHECK (! view.loops[0].drum, "and off");
        click (panel.wave);
        CHECK (panel.collapsed && panel.getHeight() == 226 && panel.wave.getTooltip() == "Show the slice settings",
               "click the loop's waveform: the slice settings fold away");
        click (panel.wave);
        CHECK (! panel.collapsed && panel.apply.isVisible(), "and open again");
        click (panel.fold);
        CHECK (panel.collapsed && panel.getHeight() == 226 && ! panel.apply.isVisible(), "slice settings fold away");
        click (panel.fold);
        click (root.foldStrip);
        CHECK (! root.loopPanel.isVisible() && root.sequence.isVisible(), "the tab over the strip closes loop settings");
        click (root.orbs, root.orbs.orbBounds (0).getCentre().translated (0.f, root.orbs.orbBounds (0).getHeight() * 0.47f));
        click (panel.close);
        CHECK (! root.loopPanel.isVisible() && root.sequence.isVisible(), "panel closes");

        // keyboard
        click (root.tabs[1]);
        CHECK (root.keyboard.isVisible(), "keyboard tab");
        auto& kb = root.keyboard;
        const int c3 = kRootNote;                         // the first key of the default map: C0 now
        CHECK (kb.firstKey == 0 && view.keyMap[0].valid(), "keyboard opens on C0, where the slices start");
        drop (kb, ui::sliceDrag ({ 1, 2 }), kb.keyBounds (c3 + 13).getCentre().toInt());
        CHECK (view.keyMap[(size_t) (c3 + 13)] == (SliceRef { 1, 2 }), "drop a slice on a key");
        click (kb, kb.keyBounds (c3 + 40).getCentre(), ModifierKeys::rightButtonModifier);
        CHECK (! view.keyMap[(size_t) (c3 + 40)].valid(), "right-click clears a key");
        kb.mouseMove (mouse (kb, kb.keyBounds (c3 + 13).getCentre(), kb.keyBounds (c3 + 13).getCentre(), {}));
        CHECK (kb.focusKey() == c3 + 13, "keyboard: pointing at a key shows its slice");
        snapshot (*editor, "12_keyboard");
        kb.mouseExit (mouse (kb, { -5.f, -5.f }, { -5.f, -5.f }, {}));
        click (kb, kb.keyBounds (c3 + 2).getCentre());
        CHECK (kb.focusKey() == c3 + 2, "keyboard: the last key played stays shown");

        click (kb.higher);
        CHECK (kb.firstKey == c3 + 12, "keyboard: an octave up");
        click (kb, { kb.bar().getX() + 2.f, kb.bar().getCentreY() });
        CHECK (kb.firstKey == 0, "keyboard: the bar jumps to the lowest octaves");
        kb.setFirstKey (48);
        juce::MouseWheelDetails notch {};
        notch.deltaY = 0.1f;
        for (int i = 0; i < 12; ++i)
            kb.mouseWheelMove (mouse (kb, kb.keys().getCentre(), kb.keys().getCentre(), {}), notch);
        CHECK (kb.firstKey == KeyboardViewMaxFirst && ! kb.keyBounds (127).isEmpty(), "keyboard: the wheel reaches G10");
        snapshot (*editor, "12a_keyboard_top");
        click (kb, kb.keyBounds (127).getCentre());
        CHECK (kb.focusKey() == 127, "keyboard: the highest MIDI note plays");
        kb.setFirstKey (c3);
        {
            const auto at = kb.keyBounds (c3 + 2).getCentre();
            kb.mouseDown (mouse (kb, at, at));
            CHECK (proc.keyboard.isNoteOn (1, c3 + 2), "keyboard: a key held with the mouse");
            click (root.tabs[2]);
            CHECK (! proc.keyboard.isNoteOn (1, c3 + 2), "keyboard: leaving the tab lets the held key go");
        }

        // effects
        click (root.tabs[2]);
        CHECK (root.effects.isVisible(), "effects tab");
        auto& fx = root.effects;
        {
            auto& empty = *fx.slots[3];
            CHECK (view.chains[2].slots[3].type == FxType::None && ! empty.picks[0].isVisible(), "an empty slot");
            click (empty, { 139.f, 150.f });
            CHECK (empty.picking && empty.picks[0].isVisible(), "+ Add effect opens the picker");
            snapshot (*editor, "13a_effects_picker");
            click (empty.picks[(size_t) FxType::Glitch - 1]);
            CHECK (view.chains[2].slots[3].type == FxType::Glitch && ! empty.picking && empty.title.isVisible(), "the picker adds the effect");
            empty.chooseType (FxType::None);
            CHECK (view.chains[2].slots[3].type == FxType::None, "remove an effect");

            // every mode of every effect, from every other mode (1.4.0 crashed going to a Conv reverb,
            // whose first knob is unused)
            bool allModes = true;
            for (int t = 1; t < kFxTypes; ++t)
            {
                empty.chooseType ((FxType) t);
                for (int from = 0; from < fxModeCount ((FxType) t); ++from)
                    for (int to = 0; to < fxModeCount ((FxType) t); ++to)
                    {
                        empty.chooseMode (from);
                        empty.chooseMode (to);
                        allModes = allModes && view.chains[2].slots[3].type == (FxType) t && view.chains[2].slots[3].mode == to;
                    }
            }
            CHECK (allModes, "every effect switches between all its modes");
            // 1.8: a knob both modes name keeps its value; a knob the new mode adds takes that mode's default
            empty.chooseType (FxType::Reverb);
            root.ctx.edit ([] (cs::Project& p) { p.chains[2].slots[3].p[reverbp::mix] = 0.123f; p.chains[2].slots[3].p[reverbp::decay] = 0.9f; });
            empty.chooseMode (3);   // Convolve: Mix kept, no Decay
            CHECK (view.chains[2].slots[3].mode == 3 && std::abs (view.chains[2].slots[3].p[reverbp::mix] - 0.123f) < 1e-6f,
                   "Hall to Convolve keeps Mix");
            empty.chooseMode (0);   // Hall: Mix kept, Decay back to Hall's default
            CHECK (view.chains[2].slots[3].mode == 0 && std::abs (view.chains[2].slots[3].p[reverbp::mix] - 0.123f) < 1e-6f
                       && std::abs (view.chains[2].slots[3].p[reverbp::decay] - fxInfo (FxType::Reverb, 0).params[reverbp::decay].def) < 1e-6f,
                   "Convolve to Hall keeps Mix and resets Decay");
            empty.chooseMode (99);
            CHECK (view.chains[2].slots[3].mode == fxModeCount (FxType::Reverb) - 1, "a mode past the last is the last");
            empty.chooseType (FxType::Delay);
            root.ctx.edit ([] (cs::Project& p) { p.chains[2].slots[3].p[delayp::feedback] = 0.7f; });
            empty.chooseMode (1);   // Tape: Noise and Drop at Tape's defaults, not the hidden values
            CHECK (std::abs (view.chains[2].slots[3].p[delayp::noise] - 0.3f) < 1e-6f && view.chains[2].slots[3].p[delayp::drop] == 0.f
                       && std::abs (view.chains[2].slots[3].p[delayp::feedback] - 0.7f) < 1e-6f,
                   "Digital to Tape: Noise 30 %, Drop 0, Feedback kept");
            empty.chooseType (FxType::None);
        }

        // 1.8: the card in the original's layout, every effect and mode on Master slot 1
        {
            auto& card = *fx.slots[0];
            auto now = [&view] () -> const cs::FxSlot& { return view.chains[2].slots[0]; };
            CHECK (card.graphArea() == juce::Rectangle<int> (13, 34, 252, 48), "the graph area");
            CHECK (ui::cardLayout (FxType::Delay).button == delayp::sync && ui::cardLayout (FxType::Shaper).button == shaperp::retrig
                       && ui::cardLayout (FxType::Reverb).button < 0,
                   "the layout table names each effect's button");
            juce::StringArray clash, outside, stepFail;
            for (int t = 1; t < kFxTypes; ++t)
            {
                card.chooseType ((FxType) t);
                const int modes = fxModeCount ((FxType) t);
                for (int m = 0; m < modes; ++m)
                {
                    card.chooseMode (m);
                    const auto here = juce::String (fxName ((FxType) t)) + " " + fxInfo ((FxType) t, m).name;
                    // painted plain and hovered: names and values must both fit
                    for (auto& k : card.knobs) k.over = true;
                    card.createComponentSnapshot (card.getLocalBounds());
                    for (auto& k : card.knobs) k.over = false;
                    card.createComponentSnapshot (card.getLocalBounds());

                    // 1.9: Dynamics has OTT, Auto and Clip where the others have the mode box
                    const bool dyn = (FxType) t == FxType::Dynamics;
                    std::vector<juce::Component*> head { &card.power, &card.title, &card.close };
                    if (dyn) for (auto& b : card.toggles) head.push_back (&b);
                    else if (modes > 1) for (auto* b : { &card.modePrev, &card.modeName, &card.modeNext }) head.push_back (b);
                    if (card.button.isVisible()) head.push_back (&card.button);
                    const int box = ui::cardLayout ((FxType) t).box;   // 1.10: Grains' Time box sits in the header
                    if (box >= 0) head.push_back (&card.knobs[(size_t) box]);
                    if (modes == 1 && card.modeName.isVisible()) outside.add (here + " a mode box with one mode");
                    for (size_t a = 0; a < head.size(); ++a)
                    {
                        const auto r = head[a]->getBounds();
                        if (! head[a]->isVisible() || r.getY() < 5 || r.getBottom() > 30 || r.getX() < 4 || r.getRight() > card.getWidth() - 4)
                            outside.add (here + " header " + juce::String ((int) a));
                        for (size_t b = a + 1; b < head.size(); ++b)
                            if (r.intersects (head[b]->getBounds())) clash.add (here + " header " + juce::String ((int) a) + "/" + juce::String ((int) b));
                    }
                    const auto grip = card.gripArea();
                    const int nextX = dyn ? card.toggles[0].getX() : modes > 1 ? card.modePrev.getX()
                                    : box >= 0 ? card.knobs[(size_t) box].getX()
                                    : card.button.isVisible() ? card.button.getX() : card.close.getX();
                    if (grip.getX() < card.title.getRight() || grip.getRight() > nextX)
                        clash.add (here + " grip");
                    for (int i = 0; i < kFxParams; ++i)
                    {
                        auto& k = card.knobs[(size_t) i];
                        if (! k.isVisible() || i == box) continue;
                        if (k.getY() < 34 || k.getBottom() > 172 || k.getX() < 4 || k.getRight() > card.getWidth() - 4)
                            outside.add (here + " knob " + juce::String (i));
                        for (int j = i + 1; j < kFxParams; ++j)
                            if (card.knobs[(size_t) j].isVisible() && k.getBounds().intersects (card.knobs[(size_t) j].getBounds()))
                                clash.add (here + " knobs " + juce::String (i) + "/" + juce::String (j));
                    }
                }
                card.chooseMode (0);
                if ((FxType) t == FxType::Dynamics || modes == 1) continue;   // no arrows: OTT switches Dynamics; Glitch, Grains have one mode
                click (card.modePrev);
                if (now().mode != modes - 1) stepFail.add (juce::String (fxName ((FxType) t)) + " back from the first");
                click (card.modeNext);
                if (now().mode != 0) stepFail.add (juce::String (fxName ((FxType) t)) + " on from the last");
                click (card.modeNext);
                if (now().mode != juce::jmin (1, modes - 1)) stepFail.add (juce::String (fxName ((FxType) t)) + " on");
            }
            for (const auto& s : clash) std::printf ("  overlaps: %s\n", s.toRawUTF8());
            for (const auto& s : outside) std::printf ("  out of place: %s\n", s.toRawUTF8());
            for (const auto& s : stepFail) std::printf ("  mode arrows: %s\n", s.toRawUTF8());
            CHECK (clash.isEmpty(), "card: header controls, grip and knobs do not overlap");
            CHECK (outside.isEmpty(), "card: header in y 5-30, knobs inside the card");
            CHECK (stepFail.isEmpty(), "card: the mode arrows step and wrap");

            // Delay Digital: four rings, Duck as a slider, Sync in the header
            card.chooseType (FxType::Delay);
            auto& feedback = card.knobs[delayp::feedback];
            auto& duck = card.knobs[delayp::duck];
            int rings = 0;
            for (auto& k : card.knobs) rings += k.isVisible() && k.style == ui::Drag::Style::ring ? 1 : 0;
            CHECK (rings == 4 && duck.isVisible() && duck.style == ui::Drag::Style::strip && ! card.knobs[delayp::sync].isVisible()
                       && card.button.isVisible() && card.button.label == "Sync",
                   "Delay: Time, Feedback, Flutter, Mix as rings, Duck a slider, Sync a button");
            CHECK (card.title.label == "Delay" && card.modeName.label == "Digital", "the header names the effect and mode");
            card.chooseMode (1);
            rings = 0;
            for (auto& k : card.knobs) rings += k.isVisible() && k.style == ui::Drag::Style::ring ? 1 : 0;
            CHECK (rings == 5 && card.knobs[delayp::drop].isVisible() && card.knobs[delayp::drop].style == ui::Drag::Style::strip,
                   "Tape adds Noise as a ring and Drop as a slider");
            card.chooseMode (0);
            const float sync = now().p[delayp::sync];
            click (card.button);
            CHECK (now().p[delayp::sync] != sync, "Sync toggles");
            click (card.button);
            CHECK (now().p[delayp::sync] == sync, "and back");

            CHECK (feedback.shownText() == "Feedback", "a ring shows its name");
            feedback.mouseDown (mouse (feedback, { 20.f, 15.f }, { 20.f, 15.f }));
            feedback.mouseDrag (mouse (feedback, { 20.f, 5.f }, { 20.f, 15.f }));
            CHECK (feedback.shownText() == fxValueText (now(), delayp::feedback, now().p[delayp::feedback]).replace (" %", "%")
                       && now().p[delayp::feedback] > fxInfo (FxType::Delay, 0).params[delayp::feedback].def,
                   "a dragged ring shows its value");
            feedback.mouseUp (mouse (feedback, { 20.f, 5.f }, { 20.f, 15.f }));
            CHECK (feedback.shownText() == "Feedback", "and its name again when let go");
            doubleClick (feedback, { 20.f, 15.f });
            CHECK (std::abs (now().p[delayp::feedback] - fxInfo (FxType::Delay, 0).params[delayp::feedback].def) < 1e-6f,
                   "double-click resets a ring");

            drag (duck, duck.getLocalBounds().toFloat().getCentre(), duck.getLocalBounds().toFloat().getCentre() + juce::Point<float> (30.f, 0.f));
            CHECK (now().p[delayp::duck] > 0.1f, "a slider drag sets Duck");
            doubleClick (duck, duck.getLocalBounds().toFloat().getCentre());
            CHECK (now().p[delayp::duck] == 0.f, "double-click resets a slider");

            card.chooseType (FxType::Shaper);
            CHECK (card.button.isVisible() && card.button.label == "Retrig", "Shaper: Retrig in the header");
            click (card.button);
            CHECK (now().p[shaperp::retrig] >= 0.5f, "Retrig toggles");
            card.chooseType (FxType::Reverb);
            CHECK (! card.button.isVisible(), "Reverb has no button");

            // 1.9: Dynamics' three buttons; OTT switches the mode, Auto and Clip stay (Review Focus 2)
            card.chooseType (FxType::Dynamics);
            CHECK (card.toggles[0].isVisible() && card.toggles[0].label == "OTT" && card.toggles[1].label == "Auto"
                       && card.toggles[2].label == "Clip" && ! card.modeName.isVisible() && ! card.modePrev.isVisible()
                       && ! card.modeNext.isVisible() && ! card.button.isVisible(),
                   "Dynamics: OTT, Auto and Clip in the header, no mode box");
            root.ctx.edit ([] (cs::Project& p) { p.chains[2].slots[0].p[dynp::makeup] = 0.7f; p.chains[2].slots[0].p[dynp::autoGain] = 1.f; });
            card.refresh();
            click (card.toggles[2]);
            const bool clipOn = now().p[dynp::clip] >= 0.5f;
            click (card.toggles[0]);
            const bool ottOn = now().mode == 1 && card.toggles[0].isOn();
            const bool keptOn = now().p[dynp::autoGain] >= 0.5f && now().p[dynp::clip] >= 0.5f && now().p[dynp::makeup] == 0.7f;
            {
                int rings = 0, y = -1;
                bool oneRow = true;
                for (auto& k : card.knobs)
                    if (k.isVisible() && k.style == ui::Drag::Style::ring)
                    {
                        ++rings;
                        oneRow = oneRow && (y < 0 || k.getY() == y);
                        y = k.getY();
                    }
                CHECK (rings == 6 && oneRow && card.knobs[dynp::limit].isVisible() && card.knobs[dynp::limit].style == ui::Drag::Style::strip,
                       "OTT: six rings in one row, Limit a slider");
            }
            click (card.toggles[0]);
            CHECK (clipOn && ottOn && keptOn && now().mode == 0 && now().p[dynp::autoGain] >= 0.5f && now().p[dynp::clip] >= 0.5f
                       && now().p[dynp::makeup] == 0.7f && ! card.toggles[0].isOn(),
                   "OTT switches the mode; Auto, Clip and Makeup stay");
            click (card.toggles[1]);
            CHECK (now().p[dynp::autoGain] < 0.5f && ! card.toggles[1].isOn(), "Auto toggles");

            // 1.9: Filter
            card.chooseType (FxType::Filter);
            {
                int rings = 0;
                for (auto& k : card.knobs) rings += k.isVisible() && k.style == ui::Drag::Style::ring ? 1 : 0;
                CHECK (rings == 5 && card.button.isVisible() && card.button.label == "LFO sync"
                           && card.knobs[filterp::decay].isVisible() && card.knobs[filterp::decay].style == ui::Drag::Style::strip
                           && card.knobs[filterp::rate].isVisible() && card.knobs[filterp::rate].style == ui::Drag::Style::strip
                           && card.modeName.isVisible(),
                       "Filter: LFO sync in the header, Decay and Rate sliders, five rings");
            }
            card.chooseType (FxType::Reverb);   // for the × and undo checks below

            click (card.close);
            CHECK (now().type == FxType::None, "× empties the slot");
            click (root.undo);
            CHECK (now().type == FxType::Reverb, "and undo brings it back");
            card.chooseType (FxType::None);
        }

        // 1.8: the graphs. Delay's Tone and Reverb's Pre-EQ: two handles set the cuts and never cross
        {
            auto& card = *fx.slots[0];
            auto now = [&view] () -> const cs::FxSlot& { return view.chains[2].slots[0]; };
            auto hzOf = [&now] (int i) { const auto& pi = fxParam (now(), i); return pi.lo * std::pow (pi.hi / pi.lo, now().p[(size_t) i]); };
            CHECK (ui::RangeGraph::hzText (150.f) == "150 Hz" && ui::RangeGraph::hzText (3000.f) == "3.0k Hz"
                       && ui::RangeGraph::hzText (20000.f) == "20k Hz",
                   "frequencies read 150 Hz, 3.0k Hz, 20k Hz");
            card.chooseType (FxType::Delay);
            auto& g = card.range;
            CHECK (g.isVisible() && g.getBounds() == card.graphArea() && g.lowIndex == delayp::lowCut && g.highIndex == delayp::highCut
                       && g.lowHz == juce::Range<float> (20.f, 4000.f) && g.highHz == juce::Range<float> (200.f, 20000.f),
                   "Delay shows its Tone graph");
            CHECK (g.rangeText() == ui::RangeGraph::hzText (hzOf (delayp::lowCut)) + " - " + ui::RangeGraph::hzText (hzOf (delayp::highCut)),
                   "the graph's text reads the cuts");
            const float low0 = now().p[delayp::lowCut];
            drag (g, g.handle (false), g.handle (false) - juce::Point<float> (20.f, 0.f));
            CHECK (now().p[delayp::lowCut] < low0, "dragging the low handle left lowers Low Cut");
            CHECK (g.rangeText() == ui::RangeGraph::hzText (hzOf (delayp::lowCut)) + " - " + ui::RangeGraph::hzText (hzOf (delayp::highCut)),
                   "and the text follows");
            drag (g, g.handle (false), g.handle (true) + juce::Point<float> (80.f, 0.f));
            CHECK (hzOf (delayp::lowCut) <= hzOf (delayp::highCut) * 1.001f, "the low handle stops at the high one");
            root.ctx.edit ([] (cs::Project& p) { p.chains[2].slots[0].p[delayp::lowCut] = 0.15f; });
            card.refresh();
            drag (g, g.handle (true), { 1.f, g.handle (true).y });
            CHECK (hzOf (delayp::highCut) >= hzOf (delayp::lowCut) * 0.999f, "the high handle stops at the low one");
            doubleClick (g, g.handle (true));
            CHECK (std::abs (now().p[delayp::highCut] - fxInfo (FxType::Delay, 0).params[delayp::highCut].def) < 1e-6f,
                   "double-click resets a handle");

            // the same drags at 75 % and 300 % (Review Focus 5)
            for (int size : { 3, 12 })
            {
                editor->setSize (ui::kWidth * size / 4, ui::kHeight * size / 4);
                const float before = now().p[delayp::lowCut];
                drag (g, g.handle (false), g.handle (false) + juce::Point<float> (15.f, 0.f));
                CHECK (now().p[delayp::lowCut] > before, ("the low handle drags at " + juce::String (size * 25) + " %").toRawUTF8());
            }
            editor->setSize (ui::kWidth, ui::kHeight);

            card.chooseType (FxType::Reverb);
            CHECK (card.range.isVisible() && card.range.lowIndex == reverbp::lowCut && card.range.highIndex == reverbp::highCut
                       && ! card.impulses.isVisible(),
                   "Reverb shows its Pre-EQ graph");
            card.chooseMode (3);
            auto& list = card.impulses;
            CHECK (card.range.isVisible() && list.isVisible() && list.rowsShown() == 5, "Convolve: the Pre-EQ graph and five impulse rows");
            click (list, list.rowArea (2).toFloat().getCentre());
            CHECK (impulseIndex (now().p[reverbp::impulse]) == 2, "clicking a row chooses that impulse");
            juce::MouseWheelDetails down {};
            down.deltaY = -0.1f;
            list.mouseWheelMove (mouse (list, { 10.f, 10.f }, { 10.f, 10.f }, {}), down);
            CHECK (list.first == 1, "the wheel scrolls the list");
            list.mouseWheelMove (mouse (list, { 10.f, 10.f }, { 10.f, 10.f }, {}), down);
            CHECK (list.first == 1, "no further than the last row");
            click (list, list.rowArea (4).toFloat().getCentre());
            CHECK (impulseIndex (now().p[reverbp::impulse]) == 5, "the last row is Cathedral");

            // Distortion: Curve and Tone tabs; Bitcrush draws its staircase
            card.chooseType (FxType::Distortion);
            auto& d = card.shape;
            CHECK (d.isVisible() && ! d.showTone && ! card.range.isVisible(), "Distortion shows its curve");
            click (d.toneTab);
            CHECK (d.showTone, "the Tone tab shows the tone filter");
            click (d.curveTab);
            CHECK (! d.showTone, "and Curve the curve");
            card.chooseMode (5);
            auto levels = [&] (float bits)
            {
                root.ctx.edit ([bits] (cs::Project& p) { p.chains[2].slots[0].p[crushp::bits] = (16.f - bits) / 15.f; });
                card.refresh();
                d.curveTab.setVisible (false);   // their text lies over the top steps
                d.toneTab.setVisible (false);
                const auto image = d.createComponentSnapshot (d.getLocalBounds(), true, 1.f);
                d.curveTab.setVisible (true);
                d.toneTab.setVisible (true);
                // at least half covered by the curve: the colour lies over halfway from the field to the accent
                auto accentish = [] (juce::Colour c)
                {
                    const auto a = ui::col::accent, f = ui::col::field;
                    const float d[] { (float) a.getRed() - f.getRed(), (float) a.getGreen() - f.getGreen(), (float) a.getBlue() - f.getBlue() };
                    const float e[] { (float) c.getRed() - f.getRed(), (float) c.getGreen() - f.getGreen(), (float) c.getBlue() - f.getBlue() };
                    const float along = (d[0] * e[0] + d[1] * e[1] + d[2] * e[2]) / (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                    float off = 0.f;
                    for (int k = 0; k < 3; ++k) off += std::abs (e[k] - along * d[k]);
                    return along >= 0.5f && off < 40.f;
                };
                // a level is a run of at least 4 columns whose curve is at most 3 px tall, at one height
                std::vector<float> levelRows;
                float runRow = -100.f;
                int run = 0;
                for (int x = 4; x < image.getWidth() - 4; ++x)
                {
                    int top = -1, bottom = -1;
                    for (int y = 0; y < image.getHeight(); ++y)
                        if (accentish (image.getPixelAt (x, y))) { if (top < 0) top = y; bottom = y; }
                    const float row = top >= 0 && bottom - top <= 3 ? 0.5f * (float) (top + bottom) : -100.f;
                    run = row > 0.f && std::abs (row - runRow) <= 1.f ? run + 1 : (row > 0.f ? 1 : 0);
                    runRow = row;
                    if (run == 4) levelRows.push_back (row);
                }
                std::sort (levelRows.begin(), levelRows.end());
                int count = 0;
                for (size_t i = 0; i < levelRows.size(); ++i)
                    if (i == 0 || levelRows[i] - levelRows[i - 1] > 1.5f) ++count;
                return count;
            };
            const int at3 = levels (3.f), at2 = levels (2.f);
            std::printf ("  bitcrush staircase: %d levels at 3 bit, %d at 2 bit\n", at3, at2);
            CHECK (at3 == 8 && at2 == 4, "the staircase has 2^bits levels (2^(bits-1) each side of zero)");

            // paint time: each graph and the whole card, Release budget 1 ms
            double worst = 0.0;
            juce::Image canvas (juce::Image::ARGB, card.getWidth(), card.getHeight(), true, juce::SoftwareImageType());   // as the editor's paint timing
            // the best of 5 batches of 10 paints: the card's own cost, not what else the machine was doing
            auto timeOf = [&canvas] (juce::Component& c)
            {
                constexpr int batches = 5, runs = 10;
                const juce::ScopedValueSetter<bool> plain (ui::recordOverflow, false);   // the product does not measure its labels
                double best = 1.0e9;
                for (int b = 0; b < batches; ++b)
                {
                    const auto t0 = juce::Time::getHighResolutionTicks();
                    for (int i = 0; i < runs; ++i)
                    {
                        juce::Graphics gr (canvas);
                        c.paintEntireComponent (gr, false);
                    }
                    best = std::min (best, juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) * 1000.0 / runs);
                }
                return best;
            };
            const std::pair<FxType, int> cards[] { { FxType::Delay, 0 }, { FxType::Delay, 1 }, { FxType::Reverb, 0 }, { FxType::Reverb, 3 },
                                                   { FxType::Distortion, 0 }, { FxType::Distortion, 5 }, { FxType::Shaper, 0 },
                                                   { FxType::Filter, 0 }, { FxType::Dynamics, 0 }, { FxType::Dynamics, 1 },
                                                   { FxType::Glitch, 0 }, { FxType::Grains, 0 } };
            for (auto [t, m] : cards)
            {
                card.chooseType (t);
                card.chooseMode (m);
                juce::Component* graph = card.range.isVisible() ? (juce::Component*) &card.range
                                       : card.shape.isVisible() ? (juce::Component*) &card.shape
                                       : card.filter.isVisible() ? (juce::Component*) &card.filter
                                       : card.dynamics.isVisible() ? (juce::Component*) &card.dynamics
                                       : card.glitch.isVisible() ? (juce::Component*) &card.glitch
                                       : card.grains.isVisible() ? (juce::Component*) &card.grains : (juce::Component*) &card.curve;
                const double graphMs = timeOf (*graph), cardMs = timeOf (card);
                worst = std::max (worst, cardMs);
                std::printf ("  paint %-10s %-9s graph %.3f ms, card %.3f ms\n", fxName (t), fxInfo (t, m).name, graphMs, cardMs);
            }
#if JUCE_DEBUG
            std::printf ("  paint budget not checked: a Debug build (the budget is for Release)\n");
#else
            CHECK (worst < 1.0, "a whole card paints in under 1 ms");
#endif

            // every mode of the three, on the design's theme and the default one, for the owner
            if (shots != File())
                for (const char* theme : { "Original", "Fuji morning" })
                {
                    editor->setTheme (theme);
                    std::vector<std::pair<FxType, int>> all;
                    for (auto t : { FxType::Delay, FxType::Reverb, FxType::Distortion, FxType::Filter, FxType::Dynamics, FxType::Glitch, FxType::Grains })
                        for (int m = 0; m < fxModeCount (t); ++m) all.push_back ({ t, m });
                    juce::Image sheet (juce::Image::ARGB, 4 * (card.getWidth() + 8), ((int) all.size() + 3) / 4 * (card.getHeight() + 8), true);
                    {
                        juce::Graphics sg (sheet);   // drawn when it goes out of scope
                        sg.fillAll (ui::col::lower);
                        for (size_t i = 0; i < all.size(); ++i)
                        {
                            card.chooseType (all[i].first);
                            card.chooseMode (all[i].second);
                            sg.drawImageAt (card.createComponentSnapshot (card.getLocalBounds(), true, 1.f),
                                            (int) (i % 4) * (card.getWidth() + 8), (int) (i / 4) * (card.getHeight() + 8));
                        }
                    }
                    writeImage (sheet, juce::String ("13b_effect_cards_") + juce::String (theme).replaceCharacter (' ', '_'));
                }
            // for the user manual: each card alone, in the manual's theme and scale
            if (const auto theme = juce::SystemStats::getEnvironmentVariable ("SSX_SHOT_THEME", {}); shots != File() && theme.isNotEmpty())
            {
                editor->setTheme (theme);
                const float scale = juce::jlimit (1.f, 4.f, juce::SystemStats::getEnvironmentVariable ("SSX_SHOT_SCALE", "1").getFloatValue());
                for (auto t : { FxType::Delay, FxType::Reverb, FxType::Distortion, FxType::Filter, FxType::Dynamics, FxType::Glitch,
                                FxType::Grains, FxType::Shaper })
                    for (int m = 0; m < fxModeCount (t); ++m)
                    {
                        card.chooseType (t);
                        card.chooseMode (m);
                        writeImage (card.createComponentSnapshot (card.getLocalBounds(), true, scale),
                                    juce::String ("13c_card_") + fxName (t) + "_" + juce::String (fxInfo (t, m).name).replaceCharacter (' ', '_'));
                    }
            }
            editor->setTheme ("Original");
            card.chooseType (FxType::None);
        }

        // 1.8: the shaper's editor. Editing a preset's point makes Custom from it; the Curve knob bends the
        // selected point's segment; the playhead follows the audio thread, and only while it can be seen
        {
            auto& card = *fx.slots[0];
            auto now = [&view] () -> const cs::FxSlot& { return view.chains[2].slots[0]; };
            auto same = [] (const std::vector<ShapePoint>& a, const std::vector<ShapePoint>& b)
            {
                if (a.size() != b.size()) return false;
                for (size_t i = 0; i < a.size(); ++i)
                    if (std::abs (a[i].x - b[i].x) > 1e-6f || std::abs (a[i].y - b[i].y) > 1e-6f || std::abs (a[i].curve - b[i].curve) > 1e-6f) return false;
                return true;
            };
            const int custom = fxModeCount (FxType::Shaper) - 1;
            card.chooseType (FxType::Shaper);   // Pump
            auto& ed = card.curve;
            CHECK (ed.getBounds() == card.graphArea(), "the shaper's editor fills the graph box");
            CHECK (ed.selected < 0 && ! card.bend.isEnabled() && card.bend.name == "Select a point" && card.bend.isVisible(),
                   "no point selected: the Curve knob is dimmed and asks for one");
            const auto before = now().points;
            const auto pump = shaperPreset (0);
            const auto from = ed.toScreen (pump[2]);
            drag (ed, from, from + juce::Point<float> (0.f, 6.f));
            CHECK (now().mode == custom && now().points.size() == pump.size() && same ({ pump[0], pump[1] }, { now().points[0], now().points[1] })
                       && now().points[2].y < pump[2].y - 0.05f && std::abs (now().points[2].x - pump[2].x) < 1e-6f,
                   "dragging a Pump point makes Custom: Pump's points with the move");
            CHECK (card.modeName.label == "Custom", "and the header says Custom");
            click (root.undo);
            CHECK (now().mode == 0 && same (now().points, before), "one undo brings back Pump and the old Custom points");

            card.chooseMode (custom);
            click (ed, ed.toScreen ({ 0.5f, 0.4f }));
            CHECK (now().points.size() == before.size() + 1 && ed.selected == 1 && card.bend.isEnabled() && card.bend.name == "Curve",
                   "a new point is selected and the Curve knob wakes");
            const float midX = 0.5f * (now().points[1].x + now().points[2].x);
            const float straight = shapeAt (now().points, midX);
            auto& bend = card.bend;
            drag (bend, { 30.f, 15.f }, { 30.f, -25.f });
            CHECK (now().points[1].curve > 0.1f && shapeAt (now().points, midX) < straight - 0.02f,
                   "the Curve knob bends the segment after the selected point");
            doubleClick (bend, { 30.f, 15.f });
            CHECK (now().points[1].curve == 0.f, "double-click straightens it");
            doubleClick (ed, ed.toScreen (now().points[1]));
            CHECK (now().points.size() == before.size() && ed.selected < 0 && ! bend.isEnabled(),
                   "double-click removes the selected point; the knob is dimmed again");

            // the playhead
            float phase = 0.25f;
            ed.readPhase = [&phase] { return phase; };
            editor->setAnimations (true);
            root.tick();
            CHECK (std::abs (ed.playheadX() - ed.toScreen ({ 0.25f, 0.f }).x) < 0.5f, "the playhead is where the shaper plays");
            const int asked = ed.repaintsAsked;
            auto ticks = [&] { for (int i = 0; i < 30; ++i) { phase = std::fmod (phase + 0.031f, 1.f); root.tick(); } };
            editor->setAnimations (false);
            ticks();
            CHECK (ed.repaintsAsked == asked, "Animations off: 30 ticks repaint the shaper 0 times");
            editor->setAnimations (true);
            click (root.tabs[0]);
            ticks();
            CHECK (ed.repaintsAsked == asked, "on the Sequence tab: 0 times");
            click (root.tabs[2]);
            ticks();
            CHECK (ed.repaintsAsked >= asked + 30, "Animations on, Effects showing: a moving phase repaints it");
            const int moving = ed.repaintsAsked;
            root.tick();
            root.tick();
            CHECK (ed.repaintsAsked == moving, "a phase that did not move repaints nothing");
            ed.readPhase = nullptr;

            // the DAW loads a state while a point is held: fewer points, or another effect in the slot
            auto hold = [&]
            {
                root.ctx.edit ([custom] (Project& p)
                {
                    auto& s = p.chains[2].slots[0];
                    s = defaultSlot (FxType::Shaper, custom, false);
                    s.points.clear();
                    for (int i = 0; i < 16; ++i) s.points.push_back ({ (float) i / 15.f, 0.5f });
                });
                return ed.toScreen (now().points[14]);
            };
            auto swap = [&] (FxSlot s) { proc.shared.edit ([s] (Project& p) { p.chains[2].slots[0] = s; }); };
            auto few = defaultSlot (FxType::Shaper, custom, false);
            few.points = { { 0.f, 1.f }, { 0.5f, 0.2f }, { 1.f, 1.f } };
            for (const auto& other : { few, defaultSlot (FxType::Delay, 0, false) })
            {
                auto at = hold();
                ed.mouseDown (mouse (ed, at, at));
                swap (other);
                ed.mouseDrag (mouse (ed, at.translated (0.f, 10.f), at));
                ed.mouseUp (mouse (ed, at.translated (0.f, 10.f), at));
                CHECK (now().type == other.type && now().mode == other.mode && same (now().points, other.points),
                       "a point that went away under the drag: nothing changes");
                at = hold();
                swap (other);
                doubleClick (ed, at);
                CHECK (now().type == other.type && now().mode == other.mode && same (now().points, other.points),
                       "nor under a double-click");
            }
            card.chooseType (FxType::None);
        }
        // 1.9: the Filter graph. The point sets Cutoff (across) and Res (up); the curve follows the moving cutoff
        {
            auto& card = *fx.slots[0];
            auto now = [&view] () -> const cs::FxSlot& { return view.chains[2].slots[0]; };
            card.chooseType (FxType::Filter);
            auto& g = card.filter;
            CHECK (g.isVisible() && g.getBounds() == card.graphArea() && ! card.range.isVisible() && ! card.curve.isVisible(),
                   "Filter shows its graph");
            const float c0 = now().p[filterp::cutoff], r0 = now().p[filterp::res];
            drag (g, g.handle(), g.handle() + juce::Point<float> (20.f, -15.f));
            CHECK (now().p[filterp::cutoff] > c0 + 0.01f && now().p[filterp::res] > r0 + 0.05f,
                   "dragging the handle right raises Cutoff, up raises Res");
            bool inside = true;
            for (auto [res, morph] : { std::pair<float, float> { 1.f, 0.f }, { 0.f, 1.f }, { 1.f, 1.f }, { 0.f, 0.f } })
                for (float cut : { 0.f, 1.f })
                {
                    root.ctx.edit ([=] (cs::Project& p) { auto& s = p.chains[2].slots[0]; s.p[filterp::res] = res; s.p[filterp::morph] = morph; s.p[filterp::cutoff] = cut; });
                    card.refresh();
                    inside = inside && g.getLocalBounds().toFloat().reduced (2.f).contains (g.handle());
                }
            CHECK (inside, "the handle stays inside the graph");
            doubleClick (g, g.handle());
            CHECK (now().p[filterp::cutoff] == fxInfo (FxType::Filter, 0).params[filterp::cutoff].def
                       && now().p[filterp::res] == fxInfo (FxType::Filter, 0).params[filterp::res].def,
                   "double-click resets Cutoff and Res");
            for (int size : { 3, 12 })   // Review Focus 5
            {
                editor->setSize (ui::kWidth * size / 4, ui::kHeight * size / 4);
                const float before = now().p[filterp::cutoff];
                drag (g, g.handle(), g.handle() + juce::Point<float> (15.f, 0.f));
                CHECK (now().p[filterp::cutoff] > before, ("the filter handle drags at " + juce::String (size * 25) + " %").toRawUTF8());
            }
            editor->setSize (ui::kWidth, ui::kHeight);

            float shown = 500.f;
            g.readCutoff = [&shown] { return shown; };
            editor->setAnimations (true);
            root.tick();
            const float at500 = g.handle().x;
            shown = 4000.f;
            root.tick();
            CHECK (g.handle().x > at500 + 20.f, "the curve follows the moving cutoff");
            int asked = g.repaintsAsked;
            editor->setAnimations (false);
            for (int i = 0; i < 30; ++i) { shown = 300.f + 100.f * (float) i; root.tick(); }
            CHECK (g.repaintsAsked == asked, "Animations off: 30 ticks repaint the filter 0 times");
            editor->setAnimations (true);
            root.tick();
            asked = g.repaintsAsked;
            root.tick();
            root.tick();
            CHECK (g.repaintsAsked == asked, "a cutoff that did not move repaints nothing");
            shown = -1.f;
            root.tick();
            CHECK (std::abs (g.handle().x - g.axis().xOf (g.knobHz())) < 0.5f, "display -1: the curve sits at the knob");
            g.readCutoff = nullptr;

            // 1.10, a minor from 1.9: the first drag moves Cutoff by the mouse's travel, not to the mouse
            root.ctx.edit ([] (cs::Project& p) { p.chains[2].slots[0].p[filterp::cutoff] = 0.5f; });
            card.refresh();
            const auto& pi = fxParam (now(), filterp::cutoff);
            const float x0 = g.axis().xOf (g.knobHz());
            const float want = std::log (g.axis().hzAt (x0 + 10.f) / pi.lo) / std::log (pi.hi / pi.lo);
            const auto from = juce::Point<float> (x0 - 60.f, g.handle().y);
            drag (g, from, from + juce::Point<float> (10.f, 0.f));
            CHECK (std::abs (now().p[filterp::cutoff] - want) < 0.005f, "dragging moves Cutoff by the mouse's travel");
            const float kept = now().p[filterp::cutoff];
            click (g, from);
            CHECK (now().p[filterp::cutoff] == kept, "a click without a move leaves Cutoff");
            card.chooseType (FxType::None);
        }

        // 1.9: the Dynamics graphs. The gain-reduction history scrolls on the timer; OTT shows its three bands
        {
            auto& card = *fx.slots[0];
            card.chooseType (FxType::Dynamics);
            auto& g = card.dynamics;
            CHECK (g.isVisible() && g.getBounds() == card.graphArea() && ! g.ottShown() && ! card.filter.isVisible(),
                   "Dynamics shows the gain-reduction history");
            CHECK (ui::DynamicsGraph::dbText (0.f) == "0.0 dB" && ui::DynamicsGraph::dbText (-3.21f) == "-3.2 dB"
                       && ui::DynamicsGraph::dbText (2.4f) == "+2.4 dB" && ui::DynamicsGraph::dbText (-0.01f) == "0.0 dB",
                   "dB text: 0.0 dB, -3.2 dB, +2.4 dB");
            float reading = 0.f;
            g.readDisplay = [&reading] (int) { return reading; };
            editor->setAnimations (true);
            reading = 6.f;
            root.tick();
            reading = 3.f;
            root.tick();
            CHECK (g.history.back() == 3.f && g.history[g.history.size() - 2] == 6.f, "the history scrolls");
            reading = 0.f;
            for (size_t i = 0; i < g.history.size(); ++i) root.tick();
            bool flat = true;
            for (float v : g.history) flat = flat && v == 0.f;
            CHECK (flat, "a sleeping chain runs the history flat");
            int asked = g.repaintsAsked;
            root.tick();
            root.tick();
            CHECK (g.repaintsAsked == asked, "no repaint while nothing changes");
            editor->setAnimations (false);
            for (int i = 0; i < 30; ++i) { reading = (float) (i % 7); root.tick(); }
            CHECK (g.repaintsAsked == asked, "Animations off: no repaint");
            editor->setAnimations (true);
            click (card.toggles[0]);
            CHECK (g.isVisible() && g.ottShown(), "OTT shows three band meters");
            g.readDisplay = [] (int band) { return band < 0 ? 0.f : 2.f * (float) (band + 1) - 5.f; };
            root.tick();
            CHECK (g.shownBands[0] == -3.f && g.shownBands[1] == -1.f && g.shownBands[2] == 1.f, "the bands follow the display");
            click (card.toggles[0]);   // back to the compressor

            // 1.10, the minors from 1.9: the history belongs to what the card shows now
            auto zero = [&g] { bool z = true; for (float v : g.history) z = z && v == 0.f; return z; };
            auto fill = [&] { reading = 6.f; for (int i = 0; i < 10; ++i) root.tick(); };
            g.readDisplay = [&reading] (int) { return reading; };
            const auto bus1 = view.chains[0].slots[0];
            root.ctx.edit ([] (cs::Project& p) { p.chains[0].slots[0] = defaultSlot (FxType::Dynamics); });
            fill();
            click (fx.tabs[0]);
            reading = 0.f;
            root.tick();
            CHECK (fx.chain == 0 && g.isVisible() && zero(), "another chain: the history starts again");
            click (fx.tabs[2]);
            root.ctx.edit ([bus1] (cs::Project& p) { p.chains[0].slots[0] = bus1; });
            fx.refresh();
            fill();
            editor->setAnimations (false);
            root.tick();
            editor->setAnimations (true);
            reading = 0.f;
            root.tick();
            CHECK (zero(), "Animations off then on: the history starts again");
            fill();
            click (root.tabs[0]);
            root.tick();
            click (root.tabs[2]);
            reading = 0.f;
            root.tick();
            CHECK (zero(), "hidden then shown: the history starts again");
            g.readDisplay = nullptr;
            card.chooseType (FxType::None);
        }

        // 1.10: the Glitch card. Sync in the header, Rate on a slider, four lanes of the events it plays
        {
            auto& card = *fx.slots[0];
            auto now = [&view] () -> const cs::FxSlot& { return view.chains[2].slots[0]; };
            card.chooseType (FxType::Glitch);
            auto& g = card.glitch;
            CHECK (card.button.isVisible() && card.button.label == "Sync" && ! card.modeName.isVisible() && ! card.modePrev.isVisible(),
                   "Glitch: Sync in the header, no mode box");
            bool rings = true;
            int x = -1;
            for (int i : { glitchp::stutter, glitchp::drop, glitchp::reverse, glitchp::octave, glitchp::mix })
            {
                const auto& k = card.knobs[(size_t) i];
                rings = rings && k.isVisible() && k.style == ui::Drag::Style::ring && k.getY() == 106 && k.getX() > x;
                x = k.getX();
            }
            const auto& rate = card.knobs[glitchp::rate];
            CHECK (rings && rate.isVisible() && rate.style == ui::Drag::Style::strip && rate.getY() == 84,
                   "Glitch: Stutter, Drop, Reverse, Octave, Mix in a row; Rate on a slider");
            CHECK (rate.valueText().startsWith ("1/"), "Sync on: Rate is a note value");
            click (card.button);
            CHECK (now().p[glitchp::sync] == 0.f && rate.valueText().endsWith ("Hz"), "Sync off: Rate in events a second");
            click (card.button);
            CHECK (g.isVisible() && g.getBounds() == card.graphArea(), "Glitch shows its lanes");

            root.ctx.edit ([] (cs::Project& p)
            {
                auto& s = p.chains[2].slots[0];
                s.p[glitchp::stutter] = 0.3f; s.p[glitchp::drop] = 0.2f; s.p[glitchp::reverse] = 0.2f; s.p[glitchp::octave] = 0.2f;
            });
            card.refresh();
            double position = -1.0;
            g.readPosition = [&position] { return position; };
            editor->setAnimations (true);
            root.tick();
            bool same = true;
            int busy = 0;
            for (int c = 0; c < ui::GlitchGraph::kColumns; ++c)
            {
                const int action = glitchAction (now(), c, fxSeed (2, 0));
                busy += action != 0 ? 1 : 0;
                for (int lane = 0; lane < 4; ++lane) same = same && g.eventAt (lane, c) == (action == lane + 1);
            }
            CHECK (same && busy > 3, "nothing playing: the lanes show the first 16 events of the song");

            position = 10.0 * g.period();
            root.tick();
            int asked = g.repaintsAsked;
            position += g.period();
            root.tick();
            CHECK (g.repaintsAsked == asked + 1 && g.firstEvent() == 11 - ui::GlitchGraph::kColumns + 1,
                   "playing: one event on scrolls the lanes, the newest at the right");
            asked = g.repaintsAsked;
            root.tick();
            CHECK (g.repaintsAsked == asked, "a position that did not move repaints nothing");
            editor->setAnimations (false);
            for (int i = 0; i < 30; ++i) { position += g.period() * 0.5; root.tick(); }
            CHECK (g.repaintsAsked == asked, "Animations off: 30 ticks repaint the lanes 0 times");
            editor->setAnimations (true);
            g.readPosition = nullptr;
            card.chooseType (FxType::None);
        }

        // 1.10: the Grains card. Time and Sync in the header, a slider over four knobs, the grains as lines
        {
            auto& card = *fx.slots[0];
            auto now = [&view] () -> const cs::FxSlot& { return view.chains[2].slots[0]; };
            card.chooseType (FxType::Grains);
            auto& box = card.knobs[grainp::time];
            CHECK (card.button.isVisible() && card.button.label == "Sync" && ! card.modeName.isVisible()
                       && box.isVisible() && box.style == ui::Drag::Style::box && box.valueText() == "150 ms"
                       && box.getY() >= 5 && box.getBottom() <= 30 && box.getRight() <= card.button.getX()
                       && box.getX() > card.gripArea().getRight(),
                   "Grains: Time box and Sync in the header, no mode box");
            const int rings[] { grainp::rate, grainp::size, grainp::pitch, grainp::feedback, grainp::mix };
            const int strips[] { grainp::rateRnd, grainp::sizeRnd, grainp::octave, grainp::duck };
            const int under[] { 0, 1, 2, 4 };
            bool row = true, over = true;
            for (int i : rings) row = row && card.knobs[(size_t) i].isVisible() && card.knobs[(size_t) i].getY() == 106;
            for (int j = 0; j < 4; ++j)
            {
                const auto& sl = card.knobs[(size_t) strips[j]];
                const auto& k = card.knobs[(size_t) rings[under[j]]];
                over = over && sl.isVisible() && sl.style == ui::Drag::Style::strip && sl.getY() == 84
                       && sl.getX() >= k.getX() && sl.getRight() <= k.getRight() && sl.barWidth >= 18.f;
            }
            CHECK (row && over, "Grains: Rate, Size, Pitch, Feedback, Mix; Rnd, Rnd, Oct, Duck each over its knob");
            CHECK (juce::String (card.knobs[grainp::octave].name) == "Oct" && juce::String (card.knobs[grainp::duck].name) == "Duck",
                   "Grains: the sliders' names");
            drag (box, { 20.f, 10.f }, { 20.f, -20.f });
            CHECK (now().p[grainp::time] > 0.6f, "dragging the Time box up raises Time");
            doubleClick (box, { 20.f, 10.f });
            CHECK (std::abs (now().p[grainp::time] - 0.588f) < 1.0e-6f, "double-click resets Time");
            click (box, { 20.f, 10.f }, ModifierKeys::rightButtonModifier);
            CHECK (box.typing() && box.entry->getText() == "150 ms", "1.13: right-click on Time opens a text field");
            box.entry->setText ("400");
            box.entry->onReturnKey();
            CHECK (box.valueText() == "400 ms", "typing 400 sets Time to 400 ms");
            auto& rate = card.knobs[grainp::rate];
            CHECK (rate.canType() == (cs::fxParam (now(), grainp::rate).unit != FxUnit::division),
                   "a knob that shows a note value takes no typing");

            // 1.13 (the owner's references): the power key is a filled square when on, a hollow one when off
            {
                auto keyAt = [&card]
                {
                    const auto shot = card.createComponentSnapshot (card.power.getBounds());
                    return shot.getPixelAt (3, 3);   // inside the key's top-left corner, clear of the sign and the frame
                };
                auto gap = [] (juce::Colour a, juce::Colour b)
                {
                    return std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue());
                };
                const auto lit = keyAt();
                CHECK (now().on && card.power.getTooltip().contains ("filled"), "an effect on: the tooltip says filled");
                click (card.power);
                const auto dark = keyAt();
                // the same spot inside the key: toward the accent when on, toward the well when off
                CHECK (! now().on, "a click on the key switches the effect off");
                CHECK (card.power.getTooltip().contains ("hollow"), "switched off, the tooltip says hollow");
                CHECK (gap (lit, ui::col::accent) < gap (dark, ui::col::accent) && gap (dark, ui::col::well) < gap (lit, ui::col::well),
                       "switched off, the key turns from the accent to the well colour");
                click (card.power);
                CHECK (now().on, "and on again");
            }
            doubleClick (box, { 20.f, 10.f });

            auto& g = card.grains;
            CHECK (g.isVisible() && g.getBounds() == card.graphArea(), "Grains shows its grain view");
            double position = -1.0;
            g.readPosition = [&position] { return position; };
            editor->setAnimations (true);
            root.tick();
            const auto& lines = g.lines();
            const double interval = g.interval(), sr = g.sampleRate();
            CHECK (std::abs (interval - grainInterval (now(), sr, g.display().bpm.load())) < 1.0e-9, "the grain view uses the effect's interval");
            const auto first = grainAt (now(), 0, fxSeed (2, 0), interval, sr);
            int expected = 0;
            for (int64_t k = 0; (double) k * interval < g.windowSamples(); ++k)
                if (grainAt (now(), k, fxSeed (2, 0), interval, sr).start < (int64_t) g.windowSamples()) ++expected;
            bool rowsOk = ! lines.empty();
            for (const auto& l : lines) rowsOk = rowsOk && l.row >= 0 && l.row < ui::GrainGraph::kRows && l.x1 > l.x0;
            CHECK ((int) lines.size() == expected && rowsOk && std::abs (lines.front().x0 - g.xOf ((double) first.start)) < 0.5f,
                   "nothing playing: the grains of the song's first 2 s, one line each");

            position = 3.0 * sr;
            root.tick();
            int asked = g.repaintsAsked;
            position += 0.1 * sr;
            root.tick();
            CHECK (g.repaintsAsked == asked + 1, "playing: the grains scroll with the song");
            asked = g.repaintsAsked;
            root.tick();
            CHECK (g.repaintsAsked == asked, "a position that did not move repaints nothing");
            editor->setAnimations (false);
            for (int i = 0; i < 30; ++i) { position += 0.05 * sr; root.tick(); }
            CHECK (g.repaintsAsked == asked, "Animations off: 30 ticks repaint the grains 0 times");
            editor->setAnimations (true);
            g.readPosition = nullptr;
            card.chooseType (FxType::None);
        }

        fx.slots[0]->chooseType (FxType::Dynamics);
        fx.slots[1]->chooseType (FxType::Filter);
        fx.slots[2]->chooseType (FxType::Shaper);
        CHECK (view.chains[2].slots[0].type == FxType::Dynamics && view.chains[2].slots[2].type == FxType::Shaper, "choose effects");
        fx.slots[0]->chooseMode (1);
        CHECK (view.chains[2].slots[0].mode == 1 && juce::String (fx.slots[0]->knobs[0].name) == "Depth", "OTT mode swaps the knobs");
        fx.move (0, 1);
        CHECK (view.chains[2].slots[0].type == FxType::Filter && view.chains[2].slots[1].type == FxType::Dynamics, "reorder slots");
        fx.slots[2]->chooseMode (fxModeCount (FxType::Shaper) - 1);
        auto& curve = fx.slots[2]->curve;
        const auto points = view.chains[2].slots[2].points.size();
        click (curve, curve.toScreen ({ 0.5f, 0.2f }));
        CHECK (view.chains[2].slots[2].points.size() == points + 1, "draw a shaper point");
        click (curve, curve.toScreen ({ 0.75f, 0.9f }));
        snapshot (*editor, "13_effects_master");
        doubleClick (curve, curve.toScreen ({ 0.5f, 0.2f }));
        CHECK (view.chains[2].slots[2].points.size() == points + 1, "remove a shaper point");
        click (fx.tabs[0]);
        CHECK (fx.chain == 0 && view.chains[0].slots[0].type == FxType::Delay, "bus 1 holds the delay");
        snapshot (*editor, "14_effects_bus1");

        // resizing scales the whole interface
        editor->setSize (ui::kWidth * 3 / 4, ui::kHeight * 3 / 4);
        click (root.tabs[0]);
        snapshot (*editor, "15_scaled_75");
        editor->setSize (ui::kWidth, ui::kHeight);

        root.selectLoop (0);
        CHECK (root.sequence.getY() == ui::kTallPanelTop, "loop settings push the lower panel down");
        click (root.clear);
        CHECK (view.loadedCount() == 0 && root.orbs.choose.isVisible(), "clear all");
        const juce::Rectangle<int> lower (0, ui::kPanelTop, ui::kWidth, ui::kBarTop - ui::kPanelTop);
        CHECK (root.sequence.getBounds() == lower && root.keyboard.getBounds() == lower && root.effects.getBounds() == lower,
               "the loop removed while its settings were open: the lower panel gets its full height back");
        click (root.undo);
        CHECK (view.loadedCount() == 3, "clear all can be undone");

        click (root.tabs[1]);
        {
            const auto at = root.keyboard.keyBounds (kRootNote + 2).getCentre();
            root.keyboard.mouseDown (mouse (root.keyboard, at, at));
        }
        root.top.drag.showPasses();
        CHECK (juce::Component::getNumCurrentlyModalComponents() == 1, "a menu is open");
        editor.reset();
        CHECK (! proc.keyboard.isNoteOn (1, kRootNote + 2), "closing the window lets a held key go");
        CHECK (juce::Component::getNumCurrentlyModalComponents() == 0, "closing the window closes its menu");
        std::unique_ptr<juce::AudioProcessorEditor> again (proc.createEditor());
        CHECK (again != nullptr, "editor reopens");
    }

    // The state of the design file's main frame, to lay the two side by side: one loop "Complex"
    // of 219 slices at 130 BPM in E minor, playing at 128 BPM, two bars of 1/16, slice 122 selected
    // with bus 1, gate 78 % and short fades, the pointer on the circle.
    {
        const auto complex = temp.getChildFile ("Complex.wav");
        {
            // 219 hits that ring on until the next one, so every slice fills its cell like a real loop
            constexpr int hits = 219;
            const int len = (int) (8 * 240.0 / 130.0 * kSr), spacing = len / hits;
            juce::AudioBuffer<float> audio (2, len);
            juce::Random rng (11);
            for (int i = 0; i < len; ++i)
            {
                const int h = i / spacing, at = i % spacing;
                const double env = 0.12 + 0.88 * std::exp (-at / (0.02 * kSr));
                const double f = 90.0 * (1.0 + (h * 7) % 13);
                const float v = (float) (env * (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * f * at / kSr)
                                                + 0.35 * (rng.nextFloat() * 2.f - 1.f)));
                audio.setSample (0, i, v);
                audio.setSample (1, i, v);
            }
            writeWav (complex, audio, kSr);
        }
        ChopShopProcessor proc (temp.getChildFile ("settings2"));
        proc.setPlayConfigDetails (0, 2, kSr, 256);
        proc.prepareToPlay (kSr, 256);
        std::unique_ptr<ChopShopEditor> editor (dynamic_cast<ChopShopEditor*> (proc.createEditor()));
        CHECK (editor != nullptr, "editor for the design's state");
        if (editor != nullptr)
        {
            auto& root = *editor->root;
            proc.loadLoop (complex);
            root.ctx.sync();
            const auto found = (int) root.ctx.view.loops[0].starts.size();
            std::printf ("design state: %d slices\n", found);
            CHECK (found > 150, "the design's loop is sliced finely");

            root.ctx.edit ([] (cs::Project& p)
            {
                auto& l = p.loops[0];
                l.tempo = 130.0;
                l.key = 4;   // E minor
                l.keyMajor = false;
                auto& pat = p.pattern;
                pat = {};
                pat.bars = 2;
                pat.division = 16;
                const int slice[] { 59, 92, 29, 143, 187, 206, 122, 13, 59, 92, 29, 143, 187, 206 };
                const int length[] { 2, 2, 4, 2, 2, 2, 4, 2, 2, 2, 2, 2, 2, 2 };
                int step = 0;
                for (size_t i = 0; i < std::size (slice); ++i)
                {
                    cs::Cell c;
                    c.start = step;
                    c.length = length[i];
                    step += length[i];
                    const cs::SliceRef ref { 0, juce::jmin (slice[i], (int) l.starts.size()) - 1 };
                    const auto it = std::find (pat.pids.begin(), pat.pids.end(), ref);
                    c.pid = (int) (it - pat.pids.begin());
                    if (it == pat.pids.end()) pat.pids.push_back (ref);
                    pat.cells.push_back (c);
                }
                pat.cells[0].bus1 = true;
                pat.cells[4].bus2 = true;
                pat.cells[9].repeats = 2;
                auto& chosen = pat.cells[6];
                chosen.bus1 = true;
                chosen.gate = 0.78f;
                chosen.fadeIn = chosen.fadeOut = 0.1f;
            });
            CHECK (root.ctx.view.pattern.cells.size() == 14 && root.ctx.view.pattern.totalSteps() == 32, "the design's pattern");

            root.ctx.setParam (ids::gate, 0.75f);
            root.ctx.setParam (ids::nudge, 0.12f);
            root.ctx.setParam (ids::chance, 1.f);
            root.ctx.setParam (ids::tight, 0.5f);
            root.ctx.setParam (ids::rndPitch, 0.f);
            root.ctx.setParam (ids::gain, (-1.f + 48.f) / 60.f);    // -1.0 dB
            root.ctx.setParam (ids::bpm, (128.f - 40.f) / 200.f);   // 128 BPM
            root.ctx.setParam (ids::play, 1.f);
            root.ctx.selectedCell = 6;
            root.ctx.sync();

            // half a step in, while the first slice still sounds (the design's playhead is one step further)
            juce::AudioBuffer<float> buffer (2, 256);
            juce::MidiBuffer midi;
            for (int i = 0; i < 12; ++i)
            {
                buffer.clear();
                proc.processBlock (buffer, midi);
            }
            CHECK (proc.isRunning(), "the design's state plays");
            root.tick();
            root.orbs.mouseMove (mouse (root.orbs, { 350.f, 30.f }, { 350.f, 30.f }, {}));
            snapshot (*editor, "16_design_state");

            // every theme on six screens, half size, in one sheet; and the main screen at full size
            int number = 0;
            for (const auto& theme : ui::themes())
            {
                editor->setTheme (theme.name);
                const auto file = "17_theme_" + juce::String (number++).paddedLeft ('0', 2) + "_" + theme.name.toLowerCase().replaceCharacter (' ', '_');
                juce::Image sheet (juce::Image::RGB, 1280, 1140, true);
                {
                    juce::Graphics g (sheet);
                    int shotIndex = 0;
                    auto put = [&]
                    {
                        const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
                        if (shotIndex == 0) writeImage (image, file);
                        g.drawImage (image, juce::Rectangle<float> ((float) (shotIndex % 2) * 640.f, (float) (shotIndex / 2) * 380.f, 640.f, 380.f));
                        ++shotIndex;
                    };
                    root.setTab (ui::Tab::sequence);
                    root.ctx.selectedCell = 6;
                    root.refresh();
                    root.orbs.mouseMove (mouse (root.orbs, { 350.f, 30.f }, { 350.f, 30.f }, {}));
                    put();
                    root.selectLoop (0);
                    put();
                    root.setTab (ui::Tab::keyboard);
                    put();
                    root.setTab (ui::Tab::effects);
                    put();
                    root.setTab (ui::Tab::sequence);
                    root.openPresets();
                    put();
                    root.openSettings();
                    put();
                    root.closeOverlay();
                }
                writeImage (sheet, file + "_sheet");

                // the colours text sits on: readable in every theme
                const auto& c = ui::activeTheme;
                const double ratios[] { contrast (c.text, c.space), contrast (c.soft, c.panel), contrast (c.dim, c.lower),
                                        contrast (c.accent, c.panel), contrast (c.warn, c.lane), contrast (c.sliceA, c.lane),
                                        contrast (c.sliceB, c.lane), contrast (c.sliceC, c.lane) };
                std::printf ("theme %-13s text %.1f  soft %.1f  dim %.1f  accent %.1f  warn %.1f  slices %.1f %.1f %.1f\n",
                             theme.name.toRawUTF8(), ratios[0], ratios[1], ratios[2], ratios[3], ratios[4], ratios[5], ratios[6], ratios[7]);
                CHECK (ratios[0] >= 7.0 && ratios[1] >= 4.5 && ratios[2] >= 3.5 && ratios[3] >= 3.0 && ratios[4] >= 3.0
                           && std::min ({ ratios[5], ratios[6], ratios[7] }) >= 1.8,
                       ("theme " + theme.name + ": text, labels, accent and slices stand out").toRawUTF8());

                // the backdrop: dots on the halftone themes, stars on the others; the stage's text readable over them
                const bool dotted = ! c.dots.empty();
                if (dotted)
                {
                    double worstText = 99.0, worstDim = 99.0;
                    for (auto d : c.dots)
                    {
                        const auto under = c.space.interpolatedWith (d, c.dotAlpha);
                        worstText = std::min (worstText, contrast (c.text, under));
                        worstDim = std::min (worstDim, contrast (c.dim, under));
                    }
                    std::printf ("      over the dots: text %.1f  dim %.1f\n", worstText, worstDim);
                    CHECK (worstText >= 4.5 && worstDim >= 3.0, ("theme " + theme.name + ": text stays readable over the dots").toRawUTF8());
                }
                auto& back = root.backdrop;
                const juce::Rectangle<int> stage (260, 120, 1000, 380);
                root.selectLoop (-1);
                const auto plain = paintBackdrop (back);
                const double share = offShare (plain, stage, c.space);
                CHECK (dotted ? share >= 0.02 : share < 0.005, ("theme " + theme.name + ": dots on the stage only when the theme has them").toRawUTF8());
                CHECK (plain.getPixelAt (5, ui::kPanelTop + 5) == c.lower, ("theme " + theme.name + ": no dots on the lower panel").toRawUTF8());
                root.selectLoop (0);
                CHECK (back.panelTop == ui::kTallPanelTop && paintBackdrop (back).getPixelAt (5, ui::kTallPanelTop + 5) == c.lower,
                       ("theme " + theme.name + ": none either with the loop settings open").toRawUTF8());
                root.selectLoop (-1);
                const int b0 = back.halftoneBuilds;
                paintBackdrop (back, 2.f);
                const int b1 = back.halftoneBuilds;
                paintBackdrop (back, 2.f);
                const int b2 = back.halftoneBuilds;
                paintBackdrop (back, 1.f);
                const int b3 = back.halftoneBuilds;
                CHECK (dotted ? (b1 == b0 + 1 && b2 == b1 && b3 == b2 + 1) : b3 == b0,
                       ("theme " + theme.name + ": the dot field is drawn again only for a new size").toRawUTF8());
            }
            editor->setTheme ("Original");
            CHECK (offShare (paintBackdrop (root.backdrop), { 260, 120, 1000, 380 }, ui::col::space) < 0.005,
                   "back to the original: stars, no dots left over");
        }
    }

    // 1.7.1: Departure Mono is wider than Inter; no label of ours may be cut short or run out of its box,
    // apart from names the user gives (loops, files, folders), which are shortened on purpose
    {
        juce::StringArray cut;
        for (const auto& s : ui::overflowed)
            cut.add (s);
        for (const auto& s : cut) std::printf ("  does not fit: \"%s\"\n", s.toRawUTF8());
        CHECK (cut.isEmpty(), "every label fits its box");
    }

    // one round of messages: JUCE deletes a closed menu's window there
    juce::MessageManager::callAsync ([] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
    juce::MessageManager::getInstance()->runDispatchLoop();

    temp.deleteRecursively();
    return testResult();
}
