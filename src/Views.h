#pragma once
#include "Controls.h"
#include "Processor.h"
#include "kit/Shell.h"
using juce::Colour; using juce::Graphics; using juce::String; using RF = juce::Rectangle<float>; using Just = juce::Justification;

/** What all the displays share. */
struct Feed
{
    explicit Feed(FlipProcessor& pr) : p(pr) {} FlipProcessor& p; std::shared_ptr<const Shown> s; mf::Params par; double pos = 0; std::vector<float> live;
    float in = -90, out = -90, inPk = -90, outPk = -90; bool clipIn = false, clipOut = false;
    bool ok() const { return s && s->r.out.size() > 0; }
    static Colour swell(const kit::Look& L) { return L.rem.interpolatedWith(L.ttl, .0f), L.ttl.interpolatedWith(L.acc, .35f); }
};
/** Time lines shared by the wave and pitch views: seconds, or beats and bars counted from the hit. */
struct TimeAxis
{
    static void draw(Graphics& g, const kit::Look& L, const Feed& f, RF r, float x0, bool labels)
    {
        const double tot = f.s->r.seconds(), hit = (double) f.s->r.hit / f.s->r.fs; const auto X = [&](double t) { return r.getX() + (float) (t / tot) * r.getWidth(); }; g.setFont(kit::fMono(10)); auto put = [&](const String& t, float x) { g.setColour(L.tx.withAlpha(.7f)); g.drawText(t, juce::Rectangle<float>(juce::jlimit(r.getX(), r.getRight() - 40, x - 20), r.getBottom() + 2, 40, 13), x < r.getX() + 20 ? Just::centredLeft : x > r.getRight() - 20 ? Just::centredRight : Just::centred, false); };
        if (f.s->p.tsync)
        {
            const double bt = 60 / f.s->p.bpm, nb = tot / bt; const bool bars = nb >= 8; const int ev = bars ? 4 * juce::jmax(1, (int) std::ceil(nb / 4 / 14)) : juce::jmax(1, (int) std::ceil(nb / 14));
            for (int k = (int) std::ceil(-hit / bt - 1e-6); k <= (int) std::floor((tot - hit) / bt + 1e-6); ++k) { const float x = X(hit + k * bt); g.setColour(k % 4 == 0 ? L.ln.brighter(.25f) : L.ln.withAlpha(.5f)); g.fillRect(std::round(x), r.getY(), 1.f, r.getHeight()); if (labels && k != 0 && k % ev == 0 && x > r.getX() + 12) put((k > 0 ? "+" : "") + String(bars ? k / 4 : k), x); }
            if (labels) { g.setColour(L.tx.withAlpha(.7f)); g.drawText(bars ? "bars" : "beats", RF(x0, r.getBottom() + 2, 40, 13), Just::centredLeft, false); }
        }
        else { double step = 5; for (double v : { .25, .5, 1., 2., 5. }) if (tot / v <= 14) { step = v; break; } for (double t = 0; t <= tot + 1e-6; t += step) { const float x = X(t); g.setColour(L.ln.withAlpha(.5f)); g.fillRect(std::round(x), r.getY(), 1.f, r.getHeight()); if (labels) put(String(t, std::abs(t - std::round(t)) < 1e-6 ? 0 : 2) + "s", x); } }
    }
};
struct Peaks      // one value per pixel column
{
    std::vector<float> pk, rm; std::shared_ptr<const Shown> of; int w = 0;
    void make(const std::shared_ptr<const Shown>& s, const std::vector<float>& m, int width) { if (of == s && w == width) return; of = s; w = width; pk.assign((size_t) w, 0); rm = pk; const double spp = (double) m.size() / w; for (int x = 0; x < w; ++x) { const size_t a = (size_t) (x * spp), b = juce::jmin(m.size(), (size_t) ((x + 1) * spp) + 1); double q = 0; for (size_t i = a; i < b; ++i) { pk[(size_t) x] = juce::jmax(pk[(size_t) x], m[i]); q += (double) m[i] * m[i]; } rm[(size_t) x] = (float) std::sqrt(q / (double) juce::jmax<size_t>(1, b - a)); } }
};
class WaveView : public kit::Tipped
{
public:
    WaveView(kit::Ui& u, Feed& fd, bool isResult) : ui(u), f(fd), result(isResult) { setMouseCursor(isResult ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::IBeamCursor); }
    bool dropping = false; std::function<void()> onDragOut, onMenu;
    RF plot() const { return getLocalBounds().toFloat().withTrimmedLeft(46).withTrimmedRight(8).withTrimmedTop(12).withTrimmedBottom(result ? 18.f : 6.f); }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); kit::screenBox(g, getLocalBounds().toFloat(), L); const auto r = plot(); const float mid = r.getCentreY(), hh = r.getHeight() / 2 - 1; g.setFont(kit::fMono(10));
        for (int d : { 0, -6, -12 }) { const float a = juce::Decibels::decibelsToGain((float) d) * hh; for (float s : { -1.f, 1.f }) { g.setColour(L.ln.withAlpha(.6f)); g.fillRect(r.getX(), std::round(mid - s * a), r.getWidth(), 1.f); g.setColour(L.tx.withAlpha(.7f)); g.drawText(String(d), RF(0, mid - s * a - 7, 40, 14), Just::centredRight, false); } }
        g.setColour(L.tx.withAlpha(.7f)); g.drawText("dB", RF(5, mid - 7, 20, 14), Just::centredLeft, false); g.setColour(L.ln.brighter(.2f)); g.fillRect(r.getX(), std::round(mid), r.getWidth(), 1.f); if (! f.ok()) return;
        TimeAxis::draw(g, L, f, r, 5, result); const double tot = f.s->r.seconds(); const float hx = r.getX() + (float) ((double) f.s->r.hit / f.s->r.fs / tot) * r.getWidth(); g.setColour(L.acc.withAlpha(.10f)); g.fillRect(r.withRight(hx));
        const Colour c = result ? Feed::swell(L) : L.out; pk.make(f.s, result ? f.s->mono : f.s->srcMono, (int) r.getWidth());
        for (int k = 0; k < 2; ++k) { const auto& v = k ? pk.rm : pk.pk; juce::ColourGradient gr(c.withAlpha(k ? .62f : .3f), hx, 0, c.withAlpha(k ? .32f : .16f), r.getX(), 0, false); g.setGradientFill(gr); for (int x = 0; x < pk.w; ++x) { const float h = juce::jmin(1.f, v[(size_t) x]) * hh; if (h > .4f) g.fillRect(r.getX() + (float) x, mid - h, 1.f, h * 2); } }
        for (float s : { -1.f, 1.f }) { juce::Path p; bool on = false; for (int x = 0; x < pk.w; ++x) { const float h = juce::jmin(1.f, pk.pk[(size_t) x]) * hh; if (h <= .4f) { on = false; continue; } const float px = r.getX() + (float) x, y = mid + s * h; if (on) p.lineTo(px, y); else p.startNewSubPath(px, y); on = true; } g.setColour(c.withAlpha(.95f)); g.strokePath(p, juce::PathStrokeType(1)); }
        const float dash[2] { 5, 4 }; for (int k = 1; k <= 10; ++k) { g.setColour(L.val.withAlpha(.022f)); g.fillRect(hx - (float) k, r.getY(), 2.f * (float) k, r.getHeight()); } g.setColour(L.val); g.drawDashedLine({ hx, r.getY(), hx, r.getBottom() }, dash, 2, 1.f); const String t = result ? "hit" : "your sound lands here"; const float tw = juce::GlyphArrangement::getStringWidth(kit::fMono(10), t); const bool left = hx + 6 + tw > r.getRight(); g.setFont(kit::fMono(10)); g.drawText(t, RF(left ? hx - 6 - tw - 4 : hx + 6, r.getY(), tw + 4, 14), left ? Just::centredRight : Just::centredLeft, false);
        const float x = r.getX() + (float) (juce::jlimit(0., tot, f.pos) / tot) * r.getWidth(); g.setColour(L.out); g.fillRect(x - 1, r.getY(), 2.f, r.getHeight()); juce::Path m; m.addTriangle(x - 5, r.getY() - 8, x + 5, r.getY() - 8, x, r.getY()); g.fillPath(m);
        if (dropping) { g.setColour(juce::Colours::black.withAlpha(.65f)); g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1), 4); g.setColour(L.out); g.setFont(kit::fBold(28, .2f)); g.drawText("DROP A SOUND HERE", getLocalBounds(), Just::centred, false); }
    }
    void mouseDown(const juce::MouseEvent& e) override { out = false; if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; } if (! result) go(e); }
    void mouseDrag(const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) return; if (! result) go(e); else if (! out && e.getDistanceFromDragStart() > 8) { out = true; if (onDragOut) onDragOut(); } }
    void mouseUp(const juce::MouseEvent& e) override { if (result && ! out && ! e.mods.isPopupMenu() && e.getDistanceFromDragStart() < 5) go(e); }
