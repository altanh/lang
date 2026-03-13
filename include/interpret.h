#pragma once

#include <optional>
#include <string_view>
#include <unordered_map>
#include <variant>

#include "arena.h"
#include "ast.h"
#include "error.h"
#include "parse.h"
#include "util.h"

namespace lang {

namespace interpret {

struct Value;

template <typename T> using EvalResult = Expected<T, Error>;

struct TupleValue {
  Value *fields;
  int len;
};

struct ArrayValue {
  Value *array;
  int len;
};

struct IntValue {
  int value;
};

struct RefValue {
  Value *data;
};

struct Value {
  std::variant<TupleValue, ArrayValue, IntValue, RefValue> v;

  template <typename T> constexpr T *as() {
    return std::get_if<std::decay_t<T>>(&v);
  }

  template <typename T> constexpr const T *as() const {
    return std::get_if<std::decay_t<T>>(&v);
  }
};

} // namespace interpret

LANG_REGISTER_TYPENAME(interpret::TupleValue)
LANG_REGISTER_TYPENAME(interpret::ArrayValue)
LANG_REGISTER_TYPENAME(interpret::IntValue)
LANG_REGISTER_TYPENAME(interpret::RefValue)

namespace interpret {

class Interpreter {
public:
  using EvalContext = Context<std::string_view, const Value *, false>;

  Interpreter(const Program &program)
      : Interpreter(program, std::make_shared<Arena>()) {}

  Interpreter(const Program &program, std::shared_ptr<Arena> arena)
      : program(program), arena_(arena) {
    for (auto &f : program.functions) {
      funcs_[f.name.value] = &f;
    }
  }

  EvalResult<const Value *> eval_expr(const Expr &expr);
  EvalResult<const Value *> eval_call(std::string_view func,
                                      const std::vector<const Value *> args);

  EvalResult<std::optional<const Value *>> eval_stmt(const Stmt &stmt);

private:
  EvalResult<const Value *> eval_binop(const Expr &expr);
  EvalResult<const Value *> eval_unop(const Expr &expr);

  EvalResult<std::monostate> bind(const Pattern &pattern, const Value *rvalue);

  EvalResult<std::optional<const Value *>>
  eval_stmt_block(const StmtBlock &stmts);

  const Program &program;
  std::unordered_map<std::string_view, const Function *> funcs_;

  EvalContext ctx_;
  std::shared_ptr<Arena> arena_;
};

} // namespace interpret

} // namespace lang