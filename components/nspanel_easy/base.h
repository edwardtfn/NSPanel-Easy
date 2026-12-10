// base.h - Generic flag system for NSPanel HA Blueprint
#pragma once

#include "esphome/components/api/custom_api_device.h"  // For API HA event call
#include "esphome/core/application.h"                  // For App
#include "esphome/core/hal.h"                          // For delay()
#include "esphome/core/log.h"
#include <cstdint>
#include <initializer_list>
#include <map>
#include <string>

namespace esphome::nspanel_easy {

/**
 * @brief System-wide flags for NSPanel HA Blueprint component state tracking
 *
 * Uses bitfields to pack 16 boolean states into 2 bytes (uint16_t).
 * Each flag represents a specific component state throughout the system lifecycle.
 * Memory efficient: 16 individual bools would use 16 bytes; this uses only 2 bytes.
 */
struct SystemFlags {
  // Boot/initialization flags
  uint16_t baud_rate_set : 1;              ///< UART baud rate configured
  uint16_t nextion_ready : 1;              ///< Nextion display communication ready
  uint16_t blueprint_ready : 1;            ///< Blueprint component initialized
  uint16_t tft_ready : 1;                  ///< TFT display ready
  uint16_t boot_completed : 1;             ///< Boot script completed
  uint16_t version_check_ok : 1;           ///< All component versions verified
  uint16_t display_settings_received : 1;  ///< All display settings received

  // Runtime operation flags
  uint16_t tft_upload_active : 1;       ///< TFT firmware upload in progress
  uint16_t ota_in_progress : 1;         ///< Over-the-air update active
  uint16_t ota_dialog_shown : 1;        ///< OTA dialog is shown on the display
  uint16_t display_sleep : 1;           ///< Display is in sleep mode
  uint16_t display_resync_pending : 1;  ///< Display restarted; repaint on next page entry
  uint16_t display_start_hold : 1;      ///< Display keeps its start screen until the boot opens a page
  uint16_t boot_page_requested : 1;     ///< Boot page opened by the user as a status page, not by the boot

  // Baud rate flags
  uint16_t baud_fallback_active : 1;  ///< UART is operating at non-primary rate (detected via scan)
  uint16_t baud_scan_success : 1;     ///< Last baud rate scan found a responsive rate

  // Default constructor - all flags start as false (zero-initialized)
  SystemFlags()
      : baud_rate_set(0),
        nextion_ready(0),
        blueprint_ready(0),
        tft_ready(0),
        boot_completed(0),
        version_check_ok(0),
        display_settings_received(0),
        tft_upload_active(0),
        ota_in_progress(0),
        ota_dialog_shown(0),
        display_sleep(0),
        display_resync_pending(0),
        display_start_hold(0),
        boot_page_requested(0),
        baud_fallback_active(0),
        baud_scan_success(0) {}
};

/**
 * @brief Blueprint status flags for settings step tracking
 *
 * Uses bitfields to pack 8 boolean states into 1 byte (uint8_t).
 * These flags track specific blueprint initialization steps.
 * Bits 0-2 are active flags used in percentage calculation.
 * Bits 3-7 are reserved and not used in calculations.
 */
struct BlueprintStatusFlags {
  uint8_t page_home : 1;            ///< Home page initialization completed
  uint8_t version : 1;              ///< Blueprint version received
  uint8_t hw_buttons_settings : 1;  ///< Hardware buttons settings completed
  uint8_t reserved : 5;             ///< Reserved (not used in percentage calculation)

  // Default constructor - all flags start as false (zero-initialized)
  BlueprintStatusFlags() : page_home(0), version(0), hw_buttons_settings(0), reserved(0) {}

  /**
   * `@brief` Check if all active flags are set
   * `@return` true if all active flags are set, false otherwise
   */
  bool all_active_flags_set() const {
    // All active flags must be set
    return page_home && version && hw_buttons_settings;
  }

  /**
   * `@brief` Count active flags set
   * `@return` Number of flags set
   */
  uint8_t count_active_flags_set() const { return page_home + version + hw_buttons_settings; }

  /**
   * `@brief` Calculate percentage of active flags that are set
   * `@return` Percentage (0.0-100.0) of active flags set
   */
  float get_completion_percentage() const {
    static constexpr uint8_t TOTAL_ACTIVE_FLAGS = 3;
    return (static_cast<float>(count_active_flags_set()) / TOTAL_ACTIVE_FLAGS) * 100.0f;
  }

