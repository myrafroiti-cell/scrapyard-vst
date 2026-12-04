#pragma once
#include <vector>

namespace scrap
{
/** Three seconds of synthetic vowel babble: the placeholder voice until the user loads a file. */
std::vector<float> makeBabble (double sampleRate, unsigned seed = 1234);
}
