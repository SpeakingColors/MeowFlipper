#include "Processor.h"
#include "Controls.h"
#include "Editor.h"
using juce::String;

juce::AudioProcessorValueTreeState::ParameterLayout FlipProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (auto& d : ctl::all())
    {
        const juce::ParameterID id { d.id, 1 }; if (d.kind == ctl::Pick) { l.add(std::make_unique<juce::AudioParameterChoice>(id, d.name, ctl::list(d.id), (int) d.def)); continue; }
        const auto* q = &d; juce::NormalisableRange<float> r(d.min, d.max, [q](float, float, float n) { return ctl::fromNorm(*q, n); }, [q](float, float, float v) { return juce::jlimit(0.f, 1.f, ctl::toNorm(*q, v)); }, [](float a, float b, float v) { return juce::jlimit(a, b, v); });
        l.add(std::make_unique<juce::AudioParameterFloat>(id, d.name, r, d.def, juce::AudioParameterFloatAttributes().withStringFromValueFunction([q](float v, int) { return q->show(v); })));
    }
    return l;
}
const juce::StringArray& FlipProcessor::keys() { static const juce::StringArray k = [] { juce::StringArray s; for (auto& d : ctl::all()) s.add(d.id); return s; }(); return k; }
const juce::StringArray& FlipProcessor::testNames() { static const juce::StringArray n { "Snare", "Clap", "Vocal Ahh", "Synth stab", "Kick", "Hat" }; return n; }
static juce::var makeExtra(int test, const std::vector<mf::Point>& e)
{
    auto* o = new juce::DynamicObject(); juce::Array<juce::var> a; for (auto& q : e) { a.add(std::round(q.u * 10000) / 10000); a.add(std::round(q.cents)); } o->setProperty("test", test); o->setProperty("line", a); return o;
}
static std::vector<kit::Presets::P> factory()
{
    auto p = [](const char* n, int test, std::map<String, float> v, std::vector<mf::Point> e = { { 0, 0 }, { 1, 0 } }) { kit::Presets::P x; x.name = n; for (auto& d : ctl::all()) x.v[d.id] = d.def; for (auto& [k, f] : v) x.v[k] = f; x.extra = makeExtra(test, e); return x; }; enum { Snare, Clap, Ahh, Stab, Kick, Hat };
    return { p("Classic Snare Swell", Snare, { { "tail", 2.2f }, { "damp", 45 }, { "lcut", 150 } }), p("Short Tight Rush", Clap, { { "tail", .7f }, { "size", 60 }, { "damp", 30 }, { "lcut", 200 }, { "gap", 10 }, { "swell", -30 } }),
             p("Big Vocal Rush", Ahh, { { "tail", 4.5f }, { "size", 140 }, { "damp", 55 }, { "diff", 85 }, { "lcut", 250 }, { "wet", -5 }, { "gout", -6 }, { "gap", 20 }, { "p2f", 8000 }, { "p2g", 2 } }), p("Hardstyle Reverse Rush", Kick, { { "tail", 1.4f }, { "size", 90 }, { "damp", 20 }, { "lcut", 300 }, { "swell", 35 }, { "drive", 30 }, { "trans", 25 }, { "wet", 2 }, { "gout", 5 } }),
             p("Dirty Fuzz Rise", Stab, { { "tail", 3.2f }, { "damp", 35 }, { "lcut", 180 }, { "swell", 20 }, { "fuzz", 55 }, { "drive", 20 }, { "p2f", 8000 }, { "p2g", -2 }, { "gout", 6 }, { "gap", 40 } }), p("Echo Chase", Hat, { { "tail", 1.8f }, { "damp", 50 }, { "dmix", 45 }, { "dfb", 55 }, { "dsync", 1 }, { "dnote", 7 } }),
             p("Echo First Wash", Clap, { { "order", 2 }, { "dmix", 50 }, { "dfb", 45 }, { "dsync", 1 }, { "dnote", 5 }, { "tail", 2.4f }, { "lcut", 180 } }), p("Shimmer Vocal Rise", Ahh, { { "rtype", 4 }, { "tail", 4 }, { "size", 130 }, { "damp", 35 }, { "diff", 80 }, { "lcut", 300 }, { "wet", -4 }, { "gout", -6 }, { "gap", 15 } }),
             p("Plate Snare Suck", Snare, { { "rtype", 1 }, { "tail", 1.6f }, { "damp", 25 }, { "diff", 90 }, { "lcut", 180 } }), p("Lexicat Clap Bloom", Clap, { { "rtype", 3 }, { "tail", 3 }, { "size", 120 }, { "damp", 45 }, { "lcut", 200 } }), p("Tape Echo Swell", Stab, { { "etype", 1 }, { "dmix", 40 }, { "dfb", 55 }, { "dsync", 1 }, { "dnote", 7 }, { "order", 2 }, { "tail", 2.4f } }),
             p("Room Kick Rush", Kick, { { "rtype", 2 }, { "tail", .9f }, { "damp", 30 }, { "lcut", 350 }, { "swell", 20 } }), p("Bar Sync Swell", Snare, { { "tsync", 1 }, { "tnote", 4 }, { "damp", 40 }, { "lcut", 150 } }), p("Pitch Dive Rise", Ahh, { { "tail", 3 }, { "wet", -2 }, { "gout", -6 }, { "size", 130 }, { "lcut", 250 } }, { { 0, -1200 }, { .85, 0 }, { 1, 0 } }), p("Swell Only (no dry)", Snare, { { "tail", 2.6f }, { "dry", -60 }, { "damp", 40 }, { "lcut", 140 } }) };
}
FlipProcessor::FlipProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)), juce::Thread("Meow Flipper render"), apvts(*this, nullptr, "MeowFlipper", layout()), presets(apvts, "Meow Flipper", keys(), factory())
{
    for (auto& d : ctl::all()) raw.push_back(apvts.getRawParameterValue(d.id)); presets.getExtra = [this] { return extra(); }; presets.setExtra = [this](const juce::var& v) { setExtra(v); };
    useTest(0); presets.load(0); rec.l.resize(1); startThread(juce::Thread::Priority::normal);
}
FlipProcessor::~FlipProcessor() { stopThread(20000); }
mf::Params FlipProcessor::params() const
{
    mf::Params p; const auto& d = ctl::all(); std::map<String, float> v; for (size_t i = 0; i < d.size(); ++i) v[d[i].id] = raw[i]->load(); auto n = [&](const char* k) { return juce::roundToInt(v[k]); }; auto b = [&](const char* k) { return v[k] > .5f; };
    p.size = v["size"]; p.pitch = v["pitch"]; p.tail = v["tail"]; p.damp = v["damp"]; p.diff = v["diff"]; p.lcut = v["lcut"]; p.swell = v["swell"]; p.dtime = v["dtime"]; p.dfb = v["dfb"]; p.dmix = v["dmix"]; p.drive = v["drive"]; p.trans = v["trans"]; p.fuzz = v["fuzz"]; p.hpf = v["hpf"]; p.p1f = v["p1f"]; p.p1q = v["p1q"]; p.p1g = v["p1g"]; p.p2f = v["p2f"]; p.p2q = v["p2q"]; p.p2g = v["p2g"]; p.lpf = v["lpf"]; p.gin = v["gin"]; p.gap = v["gap"]; p.wet = v["wet"]; p.dry = v["dry"]; p.gout = v["gout"];
    p.tsync = b("tsync"); p.dsync = b("dsync"); p.hpon = b("hpon"); p.p1on = b("p1on"); p.p2on = b("p2on"); p.lpon = b("lpon"); p.tnote = n("tnote"); p.ptg = n("ptg"); p.rtype = n("rtype"); p.etype = n("etype"); p.order = n("order"); p.dnote = n("dnote"); p.p1t = n("p1t"); p.p2t = n("p2t"); p.eqtg = n("eqtg"); p.hps = n("hps"); p.lps = n("lps");
    p.bpm = p.tsync || (p.dsync && p.dmix > 0) ? bpm.load() : 120; p.env = env(); return p;
}
juce::var FlipProcessor::extra() const { return makeExtra(juce::jmax(0, test.load()), env()); }
void FlipProcessor::setExtra(const juce::var& v)
{
    std::vector<mf::Point> e; if (auto* a = v["line"].getArray()) for (int i = 0; i + 1 < a->size() && i < 128; i += 2) e.push_back({ (double) (*a)[i], (double) (*a)[i + 1] }); setEnv(validEnv(e) ? e : std::vector<mf::Point> { { 0, 0 }, { 1, 0 } });
    if (test.load() >= 0 && v.hasProperty("test")) useTest(juce::jlimit(0, testNames().size() - 1, (int) v["test"]));      // your own sound stays when you change preset
}
bool FlipProcessor::validEnv(const std::vector<mf::Point>& e) { if (e.size() < 2 || e.size() > 64 || e.front().u != 0 || e.back().u != 1) return false; for (size_t i = 0; i < e.size(); ++i) if (! std::isfinite(e[i].u) || ! std::isfinite(e[i].cents) || std::abs(e[i].cents) > 3600 || (i && e[i].u < e[i - 1].u)) return false; return true; }
void FlipProcessor::setEnv(std::vector<mf::Point> e) { if (! validEnv(e)) return; const juce::ScopedLock l(dataLock); line = std::move(e); }

