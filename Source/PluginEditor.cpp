#include "PluginEditor.h"
#include "RAArt.h"             // generated: artwork, knob strips, font (juce_add_binary_data)

using namespace ra_gui;

//==============================================================================
const Art& Art::get()
{
    static const Art a = []
    {
        Art r;
        auto img = [] (const void* d, int n) { return juce::ImageCache::getFromMemory (d, n); };
        // nothing selected / all switches down (Speaker output, nothing marked), everything
        // selected / all switches up; the output area for Preamp Out and DI Out; greyed Sag
        r.down    = img (RAArt::Nothing_selected_all_switches_down_png, RAArt::Nothing_selected_all_switches_down_pngSize);
        r.up      = img (RAArt::Everything_selected_png, RAArt::Everything_selected_pngSize);
        r.preArea = img (RAArt::Preamp_Out_area_png, RAArt::Preamp_Out_area_pngSize);
        r.diArea  = img (RAArt::DI_Out_area_png, RAArt::DI_Out_area_pngSize);
        r.sagGrey = img (RAArt::Sag_greyed_png, RAArt::Sag_greyed_pngSize);
        r.handle  = img (RAArt::DI_Out_Slider_overlay_png, RAArt::DI_Out_Slider_overlay_pngSize);
        r.stripAmp   = img (RAArt::amp_knob_strip_png, RAArt::amp_knob_strip_pngSize);        // 101 x 175 px
        r.stripSmall = img (RAArt::small_knob_strip_png, RAArt::small_knob_strip_pngSize);    // 101 x 110 px
        r.stripLink  = img (RAArt::linkage_knob_strip_png, RAArt::linkage_knob_strip_pngSize); // 3 x 175 px
        r.face = juce::Typeface::createSystemTypefaceFor (RAArt::TeXGyreHerosCn_Bold_otf, RAArt::TeXGyreHerosCn_Bold_otfSize);
        r.faceRegular = juce::Typeface::createSystemTypefaceFor (RAArt::TeXGyreHeros_Regular_otf, RAArt::TeXGyreHeros_Regular_otfSize);
        return r;
    }();
    return a;
}

juce::Font Art::font (float h) const
{
    if (face != nullptr) return juce::Font (juce::FontOptions (face).withHeight (h));
    return juce::Font (juce::FontOptions (h, juce::Font::bold));
}

namespace
{
    const juce::Colour kText (0xffeeeeee), kLearn (0xffff9a1f);
    void drawPart (juce::Graphics& g, const juce::Image& src, juce::Rectangle<int> r)
    {
        r = r.getIntersection (src.getBounds());
        g.drawImage (src, r.getX(), r.getY(), r.getWidth(), r.getHeight(), r.getX(), r.getY(), r.getWidth(), r.getHeight());
    }
    // text in a box of the artwork (preset / MIDI / calibration)
    void boxText (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& t, bool arrow, bool centred = false)
    {
        g.setFont (Art::get().font (17.0f));
        g.setColour (kText);
        auto inner = r.reduced (10, 0);
        if (arrow)
        {
            auto a = inner.removeFromRight (14).toFloat().withSizeKeepingCentre (10.0f, 6.0f);
            juce::Path p; p.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());
            g.fillPath (p);
            inner.removeFromRight (6);
        }
        g.drawFittedText (t, inner, centred ? juce::Justification::centred : juce::Justification::centredLeft, 1, 0.8f);   // left, like "Default" / "Omni"
    }
}

//==============================================================================
PresetBar::PresetBar (PresetManager& pm) : presets (pm)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    refresh();
    startTimerHz (10);
}

void PresetBar::paint (juce::Graphics& g) { boxText (g, getLocalBounds(), shown, true); }
void PresetBar::mouseDown (const juce::MouseEvent&) { showMenu(); }

void PresetBar::refresh()
{
    auto text = presets.currentName() + (presets.isModified() ? " *" : "");
    if (text != shown) { shown = text; repaint(); }
}

void PresetBar::showMenu()
{
    const auto cur = presets.currentName();
    const bool isUser = cur != PresetManager::kDefaultName && PresetManager::exists (cur);
    const auto list = PresetManager::listPresets();
    juce::PopupMenu m;
    m.addItem (1, "Save preset...");
    m.addItem (2, "Save as default");
    m.addItem (3, "Rename...", isUser);
    m.addItem (4, "Delete current preset", isUser);
    m.addSeparator();
    m.addItem (10, PresetManager::kDefaultName, true, cur == PresetManager::kDefaultName);
    for (int i = 0; i < list.size(); ++i) m.addItem (100 + i, list[i], true, list[i] == cur);
    juce::Component::SafePointer<PresetBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, list] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        if (r == 1) self.doSaveAs();
        else if (r == 2) { if (! self.presets.saveAsDefault()) self.error ("Couldn't write the Default preset."); }
        else if (r == 3) self.doRename();
        else if (r == 4) self.doDelete();
        else if (r == 10) self.presets.loadDefault();
        else if (r >= 100 && r - 100 < list.size())
        { if (! self.presets.loadPreset (list[r - 100])) self.error ("Couldn't read preset \"" + list[r - 100] + "\"."); }
        self.refresh();
    });
}