private:
    void go(const juce::MouseEvent& e) { if (f.ok()) { const auto r = plot(); f.p.seek(juce::jlimit(0., 1., (double) (e.position.x - r.getX()) / r.getWidth()) * f.s->r.seconds()); } }
    kit::Ui& ui; Feed& f; bool result, out = false; Peaks pk;
};
inline String bandId(int b, const char* what) { const String w(what); return b == 0 ? (w == "f" ? "hpf" : w == "on" ? "hpon" : "hps") : b == 3 ? (w == "f" ? "lpf" : w == "on" ? "lpon" : "lps") : "p" + String(b) + w; }
inline void setPar(FlipProcessor& p, const String& id, float v) { auto* q = p.apvts.getParameter(id); q->setValueNotifyingHost(q->convertTo0to1(v)); }
inline double eqDb(const std::vector<mf::Bq>& s, double f, double fs) { double m = 1; for (auto& c : s) m *= mf::magnitude(c, f, fs); return juce::jlimit(-18., 18., 20 * std::log10(m + 1e-9)); }
class EqMini : public juce::Button
{
public:
    EqMini(kit::Ui& u, Feed& fd) : juce::Button("EQ curve"), ui(u), f(fd) { setTitle("EQ curve"); setMouseCursor(juce::MouseCursor::PointingHandCursor); setTooltip("The whole EQ curve. Click for the big EQ view, click again to go back."); }
    void paintButton(Graphics& g, bool hi, bool) override { const auto& L = ui.L(); const auto r = getLocalBounds().toFloat(); kit::screenBox(g, r, L); g.setColour(hi ? L.selbd : L.ln); g.fillRect(2.f, r.getCentreY(), r.getWidth() - 4, 1.f); const double fs = f.p.sampleRate(); const auto s = mf::eqSections(f.par, fs); juce::Path p; for (float x = 2; x < r.getWidth() - 2; ++x) { const float y = r.getCentreY() - (float) eqDb(s, 20 * std::pow(1000., x / r.getWidth()), fs) / 18 * (r.getHeight() / 2 - 2); if (x > 2) p.lineTo(x, y); else p.startNewSubPath(x, y); } g.setColour(L.out); g.strokePath(p, juce::PathStrokeType(1.5f)); }
private:
    kit::Ui& ui; Feed& f;
};
inline void bubble(Graphics& g, const kit::Look& L, RF area, juce::Point<float> at, const String& t, Colour c) { const auto fo = kit::fMono(11); const float w = juce::GlyphArrangement::getStringWidth(fo, t) + 12, h = 18; const RF r(juce::jlimit(area.getX(), area.getRight() - w, at.x - w / 2), at.y - 30 < area.getY() ? at.y + 12 : at.y - 30, w, h); g.setColour(L.pn); g.fillRect(r); g.setColour(c); g.drawRect(r, 1); g.setColour(L.tx); g.setFont(fo); g.drawText(t, r, Just::centred, false); }
class EqView : public kit::Tipped
{
public:
    EqView(kit::Ui& u, Feed& fd) : ui(u), f(fd) {}
    RF plot() const { return getLocalBounds().toFloat().withTrimmedLeft(46).withTrimmedRight(12).withTrimmedTop(10).withTrimmedBottom(18); }
    static float fx(RF r, double hz) { return r.getX() + (float) (std::log(hz / 20) / std::log(1000.)) * r.getWidth(); } static double xf(RF r, float x) { return 20 * std::pow(1000., juce::jlimit(0.f, 1.f, (x - r.getX()) / r.getWidth())); } static float dy(RF r, double d) { return r.getY() + (float) (18 - d) / 36 * r.getHeight(); }
    static Colour col(const kit::Look& L, int b) { return b == 1 ? L.ttl : b == 2 ? L.val : L.out; }
    std::array<juce::Point<float>, 4> dots(RF r) const { const auto& p = f.par; return { { { fx(r, p.hpf <= 21 ? 20 : p.hpf), dy(r, 0) }, { fx(r, p.p1f), dy(r, p.p1g) }, { fx(r, p.p2f), dy(r, p.p2g) }, { fx(r, p.lpf >= 19900 ? 20000 : p.lpf), dy(r, 0) } } }; }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); kit::screenBox(g, getLocalBounds().toFloat(), L); const auto r = plot(); const double fs = f.p.sampleRate(); g.setFont(kit::fMono(10));
        for (int d = -18; d <= 18; d += 6) { const float y = dy(r, d); g.setColour(d == 0 ? L.ln.brighter(.3f) : L.ln.withAlpha(.6f)); g.fillRect(r.getX(), std::round(y), r.getWidth(), 1.f); g.setColour(L.tx.withAlpha(.7f)); g.drawText((d > 0 ? "+" : "") + String(d) + (d == 0 ? " dB" : ""), RF(0, y - 7, 40, 14), Just::centredRight, false); }
        for (int q : { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 }) { const float x = fx(r, q); g.setColour(L.ln.withAlpha(.6f)); g.fillRect(std::round(x), r.getY(), 1.f, r.getHeight()); g.setColour(L.tx.withAlpha(.7f)); g.drawText(q >= 1000 ? String(q / 1000) + "k" : String(q), RF(juce::jlimit(r.getX(), r.getRight() - 30, x - 15), r.getBottom() + 2, 30, 13), q == 20 ? Just::centredLeft : q == 20000 ? Just::centredRight : Just::centred, false); }
        const auto& sp = f.live.empty() && f.s ? f.s->r.spec : f.live; if (! sp.empty()) { juce::Path p; p.startNewSubPath(r.getBottomLeft()); for (float x = 0; x <= r.getWidth(); ++x) { const double hz = xf(r, r.getX() + x); const size_t b = (size_t) juce::jlimit(1, (int) sp.size() - 1, (int) std::lround(hz / (fs / 2) * (double) sp.size())); p.lineTo(r.getX() + x, r.getBottom() - juce::jlimit(0.f, 1.f, (sp[b] + 90) / 90) * r.getHeight()); } p.lineTo(r.getBottomRight()); p.closeSubPath(); g.setColour(L.ttl.withAlpha(.13f)); g.fillPath(p); }
        auto curve = [&](const std::vector<mf::Bq>& s, float w) { juce::Path p; for (float x = 0; x <= r.getWidth(); ++x) { const float y = dy(r, eqDb(s, xf(r, r.getX() + x), fs)); if (x > 0) p.lineTo(r.getX() + x, y); else p.startNewSubPath(r.getX(), y); } g.strokePath(p, juce::PathStrokeType(w)); };
        for (int b = 0; b < 4; ++b) if (mf::bandOn(f.par, b)) { g.setColour(col(L, b).withAlpha(.45f)); curve(mf::bandSections(f.par, b, fs), 1); } g.setColour(L.tx); curve(mf::eqSections(f.par, fs), 2);
        const auto D = dots(r); const int so = f.p.solo.load(); for (int b = 0; b < 4; ++b) { const float q = b == drag || b == hover ? 8.f : 6.5f; const bool on = mf::bandOn(f.par, b); g.setColour(on ? col(L, b) : L.pn2); g.fillEllipse(RF(2 * q, 2 * q).withCentre(D[(size_t) b])); g.setColour(so == b ? L.clip : L.dsp); g.drawEllipse(RF(2 * q, 2 * q).withCentre(D[(size_t) b]), so == b ? 2.5f : 1.5f); g.setColour(on ? juce::Colours::black : L.tx); g.setFont(kit::fBold(10, 0)); g.drawText(b == 0 ? "H" : b == 3 ? "L" : String(b), RF(16, 16).withCentre(D[(size_t) b]), Just::centred, false); }
        const int h = drag >= 0 ? drag : hover; if (h >= 0) { const auto& P = f.par; auto show = [&](const String& id, float v) { return ctl::of(id).show(v); }; const auto sl = [](int i) { return ctl::list("hps")[i]; }; const String t = h == 0 ? "HP " + show("hpf", (float) P.hpf) + " " + sl(P.hps) : h == 3 ? "LP " + show("lpf", (float) P.lpf) + " " + sl(P.lps) : "P" + String(h) + " " + ctl::list("p1t")[h == 1 ? P.p1t : P.p2t] + " " + ctl::hz((float) (h == 1 ? P.p1f : P.p2f)) + "Hz " + ctl::db((float) (h == 1 ? P.p1g : P.p2g)) + " Q" + String(h == 1 ? P.p1q : P.p2q, 2); bubble(g, L, r, D[(size_t) h], t, col(L, h)); }
    }
    void mouseMove(const juce::MouseEvent& e) override { const int h = near(e, 16); if (h != hover) { hover = h; setMouseCursor(h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor); repaint(); } } void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown(const juce::MouseEvent& e) override { drag = near(e, 16); if (drag >= 0) gesture(true); } void mouseUp(const juce::MouseEvent&) override { if (drag >= 0) gesture(false); drag = -1; repaint(); }
    void mouseDrag(const juce::MouseEvent& e) override { if (drag < 0) return; const auto r = plot(); const float hz = (float) xf(r, e.position.x); if (drag == 0) set("hpf", hz < 22 ? 20 : hz); else if (drag == 3) set("lpf", hz > 19500 ? 20000 : hz); else { set(bandId(drag, "f"), hz); set(bandId(drag, "g"), std::round((float) juce::jlimit(-15., 15., 18. - (e.position.y - r.getY()) / r.getHeight() * 36.) * 10) / 10); } }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { const int b = near(e, 40); if (b < 0 || w.deltaY == 0) return; const bool up = w.deltaY > 0; if (b == 0) one("hps", (float) juce::jlimit(0, 5, f.par.hps + (up ? 1 : -1))); else if (b == 3) one("lps", (float) juce::jlimit(0, 5, f.par.lps + (up ? 1 : -1))); else one(bandId(b, "q"), juce::jlimit(.3f, 10.f, (float) (b == 1 ? f.par.p1q : f.par.p2q) * (up ? 1.12f : 1 / 1.12f))); }
    void mouseDoubleClick(const juce::MouseEvent& e) override { const int b = near(e, 16); if (b < 0) return; for (const char* k : { "f", "g", "q", "t" }) if (b == 1 || b == 2) one(bandId(b, k), ctl::of(bandId(b, k)).def); if (b == 0 || b == 3) { one(bandId(b, "f"), ctl::of(bandId(b, "f")).def); one(bandId(b, "s"), 1); } }
