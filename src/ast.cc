#include "ast.h"
#include <string>
#include <type_traits>

namespace lang {

namespace {

const char *binop_str(BinOp op) {
  switch (op) {
  case BinOp::Add:
    return "+";
  case BinOp::Sub:
    return "-";
  case BinOp::Div:
    return "/";
  case BinOp::Mul:
    return "*";
  case BinOp::Shr:
    return ">>";
  case BinOp::Shl:
    return "<<";
  case BinOp::Mod:
    return "%";
  case BinOp::Eq:
    return "==";
  case BinOp::Ne:
    return "!=";
  case BinOp::Lt:
    return "<";
  case BinOp::Gt:
    return ">";
  case BinOp::Le:
    return "<=";
  case BinOp::Ge:
    return ">=";
  case BinOp::And:
    return "and";
  case BinOp::Or:
    return "or";
  case BinOp::Xor:
    return "xor";
  }
  return "?";
}

const char *unop_str(UnOp op) {
  switch (op) {
  case UnOp::Neg:
    return "-";
  case UnOp::Not:
    return "not";
  case UnOp::Complement:
    return "~";
  }
  return "?";
}

std::string ind(int indent) { return std::string(indent * 2, ' '); }

} // namespace

void print(std::ostream &os, const Type &type) {
  std::visit(
      [&](auto &&t) {
        using T = std::decay_t<decltype(t)>;
        if constexpr (std::is_same_v<T, IntType>) {
          os << "int";
        } else if constexpr (std::is_same_v<T, RefType>) {
          os << "ref<";
          print(os, *t.inner);
          os << ">";
        } else if constexpr (std::is_same_v<T, TupleType>) {
          os << "(";
          for (int i = 0; i < t.len; ++i) {
            if (i)
              os << ", ";
            print(os, t.fields[i]);
          }
          os << ")";
        } else if constexpr (std::is_same_v<T, ArrayType>) {
          os << "[";
          print(os, *t.inner);
          os << "]";
        } else if constexpr (std::is_same_v<T, FuncType>) {
          os << "(";
          for (int i = 0; i < t.arity; ++i) {
            if (i)
              os << ", ";
            print(os, t.params[i]);
          }
          os << ") -> ";
          print(os, *t.ret);
        } else {
          static_assert(std::is_same_v<T, void>, "unhandled type variant");
        }
      },
      type.v);
}

void print(std::ostream &os, const Expr &expr, int indent) {
  std::visit(
      [&](auto &&e) {
        using T = std::decay_t<decltype(e)>;
        if constexpr (std::is_same_v<T, IntExpr>) {
          os << e.value;
        } else if constexpr (std::is_same_v<T, VarExpr>) {
          os << e.name.value;
        } else if constexpr (std::is_same_v<T, BinExpr>) {
          os << "(";
          print(os, *e.lhs, indent);
          os << " " << binop_str(e.op) << " ";
          print(os, *e.rhs, indent);
          os << ")";
        } else if constexpr (std::is_same_v<T, UnExpr>) {
          os << "(" << unop_str(e.op) << " ";
          print(os, *e.expr, indent);
          os << ")";
        } else if constexpr (std::is_same_v<T, TupleExpr>) {
          os << "(";
          for (int i = 0; i < e.len; ++i) {
            if (i)
              os << ", ";
            print(os, e.fields[i], indent);
          }
          os << ")";
        } else if constexpr (std::is_same_v<T, ArrayExpr>) {
          os << "[";
          if (e.fill) {
            print(os, e.array[0], indent);
            os << "; ";
            print(os, *e.len.expr, indent);
          } else {
            for (int i = 0; i < e.len.value; ++i) {
              if (i)
                os << ", ";
              print(os, e.array[i], indent);
            }
          }
          os << "]";
        } else if constexpr (std::is_same_v<T, IfExpr>) {
          os << "if ";
          print(os, *e.cond, indent);
          os << " then ";
          print(os, *e.then, indent);
          os << " else ";
          print(os, *e.else_, indent);
        } else if constexpr (std::is_same_v<T, IndexExpr>) {
          print(os, *e.array, indent);
          os << "[";
          print(os, *e.index, indent);
          os << "]";
        } else if constexpr (std::is_same_v<T, ProjectExpr>) {
          print(os, *e.tuple, indent);
          os << "." << e.field;
        } else if constexpr (std::is_same_v<T, CallExpr>) {
          print(os, *e.func, indent);
          os << "(";
          for (int i = 0; i < e.arity; ++i) {
            if (i)
              os << ", ";
            print(os, e.args[i], indent);
          }
          os << ")";
        } else if constexpr (std::is_same_v<T, DerefExpr>) {
          os << "!";
          print(os, *e.ref, indent);
        } else if constexpr (std::is_same_v<T, MakeRefExpr>) {
          os << "ref(";
          print(os, *e.value, indent);
          os << ")";
        } else {
          static_assert(std::is_same_v<T, void>, "unhandled variant");
        }
      },
      expr.v);
}

void print(std::ostream &os, const Pattern &lv) {
  std::visit(
      [&](auto &&l) {
        using T = std::decay_t<decltype(l)>;
        if constexpr (std::is_same_v<T, Id>) {
          os << l.value;
        } else if constexpr (std::is_same_v<T, Wildcard>) {
          os << "_";
        } else if constexpr (std::is_same_v<T, TuplePattern>) {
          os << "(";
          for (int i = 0; i < l.len; ++i) {
            if (i)
              os << ", ";
            print(os, l.fields[i]);
          }
          os << ")";
        }
      },
      lv.v);
}

void print(std::ostream &os, const StmtBlock &block, int indent) {
  os << "{\n";
  for (int i = 0; i < block.len; ++i)
    print(os, block.stmts[i], indent + 1);
  os << ind(indent) << "}";
}

void print(std::ostream &os, const Stmt &stmt, int indent) {
  os << ind(indent);
  std::visit(
      [&](auto &&s) {
        using T = std::decay_t<decltype(s)>;
        if constexpr (std::is_same_v<T, AssignStmt>) {
          print(os, *s.lhs);
          if (s.annot) {
            os << ": ";
            print(os, **s.annot);
          }
          os << " = ";
          print(os, *s.rhs, indent);
          os << ";\n";
        } else if constexpr (std::is_same_v<T, StoreStmt>) {
          print(os, *s.dst, indent);
          os << " <- ";
          print(os, *s.src, indent);
          os << ";\n";
        } else if constexpr (std::is_same_v<T, ReturnStmt>) {
          os << "return";
          if (s.value) {
            os << " ";
            print(os, **s.value, indent);
          }
          os << ";\n";
        } else if constexpr (std::is_same_v<T, IfStmt>) {
          os << "if ";
          print(os, *s.cond, indent);
          os << " ";
          print(os, s.then_block, indent);
          if (s.else_block.len > 0) {
            os << " else ";
            print(os, s.else_block, indent);
          }
          os << "\n";
        } else if constexpr (std::is_same_v<T, WhileStmt>) {
          os << "while ";
          print(os, *s.cond, indent);
          os << " ";
          print(os, s.body, indent);
          os << "\n";
        }
      },
      stmt.v);
}

void print(std::ostream &os, const Function &fn, int indent) {
  os << ind(indent) << "def " << fn.name.value << "(";
  for (int i = 0; i < fn.arity; ++i) {
    if (i)
      os << ", ";
    const Param &p = fn.params[i];
    os << p.name.value;
    os << ": ";
    print(os, *p.annot);
  }
  os << ")";
  os << " -> ";
  print(os, *fn.ret_annot);
  os << " ";
  print(os, fn.body, indent);
  os << "\n";
}

} // namespace lang