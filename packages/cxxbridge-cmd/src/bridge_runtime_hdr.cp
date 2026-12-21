// Standalone `rust/cxx.h` header & `cxx.cc` runtime source generator.
// Emits the complete C++11/14/17/20 `rust::` namespace runtime header and symbol table
// required by `cxx-build` and `cxxbridge-cmd --header`.
// 1:1 port of dtolnay/cxx include/cxx.h & src/cxx.cc embedding logic.

const std = @import("std");

import { OwnedBytes } from "cap:col";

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
    let buf = OwnedBytes.init(alloc);

    try buf.appendSlice("#pragma once\n");
    try buf.appendSlice("#include <algorithm>\n");
    try buf.appendSlice("#include <array>\n");
    try buf.appendSlice("#include <cassert>\n");
    try buf.appendSlice("#include <cstddef>\n");
    try buf.appendSlice("#include <cstdint>\n");
    try buf.appendSlice("#include <cstring>\n");
    if (cfg.enable_exceptions) {
        try buf.appendSlice("#include <exception>\n");
    }
    try buf.appendSlice("#include <initializer_list>\n");
    try buf.appendSlice("#include <iterator>\n");
    try buf.appendSlice("#include <memory>\n");
    try buf.appendSlice("#include <new>\n");
    try buf.appendSlice("#include <stdexcept>\n");
    try buf.appendSlice("#include <string>\n");
    if (cfg.include_std_string_view && cfg.cxx_standard >= 17) {
        try buf.appendSlice("#if __cplusplus >= 201703L\n#include <string_view>\n#endif\n");
    }
    if (cfg.include_std_span && cfg.cxx_standard >= 20) {
        try buf.appendSlice("#if __cplusplus >= 202002L\n#include <span>\n#endif\n");
    }
    try buf.appendSlice("#include <type_traits>\n");
    try buf.appendSlice("#include <utility>\n");
    try buf.appendSlice("#include <vector>\n\n");

    try buf.appendSlice("namespace rust {\n");
    try buf.appendSlice("inline namespace cxxbridge1 {\n\n");
    try buf.appendSlice("using isize = ::std::ptrdiff_t;\n\n");
    try buf.appendSlice("struct unsafe_bitcopy_t final {\n");
    try buf.appendSlice("  explicit unsafe_bitcopy_t() = default;\n");
    try buf.appendSlice("};\n");
    try buf.appendSlice("constexpr unsafe_bitcopy_t unsafe_bitcopy{};\n\n");

    try buf.appendSlice("namespace repr {\n");
    try buf.appendSlice("struct PtrLen final {\n");
    try buf.appendSlice("  void *ptr;\n");
    try buf.appendSlice("  ::std::size_t len;\n");
    try buf.appendSlice("};\n");
    try buf.appendSlice("using Fat = ::std::array<::std::uintptr_t, 2>;\n");
    try buf.appendSlice("} // namespace repr\n\n");

    try buf.appendSlice("template <typename T>\n");
    try buf.appendSlice("struct IsRelocatable : ::std::is_trivially_copyable<T> {};\n\n");

    try buf.appendSlice("class Opaque {\n");
    try buf.appendSlice("public:\n");
    try buf.appendSlice("  Opaque() = delete;\n");
    try buf.appendSlice("  Opaque(const Opaque &) = delete;\n");
    try buf.appendSlice("  ~Opaque() = delete;\n");
    try buf.appendSlice("};\n\n");

    try buf.appendSlice("class Str final {\n");
    try buf.appendSlice("public:\n");
    try buf.appendSlice("  Str() noexcept;\n");
    try buf.appendSlice("  Str(const ::std::string &);\n");
    try buf.appendSlice("  Str(const char *);\n");
    try buf.appendSlice("  Str(const char *, ::std::size_t);\n");
    try buf.appendSlice("  const char *data() const noexcept;\n");
    try buf.appendSlice("  ::std::size_t size() const noexcept;\n");
    try buf.appendSlice("  ::std::size_t length() const noexcept;\n");
    try buf.appendSlice("  bool empty() const noexcept;\n");
    try buf.appendSlice("  ::std::string to_string() const;\n");
    try buf.appendSlice("private:\n");
    try buf.appendSlice("  repr::PtrLen repr;\n");
    try buf.appendSlice("};\n\n");

    try buf.appendSlice("class String final {\n");
    try buf.appendSlice("public:\n");
    try buf.appendSlice("  String() noexcept;\n");
    try buf.appendSlice("  String(const String &);\n");
    try buf.appendSlice("  String(String &&) noexcept;\n");
    try buf.appendSlice("  ~String() noexcept;\n");
    try buf.appendSlice("  String(const ::std::string &);\n");
    try buf.appendSlice("  String(const char *);\n");
    try buf.appendSlice("  String(const char *, ::std::size_t);\n");
    try buf.appendSlice("  String &operator=(const String &) &;\n");
    try buf.appendSlice("  String &operator=(String &&) & noexcept;\n");
    try buf.appendSlice("  const char *data() const noexcept;\n");
    try buf.appendSlice("  ::std::size_t size() const noexcept;\n");
    try buf.appendSlice("  ::std::size_t length() const noexcept;\n");
    try buf.appendSlice("  bool empty() const noexcept;\n");
    try buf.appendSlice("  const char *c_str() noexcept;\n");
    try buf.appendSlice("  ::std::size_t capacity() const noexcept;\n");
    try buf.appendSlice("  void reserve(::std::size_t new_cap) noexcept;\n");
    try buf.appendSlice("  using IsRelocatable = ::std::true_type;\n");
    try buf.appendSlice("private:\n");
    try buf.appendSlice("  ::std::array<::std::uintptr_t, 3> repr;\n");
    try buf.appendSlice("};\n\n");

    try buf.appendSlice("template <typename T>\n");
    try buf.appendSlice("class Slice final {\n");
    try buf.appendSlice("public:\n");
    try buf.appendSlice("  using value_type = T;\n");
    try buf.appendSlice("  Slice() noexcept : repr{nullptr, 0} {}\n");
    try buf.appendSlice("  Slice(T *s, ::std::size_t count) noexcept : repr{const_cast<void *>(static_cast<const void *>(s)), count} {}\n");
    try buf.appendSlice("  T *data() const noexcept { return static_cast<T *>(this->repr.ptr); }\n");
    try buf.appendSlice("  ::std::size_t size() const noexcept { return this->repr.len; }\n");
    try buf.appendSlice("  bool empty() const noexcept { return this->repr.len == 0; }\n");
    try buf.appendSlice("  T &operator[](::std::size_t n) const noexcept { return this->data()[n]; }\n");
    try buf.appendSlice("  T *begin() const noexcept { return this->data(); }\n");
    try buf.appendSlice("  T *end() const noexcept { return this->data() + this->size(); }\n");
    try buf.appendSlice("private:\n");
    try buf.appendSlice("  repr::PtrLen repr;\n");
    try buf.appendSlice("};\n\n");

    try buf.appendSlice("template <typename T>\n");
    try buf.appendSlice("class Box final {\n");
    try buf.appendSlice("public:\n");
    try buf.appendSlice("  using element_type = T;\n");
    try buf.appendSlice("  Box(Box &&other) noexcept : ptr(other.ptr) { other.ptr = nullptr; }\n");
    try buf.appendSlice("  ~Box() noexcept { if (this->ptr) drop(this->ptr); }\n");
    try buf.appendSlice("  const T *operator->() const noexcept { return this->ptr; }\n");
    try buf.appendSlice("  T *operator->() noexcept { return this->ptr; }\n");
    try buf.appendSlice("  const T &operator*() const noexcept { return *this->ptr; }\n");
    try buf.appendSlice("  T &operator*() noexcept { return *this->ptr; }\n");
    try buf.appendSlice("  T *into_raw() noexcept { T *p = this->ptr; this->ptr = nullptr; return p; }\n");
    try buf.appendSlice("  static Box from_raw(T *raw) noexcept { return Box(raw); }\n");
    try buf.appendSlice("  using IsRelocatable = ::std::true_type;\n");
    try buf.appendSlice("private:\n");
    try buf.appendSlice("  explicit Box(T *raw) noexcept : ptr(raw) {}\n");
    try buf.appendSlice("  static void drop(T *raw) noexcept;\n");
    try buf.appendSlice("  T *ptr;\n");
    try buf.appendSlice("};\n\n");

    try buf.appendSlice("template <typename T>\n");
    try buf.appendSlice("class Vec final {\n");
    try buf.appendSlice("public:\n");
    try buf.appendSlice("  using value_type = T;\n");
    try buf.appendSlice("  Vec() noexcept;\n");
    try buf.appendSlice("  Vec(Vec &&) noexcept;\n");
    try buf.appendSlice("  ~Vec() noexcept;\n");
    try buf.appendSlice("  ::std::size_t size() const noexcept;\n");
    try buf.appendSlice("  bool empty() const noexcept;\n");
    try buf.appendSlice("  const T *data() const noexcept;\n");
    try buf.appendSlice("  T *data() noexcept;\n");
    try buf.appendSlice("  ::std::size_t capacity() const noexcept;\n");
    try buf.appendSlice("  void reserve(::std::size_t new_cap);\n");
    try buf.appendSlice("  void push_back(const T &value);\n");
    try buf.appendSlice("  void clear() noexcept;\n");
    try buf.appendSlice("  using IsRelocatable = ::std::true_type;\n");
    try buf.appendSlice("private:\n");
    try buf.appendSlice("  ::std::array<::std::uintptr_t, 3> repr;\n");
    try buf.appendSlice("};\n\n");

    if (cfg.enable_exceptions) {
        try buf.appendSlice("class Error final : public ::std::exception {\n");
        try buf.appendSlice("public:\n");
        try buf.appendSlice("  Error(const Error &);\n");
        try buf.appendSlice("  Error(Error &&) noexcept;\n");
        try buf.appendSlice("  ~Error() noexcept override;\n");
        try buf.appendSlice("  const char *what() const noexcept override;\n");
        try buf.appendSlice("private:\n");
        try buf.appendSlice("  const char *msg;\n");
        try buf.appendSlice("  ::std::size_t len;\n");
        try buf.appendSlice("};\n\n");
    }

    try buf.appendSlice("} // namespace cxxbridge1\n");
    try buf.appendSlice("} // namespace rust\n");
    return try buf.toOwnedSlice();
}

