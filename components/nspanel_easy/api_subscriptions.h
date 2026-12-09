// api_subscriptions.h

#pragma once

#ifdef NSPANEL_EASY_SUBSCRIBE

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "all_icons.h"
#include "nextion_constants.h"

/**
 * @file api_subscriptions.h
 * @brief Direct Home Assistant state subscriptions for NSPanel components.
 *
 * The blueprint pushes a set of bindings (which entity drives which component)
 * once per session. ESPHome persists them, re-subscribes on every boot, and
 * renders state changes locally, so no automation runs per state change.
 *
 * Why persistence is load-bearing:
 * APIConnection::process_state_subscriptions_() latches state_subs_at_ to -1
 * once the burst that follows SubscribeHomeAssistantStatesRequest drains, so a
 * subscription registered later is stored and never sent. The blueprint can
 * only push after the API is connected, which is always after that burst.
 * Bindings therefore take effect on the following boot, and a binding change
 * schedules a restart. Should ESPHome gain runtime subscriptions, the
 * persistence layer and the restart can both be removed.
 *
 * Rendering is dispatched through a function pointer resolved from the target
 * page at load time. Classification lives here and never inside a renderer, so
 * on/off semantics cannot drift between component types.
 */

namespace esphome::nspanel_easy {

/// @brief Tracked visibility of a component whose initial state is not known.
enum class Visibility : uint8_t {
  UNKNOWN,  ///< Never resolved; the next update must write, whatever it decides
  HIDDEN,
  SHOWN,
};

/// @brief Persisted format version. Bump whenever SubBinding's layout changes.
static constexpr uint8_t SUB_FORMAT_VERSION = 8;  // 8: Bindings stored packed, without the unused bytes (#790)

/// @brief Upper bound on bindings; storage is allocated to the configured count, not this.
#ifndef NSPANEL_EASY_SUB_MAX
#define NSPANEL_EASY_SUB_MAX 128
#endif  // NSPANEL_EASY_SUB_MAX
static constexpr uint16_t SUB_MAX = NSPANEL_EASY_SUB_MAX;

/**
 * @brief Bytes per persisted NVS chunk of the packed bindings.
 *
 * The bindings are stored packed: each one is a flags byte followed by its five
 * strings, each with only its own characters and a null terminator, so a typical
 * binding takes about a third of sizeof(SubBinding). The packed stream is then
 * cut into chunks of this size, each stored as one NVS blob.
 *
 * Small on purpose: NVS needs room for the new copy of a blob before releasing
 * the old one, so a large blob can fail with ESP_ERR_NVS_NOT_ENOUGH_SPACE on a
 * partition that is merely fragmented. 480 bytes is 15 NVS entries, plus its
 * headers, well inside one NVS page.
 */
static constexpr uint16_t SUB_PACK_CHUNK_BYTES = 480;

/**
 * @brief Size of the stored entity_id buffer, including the null terminator.
 *
 * Configurable because it is the one field whose natural length is set by the
 * user's Home Assistant rather than by this project: integrations that derive
 * an entity_id from a location or a device name can exceed any fixed default.
 * An entity_id that does not fit is not bound: the binding is cleared and a
 * warning reports the size to set. Raising this costs SUB_ENTITY_LEN bytes per live
 * binding in RAM, which is why it is a per-installation knob rather than a generous
 * constant. It does not change the storage needed, as the bindings are stored packed.
 *
 * A stored entity_id longer than this (after lowering it) fails the integrity check
 * at boot, and the Blueprint sends the bindings again.
 */
#ifndef NSPANEL_EASY_SUB_ENTITY_LEN
#define NSPANEL_EASY_SUB_ENTITY_LEN 96
#endif  // NSPANEL_EASY_SUB_ENTITY_LEN

static constexpr uint8_t SUB_ATTR_LEN = 24;                             ///< Longest stored attribute name
static constexpr uint8_t SUB_COMPONENT_LEN = 16;                        ///< Longest stored component name
static constexpr uint8_t SUB_DEVICE_CLASS_LEN = 40;                     ///< Longest device_class, null included
static constexpr uint8_t SUB_ENTITY_LEN = NSPANEL_EASY_SUB_ENTITY_LEN;  ///< entity_id buffer, null included
static constexpr uint8_t SUB_PAGE_LEN = 13;                             ///< Longest stored page name ("buttonpage01")
static constexpr uint8_t SUB_STATE_LEN = 64;  ///< Longest state or attribute ("mdi:..." names)

// Held in a uint8_t in SubHeader, so the contract check cannot represent more.
// The lower bound is the shortest buffer that still fits a realistic entity_id.
static_assert(NSPANEL_EASY_SUB_ENTITY_LEN >= 32, "api_subscribe_entity_len must be at least 32");
static_assert(NSPANEL_EASY_SUB_ENTITY_LEN <= 255, "api_subscribe_entity_len must not exceed 255");

/// @brief Attribute subscribed alongside the state for climate bindings, unlike
///        SubBinding::attribute which is subscribed instead of the state.
static constexpr const char SUB_HVAC_ACTION[] = "hvac_action";

/// @brief Attribute of a calendar entity with the start of its current or next event.
static constexpr const char SUB_CALENDAR_START[] = "start_time";

/// @brief Length of a calendar start time ("YYYY-MM-DD HH:MM:SS") with its terminator.
static constexpr uint8_t SUB_CALENDAR_START_LEN = 20;

/// @brief Consecutive unverified commits tolerated before refusing to commit again.
static constexpr uint8_t SUB_MAX_UNVERIFIED_COMMITS = 3;

/// @brief Push identifier buffer, null included. The Blueprint sends a UTC timestamp (YYYYMMDDTHHMMSSffffff, 21 chars).
/// Longer identifiers are rejected, as a truncated copy would no longer match the end marker.
static constexpr uint8_t SUB_PUSH_ID_LEN = 24;

/// @brief How long after a push ends a call from an older push is still treated as late and ignored.
static constexpr uint32_t SUB_LATE_CALL_WINDOW_MS = 60000;

/**
 * @brief Classification of a Home Assistant state string.
 *
 * Tri-state plus a transitional case. A state belonging to no known set hides
 * the component in both polarities, so an unrecognised value never lights an
 * inverted component by accident. A transitional state shows it in both, so
 * movement is surfaced regardless of how the binding is configured.
 */
enum SubEntityState : uint8_t {
  SUB_STATE_NEITHER = 0,   ///< Unusable or unrecognised; hidden either way
  SUB_STATE_OFF,           ///< Inactive for this domain
  SUB_STATE_ON,            ///< Active for this domain
  SUB_STATE_TRANSITIONAL,  ///< In motion; shown in both polarities
  SUB_STATE_UNAVAILABLE,   ///< Entity reported unavailable; see UnavailableBehavior
};

/**
 * @brief Domains that need on-device handling beyond the generic state lists.
 *
 * Most of these have a visible state set spanning more than one state, so they
 * need on-device icon and colour resolution. SUB_DOMAIN_VALUE is the exception:
 * its appearance comes from the blueprint like any generic entity, but its
 * state is a free-form value that the generic on/off lists cannot classify.
 * Every other domain has a single visible state per polarity, so the blueprint
 * resolves the appearance once and pushes it, and ESPHome only toggles
 * visibility.
 *
 * Values are appended only. Bindings persist the domain, and although it is
 * re-derived on load, keeping the numbering stable avoids surprises.
 */
enum SubDomain : uint8_t {
  SUB_DOMAIN_GENERIC = 0,   ///< Appearance supplied by the blueprint
  SUB_DOMAIN_ALARM,         ///< alarm_control_panel
  SUB_DOMAIN_CLIMATE,       ///< climate; also subscribes to the hvac_action attribute
  SUB_DOMAIN_COVER,         ///< cover; device_class dependent
  SUB_DOMAIN_LOCK,          ///< lock
  SUB_DOMAIN_WATER_HEATER,  ///< water_heater
  SUB_DOMAIN_VALUE,         ///< input_number, number, sensor; any usable non-false value is active
  SUB_DOMAIN_CALENDAR,      ///< calendar; also subscribes to the start_time attribute, for the chip lead time
};

/// @brief Icon and colour for a component in a given state.
struct SubAppearance {
  const char *icon;  ///< UTF-8 MDI codepoint, or nullptr when the blueprint supplies it
  uint16_t color;    ///< RGB565 foreground colour
};

/**
 * @brief Persisted binding between a Home Assistant entity and a component.
 *
 * The entity field is the storage the API points at: the const char* overload
 * of subscribe_home_assistant_state() keeps the pointer without copying. The
 * binding array is allocated once at boot and never resized, so the pointer
 * stays valid for the lifetime of the process.
 */
struct SubBinding {
  char entity[SUB_ENTITY_LEN];              ///< entity_id; empty means the slot is unused
  char page[SUB_PAGE_LEN];                  ///< Target page, e.g. "chips"
  char component[SUB_COMPONENT_LEN];        ///< Target component, e.g. "chip01"
  char device_class[SUB_DEVICE_CLASS_LEN];  ///< HA device_class, empty when unset
  char attribute[SUB_ATTR_LEN];             ///< Attribute to read instead of the state; empty to use the state
  uint8_t domain;                           ///< SubDomain, derived from entity at bind time
  bool inverted;                            ///< Show while the entity is inactive
};

/// @brief Longest packed binding: the flags byte and the five strings at their longest, with their terminators.
static constexpr uint16_t SUB_PACK_BINDING_MAX =
    1 + SUB_ENTITY_LEN + SUB_PAGE_LEN + SUB_COMPONENT_LEN + SUB_DEVICE_CLASS_LEN + SUB_ATTR_LEN;

/// @brief Longest packed stream, for SUB_MAX bindings.
static constexpr uint32_t SUB_PACK_MAX_BYTES = static_cast<uint32_t>(SUB_MAX) * SUB_PACK_BINDING_MAX;

/// @brief Number of NVS chunks needed for the longest packed stream.
static constexpr uint16_t SUB_PACK_CHUNK_COUNT =
    static_cast<uint16_t>((SUB_PACK_MAX_BYTES + SUB_PACK_CHUNK_BYTES - 1) / SUB_PACK_CHUNK_BYTES);

/// @brief One persisted NVS chunk of the packed stream; the last one is padded with zeros.
struct SubPackChunk {
  uint8_t bytes[SUB_PACK_CHUNK_BYTES];
};

/**
 * @brief Runtime state for a binding. Never persisted.
 *
 * Appearance arrives with the binding push and is not stored, so a component
 * stays hidden after a boot until the blueprint reconnects and pushes again.
 */
struct SubRuntime {
  char state[SUB_STATE_LEN];                ///< Last raw state string
  char action[SUB_STATE_LEN];               ///< Last hvac_action value; climate bindings only
  char start_time[SUB_CALENDAR_START_LEN];  ///< Start of the current or next event; calendar bindings only
  char icon_on[4];                          ///< Blueprint-supplied icon for the active state
  char icon_off[4];                         ///< Blueprint-supplied icon for the inactive state
  uint16_t color_on;                        ///< Blueprint-supplied colour for the active state
  uint16_t color_off;                       ///< Blueprint-supplied colour for the inactive state
  SubEntityState last_state;                ///< Classification of the effective state
  bool has_appearance;                      ///< Blueprint has pushed appearance in this session
  uint16_t received;                        ///< Updates received in the current statistics window (see sub_log_stats())
  uint16_t next[3];                         ///< Next binding sharing each subscription (see sub_subscribe_all())
};

/**
 * @brief Renders a binding onto its target component.
 *
 * Receives an already-classified state so that on/off semantics stay in one
 * place. A renderer decides only how to draw, never whether the entity counts
 * as active.
 *
 * @param binding The binding being rendered.
 * @param rt Runtime state, including blueprint-supplied appearance.
 * @param state Effective state string; hvac_action for climate when usable, and "on" for a calendar
 *              chip within its lead time.
 * @param visible Whether the component should be shown.
 */
using SubRenderFn = void (*)(const SubBinding &binding, const SubRuntime &rt, const char *state, bool visible);

/// @brief Live bindings, allocated once at boot to the persisted count.
extern SubBinding *sub_bindings;

/// @brief Runtime state, parallel to sub_bindings.
extern SubRuntime *sub_runtime;

/// @brief Render function per binding, resolved from the target page at load time.
extern SubRenderFn *sub_renderers;

/// @brief Number of live bindings.
extern uint16_t sub_count;

/**
 * @brief Test whether a state string appears in a literal state list.
 *
 * @tparam N Number of entries, deduced from the array.
 * @param state State string to test.
 * @param list State literals.
 * @return true when the state matches one of the entries.
 */
template<size_t N> inline bool sub_state_in(const char *state, const char *const (&list)[N]) {
  for (size_t i = 0; i < N; ++i) {
    if (strcmp(state, list[i]) == 0) {
      return true;
    }
  }
  return false;
}

/// @brief States that carry no usable value, for any domain.
static constexpr const char *SUB_UNUSABLE_STATES[] = {"unknown", "unavailable", "none", "None"};

/// @brief States that mean the entity itself is gone, as opposed to merely
///        having no usable value yet. "unknown" is deliberately absent: a
///        `button` or `script` entity that has never run reports "unknown"
///        while remaining perfectly actionable. "none" and "None" are also
///        absent: they are not availability states in Home Assistant and can be
///        legitimate values (e.g. a `select` option). Only "unavailable" is
///        used, matching the Blueprint render and tap guard, so every surface
///        agrees on which buttons are unavailable.
static constexpr const char *SUB_UNAVAILABLE_STATES[] = {"unavailable"};

/**
 * @brief Derive the domain from an entity_id.
 *
 * @param entity_id Full entity_id, e.g. "cover.garage_door".
 * @return Matching SubDomain, or SUB_DOMAIN_GENERIC when neither on-device
 *         appearance resolution nor value classification is needed.
 */
inline SubDomain parse_sub_domain(const char *entity_id) {
  const char *dot = strchr(entity_id, '.');
  if (dot == nullptr) {
    return SUB_DOMAIN_GENERIC;
  }
  const size_t len = static_cast<size_t>(dot - entity_id);

  struct DomainEntry {
    const char *name;
    SubDomain domain;
  };
  static constexpr DomainEntry DOMAINS[] = {
      {"alarm_control_panel", SUB_DOMAIN_ALARM},
      {"calendar", SUB_DOMAIN_CALENDAR},
      {"climate", SUB_DOMAIN_CLIMATE},
      {"cover", SUB_DOMAIN_COVER},
      {"input_number", SUB_DOMAIN_VALUE},
      {"lock", SUB_DOMAIN_LOCK},
      {"number", SUB_DOMAIN_VALUE},
      {"sensor", SUB_DOMAIN_VALUE},
      {"water_heater", SUB_DOMAIN_WATER_HEATER},
  };
  for (const DomainEntry &entry : DOMAINS) {
    if (strncmp(entity_id, entry.name, len) == 0 && entry.name[len] == '\0') {
      return entry.domain;
    }
  }
  return SUB_DOMAIN_GENERIC;
}

/**
 * @brief Classify a raw Home Assistant state string for a given domain.
 *
 * Deliberately not a port of the blueprint's enum.states, which omits
 * armed_night, disagrees with itself over armed_bypass vs armed_custom_bypass,
 * never resolves water_heater operation modes, and lacks "cool".
 *
 * @param domain Domain of the bound entity.
 * @param state Raw state string, or the tracked attribute value.
 * @return Classification, or SUB_STATE_TRANSITIONAL while moving.
 */
inline SubEntityState evaluate_sub_state(SubDomain domain, const char *state) {
  if (state == nullptr || state[0] == '\0') {
    return SUB_STATE_NEITHER;  // Nothing received yet, which is not the same as unavailable
  }
  if (sub_state_in(state, SUB_UNAVAILABLE_STATES)) {
    return SUB_STATE_UNAVAILABLE;
  }
  if (sub_state_in(state, SUB_UNUSABLE_STATES)) {
    return SUB_STATE_NEITHER;
  }

  switch (domain) {
    case SUB_DOMAIN_ALARM: {
      static constexpr const char *ON_STATES[] = {
          "armed_home",          "armed_away",   "armed_night", "armed_vacation",
          "armed_custom_bypass", "armed_bypass", "triggered",
      };
      static constexpr const char *TRANSITIONAL_STATES[] = {"arming", "pending", "disarming"};
      if (sub_state_in(state, ON_STATES)) {
        return SUB_STATE_ON;
      }
      if (sub_state_in(state, TRANSITIONAL_STATES)) {
        return SUB_STATE_TRANSITIONAL;
      }
      return (strcmp(state, "disarmed") == 0) ? SUB_STATE_OFF : SUB_STATE_NEITHER;
    }  // case SUB_DOMAIN_ALARM

    case SUB_DOMAIN_CLIMATE: {
      // Receives hvac_action when that attribute holds a usable value, and the
      // hvac mode otherwise, so both vocabularies are covered here.
      static constexpr const char *ON_STATES[] = {
          "heat",   "heating", "cool",     "cooling", "heat_cool",  "dry",
          "drying", "fan",     "fan_only", "auto",    "preheating", "defrosting",
      };
      static constexpr const char *OFF_STATES[] = {"off", "idle"};
      if (sub_state_in(state, ON_STATES)) {
        return SUB_STATE_ON;
      }
      return sub_state_in(state, OFF_STATES) ? SUB_STATE_OFF : SUB_STATE_NEITHER;
    }  // case SUB_DOMAIN_CLIMATE

    case SUB_DOMAIN_COVER: {
      static constexpr const char *TRANSITIONAL_STATES[] = {"opening", "closing"};
      if (sub_state_in(state, TRANSITIONAL_STATES)) {
        return SUB_STATE_TRANSITIONAL;
      }
      if (strcmp(state, "open") == 0) {
        return SUB_STATE_ON;
      }
      return (strcmp(state, "closed") == 0) ? SUB_STATE_OFF : SUB_STATE_NEITHER;
    }  // case SUB_DOMAIN_COVER

    case SUB_DOMAIN_LOCK: {
      // "jammed" counts as active: the lock is not securing anything, which is
      // precisely what a lock indicator exists to surface.
      static constexpr const char *ON_STATES[] = {"unlocked", "open", "jammed"};
      static constexpr const char *TRANSITIONAL_STATES[] = {"locking", "unlocking", "opening"};
      if (sub_state_in(state, ON_STATES)) {
        return SUB_STATE_ON;
      }
      if (sub_state_in(state, TRANSITIONAL_STATES)) {
        return SUB_STATE_TRANSITIONAL;
      }
      return (strcmp(state, "locked") == 0) ? SUB_STATE_OFF : SUB_STATE_NEITHER;
    }  // case SUB_DOMAIN_LOCK

    case SUB_DOMAIN_WATER_HEATER: {
      // The state of a water_heater is its current operation mode.
      static constexpr const char *ON_STATES[] = {
          "on", "eco", "electric", "gas", "heat_pump", "high_demand", "performance",
      };
      if (sub_state_in(state, ON_STATES)) {
        return SUB_STATE_ON;
      }
      return (strcmp(state, "off") == 0) ? SUB_STATE_OFF : SUB_STATE_NEITHER;
    }  // case SUB_DOMAIN_WATER_HEATER

    case SUB_DOMAIN_VALUE: {
      // A value entity has no on/off vocabulary: any usable value counts as
      // active, matching the blueprint's entity_state_is_on. The exception is a
      // boolean-like value, as reported by a template sensor rendering a
      // condition, which must still hide the component when false. Unusable
      // and unavailable states were already handled above.
      static constexpr const char *OFF_STATES[] = {"off", "false", "False"};
      return sub_state_in(state, OFF_STATES) ? SUB_STATE_OFF : SUB_STATE_ON;
    }  // case SUB_DOMAIN_VALUE

    case SUB_DOMAIN_CALENDAR: {
      // A calendar is on while one of its events is ongoing. The lead time before
      // an event is applied on top of this classification (see sub_calendar_recheck()).
      if (strcmp(state, "on") == 0) {
        return SUB_STATE_ON;
      }
      return (strcmp(state, "off") == 0) ? SUB_STATE_OFF : SUB_STATE_NEITHER;
    }  // case SUB_DOMAIN_CALENDAR

    case SUB_DOMAIN_GENERIC:
    default: {
      static constexpr const char *ON_STATES[] = {"on", "true", "True", "1", "active", "home", "playing"};
      static constexpr const char *OFF_STATES[] = {
          "off", "false", "False", "0", "not_home", "idle", "standby", "paused",
      };
      if (sub_state_in(state, ON_STATES)) {
        return SUB_STATE_ON;
      }
      return sub_state_in(state, OFF_STATES) ? SUB_STATE_OFF : SUB_STATE_NEITHER;
    }  // case SUB_DOMAIN_GENERIC
  }  // switch domain
}

/**
 * @brief Resolve visibility from a classification and the inversion flag.
 *
 * @param eval Classification returned by evaluate_sub_state().
 * @param inverted Whether the binding is configured as inverted.
 * @return true when the component should be shown.
 */
inline bool sub_visible(SubEntityState eval, bool inverted) {
  if (eval == SUB_STATE_TRANSITIONAL) {
    return true;  // Movement is surfaced regardless of the configured polarity
  }
  return inverted ? (eval == SUB_STATE_OFF) : (eval == SUB_STATE_ON);
}

/**
 * @brief Per-device_class cover icons, one per state.
 *
 * Mirrors device_class_icons.cover in the blueprint. Device classes sharing the
 * same artwork are listed separately rather than aliased, so a future
 * divergence is a one-line edit. The final row, with a null device_class, is the
 * fallback for covers with no device class or an unrecognised one, and matches
 * nextion.icon.domain.cover.
 */
struct CoverIcons {
  const char *device_class;  ///< HA cover device_class, or nullptr for the fallback row
  const char *open;          ///< Icon while fully open
  const char *opening;       ///< Icon while opening
  const char *closed;        ///< Icon while fully closed
  const char *closing;       ///< Icon while closing
};

static constexpr CoverIcons COVER_ICONS[] = {
    {"awning", Icons::MDI_WINDOW_SHUTTER_OPEN, Icons::MDI_ARROW_UP_BOX, Icons::MDI_WINDOW_SHUTTER,
     Icons::MDI_ARROW_DOWN_BOX},
    {"blind", Icons::MDI_BLINDS_HORIZONTAL, Icons::MDI_ARROW_UP_BOX, Icons::MDI_BLINDS_HORIZONTAL_CLOSED,
     Icons::MDI_ARROW_DOWN_BOX},
    {"curtain", Icons::MDI_CURTAINS, Icons::MDI_ARROW_SPLIT_VERTICAL, Icons::MDI_CURTAINS_CLOSED,
     Icons::MDI_ARROW_COLLAPSE_HORIZONTAL},
    {"curtains", Icons::MDI_CURTAINS, Icons::MDI_ARROW_SPLIT_VERTICAL, Icons::MDI_CURTAINS_CLOSED,
     Icons::MDI_ARROW_COLLAPSE_HORIZONTAL},
    {"damper", Icons::MDI_CIRCLE, Icons::MDI_CIRCLE, Icons::MDI_CIRCLE_SLICE_8, Icons::MDI_CIRCLE},
    {"door", Icons::MDI_DOOR_OPEN, Icons::MDI_DOOR_OPEN, Icons::MDI_DOOR_CLOSED, Icons::MDI_DOOR_OPEN},
    {"garage", Icons::MDI_GARAGE_OPEN, Icons::MDI_ARROW_UP_BOX, Icons::MDI_GARAGE, Icons::MDI_ARROW_DOWN_BOX},
    {"garage_door", Icons::MDI_GARAGE_OPEN, Icons::MDI_ARROW_UP_BOX, Icons::MDI_GARAGE, Icons::MDI_ARROW_DOWN_BOX},
    {"gate", Icons::MDI_GATE_OPEN, Icons::MDI_GATE_ARROW_LEFT, Icons::MDI_GATE, Icons::MDI_GATE_ARROW_RIGHT},
    {"shade", Icons::MDI_ROLLER_SHADE, Icons::MDI_ARROW_UP_BOX, Icons::MDI_ROLLER_SHADE_CLOSED,
     Icons::MDI_ARROW_DOWN_BOX},
    {"shutter", Icons::MDI_WINDOW_SHUTTER_OPEN, Icons::MDI_ARROW_UP_BOX, Icons::MDI_WINDOW_SHUTTER,
     Icons::MDI_ARROW_DOWN_BOX},
    {"window", Icons::MDI_WINDOW_OPEN, Icons::MDI_ARROW_UP_BOX, Icons::MDI_WINDOW_CLOSED, Icons::MDI_ARROW_DOWN_BOX},
    {nullptr, Icons::MDI_BLINDS, Icons::MDI_BLINDS, Icons::MDI_BLINDS, Icons::MDI_BLINDS},
};

/// @brief Index of the fallback row in COVER_ICONS (the one with a null device_class).
static constexpr size_t COVER_ICONS_FALLBACK = (sizeof(COVER_ICONS) / sizeof(COVER_ICONS[0])) - 1;

/**
 * @brief Resolve the icon and colour for a component in its current state.
 *
 * Only meaningful for domains whose appearance varies across the visible state
 * set. SUB_DOMAIN_GENERIC returns a null icon, signalling the caller to use the
 * appearance the blueprint pushed.
 *
 * @param domain Domain of the bound entity.
 * @param device_class HA device_class, or an empty string when unset. Cover only.
 * @param state Effective state string; hvac_action for climate when usable, and "on" for a calendar
 *              chip within its lead time.
 * @param color_on Fallback colour for active states.
 * @param color_off Fallback colour for inactive states.
 * @return Icon codepoint and RGB565 colour.
 */
inline SubAppearance resolve_sub_appearance(SubDomain domain, const char *device_class, const char *state,
                                            uint16_t color_on, uint16_t color_off) {
  switch (domain) {
    case SUB_DOMAIN_ALARM: {
      if (strcmp(state, "armed_home") == 0)
        return {Icons::MDI_SHIELD_HOME_OUTLINE, Colors::RGB565_GREEN};
      if (strcmp(state, "armed_away") == 0)
        return {Icons::MDI_SHIELD_LOCK_OUTLINE, Colors::RGB565_GREEN};
      if (strcmp(state, "armed_night") == 0)
        return {Icons::MDI_SHIELD_MOON_OUTLINE, Colors::RGB565_GREEN};
      if (strcmp(state, "armed_vacation") == 0)
        return {Icons::MDI_SHIELD_AIRPLANE_OUTLINE, Colors::RGB565_GREEN};
      if (strcmp(state, "armed_custom_bypass") == 0 || strcmp(state, "armed_bypass") == 0)
        return {Icons::MDI_SHIELD_HALF_FULL, Colors::RGB565_GREEN};
      if (strcmp(state, "triggered") == 0)
        return {Icons::MDI_SHIELD_ALERT_OUTLINE, Colors::RGB565_RED};
      if (strcmp(state, "arming") == 0 || strcmp(state, "pending") == 0)
        return {Icons::MDI_SHIELD_OUTLINE, Colors::RGB565_YELLOW};
      if (strcmp(state, "disarming") == 0)
        return {Icons::MDI_SHIELD_OFF_OUTLINE, Colors::RGB565_YELLOW};
      if (strcmp(state, "disarmed") == 0)
        return {Icons::MDI_SHIELD_OFF_OUTLINE, color_off};
      return {Icons::MDI_SHIELD, color_on};
    }  // case SUB_DOMAIN_ALARM

    case SUB_DOMAIN_CLIMATE: {
      // heat_cool is tested before heat, and fan_only before fan, so that the
      // more specific mode wins — the blueprint relies on substring order here.
      if (strcmp(state, "off") == 0)
        return {Icons::MDI_THERMOSTAT, color_off};
      if (strcmp(state, "heat_cool") == 0)
        return {Icons::MDI_AUTORENEW, Colors::RGB565_YELLOW};
      if (strcmp(state, "heating") == 0 || strcmp(state, "heat") == 0)
        return {Icons::MDI_THERMOMETER_LINES, Colors::RGB565_DEEP_ORANGE};
      if (strcmp(state, "cooling") == 0 || strcmp(state, "cool") == 0)
        return {Icons::MDI_SNOWFLAKE, Colors::RGB565_BLUE};
      if (strcmp(state, "drying") == 0 || strcmp(state, "dry") == 0)
        return {Icons::MDI_WATER_PERCENT, Colors::RGB565_ORANGE};
      if (strcmp(state, "fan_only") == 0 || strcmp(state, "fan") == 0)
        return {Icons::MDI_FAN, Colors::RGB565_CYAN};
      if (strcmp(state, "preheating") == 0)
        return {Icons::MDI_HEAT_WAVE, Colors::RGB565_DEEP_ORANGE};
      if (strcmp(state, "defrosting") == 0)
        return {Icons::MDI_SNOWFLAKE_MELT, Colors::RGB565_BLUE};
      if (strcmp(state, "auto") == 0)
        return {Icons::MDI_REFRESH_AUTO, Colors::RGB565_GREEN};
      if (strcmp(state, "idle") == 0)
        return {Icons::MDI_THERMOMETER, color_off};
      return {Icons::MDI_THERMOSTAT, color_on};
    }  // case SUB_DOMAIN_CLIMATE

    case SUB_DOMAIN_COVER: {
      const CoverIcons *row = &COVER_ICONS[COVER_ICONS_FALLBACK];
      if (device_class != nullptr && device_class[0] != '\0') {
        for (const CoverIcons &candidate : COVER_ICONS) {
          if (candidate.device_class != nullptr && strcmp(device_class, candidate.device_class) == 0) {
            row = &candidate;
            break;
          }
        }
      }
      if (strcmp(state, "opening") == 0)
        return {row->opening, Colors::RGB565_YELLOW};
      if (strcmp(state, "closing") == 0)
        return {row->closing, Colors::RGB565_YELLOW};
      if (strcmp(state, "closed") == 0)
        return {row->closed, color_off};
      return {row->open, color_on};
    }  // case SUB_DOMAIN_COVER

    case SUB_DOMAIN_LOCK: {
      if (strcmp(state, "locked") == 0)
        return {Icons::MDI_LOCK, Colors::RGB565_GREEN};
      if (strcmp(state, "unlocked") == 0 || strcmp(state, "open") == 0)
        return {Icons::MDI_LOCK_OPEN_VARIANT, Colors::RGB565_RED};
      if (strcmp(state, "locking") == 0 || strcmp(state, "unlocking") == 0 || strcmp(state, "opening") == 0)
        return {Icons::MDI_LOCK_CLOCK, Colors::RGB565_YELLOW};
      return {Icons::MDI_LOCK_ALERT, Colors::RGB565_RED};  // jammed, or anything unrecognised
    }  // case SUB_DOMAIN_LOCK

    case SUB_DOMAIN_WATER_HEATER: {
      if (strcmp(state, "off") == 0)
        return {Icons::MDI_WATER_BOILER_OFF, color_off};
      if (strcmp(state, "on") == 0)
        return {Icons::MDI_WATER_BOILER, Colors::RGB565_ORANGE};
      if (strcmp(state, "eco") == 0)
        return {Icons::MDI_LEAF, Colors::RGB565_GREEN};
      if (strcmp(state, "electric") == 0)
        return {Icons::MDI_LIGHTNING_BOLT, Colors::RGB565_YELLOW};
      if (strcmp(state, "gas") == 0)
        return {Icons::MDI_FIRE, Colors::RGB565_DEEP_ORANGE};
      if (strcmp(state, "heat_pump") == 0)
        return {Icons::MDI_HEAT_PUMP, Colors::RGB565_BLUE};
      if (strcmp(state, "performance") == 0)
        return {Icons::MDI_HEAT_WAVE, Colors::RGB565_RED};
      if (strcmp(state, "high_demand") == 0)
        return {Icons::MDI_SPEEDOMETER, Colors::RGB565_RED};
      return {Icons::MDI_WATER_BOILER, color_on};
    }  // case SUB_DOMAIN_WATER_HEATER

    case SUB_DOMAIN_VALUE:  // Appearance supplied by the blueprint, like a generic entity
    case SUB_DOMAIN_GENERIC:
    default:
      return {nullptr, color_on};  // Caller uses the blueprint-supplied appearance
  }  // switch domain
}

//
// Engine API. Implemented in api_subscriptions.cpp.
//

/**
 * @brief Resolve the render function for a target page.
 *
 * @param page Target page name as pushed by the blueprint.
 * @return Render function, or nullptr when the page has no renderer.
 */
SubRenderFn sub_resolve_renderer(const char *page);

/**
 * @brief Load persisted bindings, allocate storage, and resolve renderers.
 *
 * Call once from boot_early_routines, before the API connects.
 *
 * The set is loaded complete or not at all: when a chunk is missing, or the chunks do not match
 * the checksum stored in the header, every binding is discarded and the Blueprint pushes them again.
 *
 * @return Number of bindings loaded.
 */
uint16_t sub_load();

/**
 * @brief Register a Home Assistant state subscription for every loaded binding.
 *
 * Must run before the API connects: subscriptions added after the initial burst
 * are stored by ESPHome and never sent.
 */
void sub_subscribe_all();

/**
 * @brief Accept one binding from the blueprint's push.
 *
 * The first call after a completed or abandoned push implicitly starts a new
 * one, and so does a target that is already staged: each push sends a target
 * once, so a repeat means another push has started. Appearance is applied to
 * the live binding immediately when the target matches; the entity is staged
 * and only takes effect after a restart.
 *
 * Overlapping pushes are told apart by their push_id, which orders them by when
 * they started: a newer push replaces the one being staged, and calls from an
 * older push are ignored. This keeps bindings from different pushes from being
 * committed together.
 *
 * @param push_id Identifier of the push, ordered by start time (compared as a
 *                string). Every call of one push must carry the same value.
 * @param page Target page.
 * @param component Target component.
 * @param entity Home Assistant entity_id.
 * @param device_class HA device_class, or empty.
 * @param attribute HA attribute to subscribe to.
 * @param icon_on Icon for the active state, or empty to resolve on-device.
 * @param icon_off Icon for the inactive state, or empty.
 * @param color_on RGB565 colour for the active state.
 * @param color_off RGB565 colour for the inactive state.
 * @param inverted Show while the entity is inactive.
 * @param icon_name Icon by name, e.g. "mdi:lamp", resolved with the icon names when icon_on is empty; empty for
 *                  none.
 */
void sub_push_binding(const char *push_id, const char *page, const char *component, const char *entity,
                      const char *device_class, const char *attribute, const char *icon_on, const char *icon_off,
                      uint16_t color_on, uint16_t color_off, bool inverted, const char *icon_name);

/// @brief Longest icon rule key, null included ("sensor.volatile_organic_compounds_parts" is 40).
static constexpr uint8_t SUB_ICON_KEY_LEN = 48;

/**
 * @brief Resolve the icon and colour of a binding in its current state.
 *
 * The multi-state domains are resolved by resolve_sub_appearance(). The others
 * use the icon rules (ICON_RULES, icon_rules.h): the device class icon for the
 * state (the exact state first, then "on"/"off" by how the state classifies),
 * then the domain default (for the state first, e.g. the sun at night). Used
 * when the Blueprint pushed no icon (no override, no `icon` attribute).
 *
 * @param binding The binding.
 * @param state Effective state string; hvac_action for climate when usable, and "on" for a calendar
 *              chip within its lead time.
 * @param color_on Colour for active states.
 * @param color_off Colour for inactive states.
 * @return Icon codepoint and RGB565 colour; a null icon when nothing matches.
 */
SubAppearance resolve_binding_appearance(const SubBinding &binding, const char *state, uint16_t color_on,
                                         uint16_t color_off);

/// @brief Bytes reserved for the icon names (all_icon_names is about 121 KB).
static constexpr uint32_t SUB_ICON_NAMES_CAPACITY = 160 * 1024;

/// @brief Longest icon name kept for a binding whose icon waits for the icon names, null included.
static constexpr size_t SUB_ICON_NAME_LEN = 65;

/**
 * @brief Add a block of MDI icon names, sent by the Blueprint in reply to the event `icon_names_request`.
 *
 * The names are the Blueprint's all_icon_names, in codepoint order: the name at
 * position i (0-based) is U+E000 + i, so only the names travel and every
 * codepoint is worked out on the panel. Kept in PSRAM, never persisted.
 *
 * The panel asks for one block at a time (see sub_icon_names_request()). A block is kept only when it
 * continues the list and holds the number of names asked for, or the rest of the list when fewer are left;
 * anything else is ignored and asked for again.
 *
 * @param start Position of the first name of the block.
 * @param total Number of names in the whole list.
 * @param names Comma-separated names, without "mdi:".
 */
void sub_icon_names_add(uint16_t start, uint16_t total, const std::string &names);

/// @brief Whether every icon name has arrived in this session.
bool sub_icon_names_complete();

/// @brief Whether the icon names are still to be asked for: not complete, and not given up.
bool sub_icon_names_wanted();

/// @brief Whether a block was asked for and has not arrived yet.
bool sub_icon_names_awaiting();

/// @brief Icon names received in this session.
uint16_t sub_icon_names_received();

/// @brief Number of icon names in the whole list; 0 until the Blueprint's first reply.
uint16_t sub_icon_names_expected();

/// @brief Whether the icon names were given up in this session, after the last retry.
bool sub_icon_names_failed();

/// @brief Commits of the stored bindings without an end marker (see sub_persist()); 0 when verified.
uint8_t sub_unverified_count();

/// @brief Whether the bindings could not be stored in this session.
bool sub_store_failed();

/// @brief Start asking for the icon names again, with a fresh count of retries, keeping the names received.
void sub_icon_names_fetch_reset();

/**
 * @brief Requests of the block of icon names asked for last.
 * @return The number of requests of that block, the first one included; 0 before the first request.
 */
uint8_t sub_icon_names_attempts_made();

/**
 * @brief Next block of icon names to ask for.
 *
 * Asking again for the same block counts as a retry. After @p retries retries the list is given up for this
 * session: the icons waiting for it are drawn from the domain, device class and state, and logged.
 *
 * @param block Names per block.
 * @param retries Retries of one block before giving up.
 * @param start Receives the position of the first name to ask for.
 * @param count Receives the number of names to ask for.
 * @return false when there is nothing to ask for (complete, or given up).
 */
bool sub_icon_names_request(uint16_t block, uint8_t retries, uint16_t &start, uint16_t &count);

/**
 * @brief Codepoint of an MDI icon name.
 *
 * Resolved with the icon names the Blueprint sent in this session, plus the
 * names the Blueprint maps outside the font order (blank, void, unknown,
 * unavailable).
 *
 * @param name Icon name, with or without "mdi:", e.g. "mdi:lightbulb".
 * @param glyph Receives the codepoint (null-terminated, 3 bytes).
 * @param size Size of glyph; at least 4.
 * @return false when the name is unknown, or the names have not all arrived yet.
 */
bool sub_icon_lookup(const char *name, char *glyph, size_t size);

/**
 * @brief Icon of an icon rule key (icon_rules.h), e.g. "cover.garage-open".
 *
 * @param key Rule key.
 * @return The codepoint, or nullptr when there is no rule for the key.
 */
const char *sub_icon_rule(const char *key);

/**
 * @brief Icon of an entity, resolved on the panel in the same order as the Blueprint's Variable Entity.
 *
 * For the entities the panel has no binding for, e.g. on the entity details pages:
 *   1. @p icon_override, the icon set on the button that opened the page;
 *   2. for alarms, climates, locks and water heaters, the icon for the state;
 *   3. @p icon_attribute, the entity's own icon;
 *   4. for covers, the icon for the device class and state;
 *   5. the icon rules (icon_rules.h): device class icon for the state, then the domain default;
 *   6. mdi:alert-circle.
 *
 * Icon names are resolved with sub_icon_lookup(), so they need the icon names of this session.
 *
 * @param entity_id Entity id.
 * @param device_class Device class; empty when unset.
 * @param state State string.
 * @param icon_override Icon name ("mdi:<name>"); empty for none.
 * @param icon_attribute The entity's `icon` attribute ("mdi:<name>"); empty for none.
 * @return The icon codepoint.
 */
std::string resolve_entity_icon(const char *entity_id, const char *device_class, const char *state,
                                const char *icon_override, const char *icon_attribute);

/**
 * @brief Replace the icon of a live binding, for both states.
 *
 * Used when a bound entity's own `icon` attribute changes. Appearance is not
 * persisted, so this never schedules a restart.
 *
 * @param page Target page.
 * @param component Target component.
 * @param icon Icon codepoint.
 */
void sub_set_icon(const char *page, const char *component, const char *icon);

/**
 * @brief Close the blueprint's push.
 *
 * The end marker of an older push than the one being staged is ignored. One
 * of a newer push abandons the staged push before being processed.
 *
 * @param push_id Identifier of the push, as sent with its bindings.
 * @param count Number of bindings the blueprint sent. A mismatch discards the
 *              push and leaves the persisted set untouched.
 * @return true when the staged set differs from the persisted one, was saved
 *         successfully, and a restart is therefore required. false when nothing
 *         changed, the push was rejected, or the save failed -- restarting on an
 *         unpersisted set would reload the old bindings and loop forever.
 */
bool sub_push_end(const char *push_id, uint16_t count);

/**
 * @brief Whether a push is being staged.
 *
 * Lets the end marker handler keep the watchdog running when the marker it
 * received was ignored (e.g. one from an older push) while a newer push is
 * still being staged.
 *
 * @return true while a push is in progress.
 */
bool sub_push_active();

/**
 * @brief Commit a push that never received its end marker.
 *
 * Called from the watchdog timeout. Refuses to commit after
 * SUB_MAX_UNVERIFIED_COMMITS consecutive unverified commits, so a systematically
 * failing push cannot produce a boot loop.
 *
 * @return true when the set was saved and a restart is required. See
 *         sub_push_end() for why a failed save must not restart.
 */
bool sub_push_timeout();

/**
 * @brief Persist the staged set.
 *
 * Written in three phases -- empty header, chunks, real header -- each one
 * flushed to NVS before the next starts, so that a failure part-way through
 * leaves the stored set empty rather than a mixture of old and new chunks.
 * The real header carries a checksum of the bindings, which sub_load() verifies.
 * The unverified-commit counter only advances once the header has reached NVS.
 *
 * Interrupted-write contract (#374), for each point where a write can fail or the power can be lost:
 * - Before the empty header reaches NVS: nothing changed, the previous set stays.
 * - Between the empty header and the real header: the stored set is empty, whatever chunks were written.
 * - After the real header reached NVS: the new set is complete.
 * Chunks changed by any other means fail the checksum and the whole set is discarded at boot.
 *
 * @param verified Whether the push was confirmed by a matching end marker.
 * @return true when every chunk and the header reached NVS.
 */
bool sub_persist(bool verified);

/**
 * @brief Allocate zeroed memory in PSRAM, or in internal RAM when PSRAM is not available.
 *
 * Used for allocations made once and never resized.
 *
 * @param bytes Size to allocate.
 * @return Zeroed allocation, or nullptr on failure.
 */
void *sub_alloc(size_t bytes);

/// @brief Re-render every binding from its last known state.
void sub_render_all();

/**
 * @brief Re-render the bindings of one page from their last known state, e.g. when the page opens.
 *
 * @param page Target page of the bindings, e.g. "climate".
 */
void sub_render_page(const char *page);

/**
 * @brief Set how long before a calendar event its chips are shown.
 *
 * Applies to calendar bindings on the chips page only: from the lead time before
 * the next event starts, they classify as active, as during the event itself.
 * Re-checks the calendar bindings when the value changes.
 *
 * @param minutes Lead time in minutes; 0 shows a chip only during the event.
 */
void sub_set_calendar_lead(uint32_t minutes);

/**
 * @brief Re-check the calendar bindings against the clock.
 *
 * A chip's lead time starts without any state change, so this runs every minute.
 * Only bindings whose classification changed are rendered again.
 */
void sub_calendar_recheck();

/**
 * @brief Panel entities that drive their bindings locally, without Home Assistant.
 *
 * A binding whose entity is one of these is fed by the panel itself: Home Assistant updates
 * for it are ignored, it keeps rendering when Home Assistant is not available, and its
 * appearance is persisted, so it renders after a restart before the Blueprint connects.
 * The Blueprint recognizes the panel's own entities and tells their entity_id to the panel.
 * Values are appended only.
 */
enum SubLocalSource : uint8_t {
  SUB_LOCAL_MOTION = 0,  ///< Motion binary sensor of the ESPectre add-on
  SUB_LOCAL_COUNT,       ///< Number of local sources
};

/// @brief Most bindings of local sources whose appearance is persisted.
static constexpr uint8_t SUB_LOCAL_LOOKS = 4;

/**
 * @brief Set the Home Assistant entity_id of a local source.
 *
 * Bindings to that entity are then driven locally, from the last state given to
 * sub_local_update(), and their persisted appearance is restored. Safe to call
 * before or after sub_load().
 *
 * @param source The local source.
 * @param entity Its entity_id in Home Assistant; empty for none.
 */
void sub_local_set_entity(SubLocalSource source, const char *entity);

/**
 * @brief Feed the state of a local source to its bindings.
 *
 * @param source The local source.
 * @param active Whether the source is active (e.g. motion detected).
 */
void sub_local_update(SubLocalSource source, bool active);

/**
 * @brief Whether a binding is driven by a local source.
 *
 * @param binding The binding.
 * @return True when its entity is the entity of a local source.
 */
bool sub_binding_is_local(const SubBinding &binding);

/// @brief Bindings named in the statistics log line, by updates received.
static constexpr uint8_t SUB_STATS_TOP = 5;

/**
 * @brief Log the subscription updates received since the previous call, then reset the counters.
 *
 * Called periodically, to show how much traffic the subscriptions cost: how
 * many updates Home Assistant sent, how many changed a value, and which
 * bindings received the most. Logs nothing when no update arrived.
 *
 * @param window_s Length of the window, in seconds, for the log line.
 */
void sub_log_stats(uint32_t window_s);

/// @brief Log the loaded bindings during dump_config.
void sub_dump_config();

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_SUBSCRIBE
