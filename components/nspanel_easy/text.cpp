// text.cpp

#include "text.h"
#include "font_widths.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <vector>

namespace esphome::nspanel_easy {

std::string adjustDecimalSeparator(const std::string &input, char decimalSeparator) {
  if (decimalSeparator == '.') {
    return input;
  }

  // Find the end of the numeric part
  size_t numericEnd = 0;
  for (; numericEnd < input.size(); ++numericEnd) {
    const char c = input[numericEnd];
    if (!((c >= '0' && c <= '9') || c == '.' || c == '-' || c == ',')) {
      break;
    }
  }

  // If no numeric part found, return original
  if (numericEnd == 0) {
    return input;
  }

  std::string numericPart = input.substr(0, numericEnd);

  // Validate that numericPart is actually a valid number
  char *end;
  strtod(numericPart.c_str(), &end);  // Result unused, only checking validity

  if (end != numericPart.c_str() && *end == '\0') {
    // Find and replace decimal point
    size_t decimalPointPos = numericPart.find('.');
    if (decimalPointPos != std::string::npos) {
      numericPart[decimalPointPos] = decimalSeparator;
    }

    // Append suffix if any
    if (numericEnd < input.size()) {
      numericPart += input.substr(numericEnd);
    }
    return numericPart;
  }

  return input;
}

std::string wrapText(const std::string &text_to_display, uint8_t line_length_limit, uint8_t bytes_per_char) {
  // Safety check for overly long text
  if (text_to_display.length() > 1000) {
    return "ERROR: Text too long";
  }
  // Invalid parameters check
  if (line_length_limit == 0 || bytes_per_char == 0) {
    return "ERROR: Invalid line length";
  }
  // Early exit for already formatted text
  if (text_to_display.find("\\r") != std::string::npos) {
    return text_to_display;
  }

  const uint16_t max_line_length = line_length_limit * bytes_per_char;
  const uint16_t text_len = static_cast<uint16_t>(text_to_display.length());

  // If text is short enough, no wrapping needed
  if (text_len <= max_line_length) {
    return text_to_display;
  }

  // Pre-allocate string to avoid reallocations - optimize for flash memory
  std::string wrapped_text;
  wrapped_text.reserve(text_len + 20);  // Reserve space for line breaks

  uint16_t start = 0;

  while (start < text_len) {
    // Skip leading spaces
    while (start < text_len && text_to_display[start] == ' ') {
      ++start;
    }

    if (start >= text_len) {
      break;  // End of text reached
    }  // if

    // Find end position
    uint16_t end = start + max_line_length;
    if (end >= text_len) {
      end = text_len;
    } else {
      // Find word boundary by looking backwards for space
      uint16_t word_end = end;
      while (word_end > start && text_to_display[word_end] != ' ') {
        --word_end;
      }

      // If we found a space within reasonable distance, use it
      if (word_end > start) {
        end = word_end;
      } else {
        // Otherwise force break at max_line_length (handles long words), never inside a UTF-8 character
        while (end > start + 1 && (static_cast<uint8_t>(text_to_display[end]) & 0xC0) == 0x80) {
          --end;
        }
      }  // if (word_end > start)
    }  // else

    // Add text segment
    wrapped_text.append(text_to_display, start, end - start);

    // Add line break if not at end of text
    if (end < text_len) {
      wrapped_text += "\\r";

      // Skip spaces at the break point to avoid leading spaces on next line
      while (end < text_len && text_to_display[end] == ' ') {
        ++end;
      }
    }  // if

    start = end;
  }  // while

  return wrapped_text;
}

bool isStringInList(const std::string &strToSearch, std::initializer_list<std::string> list) {
  return std::any_of(list.begin(), list.end(), [&strToSearch](const std::string &str) { return strToSearch == str; });
}

uint32_t decode_nextion_icon_utf8(const char *bytes, size_t length) {
  // Nextion icons are encoded as 1-3 byte UTF-8 sequences only
  if (!bytes || length == 0 || length > 3) {
    return 0;  // Invalid: null, empty, or too long for Nextion icon
  }

  unsigned char byte = static_cast<unsigned char>(bytes[0]);
  uint32_t code_point = 0;

  // 1-byte sequence (0x00-0x7F)
  if ((byte & 0x80) == 0x00) {
    code_point = byte;
  }
  // 2-byte sequence (0xC0-0xDF)
  else if ((byte & 0xE0) == 0xC0) {
    if (length < 2 || (bytes[1] & 0xC0) != 0x80) {
      return 0;  // Invalid: insufficient length or bad continuation byte
    }
    code_point = ((byte & 0x1F) << 6) | (bytes[1] & 0x3F);
    // Reject overlong encodings
    if (code_point < 0x80) {
      return 0;
    }
  }
  // 3-byte sequence (0xE0-0xEF)
  else if ((byte & 0xF0) == 0xE0) {
    if (length < 3 || (bytes[1] & 0xC0) != 0x80 || (bytes[2] & 0xC0) != 0x80) {
      return 0;  // Invalid: insufficient length or bad continuation bytes
    }
    code_point = ((byte & 0x0F) << 12) | ((bytes[1] & 0x3F) << 6) | (bytes[2] & 0x3F);
    // Reject overlong encodings and surrogate code points
    if (code_point < 0x800 || (code_point >= 0xD800 && code_point <= 0xDFFF)) {
      return 0;
    }
  }
  // Invalid: 4-byte sequences or invalid leading byte
  else {
    return 0;
  }

  return code_point;
}

void replace_all(std::string &str, const char *token, const char *value) {
  const size_t token_len = strlen(token);
  if (token_len == 0)
    return;  // Nothing to replace
  const size_t value_len = strlen(value);
  size_t pos = 0;
  while ((pos = str.find(token, pos)) != std::string::npos) {
    str.replace(pos, token_len, value);
    pos += value_len;  // Advance past the replacement to avoid infinite loop
  }
}

namespace {

/// Inclusive range of Unicode code points.
struct CodePointRange {
  uint32_t first;
  uint32_t last;
};

/// Code points rendered as wide glyphs (about 1.5 times a digit) by the fonts in the TFT.
/// Based on the East Asian Wide and Fullwidth ranges, limited to the Basic Multilingual Plane (the only one
/// supported by Nextion fonts), plus the conjoining Hangul Jamo, which Nextion renders standalone.
constexpr CodePointRange WIDE_CODE_POINTS[] = {
    {0x1100, 0x11FF},  // Hangul Jamo
    {0x2E80, 0x303E},  // CJK Radicals, Kangxi Radicals, Ideographic Description, CJK Symbols and Punctuation
    {0x3041, 0x33FF},  // Hiragana, Katakana, Bopomofo, Hangul Compatibility Jamo, ..., CJK Compatibility
    {0x3400, 0x4DBF},  // CJK Unified Ideographs Extension A
    {0x4E00, 0x9FFF},  // CJK Unified Ideographs
    {0xA000, 0xA4CF},  // Yi Syllables and Radicals
    {0xA960, 0xA97F},  // Hangul Jamo Extended-A
    {0xAC00, 0xD7A3},  // Hangul Syllables
    {0xF900, 0xFAFF},  // CJK Compatibility Ideographs
    {0xFE10, 0xFE19},  // Vertical Forms
    {0xFE30, 0xFE6F},  // CJK Compatibility Forms and Small Form Variants
    {0xFF00, 0xFF60},  // Fullwidth Forms
    {0xFFE0, 0xFFE6},  // Fullwidth Signs
};

/// Weights used by adjusted_text_length(), in half units.
constexpr uint8_t WEIGHT_HALF_WIDTH = 1;  // Narrow characters listed by the caller
constexpr uint8_t WEIGHT_NORMAL = 2;      // Latin digits and letters, and any other character
constexpr uint8_t WEIGHT_WIDE = 3;        // CJK, Hangul, Kana and full-width forms

bool is_wide_code_point(uint32_t code_point) {
  return std::any_of(
      std::begin(WIDE_CODE_POINTS), std::end(WIDE_CODE_POINTS),
      [code_point](const CodePointRange &range) { return code_point >= range.first && code_point <= range.last; });
}

/**
 * @brief Gets the length of the UTF-8 sequence starting at @p pos.
 *
 * @return Length in bytes (1 to 4), or 0 when the lead byte is invalid or the sequence is truncated or has an
 *         invalid continuation byte.
 */
size_t utf8_sequence_length(const std::string &text, size_t pos) {
  const auto lead = static_cast<unsigned char>(text[pos]);
  size_t length = 0;
  if ((lead & 0x80) == 0x00) {
    return 1;  // ASCII
  } else if ((lead & 0xE0) == 0xC0) {
    length = 2;
  } else if ((lead & 0xF0) == 0xE0) {
    length = 3;
  } else if ((lead & 0xF8) == 0xF0) {
    length = 4;
  } else {
    return 0;  // Continuation byte or invalid lead byte
  }  // lead
  if (pos + length > text.size()) {
    return 0;  // Truncated sequence
  }
  for (size_t i = 1; i < length; ++i) {
    if ((static_cast<unsigned char>(text[pos + i]) & 0xC0) != 0x80) {
      return 0;  // Invalid continuation byte
    }
  }
  return length;
}

}  // namespace

uint8_t adjusted_text_length(const std::string &text, const std::string &half_width_chars) {
  uint32_t half_units = 0;
  size_t pos = 0;
  while (pos < text.size()) {
    const size_t sequence_length = utf8_sequence_length(text, pos);
    if (sequence_length == 0) {
      // Invalid byte: count it as a normal character and resynchronize on the next byte
      half_units += WEIGHT_NORMAL;
      ++pos;
      continue;
    }  // sequence_length == 0
    if (half_width_chars.find(text.data() + pos, 0, sequence_length) != std::string::npos) {
      half_units += WEIGHT_HALF_WIDTH;  // Listed narrow characters take precedence over any other rule
    } else if (sequence_length >= 2 && sequence_length <= 3 &&
               is_wide_code_point(decode_nextion_icon_utf8(text.data() + pos, sequence_length))) {
      half_units += WEIGHT_WIDE;
    } else {
      half_units += WEIGHT_NORMAL;
    }  // half_width_chars
    pos += sequence_length;
  }  // while pos

  const uint32_t length = (half_units + 1) / 2;  // Round up to whole characters
  return static_cast<uint8_t>(std::min<uint32_t>(length, 255));
}

namespace {

/// Line break in a Nextion text, as the firmware writes it
constexpr const char *LINE_BREAK = "\\r";
constexpr size_t LINE_BREAK_LENGTH = 2;
/// Bytes a line break takes in a text attribute: the display stores it as CR LF
constexpr size_t LINE_BREAK_BYTES = 2;
/// Ends a text cut by wrap_text_to_width()
constexpr const char *ELLIPSIS = "...";
constexpr size_t ELLIPSIS_LENGTH = 3;

/**
 * @brief Gets the advance in font-00 of the character at @p pos, which is @p sequence_length bytes long.
 *
 * @param sequence_length Length of the UTF-8 sequence, as utf8_sequence_length() gives it (0 for an invalid byte).
 * @return Advance in pixels.
 */
uint8_t character_advance(const std::string &text, size_t pos, size_t sequence_length) {
  if (sequence_length == 0 || sequence_length > 3) {
    return font_widths::OTHER_ADVANCE;  // Invalid byte, or a character beyond the Basic Multilingual Plane
  }  // sequence_length
  const uint32_t code_point = decode_nextion_icon_utf8(text.data() + pos, sequence_length);
  for (const font_widths::AdvanceRange &range : font_widths::ADVANCE_RANGES) {
    if (code_point >= range.first && code_point < static_cast<uint32_t>(range.first) + range.count) {
      const uint8_t advance = range.advances[code_point - range.first];
      if (advance > 0) {
        return advance;
      }  // if (in the font)
      break;  // Lacking in the font: as any other character
    }  // if (in range)
  }  // for each range
  if (is_wide_code_point(code_point)) {
    return font_widths::WIDE_ADVANCE;
  }  // if (wide)
  return font_widths::OTHER_ADVANCE;
}

/// Combining marks of the scripts in font_widths.h, drawn over or under the letter before them
constexpr CodePointRange COMBINING_MARKS[] = {
    {0x0300, 0x036F},  // Combining Diacritical Marks (decomposed accents)
    {0x0591, 0x05C7},  // Hebrew points and accents
    {0x0610, 0x061A},  // Arabic marks
    {0x064B, 0x065F},  // Arabic vowel marks
    {0x0670, 0x0670},  // Arabic superscript alef
    {0x06D6, 0x06ED},  // Arabic Quranic marks
    {0x0E31, 0x0E31},  // Thai vowel mai han-akat
    {0x0E34, 0x0E3A},  // Thai vowels above and below
    {0x0E47, 0x0E4E},  // Thai tone marks
    {0x1AB0, 0x1AFF},  // Combining Diacritical Marks Extended
    {0x1DC0, 0x1DFF},  // Combining Diacritical Marks Supplement
    {0x20D0, 0x20FF},  // Combining Diacritical Marks for Symbols
    {0xFE20, 0xFE2F},  // Combining Half Marks
};

/// @brief Tells whether the character at @p pos is a combining mark, which never starts a line.
bool is_combining_mark(const std::string &text, size_t pos, size_t sequence_length) {
  if (sequence_length < 2 || sequence_length > 3) {
    return false;  // ASCII, an invalid byte, or a character beyond the Basic Multilingual Plane
  }  // sequence_length
  const uint32_t code_point = decode_nextion_icon_utf8(text.data() + pos, sequence_length);
  return std::any_of(std::begin(COMBINING_MARKS), std::end(COMBINING_MARKS), [code_point](const CodePointRange &range) {
    return code_point >= range.first && code_point <= range.last;
  });
}

/**
 * @brief Tells whether the character at @p pos is a letter or a digit that a hyphen may split a word after.
 *
 * ASCII letters and digits, and any character from U+00C0 up that is not a wide one (CJK and other wide
 * characters break without a hyphen).
 */
bool is_word_letter(const std::string &text, size_t pos, size_t sequence_length) {
  if (sequence_length == 0 || sequence_length > 3) {
    return false;  // Invalid byte, or a character beyond the Basic Multilingual Plane
  }  // sequence_length
  const uint32_t code_point = decode_nextion_icon_utf8(text.data() + pos, sequence_length);
  if (code_point < 0x80) {
    return std::isalnum(static_cast<unsigned char>(code_point)) != 0;
  }  // if (ASCII)
  return code_point >= 0xC0 && !is_wide_code_point(code_point);
}

/// @brief Tells whether @p word is a separator standing between two words, as in "Bedroom - Ceiling light" or
///        "Kitchen / Lights".
bool is_separator(const std::string &word) {
  return word == "-" || word == "\u2013" || word == "\u2014" ||  // Hyphen-minus, en dash, em dash
         word == "/";                                            // Slash
}

/// @brief Gets the width of @p text in font-00, in pixels.
uint32_t text_advance(const std::string &text) {
  uint32_t width = 0;
  size_t pos = 0;
  while (pos < text.size()) {
    const size_t sequence_length = utf8_sequence_length(text, pos);
    width += character_advance(text, pos, sequence_length);
    pos += (sequence_length > 0) ? sequence_length : 1;
  }  // while pos
  return width;
}

/// @brief Removes the last character of @p text, with all its UTF-8 bytes.
void pop_character(std::string &text) {
  size_t length = text.size();
  while (length > 0) {
    --length;
    if ((static_cast<uint8_t>(text[length]) & 0xC0) != 0x80) {
      break;  // Lead byte (or ASCII) reached
    }  // if (not a continuation byte)
  }  // while length
  text.resize(length);
}

/// @brief Removes the spaces at the end of @p text.
void trim_trailing_spaces(std::string &text) {
  while (!text.empty() && text.back() == ' ') {
    text.pop_back();
  }  // while (trailing space)
}

/// @brief Lines being built by wrap_text_to_width(), each with its width.
struct WrappedLines {
  std::vector<std::string> texts{std::string()};
  std::vector<uint32_t> widths{0};

