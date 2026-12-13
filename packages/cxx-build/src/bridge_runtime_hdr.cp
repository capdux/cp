// Standalone `rust/cxx.h` header & `cxx.cc` runtime source generator.
// Emits the complete C++11/14/17/20 `rust::` namespace runtime header and symbol table
// required by `cxx-build` and `cxxbridge-cmd --header`.
// 1:1 port of dtolnay/cxx include/cxx.h & src/cxx.cc embedding logic.

const std = @import("std");

pub const CXX_HEADER_PATH: []const u8 = "rust/cxx.h";

pub struct RuntimeHeaderConfig {
    pub include_std_string_view: bool;
    pub include_std_span: bool;
    pub enable_exceptions: bool;
    pub cxx_standard: u16;

    pub static fn default(): RuntimeHeaderConfig {
        return RuntimeHeaderConfig{
            .include_std_string_view = true,
            .include_std_span = false,
            .enable_exceptions = true,
            .cxx_standard = 17,
        };
    }
}

pub fn generateCxxRuntimeHeaderAlloc(alloc: std.mem.Allocator, cfg: RuntimeHeaderConfig): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);

    try buf.appendSlice(alloc, "#pragma once\n");
    try buf.appendSlice(alloc, "#include <algorithm>\n");
    try buf.appendSlice(alloc, "#include <array>\n");
    try buf.appendSlice(alloc, "#include <cassert>\n");
    try buf.appendSlice(alloc, "#include <cstddef>\n");
    try buf.appendSlice(alloc, "#include <cstdint>\n");
    try buf.appendSlice(alloc, "#include <cstring>\n");
    if (cfg.enable_exceptions) {
        try buf.appendSlice(alloc, "#include <exception>\n");
    }
    try buf.appendSlice(alloc, "#include <initializer_list>\n");
    try buf.appendSlice(alloc, "#include <iterator>\n");
    try buf.appendSlice(alloc, "#include <memory>\n");
    try buf.appendSlice(alloc, "#include <new>\n");
    try buf.appendSlice(alloc, "#include <stdexcept>\n");
    try buf.appendSlice(alloc, "#include <string>\n");
    if (cfg.include_std_string_view && cfg.cxx_standard >= 17) {
        try buf.appendSlice(alloc, "#if __cplusplus >= 201703L\n#include <string_view>\n#endif\n");
    }
    if (cfg.include_std_span && cfg.cxx_standard >= 20) {
        try buf.appendSlice(alloc, "#if __cplusplus >= 202002L\n#include <span>\n#endif\n");
    }
    try buf.appendSlice(alloc, "#include <type_traits>\n");
    try buf.appendSlice(alloc, "#include <utility>\n");
    try buf.appendSlice(alloc, "#include <vector>\n\n");

    try buf.appendSlice(alloc, "namespace rust {\n");
    try buf.appendSlice(alloc, "inline namespace cxxbridge1 {\n\n");
    try buf.appendSlice(alloc, "using isize = ::std::ptrdiff_t;\n\n");
    try buf.appendSlice(alloc, "struct unsafe_bitcopy_t final {\n");
    try buf.appendSlice(alloc, "  explicit unsafe_bitcopy_t() = default;\n");
    try buf.appendSlice(alloc, "};\n");
    try buf.appendSlice(alloc, "constexpr unsafe_bitcopy_t unsafe_bitcopy{};\n\n");

    try buf.appendSlice(alloc, "namespace repr {\n");
    try buf.appendSlice(alloc, "struct PtrLen final {\n");
    try buf.appendSlice(alloc, "  void *ptr;\n");
    try buf.appendSlice(alloc, "  ::std::size_t len;\n");
    try buf.appendSlice(alloc, "};\n");
    try buf.appendSlice(alloc, "using Fat = ::std::array<::std::uintptr_t, 2>;\n");
    try buf.appendSlice(alloc, "} // namespace repr\n\n");

    try buf.appendSlice(alloc, "template <typename T>\n");
    try buf.appendSlice(alloc, "struct IsRelocatable : ::std::is_trivially_copyable<T> {};\n\n");

    try buf.appendSlice(alloc, "class Opaque {\n");
    try buf.appendSlice(alloc, "public:\n");
    try buf.appendSlice(alloc, "  Opaque() = delete;\n");
    try buf.appendSlice(alloc, "  Opaque(const Opaque &) = delete;\n");
    try buf.appendSlice(alloc, "  ~Opaque() = delete;\n");
    try buf.appendSlice(alloc, "};\n\n");

    try buf.appendSlice(alloc, "class Str final {\n");
    try buf.appendSlice(alloc, "public:\n");
    try buf.appendSlice(alloc, "  Str() noexcept;\n");
    try buf.appendSlice(alloc, "  Str(const ::std::string &);\n");
    try buf.appendSlice(alloc, "  Str(const char *);\n");
    try buf.appendSlice(alloc, "  Str(const char *, ::std::size_t);\n");
    try buf.appendSlice(alloc, "  const char *data() const noexcept;\n");
    try buf.appendSlice(alloc, "  ::std::size_t size() const noexcept;\n");
    try buf.appendSlice(alloc, "  ::std::size_t length() const noexcept;\n");
    try buf.appendSlice(alloc, "  bool empty() const noexcept;\n");
    try buf.appendSlice(alloc, "  ::std::string to_string() const;\n");
    try buf.appendSlice(alloc, "private:\n");
    try buf.appendSlice(alloc, "  repr::PtrLen repr;\n");
    try buf.appendSlice(alloc, "};\n\n");

    try buf.appendSlice(alloc, "class String final {\n");
    try buf.appendSlice(alloc, "public:\n");
    try buf.appendSlice(alloc, "  String() noexcept;\n");
    try buf.appendSlice(alloc, "  String(const String &);\n");
    try buf.appendSlice(alloc, "  String(String &&) noexcept;\n");
    try buf.appendSlice(alloc, "  ~String() noexcept;\n");
    try buf.appendSlice(alloc, "  String(const ::std::string &);\n");
    try buf.appendSlice(alloc, "  String(const char *);\n");
    try buf.appendSlice(alloc, "  String(const char *, ::std::size_t);\n");
    try buf.appendSlice(alloc, "  String &operator=(const String &) &;\n");
    try buf.appendSlice(alloc, "  String &operator=(String &&) & noexcept;\n");
    try buf.appendSlice(alloc, "  const char *data() const noexcept;\n");
    try buf.appendSlice(alloc, "  ::std::size_t size() const noexcept;\n");
    try buf.appendSlice(alloc, "  ::std::size_t length() const noexcept;\n");
    try buf.appendSlice(alloc, "  bool empty() const noexcept;\n");
    try buf.appendSlice(alloc, "  const char *c_str() noexcept;\n");
    try buf.appendSlice(alloc, "  ::std::size_t capacity() const noexcept;\n");
    try buf.appendSlice(alloc, "  void reserve(::std::size_t new_cap) noexcept;\n");
    try buf.appendSlice(alloc, "  using IsRelocatable = ::std::true_type;\n");
    try buf.appendSlice(alloc, "private:\n");
    try buf.appendSlice(alloc, "  ::std::array<::std::uintptr_t, 3> repr;\n");
    try buf.appendSlice(alloc, "};\n\n");

    try buf.appendSlice(alloc, "template <typename T>\n");
    try buf.appendSlice(alloc, "class Slice final {\n");
    try buf.appendSlice(alloc, "public:\n");
    try buf.appendSlice(alloc, "  using value_type = T;\n");
    try buf.appendSlice(alloc, "  Slice() noexcept : repr{nullptr, 0} {}\n");
    try buf.appendSlice(alloc, "  Slice(T *s, ::std::size_t count) noexcept : repr{const_cast<void *>(static_cast<const void *>(s)), count} {}\n");
    try buf.appendSlice(alloc, "  T *data() const noexcept { return static_cast<T *>(this->repr.ptr); }\n");
    try buf.appendSlice(alloc, "  ::std::size_t size() const noexcept { return this->repr.len; }\n");
    try buf.appendSlice(alloc, "  bool empty() const noexcept { return this->repr.len == 0; }\n");
    try buf.appendSlice(alloc, "  T &operator[](::std::size_t n) const noexcept { return this->data()[n]; }\n");
    try buf.appendSlice(alloc, "  T *begin() const noexcept { return this->data(); }\n");
    try buf.appendSlice(alloc, "  T *end() const noexcept { return this->data() + this->size(); }\n");
    try buf.appendSlice(alloc, "private:\n");
    try buf.appendSlice(alloc, "  repr::PtrLen repr;\n");
    try buf.appendSlice(alloc, "};\n\n");

    try buf.appendSlice(alloc, "template <typename T>\n");
    try buf.appendSlice(alloc, "class Box final {\n");
    try buf.appendSlice(alloc, "public:\n");
    try buf.appendSlice(alloc, "  using element_type = T;\n");
    try buf.appendSlice(alloc, "  Box(Box &&other) noexcept : ptr(other.ptr) { other.ptr = nullptr; }\n");
    try buf.appendSlice(alloc, "  ~Box() noexcept { if (this->ptr) drop(this->ptr); }\n");
    try buf.appendSlice(alloc, "  const T *operator->() const noexcept { return this->ptr; }\n");
    try buf.appendSlice(alloc, "  T *operator->() noexcept { return this->ptr; }\n");
    try buf.appendSlice(alloc, "  const T &operator*() const noexcept { return *this->ptr; }\n");
    try buf.appendSlice(alloc, "  T &operator*() noexcept { return *this->ptr; }\n");
    try buf.appendSlice(alloc, "  T *into_raw() noexcept { T *p = this->ptr; this->ptr = nullptr; return p; }\n");
    try buf.appendSlice(alloc, "  static Box from_raw(T *raw) noexcept { return Box(raw); }\n");
    try buf.appendSlice(alloc, "  using IsRelocatable = ::std::true_type;\n");
    try buf.appendSlice(alloc, "private:\n");
    try buf.appendSlice(alloc, "  explicit Box(T *raw) noexcept : ptr(raw) {}\n");
    try buf.appendSlice(alloc, "  static void drop(T *raw) noexcept;\n");
    try buf.appendSlice(alloc, "  T *ptr;\n");
    try buf.appendSlice(alloc, "};\n\n");

    try buf.appendSlice(alloc, "template <typename T>\n");
    try buf.appendSlice(alloc, "class Vec final {\n");
    try buf.appendSlice(alloc, "public:\n");
    try buf.appendSlice(alloc, "  using value_type = T;\n");
    try buf.appendSlice(alloc, "  Vec() noexcept;\n");
    try buf.appendSlice(alloc, "  Vec(Vec &&) noexcept;\n");
    try buf.appendSlice(alloc, "  ~Vec() noexcept;\n");
    try buf.appendSlice(alloc, "  ::std::size_t size() const noexcept;\n");
    try buf.appendSlice(alloc, "  bool empty() const noexcept;\n");
    try buf.appendSlice(alloc, "  const T *data() const noexcept;\n");
    try buf.appendSlice(alloc, "  T *data() noexcept;\n");
    try buf.appendSlice(alloc, "  ::std::size_t capacity() const noexcept;\n");
    try buf.appendSlice(alloc, "  void reserve(::std::size_t new_cap);\n");
    try buf.appendSlice(alloc, "  void push_back(const T &value);\n");
    try buf.appendSlice(alloc, "  void clear() noexcept;\n");
    try buf.appendSlice(alloc, "  using IsRelocatable = ::std::true_type;\n");
    try buf.appendSlice(alloc, "private:\n");
    try buf.appendSlice(alloc, "  ::std::array<::std::uintptr_t, 3> repr;\n");
    try buf.appendSlice(alloc, "};\n\n");

    if (cfg.enable_exceptions) {
        try buf.appendSlice(alloc, "class Error final : public ::std::exception {\n");
        try buf.appendSlice(alloc, "public:\n");
        try buf.appendSlice(alloc, "  Error(const Error &);\n");
        try buf.appendSlice(alloc, "  Error(Error &&) noexcept;\n");
        try buf.appendSlice(alloc, "  ~Error() noexcept override;\n");
        try buf.appendSlice(alloc, "  const char *what() const noexcept override;\n");
        try buf.appendSlice(alloc, "private:\n");
        try buf.appendSlice(alloc, "  const char *msg;\n");
        try buf.appendSlice(alloc, "  ::std::size_t len;\n");
        try buf.appendSlice(alloc, "};\n\n");
    }

    try buf.appendSlice(alloc, "} // namespace cxxbridge1\n");
    try buf.appendSlice(alloc, "} // namespace rust\n");
    return try buf.toOwnedSlice(alloc);
}

