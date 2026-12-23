#include "AudioFiles.h"
#include <algorithm>
#include <cmath>

namespace cs
{
juce::String audioFileWildcard() { return "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"; }

bool isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"); }

bool plausible (const juce::AudioFormatReader& r)
{
    constexpr double lowest = 1000.0, highest = 768000.0;
    return r.numChannels > 0 && r.sampleRate >= lowest && r.sampleRate <= highest
           && r.lengthInSamples > 0 && r.lengthInSamples <= (juce::int64) (highest * kMaxLoopSeconds);
}

std::shared_ptr<Sample> readAudioFile (const juce::File& file, int maxFrames)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (file));
    if (r == nullptr || ! plausible (*r) || r->lengthInSamples < 2 * kMinSliceSamples
        || r->lengthInSamples > maxFrames || (double) r->lengthInSamples > r->sampleRate * kMaxLoopSeconds)
        return nullptr;

    auto s = std::make_shared<Sample>();
    const int n = (int) r->lengthInSamples;
    s->sampleRate = r->sampleRate;
    s->audio.setSize (2, n);
    s->audio.clear();
    if (! r->read (&s->audio, 0, n, 0, true, true))
        return nullptr;
    if (r->numChannels < 2)
        s->audio.copyFrom (1, 0, s->audio, 0, 0, n);
    for (int c = 0; c < 2; ++c)
    {
        float* x = s->audio.getWritePointer (c);
        std::replace_if (x, x + n, [] (float v) { return ! std::isfinite (v); }, 0.f);
    }
    return s;
}

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate)
{
    file.deleteFile();
    auto stream = file.createOutputStream();
    if (stream == nullptr) return false;

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (stream.get(), sampleRate,
                                                                     (unsigned) audio.getNumChannels(), 32, {}, 0));   // 32 bits: float
    if (w == nullptr) return false;
    stream.release();   // the writer owns it now
    return w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}
}