void PresetBar::askName (const juce::String& t, const juce::String& initial, std::function<void (juce::String)> onOk)
{
    auto* w = new juce::AlertWindow (t, "Preset name:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", initial);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBar> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, onOk] (int r)
    {
        if (safe != nullptr && r == 1) onOk (w->getTextEditorContents ("name"));
    }), true);
}

void PresetBar::confirm (const juce::String& t, const juce::String& msg, const juce::String& yes, std::function<void()> onYes)
{
    juce::Component::SafePointer<PresetBar> safe (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                      .withTitle (t).withMessage (msg).withButton (yes).withButton ("Cancel")
                                      .withAssociatedComponent (this),
                                  [safe, onYes] (int r) { if (safe != nullptr && r == 1) onYes(); });
}

void PresetBar::error (const juce::String& msg)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                      .withTitle ("Presets").withMessage (msg).withButton ("OK").withAssociatedComponent (this),
                                  nullptr);
}

void PresetBar::doSaveAs()
{
    const auto cur = presets.currentName();
    askName ("Save preset", cur == PresetManager::kDefaultName ? juce::String() : cur, [this] (juce::String raw)
    {
        const auto name = PresetManager::cleanName (raw);
        if (name.isEmpty()) { error ("Please enter a name (\"Default\" is reserved)."); return; }
        auto save = [this, name] { if (! presets.savePreset (name)) error ("Couldn't save preset \"" + name + "\"."); refresh(); };
        if (PresetManager::exists (name)) confirm ("Save preset", "A preset named \"" + name + "\" already exists. Replace it?", "Replace", save);
        else save();
    });
}

void PresetBar::doRename()
{
    const auto cur = presets.currentName();
    askName ("Rename preset", cur, [this, cur] (juce::String raw)
    {
        const auto name = PresetManager::cleanName (raw);
        if (name.isEmpty()) { error ("Please enter a name (\"Default\" is reserved)."); return; }
        if (name == cur) return;
        if (PresetManager::exists (name) && ! name.equalsIgnoreCase (cur)) { error ("A preset named \"" + name + "\" already exists."); return; }
        if (! presets.renamePreset (cur, name)) error ("Couldn't rename the preset.");
        refresh();
    });
}

void PresetBar::doDelete()
{
    const auto cur = presets.currentName();
    confirm ("Delete preset", "Delete the preset \"" + cur + "\"? This can't be undone.", "Delete", [this, cur]
    {
        if (! presets.deletePreset (cur)) error ("Couldn't delete the preset.");
        refresh();
    });
}

//==============================================================================
void MidiBox::paint (juce::Graphics& g)
{
    shown = midi.channel();
    boxText (g, getLocalBounds(), shown == 0 ? juce::String ("Omni") : "Ch " + juce::String (shown), true);
}

void MidiBox::mouseDown (const juce::MouseEvent&)
{
    juce::PopupMenu m;
    m.addSectionHeader ("MIDI channel");
    m.addItem (1, "Omni", true, midi.channel() == 0);
    for (int c = 1; c <= 16; ++c) m.addItem (1 + c, "Channel " + juce::String (c), true, midi.channel() == c);
    m.addSeparator();
    m.addItem (100, "Clear all MIDI mappings", midi.numMapped() > 0);
    m.addSeparator();
    m.addItem (101, "Right-click a control for MIDI Learn", false);
    juce::Component::SafePointer<MidiBox> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r >= 1 && r <= 17) safe->midi.setChannel (r - 1);
        else if (r == 100) safe->midi.forgetAll();
        safe->repaint();
    });
}

//==============================================================================
ValueControl::ValueControl (RudeAngelEditor& ed, juce::RangedAudioParameter& p, const juce::Image* s, bool always)
    : param (p), editor (ed), strip (s), alwaysShow (always)
{
    midiIndex = ed.midi.indexOf (p.getParameterID());
}

