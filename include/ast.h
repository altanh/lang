#pragma once

#include <cassert>
#include <optional>
#include <ostream>
#include <variant>

#include "arena.h"
#include "lex.h"
#include "util.h"

namespace lang {

enum struct BinOp {
  Add = 0,
  Sub,
  Div,
  Mul,
  Shr,
  Shl,
  Mod,
  Eq,
  Ne,
  Lt,
  Gt,
  Le,
  Ge,
  And,
  Or,
  Xor
};

enum struct UnOp {
  Neg = 0,
  Not,
  Complement,
};

struct Id {
  const char *value;
};

LANG_REGISTER_TYPENAME(Id);

struct Expr;

struct IntExpr {
  int value;
};

struct VarExpr {
  Id name;
};

struct BinExpr {
  Expr *lhs;
  Expr *rhs;
  BinOp op;
};

struct UnExpr {
  Expr *expr;
  UnOp op;
};

struct TupleExpr {
  Expr *fields;
  int len;
};

struct ArrayExpr {
  Expr *array;
  union {
    Expr *expr;
    int value;
  } len;
  bool fill;

  bool is_empty() const { return !array; }
};

struct IfExpr {
  Expr *cond;
  Expr *then;
  Expr *else_;
};

struct IndexExpr {
  Expr *array;
  Expr *index;
};

struct ProjectExpr {
  Expr *tuple;
  int field;
};

struct CallExpr {
  Expr *func;
  Expr *args;
  int arity;
};

struct MakeRefExpr {
  Expr *value;
};

struct DerefExpr {
  Expr *ref;
};

LANG_REGISTER_TYPENAME(IntExpr)
LANG_REGISTER_TYPENAME(VarExpr)
LANG_REGISTER_TYPENAME(BinExpr)
LANG_REGISTER_TYPENAME(UnExpr)
LANG_REGISTER_TYPENAME(TupleExpr)
LANG_REGISTER_TYPENAME(ArrayExpr)
LANG_REGISTER_TYPENAME(IfExpr)
LANG_REGISTER_TYPENAME(IndexExpr)
LANG_REGISTER_TYPENAME(ProjectExpr)
LANG_REGISTER_TYPENAME(CallExpr)
LANG_REGISTER_TYPENAME(MakeRefExpr)
LANG_REGISTER_TYPENAME(DerefExpr)

struct Expr {
  std::variant<IntExpr, VarExpr, BinExpr, UnExpr, TupleExpr, ArrayExpr, IfExpr,
               IndexExpr, ProjectExpr, CallExpr, MakeRefExpr, DerefExpr>
      v;
  std::optional<SourceSpan> span;

  template <typename T> constexpr T *as() {
    return std::get_if<std::decay_t<T>>(&v);
  }

  template <typename T> constexpr const T *as() const {
    return std::get_if<std::decay_t<T>>(&v);
  }

  Expr *deepcopy(std::shared_ptr<Arena> arena) const {
    return match(
        v, [&](const IntExpr &e) { return arena->alloc<Expr>(e); },
        [&](const VarExpr &e) {
          return arena->alloc<Expr>(
              VarExpr{.name = {.value = arena->intern(e.name.value)}});
        },
        [&](auto &&e) -> Expr * {
          assert(false && "deep copy not implemented");
          return nullptr;
        });
  }
};

// Types

struct Type;

struct IntType {};

struct RefType {
  Type *inner;
};

struct ArrayType {
  Type *inner;
};

struct TupleType {
  Type *fields;
  int len;
};

struct FuncType {
  Type *params;
  int arity;
  Type *ret;
};

LANG_REGISTER_TYPENAME(IntType)
LANG_REGISTER_TYPENAME(RefType)
LANG_REGISTER_TYPENAME(ArrayType)
LANG_REGISTER_TYPENAME(TupleType)
LANG_REGISTER_TYPENAME(FuncType)

struct Type {
  std::variant<IntType, RefType, ArrayType, TupleType, FuncType> v;
  std::optional<SourceSpan> span;

