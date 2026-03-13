#include "parse.h"
#include "ast.h"
#include "lex.h"
#include "util.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <format>
#include <optional>
#include <type_traits>

namespace lang {
namespace parse {

using std::nullopt;
using std::optional;

constexpr std::array<optional<UnOp>, static_cast<size_t>(TokenType::_Count)>
make_unop_table() {
  std::array<optional<UnOp>, static_cast<size_t>(TokenType::_Count)> table = {
      nullopt};

#define MAP(from, to) table[static_cast<size_t>(from)] = to;
  MAP(TokenType::Minus, UnOp::Neg);
  MAP(TokenType::Not, UnOp::Not);
  MAP(TokenType::Tilde, UnOp::Complement);
#undef MAP

  return table;
}

constexpr static auto unop_table = make_unop_table();

constexpr std::array<optional<BinOp>, static_cast<size_t>(TokenType::_Count)>
make_binop_table() {
  std::array<optional<BinOp>, static_cast<size_t>(TokenType::_Count)> table = {
      nullopt};

#define MAP(from, to) table[static_cast<size_t>(from)] = to;
  MAP(TokenType::Plus, BinOp::Add);
  MAP(TokenType::Minus, BinOp::Sub);
  MAP(TokenType::Slash, BinOp::Div);
  MAP(TokenType::Star, BinOp::Mul);
  MAP(TokenType::Shr, BinOp::Shr);
  MAP(TokenType::Shl, BinOp::Shl);
  MAP(TokenType::Mod, BinOp::Mod);
  MAP(TokenType::Eq, BinOp::Eq);
  MAP(TokenType::Ne, BinOp::Ne);
  MAP(TokenType::Lt, BinOp::Lt);
  MAP(TokenType::Gt, BinOp::Gt);
  MAP(TokenType::Le, BinOp::Le);
  MAP(TokenType::Ge, BinOp::Ge);
  MAP(TokenType::And, BinOp::And);
  MAP(TokenType::Or, BinOp::Or);
  MAP(TokenType::Xor, BinOp::Xor);
#undef MAP

  return table;
}

constexpr static auto binop_table = make_binop_table();
optional<UnOp> Parser::try_unop() {
  if (eos()) {
    return nullopt;
  }
  auto unop = unop_table[static_cast<size_t>(current_->type)];
  if (unop) {
    advance();
  }
  return unop;
}

optional<BinOp> Parser::try_binop() {
  if (eos()) {
    return nullopt;
  }
  auto binop = binop_table[static_cast<size_t>(current_->type)];
  if (binop) {
    advance();
  }
  return binop;
}

ParseResult<Program> Parser::parse() {
  Program program;
  program.arena = arena_;
  do {
    LANG_TRY(func, parse_function());
    program.functions.push_back(func);
  } while (!eos());
  return program;
}

ParseResult<Expr *> Parser::parse_expr() {
  const int start = current_pos();
  LANG_TRY(expr, parse_atom());
  while (true) {
    if (check(TokenType::LBracket)) {
      consume(TokenType::LBracket);
      LANG_TRY(index, parse_expr());
      LANG_UNWRAP(consume(TokenType::RBracket));
      expr = alloc<Expr>(span_since(start),
                         IndexExpr{.array = expr, .index = index});
    } else if (check(TokenType::LParen)) {
      LANG_TRY(elems,
               parse_list<Expr>(false, TokenType::LParen, TokenType::RParen));
      auto list = alloc_list(elems);
      expr = alloc<Expr>(
          span_since(start),
          CallExpr{.func = expr, .args = list.data, .arity = list.len});
    } else if (check(TokenType::Dot)) {
      consume(TokenType::Dot);
      LANG_TRY(field, parse_int());
      expr = alloc<Expr>(span_since(start),
                         ProjectExpr{.tuple = expr, .field = field});
    } else {
      break;
    }
  }
  return expr;
}

template <typename T>
ParseResult<std::list<T *>> Parser::parse_list(bool tail, TokenType open,
                                               TokenType close) {
  std::list<T *> elems;
  if (!tail) {
    LANG_UNWRAP(consume(open));
  }
  while (!check(close)) {
    if (tail) {
      LANG_UNWRAP(consume(TokenType::Comma));
    }
    LANG_TRY(e, dispatch_parse<T>());
    elems.push_back(e);
    tail = true;
  }
  LANG_UNWRAP(consume(close));
  return elems;
}

template <typename T>
Parser::ArenaList<T> Parser::alloc_list(const std::list<T *> &elems) {
  if (elems.empty()) {
    return ArenaList<T>{.data = nullptr, .len = 0};
  }
  auto list = arena_->alloc_array<T>(elems.size());
  int i = 0;
  for (auto x : elems) {
    list[i++] = *x;
  }
  return ArenaList<T>{.data = list.data(),
                      .len = static_cast<int>(elems.size())};
}

ParseResult<int> Parser::parse_int() {
  LANG_TRY(tok, consume(TokenType::Int));
  auto int_string = tok.value;
  int v = -420;
  std::from_chars(int_string.begin(), int_string.end(), v);
  return v;
}

ParseResult<Expr *> Parser::parse_atom() {
  if (eos()) {
    return error(unexpected_eos(std::nullopt));
  }
  const int start = current_pos();
  if (check(TokenType::Int)) {
    int v = *parse_int();
    return alloc<Expr>(span_since(start), IntExpr{.value = v});
  }
  if (auto tok = try_consume(TokenType::Ident)) {
    return alloc<Expr>(span_since(start),
                       VarExpr{.name = Id{arena_->intern(tok->value)}});
  }
  if (try_consume(TokenType::LParen)) {
    // Unit
    if (try_consume(TokenType::RParen)) {
      return alloc<Expr>(span_since(start),
                         TupleExpr{.fields = nullptr, .len = 0});
    }
    // UnExpr, BinExpr, or Tuple
    if (auto unop = try_unop()) {
      LANG_TRY(e, parse_expr());
      LANG_UNWRAP(consume(TokenType::RParen));
      return alloc<Expr>(span_since(start), UnExpr{.expr = e, .op = *unop});
    }
    LANG_TRY(first, parse_expr());
    if (auto binop = try_binop()) {
      LANG_TRY(rhs, parse_expr());
      LANG_UNWRAP(consume(TokenType::RParen));
      return alloc<Expr>(span_since(start),
                         BinExpr{.lhs = first, .rhs = rhs, .op = *binop});
    }
    // Parse tail of expression list
    LANG_TRY(tail,
             parse_list<Expr>(true, TokenType::LParen, TokenType::RParen));
    tail.push_front(first);
    auto list = alloc_list(tail);
    return alloc<Expr>(span_since(start),
                       TupleExpr{.fields = list.data, .len = list.len});
  }
  if (try_consume(TokenType::LBracket)) {
    if (try_consume(TokenType::RBracket)) {
      // Empty array
      return alloc<Expr>(
          span_since(start),
          ArrayExpr{.array = nullptr, .len = {.value = 0}, .fill = false});
    }
    LANG_TRY(first, parse_expr());
    if (try_consume(TokenType::Semicolon)) {
      // Array fill
      LANG_TRY(len_expr, parse_expr());
      LANG_UNWRAP(consume(TokenType::RBracket));
      return alloc<Expr>(
          span_since(start),
          ArrayExpr{.array = first, .len = {.expr = len_expr}, .fill = true});
    }
    // Parse tail of array
    LANG_TRY(tail,
             parse_list<Expr>(true, TokenType::LBracket, TokenType::RBracket));
    tail.push_front(first);
    auto array = alloc_list(tail);
    return alloc<Expr>(span_since(start), ArrayExpr{.array = array.data,
                                                    .len = {.value = array.len},
                                                    .fill = false});
  }
  if (try_consume(TokenType::If)) {
    LANG_TRY(cond, parse_expr());
    LANG_UNWRAP(consume(TokenType::Then));
    LANG_TRY(then, parse_expr());
    LANG_UNWRAP(consume(TokenType::Else));
    LANG_TRY(else_, parse_expr());
    return alloc<Expr>(span_since(start),
                       IfExpr{.cond = cond, .then = then, .else_ = else_});
  }
  if (try_consume(TokenType::Ref)) {
    LANG_UNWRAP(consume(TokenType::LParen));
    LANG_TRY(value, parse_expr());
    LANG_UNWRAP(consume(TokenType::RParen));
    return alloc<Expr>(span_since(start), MakeRefExpr{.value = value});
  }
  if (try_consume(TokenType::Bang)) {
    LANG_TRY(ref, parse_expr());
    return alloc<Expr>(span_since(start), DerefExpr{.ref = ref});
  }
  return error(ExpectedExpressionError{.span = current_->span(),
                                       .found = current_->type});
}

ParseResult<Type *> Parser::parse_type() {
  const int start = current_pos();
  if (auto tok = try_consume(TokenType::Ident)) {
    // TODO: separate stub for prim types
    if (tok->value == "int") {
      return alloc<Type>(span_since(start), IntType{});
    }
    return error(UnknownTypeError{.span = tok->span(), .name = tok->value});
  }
  if (try_consume(TokenType::Ref)) {
    LANG_UNWRAP(consume(TokenType::Lt));
    LANG_TRY(inner, parse_type());
    LANG_UNWRAP(consumeGt());
    return alloc<Type>(span_since(start), RefType{.inner = inner});
  }
  if (check(TokenType::LParen)) {
    LANG_TRY(elems,
             parse_list<Type>(false, TokenType::LParen, TokenType::RParen));
    auto list = alloc_list(elems);
    return alloc<Type>(span_since(start),
                       TupleType{.fields = list.data, .len = list.len});
  }
  if (try_consume(TokenType::LBracket)) {
    LANG_TRY(inner, parse_type());
    LANG_UNWRAP(consume(TokenType::RBracket));
    return alloc<Type>(span_since(start), ArrayType{.inner = inner});
  }
  return error(
      ExpectedTypeError{.span = current_->span(), .found = current_->type});
}

ParseResult<Stmt *> Parser::parse_stmt() {
  const int start = current_pos();
  if (try_consume(TokenType::Return)) {
    if (try_consume(TokenType::Semicolon)) {
      return alloc<Stmt>(span_since(start), ReturnStmt{.value = nullopt});
    }
    LANG_TRY(value, parse_expr());
    LANG_UNWRAP(consume(TokenType::Semicolon));
    return alloc<Stmt>(span_since(start), ReturnStmt{.value = value});
  }
  if (try_consume(TokenType::If)) {
    LANG_TRY(cond, parse_expr());
    LANG_TRY(then, parse_stmt_block());
    StmtBlock else_block{.stmts = nullptr, .len = 0};
    if (try_consume(TokenType::Else)) {
      if (check(TokenType::If)) {
        // Recurse
        LANG_TRY(else_if, parse_stmt());
        else_block.stmts = else_if;
        else_block.len = 1;
      } else {
        LANG_TRY(else_, parse_stmt_block());
        else_block = else_;
      }
    }
    return alloc<Stmt>(
        span_since(start),
        IfStmt{.cond = cond, .then_block = then, .else_block = else_block});
  }
  if (try_consume(TokenType::While)) {
    LANG_TRY(cond, parse_expr());
    LANG_TRY(body, parse_stmt_block());
    return alloc<Stmt>(span_since(start),
                       WhileStmt{.cond = cond, .body = body});
  }
  LANG_TRY(expr, parse_expr());
  if (try_consume(TokenType::Semicolon)) {
    // Desugar to wildcard assignment
    auto wildcard = alloc<Pattern>(SourceSpan{start, start}, Wildcard{});
    return alloc<Stmt>(
        span_since(start),
        AssignStmt{.lhs = wildcard, .annot = nullopt, .rhs = expr});
  }
  if (try_consume(TokenType::LArrow)) {
    // Store
    LANG_TRY(src, parse_expr());
    LANG_UNWRAP(consume(TokenType::Semicolon));
    return alloc<Stmt>(span_since(start), StoreStmt{.dst = expr, .src = src});
  }
  // Final case, must be assignment
  optional<Type *> annot = nullopt;
  if (try_consume(TokenType::Colon)) {
    LANG_TRY(type, parse_type());
    annot = type;
  }
  LANG_UNWRAP(consume(TokenType::Assign));
  LANG_TRY(rhs, parse_expr());
  LANG_UNWRAP(consume(TokenType::Semicolon));
  LANG_TRY(pattern, to_pattern(expr));
  return alloc<Stmt>(span_since(start),
                     AssignStmt{.lhs = pattern, .annot = annot, .rhs = rhs});
}

ParseResult<Pattern *> Parser::to_pattern(Expr *expr) {
  return std::visit(
      [&](auto &&e) -> ParseResult<Pattern *> {
        using T = std::decay_t<decltype(e)>;
        if constexpr (std::is_same_v<T, VarExpr>) {
          if (std::strcmp(e.name.value, "_") == 0) {
            return alloc<Pattern>(expr->span, Wildcard{});
          } else {
            return alloc<Pattern>(expr->span, Id{e.name});
          }
        } else if constexpr (std::is_same_v<T, TupleExpr>) {
          std::list<Pattern *> elems;
          for (int i = 0; i < e.len; ++i) {
            LANG_TRY(elem, to_pattern(&e.fields[i]));
            elems.push_back(elem);
          }
          auto list = alloc_list(elems);
          return alloc<Pattern>(
              expr->span, TuplePattern{.fields = list.data, .len = list.len});
        } else {
          return error(IllegalPatternError{expr->span.value()});
        }
      },
      expr->v);
}

ParseResult<StmtBlock> Parser::parse_stmt_block() {
  LANG_UNWRAP(consume(TokenType::LBrace));
  std::list<Stmt *> stmts;
  while (!check(TokenType::RBrace)) {
    LANG_TRY(stmt, parse_stmt());
    stmts.push_back(stmt);
  }
  LANG_UNWRAP(consume(TokenType::RBrace));
  auto block = alloc_list(stmts);
  return StmtBlock{.stmts = block.data, .len = block.len};
}

ParseResult<Function> Parser::parse_function() {
  const int start = current_pos();
  LANG_UNWRAP(consume(TokenType::Def));
  LANG_TRY(ident, consume(TokenType::Ident));
  Id name{arena_->intern(ident.value)};
  LANG_TRY(param_elems,
           parse_list<Param>(false, TokenType::LParen, TokenType::RParen));
  auto params = alloc_list(param_elems);
  Type *ret_annot;
  if (try_consume(TokenType::RArrow)) {
    LANG_TRY(type, parse_type());
    ret_annot = type;
  } else {
    ret_annot =
        alloc<Type>(SourceSpan{.start = last_pos(), .end = current_pos()},
                    TupleType{.fields = nullptr, .len = 0});
  }
  LANG_TRY(body, parse_stmt_block());
  return Function{.name = name,
                  .params = params.data,
                  .arity = params.len,
                  .ret_annot = ret_annot,
                  .body = body,
                  .span = span_since(start)};
}

ParseResult<Param *> Parser::parse_param() {
  const int start = current_pos();
  LANG_TRY(tok, consume(TokenType::Ident));
  Id name{arena_->intern(tok.value)};
  LANG_UNWRAP(consume(TokenType::Colon));
  LANG_TRY(type, parse_type());
  return arena_->alloc<Param>(name, type, span_since(start));
}

} // namespace parse
} // namespace lang