bool ValueControl::hitTest (int x, int y)
{
    if (strip == nullptr) return true;
    const float c = getWidth() * 0.5f;                      // round knob body (the frame also holds the shadow)
    return juce::Point<float> ((float) x, (float) y).getDistanceFrom ({ c, c }) <= getWidth() * 0.34f;
}

juce::String ValueControl::valueText() const
{
    auto t = param.getCurrentValueAsText();
    if (alwaysShow || t == "-inf") return t;
    const auto unit = param.getLabel();
    return unit.isNotEmpty() ? t + " " + unit : t;
}

void ValueControl::paint (juce::Graphics& g)
{
    const float v = param.getValue();
    shownValue = v;
    shownMidi = midiIndex >= 0 ? editor.midi.codeFor (midiIndex) : -1;
    shownLearning = midiIndex >= 0 && editor.midi.isLearning (midiIndex);
    auto b = getLocalBounds().toFloat();

    if (strip != nullptr)
    {
        const int sz = strip->getWidth(), frames = strip->getHeight() / sz;
        const int f = juce::jlimit (0, frames - 1, juce::roundToInt (v * (float) (frames - 1)));
        g.drawImage (*strip, 0, 0, sz, sz, 0, f * sz, sz, sz);
        if (shownLearning)
        {
            g.setColour (kLearn);
            g.drawEllipse (b.withSizeKeepingCentre (b.getWidth() * 0.68f, b.getWidth() * 0.68f), 3.0f);
        }
        if ((hover || dragging) && entry == nullptr)
        {
            const float h = sz >= 150 ? 17.0f : 15.0f;
            const auto font = Art::get().font (h);
            auto txt = valueText();
            juce::String sub = shownLearning ? juce::String ("learning...") : MidiControl::describe (shownMidi);
            const float w = juce::jmax (juce::GlyphArrangement::getStringWidth (font, txt), 20.0f) + 12.0f;
            auto pill = juce::Rectangle<float> (w, h + 8.0f).withCentre (b.getCentre());
            g.setColour (juce::Colours::black.withAlpha (0.78f));
            g.fillRoundedRectangle (pill, 5.0f);
            g.setColour (kText);
            g.setFont (font);
            g.drawText (txt, pill, juce::Justification::centred, false);
            if (sub.isNotEmpty())
            {
                auto sr = juce::Rectangle<float> (b.getWidth(), 12.0f).withCentre ({ b.getCentreX(), pill.getBottom() + 9.0f });
                g.setFont (Art::get().font (10.0f));
                g.setColour (shownLearning ? kLearn : kText);
                g.drawText (sub, sr, juce::Justification::centred, false);
            }
        }
    }
    else if (entry == nullptr)
    {
        if (shownLearning) { g.setColour (kLearn); g.drawRect (b, 2.0f); }
        boxText (g, getLocalBounds(), valueText(), false, centred);
    }
}

void ValueControl::refresh()
{
    const int code = midiIndex >= 0 ? editor.midi.codeFor (midiIndex) : -1;
    const bool learn = midiIndex >= 0 && editor.midi.isLearning (midiIndex);
    if (param.getValue() != shownValue || code != shownMidi || learn != shownLearning) repaint();
}

void ValueControl::setNorm (float v)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    if (v != param.getValue()) param.setValueNotifyingHost (v);
    repaint();
}

void ValueControl::mouseDown (const juce::MouseEvent& e)
{
    if (entry != nullptr) closeEntry (false);
    if (e.mods.isPopupMenu())
    {
        if (midiIndex >= 0) editor.showMidiMenu (midiIndex, param.getName (64));
        return;
    }
    if (e.mods.isAltDown())                                 // Alt+click: default value
    {
        param.beginChangeGesture(); setNorm (param.getDefaultValue()); param.endChangeGesture();
        return;
    }
    dragging = true; moved = false;
    accNorm = param.getValue();
    lastX = e.getScreenX(); lastY = e.getScreenY();
    param.beginChangeGesture();
    repaint();
}

static bool isStepped (const juce::RangedAudioParameter& p) { return p.getNumSteps() <= 8; }

void ValueControl::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    // screen pixels (independent of the 75/100/125 % size); up / right = more
    const int d = (lastY - e.getScreenY()) + (e.getScreenX() - lastX);
    lastX = e.getScreenX(); lastY = e.getScreenY();
    if (d == 0) return;
    moved = true;
    const auto& range = param.getNormalisableRange();
    if (isStepped (param))                                  // Progressive Linkage: 60 px per position
    {
        accNorm = juce::jlimit (0.0f, 1.0f, accNorm + (float) d / (60.0f * (float) (param.getNumSteps() - 1)));
        setNorm (param.convertTo0to1 (param.convertFrom0to1 (accNorm)));
        return;
    }
    if (e.mods.isCommandDown())                             // Ctrl (Windows/Linux) / Cmd (Mac): 0.01 per pixel
    {
        const float real = juce::jlimit (range.start, range.end, range.convertFrom0to1 (accNorm) + 0.01f * (float) d);
        accNorm = range.convertTo0to1 (real);
    }
    else
        accNorm = juce::jlimit (0.0f, 1.0f, accNorm + (float) d / 250.0f);
    setNorm (accNorm);
}

