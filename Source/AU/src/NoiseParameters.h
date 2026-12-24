// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>

namespace rig {
struct NoiseParameter {
    const char* id;
    const char* label;
    float minimum;
    float maximum;
    float initial;
    const char* unit;
    const char* tooltip;
};

enum NoiseDetail { noiseTone, noiseTexture, noiseAttack, noiseRelease };
inline constexpr std::array noiseParameters {
    NoiseParameter { "noiseTone", "Tone", 0, 10, 5, "", "Dark to bright. Shapes the colour of the noise." },
    NoiseParameter { "noiseTexture", "Texture", 0, 10, 3, "", "Shapes the grain at each pick and the softer texture as the note rings." },
    NoiseParameter { "noiseAttack", "Attack", .2f, 30, 1.5f, "ms", "How quickly the noise follows the start of each note." },
    NoiseParameter { "noiseRelease", "Release", 8, 180, 28, "ms", "How slowly the noise falls away as the note fades." },
};
}
