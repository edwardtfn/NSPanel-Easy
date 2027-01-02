// page_select.h

#pragma once

#ifdef NSPANEL_EASY_PAGE_SELECT

#include <cstdint>
#include <string>
#include <vector>

#include "entity_snapshot.h"

namespace esphome::nspanel_easy {

#ifdef NSPANEL_EASY_EDIT_FEEDBACK
/// @brief One outstanding choice per entity, shared by the picker and subscription-driven buttons.
struct SelectFeedback {
  std::string reported;  ///< Latest snapshot for the open picker, including intermediate reports.

  /**
   * @brief Replace this entity's pending tap and schedule the earliest deadline.
   * @param id Entity being controlled.
   * @param option Raw option sent to Home Assistant.
   * @param timeout_ms Hold duration shared by all requests on this panel.
   * @param restore Reconcile an expired entity if its picker is still open.
   */
  void request(const std::string &id, const std::string &option, uint32_t timeout_ms,
               void (*restore)(const std::string &));

  /**
   * @brief Look up an outstanding request without allocating a string for the lookup.
   * @param id Entity shown in the picker or on a button.
   * @return Requested option, or nullptr if idle.
   */
  const std::string *option_for(const char *id) const;

  /**
   * @brief Acknowledge a matching report without disturbing requests for other entities.
   * @param id Entity in the snapshot or button subscription.
   * @param value Raw option, empty when unavailable.
   */
  void confirm(const char *id, const char *value);

 protected:
  struct Request {
    std::string entity;  ///< Entity with an outstanding selection.
    std::string option;  ///< Requested raw option.
    uint32_t deadline;   ///< Expiration time on the wrapping millisecond clock.
  };
  std::vector<Request> pending_;                   ///< Oldest deadline first. Retaps move to the back.
  void (*restore_)(const std::string &){nullptr};  ///< Repaint only the active picker.
  void schedule_();
};

/// @brief Pending select requests and the current picker's fallback value.
extern SelectFeedback select_feedback;
#endif  // NSPANEL_EASY_EDIT_FEEDBACK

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