void ValueControl::mouseUp (const juce::MouseEvent&)
{
    if (dragging && ! moved && isStepped (param))           // click: next position (after the last: the first)
    {
        const int n = param.getNumSteps();
        const int i = juce::roundToInt (param.getValue() * (float) (n - 1));
        setNorm ((float) ((i + 1) % n) / (float) (n - 1));
    }
    if (dragging) { dragging = false; param.endChangeGesture(); repaint(); }
}

void ValueControl::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float d = (w.deltaY != 0.0f ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (d == 0.0f) return;
    const auto& range = param.getNormalisableRange();
    float nv;
    if (isStepped (param))
        nv = juce::jlimit (0.0f, 1.0f, param.getValue() + (d > 0 ? 1.0f : -1.0f) / (float) (param.getNumSteps() - 1));
    else if (e.mods.isCommandDown())
        nv = range.convertTo0to1 (juce::jlimit (range.start, range.end, range.convertFrom0to1 (param.getValue()) + (d > 0 ? 0.01f : -0.01f)));
    else
        nv = param.getValue() + d * 0.08f;
    param.beginChangeGesture(); setNorm (nv); param.endChangeGesture();
}

void ValueControl::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isAltDown() || isStepped (param)) return;   // stepped: clicks step
    openEntry();
}

void ValueControl::openEntry()
{
    auto* parent = getParentComponent();
    if (parent == nullptr) return;
    entry = std::make_unique<juce::TextEditor>();
    entry->setFont (Art::get().font (strip != nullptr && strip->getWidth() < 150 ? 15.0f : 17.0f));
    entry->setJustification (juce::Justification::centred);
    entry->setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.9f));
    entry->setColour (juce::TextEditor::textColourId, kText);
    entry->setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff777777));
    entry->setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xffbbbbbb));
    entry->setText (param.getCurrentValueAsText(), false);
    entry->selectAll();
    const int w = strip != nullptr ? juce::jmax (100, getWidth() / 2) : juce::jmax (getWidth(), 86), h = 28;
    entry->setBounds (juce::Rectangle<int> (w, h).withCentre (getBounds().getCentre()));
    entry->onReturnKey = [this] { closeEntry (true); };
    entry->onEscapeKey = [this] { closeEntry (false); };
    entry->onFocusLost = [this] { closeEntry (false); };     // clicked outside the plugin window: cancel
    watched = getTopLevelComponent();                        // clicks anywhere in the editor
    if (watched != nullptr) watched->addMouseListener (&outsideClick, true);
    parent->addAndMakeVisible (*entry);
    entry->grabKeyboardFocus();
    repaint();
}

void ValueControl::clickWhileEditing (const juce::MouseEvent& e)
{
    if (entry == nullptr) return;
    auto* c = e.eventComponent;
    if (c == entry.get() || entry->isParentOf (c)) return;   // a click inside the box: keep typing
    closeEntry (false);
}

void ValueControl::closeEntry (bool apply)
{
    if (entry == nullptr) return;
    auto e = std::move (entry);                             // entry == nullptr from here (re-entrancy safe)
    if (watched != nullptr) { watched->removeMouseListener (&outsideClick); watched = nullptr; }
    if (apply)
    {
        const auto t = e->getText().trim();
        if (t.isNotEmpty())
        {
            param.beginChangeGesture();
            setNorm (param.getValueForText (t));
            param.endChangeGesture();
        }
    }
    e->onFocusLost = nullptr;
    juce::MessageManager::callAsync ([p = e.release()] { delete p; });   // not inside its own callback
    repaint();
}

//==============================================================================
DiSlider::DiSlider (RudeAngelEditor& ed, juce::RangedAudioParameter& p) : editor (ed), param (p)
{
    midiIndex = ed.midi.indexOf (p.getParameterID());
    setBounds (area());
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

float DiSlider::normAt (float x) const
{
    const float ax = x + (float) getX();                     // artwork x
    return juce::jlimit (0.0f, 1.0f, (ax - (float) kX0) / (float) (kX1 - kX0));
}

void DiSlider::setNorm (float v)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    if (v != param.getValue()) param.setValueNotifyingHost (v);
    repaint();
}

