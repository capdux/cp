// Built-in C++ runtime type & helper code generator (`rust::Str`, `rust::String`,
// `rust::Slice<T>`, `rust::Vec<T>`, `rust::Box<T>`, `rust::Fn<Sig>`, `rust::Error`,
// `rust::isize`, `rust::repr::PtrLen`, `rust::behavior::trycatch`).
// 1:1 port of dtolnay/cxx bridge/builtin.rs.

const std = @import("std");
import { Content, GuardEmitter, OutFile } from "./bridge_out.cp";
import { TypesIndex } from "./syntax_symbols.cp";

pub struct BuiltinFlags {
    pub rust_str: bool;
    pub rust_string: bool;
    pub rust_slice: bool;
    pub rust_vec: bool;
    pub rust_box: bool;
    pub rust_fn: bool;
    pub rust_error: bool;
    pub rust_isize: bool;
    pub ptr_len: bool;
    pub trycatch: bool;
    pub relocatable: bool;
    pub unsafe_bitcopy: bool;
    pub cxx_string_helpers: bool;

    pub static fn fromTypesIndex(types: TypesIndex): BuiltinFlags {
        const needs_ptr_len = types.has_rust_str || types.has_rust_slice || types.has_exception;
        return BuiltinFlags{
            .rust_str = types.has_rust_str,
            .rust_string = types.has_rust_string,
            .rust_slice = types.has_rust_slice,
            .rust_vec = types.has_rust_vec,
            .rust_box = types.has_rust_box,
            .rust_fn = types.has_rust_fn,
            .rust_error = types.has_exception,
            .rust_isize = types.has_cstddef,
            .ptr_len = needs_ptr_len,
            .trycatch = types.has_exception,
            .relocatable = types.has_rust_vec || types.has_rust_box || types.has_rust_string,
            .unsafe_bitcopy = types.has_rust_string || types.has_rust_vec || types.has_rust_box,
            .cxx_string_helpers = types.has_cxx_string,
        };
    }

    pub fn anyEnabled(): bool {
        return _.rust_str
            || _.rust_string
            || _.rust_slice
            || _.rust_vec
            || _.rust_box
            || _.rust_fn
            || _.rust_error
            || _.rust_isize
            || _.ptr_len
            || _.trycatch
            || _.relocatable
            || _.cxx_string_helpers;
    }
}

pub fn writeBuiltinsHeader(alloc: std.mem.Allocator, out: *OutFile, flags: BuiltinFlags): !void {
    if (!flags.anyEnabled()) {
        return;
    }

    out.includes.cstddef = true;
    out.includes.cstdint = true;
    if (flags.rust_str || flags.rust_string) {
        out.includes.string = true;
    }
    if (flags.rust_error || flags.trycatch) {
        out.includes.exception = true;
    }
    if (flags.rust_vec || flags.rust_slice) {
        out.includes.iterator = true;
        out.includes.type_traits = true;
    }

    let g = try GuardEmitter.create(alloc, "RUST_BUILTINS");
    defer g.deinit(alloc);

    try out.front.nextSection(alloc);
    try g.open(alloc, &out.front);
    try out.front.writeLine(alloc, "namespace rust {");
    try out.front.writeLine(alloc, "inline namespace cxxbridge1 {");

    if (flags.rust_isize) {
        try out.front.writeLine(alloc, "using isize = ::std::ptrdiff_t;");
    }

    if (flags.unsafe_bitcopy) {
        try out.front.writeLine(alloc, "struct unsafe_bitcopy_t final {");
        try out.front.writeLine(alloc, "  explicit unsafe_bitcopy_t() = default;");
        try out.front.writeLine(alloc, "};");
        try out.front.writeLine(alloc, "constexpr unsafe_bitcopy_t unsafe_bitcopy{};");
    }

    if (flags.ptr_len) {
        try out.front.writeLine(alloc, "namespace repr {");
        try out.front.writeLine(alloc, "struct PtrLen final {");
        try out.front.writeLine(alloc, "  void *ptr;");
        try out.front.writeLine(alloc, "  ::std::size_t len;");
        try out.front.writeLine(alloc, "};");
        try out.front.writeLine(alloc, "} // namespace repr");
    }

    if (flags.relocatable) {
        try out.front.writeLine(alloc, "template <typename T>");
        try out.front.writeLine(alloc, "struct IsRelocatable : ::std::is_trivially_copyable<T> {};");
    }

    if (flags.rust_str) {
        try writeRustStrDecl(alloc, &out.front);
    }
    if (flags.rust_string) {
        try writeRustStringDecl(alloc, &out.front);
    }
    if (flags.rust_slice) {
        try writeRustSliceDecl(alloc, &out.front);
    }
    if (flags.rust_box) {
        try writeRustBoxDecl(alloc, &out.front);
    }
    if (flags.rust_vec) {
        try writeRustVecDecl(alloc, &out.front);
    }
    if (flags.rust_fn) {
        try writeRustFnDecl(alloc, &out.front);
    }
    if (flags.rust_error) {
        try writeRustErrorDecl(alloc, &out.front);
    }

    try out.front.writeLine(alloc, "} // namespace cxxbridge1");
    try out.front.writeLine(alloc, "} // namespace rust");
    try g.close(alloc, &out.front);
}

