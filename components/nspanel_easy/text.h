// text.h

#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>

namespace esphome::nspanel_easy {

/**
 * Adjusts the decimal separator in a numeric string to the specified character.
 * Only the first occurrence is replaced if it's a valid number followed by text.
 * Returns the original string if it doesn't start with a valid number.
 *
 * @param input The string containing a numeric value followed by text.
 * @param decimalSeparator The character to use as the decimal separator.
 * @return A string with the adjusted decimal separator if valid; otherwise, the original string.
 */
std::string adjustDecimalSeparator(const std::string &input, char decimalSeparator);

/**
 * @brief Wraps text by the width it takes on the screen, for a text field drawn in a Sarasa font of the TFTs.
 *
 * Each character counts by its advance in font-00 (font_widths.h), scaled to @p font_height (the other Sarasa
 * fonts are the same design), so a line holds as much as the field shows, whatever the characters. Lines break between
 * words; a word wider than a line is broken where it reaches the edge, never inside a UTF-8 character nor before a
 * combining mark. Spaces around a break are dropped, and a "\\r" already in the text is kept as a line break.
 *
 * When the text needs more than @p max_lines lines, or more than @p max_bytes bytes, it is cut and its last
 * line ends with "...", within @p max_width.
 *
 * The lines are best shown in a field aligned to the left (`xcen` 0): Nextion centres a block of lines by its
 * widest line and starts every line at the block's left.
 *
 * @param text      Text to wrap.
 * @param max_width Width of the field, in pixels. Meant for fields of a few characters at least: a line always
 *                  holds one character, and a cut text its "...", even when they are wider than the field.
 * @param max_lines Most lines the field shows; 0 for no limit.
 * @param max_bytes Most bytes the field holds (`txt_maxl`), counting each line break as the 2 bytes the display
 *                  stores (CR LF); 0 for no limit.
 * @param font_height Height of the field's font, in pixels (16 for font-00, 22 for font-02, ...).
 * @return The wrapped text, with "\\r" line breaks.
 */
std::string wrap_text_to_width(const std::string &text, uint16_t max_width, uint8_t max_lines, size_t max_bytes,
                               uint8_t font_height = 16);

/**
 * @brief Gets the width @p text takes on the screen in a Sarasa font of the TFTs, as wrap_text_to_width() counts it.
 *
 * @param text        Text to measure, on a single line.
 * @param font_height Height of the font, in pixels.
 * @return Width in pixels.
 */
uint32_t text_width(const std::string &text, uint8_t font_height = 16);

/**
 * Checks if a given string is present within a list of strings.
 *
 * @param strToSearch The string to search for within the list.
 * @param list An initializer list of strings to search within.
 * @return `true` if the target string is found within the list, `false` otherwise.
 */
bool isStringInList(const std::string &strToSearch, std::initializer_list<std::string> list);

uint32_t decode_nextion_icon_utf8(const char *bytes, size_t length);

/**
 * @brief Compile-time string comparison for C++17/20.
 *
 * Compares two null-terminated C-strings at compile time.
 * This function is constexpr-compatible and can be used in
 * compile-time contexts where std::strcmp is not available
 * (std::strcmp becomes constexpr only in C++23).
 *
 * @param a First null-terminated string to compare.
 * @param b Second null-terminated string to compare.
 * @return true if strings are identical, false otherwise.
 *
 * @note Both pointers must be valid and point to null-terminated strings.
 * @note Comparison stops at the first difference or null terminator.
 *
 * Example usage:
 * @code
 * constexpr bool is_home = strings_equal(page_names[1], "home");
 * static_assert(strings_equal("test", "test"));  // Compile-time check
 * @endcode
 */
constexpr bool strings_equal(const char *a, const char *b) {
  // Compare characters while both strings have non-null characters
  while (*a && *b) {
    if (*a != *b)
      return false;  // Different characters found
    ++a;
    ++b;
  }
  // Strings are equal only if both reached null terminator
  return *a == *b;
}

/**
 * @brief Replaces all occurrences of a token in a string with a given value.
 *
 * Iterates through the string replacing every occurrence of `token` with
 * `value`. Safe for cases where `value` contains `token` as a substring,
 * since the search position advances past each replacement.
 *
 * @param str    The string to modify in place.
 * @param token  The substring to search for.
 * @param value  The replacement string.
 */
void replace_all(std::string &str, const char *token, const char *value);

/**
 * @brief Calculates the adjusted display length of a string for font selection purposes.
 *
 * Iterates over each UTF-8 character in the string and weights it by its
 * rendered width, relative to a Latin digit:
 * - Characters found in @p half_width_chars count as 0.5. This is checked
 *   first, so it overrides any other rule.
 * - Wide characters (CJK, Hangul, Kana and full-width forms) count as 1.5.
 * - Any other character counts as 1.0.
 *
 * Invalid UTF-8 bytes count as 1.0 each. The result is rounded up to the
 * nearest integer, allowing direct comparison against font switching
 * thresholds without floating-point arithmetic at the call site.
 *
 * @param text             The string to measure.
 * @param half_width_chars Set of UTF-8 characters to count as half-width (0.5).
 * @return Adjusted length rounded up to the nearest integer, saturated at 255.
 */
uint8_t adjusted_text_length(const std::string &text, const std::string &half_width_chars);

}  // namespace esphome::nspanel_easy