void DiSlider::paint (juce::Graphics& g)
{
    shownValue = param.getValue();
    shownMidi = midiIndex >= 0 ? editor.midi.codeFor (midiIndex) : -1;
    shownLearning = midiIndex >= 0 && editor.midi.isLearning (midiIndex);
    const auto& h = Art::get().handle;
    const float cx = (float) (kX0 - getX()) + shownValue * (float) (kX1 - kX0);
    const float cy = (float) (kY - getY());
    g.drawImageAt (h, juce::roundToInt (cx - h.getWidth() * 0.5f), juce::roundToInt (cy - h.getHeight() * 0.5f));
    if (shownLearning)
    {
        g.setColour (kLearn);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 6.0f, 2.0f);
    }
}

void DiSlider::refresh()
{
    const int code = midiIndex >= 0 ? editor.midi.codeFor (midiIndex) : -1;
    const bool learn = midiIndex >= 0 && editor.midi.isLearning (midiIndex);
    if (param.getValue() != shownValue || code != shownMidi || learn != shownLearning) repaint();
}

void DiSlider::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (midiIndex >= 0) editor.showMidiMenu (midiIndex, param.getName (64)); return; }
    param.beginChangeGesture();
    if (e.mods.isAltDown()) { setNorm (param.getDefaultValue()); param.endChangeGesture(); return; }
    dragging = true; fine = e.mods.isCommandDown();
    lastX = e.getScreenX(); accNorm = param.getValue();
    if (! fine) setNorm (normAt (e.position.x));             // click = jump to that point of the line
}

void DiSlider::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    if (e.mods.isCommandDown())                              // fine: 0.01 per screen pixel
    {
        const auto& range = param.getNormalisableRange();
        const int d = e.getScreenX() - lastX; lastX = e.getScreenX();
        accNorm = range.convertTo0to1 (juce::jlimit (range.start, range.end, range.convertFrom0to1 (accNorm) + 0.01f * (float) d));
        setNorm (accNorm);
    }
    else { lastX = e.getScreenX(); accNorm = normAt (e.position.x); setNorm (accNorm); }
}

void DiSlider::mouseUp (const juce::MouseEvent&)
{
    if (dragging) { dragging = false; param.endChangeGesture(); }
}

void DiSlider::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float d = (w.deltaY != 0.0f ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (d == 0.0f) return;
    const auto& range = param.getNormalisableRange();
    const float nv = e.mods.isCommandDown()
        ? range.convertTo0to1 (juce::jlimit (range.start, range.end, range.convertFrom0to1 (param.getValue()) + (d > 0 ? 0.01f : -0.01f)))
        : param.getValue() + d * 0.08f;
    param.beginChangeGesture(); setNorm (nv); param.endChangeGesture();
}

