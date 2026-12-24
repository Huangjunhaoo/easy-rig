// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <string>
#include <string_view>
namespace rig {
// Persist a logical default, not a path on the machine which saved the Set.
inline constexpr auto defaultNAM="ecamp:default-nam";
inline constexpr auto defaultIR="ecamp:default-ir";
inline constexpr auto legacyNAM="Documents/nam与ir/Fender Deluxe Reverb 1965 /Legacy/ARCHER - Fender Deluxe Reverb 1965 [Hyper Accuracy].nam";
inline constexpr auto legacyIR="Documents/nam与ir/IR文件/York Audio Guitar IR Library 28套/York Audio DXVB Verb Deluxe V1.01/York Audio DXVB Verb Deluxe V1.01/YA DXVB 112/48k (Fractal, Line 6, Suhr, etc.)/Mixes/YA DXVB 112 Mix 01.wav";
inline constexpr auto legacyFolder="Library/Application Support/Easy Rig/FactoryDefaults-20261210";
inline constexpr auto localFolder="Library/Application Support/Easy Rig/ECAmpDefaults";
inline constexpr auto cleanNAM="ECAmp Studio Clean.nam";
inline constexpr auto cleanIR="ECAmp Compact Cab.wav";
inline bool factoryPath(std::string_view path,bool model){
    if(path==(model?defaultNAM:defaultIR))return true;
    if(!path.starts_with("/Users/"))return false;
    auto slash=path.find('/',7);
    if(slash==std::string_view::npos)return false;
    const auto relative=path.substr(slash+1);
    const std::string_view original=model?legacyNAM:legacyIR;
    return relative==original || (relative.starts_with(legacyFolder) &&
        relative.substr(std::string_view(legacyFolder).size())==original.substr(original.rfind('/')));
}
}
