#include <cassert>
#include <error.h>
#include <iostream>
#include <variant>

#include "ast.h"
#include "interpret.h"
#include "util.h"

namespace lang {

namespace interpret {

EvalResult<const Value *> Interpreter::eval_expr(const Expr &expr) {
  using R = EvalResult<const Value *>;
  return match(
      expr.v,
      [&](const IntExpr &e) -> R {
        return arena_->alloc<Value>(IntValue{e.value});
      },
      [&](const VarExpr &e) -> R {
        auto v = ctx_.lookup(e.name.value);
        if (v)
          return *v;
        return error(
            UnboundVariableError{.span = expr.span, .name = e.name.value});
      },
      [&](const BinExpr &e) -> R { return eval_binop(expr); },
      [&](const UnExpr &e) -> R { return eval_unop(expr); },
      [&](const TupleExpr &e) -> R {
        auto fields = arena_->alloc_array<Value>(e.len);
        for (int i = 0; i < e.len; ++i) {
          LANG_TRY(x, eval_expr(e.fields[i]));
          fields[i] = *x;
        }
        return arena_->alloc<Value>(
            TupleValue{.fields = fields.data(), .len = e.len});
      },
      [&](const ArrayExpr &e) -> R {
        if (!e.array)
          return arena_->alloc<Value>(ArrayValue{.array = nullptr, .len = 0});
        if (e.fill) {
          LANG_TRY(fill_value, eval_expr(*e.array));
          LANG_TRY(len_value, eval_expr(*e.len.expr));
          auto len_int_value = len_value->as<IntValue>();
          if (!len_int_value)
            return error(RuntimeTypeError{.span = e.len.expr->span});
          int len = len_int_value->value;
          if (len < 0)
            return error(
                InvalidSizeError{.span = e.len.expr->span, .found = len});
          if (len == 0)
            return arena_->alloc<Value>(ArrayValue{.array = nullptr, .len = 0});
          auto array = arena_->alloc_array<Value>(len);
          for (int i = 0; i < len; ++i)
            array[i] = *fill_value;
          return arena_->alloc<Value>(
              ArrayValue{.array = array.data(), .len = len});
        } else {
          int len = e.len.value;
          auto array = arena_->alloc_array<Value>(len);
          for (int i = 0; i < len; ++i) {
            LANG_TRY(x, eval_expr(e.array[i]));
            array[i] = *x;
          }
          return arena_->alloc<Value>(
              ArrayValue{.array = array.data(), .len = len});
        }
      },
      [&](const IfExpr &e) -> R {
        LANG_TRY(cond, eval_expr(*e.cond));
        if (auto c = cond->as<IntValue>()) {
          auto branch = c->value ? e.then : e.else_;
          // No new scopes for if expressions
          return eval_expr(*branch);
        } else {
          return error(RuntimeTypeError{.span = e.cond->span});
        }
      },
      [&](const IndexExpr &e) -> R {
        LANG_TRY(src, eval_expr(*e.array));
        LANG_TRY(index, eval_expr(*e.index));
        auto s = src->as<ArrayValue>();
        auto f = index->as<IntValue>();
        if (!s)
          return error(RuntimeTypeError{.span = e.array->span});
        if (!f)
          return error(RuntimeTypeError{.span = e.index->span});
        if (f->value < 0 || f->value >= s->len)
          return error(OutOfBoundsError{
              .span = expr.span, .field = f->value, .len = s->len});
        return &s->array[f->value];
      },
      [&](const ProjectExpr &e) -> R {
        LANG_TRY(src, eval_expr(*e.tuple));
        auto s = src->as<TupleValue>();
        if (!s)
          return error(RuntimeTypeError{.span = e.tuple->span});
        if (e.field >= s->len)
          return error(OutOfBoundsError{
              .span = expr.span, .field = e.field, .len = s->len});
        return &s->fields[e.field];
      },
      [&](const CallExpr &e) -> R {
        // TODO: first-class functions
        if (auto name = e.func->as<VarExpr>()) {
          if (!funcs_.contains(name->name.value)) {
            return error(UndefinedFunctionError{.span = e.func->span,
                                                .name = name->name.value});
          }
          auto func = funcs_[name->name.value];
          // Arity check
          if (e.arity != func->arity) {
            return error(ArityMismatchError{
                .span = expr.span, .expected = func->arity, .found = e.arity});
          }
          std::vector<const Value *> args;
          for (int i = 0; i < e.arity; ++i) {
            LANG_TRY(x, eval_expr(e.args[i]));
            args.push_back(x);
          }
          return Interpreter(program, arena_).eval_call(name->name.value, args);
        } else {
          return error(UnimplementedError{.span = e.func->span});
        }
      },
      [&](const MakeRefExpr &e) -> R {
        LANG_TRY(value, eval_expr(*e.value));
        Value *cell = arena_->alloc<Value>(*value);
        return arena_->alloc<Value>(RefValue{.data = cell});
      },
      [&](const DerefExpr &e) -> R {
        LANG_TRY(ref, eval_expr(*e.ref));
        if (auto r = ref->as<RefValue>()) {
          return r->data;
        } else {
          return error(RuntimeTypeError{.span = e.ref->span});
        }
      },
      [&](auto &&e) -> R {
        return error(
            UnknownExprError{.span = expr.span, .expr_typename = type_name(e)});
      });
}

EvalResult<const Value *> Interpreter::eval_binop(const Expr &expr) {
  using R = EvalResult<const Value *>;
  auto &e = std::get<BinExpr>(expr.v);
  LANG_TRY(lhs, eval_expr(*e.lhs));
  LANG_TRY(rhs, eval_expr(*e.rhs));
  return match2(
      lhs->v, rhs->v,
      [&](const IntValue &x, const IntValue &y) -> R {
        int result;
        switch (e.op) {
        case BinOp::Add:
          result = x.value + y.value;
          break;
        case BinOp::Sub:
          result = x.value - y.value;
          break;
        case BinOp::Div:
          if (y.value == 0)
            return error(DivByZeroError{.span = expr.span});
          result = x.value / y.value;
          break;
        case BinOp::Mul:
          result = x.value * y.value;
          break;
        case BinOp::Shr:
          // TODO: handle negative shifts?
          result = x.value >> y.value;
          break;
        case BinOp::Shl:
          result = x.value << y.value;
          break;
        case BinOp::Mod:
          result = x.value % y.value;
          break;
        case BinOp::Eq:
          result = x.value == y.value;
          break;
        case BinOp::Ne:
          result = x.value != y.value;
          break;
        case BinOp::Lt:
          result = x.value < y.value;
          break;
        case BinOp::Gt:
          result = x.value > y.value;
          break;
        case BinOp::Le:
          result = x.value <= y.value;
          break;
        case BinOp::Ge:
          result = x.value >= y.value;
          break;
        case BinOp::And:
          result = x.value && y.value;
          break;
        case BinOp::Or:
          result = x.value || y.value;
          break;
        case BinOp::Xor:
          // LOGICAL xor
          result = (!!x.value) ^ (!!y.value);
          break;
        default:
          return error(UnimplementedError{.span = expr.span});
        }
        return arena_->alloc<Value>(IntValue{result});
      },
      [&](auto &&lhs, auto &&rhs) -> R {
        return error(RuntimeTypeError{.span = expr.span});
      });
}

EvalResult<const Value *> Interpreter::eval_unop(const Expr &expr) {
  using R = EvalResult<const Value *>;
  auto &e = std::get<UnExpr>(expr.v);
  LANG_TRY(x, eval_expr(*e.expr));
  return match(
      x->v,
      [&](const IntValue &x) -> R {
        int result;
        switch (e.op) {
        case UnOp::Neg:
          result = -x.value;
          break;
        case UnOp::Not:
          result = !x.value;
          break;
        case UnOp::Complement:
          result = ~x.value;
          break;
        default:
          return error(UnimplementedError{.span = expr.span});
        }
        return arena_->alloc<Value>(IntValue{result});
      },
      [&](auto &&e) -> R {
        return error(RuntimeTypeError{.span = expr.span});
      });
}

EvalResult<const Value *>
Interpreter::eval_call(std::string_view func,
                       const std::vector<const Value *> args) {
  // Bind arguments and eval body
  ctx_.push();
  auto f = funcs_[func];
  for (int i = 0; i < args.size(); ++i) {
    ctx_.bind(f->params[i].name.value, args[i]);
  }
  auto r = eval_stmt_block(f->body);
  ctx_.pop();
  if (!r)
    return std::move(r).propagate();
  if (!r.value())
    return arena_->alloc<Value>(TupleValue{.fields = nullptr, .len = 0});
  return r.value().value();
}

EvalResult<std::optional<const Value *>>
Interpreter::eval_stmt(const Stmt &stmt) {
  using S = EvalResult<std::optional<const Value *>>;
  return match(
      stmt.v,
      [&](const AssignStmt &s) -> S {
        LANG_TRY(rhs, eval_expr(*s.rhs));
        LANG_TRY(r, bind(*s.lhs, rhs));
        return S{std::nullopt};
      },
      [&](const StoreStmt &s) -> S {
        LANG_TRY(src, eval_expr(*s.src));
        if (auto index_expr = s.dst->as<IndexExpr>()) {
          // Compute index to store
          LANG_TRY(index, eval_expr(*index_expr->index));
          auto i = index->as<IntValue>();
          if (!i)
            return error(RuntimeTypeError{.span = index_expr->index->span});
          // Get dst
          LANG_TRY(dst, eval_expr(*index_expr->array));
          auto d = dst->as<ArrayValue>();
          if (!d)
            return error(RuntimeTypeError{.span = index_expr->array->span});
          // Bounds check
          if (i->value < 0 || i->value >= d->len)
            return error(OutOfBoundsError{.span = index_expr->index->span,
                                          .field = i->value,
                                          .len = d->len});
          d->array[i->value] = *src;
          return S{std::nullopt};
        }
        // Must be a reference
        LANG_TRY(dst, eval_expr(*s.dst));
        if (auto d = dst->as<RefValue>()) {
          *d->data = *src;
          return S{std::nullopt};
        } else {
          return error(RuntimeTypeError{.span = s.dst->span});
        }
      },
      [&](const ReturnStmt &s) -> S {
        // TODO: consider normalizing "return;" -> "return ();" when
        // parsing
        if (s.value) {
          LANG_TRY(retval, eval_expr(**s.value));
          return S{retval};
        }
        return S{arena_->alloc<Value>(TupleValue{.fields = nullptr, .len = 0})};
      },
      [&](const IfStmt &s) -> S {
        LANG_TRY(cond, eval_expr(*s.cond));
        auto c = cond->as<IntValue>();
        if (!c)
          return error(RuntimeTypeError{.span = s.cond->span});
        const auto &branch = c->value ? s.then_block : s.else_block;
        LANG_TRY(r, eval_stmt_block(branch));
        return r;
      },
      [&](const WhileStmt &s) -> S {
        bool loop = false;
        do {
          LANG_TRY(cond, eval_expr(*s.cond));
          auto c = cond->as<IntValue>();
          if (!c)
            return error(RuntimeTypeError{.span = s.cond->span});
          loop = static_cast<bool>(c->value);
          if (loop) {
            LANG_TRY(r, eval_stmt_block(s.body));
            // r.value != nullopt when a return statement has been
            // evaluated
            if (r)
              return r;
          }
        } while (loop);
        return S{std::nullopt};
      });
}

EvalResult<std::optional<const Value *>>
Interpreter::eval_stmt_block(const StmtBlock &stmts) {
  ctx_.push();
  for (int i = 0; i < stmts.len; ++i) {
    LANG_TRY(r, eval_stmt(stmts.stmts[i]));
    if (r) {
      ctx_.pop();
      return r;
    }
  }
  ctx_.pop();
  return EvalResult<std::optional<const Value *>>{std::nullopt};
}

EvalResult<std::monostate> Interpreter::bind(const Pattern &pattern,
                                             const Value *rvalue) {
  using S = EvalResult<std::monostate>;
  return match2(
      pattern.v, rvalue->v,
      [&](const Wildcard &p, auto &&v) -> S { return std::monostate{}; },
      [&](const Id &p, auto &&v) -> S {
        ctx_.bind(p.value, rvalue);
        return std::monostate{};
      },
      [&](const TuplePattern &p, const TupleValue &v) -> S {
        if (p.len != v.len) {
          return error(ArityMismatchError{
              .span = pattern.span, .expected = p.len, .found = v.len});
        }
        for (int i = 0; i < p.len; ++i) {
          LANG_TRY(r, bind(p.fields[i], &v.fields[i]));
        }
        return std::monostate{};
      },
      [&](auto &&p, auto &&x) -> S {
        return error(PatternMatchError{
            .span = pattern.span,
            .pattern_typename = type_name(p),
            .value_typename = type_name(x),
        });
      });
}

} // namespace interpret

} // namespace lang