  /**
   * @brief Reset all blueprint status flags to their initial state (false)
   *
   * Clears all active flags and reserved bits, returning the
   * struct to its default-constructed state.
   */
  void reset() {
    page_home = false;
    version = false;
    hw_buttons_settings = false;
    reserved = 0;
  }
};

// Global system flags - initialized to all flags false
extern SystemFlags system_flags;

// Global blueprint status flags - initialized to all flags false
extern BlueprintStatusFlags blueprint_status_flags;

/**
 * @brief Check if device is ready to accept new tasks
 * @return true if device is ready (no blocking operations active), false otherwise
 */
inline bool is_device_ready_for_tasks() {
  // Boot flag must be set to consider the system ready
  // Device is NOT ready if any of these blocking operations are active
  return system_flags.boot_completed && !system_flags.ota_in_progress && !system_flags.tft_upload_active;
}

/**
 * @brief Check if all non-reserved blueprint status flags are set
 * @return true if all active flags are set, false otherwise
 */
inline bool is_blueprint_fully_ready() {
  bool fully_ready = blueprint_status_flags.all_active_flags_set();

  // Update system flag only if it changed
  if (fully_ready != system_flags.blueprint_ready) {
    system_flags.blueprint_ready = fully_ready;
  }

  return fully_ready;
}

/// @brief Feed the watchdog timer with an optional delay
///
/// This utility function combines a delay with a watchdog timer feed operation.
/// It's commonly used in long-running operations to prevent watchdog timeouts
/// while giving the system time to process other tasks.
///
/// @param ms Delay duration in milliseconds before feeding the watchdog (default: 5ms)
///
/// @note This function is blocking - execution will pause for the specified duration
/// @note Minimum recommended delay is 5ms to allow system task processing
///
/// @code
/// // Example usage with default 5ms delay
/// feed_wdt_delay();
///
/// // Example usage with custom 25ms delay
/// feed_wdt_delay(25);
///
/// // Common pattern in loops
/// for (uint8_t i = 0; i < 10; ++i) {
///   // ... do work ...
///   feed_wdt_delay(5);  // Prevent watchdog timeout
/// }
/// @endcode
///
/// @see delay()
/// @see App.feed_wdt()
inline void feed_wdt_delay(uint32_t ms = 5) {
  esphome::delay(ms);       // Block execution for specified milliseconds
  esphome::App.feed_wdt();  // Reset the watchdog timer
}

// Cached device name to avoid repeated lookups and string copies
extern std::string cached_device_name;

/**
 * @brief API version (MAJOR.MINOR) provided by this firmware.
 *
 * Set from the `api_version` substitution during boot (see nspanel_esphome_version.yaml).
 * While set, fire_ha_event() adds it to every event, so the Blueprint can check it before calling any action.
 */
extern const char *firmware_api_version;

/**
 * @brief How a button bound to an unavailable entity is rendered.
 *
 * Applies to every per-entity button surface: the button pages, the climate
 * page custom buttons and the home page custom buttons. Stored as a single
 * byte so it can be pushed from the blueprint as a plain integer.
 *
 * Only genuinely unavailable entities are affected. An entity reporting
 * "unknown" is left alone: a `button` or `script` entity that has never run
 * reports "unknown" for legitimate reasons and is still actionable.
 */
enum class UnavailableBehavior : uint8_t {
  RENDER_AS_OFF = 0,  ///< Legacy behaviour: indistinguishable from an off entity
  INDICATE = 1,       ///< Forced off, icon and label greyed, click ignored
  HIDE = 2,           ///< Components hidden, click unreachable
};

/// @brief Active unavailable-entity behaviour, pushed by the blueprint.
extern UnavailableBehavior unavailable_behavior;

/**
 * @brief Set when the behaviour changes away from HIDE, cleared on page change.
 *
 * Button page renders only write visibility under HIDE. A button hidden on the
 * page currently shown would otherwise stay hidden after switching to another
 * behaviour, since the refresh that follows is not a page entry and nothing
 * restores visibility. While set, refreshes restore it as well. A page change
 * resets visibility to the TFT defaults, so the flag is no longer needed after it.
 */
extern bool unavailable_unhide_pending;

/**
 * @brief Whether the Home Assistant values on display are stale.
 *
 * Set at boot, until the API connects for the first time, and then once the API has been
 * disconnected for longer than the `api_stale_grace_period` substitution. Cleared as soon
 * as it reconnects, so a short drop such as a Home Assistant restart leaves the display
 * untouched. While set, the last values received
 * from Home Assistant cannot be trusted: each module hides them, greys them out or falls
 * back to the panel's own data. Modules react to a change by extending the
 * `api_stale_changed` script.
 */
extern bool api_stale;

/**
 * @brief Loop time (ms) of the last setting or binding received from the Blueprint.
 *
 * Zero until the first one arrives. While the Blueprint keeps sending, a full settings push is in
 * progress, and a repeated settings request would only start a second push in parallel with it,
 * which slows Home Assistant down and delays both pushes (#636).
 *
 * @see blueprint_setting_received()
 */
extern uint32_t blueprint_last_setting_ms;

/**
 * @brief Record that a setting or binding was just received from the Blueprint.
 *
 * Called by the API actions that carry settings (`page: mem`) and bindings.
 */
inline void blueprint_setting_received() { blueprint_last_setting_ms = App.get_loop_component_start_time(); }

/**
 * @brief Check if the Blueprint has sent nothing for a while, so no settings push is in progress.
 *
 * @param quiet_ms Time without any setting from the Blueprint to consider its push as ended, in milliseconds.
 * @return true when nothing was received from the Blueprint for at least `quiet_ms`, or nothing at all yet.
 */
inline bool blueprint_settings_quiet(const uint32_t quiet_ms) {
  return blueprint_last_setting_ms == 0 ||
         static_cast<uint32_t>(App.get_loop_component_start_time() - blueprint_last_setting_ms) >= quiet_ms;
}

/**
 * @brief State of the global settings the panel requests from the Blueprint (#664).
 *
 * Only the panel requests its settings: on boot, when the display restarts, and when the Blueprint tells that
 * the settings it has are stale (`settings_stale`, after an automation reload or a Home Assistant start).
 * The Blueprint ends each full send with `settings_end`, so the panel knows the settings arrived completely,
 * and requests them again when that end marker does not arrive.
 */
enum class BlueprintSettingsState : uint8_t {
  NEEDED = 0,  ///< Needed and not requested from Home Assistant yet (boot, display restart, stale settings, retry)
  PENDING,     ///< Requested from Home Assistant, waiting for the end marker (`settings_end`)
  COMPLETE,    ///< End marker received: the panel has the complete settings
  FAILED,      ///< No end marker after the last allowed request; requested again only when needed again
};

/// @brief State of the global settings requested from the Blueprint, see BlueprintSettingsState.
extern BlueprintSettingsState blueprint_settings_state;

/// @brief Full requests sent to Home Assistant since the settings were last needed; limits the retries.
extern uint8_t blueprint_settings_requests;

/// @brief The display restarted, or Home Assistant disconnected, during a send: requested again once it ends.
extern bool blueprint_settings_resend;

/// @brief NSPanel Easy panels in Home Assistant, sent by the Blueprint with the end of the settings; 0 while unknown.
extern uint8_t blueprint_panel_count;

/// @brief Position of this panel among them, from 0; valid only with a known blueprint_panel_count.
extern uint8_t blueprint_panel_index;

/// @brief Position set by the user (`panel_order`) in place of blueprint_panel_index; -1 for none.
extern int16_t panel_order_override;

/**
 * @brief The panel before this one in the order has sent its settings: this panel's turn has come.
 *
 * Set by the Blueprint (`settings_turn`) and cleared when a wait for this panel's slot starts, so only a turn given
 * during that wait counts. It ends the wait early; the end of the slot stays the deadline when no turn comes.
 */
extern bool blueprint_settings_turn;

/**
 * @brief Wait before a request that the panels of an installation tend to make at the same time.
 *
 * With the number of panels known, each panel gets its own slot in the window, by its position (or the one
 * set by the user): the panels are spread evenly, and a single panel does not wait. Unknown (an older
 * Blueprint, or before the first settings), a random time in the window.
 *
 * @param min_ms Start of the window, in milliseconds.
 * @param max_ms End of the window, in milliseconds; not below min_ms.
 * @return The wait, in milliseconds: 0 for a single panel, otherwise from min_ms to max_ms.
 */
uint32_t panel_slot_wait_ms(uint32_t min_ms, uint32_t max_ms);

/**
 * @brief Position of this panel among the panels of the installation, as used by panel_slot_wait_ms().
 *
 * The position set by the user (`panel_order`) wins over the one found by the Blueprint, and a position
 * beyond the panels found makes room for it.
 *
 * @param[out] index Position of this panel, from 0.
 * @param[out] count Number of panels, at least index + 1.
 * @return false while the number of panels is unknown (index is then the user's position, if any).
 */
bool panel_slot_position(uint16_t &index, uint16_t &count);

/**
 * @brief Loop time at which the boot sequence started waiting for the Blueprint settings.
 *
 * @see blueprint_wait_start()
 * @see blueprint_wait_expired()
 */
extern uint32_t blueprint_wait_started_ms;

/**
 * @brief Record that the boot sequence starts waiting for the Blueprint settings now.
 *
 * Called once per boot sequence, before its first wait for the Blueprint.
 */
inline void blueprint_wait_start() { blueprint_wait_started_ms = App.get_loop_component_start_time(); }

/**
 * @brief Check if the boot sequence should stop waiting for the Blueprint settings.
 *
 * The boot sequence must complete also when the Blueprint cannot answer, so the panel keeps
 * working on its own with the settings it has stored (#516):
 * - Without Home Assistant there is no Blueprint to wait for.
 * - With Home Assistant connected, the wait ends after `timeout_ms`, unless settings are still
 *   arriving: a push in progress on a slow Home Assistant is not a missing Blueprint (#636).
 * - Settings that keep arriving extend the wait up to twice `timeout_ms` only, so nothing can
 *   hold the boot forever.
 *
 * The wait is counted from blueprint_wait_start(), which the boot sequence calls once, so waiting
 * for the Blueprint again later in the same boot does not start a new timeout.
 *
 * @param api_connected Whether Home Assistant is connected (with state subscription).
 * @param timeout_ms Time to wait for the Blueprint while Home Assistant is connected, in milliseconds.
 * @param quiet_ms Time without any setting from the Blueprint to consider its push as ended, in milliseconds.
 * @return true when the boot sequence should go on without the Blueprint, false to keep waiting.
 */
inline bool blueprint_wait_expired(const bool api_connected, const uint32_t timeout_ms, const uint32_t quiet_ms) {
  if (!api_connected) {
    return true;
  }  // if (!api_connected)
  const uint32_t now = App.get_loop_component_start_time();
  const uint32_t waited_ms = now - blueprint_wait_started_ms;
  if (waited_ms < timeout_ms) {
    return false;
  }  // if still within the timeout
  if (waited_ms / 2 >= timeout_ms) {
    return true;
  }  // if the extension for settings still arriving is also over
  return blueprint_settings_quiet(quiet_ms);
}

/**
 * @brief Fire a Home Assistant event for NSPanel HA Blueprint
 *
 * Automatically adds device_name, type and, when available, api_version to the event data.
 *
 * @param type Event type (e.g., "button_click", "page_changed", "boot")
 * @param data Additional event data (device_name, type and api_version added automatically)
 *
 * @note The event name is automatically set to "esphome.nspanel_easy"
 * @note Call init_device_name_cache() during boot before using this function
 *
 * @code
 * fire_ha_event("button_click", {
 *   {"page", "home"},
 *   {"component", "bt_left"}
 * });
 * @endcode
 */
void fire_ha_event(const std::string &type, std::map<std::string, std::string> data);

/// @brief One field of a Home Assistant event: key and value as C strings, valid for the call.
struct HaEventField {
  const char *key;    ///< Field name
  const char *value;  ///< Field value; a null value leaves the field out
};

/**
 * @brief Fire a Home Assistant event from a braced list of C strings.
 *
 * The form every call site uses: a braced list of {key, value} C strings is a
 * small constant array, so each call site only passes pointers, and the map the
 * event needs is built once, here, instead of inline at every call site. Values
 * must outlive the call, which temporaries in the call expression do.
 *
 * @param type Event type (e.g., "button_click", "page_changed", "boot")
 * @param data Additional event data (device_name, type and api_version added automatically)
 *
 * @code
 * fire_ha_event("button_click", {
 *   {"page", "home"},
 *   {"component", "bt_left"}
 * });
 * @endcode
 */
void fire_ha_event(const char *type, std::initializer_list<HaEventField> data = {});

/**
 * @brief Whether the status page stays open until the user closes it, also across restarts (#841).
 *
 * Kept by the display in its EEPROM, as the display opens the page by itself when it starts, before ESPHome
 * connects. The TFT reports it with its settings (`report_display`), and the page changes follow it: opened from
 * the settings page, closed by leaving the page to any page but the screensaver (a display restart).
 */
extern bool status_page_pinned;

/// @brief millis_64() when Home Assistant connected, for the status page; 0 while it is not connected.
extern uint64_t ha_connected_since_ms;

/// @brief Address of Home Assistant as last seen by the API, for the status page; empty until it connects.
extern std::string ha_address;

/**
 * @brief Follow the connection of Home Assistant, for the status page.
 * @param connected Whether Home Assistant is connected now.
 */
inline void ha_connection_update(const bool connected) {
  if (!connected) {
    ha_connected_since_ms = 0;
  } else if (ha_connected_since_ms == 0) {
    ha_connected_since_ms = millis_64();
  }  // if (connected)
}

}  // namespace esphome::nspanel_easy
