#include "PluginEditor.h"

using namespace a90;
namespace { constexpr int kW = 1120, kH = 700, kOuterW = kW + 2 * theme::frame, kOuterH = kH + 2 * theme::frame; }

// One parameter: rotary control, name, value. Right-click: tempo ratio, MIDI learn, default.
class Knob final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob (AtriumProcessor& p, AtriumEditor& e, int id) : proc (p), editor (e), param (id), attach (*p.param (id), dial)
    {
        const auto& info = paramTable()[(size_t) id];
        juce::String n (paramName (id, p.algorithm->getIndex())); if (id >= pMachineA) n = n.substring (2);
        name.setText (n, juce::dontSendNotification); name.setJustificationType (juce::Justification::centred); name.setFont (AtriumLook::font (12.0f));
        for (auto* l : { &name, &value }) { l->setBorderSize (juce::BorderSize<int> (0)); l->setMinimumHorizontalScale (0.7f); }
        name.setInterceptsMouseClicks (false, false); value.setInterceptsMouseClicks (false, false);
        value.setJustificationType (juce::Justification::centred); value.setFont (AtriumLook::font (12.0f)); value.setColour (juce::Label::textColourId, theme::accent);
        dial.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); dial.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        dial.setColour (juce::Slider::rotarySliderFillColourId, info.origin == Origin::Extension ? theme::extension : theme::accent);
        dial.setDoubleClickReturnValue (true, info.def); dial.setPopupMenuEnabled (false);
        dial.setTitle (juce::String (info.name));
        dial.onValueChange = [this] { if (dial.isMouseButtonDown()) editor.touched (param); };
        dial.addMouseListener (this, false);
        for (auto* c : { (juce::Component*) &dial, (juce::Component*) &name, (juce::Component*) &value }) addAndMakeVisible (c);
    }
    ~Knob() override { dial.removeMouseListener (this); }
    void rename (const juce::String& s) { name.setText (s, juce::dontSendNotification); }
    void refresh (const Preset& p)
    {
        const float b = p.sound.beats[param];
        juce::String t = b > 0 ? juce::String (b, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " beat" : juce::String (paramText (param, p.sound.raw[param], p.sound.raw, p.sound.algorithm));
        if (proc.midi.learningParam() == param) t = "MIDI...";
        value.setText (t, juce::dontSendNotification);
    }
    void resized() override
    {
        auto r = getLocalBounds(); name.setBounds (r.removeFromTop (16)); value.setBounds (r.removeFromBottom (16)); dial.setBounds (r);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu()) { editor.touched (param); return; }
        juce::PopupMenu m; const Preset now = proc.snapshot();
        if (paramTable()[(size_t) param].tempo)
        {
            struct R { const char* n; float b; }; static const R rs[] { { "Absolute time", 0 }, { "1/32", .125f }, { "1/16 triplet", 1.0f / 6 }, { "1/16", .25f }, { "1/8 triplet", 1.0f / 3 }, { "1/16 dotted", .375f }, { "1/8", .5f },
                { "1/4 triplet", 2.0f / 3 }, { "1/8 dotted", .75f }, { "1/4", 1 }, { "1/4 dotted", 1.5f }, { "1/2", 2 }, { "1 bar", 4 }, { "2 bars", 8 } };
            juce::PopupMenu t; for (const auto& r : rs) t.addItem (r.n, true, std::abs (now.sound.beats[param] - r.b) < 0.002f, [this, b = r.b] { proc.editProgram ([this, b] (Preset& p) { p.sound.beats[param] = b; }); });
            m.addSubMenu ("Tempo ratio", t);
        }
        m.addItem ("MIDI learn", [this] { proc.midi.learn (param); });
        m.addItem ("Clear MIDI mapping", [this] { for (int cc = 0; cc < 128; ++cc) if (proc.midi.mapped (cc) == param) proc.midi.mapController (cc, -1); });
        m.addItem ("Reset to default", [this] { dial.setValue (paramTable()[(size_t) param].def, juce::sendNotificationSync); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }
private:
    AtriumProcessor& proc; AtriumEditor& editor; const int param;
    juce::Slider dial; juce::Label name, value; juce::SliderParameterAttachment attach;
};

// Amber display with program name, last touched parameter and level meters.
class AtriumEditor::Display final : public juce::Component
{
public:
    explicit Display (AtriumProcessor& p) : proc (p) {}
    int shown = -1; Preset preset;
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds(); g.setColour (theme::lcd); g.fillRoundedRectangle (r.toFloat(), 4.0f); g.setColour (theme::edge); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 4.0f, 1.0f);
        r.reduce (14, 8); auto m = r.removeFromRight (190);
        g.setColour (theme::amber); g.setFont (AtriumLook::mono (24.0f)); g.drawText (juce::String::fromUTF8 (preset.name.c_str()), r.removeFromTop (28), juce::Justification::centredLeft);
        g.setFont (AtriumLook::font (13.0f)); g.setColour (theme::amber.withAlpha (0.75f));
        juce::String line (algorithmTable()[(size_t) preset.sound.algorithm].name);
        if (! preset.bank.empty()) line << "   |   " << juce::String::fromUTF8 ((preset.bank + ": " + preset.category).c_str());
        if (! preset.reference.empty() && preset.reference[0] != 'L') line << "   |   after " << juce::String (preset.reference);
        g.drawText (line, r.removeFromTop (18), juce::Justification::centredLeft);
        g.drawText (shown >= 0 ? juce::String (paramName (shown, preset.sound.algorithm)) + "  " + juce::String (paramText (shown, preset.sound.raw[shown], preset.sound.raw, preset.sound.algorithm)) : juce::String::fromUTF8 (preset.description.c_str()), r, juce::Justification::centredLeft, true);
        const float v[] { proc.engine.meters.inL.load(), proc.engine.meters.inR.load(), proc.engine.meters.outL.load(), proc.engine.meters.outR.load() }; const char* n[] { "IN L", "IN R", "OUT L", "OUT R" };
        for (int i = 0; i < 4; ++i)
        {
            auto row = m.removeFromTop (m.getHeight() / (4 - i)).reduced (0, 3); g.setColour (theme::amber.withAlpha (0.65f)); g.setFont (AtriumLook::font (11.0f)); g.drawText (n[i], row.removeFromLeft (42), juce::Justification::centredLeft);
            const float db = juce::Decibels::gainToDecibels (v[i], -60.0f), x = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); const int cells = 28, w = row.getWidth() / cells;
            for (int k = 0; k < cells; ++k) { const bool on = (float) k / cells < x; g.setColour (on ? (k >= 27 ? juce::Colour (0xffe0482e) : k >= 24 ? juce::Colour (0xffffd84a) : theme::amber) : theme::amber.withAlpha (0.12f)); g.fillRect (row.getX() + k * w, row.getY(), w - 1, row.getHeight()); }
        }
    }
