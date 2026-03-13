#pragma once

#include <optional>
#include <variant>

#include "ast.h"
#include "lex.h"

namespace lang {

namespace parse {

struct UnexpectedTokenError {
  SourceSpan span;
  TokenType found;
  TokenType expected;
};

struct UnexpectedEOSError {
  SourceSpan span;
  std::optional<TokenType> expected;
};

struct ExpectedExpressionError {
  SourceSpan span;
  TokenType found;
};

struct UnknownTypeError {
  SourceSpan span;
  std::string_view name;
};

struct ExpectedTypeError {
  SourceSpan span;
  TokenType found;
};

struct IllegalPatternError {
  SourceSpan span;
};

struct ExpectedTrailError {
  SourceSpan span;
  TokenType found;
};

using Error =
    std::variant<UnexpectedTokenError, UnexpectedEOSError,
                 ExpectedExpressionError, UnknownTypeError, ExpectedTypeError,
                 IllegalPatternError, ExpectedTrailError>;

} // namespace parse

namespace typecheck {

struct MismatchedTypeError {
  std::optional<SourceSpan> span;
  const Type *expected;
  const Type *found;
};

struct ExpectedTypeError {
  std::optional<SourceSpan> span;
  // ExpectedTypeKind expected;
  const char *expected_typename;
  const Type *found;
};

struct TupleOutOfBoundsError {
  std::optional<SourceSpan> span;
  int field;
  int len;
};

struct ArityMismatchError {
  std::optional<SourceSpan> span;
  int expected;
  int found;
};

struct PatternMatchError {
  std::optional<SourceSpan> span;
  const char *pattern_typename;
  const char *value_typename;
};

struct AnnotationMatchError {
  const Type *annot;
  const Pattern *pattern;
};

struct SynthesisError {
  std::optional<SourceSpan> span;
};

struct MissingFunctionContextError {
  const Stmt *stmt;
};

using Error =
    std::variant<MismatchedTypeError, ExpectedTypeError, TupleOutOfBoundsError,
                 ArityMismatchError, PatternMatchError, AnnotationMatchError,
                 SynthesisError, MissingFunctionContextError>;

} // namespace typecheck

namespace interpret {

struct UnboundVariableError {
  std::optional<SourceSpan> span;
  const char *name;
};

struct UnknownExprError {
  std::optional<SourceSpan> span;
  const char *expr_typename;
};
struct RuntimeTypeError {
  std::optional<SourceSpan> span;
};

struct DivByZeroError {
  std::optional<SourceSpan> span;
};

struct UnimplementedError {
  std::optional<SourceSpan> span;
};

struct OutOfBoundsError {
  std::optional<SourceSpan> span;
  int field;
  int len;
};

struct UndefinedFunctionError {
  std::optional<SourceSpan> span;
  const char *name;
};

struct ArityMismatchError {
  std::optional<SourceSpan> span;
  int expected;
  int found;
};

struct PatternMatchError {
  std::optional<SourceSpan> span;
  const char *pattern_typename;
  const char *value_typename;
};

struct InvalidSizeError {
  std::optional<SourceSpan> span;
  int found;
};

using Error =
    std::variant<UnboundVariableError, UnknownExprError, RuntimeTypeError,
                 DivByZeroError, UnimplementedError, OutOfBoundsError,
                 UndefinedFunctionError, ArityMismatchError, PatternMatchError,
                 InvalidSizeError>;

} // namespace interpret

void print(std::ostream &os, const parse::Error &error,
           std::string_view source);
void print(std::ostream &os, const typecheck::Error &error,
           std::string_view source);
void print(std::ostream &os, const interpret::Error &error,
           std::string_view source);

} // namespace lang