private:
    void set(const String& id, float v) { setPar(f.p, id, v); f.par = f.p.params(); repaint(); } void one(const String& id, float v) { auto* q = f.p.apvts.getParameter(id); q->beginChangeGesture(); set(id, v); q->endChangeGesture(); }
    void gesture(bool on) { for (const char* k : { "f", "g" }) { if ((drag == 0 || drag == 3) && k[0] == 'g') continue; auto* q = f.p.apvts.getParameter(bandId(drag, k)); if (on) q->beginChangeGesture(); else q->endChangeGesture(); } }
    int near(const juce::MouseEvent& e, float lim) const { const auto D = dots(plot()); int b = -1; for (int i = 0; i < 4; ++i) if (const float d = D[(size_t) i].getDistanceFrom(e.position); d < lim) { lim = d; b = i; } return b; }
    kit::Ui& ui; Feed& f; int drag = -1, hover = -1;
};
class PitchView : public kit::Tipped
{
public:
    PitchView(kit::Ui& u, Feed& fd) : ui(u), f(fd) {}
    RF plot() const { return getLocalBounds().toFloat().withTrimmedLeft(58).withTrimmedRight(98).withTrimmedTop(10).withTrimmedBottom(18); }
    static float cy(RF r, double c) { return r.getY() + (float) ((3600 - c) / 7200) * r.getHeight(); }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); kit::screenBox(g, getLocalBounds().toFloat(), L); const auto r = plot(); g.setFont(kit::fMono(10));
        for (int c = -3600; c <= 3600; c += 600) { const float y = cy(r, c); g.setColour(c == 0 ? L.ln.brighter(.3f) : L.ln.withAlpha(c % 1200 ? .2f : .6f)); g.fillRect(r.getX(), std::round(y), r.getWidth(), 1.f); if (c % 1200 == 0) { g.setColour(L.tx.withAlpha(.7f)); g.drawText(c == 0 ? String("0 ct") : (c > 0 ? "+" : "") + String(c / 1200) + " oct", RF(0, y - 7, 50, 14), Just::centredRight, false); } }
        if (f.ok())
        {
            TimeAxis::draw(g, L, f, r, 5, true); pk.make(f.s, f.s->mono, (int) r.getWidth()); const float mid = cy(r, 0), hh = r.getHeight() / 2 - 2; float m = 1e-6f; for (float v : pk.pk) m = juce::jmax(m, v); const Colour c = Feed::swell(L);
            for (int k = 0; k < 2; ++k) { g.setColour(c.withAlpha(k ? .4f : .22f)); for (int x = 0; x < pk.w; ++x) { const float h = std::pow((k ? pk.rm : pk.pk)[(size_t) x] / m, .65f) * hh; if (h > .4f) g.fillRect(r.getX() + (float) x, mid - h, 1.f, h * 2); } }
            const float hx = r.getX() + (float) f.s->r.hit / (float) f.s->r.out.size() * r.getWidth(); const float dash[2] { 5, 4 }; g.setColour(L.val); g.drawDashedLine({ hx, r.getY(), hx, r.getBottom() }, dash, 2, 1.f); g.setFont(kit::fMono(10)); g.drawText("hit", RF(hx + 5, r.getY(), 30, 14), Just::centredLeft, false);
            const float x = r.getX() + (float) (f.pos / f.s->r.seconds()) * r.getWidth(); g.setColour(L.out.withAlpha(.6f)); g.fillRect(juce::jmin(x, r.getRight()), r.getY(), 1.f, r.getHeight());
        }
        g.setColour(L.tx.withAlpha(.75f)); g.setFont(kit::fSemi(11, .05f)); g.drawText("APPLIES TO", RF((float) getWidth() - 90, 79, 82, 13), Just::centred, false);
        juce::Path p; for (float x = 0; x <= r.getWidth(); ++x) { const float y = cy(r, mf::centsAt(f.par, x / r.getWidth())); if (x > 0) p.lineTo(r.getX() + x, y); else p.startNewSubPath(r.getX(), y); } g.setColour(juce::Colours::black.withAlpha(.55f)); g.strokePath(p, juce::PathStrokeType(4.5f)); g.setColour(L.out); g.strokePath(p, juce::PathStrokeType(2));
        const auto& e = f.par.env; for (size_t i = 0; i < e.size(); ++i) { const float q = (int) i == drag || (int) i == hover ? 7.f : 5.5f; const auto c = RF(2 * q, 2 * q).withCentre(at(r, i)); g.setColour(L.out); g.fillEllipse(c); g.setColour(L.dsp); g.drawEllipse(c, 1.5f); }
        const int h = drag >= 0 ? drag : hover; if (h >= 0 && h < (int) e.size() && f.ok()) { const double u = e[(size_t) h].u, c = std::round(mf::centsAt(f.par, u)), t = u * f.s->r.seconds(), bk = (t - (double) f.s->r.hit / f.s->r.fs) * f.s->p.bpm / 60; bubble(g, L, r, at(r, (size_t) h), (f.s->p.tsync ? ctl::sgn((float) bk, 2) + " beats  " : String(t, 2) + "s  ") + (c > 0 ? "+" : "") + String((int) c) + " ct (" + ctl::sgn((float) c / 100, 2) + " st)", L.out); }
    }
    void mouseMove(const juce::MouseEvent& e) override { const int h = near(e); if (h != hover) { hover = h; setMouseCursor(h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor); repaint(); } } void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown(const juce::MouseEvent& e) override { drag = near(e); } void mouseUp(const juce::MouseEvent&) override { drag = -1; repaint(); }
    void mouseDrag(const juce::MouseEvent& e) override { auto v = f.p.env(); const int n = (int) v.size(); if (drag < 0 || drag >= n) return; const auto r = plot(); const size_t i = (size_t) drag; if (drag > 0 && drag < n - 1) v[i].u = juce::jlimit(v[i - 1].u, v[i + 1].u, juce::jlimit(v[i - 1].u + .002, juce::jmax(v[i - 1].u + .002, v[i + 1].u - .002), (double) (e.position.x - r.getX()) / r.getWidth())); v[i].cents = cents(r, e); put(v); }
    void mouseDoubleClick(const juce::MouseEvent& e) override { auto v = f.p.env(); const int b = near(e); const auto r = plot(); if (b > 0 && b < (int) v.size() - 1) v.erase(v.begin() + b); else if (b < 0 && v.size() < 64) { const double u = (e.position.x - r.getX()) / r.getWidth(); if (u <= 0 || u >= 1) return; auto it = v.begin(); while (it->u <= u) ++it; v.insert(it, { u, cents(r, e) }); } else return; drag = -1; put(v); }
