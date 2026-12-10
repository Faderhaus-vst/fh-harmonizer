#include "HarmonizerEditor.h"

using namespace juce;
using namespace fx;

namespace
{
    void setPalette()
    {
        palette().a = { Colour (0xff9B7BFF), Colour (0xff7650EE), Colour (0xff6A44E6) };
        palette().b = { Colour (0xffC9B8FF), Colour (0xff7650EE), Colour (0xff6A44E6) };
    }

    const Tri voiceTri[4] {
        { Colour (0xffFFC857), Colour (0xffB37800), Colour (0xff8F6000) },
        { Colour (0xff4FD8FF), Colour (0xff008FB8), Colour (0xff007394) },
        { Colour (0xffFF6FAE), Colour (0xffDB1A6E), Colour (0xffC8125F) },
        { Colour (0xff5EF2B0), Colour (0xff0C9659), Colour (0xff0A7A48) } };

    constexpr float SX = 16, SY = 60, SW = 624, SH = 300, CX = 652, CW = 292;
    constexpr int LO = 45, HI = 73;
    constexpr float KX = SX + 10, KW = 30, RX = KX + KW + 2, RW = SX + SW - 54 - RX, RT = SY + 34, RB = SY + SH - 10;
    constexpr float RH = (RB - RT) / (float) (HI - LO);
    float noteY (float m) { return RB - (m - (float) LO + .5f) * RH; }

    constexpr int historyLen = 150;   // 5 s bei 30 Hz
}

//==============================================================================
class HarmonizerPage : public Page
{
public:
    explicit HarmonizerPage (HarmonizerProcessor& p) : proc (p), presets (p), bypass (p.params)
    {
        auto& st = p.params;
        demo = SystemStats::getEnvironmentVariable ("FH_SNAPSHOT", {}).isNotEmpty();
        setPalette();
        if (demo) setupDemo();

        key = add (std::make_unique<Dropdown> (st, "key", "param.key"));
        key->itemText = [] (int i) { return noteName (60 + i).dropLastCharacters (1); };
        scale = add (std::make_unique<Dropdown> (st, "scale", "param.scale"));
        sync = add (std::make_unique<Lamp> (st, "keySync", "ui.sync"));
        midi = add (std::make_unique<Lamp> (st, "midi", "ui.midiMode"));
        voices = add (std::make_unique<Pills> (st, "voices", StringArray { "1", "2", "3", "4" }, std::vector<float> { 1, 2, 3, 4 }));
        voices->translate = false;
        voices->minW = 30;

        humanize = add (std::make_unique<Knob> (st, "humanize", "param.humanize", 44.0f));
        formant = add (std::make_unique<Knob> (st, "formant", "param.formant", 44.0f));
        width = add (std::make_unique<Knob> (st, "width", "param.width", 44.0f));
        for (auto* k : { humanize, formant, width }) k->format = [] (float v) { return pct (v * 100); };
        harmony = add (std::make_unique<Ring> (st, "mix", "param.mix"));
        harmony->format = [] (float v) { return pct (v * 100); };
        harmony->activity = [this] { return outMeter.value; };
        output = add (std::make_unique<Knob> (st, "output", "param.output", 44.0f, true));
        output->format = [] (float v) { return db (v); };
        lead = add (std::make_unique<Lamp> (st, "lead", "ui.lead"));

        for (int v = 0; v < 4; ++v)
        {
            auto& c = cards[(size_t) v];
            c.interval = add (std::make_unique<Dropdown> (st, HarmonizerProcessor::vid ("iv", v), String()));
            c.interval->h = 28;
            c.interval->fixedW = 130;
            c.interval->valueSize = 13;
            c.interval->isActive = [this] { return proc.param ("midi") < 0.5f; };
            c.level = add (std::make_unique<ArcSlider> (st, HarmonizerProcessor::vid ("lvl", v), "ui.level", 64.0f));
            c.level->format = [] (float x) { return db (x); };
            c.level->colour = voiceTri[v];
            c.pan = add (std::make_unique<ArcSlider> (st, HarmonizerProcessor::vid ("pan", v), "ui.pan", 64.0f, true));
            c.pan->format = [] (float x) { const int n = roundToInt (x); return n == 0 ? String ("C") : (n < 0 ? "L" : "R") + String (std::abs (n)); };
            c.pan->colour = voiceTri[v];
        }

        addAndMakeVisible (presets);
        addAndMakeVisible (bypass);
        layout();
    }

