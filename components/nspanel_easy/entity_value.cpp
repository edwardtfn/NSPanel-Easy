// entity_value.cpp

#ifdef NSPANEL_EASY_SUBSCRIBE

#include "entity_value.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <strings.h>

#include "esphome/core/helpers.h"  // For parse_number
#include "nextion_components.h"    // For decimal_separator_str and units_separator_str
#include "text.h"                  // For adjustDecimalSeparator

namespace esphome::nspanel_easy {

/// @brief Texts for the states the panel translates by itself; the raw state until they are set.
static std::string value_text_unavailable = "unavailable";
static std::string value_text_unknown = "unknown";
static std::string value_text_on = "on";
static std::string value_text_off = "off";

void entity_value_texts_set(const char *unavailable, const char *unknown, const char *on, const char *off) {
  value_text_unavailable = unavailable;
  value_text_unknown = unknown;
  value_text_on = on;
  value_text_off = off;
}

bool entity_value_unusable(const char *value) {
  return value[0] == '\0' || strcasecmp(value, "none") == 0 || strcasecmp(value, "unknown") == 0 ||
         strcasecmp(value, "unavailable") == 0;
}

bool entity_value_format(const char *state, const char *unit, uint8_t decimals, char *out, size_t size) {
  if (size == 0) {
    return true;
  }  // if (no room at all)
  std::string text;
  bool non_zero = true;
  const optional<float> number = parse_number<float>(state);
  if (state[0] == '\0') {
    text.clear();  // Nothing received yet, e.g. after a restart before Home Assistant connects
  } else if (strcasecmp(state, "unavailable") == 0) {
    text = value_text_unavailable;
  } else if (strcasecmp(state, "unknown") == 0 || strcasecmp(state, "none") == 0) {
    text = value_text_unknown;
  } else if (number.has_value()) {
    char buffer[24];
    if (decimals <= VALUE_DECIMALS_MAX) {
      snprintf(buffer, sizeof(buffer), "%.*f", static_cast<int>(decimals), static_cast<double>(*number));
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
    if (unit[0] != '\0') {
      text += (units_separator_str != nullptr) ? units_separator_str->c_str() : "";
      text += unit;
    }  // if (unit)
  } else if (strcasecmp(state, "on") == 0) {
    text = value_text_on;
  } else if (strcasecmp(state, "off") == 0) {
    text = value_text_off;
  } else {
    text = state;  // Any other text, as Home Assistant reports it
  }  // if (kind of state)

  // Cut at a character boundary, never inside a UTF-8 sequence
  size_t length = text.size();
  if (length > size - 1) {
    length = size - 1;
    while (length > 0 && (static_cast<unsigned char>(text[length]) & 0xC0) == 0x80) {
      --length;
    }  // while (inside a UTF-8 sequence)
  }  // if (too long)
  memcpy(out, text.data(), length);
  out[length] = '\0';
  return non_zero;
}

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_SUBSCRIBE
