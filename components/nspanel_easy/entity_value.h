// entity_value.h

#pragma once

#ifdef NSPANEL_EASY_SUBSCRIBE

#include <cstddef>
#include <cstdint>

/**
 * @file entity_value.h
 * @brief Text of an entity's value, as the panel draws it from its state subscriptions.
 *
 * Shared by every value the panel draws by itself (the Home page values, and the values of the climate,
 * water heater and entities pages), so they all read the same way: a number with the decimals the
 * Blueprint sends (the entity's display precision) and its unit, the four states the panel translates
 * by itself, and any other text state as Home Assistant reports it.
 */

namespace esphome::nspanel_easy {

/// @brief Number of decimals of a value when the Blueprint could not tell it.
static constexpr uint8_t VALUE_DECIMALS_UNKNOWN = UINT8_MAX;

/// @brief Most decimals a value is shown with.
static constexpr uint8_t VALUE_DECIMALS_MAX = 6;

/**
 * @brief Set the texts shown for the states the panel can translate by itself.
 *
 * Any other text state is shown as Home Assistant reports it.
 *
 * @param unavailable Text for `unavailable`.
 * @param unknown Text for `unknown` (and `none`).
 * @param on Text for `on`.
 * @param off Text for `off`.
 */
void entity_value_texts_set(const char *unavailable, const char *unknown, const char *on, const char *off);

/**
 * @brief Whether a state or attribute holds no usable value.
 *
 * @param value State or attribute value.
 * @return true when empty, `none`, `unknown` or `unavailable`.
 */
bool entity_value_unusable(const char *value);

/**
 * @brief Build the text of a value from its state, unit and decimals.
 *
 * The text is cut at a character boundary to fit the buffer, never inside a UTF-8 sequence.
 *
 * @param state Last state received; empty before the first one, which gives an empty text.
 * @param unit Unit of measurement; empty when the entity has none.
 * @param decimals Decimals to show, or VALUE_DECIMALS_UNKNOWN to show the number as received.
 * @param out Destination buffer.
 * @param size Size of the destination buffer, null included.
 * @return false when the value is a number that rounds to zero, true otherwise.
 */
bool entity_value_format(const char *state, const char *unit, uint8_t decimals, char *out, size_t size);

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_SUBSCRIBE
