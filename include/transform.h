#pragma once

#include <memory>

#include "arena.h"
#include "ast.h"
#include "util.h"

namespace lang {

template <typename Derived> struct Transformer {
  Transformer(std::shared_ptr<Arena> arena) : arena(arena) {}

  Expr *dispatch_expr(const Expr *expr) {
    Expr *result = match(expr->v, [this](const auto &e) {
      return static_cast<Derived *>(this)->transform(e);
    });
    return static_cast<Derived *>(this)->post_transform(result);
  }
  Expr *operator()(const Expr *expr) { return dispatch_expr(expr); }

  Expr *post_transform_expr(Expr *expr) { return expr; }

  Expr *transform(const VarExpr &e) {
    return arena->alloc<Expr>(VarExpr{Id{arena->intern(e.name.value)}});
  }

  Expr *transform(const IntExpr &e) { return arena->alloc<Expr>(e); }

  Expr *transform(const BinExpr &e) {
    auto lhs = transformer(dispatch_expr(e.lhs));
    auto rhs = transformer(dispatch_expr(e.rhs));
    return arena->alloc<Expr>(BinExpr{.lhs = lhs, .rhs = rhs, .op = e.op});
  }

  Expr *transform(const UnExpr &e) {
    auto inner = transformer(dispatch_expr(e.expr));
    return arena->alloc<Expr>(UnExpr{.expr = inner, .op = e.op});
  }

  Expr *transform(const TupleExpr &e) {
    auto fields = arena->alloc_array<Expr>(e.len);
    for (int i = 0; i < e.len; ++i) {
      fields[i] = *transformer(dispatch_expr(&e.fields[i]));
    }
    return arena->alloc<Expr>(TupleExpr{.fields = fields.data(), .len = e.len});
  }

  Expr *transform(const ArrayExpr &e) {
    if (e.fill) {
      auto fill_expr = transformer(dispatch_expr(e.array));
      auto len_expr = transformer(dispatch_expr(e.len.expr));
      return arena->alloc<Expr>(ArrayExpr{
          .array = fill_expr, .len = {.expr = len_expr}, .fill = true});
    }
    int len = e.len.value;
    auto array = arena->alloc_array<Expr>(len);
    for (int i = 0; i < len; ++i) {
      array[i] = *transformer(dispatch_expr(&e.array[i]));
    }
    return arena->alloc<Expr>(
        ArrayExpr{.array = array.data(), .len = {.value = len}, .fill = false});
  }

  Expr *transform(const IfExpr &e) {
    auto cond = transformer(dispatch_expr(e.cond));
    auto then = transformer(dispatch_expr(e.then));
    auto else_ = transformer(dispatch_expr(e.else_));
    return arena->alloc<Expr>(
        IfExpr{.cond = cond, .then = then, .else_ = else_});
  }

  Expr *transform(const IndexExpr &e) {
    auto array = transformer(dispatch_expr(e.array));
    auto index = transformer(dispatch_expr(e.index));
    return arena->alloc<Expr>(IndexExpr{array, index});
  }

  Expr *transform(const ProjectExpr &e) {
    auto tuple = transformer(dispatch_expr(e.tuple));
    return arena->alloc<Expr>(TupleExpr{tuple, e.field});
  }

  Expr *transform(const CallExpr &e) {
    auto func = transformer(dispatch_expr(e.func));
    if (e.arity == 0)
      return arena->alloc<Expr>(CallExpr{func, nullptr, 0});
    auto args = arena->alloc_array<Expr>(e.arity);
    for (int i = 0; i < e.arity; ++i) {
      args[i] = *transformer(dispatch_expr(&e.args[i]));
    }
    return arena->alloc<Expr>(CallExpr{func, args.data(), e.arity});
  }

  Expr *transform(const MakeRefExpr &e) {
    auto value = transformer(dispatch_expr(e.value));
    return arena->alloc<Expr>(MakeRefExpr{value});
  }

  Expr *transform(const DerefExpr &e) {
    auto ref = transformer(dispatch_expr(e.ref));
    return arena->alloc<Expr>(DerefExpr{ref});
  }

  Pattern *dispatch_pattern(const Pattern *pattern) {
    return match(pattern->v, [this](const auto &p) {
      return static_cast<Derived *>(this)->transform(p);
    });
  }
  Pattern *operator()(const Pattern *pattern) {
    return dispatch_pattern(pattern);
  }

  // TODO: this might bite me if I ever use Id in a different AST node
  Pattern *transform(const Id &e) {
    return arena->alloc<Pattern>(Id{arena->intern(e.value)});
  }

  Pattern *transform(const Wildcard &e) {
    return arena->alloc<Pattern>(Wildcard{});
  }

  Pattern *transform(const TuplePattern &e) {
    if (e.len == 0)
      return arena->alloc<Pattern>(TuplePattern{nullptr, 0});
    auto fields = arena->alloc_array<Pattern>(e.len);
    for (int i = 0; i < e.len; ++i) {
      fields[i] = *dispatch_pattern(&e.fields[i]);
    }
    return arena->alloc<Pattern>(TuplePattern{fields.data(), e.len});
  }

  Type *dispatch_type(const Type *type) {
    return match(type->v, [this](const auto &e) {
      return static_cast<Derived *>(this)->transform(e);
    });
  }
  Type *operator()(const Type *type) { return dispatch_type(type); }

  Type *transform(const IntType &t) { return arena->alloc<Type>(IntType{}); }

  Type *transform(const RefType &t) {
    auto inner = dispatch_type(t.inner);
    return arena->alloc<Type>(RefType{inner});
  }

  Type *transform(const ArrayType &t) {
    auto inner = dispatch_type(t.inner);
    return arena->alloc<Type>(ArrayType{inner});
  }

  Type *transform(const TupleType &t) {
    if (t.len == 0)
      return arena->alloc<Type>(TupleType{nullptr, 0});
    auto fields = arena->alloc_array<Type>(t.len);
    for (int i = 0; i < t.len; ++i) {
      fields[i] = *dispatch_type(&t.fields[i]);
    }
    return arena->alloc<Type>(TupleType{fields.data(), t.len});
  }

  Type *transform(const FuncType &t) {
    auto ret = dispatch_type(t.ret);
    if (t.arity == 0)
      return arena->alloc<Type>(FuncType{nullptr, 0, ret});
    auto params = arena->alloc_array<Type>(t.arity);
    for (int i = 0; i < t.arity; ++i) {
      params[i] = *dispatch_type(&t.params[i]);
    }
    return arena->alloc<Type>(FuncType{params.data(), t.arity, ret});
  }

  Stmt *dispatch_stmt(const Stmt *stmt) {
    return match(stmt->v, [this](const auto &e) {
      static_cast<Derived *>(this)->transform(e);
    });
  }

  StmtBlock dispatch_block(const StmtBlock &block) {
    return static_cast<Derived *>(this)->transform(block);
  }

  Stmt *operator()(const Stmt *stmt) { return dispatch_stmt(stmt); }
  StmtBlock operator()(const StmtBlock &block) { return dispatch_block(block); }

  StmtBlock transform(const StmtBlock &block) {
    if (block.len == 0)
      return StmtBlock{nullptr, 0};
    auto stmts = arena->alloc_array<Stmt>(block.len);
    for (int i = 0; i < block.len; ++i) {
      stmts[i] = *dispatch_stmt(&block.stmts[i]);
    }
    return StmtBlock{stmts.data(), block.len};
  }

  Stmt *transform(const AssignStmt &e) {
    auto lhs = dispatch_pattern(e.lhs);
    auto rhs = dispatch_expr(e.rhs);
    std::optional<Type *> annot = std::nullopt;
    if (e.annot) {
      annot = dispatch_type(*e.annot);
    }
    return arena->alloc<Stmt>(AssignStmt{lhs, annot, rhs});
  }

  Stmt *transform(const StoreStmt &e) {
    auto dst = dispatch_expr(e.dst);
    auto src = dispatch_expr(e.src);
    return arena->alloc<Stmt>(StoreStmt{dst, src});
  }

  Stmt *transform(const ReturnStmt &e) {
    std::optional<Expr *> value = std::nullopt;
    if (e.value) {
      value = dispatch_expr(*e.value);
    }
    return arena->alloc<Stmt>(ReturnStmt{value});
  }

  Stmt *transform(const IfStmt &e) {
    auto cond = dispatch_expr(e.cond);
    auto then_block = dispatch_block(e.then_block);
    auto else_block = dispatch_block(e.else_block);
    return arena->alloc<Stmt>(IfStmt{cond, then_block, else_block});
  }

  Stmt *transform(const WhileStmt &e) {
    auto cond = dispatch_expr(arena)(e.cond);
    auto body = dispatch_block(e.body);
    return arena->alloc<Stmt>(WhileStmt{cond, body});
  }

  std::shared_ptr<Arena> arena;
};

struct IdentityTransformer : public Transformer<IdentityTransformer> {};

} // namespace lang