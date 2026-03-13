#pragma once

#include <list>
#include <memory>
#include <optional>
#include <type_traits>
#include <variant>

#include "arena.h"
#include "ast.h"
#include "error.h"
#include "lex.h"
#include "util.h"

namespace lang {

namespace parse {

template <typename T> using ParseResult = Expected<T, Error>;

class Parser {
public:
  Parser(Lexer &lexer)
      : lexer_(lexer), arena_(std::make_shared<Arena>()), last_pos_(0) {
    advance();
  }

  ParseResult<Program> parse();
  ParseResult<Expr *> parse_expr();

private:
  template <typename T> constexpr ParseResult<T *> dispatch_parse() {
    if constexpr (std::is_same_v<T, Expr>) {
      return parse_expr();
    } else if constexpr (std::is_same_v<T, Type>) {
      return parse_type();
    } else if constexpr (std::is_same_v<T, Param>) {
      return parse_param();
    } else {
      static_assert(sizeof(T) == 0, "Unknown parse dispatch type");
    }
  }

  template <typename T> struct ArenaList {
    T *data;
    int len;
  };

  // TODO: we don't need std::list for all cases, make it generic.

  /// If tail, assumes the opening LParen and first element have been consumed.
  /// Otherwise, assumes the opening LParen has not yet been consumed.
  template <typename T>
  ParseResult<std::list<T *>> parse_list(bool tail, TokenType open,
                                         TokenType close);
  template <typename T> ArenaList<T> alloc_list(const std::list<T *> &elems);
  template <typename T, typename... Args>
  T *alloc(std::optional<SourceSpan> span, Args &&...args) {
    T *p = arena_->alloc<T>(std::forward<Args>(args)...);
    p->span = span;
    return p;
  }

  ParseResult<int> parse_int();
  ParseResult<Expr *> parse_atom();
  std::optional<UnOp> try_unop();
  std::optional<BinOp> try_binop();
  ParseResult<Type *> parse_type();
  ParseResult<Stmt *> parse_stmt();
  ParseResult<StmtBlock> parse_stmt_block();
  ParseResult<Pattern *> to_pattern(Expr *expr);
  ParseResult<Function> parse_function();
  ParseResult<Param *> parse_param();

  int current_pos() const { return current_->loc.pos; }
  int last_pos() const { return last_pos_; }
  SourceSpan span_since(int start) const {
    return {.start = start, .end = last_pos()};
  }

  std::optional<Token> advance() {
    auto t = current_;
    current_ = lexer_.next();
    if (t)
      last_pos_ = t->span().end;
    return t;
  }

  bool check(TokenType type) const {
    return current_ && current_->type == type;
  }

  bool eos() const { return !current_; }

  ParseResult<Token> consume(TokenType type) {
    if (eos()) {
      return ParseResult<Token>::error(unexpected_eos(type));
    }
    if (!check(type)) {
      return ParseResult<Token>::error(unexpected_token(type));
    }
    return *advance();
  }

  std::optional<Token> try_consume(TokenType type) {
    if (check(type)) {
      return *advance();
    }
    return std::nullopt;
  }

  ParseResult<Token> consumeGt() {
    if (check(TokenType::Shr)) {
      current_ = Token{.type = TokenType::Gt,
                       .loc = {.pos = current_pos() + 1},
                       .value = ">"};
      last_pos_ = current_pos();
      return *current_;
    }
    return consume(TokenType::Gt);
  }

  UnexpectedEOSError unexpected_eos(std::optional<TokenType> expected) const {
    return UnexpectedEOSError{
        .span = {.start = lexer_.pos(), .end = lexer_.pos()},
        .expected = expected};
  }

  UnexpectedTokenError unexpected_token(TokenType expected) const {
    return UnexpectedTokenError{.span = current_->span(),
                                .found = current_->type,
                                .expected = expected};
  }

  std::shared_ptr<Arena> arena_;
  Lexer &lexer_;
  std::optional<Token> current_;
  int last_pos_;
};

} // namespace parse

} // namespace lang