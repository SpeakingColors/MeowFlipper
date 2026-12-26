// Meow Flipper engine: turns a sound into a reverse reverb. No JUCE, so the tests run without a host.
// It renders the whole result at once (a second or so of sound takes a few milliseconds), so it runs on a background thread.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <functional>
#include <vector>

namespace mf
{
using Buf = std::vector<float>; struct Stereo { Buf l, r; size_t size() const { return l.size(); } };
constexpr double kPi = 3.14159265358979323846;
inline double db(double v) { return std::pow(10., v * .05); }
struct Point { double u, cents; };

struct Params
{
    double size = 100, pitch = 0, tail = 2.2, damp = 40, diff = 70, lcut = 120, swell = 0, dtime = 250, dfb = 35, dmix = 0, drive = 0, trans = 0, fuzz = 0;
    double hpf = 20, p1f = 250, p1q = 1, p1g = 0, p2f = 3000, p2q = 1, p2g = 0, lpf = 20000, gin = 0, gap = 0, wet = 0, dry = 0, gout = 0;
    bool tsync = false, dsync = false, hpon = true, p1on = true, p2on = true, lpon = true; int tnote = 4, ptg = 1, rtype = 0, etype = 0, order = 0, dnote = 5, p1t = 0, p2t = 0, eqtg = 0, hps = 1, lps = 1;
    std::vector<Point> env { { 0, 0 }, { 1, 0 } }; double bpm = 120;
};
constexpr double kEchoBeats[13] = { .125, 1 / 6., .25, 1 / 3., .375, .5, 2 / 3., .75, 1, 4 / 3., 1.5, 2, 4 }, kSwellBeats[7] = { .5, 1, 2, 3, 4, 8, 16 };
constexpr char kOrders[6][4] = { "vec", "vce", "evc", "ecv", "cve", "cev" }; constexpr int kSlopeOrd[6] = { 1, 2, 3, 4, 6, 8 };
inline double echoMs(const Params& p) { return p.dsync ? 60000 / p.bpm * kEchoBeats[std::clamp(p.dnote, 0, 12)] : p.dtime; }

// ---------- filters
struct Bq { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
enum class Ft { HP, LP, Peak, LowShelf, HighShelf, BP };
inline Bq biquad(Ft t, double f, double gain, double Q, double fs)
{
    const double w = 2 * kPi * std::min(f, fs * .49) / fs, c = std::cos(w), al = std::sin(w) / (2 * Q), A = std::pow(10., gain / 40); double b0, b1, b2, a0, a1, a2;
    if (t == Ft::HP) { b0 = b2 = (1 + c) / 2; b1 = -(1 + c); a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
    else if (t == Ft::LP) { b0 = b2 = (1 - c) / 2; b1 = 1 - c; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
    else if (t == Ft::BP) { b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; }
    else if (t == Ft::Peak) { b0 = 1 + al * A; b1 = a1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a2 = 1 - al / A; }
    else { const double sq = 2 * std::sqrt(A) * al, s = t == Ft::LowShelf ? 1 : -1; b0 = A * ((A + 1) - s * (A - 1) * c + sq); b1 = s * 2 * A * ((A - 1) - s * (A + 1) * c); b2 = A * ((A + 1) - s * (A - 1) * c - sq); a0 = (A + 1) + s * (A - 1) * c + sq; a1 = -s * 2 * ((A - 1) + s * (A + 1) * c); a2 = (A + 1) + s * (A - 1) * c - sq; }
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}
inline std::vector<Bq> butter(bool hp, double f, int n, double fs)
{
    std::vector<Bq> o; f = std::min(f, fs * .49); if (n & 1) { const double K = std::tan(kPi * f / fs), a1 = (K - 1) / (1 + K); if (hp) o.push_back({ 1 / (1 + K), -1 / (1 + K), 0, a1, 0 }); else o.push_back({ K / (1 + K), K / (1 + K), 0, a1, 0 }); }
    for (int k = 1; k <= n / 2; ++k) o.push_back(biquad(hp ? Ft::HP : Ft::LP, f, 0, 1 / (2 * std::sin((2 * k - 1) * kPi / (2 * n))), fs)); return o;
}
inline double magnitude(const Bq& c, double f, double fs) { const std::complex<double> z = std::polar(1., -2 * kPi * f / fs); return std::abs((c.b0 + z * (c.b1 + z * c.b2)) / (1. + z * (c.a1 + z * c.a2))); }
inline std::vector<Bq> bandSections(const Params& p, int b, double fs)
{
    static constexpr Ft t[3] = { Ft::Peak, Ft::LowShelf, Ft::HighShelf };
    if (b == 0) return p.hpf > 21 ? butter(true, p.hpf, kSlopeOrd[std::clamp(p.hps, 0, 5)], fs) : std::vector<Bq> {}; if (b == 3) return p.lpf < 19900 ? butter(false, p.lpf, kSlopeOrd[std::clamp(p.lps, 0, 5)], fs) : std::vector<Bq> {};
    const double g = b == 1 ? p.p1g : p.p2g; if (std::abs(g) < .01) return {}; return { biquad(t[std::clamp(b == 1 ? p.p1t : p.p2t, 0, 2)], b == 1 ? p.p1f : p.p2f, g, b == 1 ? p.p1q : p.p2q, fs) };
}
inline bool bandOn(const Params& p, int b) { return b == 0 ? p.hpon : b == 1 ? p.p1on : b == 2 ? p.p2on : p.lpon; }
inline std::vector<Bq> eqSections(const Params& p, double fs) { std::vector<Bq> s; for (int b = 0; b < 4; ++b) if (bandOn(p, b)) for (auto& q : bandSections(p, b, fs)) s.push_back(q); return s; }
inline void run(Buf& x, const Bq& c) { double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (auto& s : x) { const double v = s, y = c.b0 * v + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2 + 1e-25; x2 = x1; x1 = v; y2 = y1; y1 = y; s = (float) y; } }
inline void run(Stereo& x, const std::vector<Bq>& s) { for (auto& c : s) { run(x.l, c); run(x.r, c); } }

// ---------- reverb: eight delay lines, Hadamard feedback
struct RevType { double size, damp, ap, mod, shimmer; };
constexpr RevType kRev[5] = { { 1, 1, .72, 0, 0 }, { .55, .45, .82, 0, 0 }, { .32, 1.15, .6, 0, 0 }, { 1.12, .9, .75, 14, 0 }, { 1, .75, .75, 6, .42 } };
inline Stereo reverb(const Stereo& in, size_t M, const Params& p, double tail, double fs)
{
    const auto T = kRev[std::clamp(p.rtype, 0, 4)]; const double k = fs / 44100, dep = T.mod * k, sz = p.size / 100 * T.size; static constexpr double base[8] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.3 }, rates[8] = { .31, .43, .57, .67, .79, .89, .37, .61 };
    int len[8], nb[8], w[8] = {}; std::vector<double> bufs[8]; double lp[8] = {}, gl[8], h[8], d[8], ph[8];
    for (int i = 0; i < 8; ++i) { len[i] = std::max(23, (int) std::lround(base[i] * fs / 1000 * sz)); nb[i] = len[i] + (int) (2 * dep) + 4; bufs[i].assign((size_t) nb[i], 0); gl[i] = std::pow(10., -3. * len[i] / (fs * tail)); ph[i] = i; }
    const double a44 = std::clamp((.02 + .86 * p.damp / 100) * T.damp, 0., .95), a = std::pow(a44, 44100 / fs), ga = T.ap * p.diff / 100;      // the same darkness at every sample rate
    static constexpr double apT[6] = { .0032, .0024, .0051, .0037, .0019, .0043 }; std::vector<double> ap[6]; int ai[6] = {}; for (int i = 0; i < 6; ++i) ap[i].assign((size_t) std::lround(apT[i] * fs), 0); const bool dense = p.rtype == 1;
    auto pass = [&](int i, double x) { auto& b = ap[i]; const double wd = b[(size_t) ai[i]], v = x + ga * wd; b[(size_t) ai[i]] = v; if (++ai[i] >= (int) b.size()) ai[i] = 0; return wd - ga * v; };
    const int SW = (int) std::lround(2048 * k); std::vector<double> sb[2]; for (auto& s : sb) s.assign((size_t) SW, 0); int sw = 0; double sph = 0, fb[2] = {};
    auto shift = [&](int c, double x) { sb[c][(size_t) sw] = x; double y = 0; for (int g = 0; g < 2; ++g) { const double q = std::fmod(sph + g * .5, 1.); double rp = sw - ((1 - q) * (SW - 2) + 1); if (rp < 0) rp += SW; const int i0 = (int) rp; const double f = rp - i0; y += (sb[c][(size_t) i0] * (1 - f) + sb[c][(size_t) ((i0 + 1) % SW)] * f) * std::sin(kPi * q); } return y * .7; };
    Stereo o; o.l.resize(M); o.r.resize(M);
    for (size_t n = 0; n < M; ++n)
    {
        double xl = (n < in.size() ? in.l[n] : 0) + fb[0] * T.shimmer + 1e-20, xr = (n < in.size() ? in.r[n] : 0) + fb[1] * T.shimmer; xl = pass(1, pass(0, xl)); xr = pass(3, pass(2, xr)); if (dense) { xl = pass(4, xl); xr = pass(5, xr); }
        for (int i = 0; i < 8; ++i) { double D = len[i]; if (dep > 0) D += dep * std::sin(2 * kPi * rates[i] * (double) n / fs + ph[i]); double rp = w[i] - D; while (rp < 0) rp += nb[i]; const int i0 = (int) rp; const double f = rp - i0, v = bufs[i][(size_t) i0] * (1 - f) + bufs[i][(size_t) ((i0 + 1) % nb[i])] * f; d[i] = v; lp[i] = (1 - a) * v + a * lp[i]; h[i] = lp[i] * gl[i]; }
        for (int s = 1; s < 8; s <<= 1) for (int i = 0; i < 8; i += s << 1) for (int j = i; j < i + s; ++j) { const double u = h[j], v = h[j + s]; h[j] = u + v; h[j + s] = u - v; }
        for (int i = 0; i < 8; ++i) { bufs[i][(size_t) w[i]] = h[i] * .35355339059327373 + (i & 1 ? xr : xl) * .5; if (++w[i] >= nb[i]) w[i] = 0; }
        const double L = (d[0] + d[2] - d[4] + d[6]) * .4, R = (d[1] - d[3] + d[5] + d[7]) * .4; o.l[n] = (float) L; o.r[n] = (float) R;
        if (T.shimmer > 0) { fb[0] = std::tanh(shift(0, L)); fb[1] = std::tanh(shift(1, R)); sph += 1. / (SW - 2); if (sph >= 1) sph -= 1; if (++sw >= SW) sw = 0; }
    }
    return o;
}

// ---------- echo: 0 digital, 1 tape, 2 ping-pong, 3 analog
inline Stereo echo(const Stereo& x, double ms, double fbk, double mix, size_t extra, int type, double fs)
{
    const size_t n = x.size(), N = n + extra; Stereo o; o.l.resize(N); o.r.resize(N); const double del = std::max(2., ms * fs / 1000); const int SZ = (int) std::ceil(del + .004 * fs) + 4; std::vector<double> bL((size_t) SZ), bR((size_t) SZ); int wp = 0;
    const bool warm = type == 1 || type == 3; const double lpA = type == 1 ? std::exp(-2 * kPi * 3800 / fs) : type == 3 ? std::exp(-2 * kPi * 2200 / fs) : 0, hpA = warm ? std::exp(-2 * kPi * 110 / fs) : 0; double ll = 0, lr = 0, hl = 0, hr = 0, pl = 0, pr = 0;
    auto rd = [&](const std::vector<double>& b, double D) { double rp = wp - D; while (rp < 0) rp += SZ; const int i0 = (int) rp; const double f = rp - i0; return b[(size_t) i0] * (1 - f) + b[(size_t) ((i0 + 1) % SZ)] * f; }; auto sat = [&](double v) { return warm ? std::tanh(v * 1.2) / 1.2 : v; };
    for (size_t i = 0; i < N; ++i)
    {
        const double xl = i < n ? x.l[i] : 0, xr = i < n ? x.r[i] : 0, t = (double) i / fs; double D = del; if (type == 1) D += .0016 * fs * std::sin(2 * kPi * .6 * t) + .00025 * fs * std::sin(2 * kPi * 7.3 * t); else if (type == 3) D += .0003 * fs * std::sin(2 * kPi * .9 * t); D = std::max(1., D);
        double yl = rd(bL, D), yr = rd(bR, D); if (warm) { ll = yl + (ll - yl) * lpA; lr = yr + (lr - yr) * lpA; hl = ll - pl + hpA * hl; pl = ll; hr = lr - pr + hpA * hr; pr = lr; yl = hl; yr = hr; }
        if (type == 2) { bL[(size_t) wp] = (xl + xr) * .5 + fbk * yr; bR[(size_t) wp] = fbk * yl; } else { bL[(size_t) wp] = xl + sat(fbk * yl) + 1e-25; bR[(size_t) wp] = xr + sat(fbk * yr); }
        if (++wp >= SZ) wp = 0; o.l[i] = (float) (xl * (1 - mix * .5) + yl * mix); o.r[i] = (float) (xr * (1 - mix * .5) + yr * mix);
    }
    return o;
}

// ---------- color: the PurrOne drive, transistor and fuzz, at eight times the rate (four from 88.2 kHz up), level matched
template <int OS> inline void oversampled(Buf& x, const std::function<void(double*, int)>& fn)
{
    static constexpr int H = 40, TL = 2 * H * OS + 1; static const std::array<double, TL> f = [] { std::array<double, TL> v {}; double s = 0; auto i0 = [](double z) { double a = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= z / (2 * k) * z / (2 * k); a += t; } return a; }; for (int i = 0; i < TL; ++i) { const double d = i - H * OS, r = d / (H * OS + 1), c = .5 / OS; v[(size_t) i] = (d == 0 ? 2 * c : std::sin(2 * kPi * c * d) / (kPi * d)) * i0(8 * std::sqrt(1 - r * r)) / i0(8); s += v[(size_t) i]; } for (auto& q : v) q /= s; return v; }();
    const int n = (int) x.size(); std::vector<double> u((size_t) (n * OS + 2 * TL)); const int off = TL;
    for (int i = 0; i < n * OS + TL; ++i) { const int m = i - H * OS; double s = 0; int j0 = (int) std::ceil((double) (m - H * OS) / OS), j1 = (int) std::floor((double) (m + H * OS) / OS); for (int j = std::max(0, j0); j <= std::min(n - 1, j1); ++j) s += x[(size_t) j] * f[(size_t) (m - j * OS + H * OS)]; u[(size_t) (i - H * OS + off)] = s * OS; }
    fn(u.data(), (int) u.size()); for (int i = 0; i < n; ++i) { double s = 0; for (int k = 0; k < TL; ++k) { const int q = off + i * OS + k - H * OS; if (q >= 0 && q < (int) u.size()) s += u[(size_t) q] * f[(size_t) k]; } x[(size_t) i] = (float) s; }
}
inline void colour(Stereo& s, const Params& p, double fs)
{
    const double a = p.drive / 100, b = p.trans / 100, c = p.fuzz / 100; if (a <= 0 && b <= 0 && c <= 0) return; double eI = 0, eO = 0; const double kd = 1 + a * 7, kt = 1 + b * 5, kf = 1 + c * 12, bias = .22 * b, dcA = .0008 * 44100 / (fs * (fs > 80000 ? 4 : 8));
    for (auto* x : { &s.l, &s.r })
    {
        for (float v : *x) eI += (double) v * v;
        const std::function<void(double*, int)> shape = [&](double* y, int n) { double dc = 0; for (int i = 0; i < n; ++i) { double v = y[i]; if (a > 0) v = std::tanh(kd * v) / std::tanh(kd); if (b > 0) { v = (std::tanh(kt * (v + bias)) - std::tanh(kt * bias)) / kt * (1 + b * .6); dc += dcA * (v - dc); v -= dc; } if (c > 0) { const double f = (v < 0 ? -1 : 1) * (1 - std::exp(-kf * std::abs(v))); v = v * (1 - c) + f * c * .9; } y[i] = v; } };
        if (fs > 80000) oversampled<4>(*x, shape); else oversampled<8>(*x, shape);
        for (float v : *x) eO += (double) v * v;
    }
    if (eO > 1e-12 && eI > 1e-12) { const float m = (float) std::clamp(std::sqrt(eI / eO), .35, 3.); for (auto* x : { &s.l, &s.r }) for (auto& v : *x) v *= m; }
}

// ---------- pitch: keeps the timing (phase vocoder with peak locking, then resampled back)
inline void fft(std::vector<std::complex<double>>& z)
{
    const size_t n = z.size(); for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(z[i], z[j]); }
    static thread_local std::vector<std::complex<double>> tw; if (tw.size() != n / 2) { tw.resize(n / 2); for (size_t k = 0; k < n / 2; ++k) tw[k] = std::polar(1., -2 * kPi * (double) k / (double) n); }
    for (size_t len = 2; len <= n; len <<= 1) {   for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; ++k) { const auto u = z[i + k], v = z[i + k + len / 2] * tw[k * (n / len)]; z[i + k] = u + v; z[i + k + len / 2] = u - v; } }
}
inline double envAt(const std::vector<Point>& e, double u) { if (e.empty()) return 0; if (u <= e.front().u) return e.front().cents; for (size_t i = 1; i < e.size(); ++i) if (u <= e[i].u) return e[i - 1].cents + (e[i].cents - e[i - 1].cents) * (u - e[i - 1].u) / std::max(1e-9, e[i].u - e[i - 1].u); return e.back().cents; }
inline double centsAt(const Params& p, double u) { return std::clamp(p.pitch + envAt(p.env, u), -3600., 3600.); }
inline bool pitchActive(const Params& p) { if (std::abs(p.pitch) > .5) return true; for (auto& q : p.env) if (std::abs(q.cents) > .5) return true; return false; }
inline Buf pitchShift(const Buf& x, const Params& p, double fs)
{
    const int N = (int) x.size(), F = fs > 60000 ? 4096 : 2048, h = F / 2; const double TW = 2 * kPi, hop = F / 4.; std::vector<double> w((size_t) F); for (int k = 0; k < F; ++k) w[(size_t) k] = .5 - .5 * std::cos(TW * k / F);
    struct Fr { int st, sp, Ha, Hs; }; std::vector<Fr> fr; int st = -h, sp = 0; while (st < N) { const double r = std::pow(2., centsAt(p, std::clamp((double) (st + h) / N, 0., 1.)) / 1200); const int Ha = std::clamp((int) std::lround(hop / r), F * 3 / 64, F / 2), Hs = std::max(1, (int) std::lround(Ha * r)); fr.push_back({ st, sp, Ha, Hs }); st += Ha; sp += Hs; }
    std::vector<double> z((size_t) (sp + F + 4)), ws(z.size()), lastP((size_t) h + 1), sumP((size_t) h + 1), MG((size_t) h + 1), PH((size_t) h + 1), SP((size_t) h + 1), NS((size_t) h + 1); std::vector<int> PK((size_t) h + 1); std::vector<std::complex<double>> c((size_t) F);
    for (size_t m = 0; m < fr.size(); ++m)
    {
        const auto [a, b, Ha, Hs] = fr[m]; for (int k = 0; k < F; ++k) { const int i = a + k; c[(size_t) k] = (i >= 0 && i < N ? x[(size_t) i] : 0) * w[(size_t) k]; } fft(c);
        double mx = 0; for (int k = 0; k <= h; ++k) { MG[(size_t) k] = std::abs(c[(size_t) k]); PH[(size_t) k] = std::arg(c[(size_t) k]); mx = std::max(mx, MG[(size_t) k]); }
        int np = 0; for (int k = 0; k <= h; ++k) { const double v = MG[(size_t) k]; if (v > mx * 1e-7 && (k < 1 || v >= MG[(size_t) k - 1]) && (k < 2 || v >= MG[(size_t) k - 2]) && (k > h - 1 || v > MG[(size_t) k + 1]) && (k > h - 2 || v > MG[(size_t) k + 2])) PK[(size_t) np++] = k; }
        for (int q = 0; q < np; ++q) { const int pk = PK[(size_t) q]; double d = PH[(size_t) pk] - lastP[(size_t) pk] - TW * pk * Ha / F; d -= TW * std::round(d / TW); SP[(size_t) q] = m == 0 ? PH[(size_t) pk] : sumP[(size_t) pk] + (TW * pk / F + d / Ha) * Hs; }
        int q = 0; for (int k = 0; k <= h; ++k) { while (q < np - 1) { const int a2 = PK[(size_t) q], b2 = PK[(size_t) q + 1]; int mi = a2; double mv = 1e300; for (int j = a2; j <= b2; ++j) if (MG[(size_t) j] < mv) { mv = MG[(size_t) j]; mi = j; } if (k > mi) ++q; else break; } NS[(size_t) k] = np ? SP[(size_t) q] + PH[(size_t) k] - PH[(size_t) PK[(size_t) q]] : PH[(size_t) k]; }
        for (int k = 0; k <= h; ++k) { lastP[(size_t) k] = PH[(size_t) k]; sumP[(size_t) k] = std::remainder(NS[(size_t) k], TW); c[(size_t) k] = std::conj(std::polar(MG[(size_t) k], NS[(size_t) k])); } c[0] = c[0].real(); c[(size_t) h] = c[(size_t) h].real(); for (int k = 1; k < h; ++k) c[(size_t) (F - k)] = std::conj(c[(size_t) k]);
        fft(c); for (int k = 0; k < F; ++k) { z[(size_t) (b + k)] += c[(size_t) k].real() / F * w[(size_t) k]; ws[(size_t) (b + k)] += w[(size_t) k] * w[(size_t) k]; }
    }
    for (size_t i = 0; i < z.size(); ++i) z[i] = ws[i] > .05 ? z[i] / ws[i] : 0;
    Buf y((size_t) N); size_t m = 0; static constexpr int R = 12, TB = 256;      // windowed sinc read; its cutoff follows the ratio, so shifting up does not fold back
    static const std::vector<double> tab = [] { std::vector<double> t((size_t) (R * TB + 2)); for (int i = 0; i <= R * TB; ++i) { const double d = (double) i / TB; t[(size_t) i] = (i == 0 ? 1 : std::sin(kPi * d) / (kPi * d)) * (.5 + .5 * std::cos(kPi * d / R)); } return t; }();
    for (int j = 0; j < N; ++j)
    {
        while (m + 1 < fr.size() && fr[m + 1].st + h <= j) ++m;
        const auto [a, b, Ha, Hs] = fr[m]; const double S = b + h + (j - (a + h)) * (double) Hs / Ha, r = std::max(1., (double) Hs / Ha), W = R * r; if (S < 0 || S >= (double) z.size() - 2) continue;
        const int i0 = std::max(0, (int) std::ceil(S - W)), i1 = std::min((int) z.size() - 1, (int) std::floor(S + W)); double s = 0, g = 0; const double inv = TB / r;
        for (int i = i0; i <= i1; ++i) { const double q = std::min(std::abs(i - S) * inv, (double) (R * TB)); const size_t t = (size_t) q; const double k = tab[t] + (tab[t + 1] - tab[t]) * (q - (double) t); s += z[(size_t) i] * k; g += k; } y[(size_t) j] = (float) (std::abs(g) > 1e-6 ? s / g : 0);
    }
    return y;
}
inline void pitchShift(Stereo& s, const Params& p, double fs) { s.l = pitchShift(s.l, p, fs); s.r = pitchShift(s.r, p, fs); }

