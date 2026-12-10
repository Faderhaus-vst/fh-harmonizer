#include "HarmonizerDsp.h"

using namespace juce;

const std::array<HarmonizerDsp::Interval, 11>& HarmonizerDsp::intervals()
{
    static const std::array<Interval, 11> t { {
        { "choice.iv.octDown", -7, -12 }, { "choice.iv.sixthDown", -5, -8 }, { "choice.iv.fifthDown", -4, -7 },
        { "choice.iv.fourthDown", -3, -5 }, { "choice.iv.thirdDown", -2, -4 }, { "choice.iv.unison", 0, 0 },
        { "choice.iv.thirdUp", 2, 4 }, { "choice.iv.fourthUp", 3, 5 }, { "choice.iv.fifthUp", 4, 7 },
        { "choice.iv.sixthUp", 5, 9 }, { "choice.iv.octUp", 7, 12 } } };
    return t;
}

int HarmonizerDsp::scaleMask (int key, int scale)
{
    static constexpr int rel[] = {
        0xFFF,
        (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 11),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 11),
        (1 << 0) | (1 << 2) | (1 << 4) | (1 << 7) | (1 << 9),
        (1 << 0) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 10),
        (1 << 0) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
        (1 << 0) | (1 << 1) | (1 << 3) | (1 << 5) | (1 << 7) | (1 << 8) | (1 << 10),
        (1 << 0) | (1 << 2) | (1 << 4) | (1 << 5) | (1 << 7) | (1 << 9) | (1 << 10),
    };
    const int r = rel[jlimit (0, 9, scale)];
    key = ((key % 12) + 12) % 12;
    return ((r << key) | (r >> (12 - key))) & 0xFFF;
}

namespace
{
    bool inScale (int note, int mask) { return (mask >> (((note % 12) + 12) % 12)) & 1; }
    int popcount12 (int m) { int c = 0; for (int i = 0; i < 12; ++i) c += (m >> i) & 1; return c; }
}

int HarmonizerDsp::snap (double pitch, int previous, int key, int scale)
{
    const int mask = scaleMask (key, scale);
    if (previous >= 0 && inScale (previous, mask) && std::abs (pitch - previous) < 0.7)
        return previous;
    const int base = (int) std::round (pitch);
    for (int d = 0; d <= 6; ++d)
    {
        // näher liegender zuerst
        const int a = base + d, b = base - d;
        const bool ia = inScale (a, mask), ib = inScale (b, mask);
        if (ia && ib) return std::abs (pitch - a) <= std::abs (pitch - b) ? a : b;
        if (ia) return a;
        if (ib) return b;
    }
    return base;
}

int HarmonizerDsp::harmonyNote (int s, int intervalIndex, int key, int scale)
{
    const auto& iv = intervals()[(size_t) jlimit (0, (int) intervals().size() - 1, intervalIndex)];
    const int mask = scaleMask (key, scale);
    if (std::abs (iv.semis) == 12 || iv.semis == 0)
        return s + iv.semis;

    if (popcount12 (mask) == 7 && inScale (s, mask))
    {
        // Skalenstufen zählen
        int n = s, steps = iv.steps;
        while (steps != 0)
        {
            n += steps > 0 ? 1 : -1;
            if (inScale (n, mask))
                steps += steps > 0 ? -1 : 1;
        }
        return n;
    }
    // andere Skalen: nächster Skalenton zum chromatischen Intervall, bei Gleichstand das kleinere Intervall
    // (A-Moll-Pentatonik: Terz über A = C, nicht D)
    const int t = s + iv.semis;
    for (int d = 0; d <= 6; ++d)
    {
        const int outward = iv.semis > 0 ? t + d : t - d, inward = iv.semis > 0 ? t - d : t + d;
        if (inScale (inward, mask) && inward != s) return inward;
        if (inScale (outward, mask)) return outward;
    }
    return t;
}

