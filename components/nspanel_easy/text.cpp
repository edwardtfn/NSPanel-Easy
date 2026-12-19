// text.cpp

#include "text.h"
#include "font_widths.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iterator>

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

/// Line break in a Nextion text, as the firmware writes it; the display stores it as CR LF, also 2 bytes
constexpr const char *LINE_BREAK = "\\r";
constexpr size_t LINE_BREAK_LENGTH = 2;
/// Ends a text cut by wrap_text_to_width()
constexpr const char *ELLIPSIS = "...";
constexpr size_t ELLIPSIS_LENGTH = 3;

/**
 * @brief Reads the character at @p pos.
 *
 * @param code_point Set to its code point; 0 for an invalid byte or a character beyond the Basic Multilingual Plane.
 * @return Its length in bytes (1 for an invalid byte).
 */
size_t read_character(const std::string &text, size_t pos, uint32_t &code_point) {
  const size_t sequence_length = utf8_sequence_length(text, pos);
  code_point =
      (sequence_length >= 1 && sequence_length <= 3) ? decode_nextion_icon_utf8(text.data() + pos, sequence_length) : 0;
  return (sequence_length > 0) ? sequence_length : 1;
}

/// @brief Gets the advance of a character in font-00, in pixels.
uint8_t character_advance(uint32_t code_point) {
  for (const font_widths::AdvanceRange &range : font_widths::ADVANCE_RANGES) {
    const uint32_t offset = code_point - range.first;  // Wraps around for code points below the range
    if (offset < range.count) {
      const uint8_t value = (range.advances[offset / 2] >> ((offset % 2) * 4)) & 0x0F;
      if (value != 0) {
        return font_widths::ADVANCE_BASE + value;
      }  // if (in the font)
      break;  // Lacking in the font: as any other character
    }  // if (in range)
  }  // for each range
  return is_wide_code_point(code_point) ? font_widths::WIDE_ADVANCE : font_widths::OTHER_ADVANCE;
}

/// @brief Gets the width in font-00 of the bytes of @p text from @p from to @p to, in pixels.
uint32_t text_advance(const std::string &text, size_t from, size_t to) {
  uint32_t width = 0;
  uint32_t code_point = 0;
  while (from < to) {
    from += read_character(text, from, code_point);
    width += character_advance(code_point);
  }  // while from
  return width;
}

/// @brief Tells whether a character is a combining mark, drawn over or under the letter before it.
bool is_combining_mark(uint32_t code_point) {
  return (code_point >= 0x0300 && code_point <= 0x036F) ||  // Combining Diacritical Marks (decomposed accents)
         (code_point >= 0x0591 && code_point <= 0x05C7) ||  // Hebrew points
         (code_point >= 0x064B && code_point <= 0x065F) ||  // Arabic vowel marks
         code_point == 0x0E31 || (code_point >= 0x0E34 && code_point <= 0x0E3A) ||  // Thai vowels
         (code_point >= 0x0E47 && code_point <= 0x0E4E) ||                          // Thai tone marks
         (code_point >= 0x1DC0 && code_point <= 0x1DFF);  // Combining Diacritical Marks Supplement
}

/// @brief Tells whether a character is a letter or a digit that a hyphen may split a word after (not a wide one).
bool is_word_letter(uint32_t code_point) {
  if (code_point < 0x80) {
    return std::isalnum(static_cast<unsigned char>(code_point)) != 0;
  }  // if (ASCII)
  return code_point >= 0xC0 && !is_wide_code_point(code_point);
}

/// @brief Tells whether a word is a separator between two words, as in "Bedroom - Ceiling" or "Kitchen / Lights".
bool is_separator(const std::string &text, size_t from, size_t length) {
  return text.compare(from, length, "-") == 0 || text.compare(from, length, "/") == 0 ||
         text.compare(from, length, "\u2013") == 0 || text.compare(from, length, "\u2014") == 0;  // En, em dash
}

/// @brief Builds the wrapped text of wrap_text_to_width(), a word after the other.
class TextWrapper {
 public:
  TextWrapper(const std::string &text, uint16_t max_width, uint8_t max_lines, size_t max_bytes)
      : text_(text),
        max_width_(max_width),
        max_lines_(max_lines),
        byte_limit_((max_bytes > 0) ? max_bytes : SIZE_MAX),
        space_width_(character_advance(' ')),
        hyphen_width_(character_advance('-')) {}