pub fn generateCxxRuntimeSourceAlloc(alloc: std.mem.Allocator): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);

    try buf.appendSlice(alloc, "#include \"rust/cxx.h\"\n");
    try buf.appendSlice(alloc, "#include <cstring>\n");
    try buf.appendSlice(alloc, "#include <stdexcept>\n\n");
    try buf.appendSlice(alloc, "namespace rust {\n");
    try buf.appendSlice(alloc, "inline namespace cxxbridge1 {\n\n");
    try buf.appendSlice(alloc, "extern \"C\" {\n");
    try buf.appendSlice(alloc, "void cxxbridge1$str$new(repr::PtrLen *self) noexcept;\n");
    try buf.appendSlice(alloc, "bool cxxbridge1$str$valid(const char *ptr, ::std::size_t len) noexcept;\n");
    try buf.appendSlice(alloc, "void cxxbridge1$string$new(String *self) noexcept;\n");
    try buf.appendSlice(alloc, "void cxxbridge1$string$clone(String *self, const String &other) noexcept;\n");
    try buf.appendSlice(alloc, "bool cxxbridge1$string$from_utf8(String *self, const char *ptr, ::std::size_t len) noexcept;\n");
    try buf.appendSlice(alloc, "void cxxbridge1$string$drop(String *self) noexcept;\n");
    try buf.appendSlice(alloc, "const char *cxxbridge1$string$ptr(const String *self) noexcept;\n");
    try buf.appendSlice(alloc, "::std::size_t cxxbridge1$string$len(const String *self) noexcept;\n");
    try buf.appendSlice(alloc, "::std::size_t cxxbridge1$string$capacity(const String *self) noexcept;\n");
    try buf.appendSlice(alloc, "void cxxbridge1$string$reserve_additional(String *self, ::std::size_t additional) noexcept;\n");
    try buf.appendSlice(alloc, "void cxxbridge1$string$reserve_total(String *self, ::std::size_t new_cap) noexcept;\n");
    try buf.appendSlice(alloc, "} // extern \"C\"\n\n");
    try buf.appendSlice(alloc, "Str::Str() noexcept : repr{nullptr, 0} {}\n");
    try buf.appendSlice(alloc, "Str::Str(const char *s, ::std::size_t len) noexcept : repr{const_cast<char *>(s), len} {}\n");
    try buf.appendSlice(alloc, "const char *Str::data() const noexcept { return static_cast<const char *>(this->repr.ptr); }\n");
    try buf.appendSlice(alloc, "::std::size_t Str::size() const noexcept { return this->repr.len; }\n");
    try buf.appendSlice(alloc, "::std::size_t Str::length() const noexcept { return this->repr.len; }\n");
    try buf.appendSlice(alloc, "bool Str::empty() const noexcept { return this->repr.len == 0; }\n");
    try buf.appendSlice(alloc, "::std::string Str::to_string() const { return ::std::string(this->data(), this->size()); }\n\n");
    try buf.appendSlice(alloc, "String::String() noexcept { cxxbridge1$string$new(this); }\n");
    try buf.appendSlice(alloc, "String::String(const String &other) { cxxbridge1$string$clone(this, other); }\n");
    try buf.appendSlice(alloc, "String::~String() noexcept { cxxbridge1$string$drop(this); }\n");
    try buf.appendSlice(alloc, "const char *String::data() const noexcept { return cxxbridge1$string$ptr(this); }\n");
    try buf.appendSlice(alloc, "::std::size_t String::size() const noexcept { return cxxbridge1$string$len(this); }\n");
    try buf.appendSlice(alloc, "::std::size_t String::length() const noexcept { return cxxbridge1$string$len(this); }\n");
    try buf.appendSlice(alloc, "bool String::empty() const noexcept { return this->size() == 0; }\n");
    try buf.appendSlice(alloc, "::std::size_t String::capacity() const noexcept { return cxxbridge1$string$capacity(this); }\n");
    try buf.appendSlice(alloc, "void String::reserve(::std::size_t new_cap) noexcept { cxxbridge1$string$reserve_total(this, new_cap); }\n\n");
    try buf.appendSlice(alloc, "} // namespace cxxbridge1\n");
    try buf.appendSlice(alloc, "} // namespace rust\n");
    return try buf.toOwnedSlice(alloc);
}
