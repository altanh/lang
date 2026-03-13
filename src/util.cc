#include <algorithm>
#include <format>
#include <memory>

#include "lex.h"
#include "util.h"

namespace lang {

void print_span_in_source(std::ostream &os, const SourceSpan &span,
                          std::string_view source) {
  // Clamp defensively against malformed spans
  const size_t start = std::min<size_t>(span.start, source.size());
  const size_t end = std::min<size_t>(span.end, source.size());

  // Walk back from start to find the beginning of the line
  size_t line_start = source.rfind('\n', start == 0 ? 0 : start - 1);
  line_start = (line_start == std::string_view::npos) ? 0 : line_start + 1;

  // Walk forward from end to find the end of the line
  size_t line_end = source.find('\n', end);
  if (line_end == std::string_view::npos)
    line_end = source.size();

  // Compute 1-based line/col for the start position
  size_t line = 1 + std::count(source.begin(), source.begin() + start, '\n');
  size_t col = start - line_start + 1;

  std::string lc = std::format("{}:{}: ", line, col);
  os << lc;

  // Print the source line, then a caret underline beneath the span
  std::string_view line_text = source.substr(line_start, line_end - line_start);
  os << line_text << "\n";

  size_t spaces = start - line_start + lc.size();
  size_t underline = (end > start) ? end - start : 1;
  os << std::string(spaces, ' ') << "^"
     << std::string(underline > 1 ? underline - 1 : 0, '~');
}

} // namespace lang