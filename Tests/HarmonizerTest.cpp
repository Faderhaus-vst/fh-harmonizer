// Messprogramm für FH Harmonizer - prüft die DSP-Klasse direkt (ohne Host).
#define FH_KEYLINK_MAPPING_NAME L"Local\\FaderhausKeyLink_harmonizer_test"
#include "HarmonizerDsp.h"
#include "FhKeyLink.h"
#include "PbTest.h"

using namespace juce;

namespace
{
    constexpr double sr = 48000.0;
    constexpr int block = 512;

    void run (HarmonizerDsp& dsp, pbtest::Buffer& io, const MidiBuffer& midi, const HarmonizerDsp::Settings& s)
    {
        for (int start = 0; start < io.getNumSamples(); start += block)
        {
            const int len = jmin (block, io.getNumSamples() - start);
            AudioBuffer<float> view (io.getArrayOfWritePointers(), io.getNumChannels(), start, len);
            MidiBuffer empty;
            dsp.process (view, start == 0 ? &midi : &empty, s);
        }
    }

    float hz (int note) { return (float) (440.0 * std::pow (2.0, (note - 69) / 12.0)); }

    /** Stimmähnlicher Ton: Grundton + Obertöne. */
    pbtest::Buffer voiceTone (int note, double seconds)
    {
        auto b = pbtest::silence (seconds, sr);
        const double f = hz (note);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float v = 0.0f;
            for (int h = 1; h <= 6; ++h)
                v += (0.3f / (float) h) * (float) std::sin (MathConstants<double>::twoPi * f * h * i / sr);
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
        return b;
    }

    /** Ist note im Ausgang deutlich stärker als seine Halbton-Nachbarn? */
    bool hasNote (const pbtest::Buffer& b, int note, int start, float& db)
    {
        const float on = pbtest::magnitudeAt (b, hz (note), sr, 0, start) + pbtest::magnitudeAt (b, hz (note), sr, 1, start);
        const float lo = pbtest::magnitudeAt (b, hz (note - 1), sr, 0, start) + pbtest::magnitudeAt (b, hz (note - 1), sr, 1, start);
        const float hi = pbtest::magnitudeAt (b, hz (note + 1), sr, 0, start) + pbtest::magnitudeAt (b, hz (note + 1), sr, 1, start);
        db = pbtest::toDb (on / jmax (1.0e-9f, jmax (lo, hi)));
        return on > 4.0f * jmax (lo, hi);
    }

    HarmonizerDsp::Settings oneVoice (int interval, int key, int scale)
    {
        HarmonizerDsp::Settings s;
        s.key = key; s.scale = scale; s.voices = 1;
        s.interval = { interval, 0, 0, 0 };
        s.levelDb = { 0.0f, 0.0f, 0.0f, 0.0f };
        s.pan = { 0.0f, 0.0f, 0.0f, 0.0f };
        s.humanize = 0.0f;
        s.lead = false;
        return s;
    }
}