//==============================================================================
RAPanel::RAPanel (RudeAngelEditor& ed, juce::AudioProcessorValueTreeState& s, PresetManager& pm, MidiControl& mc)
    : editor (ed), state (s), midi (mc), presetBox (pm), midiBox (mc)
{
    setSize (kW, kH);
    setOpaque (true);

    const auto& A = Art::get();
    // ---- knobs (top-left of each strip frame, as placed on the mockup)
    addKnob ("volume", 345, 117, A.stripAmp);   addKnob ("treble", 515, 117, A.stripAmp);   addKnob ("mid", 685, 117, A.stripAmp);
    addKnob ("bass", 854, 117, A.stripAmp);     addKnob ("reverb", 1024, 117, A.stripAmp);
    addKnob ("linkage", 1292, 117, A.stripLink);
    addKnob ("sag", 738, 756, A.stripSmall);    addKnob ("inLevel", 846, 756, A.stripSmall);  addKnob ("outLevel", 953, 756, A.stripSmall);
    addKnob ("gateThresh", 1559, 756, A.stripSmall);  addKnob ("gateHold", 1666, 756, A.stripSmall);

    // ---- calibration level box
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter ("calDbu")))
    {
        auto c = std::make_unique<ValueControl> (editor, *p, nullptr, true);
        c->setBounds (88, 824, 118, 34);
        c->setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        addAndMakeVisible (*c);
        controls.push_back (std::move (c));
    }
    presetBox.setBounds (141, 454, 388, 34);  addAndMakeVisible (presetBox);
    midiBox.setBounds (544, 454, 119, 34);    addAndMakeVisible (midiBox);

    // ---- switches: "up" artwork where the switch is up
    addSwitch ("bypass",    0, true,  { 1646, 165, 50, 76 });   // Power (up = on)
    led = { 1551, 181, 48, 48 };                                 // lit when the plugin is on (not bypassed)
    addSwitch ("brightFat", 0, false, { 273, 174, 41, 60 });     // up = Bright
    addSwitch ("calOn",     1, false, { 44, 784, 23, 56 });
    addSwitch ("gateOn",    1, false, { 1407, 784, 23, 56 });

    // ---- inputs: click a jack (or its number) to select it; its LED lights
    addOption ("input", 0, { 92, 186, 38, 38 },  { 84, 140, 54, 92 });       // 1
    addOption ("input", 1, { 166, 186, 38, 38 }, { 158, 140, 54, 92 });      // 2
    // ---- Progressive Linkage labels (the knob itself clicks / drags too)
    addOption ("linkage", 0, {}, { 1276, 96, 66, 48 });                      // 2 x 6V6
    addOption ("linkage", 1, {}, { 1344, 78, 72, 44 });                      // 4 x EL34
    addOption ("linkage", 2, {}, { 1418, 96, 76, 48 });                      // Simul-Link

    // ---- hand-written options: the selected one is circled / underlined / pointed at
    addOption ("oversampling", 0, { 1574, 444, 63, 58 }, { 1574, 444, 63, 58 });     // 1x
    addOption ("oversampling", 1, { 1637, 444, 56, 58 }, { 1637, 444, 56, 58 });     // 2x
    addOption ("oversampling", 2, { 1693, 444, 50, 58 }, { 1693, 444, 50, 58 });     // 4x
    // OUTPUT: the arrow comes with that output's artwork (drawn in paint)
    addOption ("output", 2, {}, { 1040, 500, 260, 38 });                     // preamp only
    addOption ("output", 1, {}, { 1040, 540, 185, 38 });                     // DI out
    addOption ("output", 0, {}, { 1040, 578, 210, 38 });                     // speaker
    // Speaker only: Speaker Load and the 4 / 8 / 16 ohm jacks
    addOption ("speaker", 0, { 1291, 603, 65, 47 }, { 1288, 598, 72, 56 }, nullptr, 1);   // 1x12
    addOption ("speaker", 1, { 1371, 594, 71, 44 }, { 1366, 592, 78, 56 }, nullptr, 1);   // 2x12
    addOption ("speaker", 2, { 1448, 599, 62, 53 }, { 1446, 596, 68, 58 }, nullptr, 1);   // 4x10
    addOption ("jack", 0, { 1351, 711, 24, 12 }, { 1346, 692, 34, 34 }, nullptr, 1);      // 4
    addOption ("jack", 1, { 1388, 711, 24, 12 }, { 1383, 692, 34, 34 }, nullptr, 1);      // 8
    addOption ("jack", 2, { 1430, 711, 24, 12 }, { 1425, 692, 34, 34 }, nullptr, 1);      // 16
    outputParam = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter ("output"));

    // ---- DI Out: DI Level slider on the hand-drawn line, value in the box at its end
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter ("diLevel")))
    {
        diSlider = std::make_unique<DiSlider> (editor, *p);
        addChildComponent (*diSlider);
        auto c = std::make_unique<ValueControl> (editor, *p, nullptr, true);
        c->centred = true;
        c->setBounds (1472, 543, 74, 30);
        c->setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        addChildComponent (*c);
        diBox = c.get();
        controls.push_back (std::move (c));
    }

    startTimerHz (30);
}

void RAPanel::addKnob (const char* id, int x, int y, const juce::Image& img)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id));
    if (p == nullptr) return;
    auto c = std::make_unique<ValueControl> (editor, *p, &img, false);
    c->setBounds (x, y, img.getWidth(), img.getWidth());
    addAndMakeVisible (*c);
    if (juce::String (id) == "sag") powerAmpKnobs.push_back (c.get());
    controls.push_back (std::move (c));
}

void RAPanel::addSwitch (const char* id, int upIndex, bool invert, juce::Rectangle<int> art, int pad)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id));
    if (p == nullptr) return;
    spots.push_back ({ p, upIndex, invert, art, art.expanded (pad), midi.indexOf (id), true, nullptr, 7 });
}

void RAPanel::addOption (const char* id, int index, juce::Rectangle<int> art, juce::Rectangle<int> hit,
                           const juce::Image* img, int outMask)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id));
    if (p == nullptr) return;
    spots.push_back ({ p, index, false, art, hit, midi.indexOf (id), false, img, outMask });
}

int RAPanel::outputIndex() const
{
    return outputParam != nullptr ? indexOf (*outputParam) : 2;
}