// ---------- the sound
void FlipProcessor::setSource(mf::Stereo s, double fs, String n)
{
    float m = 0; for (auto* c : { &s.l, &s.r }) for (auto& v : *c) { if (! std::isfinite(v)) v = 0; m = juce::jmax(m, std::abs(v)); } if (m > 1) for (auto* c : { &s.l, &s.r }) for (auto& v : *c) v /= m;
    const juce::ScopedLock l(dataLock); src = std::move(s); srcRate = fs; srcName = n.substring(0, 24); ++version;
}
void FlipProcessor::useTest(int i) { i = juce::jlimit(0, testNames().size() - 1, i); setSource(mf::testSound(i, 48000), 48000, testNames()[i]); test = i; }
juce::AudioFormatManager& FlipProcessor::formats() { static juce::AudioFormatManager m; static const bool once = [] { m.registerBasicFormats(); return true; }(); juce::ignoreUnused(once); return m; }
String FlipProcessor::loadFile(const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> r(formats().createReaderFor(f)); if (! r || r->lengthInSamples < 1 || r->sampleRate < 1000) return "Could not read that file. Try a wav, aiff, flac, ogg or mp3 file.";
    const int n = (int) juce::jmin((juce::int64) (r->sampleRate * 10), r->lengthInSamples); juce::AudioBuffer<float> b((int) juce::jmax(2u, r->numChannels), n); b.clear(); if (! r->read(&b, 0, n, 0, true, true)) return "Could not read that file.";
    if (r->numChannels == 1) b.copyFrom(1, 0, b, 0, 0, n); mf::Stereo s; s.l.assign(b.getReadPointer(0), b.getReadPointer(0) + n); s.r.assign(b.getReadPointer(1), b.getReadPointer(1) + n); if (b.getMagnitude(0, n) < 1e-5f) return "That file is silent.";
    play(false); setSource(std::move(s), r->sampleRate, f.getFileNameWithoutExtension()); test = -1; return {};
}
void FlipProcessor::toggleCapture()
{
    if (cap.load() != Idle) { cap = Idle; capDone = true; return; }
    const int n = (int) (rate.load() * 10); rec.l.assign((size_t) n, 0.f); rec.r.assign((size_t) n, 0.f); capLen = 0; capDone = false; play(false); cap = Waiting;
}
void FlipProcessor::finishCapture()
{
    if (! capDone.exchange(false)) return; int n = capLen.load(); const int least = (int) (rate.load() * .01); while (n > least && std::abs(rec.l[(size_t) n - 1]) < 1e-3f && std::abs(rec.r[(size_t) n - 1]) < 1e-3f) --n; if (n < least) return;
    mf::Stereo s; s.l.assign(rec.l.begin(), rec.l.begin() + n); s.r.assign(rec.r.begin(), rec.r.begin() + n); const int fo = juce::jmin(n / 2, (int) (rate.load() * .005)); for (int i = 0; i < fo; ++i) { const float g = (float) i / (float) fo; s.l[(size_t) (n - 1 - i)] *= g; s.r[(size_t) (n - 1 - i)] *= g; }
    setSource(std::move(s), rate.load(), "Captured"); test = -1;
}