private:
    AtriumProcessor& proc;
};

class AtriumEditor::Browser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit Browser (AtriumProcessor& p) : proc (p)
    {
        search.setTextToShowWhenEmpty ("Search presets", theme::dim); search.onTextChange = [this] { refill(); }; search.setTitle ("Search presets"); search.setJustification (juce::Justification::centredLeft);
        bank.onChange = [this] { refill(); }; bank.setTitle ("Bank"); favs.setClickingTogglesState (true); favs.onClick = [this] { refill(); };
        star.onClick = [this] { const int r = list.getSelectedRow(); if (r >= 0 && r < (int) hits.size()) { const int i = hits[(size_t) r]; proc.library.setFavourite (i, ! proc.library.isFavourite (i)); refill(); } };
        save.onClick = [this] { askSave(); };
        file.onClick = [this] { juce::PopupMenu m; m.addItem ("Import...", [this] { importBank(); }); m.addItem ("Export current...", [this] { exportCurrent(); }); m.addItem ("Delete user preset", [this] { proc.library.removeUser (proc.currentPreset()); banksChanged(); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&file)); };
        list.setModel (this); list.setRowHeight (22); list.setTitle ("Presets");
        for (auto* c : { (juce::Component*) &search, (juce::Component*) &bank, (juce::Component*) &favs, (juce::Component*) &star, (juce::Component*) &save, (juce::Component*) &file, (juce::Component*) &list }) addAndMakeVisible (c);
        banksChanged();
    }
    void banksChanged()
    {
        const auto keep = bank.getText(); bank.clear (juce::dontSendNotification); bank.addItem ("All banks", 1); int id = 2;
        for (const auto& b : proc.library.banks()) bank.addItem (juce::String::fromUTF8 (b.c_str()), id++);
        bank.setSelectedId (1, juce::dontSendNotification); for (int i = 0; i < bank.getNumItems(); ++i) if (bank.getItemText (i) == keep) bank.setSelectedItemIndex (i, juce::dontSendNotification);
        refill();
    }
    void refill()
    {
        hits = proc.library.search (search.getText().toStdString(), bank.getSelectedId() <= 1 ? std::string() : bank.getText().toStdString(), favs.getToggleState());
        list.updateContent(); sync(); list.repaint();
    }
    void sync() { for (int i = 0; i < (int) hits.size(); ++i) if (hits[(size_t) i] == proc.currentPreset()) { list.selectRow (i, false, true); return; } list.deselectAllRows(); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (8); search.setBounds (r.removeFromTop (26)); r.removeFromTop (4); auto b = r.removeFromTop (26); favs.setBounds (b.removeFromRight (54)); b.removeFromRight (4); bank.setBounds (b);
        r.removeFromTop (4); auto f = r.removeFromBottom (26); r.removeFromBottom (4); const int w = f.getWidth() / 3; star.setBounds (f.removeFromLeft (w).reduced (1, 0)); save.setBounds (f.removeFromLeft (w).reduced (1, 0)); file.setBounds (f.reduced (1, 0)); list.setBounds (r);
    }
    void paint (juce::Graphics& g) override { g.setColour (theme::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f); g.setColour (theme::edge); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f, 1.0f); }