  template <typename T> constexpr T *as() {
    return std::get_if<std::decay_t<T>>(&v);
  }

  template <typename T> constexpr const T *as() const {
    return std::get_if<std::decay_t<T>>(&v);
  }
};

inline bool operator==(const Type &lhs, const Type &rhs) {
  return match2(
      lhs.v, rhs.v, [&](const IntType &l, const IntType &r) { return true; },
      [&](const RefType &l, const RefType &r) {
        return (*l.inner) == (*r.inner);
      },
      [&](const ArrayType &l, const ArrayType &r) {
        return (*l.inner) == (*r.inner);
      },
      [&](const TupleType &l, const TupleType &r) {
        if (l.len != r.len)
          return false;
        for (int i = 0; i < l.len; ++i) {
          if (l.fields[i] != r.fields[i])
            return false;
        }
        return true;
      },
      [&](const FuncType &l, const FuncType &r) {
        if (l.arity != r.arity)
          return false;
        if (*l.ret != *r.ret)
          return false;
        for (int i = 0; i < l.arity; ++i) {
          if (l.params[i] != r.params[i])
            return false;
        }
        return true;
      },
      [&](auto &&l, auto &&r) { return false; });
}

inline bool operator!=(const Type &lhs, const Type &rhs) {
  return !(lhs == rhs);
}

// Stmts

struct Pattern;
struct Wildcard {};
struct TuplePattern {
  Pattern *fields;
  int len;
};

LANG_REGISTER_TYPENAME(Wildcard)
LANG_REGISTER_TYPENAME(TuplePattern)

struct Pattern {
  std::variant<Id, Wildcard, TuplePattern> v;
  std::optional<SourceSpan> span;

  template <typename T> constexpr T *as() {
    return std::get_if<std::decay_t<T>>(&v);
  }

  template <typename T> constexpr const T *as() const {
    return std::get_if<std::decay_t<T>>(&v);
  }
};

struct Stmt;
struct StmtBlock {
  Stmt *stmts;
  int len;
};

struct AssignStmt {
  Pattern *lhs;
  std::optional<Type *> annot;
  Expr *rhs;
};

struct StoreStmt {
  Expr *dst;
  Expr *src;
};

struct ReturnStmt {
  std::optional<Expr *> value;
};

struct IfStmt {
  Expr *cond;
  StmtBlock then_block;
  StmtBlock else_block;
};

struct WhileStmt {
  Expr *cond;
  StmtBlock body;
};

LANG_REGISTER_TYPENAME(AssignStmt)
LANG_REGISTER_TYPENAME(StoreStmt)
LANG_REGISTER_TYPENAME(ReturnStmt)
LANG_REGISTER_TYPENAME(IfStmt)
LANG_REGISTER_TYPENAME(WhileStmt)

struct Stmt {
  std::variant<AssignStmt, StoreStmt, ReturnStmt, IfStmt, WhileStmt> v;
  std::optional<SourceSpan> span;

  template <typename T> constexpr T *as() {
    return std::get_if<std::decay_t<T>>(&v);
  }

  template <typename T> constexpr const T *as() const {
    return std::get_if<std::decay_t<T>>(&v);
  }
};

// Function

struct Param {
  Id name;
  Type *annot;
  std::optional<SourceSpan> span;
};

struct Function {
  Id name;
  Param *params;
  int arity;
  Type *ret_annot;
  StmtBlock body;
  std::optional<SourceSpan> span;
};

struct Program {
  std::shared_ptr<Arena> arena;
  std::vector<Function> functions;
};

void print(std::ostream &os, const Expr &expr, int indent = 0);
void print(std::ostream &os, const Type &type);
void print(std::ostream &os, const Pattern &lv);
void print(std::ostream &os, const Stmt &stmt, int indent = 0);
void print(std::ostream &os, const StmtBlock &block, int indent = 0);
void print(std::ostream &os, const Function &fn, int indent = 0);

} // namespace lang