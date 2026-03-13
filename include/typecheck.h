#pragma once

#include <memory>
#include <optional>
#include <unordered_map>
#include <variant>

#include "arena.h"
#include "ast.h"
#include "error.h"
#include "parse.h"
#include "util.h"

namespace lang {

namespace typecheck {

template <typename T> using TypingResult = Expected<T, Error>;

class TypeChecker {
public:
  TypeChecker(std::shared_ptr<Arena> arena) : arena_(arena) {
    int_type_ = arena_->alloc<Type>(IntType{});
    unit_type_ = arena_->alloc<Type>(TupleType{.fields = nullptr, .len = 0});
  }
  TypeChecker() : TypeChecker(std::make_shared<Arena>()) {}

  /// synthesize returns Ok(nullptr) on failure to synthesize
  TypingResult<const Type *> synthesize(const Expr *expr);
  template <typename T> TypingResult<T> expect(const Expr *expr);
  TypingResult<std::monostate> check(const Expr *expr, const Type *type);
  TypingResult<std::monostate> check_eq(const Type *found, const Type *expected,
                                        std::optional<SourceSpan> span);

  TypingResult<std::monostate> check_stmt(const Stmt *stmt);
  template <bool new_ctx>
  TypingResult<std::monostate> check_stmt_block(const StmtBlock &block);

  TypingResult<std::monostate> check_program(const Program &prog);

private:
  static constexpr const char *current_function = "@function";

  using TypingContext = Context<std::string_view, const Type *, true>;

  /// Binds the variables in pattern to their corresponding types in the
  /// expression. If any variable is already typed, then its type is checked
  /// against the expression instead of being synthesized. If an annotation is
  /// provided, it is checked against existing typings and used when none
  /// exists.
  TypingResult<std::monostate> bind(const Pattern *pattern, const Expr *expr,
                                    const Type *annot);

  TypingContext ctx_;
  std::shared_ptr<Arena> arena_;
  std::unordered_map<const Expr *, const Type *> types_;
  const Type *int_type_;
  const Type *unit_type_;
};

} // namespace typecheck

} // namespace lang