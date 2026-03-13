#include <cassert>
#include <error.h>
#include <variant>

#include "ast.h"
#include "parse.h"
#include "typecheck.h"
#include "util.h"

namespace lang {
namespace typecheck {

TypingResult<const Type *> TypeChecker::synthesize(const Expr *expr) {
  using R = TypingResult<const Type *>;
  if (types_.contains(expr)) {
    return types_[expr];
  }
  auto type = match(
      expr->v,
      [&](const VarExpr &e) -> R {
        auto annot = ctx_.lookup(e.name.value);
        assert(annot && "unbound variable");
        return *annot;
      },
      [&](const IntExpr &e) -> R { return int_type_; },
      [&](const BinExpr &e) -> R {
        LANG_UNWRAP(check(e.lhs, int_type_));
        LANG_UNWRAP(check(e.rhs, int_type_));
        return int_type_;
      },
      [&](const UnExpr &e) -> R {
        LANG_UNWRAP(check(e.expr, int_type_));
        return int_type_;
      },
      [&](const TupleExpr &e) -> R {
        auto fields = arena_->alloc_array<Type>(e.len);
        for (int i = 0; i < e.len; ++i) {
          LANG_TRY(f_ty, synthesize(&e.fields[i]));
          if (!f_ty)
            return nullptr;
          fields[i] = *f_ty;
        }
        return arena_->alloc<Type>(
            TupleType{.fields = fields.data(), .len = e.len});
      },
      [&](const ArrayExpr &e) -> R {
        // The empty array can have any inner type, so we can't
        // synthesize a single one here.
        if (e.is_empty()) {
          return nullptr;
        }
        if (e.fill) {
          LANG_TRY(inner_ty, synthesize(e.array));
          LANG_UNWRAP(check(e.len.expr, int_type_));
          return arena_->alloc<Type>(
              ArrayType{.inner = arena_->alloc<Type>(*inner_ty)});
        }
        const Type *inner_type = nullptr;
        // Get first synthesizable type
        for (int i = 0; i < e.len.value; ++i) {
          LANG_TRY(r, synthesize(&e.array[i]));
          inner_type = r;
          if (inner_type) {
            break;
          }
        }
        if (!inner_type)
          return nullptr;
        for (int i = 0; i < e.len.value; ++i) {
          LANG_UNWRAP(check(&e.array[i], inner_type));
        }
        return arena_->alloc<Type>(
            ArrayType{.inner = arena_->alloc<Type>(*inner_type)});
      },
      [&](const IfExpr &e) -> R {
        LANG_UNWRAP(check(e.cond, int_type_));
        LANG_TRY(then_ty, synthesize(e.then));
        LANG_TRY(else_ty, synthesize(e.else_));
        if (then_ty) {
          LANG_UNWRAP(check(e.else_, then_ty));
          return then_ty;
        }
        if (else_ty) {
          LANG_UNWRAP(check(e.then, else_ty));
          return else_ty;
        }
        return nullptr;
      },
      [&](const IndexExpr &e) -> R {
        LANG_TRY(array_ty, expect<ArrayType>(e.array));
        LANG_UNWRAP(check(e.index, int_type_));
        return array_ty.inner;
      },
      [&](const ProjectExpr &e) -> R {
        LANG_TRY(tuple_ty, expect<TupleType>(e.tuple));
        int len = tuple_ty.len;
        if (e.field < 0 || e.field >= len)
          return error(TupleOutOfBoundsError{
              .span = expr->span, .field = e.field, .len = len});
        return &tuple_ty.fields[e.field];
      },
      [&](const CallExpr &e) -> R {
        LANG_TRY(func_ty, expect<FuncType>(e.func));
        if (func_ty.arity != e.arity)
          return R::error(ArityMismatchError{
              .span = expr->span, .expected = func_ty.arity, .found = e.arity});
        for (int i = 0; i < e.arity; ++i) {
          LANG_UNWRAP(check(&e.args[i], &func_ty.params[i]));
        }
        return func_ty.ret;
      },
      [&](const MakeRefExpr &e) -> R {
        LANG_TRY(inner_ty, synthesize(e.value));
        return arena_->alloc<Type>(
            RefType{.inner = arena_->alloc<Type>(*inner_ty)});
      },
      [&](const DerefExpr &e) -> R {
        LANG_TRY(ref_ty, expect<RefType>(e.ref));
        return ref_ty.inner;
      },
      [&](auto &&e) -> R { return nullptr; });
  if (!type)
    return std::move(type).propagate();
  types_[expr] = *type;
  return type;
}

template <typename T> TypingResult<T> TypeChecker::expect(const Expr *expr) {
  LANG_TRY(ty, synthesize(expr));
  auto t = ty->as<T>();
  if (!t)
    return TypingResult<T>::error(ExpectedTypeError{
        .span = expr->span, .expected_typename = type_name<T>(), .found = ty});
  return *t;
}

TypingResult<std::monostate> TypeChecker::check(const Expr *expr,
                                                const Type *type) {
  using R = TypingResult<std::monostate>;
  return match(
      expr->v,
      [&](const ArrayExpr &e) -> R {
        auto array_ty = type->as<ArrayType>();
        if (!array_ty)
          return R::error(
              ExpectedTypeError{.span = expr->span,
                                .expected_typename = type_name<ArrayType>(),
                                .found = type});
        if (e.is_empty()) {
          return std::monostate{};
        }
        // Try to synthesize
        LANG_TRY(synthesized, synthesize(expr));
        if (!synthesized) {
          if (e.fill) {
            LANG_UNWRAP(check(e.len.expr, int_type_));
            return check(e.array, array_ty->inner);
          }
          // Check elements recursively
          for (int i = 0; i < e.len.value; ++i) {
            LANG_UNWRAP(check(&e.array[i], array_ty->inner));
          }
          return std::monostate{};
        }
        return check_eq(synthesized, type, expr->span);
      },
      [&](auto &&e) -> R {
        LANG_TRY(synthesized, synthesize(expr));
        return check_eq(synthesized, type, expr->span);
      });
}

TypingResult<std::monostate>
TypeChecker::check_eq(const Type *found, const Type *expected,
                      std::optional<SourceSpan> span) {
  if (*found != *expected)
    return TypingResult<std::monostate>::error(MismatchedTypeError{
        .span = span, .expected = expected, .found = found});
  return std::monostate{};
}

TypingResult<std::monostate> TypeChecker::check_stmt(const Stmt *stmt) {
  using R = TypingResult<std::monostate>;
  return match(
      stmt->v,
      [&](const AssignStmt &s) -> R {
        const Type *annot = s.annot ? *s.annot : nullptr;
        return bind(s.lhs, s.rhs, annot);
      },
      [&](const StoreStmt &s) -> R {
        LANG_TRY(dst_ty, synthesize(s.dst));
        if (const IndexExpr *index_expr = s.dst->as<IndexExpr>()) {
          return check(s.src, dst_ty);
        }
        auto ref_ty = dst_ty->as<RefType>();
        if (!ref_ty)
          return error(
              ExpectedTypeError{.span = s.dst->span,
                                .expected_typename = type_name<RefType>(),
                                .found = dst_ty});
        return check(s.src, ref_ty->inner);
      },
      [&](const ReturnStmt &s) -> R {
        auto func_ty = ctx_.lookup(current_function);
        if (!func_ty) {
          return error(MissingFunctionContextError{.stmt = stmt});
        }
        auto ret_ty = (*func_ty)->as<FuncType>()->ret;
        if (!s.value) {
          return check_eq(unit_type_, ret_ty, stmt->span);
        }
        return check(*s.value, ret_ty);
      },
      [&](const IfStmt &s) -> R {
        LANG_UNWRAP(check(s.cond, int_type_));
        LANG_UNWRAP(check_stmt_block<true>(s.then_block));
        LANG_UNWRAP(check_stmt_block<true>(s.else_block));
        return std::monostate{};
      },
      [&](const WhileStmt &s) -> R {
        LANG_UNWRAP(check(s.cond, int_type_));
        LANG_UNWRAP(check_stmt_block<true>(s.body));
        return std::monostate{};
      });
}

template <bool new_ctx>
TypingResult<std::monostate>
TypeChecker::check_stmt_block(const StmtBlock &block) {
  if constexpr (new_ctx) {
    ctx_.push();
  }
  for (int i = 0; i < block.len; ++i) {
    LANG_UNWRAP(check_stmt(&block.stmts[i]));
  }
  if constexpr (new_ctx) {
    ctx_.pop();
  }
  return std::monostate{};
}

TypingResult<std::monostate> TypeChecker::check_program(const Program &prog) {
  // Bind function types
  for (auto &func : prog.functions) {
    auto params = arena_->alloc_array<Type>(func.arity);
    for (int i = 0; i < func.arity; ++i) {
      params[i] = *func.params[i].annot;
    }
    auto func_ty = arena_->alloc<Type>(FuncType{
        .params = params.data(), .arity = func.arity, .ret = func.ret_annot});
    ctx_.bind(func.name.value, func_ty);
  }

  // Check each function
  for (auto &func : prog.functions) {
    ctx_.push();
    // Bind self
    ctx_.bind(current_function, *ctx_.lookup(func.name.value));
    // Bind parameters
    for (int i = 0; i < func.arity; ++i) {
      ctx_.bind(func.params[i].name.value, func.params[i].annot);
    }
    // Check body
    LANG_UNWRAP(check_stmt_block<false>(func.body));
    ctx_.pop();
  }

  return std::monostate{};
}

TypingResult<std::monostate>
TypeChecker::bind(const Pattern *pattern, const Expr *expr, const Type *annot) {
  using R = TypingResult<std::monostate>;
  return match2(
      pattern->v, expr->v,
      [&](const Wildcard &p, auto &&e) -> R {
        if (annot) {
          return check(expr, annot);
        }
        return std::monostate{};
      },
      [&](const Id &p, auto &&e) -> R {
        if (auto bound_ty = ctx_.lookup(p.value)) {
          if (annot) {
            // Check annotation against previous type
            LANG_UNWRAP(check_eq(annot, *bound_ty, pattern->span));
          }
          // Check bound expression against previous type
          return check(expr, *bound_ty);
        }
        // No previous binding
        if (annot) {
          // Use annotation, and check against expression
          ctx_.bind(p.value, annot);
          return check(expr, annot);
        }
        // Otherwise, synthesize
        LANG_TRY(synthesized, synthesize(expr));
        if (!synthesized)
          return error(SynthesisError{.span = expr->span});
        ctx_.bind(p.value, synthesized);
        return std::monostate{};
      },
      [&](const TuplePattern &p, const TupleExpr &e) -> R {
        if (p.len != e.len) {
          return error(ArityMismatchError{
              .span = pattern->span, .expected = p.len, .found = e.len});
        }
        if (annot) {
          auto annot_tuple_ty = annot->as<TupleType>();
          if (!annot_tuple_ty)
            return error(
                AnnotationMatchError{.annot = annot, .pattern = pattern});
          if (annot_tuple_ty->len != p.len)
            return error(ArityMismatchError{.span = pattern->span,
                                            .expected = annot_tuple_ty->len,
                                            .found = p.len});
          for (int i = 0; i < p.len; ++i) {
            LANG_UNWRAP(
                bind(&p.fields[i], &e.fields[i], &annot_tuple_ty->fields[i]));
          }
        } else {
          for (int i = 0; i < p.len; ++i) {
            LANG_UNWRAP(bind(&p.fields[i], &e.fields[i], nullptr));
          }
        }
        return std::monostate{};
      },
      [&](auto &&p, auto &&v) -> R {
        return error(PatternMatchError{.span = pattern->span,
                                       .pattern_typename = type_name(p),
                                       .value_typename = type_name(v)});
      });
}

} // namespace typecheck
} // namespace lang