void HarmonizerDsp::prepare (double sampleRate, int, int)
{
    sr = sampleRate;
    engine.prepare (sampleRate, maxVoices);
    dryL.assign ((size_t) engine.getLatency() + 1, 0.0f);
    dryR.assign ((size_t) engine.getLatency() + 1, 0.0f);
    mixSmooth.reset (sr, 0.03);
    outSmooth.reset (sr, 0.03);
    leadSmooth.reset (sr, 0.03);
    for (auto& g : gainL) g.reset (sr, 0.03);
    for (auto& g : gainR) g.reset (sr, 0.03);
    reset();
}

void HarmonizerDsp::reset()
{
    engine.reset();
    std::fill (dryL.begin(), dryL.end(), 0.0f);
    std::fill (dryR.begin(), dryR.end(), 0.0f);
    dryPos = 0;
    heldVel.fill (0);
    snapped = -1;
    for (int v = 0; v < maxVoices; ++v) drift[v] = driftTarget[v] = timeDrift[v] = 0.0;
    controlCount = 0;
    firstBlock = true;
}

void HarmonizerDsp::control (const Settings& s)
{
    const double pitch = engine.getPitch();
    const bool voiced = engine.isVoiced();
    if (voiced)
        snapped = snap (pitch, snapped, s.key, s.scale);

    // gehaltene MIDI-Noten, aufsteigend
    std::array<int, maxVoices> held {};
    int numHeld = 0;
    for (int n = 0; n < 128 && numHeld < maxVoices; ++n)
        if (heldVel[(size_t) n] > 0)
            held[(size_t) numHeld++] = n;

    for (int v = 0; v < maxVoices; ++v)
    {
        auto& vc = voice[(size_t) v];
        // Humanize: langsam wandernde Verstimmung je Stimme, fester Versatz plus leichtes Atmen
        if (rng.nextFloat() < 0.02f)
            driftTarget[v] = (rng.nextDouble() * 2.0 - 1.0);
        drift[v] += (driftTarget[v] - drift[v]) * 0.02;
        timeDrift[v] += ((rng.nextDouble() * 2.0 - 1.0) * 0.2 - timeDrift[v] * 0.01);
        timeDrift[v] = jlimit (-1.0, 1.0, timeDrift[v]);
        const double baseMs[] { 11.0, 19.0, 7.0, 25.0 };
        vc.delaySamples = s.humanize * (baseMs[v] + 4.0 * timeDrift[v]) * 0.001 * sr;
        vc.detuneCents = s.humanize * (14.0 * drift[v] + (v % 2 == 0 ? 4.0 : -4.0));

        if (s.midi)
        {
            vc.active = v < numHeld && v < s.voices;
            vc.targetMidi = vc.active ? (double) held[(size_t) v] : -1.0;
            vc.shiftSt = 0.0;
            const double diff = voiced ? vc.targetMidi - pitch : 0.0;
            vc.formant = std::pow (2.0, diff / 12.0 * (1.0 - s.formantKeep));
        }
        else
        {
            vc.active = v < s.voices;
            vc.targetMidi = -1.0;
            if (voiced && snapped >= 0)
                vc.shiftSt = (double) (harmonyNote (snapped, s.interval[(size_t) v], s.key, s.scale) - snapped);
            vc.formant = std::pow (2.0, vc.shiftSt / 12.0 * (1.0 - s.formantKeep));
        }

        float shown = 0.0f;
        if (vc.active && voiced)
            shown = (float) (vc.targetMidi >= 0.0 ? vc.targetMidi : pitch + vc.shiftSt);
        voiceShown[(size_t) v].store (shown);
    }
    sungShown.store (voiced ? (float) pitch : 0.0f);
}

