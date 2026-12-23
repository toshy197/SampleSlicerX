#pragma once

#include "Types.h"
#include <limits>
#include <juce_audio_formats/juce_audio_formats.h>

namespace cs
{
constexpr double kMaxLoopSeconds = 120.0;

// The header describes audio that can exist: 1-768 kHz, and no longer than kMaxLoopSeconds at the top
// rate, so its length fits an int. A damaged header can claim anything.
bool plausible (const juce::AudioFormatReader&);

// wav, aiff, flac, ogg, mp3
juce::String audioFileWildcard();
bool isAudioFile (const juce::File&);

// Stereo copy of a file; nullptr if unreadable, not `plausible`, too short or longer than kMaxLoopSeconds.
// Samples that are not finite (float files) become silence.
// maxFrames caps the allocation before decoding.
std::shared_ptr<Sample> readAudioFile (const juce::File&, int maxFrames = std::numeric_limits<int>::max());

// 32-bit float WAV: a mix above 0 dBFS is written as it is, not clipped
bool writeWav (const juce::File&, const juce::AudioBuffer<float>&, double sampleRate);
}