int main()
{
    pbtest::Report r ("FH Harmonizer");
    const int start = (int) (0.4 * sr);

    //--- 1. Skalenlogik ----------------------------------------------------------------------
    {
        // C-Dur: A3 (57) + Terz = C4, + Quinte = E4; A-Dur: A3 + Terz = C#4; Pentatonik: nächster Skalenton
        r.check (HarmonizerDsp::harmonyNote (57, 6, 0, 1) == 60, "C-Dur: Terz über A3 = C4");
        r.check (HarmonizerDsp::harmonyNote (57, 8, 0, 1) == 64, "C-Dur: Quinte über A3 = E4");
        r.check (HarmonizerDsp::harmonyNote (57, 6, 9, 1) == 61, "A-Dur: Terz über A3 = C#4 (skalengerecht)");
        r.check (HarmonizerDsp::harmonyNote (59, 8, 0, 1) == 65, "C-Dur: Quinte über H3 = F4 (verminderte Quinte, leitereigen)");
        r.check (HarmonizerDsp::harmonyNote (60, 0, 0, 1) == 48 && HarmonizerDsp::harmonyNote (60, 10, 0, 1) == 72, "Oktaven: C4 -> C3 / C5");
        r.check (HarmonizerDsp::harmonyNote (57, 6, 9, 5) == 60, "A-Moll-Pentatonik: Terz über A3 = C4");
        r.check (HarmonizerDsp::snap (61.2, -1, 0, 1) == 60 || HarmonizerDsp::snap (61.2, -1, 0, 1) == 62, "Fangen: C#4 in C-Dur landet auf C4 oder D4");
        r.check (HarmonizerDsp::snap (60.6, 60, 0, 1) == 60, "Hysterese: leicht zu hoch gesungenes C4 bleibt C4");
    }

    //--- 2. Terz und Quinte im Ausgang -----------------------------------------------------
    {
        float db = 0.0f;
        HarmonizerDsp dsp;
        dsp.prepare (sr, block, 2);
        auto x = voiceTone (57, 1.2);
        run (dsp, x, {}, oneVoice (6, 0, 1));
        const bool c4 = hasNote (x, 60, start, db);
        r.check (c4, "A3 gesungen, C-Dur, Terz: C4 klingt (" + pbtest::fmt (db, 1) + " dB über den Nachbarn)");

        HarmonizerDsp dspA;
        dspA.prepare (sr, block, 2);
        auto y = voiceTone (57, 1.2);
        run (dspA, y, {}, oneVoice (6, 9, 1));
        const bool cs4 = hasNote (y, 61, start, db);
        r.check (cs4, "A3 gesungen, A-Dur, Terz: C#4 klingt (" + pbtest::fmt (db, 1) + " dB)");

        HarmonizerDsp dsp5;
        dsp5.prepare (sr, block, 2);
        auto z = voiceTone (57, 1.2);
        run (dsp5, z, {}, oneVoice (8, 0, 1));
        const bool e4 = hasNote (z, 64, start, db);
        r.check (e4, "A3 gesungen, Quinte: E4 klingt (" + pbtest::fmt (db, 1) + " dB)");
    }

    //--- 3. Tonart per FH Key Link (Test-Speicherblock, nicht der echte der DAW) ------------
    {
        fh::keylink::publish (9, fh::keylink::major, 0.0f, 0.9f, "Test");
        fh::keylink::KeyState k;
        const bool got = fh::keylink::read (k);
        r.check (got && k.key == 9 && k.scale == fh::keylink::major, "Key Link: A-Dur veröffentlicht und gelesen");
        HarmonizerDsp dsp;
        dsp.prepare (sr, block, 2);
        auto x = voiceTone (57, 1.2);
        float db = 0.0f;
        run (dsp, x, {}, oneVoice (6, (int) k.key, (int) k.scale));
        const bool linked = hasNote (x, 61, start, db);
        r.check (linked, "Tonart aus Key Link: Terz über A3 = C#4 (" + pbtest::fmt (db, 1) + " dB)");
    }

    //--- 4. MIDI-Modus --------------------------------------------------------------------
    {
        HarmonizerDsp dsp;
        dsp.prepare (sr, block, 2);
        auto s = oneVoice (6, 0, 1);
        s.midi = true;
        s.voices = 2;
        MidiBuffer m;
        m.addEvent (MidiMessage::noteOn (1, 64, 0.8f), 0);
        m.addEvent (MidiMessage::noteOn (1, 67, 0.8f), 0);
        auto x = voiceTone (57, 1.2);
        run (dsp, x, m, s);
        float d1 = 0.0f, d2 = 0.0f;
        const bool ok = hasNote (x, 64, start, d1) && hasNote (x, 67, start, d2);
        r.check (ok, "MIDI-Modus: gehaltene E4 + G4 erklingen (" + pbtest::fmt (d1, 1) + " / " + pbtest::fmt (d2, 1) + " dB)");
        float dummy = 0.0f;
        r.check (! hasNote (x, 60, start, dummy), "MIDI-Modus: die Skalen-Terz (C4) erklingt nicht");

        HarmonizerDsp none;
        none.prepare (sr, block, 2);
        auto y = voiceTone (57, 0.8);
        run (none, y, {}, s);
        r.check (pbtest::peak (y, start) < 1.0e-4f, "MIDI-Modus ohne Noten und ohne Hauptstimme: still");
    }

    //--- 5. Hauptstimme, Latenz, Mix ------------------------------------------------------
    {
        HarmonizerDsp dsp;
        dsp.prepare (sr, block, 2);
        auto s = oneVoice (6, 0, 1);
        s.lead = true;
        s.mix = 0.0f;
        auto x = pbtest::noise (0.5, sr, 0.5f);
        const auto ref = x;
        run (dsp, x, {}, s);
        const int lat = dsp.getLatencySamples();
        float diff = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = lat; i < x.getNumSamples(); ++i)
                diff = jmax (diff, std::abs (x.getSample (ch, i) - ref.getSample (ch, i - lat)));
        r.check (lat == (int) std::round (0.025 * sr), "Latenz 25 ms (" + String (lat) + " Samples)");
        r.check (diff == 0.0f, "Harmonie 0 %: Ausgang = Eingang, um die Latenz verzögert (Abweichung " + pbtest::fmt (diff, 9) + ")");
    }

    //--- 6. keine NaN, Stille --------------------------------------------------------------
    {
        bool finite = true;
        for (int scale = 0; scale < 10; ++scale)
        {
            HarmonizerDsp dsp;
            dsp.prepare (sr, block, 2);
            HarmonizerDsp::Settings s;
            s.scale = scale; s.key = scale; s.voices = 4; s.humanize = 1.0f; s.formantKeep = (float) scale / 9.0f;
            s.interval = { 0, 3, 7, 10 };
            s.outputDb = 12.0f;
            auto x = pbtest::noise (0.3, sr, 1.0f, 2, scale + 1);
            run (dsp, x, {}, s);
            auto y = voiceTone (40 + scale * 4, 0.3);
            run (dsp, y, {}, s);
            finite = finite && pbtest::allFinite (x) && pbtest::allFinite (y);
        }
        r.check (finite, "keine NaN/Inf: alle 10 Skalen, 4 Stimmen, Humanize 100 %, Rauschen und Töne E2-F5");

        HarmonizerDsp dsp;
        dsp.prepare (sr, block, 2);
        auto x = pbtest::silence (0.5, sr);
        run (dsp, x, {}, HarmonizerDsp::Settings {});
        r.check (pbtest::peak (x) < 1.0e-6f, "Stille bleibt still");
    }

    return r.finish();
}
