// page_select.cpp

#ifdef NSPANEL_EASY_PAGE_SELECT

#include "page_select.h"

#include "page_popup_select.h"

#ifdef NSPANEL_EASY_EDIT_FEEDBACK
#include <algorithm>

#include "esphome/core/application.h"  // For App.scheduler
#include "esphome/core/hal.h"          // For millis
#endif                                 // NSPANEL_EASY_EDIT_FEEDBACK

namespace esphome::nspanel_easy {

#ifdef NSPANEL_EASY_EDIT_FEEDBACK
SelectFeedback select_feedback;

const std::string *SelectFeedback::option_for(const char *id) const {
  for (const auto &request : this->pending_) {
    if (request.entity == id)
      return &request.option;
  }
  return nullptr;
}

void SelectFeedback::request(const std::string &id, const std::string &option, uint32_t timeout_ms,
                             void (*restore)(const std::string &)) {
  this->restore_ = restore;
  auto &queue = this->pending_;
  const auto it = std::find_if(queue.begin(), queue.end(), [&](const Request &r) { return r.entity == id; });
  const bool rearm = it == queue.begin();
  if (it != queue.end())
    queue.erase(it);
  queue.push_back({id, option, millis() + timeout_ms});
  if (rearm)
    this->schedule_();
}

void SelectFeedback::confirm(const char *id, const char *value) {
  if (value[0] == '\0')
    return;
  auto &queue = this->pending_;
  for (auto it = queue.begin(); it != queue.end(); ++it) {
    if (it->entity == id && it->option == value) {
      const bool first = it == queue.begin();
      queue.erase(it);
      if (first)
        this->schedule_();
      return;
    }  // if (confirmed)
  }
}

void SelectFeedback::schedule_() {
  if (this->pending_.empty()) {
    App.scheduler.cancel_timeout(this);
    return;
  }  // if (no outstanding taps)
  // Signed differences keep the ordering valid across millis() rollover.
  const int32_t remaining = static_cast<int32_t>(this->pending_.front().deadline - millis());
  App.scheduler.set_timeout(this, remaining > 0 ? remaining : 0, [this]() {
    const uint32_t now = millis();
    auto &queue = this->pending_;
    while (!queue.empty() && static_cast<int32_t>(now - queue.front().deadline) >= 0) {
      std::string entity = std::move(queue.front().entity);
      queue.erase(queue.begin());
      this->restore_(entity);
    }
    if (!queue.empty())
      this->schedule_();
  });
}
#endif  // NSPANEL_EASY_EDIT_FEEDBACK

std::string select_current_option(const std::string &state) {
  if (state.empty() || state == "unknown" || state == "unavailable") {
    return "";
  }  // if (no option selected)
  const char *whitespace = " \t\n\r\f\v";
  const size_t first = state.find_first_not_of(whitespace);
  if (first == std::string::npos) {
    return "";
  }  // if (only whitespace)
  const size_t last = state.find_last_not_of(whitespace);
  return state.substr(first, last - first + 1);
}

std::string select_picker_title(const SnapshotEntity &entity, const std::string &overlap_entity,
                                const std::string &overlap_title) {
  if (!entity.exists) {
    return entity.entity_id;
  }  // if (entity missing)
  if (!overlap_title.empty() && overlap_entity == entity.entity_id) {
    return overlap_title;
  }  // if (configured title for this entity)
  return entity.name.empty() ? entity.entity_id : entity.name;
}

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_SELECT
