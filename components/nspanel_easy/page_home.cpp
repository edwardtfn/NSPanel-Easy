// page_home.cpp

#ifdef NSPANEL_EASY_PAGE_HOME

#include "page_home.h"

#include <cctype>
#include <cinttypes>

#include "esphome/components/nextion/nextion.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"

#include "base.h"
#include "nextion_components.h"

#ifdef NSPANEL_EASY_SUBSCRIBE

#include <cstdio>
#include <cstdlib>
#include <strings.h>

#include "text.h"

#endif  // NSPANEL_EASY_SUBSCRIBE

namespace esphome::nspanel_easy {

static const char *const TAG = "nspanel.page.home";

uint8_t parse_home_button_index(const char *component) {
  constexpr uint8_t PREFIX_LEN = 6;  // strlen("button")
  if (strlen(component) != PREFIX_LEN + 2 || strncmp(component, "button", PREFIX_LEN) != 0) {
    return UINT8_MAX;
  }
  const char tens = component[PREFIX_LEN];
  const char units = component[PREFIX_LEN + 1];
  if (!std::isdigit(static_cast<unsigned char>(tens)) || !std::isdigit(static_cast<unsigned char>(units))) {
    return UINT8_MAX;
  }
  const uint8_t number = static_cast<uint8_t>(((tens - '0') * 10) + (units - '0'));
  if (number < 1 || number > HOME_BUTTON_COUNT) {
    return UINT8_MAX;
  }
  return static_cast<uint8_t>(number - 1);
}

uint32_t home_vis_mask = 0;

/// @brief Bits changed while home was not the current page, re-applied live on entry.
static uint32_t home_vis_pending = 0;

/// @brief Mask used when none is stored: the indoor temperature only (bit 0, see HOME_VIS_BITS).
static constexpr uint32_t HOME_VIS_DEFAULT = 1U << 0;

/**
 * @brief Preference handle for the persisted vis_home mask.
 *
 * @return Preference object for the mask.
 */
static ESPPreferenceObject home_vis_pref() {
  return global_preferences->make_preference<uint32_t>(fnv1_hash("nspanel_easy_home_vis_mask"));
}

bool home_vis_set(const char *component, bool visible) {
  if (nextion_display == nullptr) {
    return false;  // Boot has not handed the display over yet
  }

  for (const auto &entry : HOME_VIS_BITS) {
    if (strcmp(component, entry.component) != 0) {
      continue;
    }

    const uint32_t bit = (1UL << entry.bit);
    const uint32_t updated = visible ? (home_vis_mask | bit) : (home_vis_mask & ~bit);
    if (updated == home_vis_mask) {
      return false;  // Nothing changed; avoid a redundant Nextion write
    }
    home_vis_mask = updated;
    // Only the cache is written here; flash is written on the preferences flush, and only on change
    if (!home_vis_pref().save(&home_vis_mask)) {
      ESP_LOGW(TAG, "Home visibility not stored");
    }
    nextion_display->send_command_printf("vis_home=%" PRIu32, home_vis_mask);
    if (!is_home_page()) {
      // The page may already be loading, with Preinitialize applying the previous mask
      home_vis_pending |= bit;
    }  // if (!is_home_page())
    return true;
  }  // for each known home component

  ESP_LOGW(TAG, "'%s' has no visibility bit", component);
  return false;
}

void home_vis_restore() {
  uint32_t stored = 0;
  if (!home_vis_pref().load(&stored)) {
    // Nothing stored yet, e.g. the first boot after an update: show the indoor temperature, which the panel
    // fills from its own sensor and which opens the climate page, until the Blueprint sends the configured mask
    home_vis_mask = HOME_VIS_DEFAULT;
    ESP_LOGD(TAG, "No stored home visibility, using the default: 0x%05" PRIX32, home_vis_mask);
    return;
  }
  home_vis_mask = stored;
  ESP_LOGD(TAG, "Home visibility restored: 0x%05" PRIX32, home_vis_mask);
}

void home_vis_resend() {
  if (nextion_display == nullptr) {
    ESP_LOGE(TAG, "Missing Nextion display pointer");
    return;
  }

  // Unconditional: home_vis_set() suppresses unchanged writes, so a display
  // restart needs the mask pushed again even though the shadow is unchanged.
  nextion_display->send_command_printf("vis_home=%" PRIu32, home_vis_mask);

  if (!is_home_page()) {
    return;  // The page's Preinitialize event will apply the mask on entry
  }

  // The page is already showing, so its Preinitialize event has run with
  // whatever the mask held at the time. Writing the variable does not repaint,
  // so each bit is applied to the live components as well.
  for (const auto &entry : HOME_VIS_BITS) {
    const bool visible = ((home_vis_mask >> entry.bit) & 1U) != 0;
    nextion_display->set_component_visibility(entry.component, visible);
  }
  home_vis_pending = 0;  // Every bit was just applied live
}

void home_vis_apply_pending() {
  if (home_vis_pending == 0) {
    return;  // Nothing changed while away
  }
  if (nextion_display == nullptr) {
    ESP_LOGE(TAG, "Missing Nextion display pointer");
    return;
  }
  if (!is_home_page()) {
    return;  // Keep the bits for the next entry
  }

  // A bit that changed after the page command was sent reached the display
  // after Preinitialize had walked the mask, so the page may show its previous
  // state. Only the changed bits are applied, companions included.
  for (const auto &entry : HOME_VIS_BITS) {
    if (((home_vis_pending >> entry.bit) & 1U) == 0) {
      continue;
    }
    const bool visible = ((home_vis_mask >> entry.bit) & 1U) != 0;
    nextion_display->set_component_visibility(entry.component, visible);
  }  // for each known home component
  home_vis_pending = 0;
}

/// @brief Blueprint default colour of the home values and their icons (RGB 200, 204, 200).
static constexpr uint16_t HOME_VALUE_COLOR_DEFAULT = Colors::RGB565_GRAY_LIGHT;

/// @brief A home value or value icon, as the blueprint names it and as it is painted.
struct HomeValueTarget {
  const char *component;  ///< Unscoped name, as the blueprint sends it
  const char *target;     ///< Scoped name, which resolves from any page
};

/// @brief Every home value and value icon, in the order of home_value_colors.
static constexpr HomeValueTarget HOME_VALUE_TARGETS[] = {
    {"value01", hmi::home::VALUE01.name}, {"value01_icon", hmi::home::VALUE01_ICON.name},
    {"value02", hmi::home::VALUE02.name}, {"value02_icon", hmi::home::VALUE02_ICON.name},
    {"value03", hmi::home::VALUE03.name}, {"value03_icon", hmi::home::VALUE03_ICON.name},
    {"value04", hmi::home::VALUE04.name}, {"value04_icon", hmi::home::VALUE04_ICON.name},
};
static constexpr size_t HOME_VALUE_TARGET_COUNT = sizeof(HOME_VALUE_TARGETS) / sizeof(HOME_VALUE_TARGETS[0]);
static_assert(HOME_VALUE_TARGET_COUNT == HOME_VALUE_COUNT * 2, "One label and one icon per home value");

/// @brief Shadowed colours, parallel to HOME_VALUE_TARGETS. Not persisted: the blueprint pushes them on every boot.
static uint16_t home_value_colors[HOME_VALUE_TARGET_COUNT] = {
    HOME_VALUE_COLOR_DEFAULT, HOME_VALUE_COLOR_DEFAULT, HOME_VALUE_COLOR_DEFAULT, HOME_VALUE_COLOR_DEFAULT,
    HOME_VALUE_COLOR_DEFAULT, HOME_VALUE_COLOR_DEFAULT, HOME_VALUE_COLOR_DEFAULT, HOME_VALUE_COLOR_DEFAULT,
};

bool home_value_color_store(const char *component, uint16_t color) {
  for (size_t idx = 0; idx < HOME_VALUE_TARGET_COUNT; ++idx) {
    if (strcmp(component, HOME_VALUE_TARGETS[idx].component) == 0) {
      home_value_colors[idx] = color;
      return true;
    }
  }  // for each home value target
  return false;
}

bool home_value_color_get(uint8_t idx, bool icon, uint16_t &color) {
  if (idx >= HOME_VALUE_COUNT) {
    return false;
  }  // if (not a slot)
  // HOME_VALUE_TARGETS holds each value followed by its icon
  const uint16_t stored = home_value_colors[idx * 2 + (icon ? 1 : 0)];
  if (stored == HOME_VALUE_COLOR_DEFAULT) {
    return false;
  }  // if (default colour)
  color = stored;
  return true;
}

void home_values_paint() {
  if (nextion_display == nullptr) {
    return;  // Boot has not handed the display over yet
  }

  // Scoped names: this also runs while another page is showing.
  for (size_t idx = 0; idx < HOME_VALUE_TARGET_COUNT; ++idx) {
    const uint16_t color = api_stale ? Colors::RGB565_GRAY_DARK : home_value_colors[idx];
    nextion_display->set_component_font_color(HOME_VALUE_TARGETS[idx].target, color);
  }  // for each home value target
}

#ifdef NSPANEL_EASY_SUBSCRIBE

HomeButtonState home_button_states[HOME_BUTTON_COUNT] = {};

bool indoor_temp_bound = false;
bool indoor_temp_valid = false;
std::function<void()> indoor_temp_fallback;

/// @brief Last rendered text for each subscribed temperature component.
static char indoor_temp_text[TEMP_TEXT_LEN] = {};
static char outdoor_temp_text[TEMP_TEXT_LEN] = {};

/// @brief Whether the outdoor temperature component is currently shown.
static Visibility outdoor_temp_shown = Visibility::UNKNOWN;

/**
 * @brief Build the scoped Nextion name for a home custom button.
 *
 * Home is a global page and its buttons are global components, so the scoped
 * form resolves from any page. That is what allows a state change arriving
 * while another page is showing to be applied straight away, rather than
 * waiting for a repaint on entry.
 *
 * @param idx Zero-based slot index.
 * @param out Destination buffer.
 * @param size Size of the destination buffer.
 */
static void home_button_target(uint8_t idx, char *out, size_t size) {
  snprintf(out, size, "home.button%02" PRIu8, static_cast<uint8_t>(idx + 1));
}

/**
 * @brief Show or hide a home custom button, on the live page as well.
 *
 * home_vis_set() only updates the vis_home mask, which the page applies on its
 * next load, so the live component is written too while home is showing.
 *
 * @param component Unscoped component name, e.g. "button01".
 * @param visible Whether the button should be shown.
 */
static void home_button_visibility(const char *component, bool visible) {
  if (home_vis_set(component, visible) && is_home_page()) {
    nextion_display->set_component_visibility(component, visible);
  }  // if (changed && is_home_page())
}

void home_button_hide_unbound() {
  if (nextion_display == nullptr) {
    ESP_LOGE(TAG, "Missing Nextion display pointer");
    return;
  }

  char component[9];  // "buttonNN" + null terminator
  for (uint8_t idx = 0; idx < HOME_BUTTON_COUNT; ++idx) {
    snprintf(component, sizeof(component), "button%02" PRIu8, static_cast<uint8_t>(idx + 1));
    bool bound = false;
    for (uint16_t sub = 0; sub < sub_count; ++sub) {
      const SubBinding &binding = sub_bindings[sub];
      if (binding.entity[0] != '\0' && strcmp(binding.page, "home") == 0 && strcmp(binding.component, component) == 0) {
        bound = true;
        break;
      }
    }  // for each binding
    if (!bound) {
      home_button_visibility(component, false);
    }  // if (!bound)
  }  // for each custom button slot
}

/**
 * @brief Render a subscription binding onto a home custom button.
 *
 * Unlike a chip, a bound custom button is always visible: it renders the active
 * or the inactive appearance according to the classified state rather than
 * appearing and disappearing.
 *
 * @param binding The binding being rendered.
 * @param rt Runtime state, including blueprint-supplied appearance.
 * @param state Effective state string; hvac_action for climate when usable.
 * @param idx Zero-based slot index, already validated by the caller.
 */
static void home_button_render(const SubBinding &binding, const SubRuntime &rt, const char *state, uint8_t idx) {
  HomeButtonState &button = home_button_states[idx];
  button.bound = true;  // Blocks blueprint pushes for this slot

  // A stale state cannot be trusted, and a tap could not reach Home Assistant
  // anyway. The binding is rendered again once the values are fresh.
  if (api_stale) {
    if (button.shown) {
      button.shown = false;
      home_button_visibility(binding.component, false);
    }  // if (button.shown)
    return;
  }  // if (api_stale)

  // Nothing to draw until a binding push has supplied appearance. Appearance is
  // not persisted, so a button stays as the blueprint last left it until then.
  if (!rt.has_appearance) {
    return;
  }

  // An unavailable entity is handled before anything is resolved: the
  // behaviour is shared with the button pages and the climate custom buttons
  // through UnavailableBehavior, so the three surfaces cannot drift apart.
  const bool unavailable = (rt.last_state == SUB_STATE_UNAVAILABLE);
  if (unavailable && unavailable_behavior == UnavailableBehavior::HIDE) {
    if (button.shown) {
      button.shown = false;
      home_button_visibility(binding.component, false);
    }  // if (button.shown)
    return;
  }  // if (unavailable && HIDE)

  // SUB_STATE_TRANSITIONAL and SUB_STATE_NEITHER both fall to the inactive
  // appearance, matching how an unavailable entity renders today.
  const bool active = (rt.last_state == SUB_STATE_ON);
  const char *icon = active ? rt.icon_on : rt.icon_off;
  uint16_t color = active ? rt.color_on : rt.color_off;

  // An icon pushed by the blueprint (override, or the entity's own icon) wins;
  // otherwise resolve from the domain, device class and state.
  if (icon[0] == '\0') {
    const SubAppearance look = resolve_binding_appearance(binding, state, rt.color_on, rt.color_off);
    if (look.icon != nullptr) {
      icon = look.icon;
      color = look.color;
    }
  }
  if (icon[0] == '\0') {
    ESP_LOGW(TAG, "%s has no icon", binding.component);
    return;
  }

  // Greying happens after resolution so the entity keeps its own icon: the
  // button reads as "this thing, currently unreachable" rather than as a
  // generic placeholder.
  if (unavailable && unavailable_behavior == UnavailableBehavior::INDICATE) {
    color = Colors::RGB565_GRAY_DARK;
  }  // if (unavailable && INDICATE)
  const size_t icon_len = strlen(icon);
  if (icon_len >= sizeof(button.icon)) {
    // A truncated copy would leave the strcmp below permanently unequal, so the
    // renderer would write to the Nextion on every state change.
    ESP_LOGW(TAG, "%s icon does not fit (%zu bytes); skipping", binding.component, icon_len);
    return;
  }

  const bool icon_changed = (strcmp(button.icon, icon) != 0);
  if (icon_changed) {
    memcpy(button.icon, icon, icon_len + 1);  // Length checked above, so the null terminator fits
  }

  const bool color_changed = (button.color != color);
  button.color = color;

  ESP_LOGV(TAG, "%s: icon='%s' color=%" PRIu16 " appearance=%s", binding.component, icon, color,
           YESNO(rt.has_appearance));

  // Scoped writes persist in display RAM and reach the live component when home
  // is showing, so no repaint on page entry is needed.
  char target[14];  // "home.buttonNN" + null terminator
  home_button_target(idx, target, sizeof(target));
  if (icon_changed) {
    nextion_display->set_component_text(target, button.icon);
  }
  if (color_changed) {
    nextion_display->set_component_font_color(target, color);
  }
  if (!button.shown) {
    // A bound button is always visible. The blueprint used to send this with
    // every icon push; nothing else sets it now.
    button.shown = true;
    home_button_visibility(binding.component, true);
  }
}

#ifdef NSPANEL_EASY_USE_WEATHER

void home_weather_resolve() {
  if (nextion_display == nullptr) {
    return;  // Boot has not handed the display over yet
  }

  // Index 0 resolves to a blank picture in both themes, so an unknown or
  // not-yet-received condition needs no visibility handling of its own. A stale
  // condition is hidden the same way, while the stored index is kept so it is
  // drawn again once the values are fresh.
  const uint8_t index = api_stale ? 0 : weather_condition_index;

  // is_new_device is always false: the "Easy" TFT project is abandoned.
  const WeatherPicVariant &variant =
      select_weather_variant(get_weather_pics(index), false, current_theme != ThemeMode::LIGHT);
  const uint16_t pic = sun_info.is_up ? variant.sun_up : variant.sun_down;

  ESP_LOGD(TAG, "Update weather pic: %" PRIu16 " (condition %" PRIu8 ", sun up: %s, stale: %s)", pic,
           weather_condition_index, YESNO(sun_info.is_up), YESNO(api_stale));
  nextion_display->set_component_pic(hmi::home::WEATHER.name, static_cast<uint8_t>(pic));
}

/**
 * @brief Render a subscription binding onto the home weather picture.
 *
 * The picture depends on the condition, the sun elevation and the active theme,
 * so the condition is stored and the shared resolver does the rest. The same
 * resolver runs on theme changes and on sunrise/sunset.
 *
 * @param state Raw weather condition string from Home Assistant.
 */
static void home_weather_render(const char *state) {
  const uint8_t index = get_weather_index(state);
  if (index == weather_condition_index) {
    return;  // Nothing changed; avoid a redundant Nextion write
  }
  weather_condition_index = index;
  home_weather_resolve();
}

#endif  // NSPANEL_EASY_USE_WEATHER

/**
 * @brief Format a temperature the way every other page in the project does.
 *
 * Fahrenheit renders without decimals, Celsius with one, matching
 * display_embedded_temp() and the climate page. The value is rendered exactly
 * as Home Assistant reported it: no unit conversion is attempted, since a
 * subscribed entity carries no reliable native unit.
 *
 * @param value Temperature as reported by Home Assistant.
 * @param out Destination buffer.
 * @param size Size of the destination buffer.
 */
static void format_temperature(float value, char *out, size_t size) {
  char buffer[TEMP_TEXT_LEN];
  const char *separator = (units_separator_str != nullptr) ? units_separator_str->c_str() : "";
#if NSPANEL_EASY_HW_TEMPERATURE_IS_FAHRENHEIT
  snprintf(buffer, sizeof(buffer), "%.0f%s\u00b0F", value, separator);
#else   // Celsius
  snprintf(buffer, sizeof(buffer), "%.1f%s\u00b0C", value, separator);
#endif  // NSPANEL_EASY_HW_TEMPERATURE_IS_FAHRENHEIT

  // Guarded indexing: an empty separator would be undefined behaviour here.
  const char decimal =
      (decimal_separator_str == nullptr || decimal_separator_str->empty()) ? '.' : (*decimal_separator_str)[0];
  const std::string adjusted = adjustDecimalSeparator(buffer, decimal);
  strncpy(out, adjusted.c_str(), size - 1);
  out[size - 1] = '\0';
}

/**
 * @brief Render a subscription binding onto the indoor temperature.
 *
 * The subscription owns the component only while it has a usable number. When
 * the bound entity has no value, display_embedded_temp() takes back over and
 * shows the panel's own sensor, so the component is never left blank and needs
 * no visibility handling of its own.
 *
 * @param state Raw state string, or the current_temperature attribute for climate.
 */
static void home_indoor_temp_render(const char *state) {
  indoor_temp_bound = true;

  // A stale value cannot be trusted, so it is handled like an unusable one and
  // the panel's own sensor takes over until the values are fresh again.
  const optional<float> value = api_stale ? optional<float>{} : parse_number<float>(state);
  if (!value.has_value()) {
    // Unavailable, unknown, empty, stale or simply not a number. Hand the component
    // back rather than waiting for the next embedded sensor publication, which
    // can be minutes away.
    if (indoor_temp_valid) {
      indoor_temp_valid = false;
      indoor_temp_text[0] = '\0';
      ESP_LOGD(TAG, "Indoor temperature unavailable; falling back to the embedded sensor");
      if (indoor_temp_fallback) {
        indoor_temp_fallback();
      }
    }
    return;
  }

  indoor_temp_valid = true;
  char text[TEMP_TEXT_LEN];
  format_temperature(*value, text, sizeof(text));
  if (strcmp(indoor_temp_text, text) == 0) {
    return;  // Nothing changed; avoid a redundant Nextion write
  }
  strncpy(indoor_temp_text, text, sizeof(indoor_temp_text) - 1);
  indoor_temp_text[sizeof(indoor_temp_text) - 1] = '\0';

  nextion_display->set_component_text(hmi::home::INDR_TEMP.name, indoor_temp_text);
}

/**
 * @brief Render a subscription binding onto the outdoor temperature.
 *
 * Shown while the bound entity reports a usable number, hidden otherwise. There
 * is no local fallback for this component, so hiding it is the only sensible
 * response to an unavailable entity.
 *
 * @param state Raw state string, or the temperature attribute for weather.
 */
static void home_outdoor_temp_render(const char *state) {
  const auto value = parse_number<float>(state);
  const bool visible = value.has_value();

  if (visible) {
    char text[TEMP_TEXT_LEN];
    format_temperature(*value, text, sizeof(text));
    if (strcmp(outdoor_temp_text, text) != 0) {
      strncpy(outdoor_temp_text, text, sizeof(outdoor_temp_text) - 1);
      outdoor_temp_text[sizeof(outdoor_temp_text) - 1] = '\0';
      nextion_display->set_component_text(hmi::home::OUTDOOR_TEMP.name, outdoor_temp_text);
    }
  } else {
    outdoor_temp_text[0] = '\0';
  }

  const Visibility wanted = visible ? Visibility::SHOWN : Visibility::HIDDEN;
  if (outdoor_temp_shown == wanted) {
    return;  // Visibility unchanged
  }
  outdoor_temp_shown = wanted;

  // The mask persists visibility across page loads; the scoped vis command
  // reaches the live component when home is the visible page.
  home_vis_set("outdoor_temp", visible);
  nextion_display->set_component_visibility(hmi::home::OUTDOOR_TEMP.name, visible);
}

// ---------------------------------------------------------------------------
// Home values (value01 to value04)
//
// Each value is drawn from two bindings of its entity: its state (component
// "valueNN") and its `unit_of_measurement` attribute (component "valueNN:u").
// A number is shown with the decimals the Blueprint sends (the entity's display
// precision) and the unit; any other state is shown as text.
// ---------------------------------------------------------------------------

/// @brief Longest text of a home value component, null included (txt_maxl of home.valueNN is 30).
static constexpr size_t HOME_VALUE_TEXT_LEN = 31;

/// @brief Longest unit kept for a home value, null included.
static constexpr size_t HOME_VALUE_UNIT_LEN = 16;

/// @brief What the panel knows and last drew for a home value.
struct HomeValueState {
  char state[SUB_STATE_LEN];       ///< Last state received; empty before the first one
  char unit[HOME_VALUE_UNIT_LEN];  ///< Unit of measurement; empty when the entity has none
  char text[HOME_VALUE_TEXT_LEN];  ///< Text last written to the component
  char icon[4];                    ///< Icon last written to the component
  uint8_t decimals;                ///< Decimals to show, or HOME_VALUE_DECIMALS_UNKNOWN
  bool bound;                      ///< Drawn from a subscription
  bool asked;                      ///< The number of decimals was already asked to the Blueprint
  bool text_sent;                  ///< The text was written to the component since the start
  Visibility shown;                ///< Whether the value and its icon are shown
};
static_assert(sizeof(HomeValueState::icon) >= 4, "Icons are BMP private-use codepoints: 3 bytes + null");

/// @brief One entry per home value slot.
static HomeValueState home_value_states[HOME_VALUE_COUNT] = {
    {{}, {}, {}, {}, HOME_VALUE_DECIMALS_UNKNOWN, false, false, false, Visibility::UNKNOWN},
    {{}, {}, {}, {}, HOME_VALUE_DECIMALS_UNKNOWN, false, false, false, Visibility::UNKNOWN},
    {{}, {}, {}, {}, HOME_VALUE_DECIMALS_UNKNOWN, false, false, false, Visibility::UNKNOWN},
    {{}, {}, {}, {}, HOME_VALUE_DECIMALS_UNKNOWN, false, false, false, Visibility::UNKNOWN},
};

/// @brief Whether a value that rounds to zero is hidden, with its icon.
static bool home_values_hide_zero = false;

/// @brief Texts for the states the panel translates by itself; the raw state until they are set.
static std::string home_value_text_unavailable = "unavailable";
static std::string home_value_text_unknown = "unknown";
static std::string home_value_text_on = "on";
static std::string home_value_text_off = "off";

/**
 * @brief Slot index of a home value component.
 *
 * @param component Component of a binding: "value01" to "value04", or the same with a role suffix (":u").
 * @param role Receives the role suffix character, or '\0' for the state binding.
 * @return Zero-based slot index, or UINT8_MAX when the component is not a home value.
 */
static uint8_t parse_home_value_index(const char *component, char &role) {
  role = '\0';
  if (strncmp(component, "value", 5) != 0 || !isdigit(static_cast<unsigned char>(component[5])) ||
      !isdigit(static_cast<unsigned char>(component[6]))) {
    return UINT8_MAX;
  }  // if (not "valueNN")
  const uint8_t number = static_cast<uint8_t>((component[5] - '0') * 10 + (component[6] - '0'));
  if (number < 1 || number > HOME_VALUE_COUNT) {
    return UINT8_MAX;
  }  // if (not a slot)
  if (component[7] == ':' && component[8] != '\0' && component[9] == '\0') {
    role = component[8];
  } else if (component[7] != '\0') {
    return UINT8_MAX;
  }  // if (role suffix)
  return static_cast<uint8_t>(number - 1);
}

/// @brief Whether a state or attribute holds no usable value.
static bool home_value_unusable(const char *value) {
  return value[0] == '\0' || strcasecmp(value, "none") == 0 || strcasecmp(value, "unknown") == 0 ||
         strcasecmp(value, "unavailable") == 0;
}

/// @brief Show or hide a home value and its icon, which share one visibility bit.
static void home_value_visibility(uint8_t idx, bool visible) {
  HomeValueState &value = home_value_states[idx];
  const Visibility wanted = visible ? Visibility::SHOWN : Visibility::HIDDEN;
  if (value.shown == wanted) {
    return;
  }  // if (unchanged)
  value.shown = wanted;
  // The mask keeps it across page changes; the live components are written while home is showing
  home_vis_set(HOME_VALUE_TARGETS[idx * 2].component, visible);
  if (is_home_page()) {
    nextion_display->set_component_visibility(HOME_VALUE_TARGETS[idx * 2].component, visible);
    nextion_display->set_component_visibility(HOME_VALUE_TARGETS[idx * 2 + 1].component, visible);
  }  // if (is_home_page())
}

/**
 * @brief Build the text of a home value from its state, unit and decimals.
 *
 * @param value The slot.
 * @param out Destination buffer, of HOME_VALUE_TEXT_LEN bytes.
 * @return false when the value is a number that rounds to zero, true otherwise.
 */
static bool home_value_format(const HomeValueState &value, char *out) {
  const char *state = value.state;
  std::string text;
  bool non_zero = true;
  const optional<float> number = parse_number<float>(state);
  if (state[0] == '\0') {
    text.clear();  // Nothing received yet, e.g. after a restart before Home Assistant connects
  } else if (strcasecmp(state, "unavailable") == 0) {
    text = home_value_text_unavailable;
  } else if (strcasecmp(state, "unknown") == 0 || strcasecmp(state, "none") == 0) {
    text = home_value_text_unknown;
  } else if (number.has_value()) {
    char buffer[24];
    if (value.decimals <= HOME_VALUE_DECIMALS_MAX) {
      snprintf(buffer, sizeof(buffer), "%.*f", static_cast<int>(value.decimals), static_cast<double>(*number));
      non_zero = (strtof(buffer, nullptr) != 0.0f);
    } else {
      // Decimals not known yet: as Home Assistant reports it
      strncpy(buffer, state, sizeof(buffer) - 1);
      buffer[sizeof(buffer) - 1] = '\0';
      non_zero = (*number != 0.0f);
    }  // if (decimals known)
    // Guarded indexing: an empty separator would be undefined behaviour here
    const char decimal =
        (decimal_separator_str == nullptr || decimal_separator_str->empty()) ? '.' : (*decimal_separator_str)[0];
    text = adjustDecimalSeparator(buffer, decimal);
    if (value.unit[0] != '\0') {
      text += (units_separator_str != nullptr) ? units_separator_str->c_str() : "";
      text += value.unit;
    }  // if (unit)
  } else if (strcasecmp(state, "on") == 0) {
    text = home_value_text_on;
  } else if (strcasecmp(state, "off") == 0) {
    text = home_value_text_off;
  } else {
    text = state;  // Any other text, as Home Assistant reports it
  }  // if (kind of state)

  // The component holds HOME_VALUE_TEXT_LEN - 1 bytes: cut at a character boundary, never inside a UTF-8 sequence
  size_t length = text.size();
  if (length > HOME_VALUE_TEXT_LEN - 1) {
    length = HOME_VALUE_TEXT_LEN - 1;
    while (length > 0 && (static_cast<unsigned char>(text[length]) & 0xC0) == 0x80) {
      --length;
    }  // while (inside a UTF-8 sequence)
  }  // if (too long)
  memcpy(out, text.data(), length);
  out[length] = '\0';
  return non_zero;
}

/**
 * @brief Draw the text of a home value, and show or hide it.
 *
 * @param idx Zero-based slot index.
 */
static void home_value_draw(uint8_t idx) {
  HomeValueState &value = home_value_states[idx];
  if (!value.bound || nextion_display == nullptr) {
    return;
  }  // if (nothing to draw)
  char text[HOME_VALUE_TEXT_LEN];
  const bool non_zero = home_value_format(value, text);
  if (home_values_hide_zero && !non_zero) {
    home_value_visibility(idx, false);
    return;
  }  // if (hidden at zero)
  // Always written the first time: after a restart of ESPHome alone, the display still shows the text of
  // before, which an empty text would otherwise match
  if (!value.text_sent || strcmp(value.text, text) != 0) {
    value.text_sent = true;
    memcpy(value.text, text, sizeof(value.text));
    // Scoped name: it persists in display RAM and reaches the live component when home is showing
    nextion_display->set_component_text(HOME_VALUE_TARGETS[idx * 2].target, value.text);
  }  // if (text changed)
  home_value_visibility(idx, true);
}

/**
 * @brief Render a subscription binding onto a home value.
 *
 * @param binding The binding being rendered.
 * @param rt Runtime state, including blueprint-supplied appearance.
 * @param state State of the entity, or its unit of measurement for the ":u" role.
 * @param idx Zero-based slot index, already validated by the caller.
 * @param role Role suffix of the component: '\0' for the state, 'u' for the unit.
 */
static void home_value_render(const SubBinding &binding, const SubRuntime &rt, const char *state, uint8_t idx,
                              char role) {
  HomeValueState &value = home_value_states[idx];
  if (role == 'u') {
    // An entity without a unit reports none; one that lost its attributes keeps the last unit
    const char *unit = home_value_unusable(state) ? "" : state;
    if (strcasecmp(state, "unavailable") == 0 || strcasecmp(state, "unknown") == 0) {
      return;
    }  // if (attribute not available now)
    strncpy(value.unit, unit, sizeof(value.unit) - 1);
    value.unit[sizeof(value.unit) - 1] = '\0';
    home_value_draw(idx);
    return;
  }  // if (unit)
  if (role != '\0') {
    ESP_LOGW(TAG, "'%s' has an unknown role", binding.component);
    return;
  }  // if (unknown role)

  value.bound = true;
  strncpy(value.state, state, sizeof(value.state) - 1);
  value.state[sizeof(value.state) - 1] = '\0';

  // The first number of an entity that had no value when the Blueprint sent its settings: ask for its
  // decimals, once. Before the settings arrive there is nothing to ask, as they bring the decimals.
  if (value.decimals == HOME_VALUE_DECIMALS_UNKNOWN && !value.asked && system_flags.blueprint_ready &&
      parse_number<float>(state).has_value()) {
    value.asked = true;
    fire_ha_event("home_value_format", {{"component", binding.component}});
  }  // if (decimals needed)

  // Icon: the one pushed by the Blueprint (an override), else from the domain, device class and state.
  // Its colour is the one the Blueprint pushes for the component (see home_values_paint).
  const bool active = (rt.last_state == SUB_STATE_ON);
  const char *icon = rt.has_appearance ? (active ? rt.icon_on : rt.icon_off) : "";
  if (icon[0] == '\0') {
    const SubAppearance look = resolve_binding_appearance(binding, state, rt.color_on, rt.color_off);
    if (look.icon != nullptr) {
      icon = look.icon;
    }  // if (resolved)
  }  // if (no pushed icon)
  if (strlen(icon) < sizeof(value.icon) && strcmp(value.icon, icon) != 0) {
    strncpy(value.icon, icon, sizeof(value.icon) - 1);
    value.icon[sizeof(value.icon) - 1] = '\0';
    nextion_display->set_component_text(HOME_VALUE_TARGETS[idx * 2 + 1].target, value.icon);
  }  // if (icon changed)

  home_value_draw(idx);
}

void home_value_decimals_set(uint8_t idx, uint8_t decimals) {
  if (idx >= HOME_VALUE_COUNT) {
    return;
  }  // if (not a slot)
  HomeValueState &value = home_value_states[idx];
  value.decimals = (decimals <= HOME_VALUE_DECIMALS_MAX) ? decimals : HOME_VALUE_DECIMALS_UNKNOWN;
  if (value.decimals != HOME_VALUE_DECIMALS_UNKNOWN) {
    value.asked = false;  // Known now; a later loss is asked again
  }  // if (known)
  home_value_draw(idx);
}

void home_values_hide_zero_set(bool hide) {
  if (home_values_hide_zero == hide) {
    return;
  }  // if (unchanged)
  home_values_hide_zero = hide;
  for (uint8_t idx = 0; idx < HOME_VALUE_COUNT; ++idx) {
    home_value_draw(idx);
  }  // for each home value
}

void home_value_texts_set(const char *unavailable, const char *unknown, const char *on, const char *off) {
  home_value_text_unavailable = unavailable;
  home_value_text_unknown = unknown;
  home_value_text_on = on;
  home_value_text_off = off;
}

bool home_value_redraw(uint8_t idx) {
  if (idx >= HOME_VALUE_COUNT || nextion_display == nullptr) {
    return false;
  }  // if (not a slot, or no display yet)
  HomeValueState &value = home_value_states[idx];
  if (!value.bound) {
    return false;  // Not drawn by the panel: left to whoever drives it
  }  // if (!value.bound)

  // Colours: the same as home_values_paint(), for this slot only
  for (size_t target = idx * 2; target <= idx * 2 + 1; ++target) {
    const uint16_t color = api_stale ? Colors::RGB565_GRAY_DARK : home_value_colors[target];
    nextion_display->set_component_font_color(HOME_VALUE_TARGETS[target].target, color);
  }  // for (the value and its icon)

  // Icon: written again as stored, as only a new state resolves it
  if (value.icon[0] != '\0') {
    nextion_display->set_component_text(HOME_VALUE_TARGETS[idx * 2 + 1].target, value.icon);
  }  // if (value.icon[0] != '\0')

  // Text and visibility: forget what was written, so home_value_draw() writes both again
  value.text_sent = false;
  value.shown = Visibility::UNKNOWN;
  home_value_draw(idx);
  return true;
}

void home_sub_render(const SubBinding &binding, const SubRuntime &rt, const char *state, bool visible) {
  if (nextion_display == nullptr) {
    return;  // Boot has not handed the display over yet
  }

  const uint8_t idx = parse_home_button_index(binding.component);
  if (idx != UINT8_MAX) {
    home_button_render(binding, rt, state, idx);
    return;
  }
  char value_role = '\0';
  const uint8_t value_idx = parse_home_value_index(binding.component, value_role);
  if (value_idx != UINT8_MAX) {
    home_value_render(binding, rt, state, value_idx, value_role);
    return;
  }
#ifdef NSPANEL_EASY_USE_WEATHER
  if (strcmp(binding.component, "weather") == 0) {
    home_weather_render(state);
    return;
  }
#endif  // NSPANEL_EASY_USE_WEATHER
  if (strcmp(binding.component, "indr_temp") == 0) {
    home_indoor_temp_render(state);
    return;
  }
  if (strcmp(binding.component, "outdoor_temp") == 0) {
    home_outdoor_temp_render(state);
    return;
  }
  ESP_LOGW(TAG, "'%s' is not a subscribable home component", binding.component);
}

void home_button_repaint() {
  if (nextion_display == nullptr) {
    ESP_LOGE(TAG, "Missing Nextion display pointer");
    return;
  }

  // Scoped names throughout: this runs from resync_display, which fires on the
  // first non-boot page entry after a display restart, and that page is not
  // necessarily home.
  char target[14];  // "home.buttonNN" + null terminator
  for (uint8_t idx = 0; idx < HOME_BUTTON_COUNT; ++idx) {
    HomeButtonState &button = home_button_states[idx];
    if (!button.bound || button.icon[0] == '\0') {
      continue;  // Unbound slots stay with whatever the blueprint drew
    }
    home_button_target(idx, target, sizeof(target));
    nextion_display->set_component_text(target, button.icon);
    nextion_display->set_component_font_color(target, button.color);
    // `shown` is deliberately left alone: this repaints text and color only,
    // while visibility is restored separately by home_vis_resend() from the
    // mask. A bound button can now be hidden (UnavailableBehavior::HIDE), and
    // claiming it shown here would stop home_button_render() from ever
    // unhiding it once its entity returns.
  }  // for each custom button slot

  // Temperatures are repainted from the same shadow, for the same reason: the
  // display lost everything drawn on it.
  if (indoor_temp_bound && indoor_temp_valid && indoor_temp_text[0] != '\0') {
    nextion_display->set_component_text(hmi::home::INDR_TEMP.name, indoor_temp_text);
  }
  if (outdoor_temp_shown == Visibility::SHOWN && outdoor_temp_text[0] != '\0') {
    nextion_display->set_component_text(hmi::home::OUTDOOR_TEMP.name, outdoor_temp_text);
  }

  // And the values drawn from subscriptions, with their icons
  for (uint8_t idx = 0; idx < HOME_VALUE_COUNT; ++idx) {
    const HomeValueState &value = home_value_states[idx];
    if (!value.bound) {
      continue;  // Not drawn from a subscription
    }
    nextion_display->set_component_text(HOME_VALUE_TARGETS[idx * 2].target, value.text);
    nextion_display->set_component_text(HOME_VALUE_TARGETS[idx * 2 + 1].target, value.icon);
  }  // for each home value
}

#endif  // NSPANEL_EASY_SUBSCRIBE

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_HOME
