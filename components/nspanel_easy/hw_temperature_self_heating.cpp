// hw_temperature_self_heating.cpp

#if defined(NSPANEL_EASY_HW_TEMPERATURE) && NSPANEL_EASY_HW_TEMPERATURE_SELF_HEATING

#include "hw_temperature_self_heating.h"

#include <algorithm>  // For std::clamp
#include <cmath>      // For std::exp, std::isfinite

namespace esphome::nspanel_easy {

namespace {

float filtered_levels[SELF_HEATING_SOURCES] = {};  ///< Level of each source after its thermal lag
float compensation_c = 0.0f;                       ///< Sum of the shares of all sources, in °C

}  // namespace

float temp_self_heating_update(const SelfHeatingModel (&models)[SELF_HEATING_SOURCES],
                               const float (&levels)[SELF_HEATING_SOURCES], float dt_s) {
  if (!std::isfinite(dt_s) || dt_s < 0.0f) {
    dt_s = 0.0f;
  }  // if (invalid dt_s)

  float total_c = 0.0f;
  for (uint8_t i = 0; i < SELF_HEATING_SOURCES; i++) {
    const float level = std::isfinite(levels[i]) ? std::clamp(levels[i], 0.0f, 1.0f) : 0.0f;
    if (models[i].time_constant_s > 0.0f) {
      // Exact step of a first-order lag, stable for any dt_s
      filtered_levels[i] += (level - filtered_levels[i]) * (1.0f - std::exp(-dt_s / models[i].time_constant_s));
    } else {
      filtered_levels[i] = level;
    }  // if (time_constant_s > 0)
    if (models[i].warm_reference) {
      total_c += models[i].gain_c * (filtered_levels[i] - 1.0f);  // The warm-up still missing
    } else {
      total_c += models[i].gain_c * filtered_levels[i];
    }  // if (warm_reference)
  }  // for (each source)

  compensation_c = std::isfinite(total_c) ? total_c : 0.0f;
  return compensation_c;
}

float temp_self_heating_c() { return compensation_c; }

}  // namespace esphome::nspanel_easy

#endif  // defined(NSPANEL_EASY_HW_TEMPERATURE) && NSPANEL_EASY_HW_TEMPERATURE_SELF_HEATING
