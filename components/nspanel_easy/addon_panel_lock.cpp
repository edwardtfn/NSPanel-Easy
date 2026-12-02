// addon_panel_lock.cpp - Panel lock (child lock) state and PIN checks (#180)

#ifdef NSPANEL_EASY_ADDON_PANEL_LOCK

#include "addon_panel_lock.h"

namespace esphome::nspanel_easy {

bool panel_locked = false;
uint8_t panel_lock_failed_attempts = 0;
uint32_t panel_lock_lockout_start_ms = 0;
bool panel_lock_lockout_active = false;

bool panel_lock_pin_valid(const std::string &pin) {
  if (pin.size() < PANEL_LOCK_PIN_MIN_LENGTH or pin.size() > PANEL_LOCK_PIN_MAX_LENGTH)
    return false;
  for (const char c : pin) {
    if (c < '0' or c > '9')
      return false;
  }  // for (c : pin)
  return true;
}

PanelLockMode panel_lock_mode(bool pin_set) {
  if (!panel_locked)
    return PanelLockMode::UNLOCKED;
  return pin_set ? PanelLockMode::PIN : PanelLockMode::REMOTE;
}

uint32_t panel_lock_lockout_remaining_ms(uint32_t now_ms, uint32_t lockout_ms) {
  if (!panel_lock_lockout_active)
    return 0;
  const uint32_t elapsed_ms = now_ms - panel_lock_lockout_start_ms;  // Unsigned: safe across the millis() wrap
  if (elapsed_ms >= lockout_ms) {
    panel_lock_reset_attempts();
    return 0;
  }  // if (lockout over)
  return lockout_ms - elapsed_ms;
}

PanelLockPinResult panel_lock_check_pin(const std::string &stored, const std::string &entered, uint32_t now_ms,
                                        uint8_t max_attempts, uint32_t lockout_ms) {
  if (!panel_lock_pin_valid(stored))
    return PanelLockPinResult::NO_PIN;
  if (panel_lock_lockout_remaining_ms(now_ms, lockout_ms) > 0)
    return PanelLockPinResult::LOCKED_OUT;

  // Compare every digit of the entered PIN, so the time to answer does not depend on where it differs
  uint8_t diff = static_cast<uint8_t>(stored.size() != entered.size());
  for (size_t i = 0; i < entered.size(); i++) {
    const char expected = i < stored.size() ? stored[i] : '\0';
    diff |= static_cast<uint8_t>(expected ^ entered[i]);
  }  // for (i : entered)

  if (diff == 0) {
    panel_lock_reset_attempts();
    return PanelLockPinResult::ACCEPTED;
  }  // if (diff == 0)

  if (panel_lock_failed_attempts < UINT8_MAX)
    panel_lock_failed_attempts++;
  if (max_attempts > 0 and panel_lock_failed_attempts >= max_attempts) {
    panel_lock_lockout_active = true;
    panel_lock_lockout_start_ms = now_ms;
    return PanelLockPinResult::LOCKOUT;
  }  // if (attempts limit reached)
  return PanelLockPinResult::REJECTED;
}

uint32_t panel_lock_auto_lock_delay_ms(const optional<size_t> &index) {
  static constexpr size_t COUNT = sizeof(PANEL_LOCK_AUTO_LOCK_DELAYS_S) / sizeof(PANEL_LOCK_AUTO_LOCK_DELAYS_S[0]);
  if (!index.has_value() or *index >= COUNT)
    return UINT32_MAX;
  const uint32_t delay_s = PANEL_LOCK_AUTO_LOCK_DELAYS_S[*index];
  if (delay_s == UINT32_MAX)
    return UINT32_MAX;
  return delay_s * 1000UL;
}

void panel_lock_reset_attempts() {
  panel_lock_failed_attempts = 0;
  panel_lock_lockout_active = false;
  panel_lock_lockout_start_ms = 0;
}

bool panel_lock_allows_display_event(const std::string &page) {
  if (!panel_locked)
    return true;
  // The keypad unlocks the panel; the boot page reports the display settings (also from the blank TFT)
  return page == "keyb_num" or page == "boot" or page == "blank";
}

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_ADDON_PANEL_LOCK