private:
    void put(const std::vector<mf::Point>& v) { f.p.setEnv(v); f.par = f.p.params(); repaint(); } juce::Point<float> at(RF r, size_t i) const { const auto& q = f.par.env[i]; return { r.getX() + (float) q.u * r.getWidth(), cy(r, mf::centsAt(f.par, q.u)) }; }
    double cents(RF r, const juce::MouseEvent& e) const { const double c = juce::jlimit(-3600., 3600., 3600. - (e.position.y - r.getY()) / r.getHeight() * 7200.) - f.par.pitch; return juce::jlimit(-3600., 3600., e.mods.isShiftDown() ? std::round(c) : std::round(c / 100) * 100); }
    int near(const juce::MouseEvent& e) const { const auto r = plot(); int b = -1; float lim = 14; for (size_t i = 0; i < f.par.env.size(); ++i) if (const float d = at(r, i).getDistanceFrom(e.position); d < lim) { lim = d; b = (int) i; } return b; }
    kit::Ui& ui; Feed& f; int drag = -1, hover = -1; Peaks pk;
};
class Meters : public kit::Tipped
{
public:
    Meters(kit::Ui& u, Feed& fd) : ui(u), f(fd) {}
    void mouseDown(const juce::MouseEvent&) override { f.clipIn = f.clipOut = false; f.inPk = f.outPk = -90; }
    void tick(double dt) { auto one = [dt](std::atomic<float>& a, float& v, float& pk, bool& c) { const float d = juce::Decibels::gainToDecibels(a.exchange(0.f), -90.f); v = juce::jmax(d, v - (float) (45 * dt)); pk = d > pk ? d : juce::jmax(-90.f, pk - (float) (5 * dt)); c = c || d >= -.005f; }; one(f.p.peakIn, f.in, f.inPk, f.clipIn); one(f.p.peakOut, f.out, f.outPk, f.clipOut); }
    void paint(Graphics& g) override
    {
        const auto& L = ui.L(); kit::panelBox(g, getLocalBounds().toFloat(), L); const float W = (float) getWidth(), top = 28, bot = (float) getHeight() - 24, w = 40; auto Y = [&](float d) { return bot - (juce::jlimit(-60.f, 6.f, d) + 60) / 66 * (bot - top); }; const float xs[2] { 9, W - 9 - w }, lv[2] { f.in, f.out }, pk[2] { f.inPk, f.outPk }; const bool cl[2] { f.clipIn, f.clipOut }; const char* n[2] { "IN", "OUT" };
        for (int m = 0; m < 2; ++m)
        {
            const float x = xs[m]; g.setColour(L.ttl); g.setFont(kit::fBold(13, .06f)); g.drawText(n[m], RF(x, 3, w, 16), Just::centred, false); g.setColour(L.dsp); g.fillRect(x, top, w, bot - top); const float y = Y(lv[m]); auto seg = [&](float a, float b, Colour c) { const float t = juce::jmax(Y(b), y), bb = Y(a); if (bb > t) { g.setColour(c); g.fillRect(x, t, w, bb - t); } }; seg(-60, -12, Colour(0xff6CC9F5)); seg(-12, 0, Colour(0xffA43DFF)); seg(0, 6, L.clip);
            if (pk[m] > -60) { g.setColour(pk[m] >= 0 ? L.clip : pk[m] >= -12 ? Colour(0xffA43DFF) : Colour(0xff6CC9F5)); g.fillRect(x, Y(pk[m]) - 1, w, 2.f); } g.setColour(cl[m] ? L.clip : L.dsp); g.fillRect(x, top - 7, w, 5.f); g.setColour(L.val); g.setFont(kit::fMono(11)); g.drawText(pk[m] > -80 ? String(pk[m], 1) : String("-inf"), RF(x - 5, bot + 5, w + 10, 15), Just::centred, false);
        }
        g.setFont(kit::fMono(10)); for (int d : { 6, 0, -6, -12, -24, -36, -48, -60 }) { const float y = Y((float) d); g.setColour(L.ln.brighter(.2f)); g.fillRect(xs[0] + w + 1, y, W / 2 - 14 - xs[0] - w, 1.f); g.fillRect(W / 2 + 13, y, xs[1] - W / 2 - 14, 1.f); g.setColour(L.tx.withAlpha(.75f)); g.drawText(String(d), RF(W / 2 - 14, y - 7, 28, 14), Just::centred, false); }
    }
private:
    kit::Ui& ui; Feed& f;
};
/** The three effect chips in their order. */
class OrderChips : public kit::Tipped
{
public:
    OrderChips(kit::Ui& u, juce::RangedAudioParameter& p) : ui(u), at(p, [this](float v) { cur = juce::roundToInt(v); repaint(); }) { at.sendInitialUpdate(); setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void mouseDown(const juce::MouseEvent& e) override { at.setValueAsCompleteGesture((float) ((cur + (e.mods.isPopupMenu() ? 5 : 1)) % 6)); }
    void paint(Graphics& g) override { const auto& L = ui.L(); g.setFont(kit::fBold(10, .06f)); for (int i = 0; i < 3; ++i) { const char c = mf::kOrders[cur][i]; const RF r((float) i * 47, 0, 38, (float) getHeight()); g.setColour(L.selbg); g.fillRoundedRectangle(r.reduced(.5f), 3); g.setColour(isMouseOver() ? L.val : L.selbd); g.drawRoundedRectangle(r.reduced(.5f), 3, 1); g.setColour(L.ttl); g.drawText(c == 'v' ? "VERB" : c == 'e' ? "ECHO" : "COLOR", r, Just::centred, false); if (i < 2) { g.setColour(L.val); juce::Path t; t.addTriangle(r.getRight() + 3, r.getCentreY() - 3, r.getRight() + 3, r.getCentreY() + 3, r.getRight() + 7, r.getCentreY()); g.fillPath(t); } } }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); } void mouseExit(const juce::MouseEvent&) override { repaint(); }
