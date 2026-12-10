#pragma once

#include "PbPlugin.h"
#include "FhKeyLink.h"
#include "HarmonizerDsp.h"

/** FH Harmonizer: Stimmen in der Tonart. Tonart von Hand oder per SYNC von FH Key Finder (kit/FhKeyLink.h).
    MIDI-Eingang: im MIDI-Modus bestimmen gehaltene Noten die Harmonien. Latenz 25 ms (gemeldet). */
class HarmonizerProcessor : public pb::Processor,
                            private juce::Timer
{
public:
    HarmonizerProcessor() : pb::Processor (createLayout()) { startTimerHz (4); }
    ~HarmonizerProcessor() override { stopTimer(); }

    static juce::StringArray keyNames()   { return { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }; }
    static juce::StringArray scaleNames()
    {
        return { "choice.scale.chromatic", "choice.scale.major", "choice.scale.minor", "choice.scale.harmonicMinor",
                 "choice.scale.majorPenta", "choice.scale.minorPenta", "choice.scale.blues", "choice.scale.dorian",
                 "choice.scale.phrygian", "choice.scale.mixolydian" };
    }
    static juce::StringArray intervalKeys()
    {
        juce::StringArray k;
        for (auto& iv : HarmonizerDsp::intervals()) k.add (iv.key);
        return k;
    }
    static juce::String vid (const char* base, int v) { return juce::String (base) + juce::String (v + 1); }

    static pb::Layout createLayout()
    {
        pb::Layout l;
        l.add (pb::choiceParam ("key", "param.key", keyNames(), 0));
        l.add (pb::choiceParam ("scale", "param.scale", scaleNames(), 1));
        l.add (pb::boolParam ("keySync", "param.keySync", false));
        l.add (pb::boolParam ("midi", "param.midi", false));
        l.add (pb::floatParam ("voices", "param.voices", 1.0f, 4.0f, 2.0f, {}, 0.0f, 0));
        const int ivDef[] { 6, 8, 0, 9 };
        const float lvlDef[] { -3.0f, -5.0f, -6.0f, -8.0f }, panDef[] { -50.0f, 50.0f, -20.0f, 20.0f };
        for (int v = 0; v < HarmonizerDsp::maxVoices; ++v)
        {
            l.add (pb::choiceParam (vid ("iv", v), vid ("param.iv.", v), intervalKeys(), ivDef[v]));
            l.add (pb::floatParam (vid ("lvl", v), vid ("param.lvl.", v), -30.0f, 6.0f, lvlDef[v], "dB", 0.0f, 1));
            l.add (pb::panParam (vid ("pan", v), vid ("param.pan.", v), panDef[v]));
        }
        l.add (pb::percentParam ("humanize", "param.humanize", 0.3f));
        l.add (pb::percentParam ("formant", "param.formant", 1.0f));
        l.add (pb::percentParam ("width", "param.width", 1.0f));
        l.add (pb::boolParam ("lead", "param.lead", true));
        l.add (pb::percentParam ("mix", "param.mix", 1.0f));
        l.add (pb::dbParam ("output", "param.output", -24.0f, 12.0f, 0.0f));
        return l;
    }

    juce::StringArray getEditorParameters() const override { return { "mix" }; }
    juce::Colour getPluginColour() const override { return juce::Colour (0xff9b7bff); }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return true; }
    bool showsLatency() const override { return true; }

    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "cat.pop",    "preset.popThirds",    { { "voices", 2 }, { "iv1", 6 }, { "iv2", 4 }, { "lvl1", -4 }, { "lvl2", -6 }, { "pan1", -40 }, { "pan2", 40 }, { "humanize", 25 } } },
            { "cat.pop",    "preset.octaveDoubler", { { "voices", 2 }, { "iv1", 10 }, { "iv2", 0 }, { "lvl1", -10 }, { "lvl2", -6 }, { "pan1", 0 }, { "pan2", 0 }, { "humanize", 15 } } },
            { "cat.choir",  "preset.gospelChoir",  { { "voices", 4 }, { "iv1", 6 }, { "iv2", 8 }, { "iv3", 4 }, { "iv4", 0 }, { "lvl1", -5 }, { "lvl2", -6 }, { "lvl3", -6 }, { "lvl4", -7 },
                                                     { "pan1", -60 }, { "pan2", 60 }, { "pan3", -30 }, { "pan4", 30 }, { "humanize", 55 } } },
            { "cat.choir",  "preset.wideChoir",    { { "voices", 4 }, { "iv1", 5 }, { "iv2", 5 }, { "iv3", 6 }, { "iv4", 2 }, { "lvl1", -6 }, { "lvl2", -6 }, { "lvl3", -8 }, { "lvl4", -8 },
                                                     { "pan1", -100 }, { "pan2", 100 }, { "pan3", -60 }, { "pan4", 60 }, { "humanize", 70 } } },
            { "cat.dark",   "preset.darkFifths",   { { "voices", 2 }, { "iv1", 2 }, { "iv2", 0 }, { "lvl1", -3 }, { "lvl2", -6 }, { "pan1", -25 }, { "pan2", 25 }, { "formant", 70 }, { "humanize", 20 } } },
            { "cat.midi",   "preset.midiChords",   { { "midi", 1 }, { "voices", 4 }, { "lvl1", -5 }, { "lvl2", -5 }, { "lvl3", -5 }, { "lvl4", -5 },
                                                     { "pan1", -70 }, { "pan2", -25 }, { "pan3", 25 }, { "pan4", 70 }, { "humanize", 35 } } },
        };
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
        setDspLatency (dsp.getLatencySamples());
    }
    void resetDsp() override { dsp.reset(); }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        midiIn = &midi;
        pb::Processor::processBlock (buffer, midi);
        midiIn = nullptr;
        midi.clear();
    }
    using pb::Processor::processBlock;

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        dsp.process (buffer, midiIn, settings());
    }

    HarmonizerDsp::Settings settings() const
    {
        HarmonizerDsp::Settings s;
        s.key = juce::roundToInt (param ("key"));
        s.scale = juce::roundToInt (param ("scale"));
        s.midi = param ("midi") > 0.5f;
        s.voices = juce::jlimit (1, 4, juce::roundToInt (param ("voices")));
        for (int v = 0; v < HarmonizerDsp::maxVoices; ++v)
        {
            s.interval[(size_t) v] = juce::roundToInt (param (vid ("iv", v)));
            s.levelDb[(size_t) v] = param (vid ("lvl", v));
            s.pan[(size_t) v] = param (vid ("pan", v)) / 100.0f;
        }
        s.humanize = param ("humanize");
        s.formantKeep = param ("formant");
        s.width = param ("width");
        s.lead = param ("lead") > 0.5f;
        s.mix = param ("mix");
        s.outputDb = param ("output");
        return s;
    }

    const HarmonizerDsp& getDsp() const noexcept { return dsp; }

    /** Text der Sync-Quelle ("FH Key Finder: A minor") oder leer. */
    juce::String syncText() const
    {
        if (param ("keySync") < 0.5f || syncedKey.load() < 0)
            return {};
        return pb::tr ("ui.fromKeyFinder") + " " + keyNames()[syncedKey.load()] + " " + pb::tr (scaleNames()[syncedScale.load()]);
    }

private:
    void timerCallback() override
    {
        const bool on = param ("keySync") > 0.5f;
        if (on && ! syncWasOn)
            follower.catchUp();
        syncWasOn = on;
        fh::keylink::KeyState k;
        if (! on || ! follower.poll (k))
            return;
        const auto setChoice = [this] (const char* id, int index)
        {
            if (auto* p = params.getParameter (id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
                p->endChangeGesture();
            }
        };
        setChoice ("key", (int) k.key % 12);
        if (k.scale <= 9)
            setChoice ("scale", (int) k.scale);
        syncedKey = (int) k.key % 12;
        syncedScale = k.scale <= 9 ? (int) k.scale : juce::roundToInt (param ("scale"));
    }

    HarmonizerDsp dsp;
    const juce::MidiBuffer* midiIn = nullptr;
    fh::keylink::Follower follower;
    bool syncWasOn = false;
    std::atomic<int> syncedKey { -1 }, syncedScale { 1 };
};