private:
    int getNumRows() override { return (int) hits.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel) override
    {
        if (row < 0 || row >= (int) hits.size()) return;
        const auto& p = proc.library.all()[(size_t) hits[(size_t) row]];
        if (sel) { g.setColour (theme::accent.withAlpha (0.16f)); g.fillRect (0, 0, w, h); }
        g.setFont (AtriumLook::font (13.5f)); g.setColour (sel ? theme::accent : theme::text); g.drawText ((proc.library.isFavourite (hits[(size_t) row]) ? "* " : "") + juce::String::fromUTF8 (p.name.c_str()), 8, 0, w - 90, h, juce::Justification::centredLeft);
        g.setFont (AtriumLook::font (11.0f)); g.setColour (theme::dim); g.drawText (juce::String (algorithmTable()[(size_t) p.sound.algorithm].shortName), w - 84, 0, 78, h, juce::Justification::centredRight);
    }
    void selectedRowsChanged (int row) override { if (row >= 0 && row < (int) hits.size() && hits[(size_t) row] != proc.currentPreset()) proc.loadPreset (hits[(size_t) row]); }
    void askSave()
    {
        window = std::make_unique<juce::AlertWindow> ("Save preset", "Name and category", juce::MessageBoxIconType::NoIcon); const auto p = proc.snapshot();
        window->addTextEditor ("name", juce::String::fromUTF8 (p.name.c_str())); window->addTextEditor ("category", "User"); window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int ok) {
            if (ok == 1) { auto q = proc.snapshot(); q.name = window->getTextEditorContents ("name").trim().toStdString(); q.category = window->getTextEditorContents ("category").trim().toStdString(); if (q.name.empty()) q.name = "Untitled"; const int i = proc.library.saveUser (q); if (i >= 0) proc.loadPreset (i); banksChanged(); }
            window->exitModalState (0); window->setVisible (false); }), false);
    }
    void importBank()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import presets", juce::File(), "*.a90");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) { if (c.getResult().existsAsFile()) { proc.library.importFile (c.getResult().getFullPathName().toStdString()); banksChanged(); } });
    }
    void exportCurrent()
    {
        chooser = std::make_unique<juce::FileChooser> ("Export preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (juce::String::fromUTF8 (proc.snapshot().name.c_str())) + ".a90"), "*.a90");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) c.getResult().replaceWithText (juce::String::fromUTF8 (serialise (proc.snapshot()).c_str())); });
    }
    AtriumProcessor& proc; juce::TextEditor search; juce::ComboBox bank; juce::TextButton favs { "Favs" }, star { "Favourite" }, save { "Save" }, file { "File" }; juce::ListBox list; std::vector<int> hits;
    std::unique_ptr<juce::AlertWindow> window; std::unique_ptr<juce::FileChooser> chooser;
};