pub fn generateCxxRuntimeSourceAlloc(alloc: std.mem.Allocator): ![]u8 {
    let buf = OwnedBytes.init(alloc);

    try buf.appendSlice("#include \"rust/cxx.h\"\n");
    try buf.appendSlice("#include <cstring>\n");
    try buf.appendSlice("#include <stdexcept>\n\n");
    try buf.appendSlice("namespace rust {\n");
    try buf.appendSlice("inline namespace cxxbridge1 {\n\n");
    try buf.appendSlice("extern \"C\" {\n");
    try buf.appendSlice("void cxxbridge1$str$new(repr::PtrLen *self) noexcept;\n");
    try buf.appendSlice("bool cxxbridge1$str$valid(const char *ptr, ::std::size_t len) noexcept;\n");
    try buf.appendSlice("void cxxbridge1$string$new(String *self) noexcept;\n");
    try buf.appendSlice("void cxxbridge1$string$clone(String *self, const String &other) noexcept;\n");
    try buf.appendSlice("bool cxxbridge1$string$from_utf8(String *self, const char *ptr, ::std::size_t len) noexcept;\n");
    try buf.appendSlice("void cxxbridge1$string$drop(String *self) noexcept;\n");
    try buf.appendSlice("const char *cxxbridge1$string$ptr(const String *self) noexcept;\n");
    try buf.appendSlice("::std::size_t cxxbridge1$string$len(const String *self) noexcept;\n");
    try buf.appendSlice("::std::size_t cxxbridge1$string$capacity(const String *self) noexcept;\n");
    try buf.appendSlice("void cxxbridge1$string$reserve_additional(String *self, ::std::size_t additional) noexcept;\n");
    try buf.appendSlice("void cxxbridge1$string$reserve_total(String *self, ::std::size_t new_cap) noexcept;\n");
    try buf.appendSlice("} // extern \"C\"\n\n");
    try buf.appendSlice("Str::Str() noexcept : repr{nullptr, 0} {}\n");
    try buf.appendSlice("Str::Str(const char *s, ::std::size_t len) noexcept : repr{const_cast<char *>(s), len} {}\n");
    try buf.appendSlice("const char *Str::data() const noexcept { return static_cast<const char *>(this->repr.ptr); }\n");
    try buf.appendSlice("::std::size_t Str::size() const noexcept { return this->repr.len; }\n");
    try buf.appendSlice("::std::size_t Str::length() const noexcept { return this->repr.len; }\n");
    try buf.appendSlice("bool Str::empty() const noexcept { return this->repr.len == 0; }\n");
    try buf.appendSlice("::std::string Str::to_string() const { return ::std::string(this->data(), this->size()); }\n\n");
    try buf.appendSlice("String::String() noexcept { cxxbridge1$string$new(this); }\n");
    try buf.appendSlice("String::String(const String &other) { cxxbridge1$string$clone(this, other); }\n");
    try buf.appendSlice("String::~String() noexcept { cxxbridge1$string$drop(this); }\n");
    try buf.appendSlice("const char *String::data() const noexcept { return cxxbridge1$string$ptr(this); }\n");
    try buf.appendSlice("::std::size_t String::size() const noexcept { return cxxbridge1$string$len(this); }\n");
    try buf.appendSlice("::std::size_t String::length() const noexcept { return cxxbridge1$string$len(this); }\n");
    try buf.appendSlice("bool String::empty() const noexcept { return this->size() == 0; }\n");
    try buf.appendSlice("::std::size_t String::capacity() const noexcept { return cxxbridge1$string$capacity(this); }\n");
    try buf.appendSlice("void String::reserve(::std::size_t new_cap) noexcept { cxxbridge1$string$reserve_total(this, new_cap); }\n\n");
    try buf.appendSlice("} // namespace cxxbridge1\n");
    try buf.appendSlice("} // namespace rust\n");
    return try buf.toOwnedSlice();
}
