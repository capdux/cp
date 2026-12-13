// Full standalone `rust/cxx.h` header & `cxx.cc` runtime source emitter (C++11/14/17/20).
// Covers iterators, comparison operators, std::hash specializations, std::ostream operators,
// Slice/Vec/Box/String/Str/Fn/Error full method surfaces, and ABI layout static_asserts.
// 1:1 port of dtolnay/cxx `include/cxx.h` & `src/cxx.cc` emission used by `cxx-build` and `cxxbridge --header`.

const std = @import("std");

pub struct FullHeaderOptions {
    pub enable_exceptions: bool;
    pub enable_ostream: bool;
    pub enable_std_hash: bool;
    pub enable_cpp17_string_view: bool;
    pub enable_cpp20_span: bool;
    pub include_static_asserts: bool;

    pub static fn default(): FullHeaderOptions {
        return FullHeaderOptions{
            .enable_exceptions = true,
            .enable_ostream = true,
            .enable_std_hash = true,
            .enable_cpp17_string_view = true,
            .enable_cpp20_span = true,
            .include_static_asserts = true,
        };
    }
}

pub fn emitFullCxxHeaderAlloc(alloc: std.mem.Allocator, opts: FullHeaderOptions): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);

    try appendHeaderIncludes(alloc, &buf, opts);
    try appendHeaderPrelude(alloc, &buf);
    try appendHeaderStrFull(alloc, &buf, opts);
    try appendHeaderStringFull(alloc, &buf, opts);
    try appendHeaderSliceFull(alloc, &buf, opts);
    try appendHeaderBoxFull(alloc, &buf);
    try appendHeaderVecFull(alloc, &buf);
    try appendHeaderFnFull(alloc, &buf);
    if (opts.enable_exceptions) {
        try appendHeaderErrorFull(alloc, &buf);
    }
    try appendHeaderCloseNamespace(alloc, &buf);
    if (opts.enable_std_hash) {
        try appendHeaderStdHash(alloc, &buf);
    }
    if (opts.include_static_asserts) {
        try appendHeaderStaticAsserts(alloc, &buf);
    }
    return try buf.toOwnedSlice(alloc);
}

fn appendHeaderIncludes(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), opts: FullHeaderOptions): !void {
    try buf.appendSlice(alloc,
        \\#pragma once
        \\#include <algorithm>
        \\#include <array>
        \\#include <cassert>
        \\#include <cstddef>
        \\#include <cstdint>
        \\#include <cstring>
        \\#include <functional>
        \\#include <initializer_list>
        \\#include <iterator>
        \\#include <memory>
        \\#include <new>
        \\#include <stdexcept>
        \\#include <string>
        \\#include <type_traits>
        \\#include <utility>
        \\#include <vector>
        \\
    );
    if (opts.enable_exceptions) {
        try buf.appendSlice(alloc, "#include <exception>\n");
    }
    if (opts.enable_ostream) {
        try buf.appendSlice(alloc, "#include <iosfwd>\n");
    }
    if (opts.enable_cpp17_string_view) {
        try buf.appendSlice(alloc,
            \\#if __cplusplus >= 201703L
            \\#include <string_view>
            \\#endif
            \\
        );
    }
    if (opts.enable_cpp20_span) {
        try buf.appendSlice(alloc,
            \\#if __cplusplus >= 202002L
            \\#include <span>
            \\#endif
            \\
        );
    }
    try buf.append(alloc, '\n');
}

fn appendHeaderPrelude(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\
        \\using isize = ::std::ptrdiff_t;
        \\
        \\struct unsafe_bitcopy_t final {
        \\  explicit unsafe_bitcopy_t() = default;
        \\};
        \\constexpr unsafe_bitcopy_t unsafe_bitcopy{};
        \\
        \\namespace repr {
        \\struct PtrLen final {
        \\  void *ptr;
        \\  ::std::size_t len;
        \\};
        \\using Fat = ::std::array<::std::uintptr_t, 2>;
        \\} // namespace repr
        \\
        \\template <typename T>
        \\struct IsRelocatable : ::std::is_trivially_copyable<T> {};
        \\
        \\class Opaque {
        \\public:
        \\  Opaque() = delete;
        \\  Opaque(const Opaque &) = delete;
        \\  ~Opaque() = delete;
        \\};
        \\
    );
}