// Up to 16 patches: source, destination and the destination offset at source 0 / 50 / 100 %.
class AtriumEditor::PatchPanel final : public juce::Component
{
public:
    explicit PatchPanel (AtriumProcessor& p) : proc (p)
    {
        add.onClick = [this] { proc.editProgram ([] (Preset& q) { Patch c; c.src = Src::Lfo1; c.dst = A (mOutLvl); const double v = q.sound.raw[c.dst]; c.lo = c.mid = c.hi = v; c.ref = 0.5; q.sound.add (c); }); };
        addAndMakeVisible (add);
    }
    void rebuild (const Preset& p)
    {
        rows.clear(); const auto& list = algorithmParams (p.sound.algorithm);
        for (int i = 0; i < p.sound.numPatches; ++i)
        {
            auto* r = rows.add (new Row); const Patch c = p.sound.patch[i];
            for (int s = 1; s < (int) Src::Count; ++s) r->src.addItem (srcName ((Src) s), s);
            for (int d : list) if (d >= 0 && (d < pArTSrc || d > pShTLvl)) r->dst.addItem (juce::String (paramTable()[(size_t) d].name), d + 1);
            r->src.setSelectedId ((int) c.src, juce::dontSendNotification); r->dst.setSelectedId (c.dst + 1, juce::dontSendNotification);
            r->src.onChange = [this, r, i] { edit (i, [r] (Patch& q) { q.src = (Src) r->src.getSelectedId(); q.ref = q.src == Src::Lfo1 || q.src == Src::Lfo2 || (q.src >= Src::Sine1 && q.src <= Src::Random2) || (q.src >= Src::Adjust && q.src <= Src::Custom4) ? 0.5 : 0.0; }); };
            r->dst.onChange = [this, r, i] { proc.editProgram ([r, i] (Preset& q) { auto& k = q.sound.patch[i]; k.dst = r->dst.getSelectedId() - 1; k.lo = k.mid = k.hi = q.sound.raw[k.dst]; }); };
            const double v[] { c.lo, c.mid, c.hi };
            for (int k = 0; k < 3; ++k)
            {
                auto& s = r->pt[k]; s.setSliderStyle (juce::Slider::LinearBar); s.setColour (juce::Slider::textBoxTextColourId, theme::text); s.setColour (juce::Slider::textBoxOutlineColourId, theme::edge); s.setColour (juce::Slider::trackColourId, theme::accent.withAlpha (0.28f)); s.setRange (paramTable()[(size_t) c.dst].min, paramTable()[(size_t) c.dst].max, 0.1); s.setValue (v[k], juce::dontSendNotification); s.setChangeNotificationOnlyOnRelease (true);
                s.onValueChange = [this, r, i, k] { const double x = r->pt[k].getValue(); edit (i, [k, x] (Patch& q) { (k == 0 ? q.lo : k == 1 ? q.mid : q.hi) = x; }); }; addAndMakeVisible (s);
            }
            r->del.setButtonText ("x"); r->del.onClick = [this, i] { proc.editProgram ([i] (Preset& q) { for (int k = i; k + 1 < q.sound.numPatches; ++k) q.sound.patch[k] = q.sound.patch[k + 1]; --q.sound.numPatches; }); };
            addAndMakeVisible (r->src); addAndMakeVisible (r->dst); addAndMakeVisible (r->del);
        }
        add.setEnabled (p.sound.numPatches < kMaxPatches); resized(); repaint();
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10); auto top = r.removeFromTop (26); add.setBounds (top.removeFromLeft (110)); r.removeFromTop (6);
        for (auto* q : rows) { auto l = r.removeFromTop (25).reduced (0, 1); q->src.setBounds (l.removeFromLeft (130)); l.removeFromLeft (6); q->dst.setBounds (l.removeFromLeft (190)); l.removeFromLeft (6); q->del.setBounds (l.removeFromRight (26)); l.removeFromRight (6); const int w = l.getWidth() / 3; for (auto& s : q->pt) s.setBounds (l.removeFromLeft (w).reduced (2, 0)); }
    }
    void paint (juce::Graphics& g) override { g.setColour (theme::dim); g.setFont (AtriumLook::font (12.0f)); g.drawText ("Source > destination, destination value at source 0 / 50 / 100 %", 130, 10, getWidth() - 140, 26, juce::Justification::centredLeft); }
