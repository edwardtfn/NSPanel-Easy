// page_climate.h

#pragma once

#ifdef NSPANEL_EASY_PAGE_CLIMATE

#include <cstdint>
#include <string>
#include <vector>

#include "all_icons.h"
#include "esphome/core/optional.h"  // For optional
#include "entity_snapshot.h"
#include "nextion_components.h"  // For HMIComponent
#include "nextion_constants.h"

#ifdef NSPANEL_EASY_SUBSCRIBE
#include "api_subscriptions.h"  // For the climate custom buttons
#endif                          // NSPANEL_EASY_SUBSCRIBE

/**
 * @file page_climate.h
 * @brief Climate page: shared by the embedded thermostat (drawn from the climate add-on) and the
 *        Home Assistant climates (drawn from the Blueprint's entity snapshot, issue #636).
 */

namespace esphome::nspanel_easy {

extern bool climate_embedded_visible;

/// Popup select context used by the climate page preset picker.
constexpr const char *CLIMATE_PRESET_MODE_CONTEXT = "climate_preset_mode";

/// Popup select context used by the climate page fan mode picker.
constexpr const char *CLIMATE_FAN_MODE_CONTEXT = "climate_fan_mode";

namespace hmi::climate {

/**
 * @namespace climate
 * @brief Components for the Climate page.
 *
 * Component ID mapping for the Climate page, based on the Nextion HMI design file.
 * Only the components referenced from ESPHome are listed here.
 * Names have no page prefix: the page has local scope, and `vis` does not accept one.
 */

constexpr HMIComponent DECREASE_TEMP = {"decrease_temp", 4};   ///< Lower the target temperature
constexpr HMIComponent INCREASE_TEMP = {"increase_temp", 5};   ///< Raise the target temperature
constexpr HMIComponent TARGET_SLIDER = {"climateslider", 41};  ///< Single target slider
constexpr HMIComponent PRESET_BUTTON = {"preset_button", 51};  ///< Preset mode button (3 chars max)
constexpr HMIComponent FAN_BUTTON = {"fan_button", 52};        ///< Fan mode button (3 chars max)

}  // namespace hmi::climate

// =============================================================================
// Climate Modes
// =============================================================================

/**
 * @enum ClimateMode
 * @brief Mode the climate device is set to.
 *
 * Represents the operating mode selected for the climate device.
 * Values match ESPHome's climate component definitions.
 */
enum ClimateMode : uint8_t {
  CLIMATE_MODE_OFF = 0,        ///< Climate device is set to off
  CLIMATE_MODE_HEAT_COOL = 1,  ///< Climate device is set to auto (heat/cool)
  CLIMATE_MODE_COOL = 2,       ///< Climate device is set to cool only
  CLIMATE_MODE_HEAT = 3,       ///< Climate device is set to heat only
  CLIMATE_MODE_FAN_ONLY = 4,   ///< Climate device is set to fan only
  CLIMATE_MODE_DRY = 5,        ///< Climate device is set to dry/dehumidify
  CLIMATE_MODE_AUTO = 6        ///< Climate device is set to automatic mode
};

// =============================================================================
// Climate Preset Names
// =============================================================================

/// Number of standard climate presets (values 0-7 of ESPHome's `climate::ClimatePreset`).
constexpr uint8_t CLIMATE_PRESET_NAMES_COUNT = 8;

/**
 * @brief Display names of ESPHome's standard climate presets.
 *
 * Array indices correspond to ESPHome's `climate::ClimatePreset` enum values (0-7):
 * - [0] CLIMATE_PRESET_NONE
 * - [1] CLIMATE_PRESET_HOME
 * - [2] CLIMATE_PRESET_AWAY
 * - [3] CLIMATE_PRESET_BOOST
 * - [4] CLIMATE_PRESET_COMFORT
 * - [5] CLIMATE_PRESET_ECO
 * - [6] CLIMATE_PRESET_SLEEP
 * - [7] CLIMATE_PRESET_ACTIVITY
 *
 * Written as users name them in the thermostat `preset` list. `ClimateCall::set_preset()`
 * matches standard preset names case-insensitively, so these can be sent back unchanged.
 */
constexpr const char *climate_preset_names[CLIMATE_PRESET_NAMES_COUNT] = {
    "None",     // CLIMATE_PRESET_NONE (0)
    "Home",     // CLIMATE_PRESET_HOME (1)
    "Away",     // CLIMATE_PRESET_AWAY (2)
    "Boost",    // CLIMATE_PRESET_BOOST (3)
    "Comfort",  // CLIMATE_PRESET_COMFORT (4)
    "Eco",      // CLIMATE_PRESET_ECO (5)
    "Sleep",    // CLIMATE_PRESET_SLEEP (6)
    "Activity"  // CLIMATE_PRESET_ACTIVITY (7)
};

/**
 * @brief Icons of ESPHome's standard climate presets, shown on the climate page preset button.
 *
 * Array indices correspond to ESPHome's `climate::ClimatePreset` enum values (0-7), as in
 * `climate_preset_names`. The icons match the ones Home Assistant uses for these presets.
 * `CLIMATE_PRESET_NONE` uses the generic preset icon, which is also used for custom presets.
 */
constexpr const char *climate_preset_icons[CLIMATE_PRESET_NAMES_COUNT] = {
    Icons::MDI_TUNE_VARIANT,         // CLIMATE_PRESET_NONE (0)
    Icons::MDI_HOME,                 // CLIMATE_PRESET_HOME (1)
    Icons::MDI_ACCOUNT_ARROW_RIGHT,  // CLIMATE_PRESET_AWAY (2)
    Icons::MDI_ROCKET_LAUNCH,        // CLIMATE_PRESET_BOOST (3)
    Icons::MDI_SOFA,                 // CLIMATE_PRESET_COMFORT (4)
    Icons::MDI_LEAF,                 // CLIMATE_PRESET_ECO (5)
    Icons::MDI_BED,                  // CLIMATE_PRESET_SLEEP (6)
    Icons::MDI_MOTION_SENSOR         // CLIMATE_PRESET_ACTIVITY (7)
};

/// @brief A custom (not standard) climate preset with its own icon.
struct ClimateCustomPresetIcon {
  const char *name;  ///< Preset name, compared case-insensitively
  const char *icon;  ///< Icon shown for it
};

/**
 * @brief Icons of common custom presets of Home Assistant climates, shown instead of the generic preset icon.
 *
 * Presets that integrations offer besides the standard ones, with the icon they use for them
 * (e.g. `frost` of Versatile Thermostat, issue #875). Any other custom preset uses the generic icon.
 */
constexpr ClimateCustomPresetIcon climate_custom_preset_icons[] = {
    {"Frost", Icons::MDI_SNOWFLAKE},  // Frost protection (Versatile Thermostat)
};
// =============================================================================
// HVAC Mode Buttons
// =============================================================================

/**
 * @struct ClimateModeButton
 * @brief HVAC mode button on the climate page.
 *
 * Each button selects one HVAC mode. The button is shown only when the climate supports
 * that mode (the embedded thermostat's traits, or a Home Assistant climate's `hvac_modes`),
 * so the page matches the device. Both use the same colors.
 *
 * The buttons are also the seven slots of the row (see `ClimateSlot`): by default each mode
 * is on its own button, and the HMI shows each button with the icon of its mode.
 */
struct ClimateModeButton {
  const char *name;             ///< Component name, without page prefix (`vis` does not accept one)
  const char *font_color_path;  ///< Component path with page prefix, for the font color
  ClimateMode mode;             ///< HVAC mode selected by the button
  const char *hvac_mode;        ///< The same mode, as Home Assistant names it
  uint16_t color_active;        ///< Font color when the mode is active
  uint16_t color_inactive;      ///< Font color when the mode is supported but not active
  const char *icon;             ///< Icon of the mode, the same the HMI gives to the button
};

/**
 * @brief HVAC mode buttons on the climate page, in display order.
 *
 * The HMI reports a tap as `climate,slot,<n>`, and a long press as `climate,slot_long,<n>`,
 * with n from 1 to 7 in this order.
 */
constexpr ClimateModeButton CLIMATE_MODE_BUTTONS[] = {
    {"button01", "climate.button01", CLIMATE_MODE_AUTO, "auto", Colors::RGB565_GREEN, Colors::RGB565_GRAY_LIGHT,
     Icons::MDI_CALENDAR_SYNC},
    {"button02", "climate.button02", CLIMATE_MODE_HEAT_COOL, "heat_cool", Colors::RGB565_WHITE,
     Colors::RGB565_GRAY_LIGHT, Icons::MDI_AUTORENEW},
    {"button03", "climate.button03", CLIMATE_MODE_HEAT, "heat", Colors::RGB565_DEEP_ORANGE, Colors::RGB565_GRAY_LIGHT,
     Icons::MDI_FIRE},
    {"button04", "climate.button04", CLIMATE_MODE_COOL, "cool", Colors::RGB565_BLUE, Colors::RGB565_GRAY_LIGHT,
     Icons::MDI_SNOWFLAKE},
    {"button05", "climate.button05", CLIMATE_MODE_DRY, "dry", Colors::RGB565_ORANGE, Colors::RGB565_GRAY_LIGHT,
     Icons::MDI_WATER_PERCENT},
    {"button06", "climate.button06", CLIMATE_MODE_FAN_ONLY, "fan_only", Colors::RGB565_CYAN, Colors::RGB565_GRAY_LIGHT,
     Icons::MDI_FAN},
    {"button07", "climate.button07", CLIMATE_MODE_OFF, "off", Colors::RGB565_BLUE_INDIGO, Colors::RGB565_GRAY,
     Icons::MDI_POWER},
};

/**
 * @brief Font color of the active HVAC mode, also used for the active preset (issue #876).
 *
 * The active preset takes the color of the mode the climate is in (e.g. deep orange in `heat`), as its
 * mode button does, so the selected preset stands out like the selected mode.
 *
 * @param mode The climate's mode.
 * @return The mode's active color, or empty when it has no button (unknown or unavailable).
 */
inline optional<uint16_t> climate_mode_active_color(ClimateMode mode) {
  for (const ClimateModeButton &button : CLIMATE_MODE_BUTTONS) {
    if (button.mode == mode) {
      return button.color_active;
    }  // if (the climate's mode)
  }  // for each mode button
  return {};
}

/**
 * @brief Font color of the active HVAC mode, as Home Assistant names it (see the overload above).
 *
 * @param hvac_mode The climate's state, e.g. `heat`.
 * @return The mode's active color, or empty when it has no button (unknown or unavailable).
 */
inline optional<uint16_t> climate_mode_active_color(const std::string &hvac_mode) {
  for (const ClimateModeButton &button : CLIMATE_MODE_BUTTONS) {
    if (hvac_mode == button.hvac_mode) {
      return button.color_active;
    }  // if (the climate's mode)
  }  // for each mode button
  return {};
}

/// @brief Number of slots in the mode row of the climate page.
constexpr uint8_t CLIMATE_SLOTS = sizeof(CLIMATE_MODE_BUTTONS) / sizeof(CLIMATE_MODE_BUTTONS[0]);

/// @brief Most presets shown as buttons; a climate with more keeps the preset picker.
constexpr uint8_t CLIMATE_PRESET_BUTTONS_MAX = 5;

/// @brief What a slot of the mode row does.
enum class ClimateSlotKind : uint8_t {
  NONE,    ///< Not used, its button is hidden
  MODE,    ///< Selects an HVAC mode
  PRESET,  ///< Selects a preset
};

/// @brief What a tap on a slot of the mode row asks for.
struct ClimateSlotAction {
  ClimateSlotKind kind{ClimateSlotKind::NONE};  ///< Mode, preset, or nothing
  std::string value;                            ///< The HVAC mode or the preset, as Home Assistant names it
};

/**
 * @brief Put each HVAC mode back on its own button.
 *
 * The default layout, used by the embedded thermostat and until a Home Assistant climate is rendered.
 * Called when the climate page opens.
 */
void climate_slots_reset();

/**
 * @brief Resolve a tap or a long press on a slot of the mode row.
 *
 * A tap on the preset that is active does nothing, so a repeated tap (e.g. while waiting for
 * a slow climate to report the change) does not leave it (issue #976). A long press on it selects
 * `none`, when the climate has it, so a preset can be left without a button for `none`.
 * Anywhere else, a long press does the same as a tap.
 *
 * @param slot Slot index, from 0 to CLIMATE_SLOTS - 1.
 * @param long_press Whether the slot was long pressed.
 * @return The HVAC mode or preset to select; `NONE` for a slot that is not used, or when nothing changes.
 */
ClimateSlotAction climate_slot_action(uint8_t slot, bool long_press);

// =============================================================================
// Home Assistant Climates
// =============================================================================

/// @brief What the page shows for a Home Assistant climate, as `set_climate` takes it.
struct ClimateView {
  float current_temp{-999.0f};        ///< Current temperature; -999 when unknown
  uint32_t supported_features{0};     ///< Supported features
  float target_temp{-999.0f};         ///< Target temperature; -999 when not supported
  float target_temp_high{-999.0f};    ///< Upper target of a range; -999 when not supported
  float target_temp_low{-999.0f};     ///< Lower target of a range; -999 when not supported
  int32_t temp_step{10};              ///< Slider step, in tenths
  int32_t total_steps{0};             ///< Slider steps from the minimum to the maximum
  int32_t temp_offset{70};            ///< Slider minimum, in tenths, a multiple of the step
  const char *icon{Icons::MDI_NONE};  ///< Icon of the current action (or mode) next to the target
};

/**
 * @brief What the page shows for a Home Assistant climate.
 *
 * @param entity The climate, from the snapshot.
 * @return The values for `set_climate`.
 */
ClimateView climate_view(const SnapshotEntity &entity);

#ifdef NSPANEL_EASY_EDIT_FEEDBACK
/// @brief Independent local edits on the Home Assistant climate page. Never used for the embedded thermostat.
struct ClimateFeedback {
  std::string entity;                  ///< Home Assistant climate currently displayed.
  ClimateView reported;                ///< Last confirmed view to restore on timeout.
  std::string reported_mode;           ///< Latest HVAC mode from a snapshot.
  std::string requested_mode;          ///< Pending HVAC mode, empty when idle.
  bool editing{false};                 ///< Hold the slider during the display's own delay before it sends the target.
  optional<int32_t> requested_tenths;  ///< Pending single setpoint in tenths of a degree.
};

/// @brief Local edits and fallback values for the current Home Assistant climate.
extern ClimateFeedback climate_feedback;
#endif  // NSPANEL_EASY_EDIT_FEEDBACK

/**
 * @brief Whether the single target text and slider may be redrawn from a report.
 *
 * With the opt-in edit feedback, a Home Assistant climate keeps the user's pending setpoint on display.
 * Kept in C++ because lambdas with Jinja expressions cannot hold preprocessor lines.
 * @return False while a local single-setpoint edit is pending; always true without the edit feedback.
 */
bool climate_target_redraw_allowed();

/**
 * @brief Highlight the requested or reported HVAC mode without changing slot assignments or presets.
 * @param mode Raw HVAC mode to highlight.
 */
void climate_highlight_mode(const std::string &mode);

/**
 * @brief Draw the HVAC mode buttons of a Home Assistant climate: only its modes, the current one highlighted.
 *
 * @param entity The climate, from the snapshot.
 */
void climate_mode_buttons_render(const SnapshotEntity &entity);

/**
 * @brief Whether the last climate rendered shows its presets as buttons in the mode row.
 *
 * True for a Home Assistant climate with 1 to CLIMATE_PRESET_BUTTONS_MAX presets (not counting
 * `none`) that fit in the row together with its HVAC modes. The preset picker button is then hidden.
 */
bool climate_presets_as_buttons();

/**
 * @brief Keep the presets of a Home Assistant climate for the picker, and draw the preset button.
 *
 * The button is shown only when the climate supports presets; its icon shows the active standard or
 * known custom preset (e.g. frost, see climate_custom_preset_icons; generic icon for none or another
 * custom preset), and its color whether a preset is active.
 *
 * @param entity The climate, from the snapshot.
 */
void climate_presets_render(const SnapshotEntity &entity);

/**
 * @brief Fill the picker with the presets of the Home Assistant climate shown on the page.
 *
 * @param entity_id The climate, which the picker reports with the selected preset.
 * @return false when the climate has no presets.
 */
bool climate_presets_to_picker(const std::string &entity_id);

/**
 * @brief Keep the fan modes of a Home Assistant climate for the picker, and draw the fan mode button.
 *
 * The button is shown only when the climate supports fan modes; its icon shows the active mode
 * for the common ones (auto, off, low, medium, high), and the generic fan mode icon otherwise.
 *
 * @param entity The climate, from the snapshot.
 */
void climate_fan_modes_render(const SnapshotEntity &entity);

/**
 * @brief Fill the picker with the fan modes of the Home Assistant climate shown on the page.
 *
 * @param entity_id The climate, which the picker reports with the selected fan mode.
 * @return false when the climate has no fan modes.
 */
bool climate_fan_modes_to_picker(const std::string &entity_id);

#ifdef NSPANEL_EASY_SUBSCRIBE
/**
 * @brief Render a subscription binding onto a climate page custom button (button08 or button09).
 *
 * @param binding The binding.
 * @param rt Its runtime state.
 * @param state Effective state.
 * @param visible Unused: the buttons are always shown, unless unavailable and hidden.
 */
void climate_sub_render(const SubBinding &binding, const SubRuntime &rt, const char *state, bool visible);
#endif  // NSPANEL_EASY_SUBSCRIBE

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_CLIMATE
