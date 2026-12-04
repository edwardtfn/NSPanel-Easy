// page_notification.cpp

#ifdef NSPANEL_EASY_PAGE_NOTIFICATION

#include "page_notification.h"

#include <algorithm>  // For std::clamp
#include <cinttypes>  // For PRIu16

#include "esphome/core/log.h"  // For ESP_LOGD

namespace esphome::nspanel_easy {

static const char *const TAG = "nspanel.page.notification";

std::string notification_label;
std::string notification_text;
uint16_t notification_icon_color_normal = 52857;
uint16_t notification_icon_color_unread = 63488;

NotificationOptions notification_options_next;
NotificationOptions notification_options;
uint32_t notification_serial = 0;

bool notification_option_set(const std::string &id, int32_t val) {
  const uint16_t value = static_cast<uint16_t>(std::clamp<int32_t>(val, 0, UINT16_MAX));
  if (id == "notification_timeout") {
    notification_options_next.timeout = value;
  } else if (id == "notification_keep_on") {
    notification_options_next.keep_on = value;
  } else if (id == "notification_sound_repeat") {
    notification_options_next.sound_repeat = value;
  } else if (id == "notification_sound_force") {
    notification_options_next.sound_force = value > 0;
  } else if (id == "notification_tag") {
    notification_options_next.tag = value;
  } else {
    return false;
  }  // if (id)
  ESP_LOGD(TAG, "Next notification: %s=%" PRIu16, id.c_str(), value);
  return true;
}

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_NOTIFICATION