    void layout()
    {
        key->place (CX, 90);
        scale->fixedW = CW - key->width() - 8;
        scale->place (CX + key->width() + 8, 90);
        sync->place (CX, 134);
        midi->place (CX, 168);
        voices->place (CX + tw (T ("param.voices"), 10.5f, 700, .13f, true) + 12, 206);
        humanize->place (CX + 46, 302);
        formant->place (CX + 146, 302);
        width->place (CX + 246, 302);
        harmony->place (CX + 62, 462);
        output->place (CX + 176, 462);
        lead->place (CX + 176 - lead->width() / 2, 532);
        for (int v = 0; v < 4; ++v)
        {
            const float x = 16 + v * 158.0f, y = 372;
            auto& c = cards[(size_t) v];
            c.interval->place (x + 10, y + 36);
            c.level->place (x + 6, y + 118);
            c.pan->place (x + 80, y + 118);
        }
    }

    void refresh() override
    {
        setPalette();
        const auto& d = proc.getDsp();
        inMeter.push (demo ? 0.4f : proc.getAndResetInputPeak());
        outMeter.push (demo ? 0.6f : proc.getAndResetOutputPeak());
        const int active = roundToInt (proc.param ("voices"));
        for (int v = 0; v < 4; ++v)
        {
            const bool on = v < active;
            auto& c = cards[(size_t) v];
            c.interval->setVisible (on);
            c.level->setVisible (on);
            c.pan->setVisible (on);
        }
        if (! demo)
        {
            Sample s;
            s.lead = d.getSungPitch();
            for (int v = 0; v < 4; ++v) s.voice[(size_t) v] = v < active ? d.getVoicePitch (v) : 0.0f;
            history[(size_t) histPos] = s;
            histPos = (histPos + 1) % historyLen;
            quietFrames = s.lead > 0.0f ? 0 : quietFrames + 1;
        }
        const bool midiMode = proc.param ("midi") > 0.5f;
        const int held = demo ? 0 : d.getHeldNoteCount();
        voiceHold.push (demo || inMeter.value > 0.0f);
        midiHold.push (held > 0);
        emptySing.push (! demo && ! midiMode && quietFrames > 150, 0);
        emptyMidi.push (! demo && midiMode && held == 0);
        layout();
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& t = tok();
        const String latency = num (proc.getLatencySamples() * 1000.0 / jmax (1.0, proc.getProcessingSampleRate() > 0 ? proc.getProcessingSampleRate() : 48000.0), 1) + " ms";
        paintHeader (g, "Harmonizer", bypass.bypassed() ? 0.0f : outMeter.value, latency);
        paintRoll (g);

        groupHead (g, CX, 78, CW, T ("param.key"));
        const String status = demo ? T ("ui.fromKeyFinder") + " A " + T ("choice.scale.minor") : proc.syncText();
        if (status.isNotEmpty())
            text (g, status, CX + sync->width() + 10, 150, 12, 600, t.muted);
        fx::label (g, CX, 222, T ("param.voices"));
        groupHead (g, CX, 262, CW, T ("ui.choir"));

        paintCards (g);
        paintFooter (g, { { "voice", voiceHold.on() }, { "midi", midiHold.on() } }, T ("ui.hint"), inMeter.value, outMeter.value);
    }

