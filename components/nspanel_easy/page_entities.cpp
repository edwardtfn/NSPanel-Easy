// page_entities.cpp

#ifdef NSPANEL_EASY_PAGE_ENTITIES

#include "page_entities.h"

#include <string>

#include "esphome/components/nextion/nextion.h"
#include "nextion_components.h"  // For nextion_display
#include "text.h"                // For adjusted_text_length

#ifndef NSPANEL_EASY_ENTITIES_VALUE_FONT_LARGE_MAX_LEN
#define NSPANEL_EASY_ENTITIES_VALUE_FONT_LARGE_MAX_LEN 8
#endif  // NSPANEL_EASY_ENTITIES_VALUE_FONT_LARGE_MAX_LEN
#ifndef NSPANEL_EASY_ENTITIES_VALUE_FONT_MEDIUM_MAX_LEN
#define NSPANEL_EASY_ENTITIES_VALUE_FONT_MEDIUM_MAX_LEN 12
#endif  // NSPANEL_EASY_ENTITIES_VALUE_FONT_MEDIUM_MAX_LEN

namespace esphome::nspanel_easy {

uint8_t page_entities_value_horizontal_alignment = 1;  // Horizontal alignment: 0-Left; 1-Center; 2-Right

static_assert(NSPANEL_EASY_ENTITIES_VALUE_FONT_LARGE_MAX_LEN >= 0 &&
                  NSPANEL_EASY_ENTITIES_VALUE_FONT_LARGE_MAX_LEN <= 255,
              "page_entities_value_font_large_max_len must be between 0 and 255");
static_assert(NSPANEL_EASY_ENTITIES_VALUE_FONT_MEDIUM_MAX_LEN >= NSPANEL_EASY_ENTITIES_VALUE_FONT_LARGE_MAX_LEN &&
                  NSPANEL_EASY_ENTITIES_VALUE_FONT_MEDIUM_MAX_LEN <= 255,
              "page_entities_value_font_medium_max_len must be between page_entities_value_font_large_max_len and 255");

/// @brief Characters narrower than a digit, counted as half a character for the length of a value.
static constexpr const char *ENTITIES_VALUE_HALF_WIDTH_CHARS = "iljtIf '-,;:!.°\"|()[]{}*^~\\/_";

static constexpr uint8_t VALUE_FONT_ID_SMALL = 0;   ///< Smallest font, for long values
static constexpr uint8_t VALUE_FONT_ID_MEDIUM = 1;  ///< Medium font
static constexpr uint8_t VALUE_FONT_ID_LARGE = 3;   ///< Default font of the value components in the TFT

void entities_value_font_set(const char *component, const char *text) {
  if (nextion_display == nullptr) {
    return;
  }  // if (no display yet)
  const uint8_t adjusted_length = adjusted_text_length(text, ENTITIES_VALUE_HALF_WIDTH_CHARS);
  // The large font is set explicitly, so a short value restores it after a long one on the same component
  if (adjusted_length > NSPANEL_EASY_ENTITIES_VALUE_FONT_MEDIUM_MAX_LEN) {
    nextion_display->set_component_font(component, VALUE_FONT_ID_SMALL);
  } else if (adjusted_length > NSPANEL_EASY_ENTITIES_VALUE_FONT_LARGE_MAX_LEN) {
    nextion_display->set_component_font(component, VALUE_FONT_ID_MEDIUM);
  } else {  // adjusted_length <= NSPANEL_EASY_ENTITIES_VALUE_FONT_LARGE_MAX_LEN
    nextion_display->set_component_font(component, VALUE_FONT_ID_LARGE);
  }  // adjusted_length
}

void entities_value_text_set(const char *component, const char *text) {
  if (nextion_display == nullptr) {
    return;
  }  // if (no display yet)
  nextion_display->set_component_text(component, text);
  entities_value_font_set(component, text);
}

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_ENTITIES
