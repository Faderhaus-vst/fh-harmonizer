#include "HarmonizerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HarmonizerProcessor(); }