private:
    struct Row { juce::ComboBox src, dst; juce::Slider pt[3]; juce::TextButton del; };
    // Rebuilding destroys the control that is calling us, so it is deferred to the editor timer.
    void edit (int i, std::function<void (Patch&)> f) { proc.editProgram ([i, f] (Preset& q) { f (q.sound.patch[i]); }); }
    AtriumProcessor& proc; juce::OwnedArray<Row> rows; juce::TextButton add { "Add patch" };
};

class AtriumEditor::Body final : public juce::Component
{
public:
    Body (AtriumProcessor& p, AtriumEditor& e) : display (p), browser (p), patches (p), proc (p), editor (e)
    {
        for (int i = 0; i < kNumAlgorithms; ++i) algo.addItem (algorithmTable()[(size_t) i].name, i + 1);
        algo.setTitle ("Algorithm"); algoAttach = std::make_unique<juce::ComboBoxParameterAttachment> (*proc.algorithm, algo);
        lock.setClickingTogglesState (true); lockAttach = std::make_unique<juce::ButtonParameterAttachment> (*proc.mixLock, lock);
        byp.setClickingTogglesState (true); bypAttach = std::make_unique<juce::ButtonParameterAttachment> (*proc.bypass, byp);
        static const char* names[kNumTabs] { "Reverb", "Echo / Reflect", "Stereo / Dynamics", "Modulation", "Patches", "Extended" };
        for (int i = 0; i < kNumTabs; ++i) { auto* b = tabs.add (new juce::TextButton (names[i])); b->setClickingTogglesState (true); b->setRadioGroupId (90); b->onClick = [this, i] { if (tab != i) { tab = i; rebuild(); } }; addAndMakeVisible (b); }
        tabs[0]->setToggleState (true, juce::dontSendNotification);
        for (int id : { (int) pMix, (int) pAdjust, (int) pCustom1, (int) pCustom2, (int) pCustom3, (int) pCustom4 }) { auto* k = perf.add (new Knob (proc, editor, id)); addAndMakeVisible (k); }
        for (auto* c : { (juce::Component*) &display, (juce::Component*) &browser, (juce::Component*) &algo, (juce::Component*) &lock, (juce::Component*) &byp }) addAndMakeVisible (c);
        addChildComponent (patches); setSize (kW, kH); rebuild();
    }
    void rebuild()
    {
        seen = proc.revision(); const Preset p = proc.snapshot(); display.preset = p; knobs.clear(); groups.clear();
        const auto& list = algorithmParams (p.sound.algorithm); juce::StringArray rows;
        switch (tab)
        {
            case tReverb:     rows = juce::StringArray { "Controls:A|Time:A", "Design:A", "Controls:B|Time:B", "Design:B" }; break;
            case tEcho:       rows = juce::StringArray { "Reflect:A", "Echo:A", "Delay:A", "Echo:B", "Reflect:B" }; break;
            case tStereo:     rows = juce::StringArray { "Controls", "Compress|Expand", "Spatial EQ", "Tempo" }; break;
            case tModulation: rows = juce::StringArray { "LFO1|LFO2", "Follow|AR Env", "Sw 1|Sw 2", "Latch|Mod Delay|S&Hold" }; break;
            case tExtended:   rows = juce::StringArray { "Extended" }; break;
            default: break;
        }
        for (const auto& row : rows)
        {
            Group g; const auto parts = juce::StringArray::fromTokens (row, "|", "");      // "a|b" shares one line
            for (const auto& part : parts) g.title += (g.title.isEmpty() ? "" : " / ") + part.upToFirstOccurrenceOf (":", false, false);
            if (row.contains (":")) g.title += "  " + blockName (p.sound.algorithm, row.endsWith ("B"));
            for (const auto& part : parts)
            for (int id : list) if (id >= 0 && id != pMix && juce::String (paramTable()[(size_t) id].row) == part) { auto* k = knobs.add (new Knob (proc, editor, id)); addAndMakeVisible (k); g.knobs.push_back (k); }
            if (! g.knobs.empty()) groups.push_back (g);
        }
        patches.setVisible (tab == tPatches); if (tab == tPatches) patches.rebuild (p);
        const std::string* labels[] { &p.adjustName, &p.customName[0], &p.customName[1], &p.customName[2], &p.customName[3] };
        for (int i = 0; i < 5; ++i) { perf[i + 1]->rename (labels[i]->empty() ? "-" : juce::String::fromUTF8 (labels[i]->c_str())); perf[i + 1]->setAlpha (labels[i]->empty() ? 0.4f : 1.0f); }
        browser.sync(); resized(); refresh(); repaint();
    }
    void refresh()
    {
        if (seen != proc.revision() && ! juce::Component::isMouseButtonDownAnywhere()) { rebuild(); return; }
        const Preset p = proc.snapshot(); display.preset = p; for (auto* k : knobs) k->refresh (p); for (auto* k : perf) k->refresh (p); display.repaint();
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14); auto top = r.removeFromTop (96); auto right = top.removeFromRight (150); display.setBounds (top.withTrimmedRight (10));
        algo.setBounds (right.removeFromTop (28)); right.removeFromTop (6); lock.setBounds (right.removeFromTop (28)); right.removeFromTop (6); byp.setBounds (right.removeFromTop (28)); r.removeFromTop (10);
        browser.setBounds (r.removeFromLeft (260)); r.removeFromLeft (10); auto bottom = r.removeFromBottom (112); perfArea = bottom; bottom.reduce (10, 8); const int w = bottom.getWidth() / juce::jmax (1, perf.size()); for (auto* k : perf) k->setBounds (bottom.removeFromLeft (w).reduced (4, 0));
        r.removeFromBottom (10); auto t = r.removeFromTop (28); const int tw = t.getWidth() / kNumTabs; for (auto* b : tabs) b->setBounds (t.removeFromLeft (tw).reduced (1, 0)); r.removeFromTop (6); mainArea = r; patches.setBounds (r);
        // Groups flow left to right and wrap; the knob size adapts to the number of rows.
        constexpr int cell = 78; const int perRow = juce::jmax (1, (r.getWidth() - 16) / cell); int lines = 0; for (auto& g : groups) lines += ((int) g.knobs.size() + perRow - 1) / perRow;
        const int titles = (int) groups.size() * 16, h = lines > 0 ? juce::jlimit (54, 92, (r.getHeight() - 12 - titles) / lines) : 80; int y = r.getY() + 6;
        for (auto& g : groups) { g.area = { r.getX() + 10, y, r.getWidth() - 20, 16 }; y += 16; int i = 0; for (auto* k : g.knobs) { k->setBounds (r.getX() + 8 + (i % perRow) * cell, y + (i / perRow) * h, cell, h - 2); ++i; } y += ((int) g.knobs.size() + perRow - 1) / perRow * h; }
    }
    void paint (juce::Graphics& g) override
    {
        AtriumLook::brushed (g, getLocalBounds(), theme::cream); g.setColour (theme::panel); g.fillRoundedRectangle (mainArea.toFloat(), 4.0f); g.fillRoundedRectangle (perfArea.toFloat(), 4.0f);
        g.setColour (theme::edge); for (const auto& a : { mainArea, perfArea }) g.drawRoundedRectangle (a.toFloat().reduced (0.5f), 4.0f, 1.0f);
        g.setFont (AtriumLook::font (11.5f, true)); for (const auto& q : groups) { g.setColour (theme::heading); g.drawText (q.title, q.area, juce::Justification::centredLeft); g.setColour (theme::edge); g.fillRect (q.area.getX() + 190, q.area.getCentreY(), q.area.getWidth() - 190, 1); }
    }
    Display display; Browser browser; PatchPanel patches;