  /// Starts a new line; false when the field takes no more lines (keeping room for the ellipsis after a break)
  bool new_line() {
    if ((this->max_lines_ > 0 && this->line_count_ >= this->max_lines_) ||
        this->out_.size() + LINE_BREAK_LENGTH + ELLIPSIS_LENGTH > this->byte_limit_) {
      return false;
    }  // if (no more lines)
    this->out_ += LINE_BREAK;
    this->line_start_ = this->out_.size();
    this->line_width_ = 0;
    ++this->line_count_;
    return true;
  }

  /// Places the word of @p length bytes at @p from; false when the field is full
  bool place_word(size_t from, size_t length, uint32_t width) {
    const bool line_empty = this->out_.size() == this->line_start_;
    if (this->line_width_ + (line_empty ? 0 : this->space_width_) + width <= this->max_width_) {
      return this->append(from, length, width, !line_empty);
    }  // if (fits the line)
    if (width <= this->max_width_) {
      return this->new_line() && this->append(from, length, width, false);
    }  // if (fits a line)

    // Wider than a line: from a line of its own, broken where it reaches the edge, with a hyphen between two
    // letters (not between wide characters, as CJK, which break without one)
    if (!line_empty && !this->new_line()) {
      return false;
    }  // if (no line of its own)
    const size_t end = from + length;
    uint32_t code_point = 0;
    size_t char_length = read_character(this->text_, from, code_point);
    bool previous_letter = false;
    while (from < end) {
      const uint8_t advance = character_advance(code_point);
      const bool letter = is_word_letter(code_point);
      uint32_t next_code_point = 0;
      const size_t next_length =
          (from + char_length < end) ? read_character(this->text_, from + char_length, next_code_point) : 0;
      // Room for the hyphen a break after this character would take
      const uint32_t hyphen_room = (letter && is_word_letter(next_code_point)) ? this->hyphen_width_ : 0;
      // A combining mark stays on the line of the letter it belongs to
      if (this->out_.size() != this->line_start_ && !is_combining_mark(code_point) &&
          this->line_width_ + advance + hyphen_room > this->max_width_) {
        if (previous_letter && letter && this->can_add_line(1)) {
          this->out_ += '-';  // Its room was kept when the previous letter was placed
        }  // if (between two letters)
        if (!this->new_line()) {
          return false;
        }  // if (no more lines)
      }  // if (character does not fit)
      if (!this->append(from, char_length, advance, false)) {
        return false;
      }  // if (no more bytes)
      previous_letter = letter;
      from += char_length;
      char_length = next_length;
      code_point = next_code_point;
    }  // while (in the word)
    return true;
  }

  /// Places a separator and the word after it: the separator is dropped when a line break separates them
  bool place_separated(size_t separator_from, size_t separator_length, uint32_t separator_width, size_t from,
                       size_t length, uint32_t width) {
    const uint32_t width_with_both = this->line_width_ + 2 * this->space_width_ + separator_width + width;
    if (width_with_both <= this->max_width_) {
      if (!this->append(separator_from, separator_length, separator_width, true)) {
        return false;
      }  // if (no more bytes)
    } else if (!this->new_line()) {
      return false;
    }  // if (both fit the line)
    return this->place_word(from, length, width);
  }

  bool line_empty() const { return this->out_.size() == this->line_start_; }

  /// The wrapped text; when @p cut, its last line ends with the ellipsis, within the width and bytes of the field
  std::string finish(bool cut) {
    if (!cut) {
      return std::move(this->out_);
    }  // if (whole text)
    if (this->byte_limit_ < ELLIPSIS_LENGTH) {
      return "";  // Not even the ellipsis fits
    }  // if (no room for the ellipsis)
    const uint32_t ellipsis_width = ELLIPSIS_LENGTH * character_advance('.');
    while (this->out_.size() > this->line_start_ &&
           (this->out_.back() == ' ' || this->out_.size() + ELLIPSIS_LENGTH > this->byte_limit_ ||
            text_advance(this->out_, this->line_start_, this->out_.size()) + ellipsis_width > this->max_width_)) {
      pop_character(this->out_);
    }  // while (ellipsis does not fit)
    this->out_ += ELLIPSIS;
    return std::move(this->out_);
  }