// ---------- rendering, off the audio thread
static bool same(const mf::Params& a, const mf::Params& b)
{
    auto t = [](const mf::Params& p) { std::vector<double> v { p.size, p.pitch, p.tail, p.damp, p.diff, p.lcut, p.swell, p.dtime, p.dfb, p.dmix, p.drive, p.trans, p.fuzz, p.hpf, p.p1f, p.p1q, p.p1g, p.p2f, p.p2q, p.p2g, p.lpf, p.gin, p.gap, p.wet, p.dry, p.gout, p.bpm, (double) p.tsync, (double) p.dsync, (double) p.hpon, (double) p.p1on, (double) p.p2on, (double) p.lpon, (double) p.tnote, (double) p.ptg, (double) p.rtype, (double) p.etype, (double) p.order, (double) p.dnote, (double) p.p1t, (double) p.p2t, (double) p.eqtg, (double) p.hps, (double) p.lps }; for (auto& e : p.env) { v.push_back(e.u); v.push_back(e.cents); } return v; }; return t(a) == t(b);
}
void FlipProcessor::run()
{
    mf::Params last; int lastV = -1, lastSolo = -2; double lastRate = 0; std::shared_ptr<Shown> s;
    while (! threadShouldExit())
    {
        { std::shared_ptr<const Shown> bin; const juce::SpinLock::ScopedLockType l(slot); bin.swap(old); }
        const auto p = params(); const double fs = rate.load(); const int v = version.load(), so = solo.load(); const bool all = v != lastV || fs != lastRate || ! same(p, last); if (! all && so == lastSolo) { done = v; wait(25); continue; }
        auto n = std::make_shared<Shown>();
        if (all)
        {
            mf::Stereo x; double sr; { const juce::ScopedLock l(dataLock); x = src; sr = srcRate; n->name = srcName; } n->srcSeconds = (double) x.size() / sr; x.l = mf::resampled(x.l, sr, fs); x.r = mf::resampled(x.r, sr, fs);
            n->p = p; n->r = mf::render(x, p, fs); const float gi = (float) mf::db(p.gin); for (auto* c : { &x.l, &x.r }) for (auto& q : *c) q *= gi; n->src = std::move(x);
            n->mono.resize(n->r.out.size()); for (size_t i = 0; i < n->mono.size(); ++i) n->mono[i] = juce::jmax(std::abs(n->r.out.l[i]), std::abs(n->r.out.r[i])); n->srcMono.assign(n->mono.size(), 0.f); for (size_t i = 0; i < n->src.size() && n->r.hit + i < n->srcMono.size(); ++i) n->srcMono[n->r.hit + i] = juce::jmax(std::abs(n->src.l[i]), std::abs(n->src.r[i]));
        }
        else *n = *s;
        n->soloBand = so; n->solo = so >= 0 ? mf::soloed(n->r.out, n->p, so, fs) : mf::Stereo {}; last = p; lastV = v; lastRate = fs; lastSolo = so; s = n;
        { const juce::ScopedLock l(shownLock); current = n; } { std::shared_ptr<const Shown> bin; const juce::SpinLock::ScopedLockType l(slot); bin.swap(waiting); waiting = n; fresh = true; }
    }
}
bool FlipProcessor::waitForRender(int ms) { wait(60); const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms; while (juce::Time::getMillisecondCounter() < end) { const auto s = shown(); if (s && done.load() == version.load() && same(s->p, params()) && s->soloBand == solo.load() && s->r.fs == rate.load()) return true; juce::Thread::sleep(10); } return false; }