int RAPanel::indexOf (const juce::RangedAudioParameter& p)
{
    const int n = juce::jmax (2, p.getNumSteps());
    return juce::roundToInt (p.getValue() * (float) (n - 1));
}

bool RAPanel::isUp (const Spot& s) const
{
    if (s.invert) return indexOf (*s.param) == 0;            // bypass off = switch up
    return indexOf (*s.param) == s.index;
}

const RAPanel::Spot* RAPanel::spotAt (juce::Point<int> pt) const
{
    const int out = outputIndex();
    for (auto& s : spots) if (((s.outMask >> out) & 1) != 0 && s.hit.contains (pt)) return &s;
    return nullptr;
}

void RAPanel::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const auto& art = Art::get();
    // output area: Speaker is the base artwork's; Preamp Out and DI Out have their own.
    // Preamp Out: Sag greyed out (not in that signal).
    const int out = outputIndex();
    g.drawImageAt (art.down, 0, 0);
    if (out == 2) { g.drawImageAt (art.preArea, kOutX, kOutY); g.drawImageAt (art.sagGrey, kSagGreyX, kSagGreyY); }
    else if (out == 1) g.drawImageAt (art.diArea, kOutX, kOutY);
    for (auto& s : spots)
        if (((s.outMask >> out) & 1) != 0 && isUp (s))
        {
            drawPart (g, s.img != nullptr ? *s.img : art.up, s.art);
            if (s.invert) drawPart (g, art.up, led);         // power LED follows the bypass switch
        }
    for (auto& s : spots)
        if (((s.outMask >> out) & 1) != 0 && s.midiIndex >= 0 && midi.isLearning (s.midiIndex))
        {
            g.setColour (kLearn);
            g.drawRoundedRectangle (s.hit.toFloat().reduced (1.0f), 6.0f, 2.0f);
        }
    // version number, bottom left (RUDEANGEL_VERSION in CMakeLists.txt)
    if (art.faceRegular != nullptr)
    {
        g.setFont (juce::Font (juce::FontOptions (art.faceRegular).withHeight (kVersionH)));
        g.setColour (juce::Colour (229, 230, 231));
        g.drawSingleLineText ("v" RUDEANGEL_VERSION_STRING, kVersionX, kVersionBaseline);
    }
}

void RAPanel::timerCallback()
{
    juce::String st;
    for (auto& s : spots) st << (isUp (s) ? '1' : '0') << (s.midiIndex >= 0 && midi.isLearning (s.midiIndex) ? 'L' : '-');
    if (st != lastState) { lastState = st; repaint(); }
    const int out = outputIndex();
    if (out != shownOutput)
    {
        shownOutput = out;
        if (diSlider != nullptr) diSlider->setVisible (out == 1);
        if (diBox != nullptr) diBox->setVisible (out == 1);
        for (auto* k : powerAmpKnobs) k->setVisible (out != 2);
        repaint();
    }
    for (auto& c : controls) c->refresh();
    if (diSlider != nullptr && diSlider->isVisible()) diSlider->refresh();
}

void RAPanel::mouseMove (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    if (triangle.contains (pt)) setMouseCursor (juce::MouseCursor::BottomRightCornerResizeCursor);
    else if (spotAt (pt) != nullptr) setMouseCursor (juce::MouseCursor::PointingHandCursor);
    else setMouseCursor (juce::MouseCursor::NormalCursor);
}

void RAPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    if (triangle.contains (pt) && ! e.mods.isPopupMenu()) { resizing = true; return; }
    const auto* s = spotAt (pt);
    if (s == nullptr) return;
    if (e.mods.isPopupMenu())
    {
        if (s->midiIndex >= 0) editor.showMidiMenu (s->midiIndex, s->param->getName (64));
        return;
    }
    auto& p = *s->param;
    const int target = s->toggle ? 1 - indexOf (p)          // a switch: flip it
                                 : s->index;                // an option: select it
    if (target == indexOf (p)) return;
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.convertTo0to1 ((float) target));
    p.endChangeGesture();
    repaint();
}

void RAPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (! resizing) return;
    // the editor's width follows the mouse; it snaps to 75 / 100 / 125 %. e.x is in artwork
    // units (1800 = the current width), so the wanted width in screen pixels is x * current scale.
    const float w = e.position.x * RudeAngelEditor::kScales[editor.scaleIndex()];
    const int i = RudeAngelEditor::nearestScale (w);
    if (i != editor.scaleIndex()) editor.setScaleIndex (i, true);
}

void RAPanel::mouseUp (const juce::MouseEvent&) { resizing = false; }

//==============================================================================
constexpr float RudeAngelEditor::kScales[3];

