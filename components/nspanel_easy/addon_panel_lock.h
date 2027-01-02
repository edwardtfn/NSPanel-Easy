// addon_panel_lock.h - Panel lock (child lock) state and PIN checks (#180)

#pragma once

#ifdef NSPANEL_EASY_ADDON_PANEL_LOCK

#include <cstddef>  // For size_t
#include <cstdint>
#include <string>

namespace esphome::nspanel_easy {

/// Lock mode, also sent to the display's `panel_lock` variable (see `program.nx`)
enum class PanelLockMode : uint8_t {
  UNLOCKED = 0,  ///< Normal use
  PIN = 1,       ///< Locked: a touch opens the keypad, and the PIN unlocks the panel
  REMOTE = 2,    ///< Locked without a PIN: only Home Assistant unlocks the panel, touches are ignored
};

/// Result of a PIN entered on the panel's keypad
enum class PanelLockPinResult : uint8_t {
  ACCEPTED,    ///< Right PIN: the panel can be unlocked
  REJECTED,    ///< Wrong PIN: one more failed attempt
  LOCKOUT,     ///< Wrong PIN that reached the attempts limit: the keypad is blocked from now on
  LOCKED_OUT,  ///< Not checked: the keypad is blocked after too many wrong PINs
  NO_PIN,      ///< Not checked: no PIN is set, so the panel is only unlocked from Home Assistant
};

static constexpr size_t PANEL_LOCK_PIN_MIN_LENGTH = 4;  ///< Shortest PIN accepted
static constexpr size_t PANEL_LOCK_PIN_MAX_LENGTH = 8;  ///< Longest PIN accepted

/// Text reported to Home Assistant for the PIN entity when a PIN is set: the PIN itself never leaves the panel
static constexpr const char *PANEL_LOCK_PIN_MASK = "********";

extern bool panel_locked;                     ///< Whether the panel is locked (mirror of the lock entity state)
extern uint8_t panel_lock_failed_attempts;    ///< Wrong PINs in a row since the last right PIN or lockout
extern uint32_t panel_lock_lockout_start_ms;  ///< `millis()` when the current lockout started
extern bool panel_lock_lockout_active;        ///< Whether the keypad is blocked after too many wrong PINs
extern bool panel_lock_hw_buttons_allowed;    ///< Mirror of the "Hardware buttons when locked" switch

/**
 * @brief Check whether the panel lock blocks the hardware buttons now.
 *
 * The lock filters the buttons' input, but a click recognized from presses made before the panel locked is
 * dispatched after it (e.g. a short click waiting out the double click window), so dispatch checks this too.
 *
 * @return true when the panel is locked and the hardware buttons are not allowed while locked.
 */
inline bool panel_lock_blocks_hw_buttons() { return panel_locked && !panel_lock_hw_buttons_allowed; }

/**
 * @brief Check whether a text is a valid PIN.
 *
 * @param pin Text to check.
 * @return true for PANEL_LOCK_PIN_MIN_LENGTH to PANEL_LOCK_PIN_MAX_LENGTH digits (0-9), nothing else.
 */
bool panel_lock_pin_valid(const std::string &pin);

/**
 * @brief Lock mode for the current lock state and PIN.
 *
 * @param pin_set Whether a valid PIN is stored.
 * @return PanelLockMode::UNLOCKED when unlocked, otherwise PIN or REMOTE depending on @p pin_set.
 */
PanelLockMode panel_lock_mode(bool pin_set);

/**
 * @brief Remaining time of the current lockout.
 *
 * Ends the lockout (and resets the failed attempts) once its time is over.
 *
 * @param now_ms      Current `millis()`.
 * @param lockout_ms  Duration of a lockout.
 * @return Remaining milliseconds, or 0 when the keypad is not blocked.
 */
uint32_t panel_lock_lockout_remaining_ms(uint32_t now_ms, uint32_t lockout_ms);

/**
 * @brief Check a PIN entered on the panel's keypad, counting the failed attempts.
 *
 * The comparison takes the same time for any entered PIN of a given length, so the time to answer
 * tells nothing about how many digits are right.
 *
 * @param stored        PIN set for the panel (empty when none).
 * @param entered       PIN entered on the keypad.
 * @param now_ms        Current `millis()`.
 * @param max_attempts  Wrong PINs in a row that block the keypad (0 = never blocked).
 * @param lockout_ms    How long the keypad stays blocked.
 * @return The result of the check. On PanelLockPinResult::ACCEPTED, the failed attempts are reset.
 */
PanelLockPinResult panel_lock_check_pin(const std::string &stored, const std::string &entered, uint32_t now_ms,
                                        uint8_t max_attempts, uint32_t lockout_ms);

/**
 * @brief Auto-lock delay for the `Timeout Panel Lock` value.
 *
 * @param seconds Timeout in seconds (0 = disabled).
 * @return Delay in milliseconds, or UINT32_MAX when the auto-lock is disabled (0, negative or not a number).
 */
uint32_t panel_lock_auto_lock_delay_ms(float seconds);

/**
 * @brief Clear the failed attempts and any lockout, e.g. when Home Assistant locks or unlocks the panel.
 */
void panel_lock_reset_attempts();

/**
 * @brief Whether an event from the display may be handled while the panel is locked.
 *
 * While locked, only the keypad that unlocks the panel and the display settings reported by the boot page reach
 * the firmware: any other event, such as a click on a page opened for a moment before the lock closes it, is
 * dropped before it reaches Home Assistant.
 *
 * @param page Page that produced the event, as reported by the display (first CSV field).
 * @return true when the event may be handled.
 */
bool panel_lock_allows_display_event(const std::string &page);

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_ADDON_PANEL_LOCK
