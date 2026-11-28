#pragma once
#include <obs-module.h>
namespace bc {
// Keep this ID stable so OBS can load filters in existing scene collections.
inline constexpr const char* FilterId = "seif_standalone_color_filter_v1";
inline constexpr const char* ColorOnlyName = "Soda直播调色";
inline constexpr const char* SettingsKey = "color_payload_v1";
void registerColorFilter();
} // namespace bc
