// Renders the plugin editor to PNGs (artwork/overlay check, no host needed) and checks the mouse.
//   snapshot <out-prefix>  ->  <prefix>_default.png, _allon.png (as mockup 2), _preamp.png (as 3),
//                              _di.png (as 4), _hover.png, _125.png
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>
static void save (juce::Component& c, const juce::String& path)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    juce::File out { path }; out.deleteFile();
    juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("%s  %d x %d\n", path.toRawUTF8(), img.getWidth(), img.getHeight());
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String prefix = argc > 1 ? juce::String (argv[1]) : juce::String ("editor");
    RudeAngelProcessor proc;
    proc.prepareToPlay (96000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto pump = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (150); };
    pump();
    save (*ed, prefix + "_default.png");
    auto set = [&] (const char* id, float norm) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (norm); };
    auto val = [&] (const char* id) { return proc.apvts.getParameter (id)->getCurrentValueAsText(); };
    set ("calOn", 1.0f); set ("gateOn", 1.0f); set ("brightFat", 0.0f); set ("bypass", 0.0f);
    pump();
    save (*ed, prefix + "_allon.png");
    set ("output", 1.0f); pump(); save (*ed, prefix + "_preamp.png");
    set ("output", 0.5f); set ("diLevel", 0.5f); pump(); save (*ed, prefix + "_di.png");
    set ("output", 0.0f);
    set ("volume", 0.0f); set ("treble", 1.0f); set ("linkage", 0.0f); set ("gateThresh", 0.0f); set ("outLevel", 1.0f);
    pump();
    std::function<void (juce::Component&)> hov = [&] (juce::Component& c)
    { for (auto* ch : c.getChildren()) { if (auto* v = dynamic_cast<ValueControl*> (ch)) v->setHover (true); hov (*ch); } };
    hov (*ed);
    save (*ed, prefix + "_hover.png");
    std::function<void (juce::Component&)> unhov = [&] (juce::Component& c)
    { for (auto* ch : c.getChildren()) { if (auto* v = dynamic_cast<ValueControl*> (ch)) v->setHover (false); unhov (*ch); } };
    unhov (*ed);
    ed->setBounds (0, 0, 2300, 1100);
    std::printf ("host asks 2300 x 1100 -> %d x %d\n", ed->getWidth(), ed->getHeight());
    save (*ed, prefix + "_125.png");
    ed->setBounds (0, 0, 1800, 900);

    auto src = juce::Desktop::getInstance().getMainMouseSource();
    auto ev = [&] (juce::Component& c, juce::Point<float> pos, juce::ModifierKeys m, int clicks = 1, bool dragged = false)
    { return juce::MouseEvent (src, pos, m, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, juce::Time::getCurrentTime(), pos, juce::Time::getCurrentTime(), clicks, dragged); };
    RAPanel* panel = nullptr; ValueControl* vol = nullptr; ValueControl* link = nullptr; ValueControl* sag = nullptr;
    std::function<void (juce::Component&)> find = [&] (juce::Component& c)
    { for (auto* ch : c.getChildren()) { if (auto* p = dynamic_cast<RAPanel*> (ch)) panel = p;
        if (auto* v = dynamic_cast<ValueControl*> (ch)) { auto id = v->param.getParameterID(); if (id == "volume") vol = v; if (id == "linkage") link = v; if (id == "sag") sag = v; }
        find (*ch); } };
    find (*ed);
    const auto none = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    const auto alt = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier);
    const auto fine = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier);
    auto click = [&] (int x, int y) { panel->mouseDown (ev (*panel, { (float) x, (float) y }, none)); panel->mouseUp (ev (*panel, { (float) x, (float) y }, none)); };
    std::printf ("Volume knob at (%d, %d), %d px; hit centre %d, r 50 %d, r 70 %d\n", vol->getX(), vol->getY(), vol->getWidth(),
                 (int) vol->hitTest (87, 87), (int) vol->hitTest (137, 87), (int) vol->hitTest (157, 87));
    vol->mouseDown (ev (*vol, { 87, 87 }, alt)); vol->mouseUp (ev (*vol, { 87, 87 }, alt));
    std::printf ("Volume at 0, Alt+click -> %s (default 5.00)\n", val ("volume").toRawUTF8());
    vol->mouseDown (ev (*vol, { 87, 87 }, fine)); vol->mouseDrag (ev (*vol, { 87, 80 }, fine, 1, true)); vol->mouseUp (ev (*vol, { 87, 80 }, fine));
    std::printf ("Ctrl/Cmd-drag up 7 px -> %s (5.07)\n", val ("volume").toRawUTF8());
    vol->mouseDoubleClick (ev (*vol, { 87, 87 }, none, 2));
    juce::TextEditor* te = nullptr;
    for (auto* ch : panel->getChildren()) if (auto* t = dynamic_cast<juce::TextEditor*> (ch)) te = t;
    if (te) { te->setText ("7.25"); te->onReturnKey(); }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    std::printf ("double-click, type 7.25 -> %s\n", val ("volume").toRawUTF8());
    for (int i = 0; i < 3; ++i)
    { link->mouseDown (ev (*link, { 87, 87 }, none)); link->mouseUp (ev (*link, { 87, 87 }, none)); std::printf ("click Linkage knob -> %s\n", val ("linkage").toRawUTF8()); }
    link->mouseDown (ev (*link, { 87, 87 }, none)); link->mouseDrag (ev (*link, { 87, 20 }, none, 1, true)); link->mouseUp (ev (*link, { 87, 20 }, none));
    std::printf ("drag Linkage up 67 px -> %s\n", val ("linkage").toRawUTF8());
    link->mouseDown (ev (*link, { 87, 87 }, alt)); link->mouseUp (ev (*link, { 87, 87 }, alt));
    std::printf ("Alt+click Linkage -> %s (default)\n", val ("linkage").toRawUTF8());
    for (auto& l : { std::make_pair (1309, 115), std::make_pair (1380, 95), std::make_pair (1458, 118) })
    { click (l.first, l.second); std::printf ("click label at x %d -> Linkage %s\n", l.first, val ("linkage").toRawUTF8()); }
    click (184, 205); std::printf ("click input 2 jack -> Input %s\n", val ("input").toRawUTF8());
    click (110, 152); std::printf ("click '1' -> Input %s\n", val ("input").toRawUTF8());
    click (293, 205); std::printf ("click Bright/Fat -> %s\n", val ("brightFat").toRawUTF8());
    click (293, 205); std::printf ("click Bright/Fat -> %s\n", val ("brightFat").toRawUTF8());
    click (1670, 203); std::printf ("click Power -> Bypass %s\n", val ("bypass").toRawUTF8());
    click (1670, 203); std::printf ("click Power -> Bypass %s\n", val ("bypass").toRawUTF8());
    for (int x : { 1605, 1665, 1718 }) { click (x, 472); std::printf ("click oversampling x=%d -> %s\n", x, val ("oversampling").toRawUTF8()); }
    click (55, 812); std::printf ("click Calibration toggle -> %s\n", val ("calOn").toRawUTF8());
    click (1418, 812); std::printf ("click Noise Gate toggle -> %s\n", val ("gateOn").toRawUTF8());
    for (int x : { 1322, 1405, 1478 }) { click (x, 625); std::printf ("Speaker: click load x=%d -> %s\n", x, val ("speaker").toRawUTF8()); }
    for (int x : { 1362, 1399, 1441 }) { click (x, 705); std::printf ("Speaker: click jack x=%d -> %s\n", x, val ("jack").toRawUTF8()); }
    click (1150, 518); pump(); std::printf ("click 'preamp only' -> Output %s, Sag knob %s\n", val ("output").toRawUTF8(), sag->isVisible() ? "shown" : "hidden (greyed)");
    const auto spk = val ("speaker"); click (1322, 625); std::printf ("Preamp Out: click where 1x12 is -> Speaker %s (unchanged: %s)\n", val ("speaker").toRawUTF8(), spk.toRawUTF8());
    click (1130, 560); pump(); std::printf ("click 'DI out' -> Output %s, Sag knob %s\n", val ("output").toRawUTF8(), sag->isVisible() ? "shown" : "hidden");
    DiSlider* sl = nullptr;
    for (auto* ch : panel->getChildren()) if (auto* d = dynamic_cast<DiSlider*> (ch)) sl = d;
    if (sl != nullptr && sl->isVisible())
    {
        auto at = [&] (int ax) { return juce::Point<float> ((float) (ax - sl->getX()), (float) (DiSlider::kY - sl->getY())); };
        sl->mouseDown (ev (*sl, at (DiSlider::kX0), none)); sl->mouseUp (ev (*sl, at (DiSlider::kX0), none));
        std::printf ("DI slider: click left end -> %s\n", val ("diLevel").toRawUTF8());
        sl->mouseDown (ev (*sl, at ((DiSlider::kX0 + DiSlider::kX1) / 2), none)); sl->mouseUp (ev (*sl, at ((DiSlider::kX0 + DiSlider::kX1) / 2), none));
        std::printf ("DI slider: click middle -> %s\n", val ("diLevel").toRawUTF8());
        sl->mouseDown (ev (*sl, at (DiSlider::kX0 + 10), none)); sl->mouseDrag (ev (*sl, at (DiSlider::kX1 + 30), none, 1, true)); sl->mouseUp (ev (*sl, at (DiSlider::kX1 + 30), none));
        std::printf ("DI slider: drag past the right end -> %s\n", val ("diLevel").toRawUTF8());
    }
    else std::printf ("DI slider MISSING\n");
    click (1150, 596); pump(); std::printf ("click 'speaker' -> Output %s, DI slider %s\n", val ("output").toRawUTF8(), sl != nullptr && sl->isVisible() ? "shown" : "hidden");
    // ---- noise gate (new in v0.04): a -60 dBFS note under a -40 dB threshold is muted
    {
        RudeAngelProcessor g; g.prepareToPlay (48000.0, 512);
        auto setp = [&] (const char* id, float v) { auto* p = g.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        auto run = [&] (float amp)
        {
            juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer mb; double e = 0; int ph = 0;
            for (int k = 0; k < 200; ++k)
            {
                for (int i = 0; i < 512; ++i, ++ph) { const float v = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * ph / 48000.0); b.setSample (0, i, v); b.setSample (1, i, v); }
                g.processBlock (b, mb);
                if (k >= 150) for (int i = 0; i < 512; ++i) e += (double) b.getSample (0, i) * b.getSample (0, i);
            }
            return 10.0 * std::log10 (e / (50.0 * 512.0) + 1e-30);
        };
        const double off = run (0.001f);
        setp ("gateOn", 1.0f); setp ("gateThresh", -40.0f);
        const double on = run (0.001f);
        const double loud = run (0.1f);
        std::printf ("Noise gate: -60 dBFS note, gate off %.1f dBFS, gate on (-40 dB) %.1f dBFS; -20 dBFS note with gate on %.1f dBFS\n", off, on, loud);
    }
    return 0;
}