int RudeAngelEditor::nearestScale (float width)
{
    int best = 1; float bd = 1e9f;
    for (int i = 0; i < 3; ++i)
    {
        const float d = std::abs (width - (float) kW * kScales[i]);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

RudeAngelEditor::RudeAngelEditor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s, PresetManager& pm, MidiControl& mc)
    : AudioProcessorEditor (p), midi (mc), panel (*this, s, pm, mc)
{
    addAndMakeVisible (panel);
    if (auto xml = juce::XmlDocument::parse (sizeFile()))
        scaleIdx = juce::jlimit (0, 2, xml->getIntAttribute ("size", 1));
    snap.ed = this;
    setConstrainer (&snap);
    setResizable (true, false);                 // host resizing snaps too; no JUCE corner (the artwork has one)
    applyLayout();
    startTimer (300);                           // follows a move to a screen with other display scaling
}

float RudeAngelEditor::systemScale() const
{
   #if JUCE_MAC
    return 1.0f;
   #else
    // total scale from this editor's units to screen pixels: the host's content scale (applied to
    // the editor as a transform) and the window's display scaling (Windows per-monitor DPI)
    const float s = juce::Component::getApproximateScaleFactorForComponent (this);
    return s > 0.2f && s < 8.0f ? s : 1.0f;
   #endif
}

void RudeAngelEditor::setScaleFactor (float f)
{
    // The VST3 wrapper calls this when the display scale changes (Windows 150 %, a move to another
    // monitor), then sets the editor back to its previous size in editor units. That size isn't a
    // user resize: keep the chosen 75 / 100 / 125 % and re-fit afterwards.
    hostScaling = true;
    AudioProcessorEditor::setScaleFactor (f);
    applyLayout();
    juce::Component::SafePointer<RudeAngelEditor> safe (this);
    juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->hostScaling = false; safe->applyLayout(); } });
}

void RudeAngelEditor::applyLayout()
{
    setScaleIndex (scaleIdx, false);
}

void RudeAngelEditor::setScaleIndex (int i, bool save)
{
    i = juce::jlimit (0, 2, i);
    const float sc = kScales[i];
    if (save && i != scaleIdx)
    {
        juce::XmlElement xml ("RudeAngelEditor");
        xml.setAttribute ("size", i);
        sizeFile().getParentDirectory().createDirectory();
        xml.writeTo (sizeFile());
    }
    scaleIdx = i;
    appliedSys = systemScale();
    const float u = sc / appliedSys;            // editor units per artwork pixel
    panel.setTransform (juce::AffineTransform::scale (u));
    panel.setTopLeftPosition (0, 0);
    setSize ((int) std::ceil (kW * u - 0.01f), (int) std::ceil (kH * u - 0.01f));
}

void RudeAngelEditor::resized()
{
    // a size set by the host (or anyone) snaps to the nearest of 75 / 100 / 125 % (screen pixels)
    const float sys = systemScale();
    if (hostScaling)
    {
        panel.setTransform (juce::AffineTransform::scale (kScales[scaleIdx] / sys));
        panel.setTopLeftPosition (0, 0);
        return;
    }
    const int i = nearestScale ((float) getWidth() * sys);
    const float u = kScales[i] / sys;
    if (i != scaleIdx || std::abs (getWidth() - (int) std::ceil (kW * u - 0.01f)) > 1 || std::abs (getHeight() - (int) std::ceil (kH * u - 0.01f)) > 1)
    {
        juce::Component::SafePointer<RudeAngelEditor> safe (this);
        if (i != scaleIdx) setScaleIndex (i, true);
        else juce::MessageManager::callAsync ([safe, i] { if (safe != nullptr) safe->setScaleIndex (i, false); });
        return;
    }
    panel.setTransform (juce::AffineTransform::scale (u));
    panel.setTopLeftPosition (0, 0);
}

void RudeAngelEditor::showMidiMenu (int i, const juce::String& name)
{
    const int code = midi.codeFor (i);
    juce::PopupMenu m;
    m.addSectionHeader (name);
    if (midi.isLearning (i)) m.addItem (2, "Cancel MIDI Learn");
    else m.addItem (1, "MIDI Learn");
    m.addItem (3, code >= 0 ? "Forget MIDI (" + MidiControl::describe (code) + ")" : juce::String ("Forget MIDI"), code >= 0);
    juce::Component::SafePointer<RudeAngelEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options(), [safe, i] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 1) safe->midi.startLearn (i);
        else if (r == 2) safe->midi.cancelLearn();
        else if (r == 3) safe->midi.forget (i);
    });
}
