#pragma once

#include "Types.h"
#include <functional>

namespace cs
{
// Offline time-stretch and pitch shift. Output length is round(input * lengthRatio).
// Returns nullptr when there is nothing to do (ratio 1 and 0 semitones) or the input is empty.
// Allocates and runs long: never call from the audio thread. The audio goes through in pieces of
// about 0.2 s; `cancelled`, when given, is asked before each, and a true answer returns nullptr.
std::shared_ptr<Sample> stretchAndShift (const Sample& src, double lengthRatio, float semitones,
                                         const std::function<bool()>& cancelled = nullptr);
}