 private:
  /// Tells whether a line break, after @p extra_bytes more, still leaves room for the ellipsis
  bool can_add_line(size_t extra_bytes) const {
    return (this->max_lines_ == 0 || this->line_count_ < this->max_lines_) &&
           this->out_.size() + extra_bytes + LINE_BREAK_LENGTH + ELLIPSIS_LENGTH <= this->byte_limit_;
  }

  /// Appends @p length bytes of the text at @p from, after a space when @p with_space; false when they do not fit
  bool append(size_t from, size_t length, uint32_t width, bool with_space) {
    if (this->out_.size() + length + (with_space ? 1 : 0) > this->byte_limit_) {
      return false;
    }  // if (no more bytes)
    if (with_space) {
      this->out_ += ' ';
      this->line_width_ += this->space_width_;
    }  // if (with_space)
    this->out_.append(this->text_, from, length);
    this->line_width_ += width;
    return true;
  }

  /// Removes the last character of @p text, with all its UTF-8 bytes
  static void pop_character(std::string &text) {
    size_t length = text.size();
    while (length > 0 && (static_cast<uint8_t>(text[--length]) & 0xC0) == 0x80) {
    }  // while (continuation byte)
    text.resize(length);
  }

  const std::string &text_;
  const uint16_t max_width_;
  const uint8_t max_lines_;
  const size_t byte_limit_;
  const uint32_t space_width_;
  const uint32_t hyphen_width_;
  std::string out_;
  size_t line_start_{0};    ///< Where the current line starts in out_
  uint32_t line_width_{0};  ///< Width of the current line, in pixels
  uint8_t line_count_{1};
};

}  // namespace

std::string wrap_text_to_width(const std::string &text, uint16_t max_width, uint8_t max_lines, size_t max_bytes) {
  // Safety check for overly long text, as wrapText
  if (text.length() > 1000) {
    return "ERROR: Text too long";
  }

  TextWrapper wrapper(text, max_width, max_lines, max_bytes);
  size_t pending_breaks = 0;    // Line breaks from the text, written before the next word
  size_t separator_from = 0;    // A separator (" - ", " / ") waiting for the next word
  size_t separator_length = 0;  // 0 when none waits
  uint32_t separator_width = 0;
  bool placed = true;
  size_t pos = 0;
  while (placed && pos < text.size()) {
    if (text.compare(pos, LINE_BREAK_LENGTH, LINE_BREAK) == 0) {
      ++pending_breaks;  // A line break already in the text, which separates the words too
      separator_length = 0;
      pos += LINE_BREAK_LENGTH;
      continue;
    }  // if (line break)
    if (text[pos] == ' ') {
      ++pos;  // Spaces between words are written with the words
      continue;
    }  // if (space)

    // The next word: up to a space, a line break or the end of the text
    const size_t from = pos;
    while (pos < text.size() && text[pos] != ' ' && text.compare(pos, LINE_BREAK_LENGTH, LINE_BREAK) != 0) {
      ++pos;
    }  // while (in the word)
    const size_t length = pos - from;
    const uint32_t width = text_advance(text, from, pos);

    for (; placed && pending_breaks > 0; --pending_breaks) {
      placed = wrapper.new_line();
    }  // for each line break waiting
    if (!placed) {
      break;
    } else if (separator_length == 0 && is_separator(text, from, length) && !wrapper.line_empty()) {
      separator_from = from;  // Waits for the next word
      separator_length = length;
      separator_width = width;
    } else if (separator_length > 0) {
      placed = wrapper.place_separated(separator_from, separator_length, separator_width, from, length, width);
      separator_length = 0;
    } else {
      placed = wrapper.place_word(from, length, width);
    }  // if (separator)
  }  // while pos
  if (placed && separator_length > 0) {
    placed = wrapper.place_word(separator_from, separator_length, separator_width);  // At the end of the text
  }  // if (separator waiting)
  return wrapper.finish(!placed);
}

}  // namespace esphome::nspanel_easy