private:
    struct Group { juce::String title; juce::Rectangle<int> area; std::vector<Knob*> knobs; };
    static juce::String blockName (int al, bool b)
    {
        static const char* n[] { "", "Concert Hall", "Random Hall", "Plate", "Ambience", "Chamber", "Room", "Room2", "Inverse", "Surround" }; const auto& a = algorithmTable()[(size_t) al];
        return (a.b == BlockType::None ? "" : b ? "B: " : "A: ") + juce::String (n[(int) (b ? a.b : a.a)]);
    }
    AtriumProcessor& proc; AtriumEditor& editor; juce::ComboBox algo; juce::TextButton lock { "Mix Lock" }, byp { "Bypass" };
    std::unique_ptr<juce::ComboBoxParameterAttachment> algoAttach; std::unique_ptr<juce::ButtonParameterAttachment> lockAttach, bypAttach;
    juce::OwnedArray<juce::TextButton> tabs; juce::OwnedArray<Knob> perf, knobs; std::vector<Group> groups; juce::Rectangle<int> mainArea, perfArea; int tab = 0, seen = -1;
};

AtriumEditor::AtriumEditor (AtriumProcessor& p) : AudioProcessorEditor (p)
{
    setLookAndFeel (&look); body = std::make_unique<Body> (p, *this); addAndMakeVisible (*body);
    setResizable (true, true); setResizeLimits (kOuterW * 6 / 10, kOuterH * 6 / 10, kOuterW * 2, kOuterH * 2); getConstrainer()->setFixedAspectRatio ((double) kOuterW / kOuterH); setSize (kOuterW, kOuterH); startTimerHz (24);
}
AtriumEditor::~AtriumEditor() { stopTimer(); body.reset(); setLookAndFeel (nullptr); }
void AtriumEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::cream);
    // The wood is rendered once per size and pixel density, then only copied.
    const float density = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int w = juce::roundToInt ((float) getWidth() * density), h = juce::roundToInt ((float) getHeight() * density);
    if (wood.getWidth() != w || wood.getHeight() != h) wood = AtriumLook::woodFrame (w, h, juce::roundToInt ((float) (theme::frame * w) / (float) kOuterW));
    g.drawImage (wood, getLocalBounds().toFloat());
}
void AtriumEditor::resized()
{
    const float s = (float) getWidth() / (float) kOuterW;
    if (body) body->setTransform (juce::AffineTransform::translation ((float) theme::frame, (float) theme::frame).scaled (s));
}
void AtriumEditor::touched (int id) { if (body) body->display.shown = id; }
void AtriumEditor::timerCallback() { if (body) body->refresh(); }
