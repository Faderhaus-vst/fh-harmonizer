// FH Harmonizer: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: PB Kit\I18N.md.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter
        { "param.key",       "Key",          "Tonart" },
        { "param.scale",     "Scale",        "Skala" },
        { "param.keySync",   "Key Sync",     "Tonart-Sync" },
        { "param.midi",      "MIDI Mode",    "MIDI-Modus" },
        { "param.voices",    "Voices",       "Stimmen" },
        { "param.iv.1",       "Voice 1 Interval", "Stimme 1 Intervall" },
        { "param.iv.2",       "Voice 2 Interval", "Stimme 2 Intervall" },
        { "param.iv.3",       "Voice 3 Interval", "Stimme 3 Intervall" },
        { "param.iv.4",       "Voice 4 Interval", "Stimme 4 Intervall" },
        { "param.lvl.1",      "Voice 1 Level",    "Stimme 1 Pegel" },
        { "param.lvl.2",      "Voice 2 Level",    "Stimme 2 Pegel" },
        { "param.lvl.3",      "Voice 3 Level",    "Stimme 3 Pegel" },
        { "param.lvl.4",      "Voice 4 Level",    "Stimme 4 Pegel" },
        { "param.pan.1",      "Voice 1 Pan",      "Stimme 1 Pan" },
        { "param.pan.2",      "Voice 2 Pan",      "Stimme 2 Pan" },
        { "param.pan.3",      "Voice 3 Pan",      "Stimme 3 Pan" },
        { "param.pan.4",      "Voice 4 Pan",      "Stimme 4 Pan" },
        { "param.humanize",  "Humanize",     "Humanize" },
        { "param.formant",   "Formant",      "Formant" },
        { "param.width",     "Width",        "Breite" },
        { "param.lead",      "Lead Voice",   "Hauptstimme" },
        { "param.mix",       "Harmony",      "Harmonie" },
        { "param.output",    "Output",       "Ausgang" },

        // Skalen (wie FH Tune)
        { "choice.scale.chromatic",     "Chromatic",   "Chromatisch" },
        { "choice.scale.major",         "Major",       "Dur" },
        { "choice.scale.minor",         "Minor",       "Moll" },
        { "choice.scale.harmonicMinor", "Harm. Minor", "Harm. Moll" },
        { "choice.scale.majorPenta",    "Pent. Major", "Pent. Dur" },
        { "choice.scale.minorPenta",    "Pent. Minor", "Pent. Moll" },
        { "choice.scale.blues",         "Blues",       "Blues" },
        { "choice.scale.dorian",        "Dorian",      "Dorisch" },
        { "choice.scale.phrygian",      "Phrygian",    "Phrygisch" },
        { "choice.scale.mixolydian",    "Mixolydian",  "Mixolydisch" },

        // Intervalle
        { "choice.iv.octDown",    "Octave down",  "Oktave ab" },
        { "choice.iv.sixthDown",  "6th down",     "Sexte ab" },
        { "choice.iv.fifthDown",  "5th down",     "Quinte ab" },
        { "choice.iv.fourthDown", "4th down",     "Quarte ab" },
        { "choice.iv.thirdDown",  "3rd down",     "Terz ab" },
        { "choice.iv.unison",     "Unison",       "Unisono" },
        { "choice.iv.thirdUp",    "3rd up",       "Terz auf" },
        { "choice.iv.fourthUp",   "4th up",       "Quarte auf" },
        { "choice.iv.fifthUp",    "5th up",       "Quinte auf" },
        { "choice.iv.sixthUp",    "6th up",       "Sexte auf" },
        { "choice.iv.octUp",      "Octave up",    "Oktave auf" },

        // Oberfläche (Handoff Voice FX)
        { "ui.roll",          "Harmony",              "Harmonie" },
        { "ui.lgLead",        "Lead",                 "Haupt" },
        { "ui.sync",          "Sync",                 "Sync" },
        { "ui.midiMode",      "MIDI mode",            "MIDI-Modus" },
        { "ui.lead",          "Lead",                 "Hauptstimme" },
        { "ui.choir",         "Choir",                "Chor" },
        { "ui.voice",         "Voice",                "Stimme" },
        { "ui.level",         "Level",                "Pegel" },
        { "ui.pan",           "Pan",                  "Pan" },
        { "ui.off",           "Off",                  "Aus" },
        { "ui.offHint",       "Set Voices to {0}",    "Stimmen auf {0} stellen" },
        { "ui.midiNote",      "plays a MIDI note",    "spielt eine MIDI-Note" },
        { "ui.fromKeyFinder", "From FH Key Finder:",  "Von FH Key Finder:" },
        { "ui.hint",          "Sing – the harmonies follow your voice", "Sing – die Harmonien folgen deiner Stimme" },
        { "ui.eSingTitle",    "Sing – the harmonies follow your voice", "Sing – die Harmonien folgen deiner Stimme" },
        { "ui.eSingSub",      "Key and scale decide which notes the voices land on", "Tonart und Skala bestimmen, wo die Stimmen landen" },
        { "ui.eMidiTitle",    "Play MIDI notes or chords", "MIDI-Noten oder Akkorde spielen" },
        { "ui.eMidiSub",      "Each held note becomes one voice", "Jede gehaltene Note wird eine Stimme" },
        { "route.voice",      "Voice",                "Stimme" },
        { "route.midi",       "MIDI",                 "MIDI" },
        { "route.sc",         "Sidechain",            "Sidechain" },
        { "inout",            "In · Out",             "Ein · Aus" },

        { "tip.humanize",     "Each voice drifts a little in pitch and timing, like real singers", "Jede Stimme schwankt etwas in Tonhöhe und Timing, wie echte Sänger" },
        { "tip.formant",      "100 % keeps the voice character, lower values let it move with the pitch", "100 % behält den Stimmcharakter, weniger lässt ihn mit der Tonhöhe wandern" },
        { "tip.mix",          "Level of all harmony voices",   "Pegel aller Harmoniestimmen" },

        // Presets
        { "cat.pop",               "Pop",              "Pop" },
        { "cat.choir",             "Choir",            "Chor" },
        { "cat.dark",              "Dark",             "Dunkel" },
        { "cat.midi",              "MIDI",             "MIDI" },
        { "preset.popThirds",      "Pop Thirds",       "Pop-Terzen" },
        { "preset.octaveDoubler",  "Octave Doubler",   "Oktav-Doppler" },
        { "preset.gospelChoir",    "Gospel Choir",     "Gospelchor" },
        { "preset.wideChoir",      "Wide Choir",       "Breiter Chor" },
        { "preset.darkFifths",     "Dark Fifths",      "Dunkle Quinten" },
        { "preset.midiChords",     "MIDI Chords",      "MIDI-Akkorde" },
    };
    return table;
}