private:
    kit::Ui& ui; int cur = 0; juce::ParameterAttachment at;
};
/** Buttons with a drawn sign: play, stop, back, note, power. */
class IconBtn : public juce::Button
{
public:
    enum Icon { Back, Play, Stop, Note, Power }; IconBtn(kit::Ui& u, Icon i, const String& t, const String& tip) : juce::Button(t), ui(u), icon(i) { setTitle(t); setTooltip(tip); setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paintButton(Graphics& g, bool hi, bool down) override
    {
        const auto& L = ui.L(); const auto r = getLocalBounds().toFloat().reduced(.5f); const bool on = getToggleState(); g.setColour(on ? (icon == Play ? L.out : L.selbg) : down ? L.dsp : L.pn2); g.fillRoundedRectangle(r, 5); g.setColour(on || hi || hasKeyboardFocus(true) ? (icon == Power ? L.out : L.selbd) : L.ln); g.drawRoundedRectangle(r, 5, 1);
        const float s = juce::jmin(r.getWidth(), r.getHeight()) * .5f; const auto c = r.getCentre(); g.setColour(on ? (icon == Play ? juce::Colours::black : icon == Power ? L.out : L.ttl) : icon == Power ? L.tx.withAlpha(.5f) : L.tx); juce::Path p;
        if (icon == Play) p.addTriangle(c.x - s * .4f, c.y - s * .55f, c.x - s * .4f, c.y + s * .55f, c.x + s * .6f, c.y); else if (icon == Stop) p.addRectangle(c.x - s * .45f, c.y - s * .45f, s * .9f, s * .9f); else if (icon == Back) { p.addRectangle(c.x - s * .6f, c.y - s * .5f, s * .2f, s); p.addTriangle(c.x + s * .55f, c.y - s * .5f, c.x + s * .55f, c.y + s * .5f, c.x - s * .35f, c.y); }
        else if (icon == Note) { p.addEllipse(c.x - s * .5f, c.y + s * .15f, s * .62f, s * .46f); p.addRectangle(c.x, c.y - s * .65f, s * .13f, s); p.addQuadrilateral(c.x, c.y - s * .65f, c.x + s * .5f, c.y - s * .25f, c.x + s * .5f, c.y - s * .02f, c.x, c.y - s * .35f); }
        else { juce::Path a; a.addCentredArc(c.x, c.y + .5f, s * .62f, s * .62f, 0, .7f, juce::MathConstants<float>::twoPi - .7f, true); g.strokePath(a, juce::PathStrokeType(1.4f)); g.fillRect(c.x - .7f, c.y - s * .8f, 1.4f, s * .75f); } g.fillPath(p);
    }
private:
    kit::Ui& ui; Icon icon;
};
