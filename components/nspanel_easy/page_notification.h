// page_notification.h

#pragma once

#ifdef NSPANEL_EASY_PAGE_NOTIFICATION

#include <cstdint>
#include <string>

namespace esphome::nspanel_easy {

extern std::string notification_label;
extern std::string notification_text;
extern uint16_t notification_icon_color_normal;
extern uint16_t notification_icon_color_unread;

/**
 * @brief Options of an actionable notification (#189).
 *
 * All off by default, which is a plain notification. Times are in seconds, and 0 turns the option off.
 */
struct NotificationOptions {
  uint16_t timeout{0};         ///< Time before the notification clears itself
  uint16_t keep_on{0};         ///< Time the display stays on at the regular brightness, without dimming or sleeping
  uint16_t sound_repeat{0};    ///< Interval to play the sound again while the notification is unread
  uint16_t sound_duration{0};  ///< Time the repeated sound keeps playing, or 0 to repeat until read
  bool sound_force{false};     ///< Play the sound even with the notification sound switch off
  uint16_t tag{0};             ///< Reported in the button events, so the sender knows which notification was answered
};

/**
 * @brief One-shot options for the next notification.
 *
 * Set with `component_val` (`page: mem`) right before `notification_show`, which moves them to
 * `notification_options` and resets these. Nothing is kept for later notifications, nor across restarts.
 */
extern NotificationOptions notification_options_next;

/// Options of the notification currently shown. Reset when it is cleared.
extern NotificationOptions notification_options;

/// Counts the notifications shown, so a button press is matched to the notification it was made on, also when a
/// later one has the same tag. Wraps around, which is harmless: only equality with the value at the press counts.
extern uint32_t notification_serial;

/// Time (`millis()`) the current notification was shown, to stop its repeated sound after `sound_duration`.
extern uint32_t notification_shown_ms;

/**
 * @brief The display reported the notification page since the current notification was shown.
 *
 * Until then, and for at most NOTIFICATION_PAGE_REPORT_GRACE_MS after the notification was shown, a page report still
 * on its way from before (another page) is not the user leaving the page, so it does not end the alerts.
 */
extern bool notification_page_reached;

/// Time after a notification is shown in which a report of another page is taken as one sent before it
static constexpr uint32_t NOTIFICATION_PAGE_REPORT_GRACE_MS = 2000;

/**
 * @brief Check whether the repeated sound of the current notification has played for its whole duration.
 * @return true when the notification has a sound duration and that time has passed since it was shown.
 */
bool notification_sound_duration_reached();

/**
 * @brief Set one of the one-shot options for the next notification.
 *
 * @param id Option name, as sent with `component_val` (`page: mem`): `notification_timeout`,
 *           `notification_keep_on`, `notification_sound_repeat`, `notification_sound_duration`,
 *           `notification_sound_force` or `notification_tag`.
 * @param val New value, clamped to the option's range.
 * @return true when `id` is a notification option, false otherwise.
 */
bool notification_option_set(const std::string &id, int32_t val);

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_NOTIFICATION
