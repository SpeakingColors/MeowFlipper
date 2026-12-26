// Opens the real window, saves pictures and checks presets, saving, loading, capture, playing and the wav you drag out.
// window_test OUTDIR [scale]
#include "Processor.h"
#include "Editor.h"
#include "kit_tour.h"
#include <iostream>
static int fails = 0; static void check(bool ok, const juce::String& s) { std::cout << (ok ? "ok:   " : "FAIL: ") << s << std::endl; if (! ok) ++fails; }
struct Head : juce::AudioPlayHead { double bpm = 150; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm(bpm); i.setIsPlaying(true); return i; } };
struct Run : juce::Timer
{
    FlipProcessor p; Head head; std::unique_ptr<juce::AudioProcessorEditor> ed; juce::File out; float scale = 1, last = 0, jump = 0, top = 0; int step = 0; std::vector<float> heard;
    explicit Run(const juce::File& o, float s) : out(o), scale(s) { p.setPlayHead(&head); p.setRateAndBufferSizeDetails(48000, 512); p.prepareToPlay(48000, 512); play(.05); check(p.waitForRender(10000), "first render is ready"); ed.reset(p.createEditor()); startTimer(60); }
    template <class F> void play(double secs, F in) { juce::AudioBuffer<float> b(2, 512); juce::MidiBuffer m; int t = 0; for (int k = 0; k < (int) std::ceil(secs * 48000 / 512); ++k) { for (int i = 0; i < 512; ++i, ++t) { const float v = in(t / 48000.); b.setSample(0, i, v); b.setSample(1, i, v); } p.processBlock(b, m); for (int i = 0; i < 512; ++i) { const float v = b.getSample(0, i); jump = juce::jmax(jump, std::abs(v - last)); last = v; top = juce::jmax(top, std::abs(v)); heard.push_back(v); } } }
    void play(double secs) { play(secs, [](double) { return 0.f; }); }
    void set(const char* id, float v) { auto* q = p.apvts.getParameter(id); q->setValueNotifyingHost(q->convertTo0to1(v)); } void preset(const juce::String& n) { for (size_t i = 0; i < p.presets.all().size(); ++i) if (p.presets.all()[i].name == n) p.presets.load((int) i); }
    void shot(const juce::String& n) { auto im = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale); juce::PNGImageFormat f; auto file = out.getChildFile(n + ".png"); file.deleteFile(); juce::FileOutputStream s(file); f.writeImageToStream(im, s); }
    juce::Component* find(juce::Component* c, const juce::String& t) { if (c->getTitle() == t && c->isVisible()) return c; for (auto* k : c->getChildren()) if (auto* r = find(k, t)) return r; return nullptr; }
    void click(const char* n) { auto* b = dynamic_cast<juce::Button*>(find(ed.get(), n)); check(b != nullptr && b->onClick, juce::String("button ") + n); if (b && b->onClick) b->onClick(); }
    static float tone(double t) { return (float) (.5 * std::sin(2764.6 * t) * std::exp(-6 * t)); }
    void timerCallback() override
    {
        auto& body = *dynamic_cast<FlipBody*>(ed->getChildComponent(0)); const int s = step++;
        if (s == 5) { p.seek(1.4); play(.02); } if (s == 8) { shot("wave"); kit::writeTour(*ed, body, out.getChildFile("tour")); }
        if (s == 10) { preset("Big Vocal Rush"); set("hpf", 180); set("p1g", 5); set("p1f", 900); body.setView(1); p.waitForRender(10000); } if (s == 14) shot("eq");
        if (s == 16) { preset("Pitch Dive Rise"); set("tsync", 1); set("tnote", 5); play(.02); p.waitForRender(10000); body.setView(2); } if (s == 20) shot("pitch");
        if (s == 22) { preset("Bar Sync Swell"); body.setView(0); p.waitForRender(10000); const auto r = p.shown(); check(r->p.bpm == 150 && std::abs((double) r->r.hit / 48000 - 1.6) < .0001, "one bar at 150 BPM from the host: the hit is at " + juce::String((double) r->r.hit / 48000, 4) + " s"); } if (s == 24) shot("sync");
        if (s == 26) { body.ui.look = 0; body.onSettings(); } if (s == 28) { shot("look-navy"); body.ui.look = 2; body.onSettings(); } if (s == 30) { shot("look-charcoal"); body.ui.look = 1; body.onSettings(); }
        if (s == 32) click("Guide"); if (s == 34) { shot("guide"); click("Close"); } if (s == 36) click("Settings"); if (s == 38) { shot("settings"); click("Close"); } if (s == 40) click("About & Support"); if (s == 42) { shot("about"); click("Close"); } if (s == 44) click("Preset list"); if (s == 46) { shot("menu"); for (auto* c : juce::Array<juce::Component*>(body.getChildren())) if (auto* m = dynamic_cast<kit::Menu*>(c)) m->close(); }
        if (s == 48)
        {
            preset("Classic Snare Swell"); p.waitForRender(10000); const auto r = p.shown(); p.seek(0); play(.05); heard.clear(); top = 0; click("Play"); play(r->r.seconds() + .3); check(! p.playing(), "it plays to the end and stops"); size_t at = 0; float d = 1e9f; for (size_t o = 0; o < 600; ++o) { float e = 0; for (size_t i = r->r.hit; i < r->r.hit + 2000; ++i) e = juce::jmax(e, std::abs(heard[i + o] - r->r.out.l[i])); if (e < d) { d = e; at = o; } } check(d < 1e-6f, "what you hear is the render, sample for sample (starts after " + juce::String((int) at) + " samples)");
p.useTest(3); preset("Swell Only (no dry)"); p.waitForRender(10000); auto steps = [&] { const auto q = p.shown(); float m = 0; const auto& o = q->r.out.l; for (size_t i = 1; i < o.size(); ++i) m = juce::jmax(m, std::abs(o[i] - o[i - 1])); return m; }; const float natural = steps(); p.seek((double) p.shown()->r.hit / 48000 - .35); play(.05); top = 0; jump = 0; p.play(true); play(.05); for (float w : { -3.f, 2.f, -8.f }) { set("wet", w); p.waitForRender(10000); play(.04); } p.play(false); play(.05); check(top > .1f && jump < natural * 1.7f + .02f, "no click when new renders take over in the loud part (largest step " + juce::String(jump, 3) + ", in the sound itself " + juce::String(natural, 3) + ")"); set("wet", 0); play(.1); top = 0; play(.1); check(top == 0, "silent after Stop"); set("gout", 0);
            heard.clear(); play(.2, tone); bool same = true; for (size_t i = 0; i < heard.size(); ++i) same = same && heard[i] == tone((double) i / 48000); check(same, "your track passes through untouched when nothing plays");
        }
        if (s == 52) { click("Capture"); play(.5); check(p.captureState() == FlipProcessor::Waiting, "capture waits for sound"); play(.8, tone); play(1); check(p.captureState() == FlipProcessor::Idle, "and stops by itself after a silence"); }
        if (s == 56)
        {
            p.waitForRender(10000); const auto r = p.shown(); check(r->name == "Captured" && r->srcSeconds > .7 && r->srcSeconds < 1.1, "captured " + juce::String(r->srcSeconds, 2) + " s"); float e = 0; for (size_t i = 0; i < 20000; ++i) { float m = 1e9f; for (int o = 0; o < 8; ++o) m = juce::jmin(m, std::abs(r->src.l[i] - tone((double) (i + (size_t) o) / 48000))); e = juce::jmax(e, m); } check(e < .02f, "the capture is the sound that played");
            const auto f = p.writeWav(), g = p.writeWav(); check(f.existsAsFile() && f == g, "wav to drag out: " + f.getFileName() + ", the same sound makes no second file"); set("wet", -6); const auto h = p.writeWav(); check(h.existsAsFile() && h != f, "a changed sound gets a new file, the first one stays: " + h.getFileName());
            std::unique_ptr<juce::AudioFormatReader> rd(FlipProcessor::formats().createReaderFor(h)); check(rd && rd->sampleRate == 48000 && rd->numChannels == 2 && rd->lengthInSamples == (juce::int64) p.shown()->r.out.size(), "the wav is stereo, 48 kHz, full length");
            p.setEnv({ { 0, -700 }, { .5, 300 }, { 1, 0 } }); p.waitForRender(10000); juce::MemoryBlock m; p.getStateInformation(m); FlipProcessor two; two.prepareToPlay(48000, 512); two.setStateInformation(m.getData(), (int) m.getSize()); two.waitForRender(15000); const auto a = p.shown(), b = two.shown(); float df = 0; if (a->r.out.size() == b->r.out.size()) for (size_t i = 0; i < a->r.out.size(); ++i) df = juce::jmax(df, std::abs(a->r.out.l[i] - b->r.out.l[i])); else df = 9; check(df < 1e-3f, "a saved project comes back with your sound, pitch line and the same result (difference " + juce::String(df, 6) + ", " + juce::String((int) m.getSize() / 1024) + " KB)"); two.setStateInformation("rubbish", 7); 
            const auto l = p.loadFile(f); check(l.isEmpty() && p.testIndex() == -1, "a wav loads"); const auto bad = out.getChildFile("bad.wav"); bad.replaceWithText("not a sound"); check(p.loadFile(bad).isNotEmpty(), "a broken file gives a message"); bad.deleteFile(); preset("Room Kick Rush"); p.waitForRender(10000); check(p.testIndex() == -1 && p.shown()->name.startsWith("Captured"), "changing preset keeps your own sound"); p.useTest(0);
        }
        if (s == 58) { p.setEnv({ { 0, 1200 }, { 1, 0 } }); check(p.presets.modified(), "a changed preset is marked"); check(p.presets.save("Test one") && ! p.presets.modified(), "own preset saved"); preset("Classic Snare Swell"); check(p.env()[0].cents == 0, "factory preset has a flat line"); preset("Test one"); check(p.env()[0].cents == 1200, "own preset brings the pitch line back"); const auto t = p.presets.text("x"); check(p.presets.importText(t), "export and import"); check(! p.presets.importText("{\"params\":{\"tail\":\"abc\"}}") && ! p.presets.importText("nonsense"), "bad preset text is refused"); for (auto& f : p.presets.dir().findChildFiles(juce::File::findFiles, false, "*.json")) f.deleteFile(); p.presets.rescan(); }
        if (s == 60) { for (int i = 0; i < 15; ++i) { p.presets.load(i); play(.02); const bool ok = p.waitForRender(20000); const auto r = p.shown(); check(ok && p.presets.index() == i && ! p.presets.modified() && r->r.peak > .35 && r->r.peak < .9, "preset " + p.presets.current() + ", peak " + juce::String(20 * std::log10(r->r.peak), 1) + " dB, " + juce::String(r->r.seconds(), 2) + " s"); } }
        if (s == 62) { for (auto* n : { "Back", "Stop", "Wave", "EQ", "Pitch", "Flat", "Wave", "Solo HP", "Solo HP", "Echo sync", "Echo sync", "Peak 1 on", "Peak 1 on", "Source", "Result" }) click(n); stopTimer(); ed.reset(); std::cout << (fails ? "FAILED" : "all passed") << std::endl; juce::MessageManager::getInstance()->stopDispatchLoop(); }
    }
};
int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI g; const juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "shots"); out.createDirectory();
    { Run r(out, argc > 2 ? (float) std::atof(argv[2]) : 1.f); juce::MessageManager::getInstance()->runDispatchLoop(); } return fails != 0;
}
