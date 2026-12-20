#pragma once

#include "Types.h"
#include <limits>
#include <juce_audio_formats/juce_audio_formats.h>

namespace cs
{
constexpr double kMaxLoopSeconds = 120.0;

// wav, aiff, flac, ogg, mp3
juce::String audioFileWildcard();
bool isAudioFile (const juce::File&);

// Stereo copy of a file; nullptr if unreadable, too short or longer than kMaxLoopSeconds.
// A caller may set a lower sample limit to bound the decoded allocation.
std::shared_ptr<Sample> readAudioFile (const juce::File&, int maxFrames = std::numeric_limits<int>::max());

// 32-bit float WAV: a mix above 0 dBFS is written as it is, not clipped
bool writeWav (const juce::File&, const juce::AudioBuffer<float>&, double sampleRate);
}