// ---------- audio
void FlipProcessor::play(bool b) { wantPlay = b; }
void FlipProcessor::prepareToPlay(double sr, int) { rate = sr > 0 ? sr : 44100; gain = 0; if (cap.load() != Idle) cap = Idle; }
void FlipProcessor::processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd; const int n = b.getNumSamples(), ch = b.getNumChannels(); if (n == 0 || ch == 0) return; if (auto* h = getPlayHead()) if (auto q = h->getPosition()) if (auto t = q->getBpm()) if (*t > 10 && *t < 1000 && std::abs(*t - bpm.load()) > .001) bpm = *t;
    for (int c = getTotalNumInputChannels(); c < ch; ++c) b.clear(c, 0, n); float* L = b.getWritePointer(0); float* R = b.getWritePointer(ch > 1 ? 1 : 0); for (int c = 0; c < ch; ++c) { auto* x = b.getWritePointer(c); for (int i = 0; i < n; ++i) if (! std::isfinite(x[i])) x[i] = 0; }
    float pi = 0, po = 0; const float sr = (float) rate.load();
    if (int c = cap.load(); c != Idle)
    {
        int k = capLen.load(); const int max = (int) rec.l.size(); for (int i = 0; i < n && c != Idle; ++i) { const float a = juce::jmax(std::abs(L[i]), std::abs(R[i])); if (c == Waiting) { if (a < .003f) continue; c = Recording; quiet = 0; } if (k < max) { rec.l[(size_t) k] = L[i]; rec.r[(size_t) k] = R[i]; ++k; } quiet = a < .001f ? quiet + 1 : 0; if (k >= max || quiet > sr * .6f) c = Idle; }
        capLen = k; int was = Waiting; if (c == Recording) cap.compare_exchange_strong(was, Recording); else if (c == Idle) { cap = Idle; capDone = true; }
    }
    for (int i = 0; i < n; ++i) pi = juce::jmax(pi, std::abs(L[i]), std::abs(R[i]));
    const float step = 1 / (.004f * sr);
    for (int i = 0; i < n; ++i)
    {
        const bool change = fresh || seekTo.load(std::memory_order_relaxed) >= 0 || playSource != source.load(std::memory_order_relaxed), go = wantPlay.load(std::memory_order_relaxed);
        if (gain <= 0 && change)      // silent right now: swap in the new render, jump, switch
        {
            const juce::SpinLock::ScopedTryLockType l(slot); if (l.isLocked()) { if (fresh && ! old) { old.swap(live); live.swap(waiting); fresh = false; } const double to = seekTo.exchange(-1); if (to >= 0) at = std::round(to * sr); playSource = source.load(); }
        }
        const auto* s = live.get(); const size_t len = s ? s->r.out.size() : 0; if (at >= (double) len && go) { at = playSource && s ? (double) s->r.hit : 0; if (gain > 0 || len == 0) { gain = 0; } wantPlay = false; }
        const float target = go && ! change ? 1.f : 0.f; gain += juce::jlimit(-step, step, target - gain); if (gain <= 0 || ! s) continue;
        const size_t k = (size_t) at; float l = 0, r = 0; if (playSource) { if (k >= s->r.hit && k - s->r.hit < s->src.size()) { l = s->src.l[k - s->r.hit]; r = s->src.r[k - s->r.hit]; } } else if (k < len) { const auto& o = s->solo.size() == len ? s->solo : s->r.out; l = o.l[k]; r = o.r[k]; }
        if (k >= s->r.hit && k - s->r.hit < s->src.size()) pi = juce::jmax(pi, std::abs(s->src.l[k - s->r.hit])); L[i] += l * gain; if (ch > 1) R[i] += r * gain; at += 1;
    }
    for (int i = 0; i < n; ++i) po = juce::jmax(po, std::abs(L[i]), std::abs(R[i])); pos = at / (double) sr;
    if (pi > peakIn.load()) peakIn = pi; if (po > peakOut.load()) peakOut = po;
}