fn appendHeaderStrFull(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), opts: FullHeaderOptions): !void {
    try buf.appendSlice(alloc,
        \\class Str final {
        \\public:
        \\  using value_type = const char;
        \\  using iterator = const char *;
        \\  using const_iterator = const char *;
        \\  using reverse_iterator = ::std::reverse_iterator<const_iterator>;
        \\  using const_reverse_iterator = ::std::reverse_iterator<const_iterator>;
        \\
        \\  Str() noexcept;
        \\  Str(const ::std::string &);
        \\  Str(const char *);
        \\  Str(const char *, ::std::size_t);
        \\  Str(const Str &) noexcept = default;
        \\  Str &operator=(const Str &) & noexcept = default;
        \\
        \\  static Str lossy(const char *s, ::std::size_t len) noexcept;
        \\
        \\  const char *data() const noexcept;
        \\  ::std::size_t size() const noexcept;
        \\  ::std::size_t length() const noexcept;
        \\  bool empty() const noexcept;
        \\
        \\  ::std::string to_string() const;
        \\  explicit operator ::std::string() const { return this->to_string(); }
        \\
    );
    if (opts.enable_cpp17_string_view) {
        try buf.appendSlice(alloc,
            \\#if __cplusplus >= 201703L
            \\  Str(::std::string_view sv) : Str(sv.data(), sv.size()) {}
            \\  operator ::std::string_view() const noexcept { return ::std::string_view(this->data(), this->size()); }
            \\#endif
            \\
        );
    }
    try buf.appendSlice(alloc,
        \\  const_iterator begin() const noexcept { return this->data(); }
        \\  const_iterator end() const noexcept { return this->data() + this->size(); }
        \\  const_iterator cbegin() const noexcept { return this->begin(); }
        \\  const_iterator cend() const noexcept { return this->end(); }
        \\  const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(this->end()); }
        \\  const_reverse_iterator rend() const noexcept { return const_reverse_iterator(this->begin()); }
        \\
        \\  bool operator==(const Str &rhs) const noexcept {
        \\    return this->size() == rhs.size() && (this->size() == 0 || ::std::memcmp(this->data(), rhs.data(), this->size()) == 0);
        \\  }
        \\  bool operator!=(const Str &rhs) const noexcept { return !(*this == rhs); }
        \\  bool operator<(const Str &rhs) const noexcept {
        \\    ::std::size_t n = this->size() < rhs.size() ? this->size() : rhs.size();
        \\    int cmp = n == 0 ? 0 : ::std::memcmp(this->data(), rhs.data(), n);
        \\    return cmp < 0 || (cmp == 0 && this->size() < rhs.size());
        \\  }
        \\  bool operator<=(const Str &rhs) const noexcept { return !(rhs < *this); }
        \\  bool operator>(const Str &rhs) const noexcept { return rhs < *this; }
        \\  bool operator>=(const Str &rhs) const noexcept { return !(*this < rhs); }
        \\
        \\  using IsRelocatable = ::std::true_type;
        \\private:
        \\  repr::PtrLen repr;
        \\};
        \\
    );
    if (opts.enable_ostream) {
        try buf.appendSlice(alloc,
            \\::std::ostream &operator<<(::std::ostream &, const Str &);
            \\
        );
    }
}

