#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace lang {

class Arena {
  static constexpr size_t kBlockSize = 65536;
  std::vector<std::unique_ptr<std::byte[]>> blocks_;
  std::byte *ptr_ = nullptr;
  std::byte *end_ = nullptr;
  std::unordered_set<std::string_view> pool_;

  void grow(size_t size) {
    size_t block = std::max(kBlockSize, size);
    blocks_.push_back(std::make_unique<std::byte[]>(block));
    ptr_ = blocks_.back().get();
    end_ = ptr_ + block;
  }

  void *alloc_raw(size_t size, size_t align) {
    // align ptr_
    auto addr = reinterpret_cast<uintptr_t>(ptr_);
    auto aligned = (addr + align - 1) & ~(align - 1);
    std::byte *next = reinterpret_cast<std::byte *>(aligned) + size;

    if (next > end_) {
      grow(size + align);
      return alloc_raw(size, align);
    }

    ptr_ = next;
    return reinterpret_cast<void *>(aligned);
  }

public:
  template <typename T, typename... Args> T *alloc(Args &&...args) {
    void *p = alloc_raw(sizeof(T), alignof(T));
    return new (p) T(std::forward<Args>(args)...);
  }

  template <typename T> std::span<T> alloc_array(size_t n) {
    void *p = alloc_raw(sizeof(T) * n, alignof(T));
    return {new (p) T[n], n}; // note: requires T default-constructible
  }

  const char *intern(std::string_view s) {
    auto it = pool_.find(s);
    if (it != pool_.end())
      return it->data();
    auto str = alloc_array<char>(s.length() + 1);
    std::ranges::copy(s, str.begin());
    str[s.length()] = '\0';
    std::string_view sv(str.data(), s.length());
    pool_.insert(sv);
    return sv.data();
  }

  ~Arena() {
    // blocks_ cleaned up by unique_ptr, but T destructors are NOT called
    // fine for trivial types or if you don't need destruction
  }
};

} // namespace lang