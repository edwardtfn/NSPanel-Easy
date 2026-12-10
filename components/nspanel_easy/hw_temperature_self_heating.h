// hw_temperature_self_heating.h

#pragma once

#ifdef NSPANEL_EASY_HW_TEMPERATURE

#include <cstdint>

/**
 * @file hw_temperature_self_heating.h
 * @brief Compensation of the panel's own heat at its temperature sensor, computed on the panel.
 *
 * The relays and the display backlight warm the board around the temperature sensor, so the
 * reading rises after a relay switches on or the display brightens, and falls again, with some
 * delay, after it switches off or dims. The panel itself (CPU, Wi-Fi, Bluetooth, and add-ons such
 * as ESPectre) also warms up after each boot, to a steady offset. Each source is modelled as a
 * first-order lag: its level (0 to 1: a relay off or on, the backlight from 0 to 100%, the panel
 * itself always 1) is filtered with its time constant,
 * and the filtered level times the source's gain (the rise at the sensor once the source has been
 * at full level for a long time) is its share of the compensation. The compensation is the sum of
 * the shares, subtracted from the reading.
 *
 * The panel's own warm-up is relative to the warm panel instead: the Temperature Correction is set
 * on a panel that has been running for a while, so its steady offset is already corrected. Its
 * share is the warm-up still missing, the gain right after a boot and 0 once warmed up, added to
 * the reading. A panel that has warmed up reads the same with and without it.
 *
 * It needs no connection to Home Assistant. The auto-calibration against a reference (see
 * hw_temperature.h) works on the compensated reading, so it only learns the offset that is left.
 *
 * The filtered levels start at 0 at boot, which matches a panel that was off long enough to cool
 * down. After a quick restart (an update, for example) the reading is too high at first, and
 * settles within a few time constants.
 *
 * Built only when a gain is set (NSPANEL_EASY_HW_TEMPERATURE_SELF_HEATING); otherwise the
 * compensation is a constant 0 and nothing else of it is built.
 */

namespace esphome::nspanel_easy {

#if NSPANEL_EASY_HW_TEMPERATURE_SELF_HEATING

/// @brief Heat sources at the temperature sensor.
enum class SelfHeatingSource : uint8_t {
  RELAY_1 = 0,    ///< Relay 1 (coil and load current)
  RELAY_2 = 1,    ///< Relay 2 (coil and load current)
  BACKLIGHT = 2,  ///< Display backlight
  BOOT = 3,       ///< The panel itself since boot (CPU, Wi-Fi, Bluetooth, add-ons): always at full level
};

static constexpr uint8_t SELF_HEATING_SOURCES = 4;  ///< Number of entries in SelfHeatingSource

/// @brief Thermal model of one heat source.
struct SelfHeatingModel {
  float gain_c;           ///< Rise at the sensor, in °C, after a long time at full level; 0 ignores the source
  float time_constant_s;  ///< Seconds to cover about 63% of a change of level; 0 or less follows at once
  /// Share relative to a long time at full level (the warm panel), so 0 there and -gain_c at level 0
  bool warm_reference = false;
};

/**
 * @brief Advances the model by one step and returns the new compensation.
 *
 * @param models Thermal model of each source, indexed by SelfHeatingSource.
 * @param levels Current level of each source, from 0 (off) to 1 (full), indexed by SelfHeatingSource.
 *        Values outside that range are clamped.
 * @param dt_s Seconds since the previous step.
 * @return The compensation in °C, to subtract from the reading (negative while the panel warms up),
 *         also returned by temp_self_heating_c().
 */
float temp_self_heating_update(const SelfHeatingModel (&models)[SELF_HEATING_SOURCES],
                               const float (&levels)[SELF_HEATING_SOURCES], float dt_s);

/**
 * @brief Current compensation of the panel's own heat.
 * @return The compensation in °C, to subtract from the reading; 0 until the first step.
 */
float temp_self_heating_c();

#else  // NSPANEL_EASY_HW_TEMPERATURE_SELF_HEATING

/// @brief No gain set: no compensation of the panel's own heat.
/// @return Always 0.
constexpr float temp_self_heating_c() { return 0.0f; }

#endif  // NSPANEL_EASY_HW_TEMPERATURE_SELF_HEATING

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_HW_TEMPERATURE
