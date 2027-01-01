// page_home.h

#pragma once

#ifdef NSPANEL_EASY_PAGE_HOME

#include <cstdint>
#include <cstring>
#include <functional>

#include "nextion_components.h"

#ifdef NSPANEL_EASY_SUBSCRIBE
#include "api_subscriptions.h"
#endif  // NSPANEL_EASY_SUBSCRIBE

#ifdef NSPANEL_EASY_HW_DISPLAY
#include "hw_display.h"
#endif  // NSPANEL_EASY_HW_DISPLAY

#ifdef NSPANEL_EASY_USE_WEATHER
#include "weather.h"
#endif  // NSPANEL_EASY_USE_WEATHER

/**
 * @file page_home.h
 * @brief Subscription-driven home page components.
 *
 * Custom buttons: unlike chips, a bound custom button is always visible. It
 * renders icon_on or icon_off according to the entity's state rather than
 * appearing and disappearing. Unbound slots are left entirely to the blueprint.
 *
 * Weather picture: resolved from the condition, the sun elevation and the
 * active theme. Index 0 of the condition table is blank in both themes, so an
 * unknown or not-yet-received condition needs no visibility handling.
 *
 * Temperatures: rendered exactly as Home Assistant reports them, with no unit
 * conversion. Indoor falls back to the panel's own sensor when the bound entity
 * has no value; outdoor is hidden, having no local equivalent.
 *
 * Stale values (see api_stale): the custom buttons and the weather picture are
 * hidden, indoor falls back to the panel's own sensor, and outdoor is greyed
 * out, as are the values and their icons pushed by the blueprint.
 */

