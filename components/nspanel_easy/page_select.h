// page_select.h

#pragma once

#ifdef NSPANEL_EASY_PAGE_SELECT

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "entity_snapshot.h"

namespace esphome::nspanel_easy {

/// @brief One outstanding choice per entity, shared by the picker and subscription-driven buttons.
struct SelectFeedback {
  struct Request {
    std::string option;  ///< Raw option sent to Home Assistant.
    uint32_t started;    ///< Time of the latest tap in milliseconds.
  };
  std::map<std::string, Request, std::less<>> pending;  ///< Only entities tapped in the last four seconds.
  std::string reported;  ///< Latest snapshot value for the open picker, including intermediate updates.

  /**
   * @brief Acknowledge a matching report without disturbing requests for other entities.
   * @param id Entity in the snapshot or button subscription.
   * @param value Raw option, empty when unavailable.
   */
  void confirm(const char *id, const std::string &value);

  /**
   * @brief Drop expired requests, including those whose picker has closed.
   * @param now Current time in milliseconds.
   * @param open_entity Entity currently displayed in the picker.
   * @return True if the open picker needs to restore its reported option.
   */
  bool expire(uint32_t now, const std::string &open_entity);
};

/// @brief Pending select requests and the current picker's fallback value.
extern SelectFeedback select_feedback;

/**
 * @brief Option currently selected, from the entity state.
 * @param state Entity state.
 * @return The state without surrounding whitespace, or "" when it is empty, "unknown" or "unavailable".
 */
std::string select_current_option(const std::string &state);

/**
 * @brief Title of the picker.
 * @param entity Main entity of the snapshot.
 * @param overlap_entity Entity the configured title belongs to (details overlap).
 * @param overlap_title Title configured for the entity details page (details overlap).
 * @return The configured title when it belongs to this entity, else the entity name, else the entity id.
 */
std::string select_picker_title(const SnapshotEntity &entity, const std::string &overlap_entity,
                                const std::string &overlap_title);

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_SELECT
