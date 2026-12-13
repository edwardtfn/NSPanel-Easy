// translations.h

#pragma once

#include <cstddef>  // For size_t
#include <string>

#include "esphome/core/defines.h"  // For USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS

/**
 * @file translations.h
 * @brief Dynamic translations: user-defined display text for entity states, known at build time.
 *
 * The table comes from the `dynamic_translations` substitution, a mapping of entity IDs to the
 * text shown for each of their states, e.g.:
 *
 *   dynamic_translations:
 *     binary_sensor.office_door:
 *       "on": Aberta
 *       "off": Fechada
 *     select.room_mode:
 *       cool: Cooling
 *
 * The component's code generation (`__init__.py`) validates it and writes the table into flash,
 * defining `USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS` only when it has entries, so a panel without
 * translations carries no table at all. A select option is a possible state of its entity, so the
 * same table also translates select options.
 *
 * Only the text shown on the panel changes: anything sent to Home Assistant, and every comparison
 * of states, keeps using the raw state.
 */

namespace esphome::nspanel_easy {

/// @brief One dynamic translation: the display text of an entity's state.
struct DynamicTranslation {
  const char *entity_id;  ///< Entity ID, e.g. "select.room_mode"
  const char *state;      ///< Raw state (or select option), e.g. "cool"
  const char *text;       ///< UTF-8 text shown on the panel instead of the raw state
};

#ifdef USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS
extern const DynamicTranslation DYNAMIC_TRANSLATIONS[];  ///< Generated table, sorted by entity ID and state
extern const size_t DYNAMIC_TRANSLATIONS_COUNT;          ///< Number of entries in DYNAMIC_TRANSLATIONS

#endif  // USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS

/**
 * @brief Looks up the user-defined display text of an entity's state.
 * @param entity_id Entity ID, e.g. "select.room_mode".
 * @param state Raw state (or select option), e.g. "cool".
 * @return The text to show, or nullptr when there is no translation for that entity and state
 *         (the caller then shows what it would show without dynamic translations).
 */
const char *dynamic_translation(const char *entity_id, const char *state);

/**
 * @brief As dynamic_translation(const char *, const char *), for std::string arguments.
 * @param entity_id Entity ID, e.g. "select.room_mode".
 * @param state Raw state (or select option), e.g. "cool".
 * @return The text to show, or nullptr when there is no translation for that entity and state.
 */
inline const char *dynamic_translation(const std::string &entity_id, const std::string &state) {
  return dynamic_translation(entity_id.c_str(), state.c_str());
}

/**
 * @brief Display text of an entity's state, with a fallback.
 * @param entity_id Entity ID, e.g. "select.room_mode".
 * @param state Raw state (or select option), e.g. "cool".
 * @param fallback Text to show when there is no translation (e.g. the raw state or a localized text).
 * @return The translation when there is one, otherwise the fallback.
 */
std::string translate_state(const std::string &entity_id, const std::string &state, const std::string &fallback);

/**
 * @brief Number of dynamic translations compiled into the firmware.
 * @return Number of entries in the table, 0 without the substitution.
 */
size_t dynamic_translations_count();

}  // namespace esphome::nspanel_easy