fn writeRustStrDecl(alloc: std.mem.Allocator, c: *Content): !void {
    try c.writeLine(alloc, "class Str final {");
    try c.writeLine(alloc, "public:");
    try c.writeLine(alloc, "  Str() noexcept : repr{nullptr, 0} {}");
    try c.writeLine(alloc, "  Str(const char *s, ::std::size_t len) noexcept : repr{const_cast<char *>(s), len} {}");
    try c.writeLine(alloc, "  const char *data() const noexcept { return static_cast<const char *>(this->repr.ptr); }");
    try c.writeLine(alloc, "  ::std::size_t size() const noexcept { return this->repr.len; }");
    try c.writeLine(alloc, "  ::std::size_t length() const noexcept { return this->repr.len; }");
    try c.writeLine(alloc, "  bool empty() const noexcept { return this->repr.len == 0; }");
    try c.writeLine(alloc, "  ::std::string to_string() const { return ::std::string(this->data(), this->size()); }");
    try c.writeLine(alloc, "private:");
    try c.writeLine(alloc, "  repr::PtrLen repr;");
    try c.writeLine(alloc, "};");
}

fn writeRustStringDecl(alloc: std.mem.Allocator, c: *Content): !void {
    try c.writeLine(alloc, "class String final {");
    try c.writeLine(alloc, "public:");
    try c.writeLine(alloc, "  String() noexcept;");
    try c.writeLine(alloc, "  String(const String &);");
    try c.writeLine(alloc, "  String(String &&) noexcept;");
    try c.writeLine(alloc, "  ~String() noexcept;");
    try c.writeLine(alloc, "  String(const ::std::string &);");
    try c.writeLine(alloc, "  String(const char *);");
    try c.writeLine(alloc, "  String(const char *, ::std::size_t);");
    try c.writeLine(alloc, "  const char *data() const noexcept;");
    try c.writeLine(alloc, "  ::std::size_t size() const noexcept;");
    try c.writeLine(alloc, "  ::std::size_t length() const noexcept;");
    try c.writeLine(alloc, "  bool empty() const noexcept;");
    try c.writeLine(alloc, "  const char *c_str() noexcept;");
    try c.writeLine(alloc, "  ::std::size_t capacity() const noexcept;");
    try c.writeLine(alloc, "  void reserve(::std::size_t new_cap) noexcept;");
    try c.writeLine(alloc, "private:");
    try c.writeLine(alloc, "  ::std::array<::std::uintptr_t, 3> repr;");
    try c.writeLine(alloc, "};");
}

fn writeRustSliceDecl(alloc: std.mem.Allocator, c: *Content): !void {
    try c.writeLine(alloc, "template <typename T>");
    try c.writeLine(alloc, "class Slice final {");
    try c.writeLine(alloc, "public:");
    try c.writeLine(alloc, "  using value_type = T;");
    try c.writeLine(alloc, "  Slice() noexcept : repr{nullptr, 0} {}");
    try c.writeLine(alloc, "  Slice(T *ptr, ::std::size_t len) noexcept : repr{const_cast<void *>(static_cast<const void *>(ptr)), len} {}");
    try c.writeLine(alloc, "  T *data() const noexcept { return static_cast<T *>(this->repr.ptr); }");
    try c.writeLine(alloc, "  ::std::size_t size() const noexcept { return this->repr.len; }");
    try c.writeLine(alloc, "  bool empty() const noexcept { return this->repr.len == 0; }");
    try c.writeLine(alloc, "  T &operator[](::std::size_t n) const noexcept { return this->data()[n]; }");
    try c.writeLine(alloc, "  T *begin() const noexcept { return this->data(); }");
    try c.writeLine(alloc, "  T *end() const noexcept { return this->data() + this->size(); }");
    try c.writeLine(alloc, "private:");
    try c.writeLine(alloc, "  repr::PtrLen repr;");
    try c.writeLine(alloc, "};");
}

