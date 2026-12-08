// page_values.h

#pragma once

#ifdef NSPANEL_EASY_SUBSCRIBE

#include <cstdint>
#include <string>
#include <vector>

#include "api_subscriptions.h"  // For SubBinding and SubRuntime

/**
 * @file page_values.h
 * @brief Values of the climate, water heater and entities pages, drawn by the panel from its state subscriptions.
 *
 * Each value is bound to its entity's state, as the Home page values. The Blueprint sends how to show
 * the values of a page (the decimals of the entity's display precision and its unit) when the page
 * opens, so no automation runs when the entities change.
 *
 * A binding names its group as its page ("climate", "water_heater", "humidifier", "entitypage01" to
 * "entitypage04") and its slot as its component ("value01" to "value08"). The water heater page shows
 * either the water heater values or the humidifier values, both on the same components.
 */

namespace esphome::nspanel_easy {

/**
 * @brief Render a subscription binding onto a page value.
 *
 * Stores the state, and draws it while its page is shown.
 *
 * @param binding The binding being rendered.
 * @param rt Runtime state; its raw state is used, so a climate shows its mode rather than its action.
 * @param state Effective state string (unused).
 * @param visible Unused: page values manage their own visibility.
 */
void page_value_sub_render(const SubBinding &binding, const SubRuntime &rt, const char *state, bool visible);

/**
 * @brief Whether a component of a binding is a page value slot.
 *
 * @param component Component of a binding, e.g. "value01".
 * @return true for "value01" to "value08".
 */
bool page_value_is_slot(const char *component);

/**
 * @brief Set how the values of a group are shown, from the Blueprint.
 *
 * Sent with `component_text_list` to page `mem` (id `page_values_format`) when the page opens:
 * the group first, then three items per value: its component, its number of decimals (any number
 * outside 0 to VALUE_DECIMALS_MAX when the Blueprint cannot tell) and its unit.
 * A group of the water heater page also becomes the one shown there.
 *
 * @param txt_list The group, followed by component, decimals and unit for each value.
 */
void page_values_format_set(const std::vector<std::string> &txt_list);

/**
 * @brief Draw the values of a page again, as it opens.
 *
 * The display resets the components of a page when it loads, so everything is written again.
 *
 * @param page_id Id of the page being opened.
 */
void page_values_page_opened(uint8_t page_id);

/**
 * @brief Set whether a value of the climate or water heater page that rounds to zero is hidden, with its icon.
 *
 * The same setting as the Home page values (Blueprint input "Values - Hide when zero").
 *
 * @param hide true to hide values that round to zero.
 */
void page_values_hide_zero_set(bool hide);

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_SUBSCRIBE
