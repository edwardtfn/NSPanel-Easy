// page_popup_select.h

#pragma once

#ifdef NSPANEL_EASY_PAGE_POPUP_SELECT

#include <cstdint>
#include <string>
#include <vector>

namespace esphome::nspanel_easy {

/// Number of option slots on the picker page (opt0..opt7).
constexpr uint8_t POPUP_SELECT_SLOTS = 8;
/// Maximum number of options the picker accepts; bounded by the width of popup_select_cache_mask.
constexpr uint8_t POPUP_SELECT_MAX_OPTIONS = 32;
/// Selection mode for a single option, as stored in popup_select_cache_mode.
constexpr uint8_t POPUP_SELECT_MODE_SINGLE = 0;
/// Nextion component ID of opt0; opt1..opt7 follow sequentially.
constexpr uint8_t POPUP_SELECT_ID_OPT0 = 6;
/// Nextion component ID of the previous-page touch area (hotspot hs_prev, also reported on swipe down).
constexpr uint8_t POPUP_SELECT_ID_BTN_PREV = 27;
/// Nextion component ID of the next-page touch area (hotspot hs_next, also reported on swipe up).
constexpr uint8_t POPUP_SELECT_ID_BTN_NEXT = 28;

extern std::string popup_select_cache_entity;
extern std::string popup_select_cache_context;
extern uint8_t popup_select_cache_mode;
extern uint32_t popup_select_cache_mask;
extern std::vector<std::string> popup_select_cache_options;
extern std::vector<std::string> popup_select_cache_labels;  ///< Optional display labels in visible option order.
extern uint8_t popup_select_page;                           ///< Zero-based page currently shown by the picker.

/**
 * @brief Number of pages needed to show all cached options.
 * @return Page count; at least 1, even when the cache is empty.
 */
uint8_t popup_select_page_count();

/**
 * @brief Page that holds the currently selected option.
 * @return Zero-based page of the lowest selected bit, or 0 when nothing is selected.
 */
uint8_t popup_select_selected_page();

/**
 * @brief Options for the picker, which pages through up to POPUP_SELECT_MAX_OPTIONS of them.
 *
 * With more options than that, the first ones are shown, and the current option replaces the last
 * of them when it would otherwise be left out.
 *
 * @param options All options of the entity.
 * @param current Option currently selected ("" for none).
 * @return Options to show, in order.
 */
std::vector<std::string> popup_select_visible_options(const std::vector<std::string> &options,
                                                      const std::string &current);

/**
 * @brief Align optional display labels with the visible raw options after truncation or reordering.
 * @param options Full option list from the entity.
 * @param labels Parallel labels, with empty strings for untranslated options.
 * @param shown Raw options displayed by the picker.
 * @return Labels in picker order, or an empty vector when the lists do not match.
 */
std::vector<std::string> popup_select_visible_labels(const std::vector<std::string> &options,
                                                     const std::vector<std::string> &labels,
                                                     const std::vector<std::string> &shown);

}  // namespace esphome::nspanel_easy

#endif  // NSPANEL_EASY_PAGE_POPUP_SELECT