  void add_line() {
    texts.emplace_back();
    widths.push_back(0);
  }

  /// Appends a word that fits the current line (after a space when the line is not empty)
  void append_word(const std::string &word, uint32_t word_width, uint32_t space_width) {
    if (!texts.back().empty()) {
      texts.back() += ' ';
      widths.back() += space_width;
    }  // if (not the first word)
    texts.back() += word;
    widths.back() += word_width;
  }
};

}  // namespace

std::string wrap_text_to_width(const std::string &text, uint16_t max_width, uint8_t max_lines, size_t max_bytes) {
  // Safety check for overly long text, as wrapText
  if (text.length() > 1000) {
    return "ERROR: Text too long";
  }
  const uint32_t space_width = character_advance(" ", 0, 1);
  const uint32_t hyphen_width = character_advance("-", 0, 1);
  WrappedLines lines;

  // Places a word on the current line, on a new one when it does not fit, or broken over lines when wider than one
  auto place_word = [&](const std::string &word, uint32_t word_width) {
    const bool line_empty = lines.texts.back().empty();
    const uint32_t width_with_word = lines.widths.back() + (line_empty ? 0 : space_width) + word_width;
    if (width_with_word <= max_width) {
      lines.append_word(word, word_width, space_width);
    } else if (word_width <= max_width) {
      lines.add_line();
      lines.append_word(word, word_width, space_width);
    } else {
      // A word wider than a line: from a line of its own, broken where it reaches the edge, with a hyphen
      // between two letters (not between wide characters, as CJK, which break without one)
      if (!line_empty) {
        lines.add_line();
      }  // if (line holds other words)
      size_t char_pos = 0;
      bool previous_letter = false;
      while (char_pos < word.size()) {
        const size_t sequence_length = utf8_sequence_length(word, char_pos);
        const size_t length = (sequence_length > 0) ? sequence_length : 1;
        const uint8_t advance = character_advance(word, char_pos, sequence_length);
        const bool letter = is_word_letter(word, char_pos, sequence_length);
        const size_t next_pos = char_pos + length;
        const bool next_letter =
            next_pos < word.size() && is_word_letter(word, next_pos, utf8_sequence_length(word, next_pos));
        // Room for the hyphen a break after this character would take
        const uint32_t hyphen_room = (letter && next_letter) ? hyphen_width : 0;
        // A combining mark stays on the line of the letter it belongs to
        if (!lines.texts.back().empty() && !is_combining_mark(word, char_pos, sequence_length) &&
            lines.widths.back() + advance + hyphen_room > max_width) {
          if (previous_letter && letter) {
            lines.texts.back() += '-';  // Its room was kept when the previous letter was placed
            lines.widths.back() += hyphen_width;
          }  // if (between two letters)
          lines.add_line();
        }  // if (character does not fit)
        lines.texts.back().append(word, char_pos, length);
        lines.widths.back() += advance;
        previous_letter = letter;
        char_pos = next_pos;
      }  // while (in the word)
    }  // if (word fits)
  };

  // A separator between words (" - ", " / ") waits for the next word: it is kept when both fit the line, and dropped
  // when a line break comes between the words, as the break already separates them
  std::string separator;
  uint32_t separator_width = 0;
  size_t pos = 0;
  while (pos < text.size()) {
    if (text.compare(pos, LINE_BREAK_LENGTH, LINE_BREAK) == 0) {
      separator.clear();  // A line break already in the text, which separates the words too
      lines.add_line();
      pos += LINE_BREAK_LENGTH;
      continue;
    }  // if (line break)
    if (text[pos] == ' ') {
      ++pos;  // Spaces between words are written by append_word()
      continue;
    }  // if (space)

    // The next word: up to a space, a line break or the end of the text
    size_t end = pos;
    while (end < text.size() && text[end] != ' ' && text.compare(end, LINE_BREAK_LENGTH, LINE_BREAK) != 0) {
      ++end;
    }  // while (in the word)
    const std::string word = text.substr(pos, end - pos);
    const uint32_t word_width = text_advance(word);
    pos = end;

    if (separator.empty() && is_separator(word) && !lines.texts.back().empty()) {
      separator = word;  // Waits for the next word
      separator_width = word_width;
      continue;
    }  // if (separator after a word)
    if (!separator.empty()) {
      const uint32_t width_with_both = lines.widths.back() + space_width + separator_width + space_width + word_width;
      if (width_with_both <= max_width) {
        lines.append_word(separator, separator_width, space_width);
      } else {
        lines.add_line();  // The separator is dropped at the break
      }  // if (separator and word fit)
      separator.clear();
    }  // if (separator waiting)
    place_word(word, word_width);
  }  // while pos

  // A separator at the end of the text is kept when it fits
  if (!separator.empty()) {
    place_word(separator, separator_width);
  }  // if (separator waiting)

  // Empty lines left at the end by line breaks show nothing
  while (lines.texts.size() > 1 && lines.texts.back().empty()) {
    lines.texts.pop_back();
    lines.widths.pop_back();
  }  // while (empty last line)

  // Cut to the lines the field shows
  bool cut = false;
  if (max_lines > 0 && lines.texts.size() > max_lines) {
    lines.texts.resize(max_lines);
    lines.widths.resize(max_lines);
    cut = true;
  }  // if (too many lines)

  // Cut the last line until the ellipsis fits its width and the whole text fits the field's bytes
  const uint32_t ellipsis_width = text_advance(ELLIPSIS);
  auto bytes_needed = [&lines, &cut]() {
    size_t bytes = (lines.texts.size() - 1) * LINE_BREAK_BYTES + (cut ? ELLIPSIS_LENGTH : 0);
    for (const std::string &line : lines.texts) {
      bytes += line.size();
    }  // for each line
    return bytes;
  };
  while (true) {
    std::string &last = lines.texts.back();
    const bool too_wide = cut && text_advance(last) + ellipsis_width > max_width;
    const bool too_long = max_bytes > 0 && bytes_needed() > max_bytes;
    if (!too_wide && !too_long) {
      break;
    }  // if (fits)
    cut = true;
    if (!last.empty()) {
      pop_character(last);
    } else if (lines.texts.size() > 1) {
      lines.texts.pop_back();
      lines.widths.pop_back();
    } else {
      break;  // Nothing left but the ellipsis
    }  // if (characters left)
  }  // while (does not fit)

  if (cut && max_bytes > 0 && max_bytes < ELLIPSIS_LENGTH) {
    return "";  // The text does not fit, and not even the ellipsis does
  }  // if (no room for the ellipsis)

  std::string wrapped;
  wrapped.reserve(bytes_needed() + lines.texts.size() * LINE_BREAK_LENGTH);
  for (size_t idx = 0; idx < lines.texts.size(); ++idx) {
    if (idx > 0) {
      wrapped += LINE_BREAK;
    }  // if (not the first line)
    wrapped += lines.texts[idx];
  }  // for each line
  if (cut) {
    trim_trailing_spaces(wrapped);
    wrapped += ELLIPSIS;
  }  // if (cut)
  return wrapped;
}

}  // namespace esphome::nspanel_easy