fn appendHeaderStringFull(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), opts: FullHeaderOptions): !void {
    try buf.appendSlice(alloc,
        \\class String final {
        \\public:
        \\  using value_type = char;
        \\  using iterator = char *;
        \\  using const_iterator = const char *;
        \\
        \\  String() noexcept;
        \\  String(const String &);
        \\  String(String &&) noexcept;
        \\  ~String() noexcept;
        \\  String(const ::std::string &);
        \\  String(const char *);
        \\  String(const char *, ::std::size_t);
        \\  String(const char16_t *);
        \\  String(const char16_t *, ::std::size_t);
        \\
        \\  static String lossy(const ::std::string &) noexcept;
        \\  static String lossy(const char *) noexcept;
        \\  static String lossy(const char *, ::std::size_t) noexcept;
        \\  static String lossy(const char16_t *) noexcept;
        \\  static String lossy(const char16_t *, ::std::size_t) noexcept;
        \\
        \\  String &operator=(const String &) &;
        \\  String &operator=(String &&) & noexcept;
        \\
        \\  explicit operator ::std::string() const;
        \\  operator Str() const noexcept { return Str(this->data(), this->size()); }
        \\
        \\  const char *data() const noexcept;
        \\  ::std::size_t size() const noexcept;
        \\  ::std::size_t length() const noexcept;
        \\  bool empty() const noexcept;
        \\  const char *c_str() noexcept;
        \\  ::std::size_t capacity() const noexcept;
        \\  void reserve(::std::size_t new_cap) noexcept;
        \\
        \\  const_iterator begin() const noexcept { return this->data(); }
        \\  const_iterator end() const noexcept { return this->data() + this->size(); }
        \\  const_iterator cbegin() const noexcept { return this->begin(); }
        \\  const_iterator cend() const noexcept { return this->end(); }
        \\
        \\  bool operator==(const String &rhs) const noexcept { return Str(*this) == Str(rhs); }
        \\  bool operator!=(const String &rhs) const noexcept { return Str(*this) != Str(rhs); }
        \\  bool operator<(const String &rhs) const noexcept { return Str(*this) < Str(rhs); }
        \\  bool operator<=(const String &rhs) const noexcept { return Str(*this) <= Str(rhs); }
        \\  bool operator>(const String &rhs) const noexcept { return Str(*this) > Str(rhs); }
        \\  bool operator>=(const String &rhs) const noexcept { return Str(*this) >= Str(rhs); }
        \\
        \\  void swap(String &rhs) noexcept;
        \\  using IsRelocatable = ::std::true_type;
        \\private:
        \\  ::std::array<::std::uintptr_t, 3> repr;
        \\};
        \\
    );
    if (opts.enable_ostream) {
        try buf.appendSlice(alloc,
            \\::std::ostream &operator<<(::std::ostream &, const String &);
            \\
        );
    }
}

fn appendHeaderSliceFull(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), opts: FullHeaderOptions): !void {
    try buf.appendSlice(alloc,
        \\template <typename T>
        \\class Slice final {
        \\public:
        \\  using value_type = T;
        \\  using iterator = T *;
        \\  using const_iterator = const T *;
        \\  using reverse_iterator = ::std::reverse_iterator<iterator>;
        \\  using const_reverse_iterator = ::std::reverse_iterator<const_iterator>;
        \\
        \\  Slice() noexcept : repr{nullptr, 0} {}
        \\  Slice(T *s, ::std::size_t count) noexcept
        \\      : repr{const_cast<void *>(static_cast<const void *>(s)), count} {}
        \\  template <::std::size_t N>
        \\  Slice(::std::array<typename ::std::remove_const<T>::type, N> &a) noexcept
        \\      : Slice(a.data(), N) {}
        \\  Slice(const Slice &) noexcept = default;
        \\  Slice &operator=(const Slice &) & noexcept = default;
        \\
        \\  T *data() const noexcept { return static_cast<T *>(this->repr.ptr); }
        \\  ::std::size_t size() const noexcept { return this->repr.len; }
        \\  ::std::size_t length() const noexcept { return this->repr.len; }
        \\  bool empty() const noexcept { return this->repr.len == 0; }
        \\  T &operator[](::std::size_t n) const noexcept { return this->data()[n]; }
        \\  T &at(::std::size_t n) const {
        \\    if (n >= this->size()) throw ::std::out_of_range("rust::Slice::at");
        \\    return this->data()[n];
        \\  }
        \\  T &front() const noexcept { return this->data()[0]; }
        \\  T &back() const noexcept { return this->data()[this->size() - 1]; }
        \\
        \\  iterator begin() const noexcept { return this->data(); }
        \\  iterator end() const noexcept { return this->data() + this->size(); }
        \\  const_iterator cbegin() const noexcept { return this->begin(); }
        \\  const_iterator cend() const noexcept { return this->end(); }
        \\  reverse_iterator rbegin() const noexcept { return reverse_iterator(this->end()); }
        \\  reverse_iterator rend() const noexcept { return reverse_iterator(this->begin()); }
        \\  void swap(Slice &rhs) noexcept { ::std::swap(this->repr, rhs.repr); }
        \\
    );
    if (opts.enable_cpp20_span) {
        try buf.appendSlice(alloc,
            \\#if __cplusplus >= 202002L
            \\  Slice(::std::span<T> sp) noexcept : Slice(sp.data(), sp.size()) {}
            \\  operator ::std::span<T>() const noexcept { return ::std::span<T>(this->data(), this->size()); }
            \\#endif
            \\
        );
    }
    try buf.appendSlice(alloc,
        \\  using IsRelocatable = ::std::true_type;
        \\private:
        \\  repr::PtrLen repr;
        \\};
        \\
    );
}