fn writeRustBoxDecl(alloc: std.mem.Allocator, c: *Content): !void {
    try c.writeLine(alloc, "template <typename T>");
    try c.writeLine(alloc, "class Box final {");
    try c.writeLine(alloc, "public:");
    try c.writeLine(alloc, "  using element_type = T;");
    try c.writeLine(alloc, "  Box(Box &&other) noexcept : ptr(other.ptr) { other.ptr = nullptr; }");
    try c.writeLine(alloc, "  ~Box() noexcept { if (this->ptr) { drop(this->ptr); } }");
    try c.writeLine(alloc, "  const T *operator->() const noexcept { return this->ptr; }");
    try c.writeLine(alloc, "  T *operator->() noexcept { return this->ptr; }");
    try c.writeLine(alloc, "  const T &operator*() const noexcept { return *this->ptr; }");
    try c.writeLine(alloc, "  T &operator*() noexcept { return *this->ptr; }");
    try c.writeLine(alloc, "  T *into_raw() noexcept { T *p = this->ptr; this->ptr = nullptr; return p; }");
    try c.writeLine(alloc, "  static Box from_raw(T *raw) noexcept { return Box(raw); }");
    try c.writeLine(alloc, "private:");
    try c.writeLine(alloc, "  explicit Box(T *raw) noexcept : ptr(raw) {}");
    try c.writeLine(alloc, "  static void drop(T *raw) noexcept;");
    try c.writeLine(alloc, "  T *ptr;");
    try c.writeLine(alloc, "};");
}

fn writeRustVecDecl(alloc: std.mem.Allocator, c: *Content): !void {
    try c.writeLine(alloc, "template <typename T>");
    try c.writeLine(alloc, "class Vec final {");
    try c.writeLine(alloc, "public:");
    try c.writeLine(alloc, "  using value_type = T;");
    try c.writeLine(alloc, "  Vec() noexcept;");
    try c.writeLine(alloc, "  Vec(Vec &&) noexcept;");
    try c.writeLine(alloc, "  ~Vec() noexcept;");
    try c.writeLine(alloc, "  ::std::size_t size() const noexcept;");
    try c.writeLine(alloc, "  bool empty() const noexcept { return this->size() == 0; }");
    try c.writeLine(alloc, "  const T *data() const noexcept;");
    try c.writeLine(alloc, "  T *data() noexcept;");
    try c.writeLine(alloc, "  ::std::size_t capacity() const noexcept;");
    try c.writeLine(alloc, "  void reserve(::std::size_t new_cap);");
    try c.writeLine(alloc, "  void push_back(const T &value);");
    try c.writeLine(alloc, "  void clear() noexcept;");
    try c.writeLine(alloc, "private:");
    try c.writeLine(alloc, "  ::std::array<::std::uintptr_t, 3> repr;");
    try c.writeLine(alloc, "};");
}

fn writeRustFnDecl(alloc: std.mem.Allocator, c: *Content): !void {
    try c.writeLine(alloc, "template <typename Signature>");
    try c.writeLine(alloc, "class Fn;");
    try c.writeLine(alloc, "template <typename Ret, typename... Args>");
    try c.writeLine(alloc, "class Fn<Ret(Args...)> final {");
    try c.writeLine(alloc, "public:");
    try c.writeLine(alloc, "  Ret operator()(Args... args) const;");
    try c.writeLine(alloc, "private:");
    try c.writeLine(alloc, "  Ret (*trampoline)(Args..., void *);");
    try c.writeLine(alloc, "  void *fn;");
    try c.writeLine(alloc, "};");
}

fn writeRustErrorDecl(alloc: std.mem.Allocator, c: *Content): !void {
    try c.writeLine(alloc, "class Error final : public ::std::exception {");
    try c.writeLine(alloc, "public:");
    try c.writeLine(alloc, "  Error(const Error &);");
    try c.writeLine(alloc, "  Error(Error &&) noexcept;");
    try c.writeLine(alloc, "  ~Error() noexcept override;");
    try c.writeLine(alloc, "  const char *what() const noexcept override;");
    try c.writeLine(alloc, "private:");
    try c.writeLine(alloc, "  const char *msg;");
    try c.writeLine(alloc, "  ::std::size_t len;");
    try c.writeLine(alloc, "};");
}

pub fn writeBuiltinsSource(alloc: std.mem.Allocator, out: *OutFile, flags: BuiltinFlags): !void {
    if (!flags.trycatch && !flags.cxx_string_helpers) {
        return;
    }

    try out.front.nextSection(alloc);
    try out.front.writeLine(alloc, "namespace rust {");
    try out.front.writeLine(alloc, "inline namespace cxxbridge1 {");
    try out.front.writeLine(alloc, "namespace {");

    if (flags.trycatch) {
        try out.front.writeLine(alloc, "extern \"C\" {");
        try out.front.writeLine(alloc, "const char *cxxbridge1$error(const char *ptr, ::std::size_t len) noexcept;");
        try out.front.writeLine(alloc, "}");
        try out.front.writeLine(alloc, "template <typename Try, typename Fail>");
        try out.front.writeLine(alloc, "static void trycatch(Try &&func, Fail &&fail) noexcept try {");
        try out.front.writeLine(alloc, "  func();");
        try out.front.writeLine(alloc, "} catch (const ::std::exception &e) {");
        try out.front.writeLine(alloc, "  fail(e.what());");
        try out.front.writeLine(alloc, "}");
    }

    try out.front.writeLine(alloc, "} // namespace");
    try out.front.writeLine(alloc, "} // namespace cxxbridge1");
    try out.front.writeLine(alloc, "} // namespace rust");
}