// ---------- the finished wav
juce::File FlipProcessor::renders() { return kit::Presets::root("Meow Flipper").getChildFile("renders"); }
juce::File FlipProcessor::writeWav()
{
    waitForRender(8000); const auto s = shown(); if (! s || s->r.out.size() == 0) return {}; const int n = (int) s->r.out.size(); juce::AudioBuffer<float> b(2, n); b.copyFrom(0, 0, s->r.out.l.data(), n); b.copyFrom(1, 0, s->r.out.r.data(), n);
    juce::MemoryBlock m; { auto o = std::make_unique<juce::MemoryOutputStream>(m, false); juce::WavAudioFormat w; std::unique_ptr<juce::AudioFormatWriter> wr(w.createWriterFor(o.get(), s->r.fs, 2, 24, {}, 0)); if (! wr) return {}; o.release(); if (! wr->writeFromAudioSampleBuffer(b, 0, n)) return {}; }
    const auto dir = renders(); if (! dir.createDirectory()) return {}; auto name = s->name.retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_ ").trim().replaceCharacter(' ', '_'); if (name.isEmpty()) name = "sound"; name += "_reverse_reverb";
    for (int i = 1; i < 10000; ++i) { const auto f = dir.getChildFile(name + (i > 1 ? "_" + String(i) : String()) + ".wav"); if (f.existsAsFile()) { juce::MemoryBlock e; if (f.getSize() == (juce::int64) m.getSize() && f.loadFileAsData(e) && e == m) return f; continue; } return f.replaceWithData(m.getData(), m.getSize()) ? f : juce::File(); }      // never replaces one a project may use
    return {};
}