// ---------- the whole thing
struct Result
{
    Stereo out; size_t hit = 0; double fs = 44100, peak = 0; std::vector<float> spec;      // spec: average spectrum in dB, 2048 bins
    double seconds() const { return (double) out.size() / fs; }
};
inline std::vector<float> spectrum(const Stereo& s)
{
    const int n = 4096, N = (int) s.size(); if (N < n) return {}; const int fr = std::min(48, N / n); std::vector<double> acc((size_t) n / 2); int used = 0; std::vector<std::complex<double>> c((size_t) n);
    for (int k = 0; k < fr; ++k) { const int s0 = (int) ((double) k * (N - n) / std::max(1, fr - 1)); double e = 0; for (int i = 0; i < n; ++i) { const double v = (s.l[(size_t) (s0 + i)] + s.r[(size_t) (s0 + i)]) * .5; e += v * v; c[(size_t) i] = v * (.5 - .5 * std::cos(2 * kPi * i / (n - 1))); } if (e < 1e-9) continue; fft(c); ++used; for (int i = 0; i < n / 2; ++i) acc[(size_t) i] += std::norm(c[(size_t) i]); }
    if (! used) return {}; std::vector<float> o((size_t) n / 2); for (int i = 0; i < n / 2; ++i) o[(size_t) i] = (float) (10 * std::log10(acc[(size_t) i] / used / (n * (double) n / 16) + 1e-12)); return o;
}
inline Result render(const Stereo& src, const Params& p, double fs)
{
    Result R; R.fs = fs; if (src.size() == 0) return R; Stereo x = src; const float gi = (float) db(p.gin); for (auto* c : { &x.l, &x.r }) for (auto& v : *c) v = std::isfinite(v) ? v * gi : 0;
    const double ms = echoMs(p); const bool ec = p.dmix > 0; const size_t extra = ec ? (size_t) std::min(2.5 * fs, ms * fs / 1000 * std::max(1., std::ceil(std::log(.002) / std::log(std::max(.05, p.dfb / 100 + .0001))))) : 0;
    auto doEcho = [&](Stereo& s) { if (ec) s = echo(s, ms, p.dfb / 100, p.dmix / 100, extra, std::clamp(p.etype, 0, 3), fs); }; const char* chain = kOrders[std::clamp(p.order, 0, 5)]; int vi = 0; while (chain[vi] != 'v') ++vi;
    for (int s = 0; s < vi; ++s) { if (chain[s] == 'e') doEcho(x); else colour(x, p, fs); }
    const size_t L = x.size(), gap = (size_t) std::lround(p.gap * fs / 1000); size_t tailS = (size_t) std::lround(p.tail * 1.05 * fs); double tail = p.tail;
    if (p.tsync) { const double pre = kSwellBeats[std::clamp(p.tnote, 0, 6)] * 60 / p.bpm * fs; tailS = (size_t) std::max(.03 * fs, std::round(pre) - (double) gap); tail = std::max(.15, (double) tailS / fs / 1.05); }
    const size_t M = L + tailS; Stereo rv; rv.l.assign(x.l.rbegin(), x.l.rend()); rv.r.assign(x.r.rbegin(), x.r.rend()); Stereo wet = reverb(rv, M, p, tail, fs); run(wet, { biquad(Ft::HP, p.lcut, 0, .707, fs) });
    const double wg = p.wet <= -59.5 ? 0 : db(p.wet) * 1.8, dg = p.dry <= -59.5 ? 0 : db(p.dry), k = p.swell; const size_t N = M + gap, off = M - L + gap; Stereo out, dry; for (auto* c : { &out.l, &out.r, &dry.l, &dry.r }) c->assign(N, 0.f);
    for (size_t t = 0; t < M; ++t)
    {
        const double u = (double) t / (double) M; double g = k > 0 ? std::pow(u, k / 25) : k < 0 ? std::pow(10., -k / 100 * 1.5 * (1 - u)) : 1; g *= wg;      // below zero lifts the early part, up to 30 dB at the very start; no jump at zero
        const double e = std::min({ 1., (double) t / (.003 * fs), (double) (M - 1 - t) / (.002 * fs) }); g *= e;      // the swell never starts or stops with a click
        out.l[t] = (float) (wet.l[M - 1 - t] * g); out.r[t] = (float) (wet.r[M - 1 - t] * g);
    }
    for (size_t i = 0; i < L; ++i) { dry.l[off + i] = (float) (x.l[i] * dg); dry.r[off + i] = (float) (x.r[i] * dg); }
    const bool pOn = pitchActive(p); const auto eq = eqSections(p, fs); if (pOn && p.ptg == 1) pitchShift(out, p, fs); if (pOn && p.ptg == 2) pitchShift(dry, p, fs); if (p.eqtg == 1) run(out, eq); if (p.eqtg == 2) run(dry, eq);
    for (size_t i = 0; i < N; ++i) { out.l[i] += dry.l[i]; out.r[i] += dry.r[i]; }
    for (int s = vi + 1; s < 3; ++s) { if (chain[s] == 'e') doEcho(out); else colour(out, p, fs); } if (pOn && p.ptg == 0) pitchShift(out, p, fs); if (p.eqtg == 0) run(out, eq);
    const double og = db(p.gout); for (auto* c : { &out.l, &out.r }) for (auto& s : *c) { double v = s * og; const double a = std::abs(v); if (a > .9) v = (v < 0 ? -1 : 1) * (.9 + .1 * std::tanh((a - .9) / .1)); s = (float) v; R.peak = std::max(R.peak, std::abs(v)); }
    const size_t fo = std::min(out.size(), (size_t) (.004 * fs)); for (size_t i = 0; i < fo; ++i) { const float g = (float) i / (float) fo; out.l[out.size() - 1 - i] *= g; out.r[out.size() - 1 - i] *= g; }
    R.hit = off; R.spec = spectrum(out); R.out = std::move(out); return R;
}
inline Stereo soloed(const Stereo& s, const Params& p, int b, double fs) { Stereo o = s; const double f = b == 0 ? std::max(30., p.hpf) : b == 1 ? p.p1f : b == 2 ? p.p2f : std::min(16000., p.lpf), q = b == 1 ? p.p1q : b == 2 ? p.p2q : .7; run(o, { biquad(Ft::BP, f, 0, std::max(.5, q), fs) }); return o; }

