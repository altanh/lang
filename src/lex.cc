#include "lex.h"
#include <array>
#include <cctype>
#include <optional>

namespace lang {

constexpr std::array<std::optional<TokenType>, 255> make_type_lookup() {
  std::array<std::optional<TokenType>, 255> lookup{std::nullopt};
  lookup['('] = TokenType::LParen;
  lookup[')'] = TokenType::RParen;
  lookup['{'] = TokenType::LBrace;
  lookup['}'] = TokenType::RBrace;
  lookup['['] = TokenType::LBracket;
  lookup[']'] = TokenType::RBracket;
  lookup[','] = TokenType::Comma;
  lookup[';'] = TokenType::Semicolon;
  lookup[':'] = TokenType::Colon;
  lookup['+'] = TokenType::Plus;
  lookup['/'] = TokenType::Slash;
  lookup['*'] = TokenType::Star;
  lookup['%'] = TokenType::Mod;
  lookup['~'] = TokenType::Tilde;
  lookup['.'] = TokenType::Dot;
  return lookup;
}

constexpr auto type_lookup = make_type_lookup();

std::optional<Token> Lexer::next() {
  if (done()) {
    return std::nullopt;
  }

  while (std::isspace(static_cast<unsigned char>(src_[pos_]))) {
    ++pos_;
    if (done())
      return std::nullopt;
  }

  const int pos = pos_;

  // Consume character
  char c = src_[pos_++];
  std::optional<TokenType> type = type_lookup[c];
  if (type) {
    return token(*type, pos);
  }

  if (c == '-') {
    auto c = cur_char();
    // ->
    if (c == '>') {
      ++pos_;
      return token(TokenType::RArrow, pos);
    }
    // Negative integer
    if (c && std::isdigit(static_cast<unsigned char>(*c))) {
      munch_integer();
      return token(TokenType::Int, pos);
    }
    // Something else, just return minus
    return token(TokenType::Minus, pos);
  }

  if (c == '=') {
    auto c = cur_char();
    // Equality
    if (c == '=') {
      ++pos_;
      return token(TokenType::Eq, pos);
    }
    // Assignment
    return token(TokenType::Assign, pos);
  }

  if (c == '<') {
    auto c = cur_char();
    if (c == '<') {
      ++pos_;
      return token(TokenType::Shl, pos);
    }
    if (c == '=') {
      ++pos_;
      return token(TokenType::Le, pos);
    }
    if (c == '-') {
      ++pos_;
      return token(TokenType::LArrow, pos);
    }
    return token(TokenType::Lt, pos);
  }

  if (c == '>') {
    auto c = cur_char();
    if (c == '>') {
      ++pos_;
      return token(TokenType::Shr, pos);
    }
    if (c == '=') {
      ++pos_;
      return token(TokenType::Ge, pos);
    }
    return token(TokenType::Gt, pos);
  }

  if (c == '!') {
    auto c = cur_char();
    if (c == '=') {
      ++pos_;
      return token(TokenType::Ne, pos);
    }
    return token(TokenType::Bang, pos);
  }

  if (std::isdigit(static_cast<unsigned char>(c))) {
    munch_integer();
    return token(TokenType::Int, pos);
  }

  if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
    munch_ident_tail();

    auto maybe_ident = token(TokenType::Ident, pos);

#define MATCH_IDENT_KEYWORD(type, keyword)                                     \
  if (maybe_ident.value == #keyword) {                                         \
    return token(type, pos);                                                   \
  }
    MATCH_IDENT_KEYWORD(TokenType::And, and);
    MATCH_IDENT_KEYWORD(TokenType::Or, or);
    MATCH_IDENT_KEYWORD(TokenType::Xor, xor);
    MATCH_IDENT_KEYWORD(TokenType::Not, not);
    MATCH_IDENT_KEYWORD(TokenType::Return, return);
    MATCH_IDENT_KEYWORD(TokenType::If, if);
    MATCH_IDENT_KEYWORD(TokenType::Else, else);
    MATCH_IDENT_KEYWORD(TokenType::While, while);
    MATCH_IDENT_KEYWORD(TokenType::Ref, ref);
    MATCH_IDENT_KEYWORD(TokenType::Def, def);
    MATCH_IDENT_KEYWORD(TokenType::Then, then);
#undef MATCH_IDENT_KEYWORD

    return token(TokenType::Ident, pos);
  }

  return token(TokenType::Unknown, pos);
}

void Lexer::munch_ident_tail() {
  while (!done() && (std::isalnum(static_cast<unsigned char>(src_[pos_]))) ||
         src_[pos_] == '_') {
    ++pos_;
  }
}

void Lexer::munch_integer() {
  while (!done() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
    ++pos_;
  }
}

} // namespace lang