#pragma once

#include <iostream>
#include <optional>
#include <string_view>

namespace lang {

enum struct TokenType {
  Ident = 0,
  Int,
  LParen,
  RParen,
  LBrace,
  RBrace,
  LBracket,
  RBracket,
  Comma,
  Semicolon,
  Colon,
  LArrow,
  RArrow,
  Assign,
  Eq,
  Lt,
  Gt,
  Le,
  Ge,
  Ne,
  And,
  Or,
  Xor,
  Not,
  Plus,
  Minus,
  Slash,
  Star,
  Shr,
  Shl,
  Mod,
  Tilde,
  Bang,
  Return,
  If,
  Else,
  While,
  Ref,
  Def,
  Then,
  Dot,
  Unknown,
  _Count,
};

static const char *token_type_strings[] = {
    "Ident",    "Int",   "LParen",    "RParen", "LBrace", "RBrace", "LBracket",
    "RBracket", "Comma", "Semicolon", "Colon",  "LArrow", "RArrow", "Assign",
    "Eq",       "Lt",    "Gt",        "Le",     "Ge",     "Ne",     "And",
    "Or",       "Xor",   "Not",       "Plus",   "Minus",  "Slash",  "Star",
    "Shr",      "Shl",   "Mod",       "Tilde",  "Bang",   "Return", "If",
    "Else",     "While", "Ref",       "Def",    "Then",   "Dot",    "Unknown",
};

struct SrcLoc {
  int pos;
  // int row;
  // int col;
};

struct SourceSpan {
  int start;
  int end;

  SourceSpan merge(SourceSpan other) {
    return SourceSpan{.start = std::min(start, other.start),
                      .end = std::max(end, other.end)};
  }
};

struct Token {
  TokenType type;
  SrcLoc loc;
  std::string_view value;

  SourceSpan span() const {
    return {.start = loc.pos,
            .end = loc.pos + static_cast<int>(value.length())};
  }
};

class Lexer {
public:
  Lexer(std::string_view src) : src_(src), pos_(0) {}

  std::optional<Token> next();

  bool done() const { return pos_ >= src_.length(); }

  int pos() const { return pos_; }

private:
  void munch_integer();
  void munch_ident_tail();

  std::optional<char> cur_char() const {
    if (done())
      return std::nullopt;
    return src_[pos_];
  }

  Token token(TokenType type, int start_pos) {
    return Token{.type = type,
                 .loc = {.pos = start_pos},
                 .value = src_.substr(start_pos, pos_ - start_pos)};
  }

  std::string_view src_;
  int pos_;
};

} // namespace lang

inline std::ostream &operator<<(std::ostream &out, const lang::TokenType type) {
  return out << lang::token_type_strings[static_cast<int>(type)];
}