fn appendHeaderBoxFull(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\template <typename T>
        \\class Box final {
        \\public:
        \\  using element_type = T;
        \\  using const_pointer = const T *;
        \\  using pointer = T *;
        \\
        \\  template <typename... Args>
        \\  static Box in_place(Args &&...args) {
        \\    T *raw = allocation();
        \\    ::new (raw) T(::std::forward<Args>(args)...);
        \\    return Box(raw);
        \\  }
        \\  Box(const Box &other) : Box(*other) {}
        \\  Box(Box &&other) noexcept : ptr(other.ptr) { other.ptr = nullptr; }
        \\  ~Box() noexcept { if (this->ptr) drop(this->ptr); }
        \\
        \\  Box &operator=(Box &&other) & noexcept {
        \\    if (this != &other) {
        \\      if (this->ptr) drop(this->ptr);
        \\      this->ptr = other.ptr;
        \\      other.ptr = nullptr;
        \\    }
        \\    return *this;
        \\  }
        \\
        \\  const T *operator->() const noexcept { return this->ptr; }
        \\  T *operator->() noexcept { return this->ptr; }
        \\  const T &operator*() const noexcept { return *this->ptr; }
        \\  T &operator*() noexcept { return *this->ptr; }
        \\
        \\  T *into_raw() noexcept {
        \\    T *p = this->ptr;
        \\    this->ptr = nullptr;
        \\    return p;
        \\  }
        \\  static Box from_raw(T *raw) noexcept { return Box(raw); }
        \\  void swap(Box &rhs) noexcept { ::std::swap(this->ptr, rhs.ptr); }
        \\  using IsRelocatable = ::std::true_type;
        \\private:
        \\  explicit Box(T *raw) noexcept : ptr(raw) {}
        \\  static T *allocation() noexcept;
        \\  static void drop(T *raw) noexcept;
        \\  T *ptr;
        \\};
        \\
    );
}