    void paintOverChildren (Graphics& g) override
    {
        if (bypass.bypassed())
        {
            g.setColour (tok().bgBottom.withAlpha (0.6f));
            g.fillRect (0, 50, 960, 520);
        }
    }

    void mouseDown (const MouseEvent& e) override
    {
        // Klick auf eine ausgeschaltete Karte: Voices auf diese Zahl
        const int active = roundToInt (proc.param ("voices"));
        for (int v = active; v < 4; ++v)
            if (Rectangle<float> (16 + v * 158.0f, 372, 150, 186).contains (e.position))
                if (auto* p = proc.params.getParameter ("voices"))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->convertTo0to1 ((float) (v + 1)));
                    p->endChangeGesture();
                }
    }

private:
    struct Sample { float lead = 0.0f; std::array<float, 4> voice {}; };
    struct Card { Dropdown* interval = nullptr; ArcSlider *level = nullptr, *pan = nullptr; };

    template <typename C> C* add (std::unique_ptr<C> c) { addAndMakeVisible (*c); auto* raw = c.get(); owned.emplace_back (std::move (c)); return raw; }

    void setupDemo()
    {
        // Vorschaubild wie im Mockup: A-Moll, Sync an, 3 Stimmen (Terz auf, Quinte auf, Oktave ab)
        auto set = [this] (const String& id, float v)
        {
            if (auto* p = proc.params.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
        };
        proc.presets().loadFactory (0);   // Pop Thirds
        set ("key", 9); set ("scale", 2); set ("keySync", 1); set ("voices", 3);
        set ("iv1", 6); set ("iv2", 8); set ("iv3", 0); set ("lvl3", -6); set ("pan3", -20);
        proc.presets().stateRestored();
        const float mel[][3] { { 0, .5f, 57 }, { .55f, 1.1f, 60 }, { 1.15f, 1.6f, 59 }, { 1.62f, 2.3f, 57 }, { 2.6f, 3.1f, 64 },
                               { 3.12f, 3.7f, 62 }, { 3.75f, 4.4f, 60 }, { 4.45f, 5.0f, 64 } };
        for (int i = 0; i < historyLen; ++i)
        {
            const float tt = 5.0f * (float) i / (float) (historyLen - 1);
            Sample s;
            for (auto& m : mel)
                if (tt >= m[0] && tt <= m[1])
                {
                    const int sung = (int) m[2];
                    const float vib = .09f * std::sin (tt * 32.0f) * jlimit (0.0f, 1.0f, (tt - m[0] - .12f) * 4.0f);
                    s.lead = (float) sung + vib;
                    const int ivs[] { 6, 8, 0 };
                    for (int v = 0; v < 3; ++v)
                        s.voice[(size_t) v] = (float) HarmonizerDsp::harmonyNote (sung, ivs[v], 9, 2) + vib;
                }
            history[(size_t) i] = s;
        }
        histPos = 0;
    }

    void paintRoll (Graphics& g)
    {
        const auto& t = tok();
        stage (g, { SX, SY, SW, SH }, T ("ui.roll"), false);
        const int active = roundToInt (proc.param ("voices"));
        float lx = SX + 14 + tw (T ("ui.roll"), 10.5f, 700, .16f, true) + 16;
        for (int i = -1; i < active; ++i)
        {
            const Colour c = i < 0 ? t.text : voiceTri[i].surface();
            const String s = i < 0 ? T ("ui.lgLead") : String (i + 1);
            g.setColour (c);
            g.fillRoundedRectangle (lx, SY + 13, 12, 3, 1.5f);
            text (g, s, lx + 16, SY + 19.5f, 12, 600, t.muted);
            lx += 16 + tw (s, 12, 600) + 14;
        }
        const int keyIdx = roundToInt (proc.param ("key")), sc = roundToInt (proc.param ("scale"));
        const int mask = HarmonizerDsp::scaleMask (keyIdx, sc);
        for (int m = LO; m < HI; ++m)
        {
            const float y = RB - (m - LO + 1) * RH;
            const int pc = m % 12;
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            if ((mask >> pc) & 1)
            {
                g.setColour (t.dark ? Colour (0x09ffffff) : Colour (0x0914181e));
                g.fillRect (RX, y, RW, RH);
            }
            if (pc == keyIdx)
            {
                g.setColour (A (t.dark ? .07f : .06f));
                g.fillRect (RX, y, RW, RH);
            }
            g.setColour (black ? t.keyBlack : t.key.withMultipliedAlpha (t.dark ? .85f : 1.0f));
            g.fillRoundedRectangle (KX, y + .5f, KW, RH - 1, 2);
            if (! black) { g.setColour (t.line2); g.drawRoundedRectangle (KX, y + .5f, KW, RH - 1, 2, .5f); }
            if (pc == 0)
            {
                g.setColour (t.line);
                g.fillRect (RX, y + RH, RW, 1.0f);
                text (g, "C" + String (m / 12 - 1), KX + KW - 3, y + RH - 1.8f, 7.5f, 700, Colour (0xff5A6068), Anchor::end);
            }
        }
        for (int s = 1; s < 5; ++s)
        {
            Path l, dl;
            l.startNewSubPath (RX + RW * s / 5, RT);
            l.lineTo (RX + RW * s / 5, RB);
            const float d[] { 2.0f, 4.0f };
            PathStrokeType (1.0f).createDashedStroke (dl, l, d, 2);
            g.setColour (t.grid);
            g.fillPath (dl);
        }
        // Linien: Stimmen (Lichtsaum + Linie), dann Hauptstimme
        auto linePath = [&] (std::function<float (const Sample&)> get)
        {
            Path p;
            bool open = false;
            for (int i = 0; i < historyLen; ++i)
            {
                const auto& s = history[(size_t) ((histPos + i) % historyLen)];
                const float v = get (s);
                const float x = RX + RW * (float) i / (float) (historyLen - 1);
                if (v <= 0.0f) { open = false; continue; }
                const float y = jlimit (RT, RB, noteY (v));
                if (! open) { p.startNewSubPath (x, y); open = true; } else p.lineTo (x, y);
            }
            return p;
        };
        {
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (Rectangle<float> (RX, RT - 6, RW + 6, RB - RT + 12).toNearestInt());
            for (int v = active - 1; v >= 0; --v)
            {
                const auto p = linePath ([v] (const Sample& s) { return s.voice[(size_t) v]; });
                g.setColour (voiceTri[v].surface().withAlpha (.22f));
                g.strokePath (p, PathStrokeType (9, PathStrokeType::curved, PathStrokeType::rounded));
                g.setColour (voiceTri[v].surface());
                g.strokePath (p, PathStrokeType (3, PathStrokeType::curved, PathStrokeType::rounded));
            }
            g.setColour (t.text);
            g.strokePath (linePath ([] (const Sample& s) { return s.lead; }), PathStrokeType (3.2f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (t.line2);
        g.fillRect (RX + RW, RT, 1.0f, RB - RT);
        const auto& last = history[(size_t) ((histPos + historyLen - 1) % historyLen)];
        auto edge = [&] (float m, Colour c, Colour tc)
        {
            if (m <= 0.0f) return;
            const float y = jlimit (RT, RB, noteY (m));
            g.setColour (c);
            g.fillEllipse (RX + RW - 4, y - 4, 8, 8);
            chip (g, RX + RW + 8, y - 9, noteName (m), Anchor::start, 18, 11, c, t.dark ? c : tc);
        };
        edge (last.lead, t.text, t.text);
        for (int v = 0; v < active; ++v) edge (last.voice[(size_t) v], voiceTri[v].surface(), voiceTri[v].lightText);

        emptyState (g, { 70, 94, 560, 256 }, 340, 222, "mic", T ("ui.eSingTitle"), T ("ui.eSingSub"), emptySing.alpha);
        emptyState (g, { 70, 94, 560, 256 }, 340, 222, "midi", T ("ui.eMidiTitle"), T ("ui.eMidiSub"), emptyMidi.alpha);
    }

    void paintCards (Graphics& g)
    {
        const auto& t = tok();
        const int active = roundToInt (proc.param ("voices"));
        const bool midiMode = proc.param ("midi") > 0.5f;
        const auto& last = history[(size_t) ((histPos + historyLen - 1) % historyLen)];
        for (int i = 0; i < 4; ++i)
        {
            const float x = 16 + i * 158.0f, y = 372, w = 150, h = 186;
            const Colour c = voiceTri[i].surface(), ct = voiceTri[i].ink();
            const String title = T ("ui.voice") + " " + String (i + 1);
            if (i >= active)
            {
                Path r, dr;
                r.addRoundedRectangle (x + .5f, y + .5f, w - 1, h - 1, 10);
                const float d[] { 4.0f, 4.0f };
                PathStrokeType (1.0f).createDashedStroke (dr, r, d, 2);
                g.setColour (t.line2);
                g.fillPath (dr);
                g.setColour (t.faint);
                g.drawEllipse (x + 14, y + 16, 8, 8, 1.2f);
                text (g, title, x + 30, y + 24, 10.5f, 700, t.faint, Anchor::start, .14f, true);
                text (g, T ("ui.off"), x + w / 2, y + 92, 24, 700, t.faint, Anchor::middle);
                text (g, T ("ui.offHint").replace ("{0}", String (i + 1)), x + w / 2, y + 114, 12, 400, t.faint, Anchor::middle);
                continue;
            }
            g.setColour (t.panel);
            g.fillRoundedRectangle (x, y, w, h, 10);
            g.setColour (t.line2);
            g.drawRoundedRectangle (x + .5f, y + .5f, w - 1, h - 1, 10, 1.0f);
            g.setColour (c.withAlpha (.9f));
            g.fillRoundedRectangle (x + 1, y + 1, w - 2, 3, 1.5f);
            g.setColour (c);
            g.fillEllipse (x + 14, y + 16, 8, 8);
            text (g, title, x + 30, y + 24, 10.5f, 700, t.muted, Anchor::start, .14f, true);
            const float pv = last.voice[(size_t) i];
            if (midiMode && pv <= 0.0f)
            {
                text (g, String::fromUTF8 ("\xe2\x80\x93"), x + w / 2, y + 104, 30, 700, ct, Anchor::middle);
                text (g, T ("ui.midiNote"), x + w / 2, y + 116, 11, 400, t.muted, Anchor::middle);
            }
            else
                text (g, pv > 0.0f ? noteName (pv) : String::fromUTF8 ("\xe2\x80\x93"), x + w / 2, y + 104, 30, 700, ct, Anchor::middle);
        }
    }

    HarmonizerProcessor& proc;
    bool demo = false;
    PresetBar presets;
    Bypass bypass;
    std::vector<std::unique_ptr<Component>> owned;
    Dropdown *key = nullptr, *scale = nullptr;
    Lamp *sync = nullptr, *midi = nullptr, *lead = nullptr;
    Pills* voices = nullptr;
    Knob *humanize = nullptr, *formant = nullptr, *width = nullptr, *output = nullptr;
    Ring* harmony = nullptr;
    std::array<Card, 4> cards;

    std::array<Sample, historyLen> history {};
    int histPos = 0, quietFrames = 0;
    Meter inMeter, outMeter;
    Hold voiceHold, midiHold;
    EmptyFade emptySing, emptyMidi;
};

AudioProcessorEditor* HarmonizerProcessor::createEditor() { return new Editor (*this, std::make_unique<HarmonizerPage> (*this)); }