// ---------- the project
void FlipProcessor::getStateInformation(juce::MemoryBlock& m)
{
    auto t = apvts.copyState(); t.setProperty("extra", juce::JSON::toString(extra(), true), nullptr); t.setProperty("test", test.load(), nullptr);
    if (test.load() < 0)
    {
        mf::Stereo x; double sr; { const juce::ScopedLock l(dataLock); x = src; sr = srcRate; t.setProperty("srcName", srcName, nullptr); } juce::MemoryBlock d; const int n = (int) x.size(); juce::AudioBuffer<float> b(2, n); b.copyFrom(0, 0, x.l.data(), n); b.copyFrom(1, 0, x.r.data(), n);
        { auto o = std::make_unique<juce::MemoryOutputStream>(d, false); juce::FlacAudioFormat f; std::unique_ptr<juce::AudioFormatWriter> w(f.createWriterFor(o.get(), sr, 2, 24, {}, 5)); if (w) { o.release(); w->writeFromAudioSampleBuffer(b, 0, n); } } t.setProperty("sound", d.toBase64Encoding(), nullptr);
    }
    if (auto x = t.createXml()) copyXmlToBinary(*x, m);
}
void FlipProcessor::setStateInformation(const void* data, int size)
{
    auto x = getXmlFromBinary(data, size); if (! x || ! x->hasTagName(apvts.state.getType())) return; auto t = juce::ValueTree::fromXml(*x); const auto e = juce::JSON::parse(t.getProperty("extra").toString()); const int tst = t.getProperty("test", 0); const auto snd = t.getProperty("sound").toString(), nm = t.getProperty("srcName").toString(); for (auto* k : { "extra", "test", "sound", "srcName" }) t.removeProperty(k, nullptr);
    apvts.replaceState(t); test = juce::jlimit(-1, testNames().size() - 1, tst); if (test.load() >= 0) useTest(test.load()); const int keep = test.load(); test = -1; setExtra(e); test = keep; juce::MemoryBlock d; if (keep >= 0) return; bool ok = false;
    if (d.fromBase64Encoding(snd) && d.getSize() > 0) { juce::FlacAudioFormat f; std::unique_ptr<juce::AudioFormatReader> r(f.createReaderFor(new juce::MemoryInputStream(d, true), true)); if (r && r->lengthInSamples > 0 && r->lengthInSamples < 4000000) { const int n = (int) r->lengthInSamples; juce::AudioBuffer<float> b(2, n); r->read(&b, 0, n, 0, true, true); mf::Stereo s; s.l.assign(b.getReadPointer(0), b.getReadPointer(0) + n); s.r.assign(b.getReadPointer(1), b.getReadPointer(1) + n); setSource(std::move(s), r->sampleRate, nm); ok = true; } } if (! ok) useTest(0);
}
juce::AudioProcessorEditor* FlipProcessor::createEditor() { return new FlipEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FlipProcessor(); }
