// page_entities.h

#pragma once

#ifdef NSPANEL_EASY_PAGE_ENTITIES

#include <cstdint>

namespace esphome::nspanel_easy {

extern uint8_t page_entities_value_horizontal_alignment;

/**
 * @brief Pick the font of a value on the entities page shown, from the length of its text.
 *
 * Long values get a smaller font, so they fit their column. The limits are the substitutions
 * `page_entities_value_font_large_max_len` and `page_entities_value_font_medium_max_len`.
 *
 * @param component Value component, e.g. "value01".
 * @param text Text of the value.
 */
void entities_value_font_set(const char *component, const char *text);

/**
 * @brief Write a value on the entities page shown, with the font for the length of its text.
 *
 * @param component Value component, e.g. "value01".
 * @param text Text of the value.
 */
void entities_value_text_set(const char *component, const char *text);

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_ENTITIES