namespace esphome::nspanel_easy {

inline bool is_home_page() { return current_page_id == get_page_id("home"); }

/**
 * @brief Bit positions in the Nextion vis_home bitmask.
 *
 * The display's home page Preinitialize event walks these bits to restore
 * visibility, since Nextion does not retain vis across page loads. Companion
 * components (*_icon) follow their parent and have no bit of their own.
 */
struct HomeVisBit {
  const char *component;  ///< Unscoped component name as the blueprint sends it
  uint8_t bit;            ///< Bit position in vis_home
};

static constexpr HomeVisBit HOME_VIS_BITS[] = {
    {"indr_temp", 0},     {"indr_temp_icon", 0}, {"outdoor_temp", 1},  {"bt_icon", 2},       {"bt_utilities", 3},
    {"bt_notific", 4},    {"bt_qrcode", 5},      {"bt_entities", 6},   {"button01", 7},      {"button02", 8},
    {"button03", 9},      {"button04", 10},      {"button05", 11},     {"button06", 12},     {"button07", 13},
    {"value01", 14},      {"value01_icon", 14},  {"value02", 15},      {"value02_icon", 15}, {"value03", 16},
    {"value03_icon", 16}, {"value04", 17},       {"value04_icon", 17},
};

extern uint32_t home_vis_mask;

bool home_vis_set(const char *component, bool visible);

void home_vis_resend();

/**
 * @brief Load the vis_home mask stored by home_vis_set() into home_vis_mask.
 *
 * The Blueprint sends the home page visibility only at boot, so a panel
 * booting while Home Assistant is unreachable would show an empty home page,
 * without the indoor temperature that opens the embedded thermostat (#735).
 * Without a stored mask, only the indoor temperature is shown until the
 * Blueprint sends the configured one. Called once, early in the boot; the
 * display gets the mask from home_vis_resend() on the resync after its setup.
 */
void home_vis_restore();

/**
 * @brief Apply to the live home page the visibility bits changed while it was not current.
 *
 * home_vis_set() writes the vis_home mask, which home's Preinitialize applies on
 * entry. A change sent after the page command, but before the display reports
 * the new page, misses both Preinitialize and the live write. Called on entry
 * to home, this applies only those bits, so it usually sends nothing.
 */
void home_vis_apply_pending();

/// @brief Number of value slots on the home page (value01..value04).
static constexpr uint8_t HOME_VALUE_COUNT = 4;

/**
 * @brief Shadow a colour the blueprint pushed for a home value or its icon.
 *
 * The blueprint pushes these once, at boot, and only when they differ from its
 * default, so the shadow is what home_values_paint() restores once the values
 * are fresh again.
 *
 * @param component Unscoped component name, e.g. "value01" or "value01_icon".
 * @param color RGB565 colour.
 * @return true when the component is a home value or a value icon.
 */
bool home_value_color_store(const char *component, uint16_t color);

/**
 * @brief Get the colour chosen in the Blueprint for a home value or its icon.
 *
 * For the pages that show the same value elsewhere, as the graph page, so it keeps its colour there.
 *
 * @param idx Zero-based slot index (value01 is 0).
 * @param icon true for the colour of the icon, false for the colour of the text.
 * @param color Receives the RGB565 colour, when one was chosen.
 * @return false when the slot does not exist or its colour is the default one, which the
 *         Blueprint does not push; the caller then keeps the colour of its own page.
 */
bool home_value_color_get(uint8_t idx, bool icon, uint16_t &color);

/**
 * @brief Paint the home values and their icons.
 *
 * Grey while api_stale is set, the shadowed colours otherwise. Called when the
 * staleness changes and from home_colors_apply, which also covers a display
 * restart dropping the colours back to their design-time value.
 */
void home_values_paint();

/// @brief Number of custom button slots on the home page (button01..button07).
static constexpr uint8_t HOME_BUTTON_COUNT = 7;

/**
 * @brief Parse the slot index out of a custom button component name.
 *
 * Used as a probe by both the subscription renderer and the confirmation gate:
 * a component that is not a custom button is an ordinary outcome here, so no
 * warning is emitted. Callers report on their own terms.
 *
 * @param component Component name, expected as "button%02u".
 * @return Zero-based slot index, or UINT8_MAX if the name is not a custom button.
 */
uint8_t parse_home_button_index(const char *component);

#ifdef NSPANEL_EASY_SUBSCRIBE

/**
 * @brief Last rendered appearance of a home custom button.
 *
 * Lets a state change skip redundant Nextion writes, and lets the page be
 * repainted on entry without a round trip to Home Assistant.
 */
struct HomeButtonState {
  char icon[4];    ///< UTF-8 MDI codepoint (1-3 bytes + null terminator)
  uint16_t color;  ///< RGB565 foreground color
  bool bound;      ///< Driven by a subscription; the blueprint does not own it
  bool shown;      ///< Whether the component has been made visible
};
static_assert(sizeof(HomeButtonState::icon) >= 4, "Icons are BMP private-use codepoints: 3 bytes + null");

/// @brief Shadow state array; one entry per custom button slot.
extern HomeButtonState home_button_states[HOME_BUTTON_COUNT];

/// @brief Buffer size for a formatted temperature, e.g. "-12,3 \u00b0C".
static constexpr size_t TEMP_TEXT_LEN = 15;

/**
 * @brief Whether a subscription targets the indoor temperature component.
 *
 * Read by display_embedded_temp(), which must not write the component while the
 * subscription owns it.
 */
extern bool indoor_temp_bound;

/// @brief Whether the bound indoor entity last reported a usable number.
extern bool indoor_temp_valid;

/**
 * @brief Invoked when a bound indoor temperature stops being usable.
 *
 * Assigned from hw_temperature.yaml, where display_embedded_temp() is visible.
 * Without it the embedded sensor would only take back over on its next
 * publication, which can be minutes away.
 */
extern std::function<void()> indoor_temp_fallback;

/**
 * @brief Render a subscription binding onto its home page component.
 *
 * Registered for the "home" page in sub_resolve_renderer(), so every binding
 * targeting this page arrives here. Dispatches on the component name, since
 * renderers are resolved per page rather than per component. Receives an
 * already-classified state and decides only how to draw it.
 *
 * @param binding The binding being rendered.
 * @param rt Runtime state, including blueprint-supplied appearance.
 * @param state Effective state string; hvac_action for climate when usable.
 * @param visible Unused: home page targets manage their own visibility.
 */
void home_sub_render(const SubBinding &binding, const SubRuntime &rt, const char *state, bool visible);

/**
 * @brief Repaint every bound home component from its shadow state.
 *
 * Called when the home page is entered, since the Nextion side does not retain
 * what was drawn on a page that has been left. Covers the custom buttons, both
 * temperatures and the values; the weather picture is repainted by home_weather_resolve().
 */
void home_button_repaint();

/**
 * @brief Hide the home custom buttons that have no binding.
 *
 * Only a binding shows a custom button, and the vis_home mask is kept over
 * restarts, so a button removed from the Blueprint would otherwise keep its
 * bit, and its tile on the simple home page, forever (#1013). Runs once the
 * bindings are loaded and the display is ready.
 */
void home_button_hide_unbound();

/// @brief Number of decimals of a home value when the Blueprint could not tell it.
static constexpr uint8_t HOME_VALUE_DECIMALS_UNKNOWN = UINT8_MAX;

/// @brief Most decimals a home value is shown with.
static constexpr uint8_t HOME_VALUE_DECIMALS_MAX = 6;

/**
 * @brief Set the number of decimals a home value is shown with.
 *
 * Sent by the Blueprint with its settings, from how Home Assistant rounds the entity's state
 * (its display precision). It cannot tell it while the entity has no value, so it then sends
 * HOME_VALUE_DECIMALS_UNKNOWN, and the panel asks for it again when the first number arrives
 * (event `home_value_format`). Until then the number is shown as received.
 *
 * @param idx Zero-based slot index (value01 is 0).
 * @param decimals Number of decimals, or HOME_VALUE_DECIMALS_UNKNOWN.
 */
void home_value_decimals_set(uint8_t idx, uint8_t decimals);

/**
 * @brief Set whether a home value that rounds to zero is hidden, with its icon.
 *
 * @param hide true to hide values that round to zero.
 */
void home_values_hide_zero_set(bool hide);

/**
 * @brief Set the texts shown for the states the panel can translate by itself.
 *
 * Any other text state is shown as Home Assistant reports it.
 *
 * @param unavailable Text for `unavailable`.
 * @param unknown Text for `unknown`.
 * @param on Text for `on`.
 * @param off Text for `off`.
 */
void home_value_texts_set(const char *unavailable, const char *unknown, const char *on, const char *off);

/**
 * @brief Draw a home value again from what the panel last received for it.
 *
 * The panel writes a value only when its text or icon changes, so anything else written to
 * the slot (as a status shown by a customization while Home Assistant is away) stays until
 * the value changes. This writes the text, the icon, their colours and the visibility again
 * from the stored state, without waiting for Home Assistant.
 *
 * A slot with no entity selected in the Blueprint is left untouched, as it may be driven by
 * an automation: the caller restores it (for example hiding it with home_vis_set()).
 *
 * @param idx Zero-based slot index (value01 is 0).
 * @return true when the slot is drawn by the panel and was drawn again, false otherwise.
 */
bool home_value_redraw(uint8_t idx);

#ifdef NSPANEL_EASY_USE_WEATHER

/**
 * @brief Resolve and draw the home weather picture.
 *
 * Combines the stored condition index, the sun elevation and the active theme
 * into a single picture ID. Call after anything those three depend on changes:
 * a new condition from the subscription, a theme change, sunrise or sunset, a
 * change of api_stale, and once the sun coordinates have been applied. A blank
 * picture is drawn while api_stale is set.
 *
 * Safe to call before the display pointer has been handed over; it returns
 * without drawing in that case.
 */
void home_weather_resolve();

#endif  // NSPANEL_EASY_USE_WEATHER

#endif  // NSPANEL_EASY_SUBSCRIBE

namespace hmi::home {

/**
 * @namespace home
 * @brief Components for the Home page.
 *
 * Component ID mapping for the Home page (ID: 0)
 * Based on the Nextion HMI design file.
 */

// Time and date components
constexpr HMIComponent TIME = {"home.time", 3};           ///< Time display (5 chars max)
constexpr HMIComponent DATE = {"home.date", 6};           ///< Date display (25 chars max)
constexpr HMIComponent MERIDIEM = {"home.meridiem", 32};  ///< AM/PM indicator (6 chars max)

// Temperature and weather components
constexpr HMIComponent INDR_TEMP = {"home.indr_temp", 4};             ///< Indoor temperature (8 chars max)
constexpr HMIComponent INDR_TEMP_ICON = {"home.indr_temp_icon", 27};  ///< Indoor temp icon (3 chars max)
constexpr HMIComponent OUTDOOR_TEMP = {"home.outdoor_temp", 5};       ///< Outdoor temperature (8 chars max)
constexpr HMIComponent WEATHER = {"home.weather", 7};                 ///< Weather picture

// Value display components
constexpr HMIComponent VALUE01 = {"home.value01", 8};             ///< Value 1 text (30 chars max)
constexpr HMIComponent VALUE01_ICON = {"home.value01_icon", 21};  ///< Value 1 icon (3 chars max)
constexpr HMIComponent VALUE02 = {"home.value02", 25};            ///< Value 2 text (30 chars max)
constexpr HMIComponent VALUE02_ICON = {"home.value02_icon", 24};  ///< Value 2 icon (3 chars max)
constexpr HMIComponent VALUE03 = {"home.value03", 45};            ///< Value 3 text (30 chars max)
constexpr HMIComponent VALUE03_ICON = {"home.value03_icon", 44};  ///< Value 3 icon (3 chars max)
constexpr HMIComponent VALUE04 = {"home.value04", 22};            ///< Value 4 text (30 chars max)
constexpr HMIComponent VALUE04_ICON = {"home.value04_icon", 23};  ///< Value 4 icon (3 chars max)

// Chip components (top row)
constexpr HMIComponent CHIP_RELAY1 = {"home.chip_relay1", 11};    ///< Relay 1 chip (3 chars max)
constexpr HMIComponent CHIP_RELAY2 = {"home.chip_relay2", 12};    ///< Relay 2 chip (3 chars max)
constexpr HMIComponent CHIP_CLIMATE = {"home.chip_climate", 13};  ///< Climate chip (3 chars max)
constexpr HMIComponent CHIP01 = {"home.chip01", 14};              ///< Chip 1 (3 chars max)
constexpr HMIComponent CHIP02 = {"home.chip02", 15};              ///< Chip 2 (3 chars max)
constexpr HMIComponent CHIP03 = {"home.chip03", 16};              ///< Chip 3 (3 chars max)
constexpr HMIComponent CHIP04 = {"home.chip04", 17};              ///< Chip 4 (3 chars max)
constexpr HMIComponent CHIP05 = {"home.chip05", 18};              ///< Chip 5 (3 chars max)
constexpr HMIComponent CHIP06 = {"home.chip06", 19};              ///< Chip 6 (3 chars max)
constexpr HMIComponent CHIP07 = {"home.chip07", 20};              ///< Chip 7 (3 chars max)

// Button components
constexpr HMIComponent BUTTON01 = {"home.button01", 35};  ///< Button 1 (3 chars max)
constexpr HMIComponent BUTTON02 = {"home.button02", 36};  ///< Button 2 (3 chars max)
constexpr HMIComponent BUTTON03 = {"home.button03", 37};  ///< Button 3 (3 chars max)
constexpr HMIComponent BUTTON04 = {"home.button04", 40};  ///< Button 4 (3 chars max)
constexpr HMIComponent BUTTON05 = {"home.button05", 41};  ///< Button 5 (3 chars max)
constexpr HMIComponent BUTTON06 = {"home.button06", 42};  ///< Button 6 (3 chars max)
constexpr HMIComponent BUTTON07 = {"home.button07", 31};  ///< Button 7 (3 chars max)

// Bottom navigation buttons
constexpr HMIComponent BT_NOTIFIC = {"home.bt_notific", 28};      ///< Notifications button (3 chars max)
constexpr HMIComponent BT_QRCODE = {"home.bt_qrcode", 29};        ///< QR code button (3 chars max)
constexpr HMIComponent BT_ENTITIES = {"home.bt_entities", 30};    ///< Entities button (3 chars max)
constexpr HMIComponent BT_UTILITIES = {"home.bt_utilities", 43};  ///< Utilities button (3 chars max)

// System indicators
constexpr HMIComponent WIFI_ICON = {"home.wifi_icon", 26};  ///< WiFi status icon (5 chars max)
constexpr HMIComponent BT_ICON = {"home.bt_icon", 46};      ///< Bluetooth/system icon (5 chars max)

// Variables (for reference - these are not visual components)
constexpr HMIComponent VAR_LASTCLICK = {"home.lastclick", 33};    ///< Last click variable
constexpr HMIComponent VAR_CLICK_COMP = {"home.click_comp", 38};  ///< Clicked component variable

// Touch components
constexpr HMIComponent SWIPE = {"home.swipe", 1};  ///< Swipe gesture handler

// Timers (for reference)
constexpr HMIComponent TIMER_SWIPESTORE = {"home.swipestore", 2};        ///< Swipe store timer
constexpr HMIComponent TIMER_SETTINGS = {"home.settings_timer", 34};     ///< Settings timer
constexpr HMIComponent TIMER_CLICK = {"home.click_timer", 39};           ///< Click timer
constexpr HMIComponent TIMER_SHORT_CLICK = {"home.short_click_tm", 47};  ///< Short click timer

// Global localization
constexpr HMIComponent UNITS_SEP = {"home.units_sep", 48};  ///< Localization - Units separator

}  // namespace hmi::home
}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_HOME
