// base.cpp
#include "base.h"
#include "esphome/core/application.h"
#include "esphome/core/helpers.h"  // For random_uint32()
#include <algorithm>

namespace esphome::nspanel_easy {

static const char *TAG_COMPONENT_BASE = "nspanel.component.base";

// Define the global system flags variable (starts with all flags false via default constructor)
SystemFlags system_flags{};

// Define the global blueprint status flags variable (starts with all flags false via default constructor)
BlueprintStatusFlags blueprint_status_flags{};

// API version provided by this firmware; not reported until set during boot
const char *firmware_api_version = nullptr;

// Cached device name to avoid repeated lookups and string copies
std::string cached_device_name;

// Active unavailable-entity behaviour. Defaults to INDICATE so a panel that has
// not yet received the setting still distinguishes unavailable from off.
UnavailableBehavior unavailable_behavior = UnavailableBehavior::INDICATE;

// Pending visibility restore after leaving HIDE; see base.h.
bool unavailable_unhide_pending = false;

// Whether the Home Assistant values on display are stale; see base.h.
// Set from the start: after a restart nothing was received from Home Assistant yet.
bool api_stale = true;

// Loop time of the last setting or binding received from the Blueprint; see base.h.
uint32_t blueprint_last_setting_ms = 0;

// Loop time at which the boot sequence started waiting for the Blueprint; see base.h.
uint32_t blueprint_wait_started_ms = 0;

// State of the global settings requested from the Blueprint; see base.h.
// Needed from the start: nothing was requested since the panel started.
BlueprintSettingsState blueprint_settings_state = BlueprintSettingsState::NEEDED;

// Full requests sent to Home Assistant since the settings were last needed; see base.h.
uint8_t blueprint_settings_requests = 0;

// The display restarted during a send; see base.h.
bool blueprint_settings_resend = false;

// NSPanel Easy panels in Home Assistant, and this panel's position among them; see base.h.
uint8_t blueprint_panel_count = 0;
uint8_t blueprint_panel_index = 0;

// Position set by the user; see base.h.
int16_t panel_order_override = -1;

// This panel's turn for the settings request; see base.h.
bool blueprint_settings_turn = false;

bool panel_slot_position(uint16_t &index, uint16_t &count) {
  if (blueprint_panel_count == 0) {
    // Unknown: only the position set by the user, if any
    index = (panel_order_override >= 0) ? static_cast<uint16_t>(panel_order_override) : 0;
    count = 0;
    return false;
  }  // if (blueprint_panel_count == 0)
  // A position set by the user beyond the panels found makes room for it
  index = (panel_order_override >= 0) ? static_cast<uint16_t>(panel_order_override)
                                      : std::min<uint16_t>(blueprint_panel_index, blueprint_panel_count - 1);
  count = std::max<uint16_t>(blueprint_panel_count, index + 1);
  return true;
}

uint32_t panel_slot_wait_ms(uint32_t min_ms, uint32_t max_ms) {
  if (blueprint_panel_count == 1 and panel_order_override < 1)
    return 0;  // Alone: nothing to wait for
  if (max_ms <= min_ms)
    return min_ms;
  const uint32_t span_ms = max_ms - min_ms;
  uint16_t index = 0;
  uint16_t count = 0;
  if (!panel_slot_position(index, count))
    return min_ms + random_uint32() % (span_ms + 1);  // Unknown: a random time in the window
  return min_ms + static_cast<uint32_t>(static_cast<uint64_t>(span_ms) * index / count);
}

// The status page stays open across restarts; see base.h. Reported by the display.
bool status_page_pinned = false;

// When Home Assistant connected; see base.h.
uint64_t ha_connected_since_ms = 0;

// Address of Home Assistant; see base.h.
std::string ha_address;

// Fire a Home Assistant event for NSPanel HA Blueprint
void fire_ha_event(const std::string &type, std::map<std::string, std::string> data) {
  // Add device name and type to the event data
  data["device_name"] = cached_device_name;
  data["type"] = type;
  // Reported in every event, so the Blueprint can check it before calling any action
  if (firmware_api_version != nullptr) {
    data["api_version"] = firmware_api_version;
  }  // if (firmware_api_version != nullptr)

  // Log the event being fired
  ESP_LOGD(TAG_COMPONENT_BASE, "Firing HA event: %s", type.c_str());

// Log additional data if verbose logging is enabled
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_VERBOSE
  for (const auto &[key, value] : data) {
    ESP_LOGVV(TAG_COMPONENT_BASE, "  Event data: %s=%s", key.c_str(), value.c_str());
  }
#endif

  // Create API device and fire the event
  esphome::api::CustomAPIDevice ha_event;
  ha_event.fire_homeassistant_event("esphome.nspanel_easy", data);

  ESP_LOGV(TAG_COMPONENT_BASE, "HA event 'esphome.nspanel_easy' sent successfully");
}

void fire_ha_event(const char *type, std::initializer_list<HaEventField> data) {
  std::map<std::string, std::string> fields;
  for (const HaEventField &field : data) {
    if (field.key != nullptr && field.value != nullptr) {
      fields.emplace(field.key, field.value);
    }
  }  // for each field
  fire_ha_event(std::string(type != nullptr ? type : ""), std::move(fields));
}

}  // namespace esphome::nspanel_easy