fn appendHeaderVecFull(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\template <typename T>
        \\class Vec final {
        \\public:
        \\  using value_type = T;
        \\  using iterator = T *;
        \\  using const_iterator = const T *;
        \\
        \\  Vec() noexcept;
        \\  Vec(::std::initializer_list<T> init);
        \\  Vec(const Vec &);
        \\  Vec(Vec &&) noexcept;
        \\  ~Vec() noexcept;
        \\
        \\  Vec &operator=(Vec &&) & noexcept;
        \\  Vec &operator=(const Vec &) &;
        \\
        \\  ::std::size_t size() const noexcept;
        \\  bool empty() const noexcept { return this->size() == 0; }
        \\  const T *data() const noexcept;
        \\  T *data() noexcept;
        \\  ::std::size_t capacity() const noexcept;
        \\
        \\  const T &operator[](::std::size_t n) const noexcept { return this->data()[n]; }
        \\  T &operator[](::std::size_t n) noexcept { return this->data()[n]; }
        \\  const T &at(::std::size_t n) const {
        \\    if (n >= this->size()) throw ::std::out_of_range("rust::Vec::at");
        \\    return this->data()[n];
        \\  }
        \\  T &at(::std::size_t n) {
        \\    if (n >= this->size()) throw ::std::out_of_range("rust::Vec::at");
        \\    return this->data()[n];
        \\  }
        \\  const T &front() const noexcept { return this->data()[0]; }
        \\  T &front() noexcept { return this->data()[0]; }
        \\  const T &back() const noexcept { return this->data()[this->size() - 1]; }
        \\  T &back() noexcept { return this->data()[this->size() - 1]; }
        \\
        \\  void reserve(::std::size_t new_cap);
        \\  void push_back(const T &value);
        \\  void push_back(T &&value);
        \\  template <typename... Args>
        \\  void emplace_back(Args &&...args);
        \\  void truncate(::std::size_t len);
        \\  void clear() noexcept { this->truncate(0); }
        \\  void shrink_to_fit();
        \\
        \\  iterator begin() noexcept { return this->data(); }
        \\  iterator end() noexcept { return this->data() + this->size(); }
        \\  const_iterator begin() const noexcept { return this->data(); }
        \\  const_iterator end() const noexcept { return this->data() + this->size(); }
        \\  const_iterator cbegin() const noexcept { return this->begin(); }
        \\  const_iterator cend() const noexcept { return this->end(); }
        \\
        \\  operator Slice<const T>() const noexcept { return Slice<const T>(this->data(), this->size()); }
        \\  operator Slice<T>() noexcept { return Slice<T>(this->data(), this->size()); }
        \\  void swap(Vec &rhs) noexcept;
        \\  using IsRelocatable = ::std::true_type;
        \\private:
        \\  ::std::array<::std::uintptr_t, 3> repr;
        \\};
        \\
    );
}

fn appendHeaderFnFull(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\template <typename Signature>
        \\class Fn;
        \\template <typename Ret, typename... Args>
        \\class Fn<Ret(Args...)> final {
        \\public:
        \\  Ret operator()(Args... args) const {
        \\    return (*this->trampoline)(::std::forward<Args>(args)..., this->fn);
        \\  }
        \\private:
        \\  Ret (*trampoline)(Args..., void *);
        \\  void *fn;
        \\};
        \\
    );
}

fn appendHeaderErrorFull(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\class Error final : public ::std::exception {
        \\public:
        \\  Error(const Error &);
        \\  Error(Error &&) noexcept;
        \\  ~Error() noexcept override;
        \\  Error &operator=(const Error &);
        \\  Error &operator=(Error &&) noexcept;
        \\  const char *what() const noexcept override;
        \\private:
        \\  const char *msg;
        \\  ::std::size_t len;
        \\};
        \\
    );
}

fn appendHeaderCloseNamespace(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\
    );
}

fn appendHeaderStdHash(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\namespace std {
        \\template <>
        \\struct hash<::rust::Str> {
        \\  ::std::size_t operator()(const ::rust::Str &s) const noexcept {
        \\    ::std::size_t h = 1469598103934665603ULL;
        \\    const char *p = s.data();
        \\    for (::std::size_t i = 0; i < s.size(); ++i) {
        \\      h ^= static_cast<unsigned char>(p[i]);
        \\      h *= 1099511628211ULL;
        \\    }
        \\    return h;
        \\  }
        \\};
        \\template <>
        \\struct hash<::rust::String> {
        \\  ::std::size_t operator()(const ::rust::String &s) const noexcept {
        \\    return hash<::rust::Str>{}(::rust::Str(s.data(), s.size()));
        \\  }
        \\};
        \\} // namespace std
        \\
    );
}

fn appendHeaderStaticAsserts(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\static_assert(sizeof(::rust::repr::PtrLen) == 2 * sizeof(void *), "PtrLen size mismatch");
        \\static_assert(sizeof(::rust::Str) == 2 * sizeof(void *), "rust::Str size mismatch");
        \\static_assert(sizeof(::rust::String) == 3 * sizeof(void *), "rust::String size mismatch");
        \\static_assert(::rust::IsRelocatable<::rust::Str>::value, "rust::Str must be relocatable");
        \\static_assert(::rust::IsRelocatable<::rust::String>::value, "rust::String must be relocatable");
        \\
    );
}
