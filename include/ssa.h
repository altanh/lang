#pragma once

#include <format>
#include <memory>
#include <vector>

#include "arena.h"
#include "ast.h"
#include "parse.h"
#include "transform.h"

namespace lang {
namespace ssa {

// A program P is in A-normal form when every expression in P has only *values*
// as subexpressions. A value is a variable or a literal (constant).
class ANFTransformer : public Transformer<ANFTransformer> {
public:
  ANFTransformer(std::shared_ptr<Arena> arena, int counter)
      : Transformer<ANFTransformer>(arena), bindings_(), counter_(counter) {}

private:
  Expr *post_transform_expr(Expr *expr) {
    if (expr->as<VarExpr>() || expr->as<IntExpr>())
      return expr;
    Id var = fresh_var();
    bindings_.push_back(
        arena->alloc<Stmt>(AssignStmt{.lhs = arena->alloc<Pattern>(var),
                                      .annot = std::nullopt,
                                      .rhs = expr}));
    return arena->alloc<Expr>(VarExpr{.name = var});
  }

  StmtBlock transform(const StmtBlock &block) {
    // Transform each statement, splice in bindings before appending.
  }

  Id fresh_var() {
    auto name = std::format("_x{}", counter_++);
    return Id{arena->intern(name)};
  }

  std::vector<Stmt *> bindings_;
  int counter_;
};

} // namespace ssa
} // namespace lang