void HarmonizerDsp::process (AudioBuffer<float>& io, const MidiBuffer* midi, const Settings& s)
{
    const int n = io.getNumSamples();
    const int chans = jmin (2, io.getNumChannels());
    if (n == 0 || chans == 0)
        return;

    if (midi != nullptr)
        for (const auto meta : *midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn()) heldVel[(size_t) m.getNoteNumber()] = jmax (1, (int) m.getVelocity());
            else if (m.isNoteOff()) heldVel[(size_t) m.getNoteNumber()] = 0;
            else if (m.isAllNotesOff() || m.isAllSoundOff()) heldVel.fill (0);
        }

    {
        int held = 0;
        for (auto vel : heldVel) held += vel > 0 ? 1 : 0;
        heldShown.store (held);
    }

    for (int v = 0; v < maxVoices; ++v)
    {
        const float g = v < s.voices ? Decibels::decibelsToGain (s.levelDb[(size_t) v], -60.0f) : 0.0f;
        const float p = jlimit (-1.0f, 1.0f, s.pan[(size_t) v] * s.width);
        const float a = (p + 1.0f) * MathConstants<float>::pi * 0.25f;
        gainL[(size_t) v].setTargetValue (g * std::cos (a) * MathConstants<float>::sqrt2);
        gainR[(size_t) v].setTargetValue (g * std::sin (a) * MathConstants<float>::sqrt2);
        if (firstBlock)
        {
            gainL[(size_t) v].setCurrentAndTargetValue (gainL[(size_t) v].getTargetValue());
            gainR[(size_t) v].setCurrentAndTargetValue (gainR[(size_t) v].getTargetValue());
        }
    }
    mixSmooth.setTargetValue (jlimit (0.0f, 1.0f, s.mix));
    outSmooth.setTargetValue (Decibels::decibelsToGain (s.outputDb));
    leadSmooth.setTargetValue (s.lead ? 1.0f : 0.0f);
    if (firstBlock)
    {
        mixSmooth.setCurrentAndTargetValue (mixSmooth.getTargetValue());
        outSmooth.setCurrentAndTargetValue (outSmooth.getTargetValue());
        leadSmooth.setCurrentAndTargetValue (leadSmooth.getTargetValue());
        firstBlock = false;
    }

    auto* l = io.getWritePointer (0);
    auto* r = io.getWritePointer (chans > 1 ? 1 : 0);
    const int controlEvery = jmax (16, (int) (0.002 * sr));
    const int lat = (int) dryL.size() - 1;
    float peak = 0.0f;
    std::array<float, fhvox::PsolaEngine::maxStreams> out {};

    for (int i = 0; i < n; ++i)
    {
        if (controlCount-- <= 0)
        {
            controlCount = controlEvery;
            control (s);
        }
        const float inL = l[i], inR = chans > 1 ? r[i] : l[i];
        float dryMono = 0.0f;
        engine.processSample (0.5f * (inL + inR), voice.data(), out.data(), dryMono);

        // trockene Stimme um die Latenz verzögert (Stereo bleibt)
        dryL[(size_t) dryPos] = inL;
        dryR[(size_t) dryPos] = inR;
        const int rd = (dryPos + 1) % (lat + 1);
        const float dL = dryL[(size_t) rd], dR = dryR[(size_t) rd];
        dryPos = rd;

        float hl = 0.0f, hr = 0.0f;
        for (int v = 0; v < maxVoices; ++v)
        {
            hl += out[(size_t) v] * gainL[(size_t) v].getNextValue();
            hr += out[(size_t) v] * gainR[(size_t) v].getNextValue();
        }
        const float m = mixSmooth.getNextValue(), lead = leadSmooth.getNextValue(), g = outSmooth.getNextValue();
        const float oL = (dL * lead + hl * m) * g, oR = (dR * lead + hr * m) * g;
        l[i] = oL;
        if (chans > 1) r[i] = oR;
        else l[i] = 0.5f * (oL + oR);
        peak = jmax (peak, std::abs (oL), std::abs (oR));
    }
    levelShown.store (peak);
}
