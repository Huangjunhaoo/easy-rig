// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <array>

namespace pedal {
struct MasterSettings {
    float attack=0, decay=.45f, blend=1, vol=.5f, sensitivity=.5f;
};
}

namespace rig {
struct AttackDecayParameter {
    const char* id;
    const char* label;
    float pedal::MasterSettings::*value;
};

inline constexpr std::array attackDecayParameters{
    AttackDecayParameter{"attackDecayAttack", "Attack", &pedal::MasterSettings::attack},
    AttackDecayParameter{"attackDecayDecay", "Decay", &pedal::MasterSettings::decay},
    AttackDecayParameter{"attackDecaySensitivity", "Sensitivity", &pedal::MasterSettings::sensitivity},
    AttackDecayParameter{"attackDecayBlend", "Blend", &pedal::MasterSettings::blend},
    AttackDecayParameter{"attackDecayVolume", "Volume", &pedal::MasterSettings::vol},
};
}
