// page_values.cpp

#ifdef NSPANEL_EASY_SUBSCRIBE

#include "page_values.h"

#include <cctype>
#include <cstdio>
#include <cstring>

#include "esphome/components/nextion/nextion.h"
#include "esphome/components/text_sensor/text_sensor.h"  // For the state of detailed_entity_sensor
#include "esphome/core/helpers.h"                        // For ExternalRAMAllocator and parse_number
#include "esphome/core/log.h"

#include "base.h"                // For fire_ha_event and system_flags
#include "entity_value.h"        // For entity_value_format and VALUE_DECIMALS_*
#include "nextion_components.h"  // For nextion_display and detailed_entity_sensor
#include "pages.h"               // For current_page_id and get_page_id

#ifdef NSPANEL_EASY_PAGE_ENTITIES
#include "page_entities.h"  // For entities_value_text_set
#endif                      // NSPANEL_EASY_PAGE_ENTITIES

namespace esphome::nspanel_easy {

static const char *const TAG = "nspanel.page.values";

/// @brief A group of values: the slots one binding page drives on one display page.
struct PageValueGroup {
  const char *name;  ///< Page of the bindings and of the format sent by the Blueprint
  const char *page;  ///< Display page the values are drawn on
  uint8_t first;     ///< First slot of the group
  uint8_t count;     ///< Number of slots (value01 to valueNN)
  bool hide_zero;    ///< Follows "Values - Hide when zero"; the entities pages always show their values
  bool shared;       ///< Shares its display page with another group; drawn only while selected
  bool entities;     ///< On an entities page, where the font follows the length of the text
};

/// @brief Every group of values. The slots are numbered across the groups, in this order.
static constexpr PageValueGroup PAGE_VALUE_GROUPS[] = {
    {"climate", "climate", 0, 4, true, false, false},
    {"water_heater", "water_heater", 4, 4, true, true, false},
    {"humidifier", "water_heater", 8, 4, true, true, false},
    {"entitypage01", "entitypage01", 12, 8, false, false, true},
    {"entitypage02", "entitypage02", 20, 8, false, false, true},
    {"entitypage03", "entitypage03", 28, 8, false, false, true},
    {"entitypage04", "entitypage04", 36, 8, false, false, true},
};
static constexpr size_t PAGE_VALUE_GROUP_COUNT = sizeof(PAGE_VALUE_GROUPS) / sizeof(PAGE_VALUE_GROUPS[0]);

/// @brief Total number of slots, across every group.
static constexpr uint8_t PAGE_VALUE_SLOTS = 44;
static_assert(PAGE_VALUE_GROUPS[PAGE_VALUE_GROUP_COUNT - 1].first +
                      PAGE_VALUE_GROUPS[PAGE_VALUE_GROUP_COUNT - 1].count ==
                  PAGE_VALUE_SLOTS,
              "PAGE_VALUE_SLOTS must match the groups");

/// @brief Most slots of one group ("value01" to "value08").
static constexpr uint8_t PAGE_VALUE_GROUP_MAX = 8;

/// @brief Longest text written to a value component, null included (txt_maxl of entitypageNN.valueNN is 30).
static constexpr size_t PAGE_VALUE_TEXT_LEN = 31;

/// @brief Longest unit kept for a value, null included.
static constexpr size_t PAGE_VALUE_UNIT_LEN = 16;

/// @brief What the panel knows and last drew for a page value.
struct PageValueState {
  char state[SUB_STATE_LEN];       ///< Last state received; empty before the first one
  char unit[PAGE_VALUE_UNIT_LEN];  ///< Unit of measurement, from the Blueprint; empty when the entity has none
  char text[PAGE_VALUE_TEXT_LEN];  ///< Text last written to the component
  uint8_t decimals;                ///< Decimals to show, or VALUE_DECIMALS_UNKNOWN
  bool bound;                      ///< Drawn from a subscription
  bool format_known;               ///< The Blueprint has sent the decimals and the unit
  bool asked;                      ///< The format was already asked to the Blueprint
  bool text_sent;                  ///< The text was written since the page opened
  Visibility shown;                ///< Whether the value and its icon are shown since the page opened
};

/// @brief One entry per slot, in PSRAM; allocated when the first value is bound.
static std::vector<PageValueState, ExternalRAMAllocator<PageValueState>> page_value_states;

/// @brief Whether a value of a group that follows the setting is hidden when it rounds to zero.
static bool page_values_hide_zero = false;

/// @brief Group shown on the water heater page (index in PAGE_VALUE_GROUPS), or -1 until one is known.
static int8_t page_values_shared_group = -1;

/**
 * @brief Find a group by the name used by its bindings and by the Blueprint.
 *
 * @param name Group name, e.g. "climate".
 * @return Index in PAGE_VALUE_GROUPS, or -1 when there is no such group.
 */
static int8_t page_value_group_find(const char *name) {
  for (size_t idx = 0; idx < PAGE_VALUE_GROUP_COUNT; ++idx) {
    if (strcmp(PAGE_VALUE_GROUPS[idx].name, name) == 0) {
      return static_cast<int8_t>(idx);
    }  // if (found)
  }  // for each group
  return -1;
}

/**
 * @brief Slot number of a value component.
 *
 * @param component "value01" to "value08", without a role suffix.
 * @return One-based slot number, or 0 when the component is not a value slot.
 */
static uint8_t page_value_number(const char *component) {
  if (strncmp(component, "value", 5) != 0 || !isdigit(static_cast<unsigned char>(component[5])) ||
      !isdigit(static_cast<unsigned char>(component[6])) || component[7] != '\0') {
    return 0;
  }  // if (not "valueNN")
  const uint8_t number = static_cast<uint8_t>((component[5] - '0') * 10 + (component[6] - '0'));
  return (number >= 1 && number <= PAGE_VALUE_GROUP_MAX) ? number : 0;
}

bool page_value_is_slot(const char *component) { return page_value_number(component) != 0; }

/// @brief Allocate the slots, once. Returns false when the allocation failed.
static bool page_value_states_ready() {
  if (page_value_states.size() == PAGE_VALUE_SLOTS) {
    return true;
  }  // if (already allocated)
  PageValueState empty{};
  empty.decimals = VALUE_DECIMALS_UNKNOWN;
  empty.shown = Visibility::UNKNOWN;
  page_value_states.assign(PAGE_VALUE_SLOTS, empty);
  if (page_value_states.size() != PAGE_VALUE_SLOTS) {
    ESP_LOGE(TAG, "Could not allocate the page values");
    return false;
  }  // if (allocation failed)
  return true;
}

/**
 * @brief Whether the values of a group can be drawn now: its page is shown, and selected if shared.
 *
 * @param group_idx Index in PAGE_VALUE_GROUPS.
 */
static bool page_value_group_drawable(size_t group_idx) {
  const PageValueGroup &group = PAGE_VALUE_GROUPS[group_idx];
  if (nextion_display == nullptr || current_page_id != get_page_id(group.page)) {
    return false;
  }  // if (page not shown)
  if (group.shared && page_values_shared_group != static_cast<int8_t>(group_idx)) {
    return false;
  }  // if (the other group is shown there)
  return true;
}

/**
 * @brief Show or hide a value and its icon, on the page being shown.
 *
 * @param state The slot.
 * @param component Value component, e.g. "value01".
 * @param visible true to show them.
 */
static void page_value_visibility(PageValueState &state, const char *component, bool visible) {
  const Visibility wanted = visible ? Visibility::SHOWN : Visibility::HIDDEN;
  if (state.shown == wanted) {
    return;
  }  // if (unchanged)
  state.shown = wanted;
  char icon[16];  // "value08_icon" + null terminator
  snprintf(icon, sizeof(icon), "%s_icon", component);
  nextion_display->set_component_visibility(component, visible);
  nextion_display->set_component_visibility(icon, visible);
}

/**
 * @brief Draw one value, when its page is shown and its format is known.
 *
 * @param group_idx Index in PAGE_VALUE_GROUPS.
 * @param number One-based slot number within the group.
 */
static void page_value_draw(size_t group_idx, uint8_t number) {
  const PageValueGroup &group = PAGE_VALUE_GROUPS[group_idx];
  PageValueState &state = page_value_states[group.first + number - 1];
  if (!state.bound || !state.format_known || !page_value_group_drawable(group_idx)) {
    return;
  }  // if (nothing to draw now)

  char component[8];  // "value08" + null terminator
  snprintf(component, sizeof(component), "value%02u", static_cast<unsigned>(number));
  char text[PAGE_VALUE_TEXT_LEN];
  const bool non_zero = entity_value_format(state.state, state.unit, state.decimals, text, sizeof(text));
  if (group.hide_zero && page_values_hide_zero && !non_zero) {
    page_value_visibility(state, component, false);
    return;
  }  // if (hidden at zero)
  if (!state.text_sent || strcmp(state.text, text) != 0) {
    state.text_sent = true;
    memcpy(state.text, text, sizeof(state.text));
#ifdef NSPANEL_EASY_PAGE_ENTITIES
    if (group.entities) {
      entities_value_text_set(component, state.text);  // Also picks the font for the length of the text
    } else {
      nextion_display->set_component_text(component, state.text);
    }  // if (entities page)
#else   // NSPANEL_EASY_PAGE_ENTITIES
    nextion_display->set_component_text(component, state.text);
#endif  // NSPANEL_EASY_PAGE_ENTITIES
  }  // if (text changed)
  if (group.hide_zero) {
    page_value_visibility(state, component, true);
  }  // if (visibility managed)
}

/**
 * @brief Draw every value of a group.
 *
 * @param group_idx Index in PAGE_VALUE_GROUPS.
 */
static void page_value_group_draw(size_t group_idx) {
  for (uint8_t number = 1; number <= PAGE_VALUE_GROUPS[group_idx].count; ++number) {
    page_value_draw(group_idx, number);
  }  // for each slot
}

void page_value_sub_render(const SubBinding &binding, const SubRuntime &rt, const char * /*state*/, bool /*visible*/) {
  const int8_t group_idx = page_value_group_find(binding.page);
  const uint8_t number = page_value_number(binding.component);
  if (group_idx < 0 || number == 0 || number > PAGE_VALUE_GROUPS[group_idx].count) {
    ESP_LOGW(TAG, "'%s.%s' is not a page value", binding.page, binding.component);
    return;
  }  // if (not a slot)
  if (!page_value_states_ready()) {
    return;
  }  // if (no storage)
  PageValueState &state = page_value_states[PAGE_VALUE_GROUPS[group_idx].first + number - 1];
  state.bound = true;
  strncpy(state.state, rt.state, sizeof(state.state) - 1);  // The raw state: a climate shows its mode
  state.state[sizeof(state.state) - 1] = '\0';

  // A number that arrived after the format was sent without decimals (its entity had no value then):
  // ask for the format of the group again, once, while the page is shown
  if (state.format_known && state.decimals == VALUE_DECIMALS_UNKNOWN && !state.asked && system_flags.blueprint_ready &&
      page_value_group_drawable(group_idx) && parse_number<float>(state.state).has_value()) {
    state.asked = true;
    fire_ha_event("page_value_format", {{"page", PAGE_VALUE_GROUPS[group_idx].name}});
  }  // if (decimals needed)

  page_value_draw(group_idx, number);
}

void page_values_format_set(const std::vector<std::string> &txt_list) {
  if (txt_list.empty()) {
    return;
  }  // if (nothing sent)
  const int8_t group_idx = page_value_group_find(txt_list[0].c_str());
  if (group_idx < 0) {
    ESP_LOGW(TAG, "Unknown group of values: '%s'", txt_list[0].c_str());
    return;
  }  // if (unknown group)
  if ((txt_list.size() - 1) % 3 != 0) {
    ESP_LOGW(TAG, "Format of '%s': %zu items, expected 3 per value", txt_list[0].c_str(), txt_list.size() - 1);
  }  // if (incomplete list)
  if (!page_value_states_ready()) {
    return;
  }  // if (no storage)
  const PageValueGroup &group = PAGE_VALUE_GROUPS[group_idx];
  if (group.shared && current_page_id == get_page_id(group.page)) {
    page_values_shared_group = group_idx;  // The page opened with the entity of this group
  }  // if (shared page shown)

  for (size_t item = 1; item + 2 < txt_list.size(); item += 3) {
    const uint8_t number = page_value_number(txt_list[item].c_str());
    if (number == 0 || number > group.count) {
      ESP_LOGW(TAG, "'%s.%s' is not a page value", group.name, txt_list[item].c_str());
      continue;
    }  // if (not a slot)
    PageValueState &state = page_value_states[group.first + number - 1];
    const optional<int32_t> decimals = parse_number<int32_t>(txt_list[item + 1]);
    state.decimals = (decimals.has_value() && *decimals >= 0 && *decimals <= VALUE_DECIMALS_MAX)
                         ? static_cast<uint8_t>(*decimals)
                         : VALUE_DECIMALS_UNKNOWN;
    if (state.decimals != VALUE_DECIMALS_UNKNOWN) {
      state.asked = false;  // Known now; a later loss is asked again
    }  // if (known)
    strncpy(state.unit, txt_list[item + 2].c_str(), sizeof(state.unit) - 1);
    state.unit[sizeof(state.unit) - 1] = '\0';
    state.format_known = true;
  }  // for each value
  page_value_group_draw(static_cast<size_t>(group_idx));
}

void page_values_page_opened(uint8_t page_id) {
  if (page_value_states.size() != PAGE_VALUE_SLOTS) {
    return;
  }  // if (no value bound yet)
  bool shared_page = false;
  for (size_t group_idx = 0; group_idx < PAGE_VALUE_GROUP_COUNT; ++group_idx) {
    const PageValueGroup &group = PAGE_VALUE_GROUPS[group_idx];
    if (get_page_id(group.page) != page_id) {
      continue;
    }  // if (another page)
    shared_page = shared_page || group.shared;
    for (uint8_t slot = group.first; slot < group.first + group.count; ++slot) {
      page_value_states[slot].text_sent = false;  // The page was loaded again: its components are reset
      page_value_states[slot].shown = Visibility::UNKNOWN;
      page_value_states[slot].asked = false;
    }  // for each slot
  }  // for each group
  if (shared_page) {
    // The entity of the page tells which values it shows, when it is already known; otherwise the
    // Blueprint tells it with the format it sends as the page opens
    page_values_shared_group = -1;
    const std::string entity = (detailed_entity_sensor != nullptr) ? detailed_entity_sensor->state : "";
    if (entity.compare(0, 13, "water_heater.") == 0) {
      page_values_shared_group = page_value_group_find("water_heater");
    } else if (entity.compare(0, 11, "humidifier.") == 0) {
      page_values_shared_group = page_value_group_find("humidifier");
    }  // if (entity known)
  }  // if (water heater page)
  for (size_t group_idx = 0; group_idx < PAGE_VALUE_GROUP_COUNT; ++group_idx) {
    if (get_page_id(PAGE_VALUE_GROUPS[group_idx].page) == page_id) {
      page_value_group_draw(group_idx);
    }  // if (group of this page)
  }  // for each group
}

void page_values_hide_zero_set(bool hide) {
  if (page_values_hide_zero == hide) {
    return;
  }  // if (unchanged)
  page_values_hide_zero = hide;
  if (page_value_states.size() != PAGE_VALUE_SLOTS) {
    return;
  }  // if (no value bound yet)
  for (size_t group_idx = 0; group_idx < PAGE_VALUE_GROUP_COUNT; ++group_idx) {
    if (PAGE_VALUE_GROUPS[group_idx].hide_zero) {
      page_value_group_draw(group_idx);
    }  // if (follows the setting)
  }  // for each group
}

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_SUBSCRIBE