// ---------- a clean change of sample rate for loaded files
inline Buf resampled(const Buf& x, double from, double to)
{
    if (std::abs(from - to) < .5 || x.empty()) return x; const double r = from / to, c = std::max(1., r); const int R = 24; Buf y((size_t) std::max(1., std::floor((double) x.size() / r)));
    for (size_t j = 0; j < y.size(); ++j) { const double S = (double) j * r; double s = 0, g = 0; for (int i = std::max(0, (int) std::ceil(S - R * c)); i <= std::min((int) x.size() - 1, (int) std::floor(S + R * c)); ++i) { const double d = (i - S) / c * .97, k = (std::abs(d) < 1e-9 ? 1 : std::sin(kPi * d) / (kPi * d)) * (.5 + .5 * std::cos(kPi * (i - S) / c / R)); s += x[(size_t) i] * k; g += k; } y[j] = (float) (S < R * c || S > (double) x.size() - R * c ? s * .97 / c : s / g); }
    return y;
}
// ---------- built-in sounds to try it with
inline Stereo testSound(int kind, double fs)
{
    uint32_t sd = 7; auto rnd = [&] { sd += 0x6D2B79F5u; uint32_t t = (sd ^ (sd >> 15)) * (1 | sd); t = (t + ((t ^ (t >> 7)) * (61 | t))) ^ t; return ((t ^ (t >> 14)) >> 0) / 4294967296.; }; static constexpr double len[6] = { .5, .45, .9, .7, .5, .25 }; kind = std::clamp(kind, 0, 5); const size_t n = (size_t) (fs * len[kind]); Buf a(n); double lp = 0, ph = 0; const double k = 44100 / fs;
    if (kind == 2) { Buf w(n); for (size_t i = 0; i < n; ++i) { const double t = (double) i / fs; ph += 220 * (1 + .004 * std::sin(2 * kPi * 5.5 * t)) / fs; ph -= std::floor(ph); w[i] = (float) (2 * ph - 1); } static constexpr double F[3][2] = { { 800, 90 }, { 1150, 110 }, { 2900, 160 } }; for (auto& f : F) { Buf v = w; run(v, biquad(Ft::BP, f[0], 0, f[0] / f[1], fs)); for (size_t i = 0; i < n; ++i) a[i] += v[i] * (f[0] > 2000 ? .5f : 1.f); } for (size_t i = 0; i < n; ++i) { const double t = (double) i / fs; a[i] *= (float) (std::min(1., t / .04) * std::exp(-std::max(0., t - .35) * 5)); } }
    else for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / fs, w = rnd() * 2 - 1; double v = 0;
        if (kind == 0) { lp += (1 - std::pow(.45, k)) * (w - lp); v = (w - lp * .4) * std::exp(-t * 22) * .8 + std::sin(2 * kPi * 190 * t) * std::exp(-t * 40) * .8; }
        else if (kind == 1) { lp += (1 - std::pow(.3, k)) * (w - lp); double e = 0; for (double s : { 0., .011, .023 }) if (t >= s) e += std::exp(-(t - s) * (s > .02 ? 35 : 150)); v = (w - lp) * e * .7; }
        else if (kind == 3) { for (double f : { 220., 261.63, 329.63 }) for (double d : { -.006, 0., .006 }) v += 2 * std::fmod(f * (1 + d) * t, 1.) - 1; lp += (1 - std::pow(1 - (.04 + .5 * std::exp(-t * 9)), k)) * (v - lp); v = lp * std::exp(-t * 6) * .3; }
        else if (kind == 4) { ph += (45 + 110 * std::exp(-t * 28)) / fs; v = std::sin(2 * kPi * ph) * std::exp(-t * 9); } else { lp += (1 - std::pow(.15, k)) * (w - lp); v = (w - lp) * std::exp(-t * 40); }
        a[i] = (float) v;
    }
    float m = 0; for (float v : a) m = std::max(m, std::abs(v)); for (auto& v : a) v *= .8f / m; const size_t fo = (size_t) (.005 * fs); for (size_t i = 0; i < fo; ++i) a[n - 1 - i] *= (float) i / (float) fo; return { a, a };
}
}
