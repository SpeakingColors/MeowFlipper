// Every control: range, how it reads, and what its info bubble says.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "FlipEngine.h"
namespace ctl
{
using juce::String; using juce::StringArray; enum K { Lin, Log, Fade, Pick };
struct Def { const char *id, *name, *label; K kind; float min, max, def; String (*show)(float); const char* tip; };
inline String hz(float v) { return v >= 1000 ? String(v / 1000, v >= 10000 ? 1 : 2) + "k" : String(juce::roundToInt(v)); }
inline String sgn(float v, int d) { const auto s = String(v, d); return (v > 0 ? "+" : "") + (s == "-0.0" ? String("0.0") : s); }
inline String db(float v) { return sgn(v, 1) + "dB"; } inline String offDb(float v) { return v <= -59.5f ? String("off") : db(v); } inline String pct(float v) { return String(juce::roundToInt(v)) + "%"; } inline String ms(float v) { return String(juce::roundToInt(v)) + "ms"; } inline String q(float v) { return String(v, 2); }
inline const StringArray& list(const String& id)
{
    static const StringArray len { "1/8", "1/4", "1/2", "3/4", "1 bar", "2 bars", "4 bars" }, note { "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1 bar" }, rev { "Hall", "Plate", "Room", "Lexicat Hall", "Shimmer" }, ec { "Digital", "Tape", "Ping-pong", "Analog" }, ord { "Verb > Echo > Color", "Verb > Color > Echo", "Echo > Verb > Color", "Echo > Color > Verb", "Color > Verb > Echo", "Color > Echo > Verb" }, tg { "Both", "Wet only", "Dry only" }, sh { "Bell", "Lo shelf", "Hi shelf" }, sl { "6dB", "12dB", "18dB", "24dB", "36dB", "48dB" }, sy { "Free", "Sync" }, on { "Off", "On" };
    if (id == "tnote") return len; if (id == "dnote") return note; if (id == "rtype") return rev; if (id == "etype") return ec; if (id == "order") return ord; if (id == "ptg" || id == "eqtg") return tg; if (id == "p1t" || id == "p2t") return sh; if (id == "hps" || id == "lps") return sl; if (id == "tsync" || id == "dsync") return sy; return on;
}
inline const std::vector<Def>& all()
{
    static const std::vector<Def> d {
        { "size", "Size", "Size", Lin, 20, 200, 100, pct, "Room size. Larger spreads the swell out and gives a smoother, wider build." },
        { "tsync", "Swell sync", "Sync", Pick, 0, 1, 0, nullptr, "Tempo sync for the views and the swell. Off: seconds, the Tail knob sets the swell length. On: bars and beats from your song, and the Length knob locks the swell to a note length, for example exactly 1 bar before the hit." },
        { "tnote", "Swell length", "Length", Pick, 0, 6, 4, nullptr, "Swell length locked to the tempo of your song: the swell starts exactly this long before your hit." },
        { "pitch", "Pitch", "Pitch", Lin, -3600, 3600, 0, [](float v) { return (v > 0 ? "+" : "") + String(juce::roundToInt(v)) + "ct"; }, "Moves the whole pitch line in cents (100 ct is one semitone, 1200 ct one octave), up to 3 octaves up or down. Hold Shift for single cents." },
        { "ptg", "Pitch target", "Applies to", Pick, 0, 2, 1, nullptr, "Wet only pitches just the swell, your hit stays as it is. Both: the whole result. Dry only: just the hit." },
        { "tail", "Tail", "Tail", Log, .3f, 8, 2.2f, [](float v) { return String(v, 2) + "s"; }, "How long the swell lasts before it lands on the sound. Longer tail, longer rush." },
        { "damp", "Damp", "Damp", Lin, 0, 100, 40, pct, "Darkens the swell. Higher is duller and softer, lower stays bright and airy." },
        { "diff", "Diffusion", "Diff", Lin, 0, 100, 70, pct, "Smears the start of the swell. High is smooth, low is grainier with more echoes inside it." },
        { "lcut", "Lo cut", "Lo cut", Log, 20, 1000, 120, [](float v) { return String(juce::roundToInt(v)) + "Hz"; }, "Removes low end from the swell so the bass stays clean. About 100 to 300 Hz is a good start." },
        { "swell", "Swell", "Swell", Lin, -100, 100, 0, [](float v) { return (v > .5f ? "+" : "") + String(juce::roundToInt(v)); }, "Shape of the build. Negative rises early and fuller, positive rises late and sharper." },
        { "dsync", "Echo sync", "Sync", Pick, 0, 1, 0, nullptr, "Tempo sync for the echo. Off: the time is free, in ms. On: the knob picks a note length locked to your song." },
        { "rtype", "Reverb type", "Reverb type", Pick, 0, 4, 0, nullptr, "Hall: big and smooth. Plate: dense and bright, thick at once, great on snares and vocals. Room: short and punchy. Lexicat Hall: 80s digital style, the tail slowly drifts. Shimmer: rises into a bright octave sparkle." },
        { "etype", "Echo type", "Echo type", Pick, 0, 3, 0, nullptr, "Digital: every repeat identical. Tape: gentle wobble, warm, each repeat darker. Ping-pong: bounces left and right. Analog: dark, soft, slightly smeared." },
        { "order", "Effect order", "Order", Pick, 0, 5, 0, nullptr, "Signal flow: Reverb, Echo and Color in the order shown, left to right. Click for the next of the 6 orders, right click to go back. EQ and Out always come last." },
        { "dtime", "Echo time", "Time", Log, 20, 1000, 250, ms, "Echo time in milliseconds. Click the note button to lock it to your song instead." },
        { "dnote", "Echo note", "Ratio", Pick, 0, 12, 5, nullptr, "Echo time as a note length, locked to the tempo of your song." },
        { "dfb", "Echo repeat", "Repeat", Lin, 0, 90, 35, pct, "How many repeats the echo makes." },
        { "dmix", "Echo mix", "Mix", Lin, 0, 100, 0, pct, "Amount of echo. Zero is off." },
        { "drive", "Drive", "Drive", Lin, 0, 100, 0, pct, "Smooth, even analog style clipping. The level is matched, so more drive is not just louder." },
        { "trans", "Transistor", "Trans", Lin, 0, 100, 0, pct, "Transistor stage: lopsided, with even harmonics and low end weight." },
        { "fuzz", "Fuzz", "Fuzz", Lin, 0, 100, 0, pct, "Thick, smooth fuzz." },
        { "hpon", "High pass on", "HP", Pick, 0, 1, 1, nullptr, "High pass on or off, so you can compare." }, { "p1on", "Peak 1 on", "Peak 1", Pick, 0, 1, 1, nullptr, "Peak 1 on or off, so you can compare." }, { "p2on", "Peak 2 on", "Peak 2", Pick, 0, 1, 1, nullptr, "Peak 2 on or off, so you can compare." }, { "lpon", "Low pass on", "LP", Pick, 0, 1, 1, nullptr, "Low pass on or off, so you can compare." },
        { "p1t", "Peak 1 shape", "Shape", Pick, 0, 2, 0, nullptr, "Peak 1 shape: Bell, Low shelf or High shelf." }, { "p2t", "Peak 2 shape", "Shape", Pick, 0, 2, 0, nullptr, "Peak 2 shape: Bell, Low shelf or High shelf." },
        { "eqtg", "EQ target", "EQ target", Pick, 0, 2, 0, nullptr, "Both: the EQ shapes the whole result. Wet only: just the swell, your hit stays untouched. Dry only: just the hit." },
        { "hpf", "High pass", "HP", Log, 20, 2000, 20, [](float v) { return v <= 21 ? String("off") : hz(v); }, "High pass filter. The lowest setting is off." }, { "hps", "High pass slope", "Slope", Pick, 0, 5, 1, nullptr, "High pass slope in dB per octave." },
        { "p1f", "Peak 1 frequency", "P1 freq", Log, 60, 8000, 250, hz, "Peak 1 centre frequency." }, { "p1q", "Peak 1 Q", "P1 Q", Log, .3f, 10, 1, q, "Peak 1 width. Low is broad, high is narrow. On a shelf it sets how sharp the corner is." }, { "p1g", "Peak 1 gain", "P1 gain", Lin, -15, 15, 0, db, "Peak 1 boost or cut." },
        { "p2f", "Peak 2 frequency", "P2 freq", Log, 200, 16000, 3000, hz, "Peak 2 centre frequency." }, { "p2q", "Peak 2 Q", "P2 Q", Log, .3f, 10, 1, q, "Peak 2 width. Low is broad, high is narrow." }, { "p2g", "Peak 2 gain", "P2 gain", Lin, -15, 15, 0, db, "Peak 2 boost or cut." },
        { "lpf", "Low pass", "LP", Log, 1000, 20000, 20000, [](float v) { return v >= 19900 ? String("off") : hz(v); }, "Low pass filter. The highest setting is off." }, { "lps", "Low pass slope", "Slope", Pick, 0, 5, 1, nullptr, "Low pass slope in dB per octave." },
        { "gin", "In", "In", Fade, -24, 12, 0, db, "Level into the reverb. It also turns the hit up or down." }, { "gap", "Gap", "Gap", Lin, 0, 300, 0, ms, "Short silence between the top of the swell and your sound. A small gap makes the hit stand out." },
        { "wet", "Wet", "Wet", Fade, -60, 12, 0, offDb, "Level of the reverse reverb swell. Turn it fully down for off." }, { "dry", "Dry", "Dry", Fade, -60, 12, 0, offDb, "Level of the original sound inside the result. Turn it fully down to get the swell alone." }, { "gout", "Out", "Out", Fade, -24, 12, 0, db, "Level of the finished result." } };
    return d;
}
inline const Def& of(const String& id) { for (auto& d : all()) if (id == d.id) return d; jassertfalse; return all()[0]; }
inline float toNorm(const Def& d, float v) { return d.kind == Fade ? (v >= 0 ? .75f + .25f * v / d.max : .75f * std::sqrt(juce::jmax(0.f, 1 - v / d.min))) : d.kind == Log ? std::log(v / d.min) / std::log(d.max / d.min) : (v - d.min) / (d.max - d.min); }
inline float fromNorm(const Def& d, float n) { return d.kind == Fade ? (n >= .75f ? (n - .75f) / .25f * d.max : d.min * (1 - n / .75f * (n / .75f))) : d.kind == Log ? d.min * std::pow(d.max / d.min, n) : d.min + n * (d.max - d.min); }
}
