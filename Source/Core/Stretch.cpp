#include "Stretch.h"

#include <cmath>
#ifdef _MSC_VER
 #pragma warning (push, 0)
#endif
#include <signalsmith-stretch.h>
#ifdef _MSC_VER
 #pragma warning (pop)
#endif

namespace cs
{
std::shared_ptr<Sample> stretchAndShift (const Sample& src, double lengthRatio, float semitones,
                                         const std::function<bool()>& cancelled)
{
    const int n = src.length();
    if (n <= 0 || ! std::isfinite (lengthRatio) || lengthRatio <= 0.0 || ! std::isfinite (semitones)) return nullptr;
    const double ratio = juce::jlimit (0.25, 4.0, lengthRatio);
    if (std::abs (ratio - 1.0) < 1.0e-4 && std::abs (semitones) < 1.0e-3f) return nullptr;

    signalsmith::stretch::SignalsmithStretch<float> stretch (1234);   // fixed seed: repeatable output
    stretch.presetDefault (2, (float) src.sampleRate);
    stretch.setTransposeSemitones (semitones);

    const int inLat = stretch.inputLatency(), outLat = stretch.outputLatency();
    const int wanted = juce::jmax (1, juce::roundToInt (n * ratio));
    const int trim = juce::roundToInt (inLat * ratio) + outLat;

    const int inLen = n + inLat + (int) std::ceil (outLat / ratio) + 64;
    const int outLen = juce::roundToInt (inLen * ratio);

    juce::AudioBuffer<float> in (2, inLen), out (2, juce::jmax (outLen, trim + wanted));
    in.clear();
    out.clear();
    for (int ch = 0; ch < 2; ++ch)
        in.copyFrom (ch, 0, src.audio, juce::jmin (ch, src.audio.getNumChannels() - 1), 0, n);

    // In pieces, each mapped onto its share of the output, so a stop never waits for a whole file
    // (review 2.4: one call for a long loop took seconds).
    constexpr int kPiece = 8192;
    int inDone = 0, outDone = 0;
    while (inDone < inLen)
    {
        if (cancelled && cancelled()) return nullptr;
        const int inN = juce::jmin (kPiece, inLen - inDone);
        const int outEnd = inDone + inN >= inLen ? outLen : juce::roundToInt ((inDone + inN) * ratio);
        if (outEnd <= outDone) break;   // a last sample or two that add nothing to the output: it is complete
        const float* inPtr[2] { in.getReadPointer (0, inDone), in.getReadPointer (1, inDone) };
        float* outPtr[2] { out.getWritePointer (0, outDone), out.getWritePointer (1, outDone) };
        stretch.process (inPtr, inN, outPtr, outEnd - outDone);
        inDone += inN;
        outDone = outEnd;
    }

    auto result = std::make_shared<Sample>();
    result->sampleRate = src.sampleRate;
    result->audio.setSize (2, wanted);
    for (int ch = 0; ch < 2; ++ch)
        result->audio.copyFrom (ch, 0, out, ch, trim, wanted);
    return result;
}
}
