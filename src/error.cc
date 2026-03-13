#include <variant>

#include "ast.h"
#include "error.h"
#include "util.h"

namespace lang {

void print(std::ostream &os, const parse::Error &error,
           std::string_view source) {
  using namespace parse;
  std::visit(
      [&](auto &&e) {
        using T = std::decay_t<decltype(e)>;
        if constexpr (std::is_same_v<T, UnexpectedTokenError>) {
          os << "unexpected token: expected " << e.expected << ", found "
             << e.found << "\n";
          print_span_in_source(os, e.span, source);
        } else if constexpr (std::is_same_v<T, UnexpectedEOSError>) {
          os << "unexpected end of stream";
          if (e.expected)
            os << ": expected " << *e.expected;
          os << "\n";
          print_span_in_source(os, e.span, source);
        } else if constexpr (std::is_same_v<T, ExpectedExpressionError>) {
          os << "expected expression, found " << e.found << "\n";
          print_span_in_source(os, e.span, source);
        } else if constexpr (std::is_same_v<T, UnknownTypeError>) {
          os << "expected primitive type, found unknown type identifier "
             << e.name << "\n";
          print_span_in_source(os, e.span, source);
        } else if constexpr (std::is_same_v<T, ExpectedTypeError>) {
          os << "expected type, found " << e.found << "\n";
          print_span_in_source(os, e.span, source);
        } else if constexpr (std::is_same_v<T, IllegalPatternError>) {
          os << "illegal expression in pattern; only variables, tuples, and "
                "wildcards are allowed\n";
          print_span_in_source(os, e.span, source);
        } else if constexpr (std::is_same_v<T, ExpectedTrailError>) {
          os << "expected a function call, tuple projection, or array access, "
                "found "
             << e.found << "\n";
          print_span_in_source(os, e.span, source);
        } else {
          static_assert(std::is_same_v<T, void>,
                        "unhandled variant alternative");
        }
      },
      error);
}

void print(std::ostream &os, const typecheck::Error &error,
           std::string_view source) {
  using namespace typecheck;
  match(
      error,
      [&](const MismatchedTypeError &e) {
        os << "type mismatch: expected ";
        print(os, *e.expected);
        os << " but got ";
        print(os, *e.found);
        os << "\n";
        if (e.span)
          print_span_in_source(os, *e.span, source);
      },
      [&](const ExpectedTypeError &e) {
        os << "type mismatch: expected kind " << e.expected_typename
           << " but got ";
        print(os, *e.found);
        if (e.span)
          print_span_in_source(os, *e.span, source);
      },
      [&](const TupleOutOfBoundsError &e) {
        os << "tuple index out of bounds: " << e.field << " but size is "
           << e.len << "\n";
        if (e.span)
          print_span_in_source(os, *e.span, source);
      },
      [&](const ArityMismatchError &e) {
        os << "arity mismatch: expected " << e.expected << " but found "
           << e.found << "\n";
        if (e.span)
          print_span_in_source(os, *e.span, source);
      },
      [&](const PatternMatchError &e) {
        os << "pattern match failed: could not match " << e.pattern_typename
           << " with " << e.value_typename << "\n";
        if (e.span)
          print_span_in_source(os, *e.span, source);
      },
      [&](const AnnotationMatchError &e) {
        os << "pattern match failed: could not match ";
        print(os, *e.pattern);
        os << " with type annotation ";
        print(os, *e.annot);
        if (e.pattern->span)
          print_span_in_source(os, *e.pattern->span, source);
      },
      [&](const SynthesisError &e) {
        os << "could not synthesize a type\n";
        if (e.span)
          print_span_in_source(os, *e.span, source);
      },
      [&](const MissingFunctionContextError &e) {
        os << "return statements must be checked under a function context";
        if (e.stmt->span)
          print_span_in_source(os, *e.stmt->span, source);
      });
}

void print(std::ostream &os, const interpret::Error &error,
           std::string_view source) {
  using namespace interpret;
  std::visit(overloaded{[&](const UnboundVariableError &e) {
                          os << "unbound variable " << e.name << "\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        },
                        [&](const UnknownExprError &e) {
                          os << "unknown expression\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        },
                        [&](const RuntimeTypeError &e) {
                          os << "type error\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        },
                        [&](const DivByZeroError &e) {
                          os << "encountered division by zero\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        },
                        [&](const UnimplementedError &e) {
                          os << "language feature not yet implemented\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        },
                        [&](const OutOfBoundsError &e) {
                          os << "access out of bounds: tried to access index "
                             << e.field << " but size is " << e.len << "\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        },
                        [&](const UndefinedFunctionError &e) {
                          os << "undefined function " << e.name << "\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        },
                        [&](const ArityMismatchError &e) {
                          os << "arity mismatch: expected " << e.expected
                             << " but got " << e.found << "\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        },
                        [&](const PatternMatchError &e) {
                          os << "failed to bind pattern: " << e.pattern_typename
                             << " with " << e.value_typename << "\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        },
                        [&](const InvalidSizeError &e) {
                          os << "tried to create array with invalid size: "
                             << e.found << "\n";
                          if (e.span)
                            print_span_in_source(os, *e.span, source);
                        }},
             error);
}

} // namespace lang