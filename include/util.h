#pragma once

#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

namespace lang {

template <typename T> struct TypeName;
template <typename T> constexpr const char *type_name() {
  return TypeName<std::decay_t<T>>::value;
}

template <typename T> constexpr const char *type_name(T p) {
  return type_name<T>();
}

#define LANG_REGISTER_TYPENAME(T)                                              \
  template <> struct TypeName<T> {                                             \
    static constexpr const char *value = #T;                                   \
  };

#define LANG_AS_VARIANT_TYPE(T) T,

// forward declare
template <typename T, typename E> class Expected;

// (1) EArg is always a value type (ensured by the factory below).
// Stores by value so the proxy owns its data and there's no lifetime concern.
template <typename EArg> struct ErrorProxy {
  EArg value;
  template <typename U, typename E> operator Expected<U, E>() && {
    return Expected<U, E>::error(E{std::move(value)});
  }
};

template <typename T, typename E> class Expected {
  union {
    T val_;
    E err_;
  };
  bool ok_;

public:
  // (3) Takes by value: caller decides whether to copy or move,
  // and we unconditionally move into the member. Avoids the
  // overload pair (const T&, T&&) without any cost.
  Expected(T val) : val_(std::move(val)), ok_(true) {}

  Expected(const Expected &) = delete;

  Expected(Expected &&other) : ok_(other.ok_) {
    if (ok_)
      new (&val_) T(std::move(other.val_));
    else
      new (&err_) E(std::move(other.err_));
  }

  ~Expected() {
    if (ok_)
      val_.~T();
    else
      err_.~E();
  }

  // (3) Same by-value reasoning as the constructor.
  static Expected error(E err) {
    Expected e;
    new (&e.err_) E(std::move(err));
    e.ok_ = false;
    return e;
  }

  bool ok() const { return ok_; }
  operator bool() const { return ok_; }

  // (4) Const overloads added: without them, value()/error() on a
  // const Expected won't compile, and operator* should match standard
  // iterator/pointer convention by providing both.
  T &value() { return val_; }
  const T &value() const { return val_; }
  E &error() { return err_; }
  const E &error() const { return err_; }

  T *operator->() { return &val_; }
  const T *operator->() const { return &val_; }
  T &operator*() { return val_; }
  const T &operator*() const { return val_; }

  // (5) &&-qualified: propagate() moves out of err_, so it should only
  // be callable on an rvalue (or you risk using err_ after the move).
  ErrorProxy<E> propagate() && { return ErrorProxy<E>{std::move(err_)}; }

private:
  Expected() {}
};

// (6) Takes by value for the same reason as (3). std::decay_t strips any
// ref or cv-qual so ErrorProxy always stores a clean value type, even if
// the caller passes a const ref or named variable.
template <typename EArg> auto error(EArg e) {
  return ErrorProxy<std::decay_t<EArg>>{std::move(e)};
}

/// WARNING: statement-like, must not be used in braceless control flow bodies.
#define LANG_TRY(dst, expr)                                                    \
  auto _lang_try_##dst = (expr);                                               \
  if (!_lang_try_##dst) {                                                      \
    return std::move(_lang_try_##dst).propagate();                             \
  }                                                                            \
  auto dst = std::move(_lang_try_##dst).value()

#define LANG_UNWRAP(expr)                                                      \
  do {                                                                         \
    auto _result = (expr);                                                     \
    if (!_result) {                                                            \
      return std::move(_result).propagate();                                   \
    }                                                                          \
  } while (0)

template <typename... Ts> struct overloaded : Ts... {
  using Ts::operator()...;
};

template <typename Variant, typename... Fs>
decltype(auto) match(Variant &&v, Fs &&...fs) {
  return std::visit(overloaded{std::forward<Fs>(fs)...},
                    std::forward<Variant>(v));
}

template <typename V1, typename V2, typename... Fs>
decltype(auto) match2(V1 &&v1, V2 &&v2, Fs &&...fs) {
  return std::visit(overloaded{std::forward<Fs>(fs)...}, std::forward<V1>(v1),
                    std::forward<V2>(v2));
}

template <typename V1, typename V2, typename V3, typename... Fs>
decltype(auto) match3(V1 &&v1, V2 &&v2, V3 &&v3, Fs &&...fs) {
  return std::visit(overloaded{std::forward<Fs>(fs)...}, std::forward<V1>(v1),
                    std::forward<V2>(v2), std::forward<V3>(v3));
}

#define LANG_METHOD_LAMBDA(fn)                                                 \
  [this]<typename... Args>(Args &&...args) noexcept(                           \
      noexcept(fn(std::forward<Args>(args)...))) -> decltype(auto) {           \
    return fn(std::forward<Args>(args)...);                                    \
  }

struct SourceSpan;

void print_span_in_source(std::ostream &os, const SourceSpan &span,
                          std::string_view source);

template <typename K, typename V, bool shadow> class Context {
public:
  Context() { push(); }

  void push() {
    scopes_.push_back(std::make_unique<std::unordered_map<K, V>>());
  }
  void pop() { scopes_.pop_back(); }

  std::optional<V> lookup(K key) const {
    for (auto it = scopes_.crbegin(); it != scopes_.crend(); ++it) {
      if ((*it)->contains(key))
        return (*it)->at(key);
    }
    return std::nullopt;
  }

  /// If shadow, only bindings K -> V in the current scope are overwritten.
  /// Otherwise, all bindings K -> V are updated.
  void bind(K key, V value) {
    if (shadow) {
      (*scopes_.back())[key] = value;
    } else {
      for (auto &scope : scopes_) {
        if (scope->contains(key) || scope == scopes_.back())
          (*scope)[key] = value;
      }
    }
  }

private:
  std::vector<std::unique_ptr<std::unordered_map<K, V>>> scopes_;
};

} // namespace lang