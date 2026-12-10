#pragma once

// FH Harmonizer: stapelt bis zu 4 Stimmen in der Tonart über/unter die gesungene Stimme.
// Tonhöhe der Stimme -> nächster Ton der Skala (mit Hysterese) -> Intervall in Skalenstufen (7-Ton-Skalen) bzw.
// nächster Skalenton zum chromatischen Intervall (Pentatonik, Blues, chromatisch). Die Harmonie folgt der
// Intonation der Sängerin/des Sängers (Vibrato, Gleiten). MIDI-Modus: gehaltene Noten sind die Harmonien.
// Verschiebung per PSOLA (Formanten bleiben, einstellbar), Humanize = langsame Verstimmung + Timing-Versatz.
// Latenz 25 ms. Ohne JUCE-Processor - das Messprogramm prüft die Klasse direkt.

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include "PsolaEngine.h"

class HarmonizerDsp
{
public:
    static constexpr int maxVoices = 4;

    struct Interval { const char* key; int steps; int semis; };
    static const std::array<Interval, 11>& intervals();

    struct Settings
    {
        int key = 0, scale = 1;                       // C-Dur (Skalen wie FH Tune / FH Key Link)
        int voices = 2;
        std::array<int, maxVoices> interval { 6, 8, 0, 9 };      // 3↑, 5↑, Okt↓, 6↑
        std::array<float, maxVoices> levelDb { -3.0f, -5.0f, -6.0f, -8.0f };
        std::array<float, maxVoices> pan { -0.5f, 0.5f, -0.2f, 0.2f };
        float humanize = 0.3f;     // 0..1: Verstimmung (bis ±14 ct) und Timing (bis 30 ms)
        float formantKeep = 1.0f;  // 1 = Formanten bleiben, 0 = wandern mit (Micky-Maus)
        float width = 1.0f;        // skaliert die Pan-Positionen
        bool lead = true;          // Originalstimme im Ausgang
        bool midi = false;         // gehaltene MIDI-Noten bestimmen die Harmonien
        float mix = 1.0f;          // Pegel der Harmonien 0..1
        float outputDb = 0.0f;
    };

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>&, const juce::MidiBuffer*, const Settings&);

    int getLatencySamples() const noexcept { return engine.getLatency(); }

    /** Harmonie-Ziel (MIDI, ganzzahlig) für eine gesungene Tonhöhe; snapped = der gefundene Skalenton. */
    static int harmonyNote (int snapped, int intervalIndex, int key, int scale);
    /** Nächster Skalenton zur Tonhöhe (Kommazahl), mit Hysterese gegenüber previous (-1 = keiner). */
    static int snap (double pitch, int previous, int key, int scale);
    static int scaleMask (int key, int scale);

    //--- Anzeige ------------------------------------------------------------------------------
    float getSungPitch() const noexcept                { return sungShown.load(); }
    float getVoicePitch (int v) const noexcept         { return voiceShown[(size_t) juce::jlimit (0, maxVoices - 1, v)].load(); }
    float getLevel() const noexcept                    { return levelShown.load(); }
    int getHeldNoteCount() const noexcept              { return heldShown.load(); }

private:
    void control (const Settings&);

    double sr = 48000.0;
    fhvox::PsolaEngine engine;
    std::array<fhvox::PsolaEngine::Voice, fhvox::PsolaEngine::maxStreams> voice {};
    std::array<int, 128> heldVel {};
    int snapped = -1;
    double drift[maxVoices] {}, driftTarget[maxVoices] {}, timeDrift[maxVoices] {};
    int controlCount = 0;
    juce::Random rng { 4711 };
    juce::SmoothedValue<float> mixSmooth { 1.0f }, outSmooth { 1.0f }, leadSmooth { 1.0f };
    std::array<juce::SmoothedValue<float>, maxVoices> gainL, gainR;
    std::vector<float> dryL, dryR;
    int dryPos = 0;
    bool firstBlock = true;

    std::atomic<float> sungShown { 0.0f }, levelShown { 0.0f };
    std::atomic<int> heldShown { 0 };
    std::array<std::atomic<float>, maxVoices> voiceShown {};
};
