// translations.cpp

#include "translations.h"

#include <cstring>  // For strcmp

namespace esphome::nspanel_easy {

const char *dynamic_translation(const char *entity_id, const char *state) {
#ifdef USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS
  if (entity_id == nullptr || state == nullptr) {
    return nullptr;
  }  // if (invalid arguments)
  // The table is small and sorted by entity ID and state: stop once past the entity
  for (size_t i = 0; i < DYNAMIC_TRANSLATIONS_COUNT; ++i) {
    const DynamicTranslation &entry = DYNAMIC_TRANSLATIONS[i];
    const int cmp = strcmp(entry.entity_id, entity_id);
    if (cmp > 0) {
      break;
    }  // if (past the entity)
    if (cmp == 0 && strcmp(entry.state, state) == 0) {
      return entry.text;
    }  // if (entity and state match)
  }  // for each translation
#else   // USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS
  (void) entity_id;
  (void) state;
#endif  // USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS
  return nullptr;
}

std::string translate_state(const std::string &entity_id, const std::string &state, const std::string &fallback) {
  const char *text = dynamic_translation(entity_id, state);
  if (text != nullptr) {
    return text;
  }  // if (translated)
  return fallback;
}

size_t dynamic_translations_count() {
#ifdef USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS
  return DYNAMIC_TRANSLATIONS_COUNT;
#else   // USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS
  return 0;
#endif  // USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS
}

}  // namespace esphome::nspanel_easy
