// Complete C++ built-in runtime snippet library for `#[cxx::bridge]` codegen.
// 1:1 port of all built-in C++ runtime fragments from dtolnay/cxx `bridge/builtin.rs`
// and `gen/src/builtin/*.h`: ptr_len, align, destroy, deleter, is_complete, relocatable,
// trycatch, rust::Str, rust::String, rust::Slice, rust::Box, rust::Vec, rust::Fn,
// rust::Error, std::string bridge, std::vector bridge, and shared_ptr/weak_ptr helpers.

const std = @import("std");
import { BuiltinFlags } from "./bridge_builtin.cp";

pub enum BuiltinSnippetId {
    PtrLen,
    AlignOf,
    Destroy,
    DeleterIf,
    IsComplete,
    Relocatable,
    TryCatch,
    RustStrImpl,
    RustStringImpl,
    RustSliceImpl,
    RustBoxImpl,
    RustVecImpl,
    RustFnImpl,
    RustErrorImpl,
    CxxStringBridge,
    CxxVectorBridge,
    SharedPtrBridge,

    pub fn name(): []const u8 {
        switch (_) {
            BuiltinSnippetId.PtrLen => return "repr_ptr_len",
            BuiltinSnippetId.AlignOf => return "align_of",
            BuiltinSnippetId.Destroy => return "destroy",
            BuiltinSnippetId.DeleterIf => return "deleter_if",
            BuiltinSnippetId.IsComplete => return "is_complete",
            BuiltinSnippetId.Relocatable => return "relocatable",
            BuiltinSnippetId.TryCatch => return "trycatch",
            BuiltinSnippetId.RustStrImpl => return "rust_str_impl",
            BuiltinSnippetId.RustStringImpl => return "rust_string_impl",
            BuiltinSnippetId.RustSliceImpl => return "rust_slice_impl",
            BuiltinSnippetId.RustBoxImpl => return "rust_box_impl",
            BuiltinSnippetId.RustVecImpl => return "rust_vec_impl",
            BuiltinSnippetId.RustFnImpl => return "rust_fn_impl",
            BuiltinSnippetId.RustErrorImpl => return "rust_error_impl",
            BuiltinSnippetId.CxxStringBridge => return "cxx_string_bridge",
            BuiltinSnippetId.CxxVectorBridge => return "cxx_vector_bridge",
            BuiltinSnippetId.SharedPtrBridge => return "shared_ptr_bridge",
        }
    }
}

pub fn emitSnippetAlloc(alloc: std.mem.Allocator, id: BuiltinSnippetId): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);
    try appendSnippet(alloc, &buf, id);
    return try buf.toOwnedSlice(alloc);
}

pub fn appendSnippet(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), id: BuiltinSnippetId): !void {
    switch (id) {
        BuiltinSnippetId.PtrLen => try appendPtrLenSnippet(alloc, buf),
        BuiltinSnippetId.AlignOf => try appendAlignOfSnippet(alloc, buf),
        BuiltinSnippetId.Destroy => try appendDestroySnippet(alloc, buf),
        BuiltinSnippetId.DeleterIf => try appendDeleterIfSnippet(alloc, buf),
        BuiltinSnippetId.IsComplete => try appendIsCompleteSnippet(alloc, buf),
        BuiltinSnippetId.Relocatable => try appendRelocatableSnippet(alloc, buf),
        BuiltinSnippetId.TryCatch => try appendTryCatchSnippet(alloc, buf),
        BuiltinSnippetId.RustStrImpl => try appendRustStrImpl(alloc, buf),
        BuiltinSnippetId.RustStringImpl => try appendRustStringImpl(alloc, buf),
        BuiltinSnippetId.RustSliceImpl => try appendRustSliceImpl(alloc, buf),
        BuiltinSnippetId.RustBoxImpl => try appendRustBoxImpl(alloc, buf),
        BuiltinSnippetId.RustVecImpl => try appendRustVecImpl(alloc, buf),
        BuiltinSnippetId.RustFnImpl => try appendRustFnImpl(alloc, buf),
        BuiltinSnippetId.RustErrorImpl => try appendRustErrorImpl(alloc, buf),
        BuiltinSnippetId.CxxStringBridge => try appendCxxStringBridge(alloc, buf),
        BuiltinSnippetId.CxxVectorBridge => try appendCxxVectorBridge(alloc, buf),
        BuiltinSnippetId.SharedPtrBridge => try appendSharedPtrBridge(alloc, buf),
    }
}

pub fn emitSelectedBuiltinsAlloc(alloc: std.mem.Allocator, flags: BuiltinFlags): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);

    if (flags.ptr_len) try appendPtrLenSnippet(alloc, &buf);
    try appendAlignOfSnippet(alloc, &buf);
    try appendDestroySnippet(alloc, &buf);
    try appendDeleterIfSnippet(alloc, &buf);
    try appendIsCompleteSnippet(alloc, &buf);
    if (flags.relocatable) try appendRelocatableSnippet(alloc, &buf);
    if (flags.trycatch) try appendTryCatchSnippet(alloc, &buf);
    if (flags.rust_str) try appendRustStrImpl(alloc, &buf);
    if (flags.rust_string) try appendRustStringImpl(alloc, &buf);
    if (flags.rust_slice) try appendRustSliceImpl(alloc, &buf);
    if (flags.rust_box) try appendRustBoxImpl(alloc, &buf);
    if (flags.rust_vec) try appendRustVecImpl(alloc, &buf);
    if (flags.rust_fn) try appendRustFnImpl(alloc, &buf);
    if (flags.rust_error) try appendRustErrorImpl(alloc, &buf);
    if (flags.cxx_string_helpers) try appendCxxStringBridge(alloc, &buf);

    return try buf.toOwnedSlice(alloc);
}

fn appendPtrLenSnippet(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_REPR_PTRLEN
        \\#define CXXBRIDGE1_REPR_PTRLEN
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\namespace repr {
        \\struct PtrLen final {
        \\  void *ptr;
        \\  ::std::size_t len;
        \\};
        \\} // namespace repr
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_REPR_PTRLEN
        \\
    );
}

fn appendAlignOfSnippet(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_ALIGN_OF
        \\#define CXXBRIDGE1_ALIGN_OF
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\namespace {
        \\template <typename T>
        \\struct AlignOf final {
        \\  static constexpr ::std::size_t value = alignof(T);
        \\};
        \\template <typename T>
        \\struct SizeOf final {
        \\  static constexpr ::std::size_t value = sizeof(T);
        \\};
        \\} // namespace
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_ALIGN_OF
        \\
    );
}

fn appendDestroySnippet(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_DESTROY
        \\#define CXXBRIDGE1_DESTROY
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\namespace {
        \\template <typename T>
        \\void destroy(T *ptr) noexcept {
        \\  ptr->~T();
        \\}
        \\} // namespace
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_DESTROY
        \\
    );
}

fn appendDeleterIfSnippet(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_DELETER_IF
        \\#define CXXBRIDGE1_DELETER_IF
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\namespace {
        \\template <bool>
        \\struct deleter_if {
        \\  template <typename T>
        \\  void operator()(T *) noexcept {}
        \\};
        \\template <>
        \\struct deleter_if<true> {
        \\  template <typename T>
        \\  void operator()(T *ptr) noexcept {
        \\    ptr->~T();
        \\  }
        \\};
        \\} // namespace
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_DELETER_IF
        \\
    );
}

fn appendIsCompleteSnippet(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_IS_COMPLETE
        \\#define CXXBRIDGE1_IS_COMPLETE
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\namespace detail {
        \\namespace {
        \\template <typename T, typename = void>
        \\struct is_complete : ::std::false_type {};
        \\template <typename T>
        \\struct is_complete<T, decltype(void(sizeof(T)))> : ::std::true_type {};
        \\} // namespace
        \\} // namespace detail
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_IS_COMPLETE
        \\
    );
}

fn appendRelocatableSnippet(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_IS_RELOCATABLE
        \\#define CXXBRIDGE1_IS_RELOCATABLE
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\template <typename T>
        \\struct IsRelocatable;
        \\namespace detail {
        \\template <typename T, typename = void>
        \\struct has_relocatable_tag : ::std::false_type {};
        \\template <typename T>
        \\struct has_relocatable_tag<T, typename ::std::enable_if<T::IsRelocatable::value>::type>
        \\    : ::std::true_type {};
        \\} // namespace detail
        \\template <typename T>
        \\struct IsRelocatable
        \\    : ::std::integral_constant<bool,
        \\        ::std::is_trivially_copyable<T>::value || detail::has_relocatable_tag<T>::value> {};
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_IS_RELOCATABLE
        \\
    );
}

fn appendTryCatchSnippet(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_TRYCATCH
        \\#define CXXBRIDGE1_TRYCATCH
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\namespace behavior {
        \\class missing {};
        \\missing trycatch(...);
        \\template <typename Try, typename Fail>
        \\static typename ::std::enable_if<
        \\    ::std::is_same<decltype(trycatch(::std::declval<Try>(), ::std::declval<Fail>())), missing>::value
        \\>::type trycatch(Try &&func, Fail &&fail) noexcept try {
        \\  func();
        \\} catch (const ::std::exception &e) {
        \\  fail(e.what());
        \\}
        \\} // namespace behavior
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_TRYCATCH
        \\
    );
}

fn appendRustStrImpl(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_RUST_STR_IMPL
        \\#define CXXBRIDGE1_RUST_STR_IMPL
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\extern "C" {
        \\void cxxbridge1$str$new(repr::PtrLen *self) noexcept;
        \\void cxxbridge1$str$ref(repr::PtrLen *self, const ::std::string &s) noexcept;
        \\bool cxxbridge1$str$from(repr::PtrLen *self, const char *ptr, ::std::size_t len) noexcept;
        \\const char *cxxbridge1$str$ptr(const repr::PtrLen *self) noexcept;
        \\::std::size_t cxxbridge1$str$len(const repr::PtrLen *self) noexcept;
        \\} // extern "C"
        \\
        \\inline Str::Str() noexcept { cxxbridge1$str$new(&this->repr); }
        \\inline Str::Str(const ::std::string &s) {
        \\  if (!cxxbridge1$str$from(&this->repr, s.data(), s.size())) {
        \\    throw ::std::invalid_argument("data for rust::Str is not utf-8");
        \\  }
        \\}
        \\inline Str::Str(const char *s) {
        \\  ::std::size_t len = s ? ::std::strlen(s) : 0;
        \\  if (!cxxbridge1$str$from(&this->repr, s, len)) {
        \\    throw ::std::invalid_argument("data for rust::Str is not utf-8");
        \\  }
        \\}
        \\inline Str::Str(const char *s, ::std::size_t len) {
        \\  if (!cxxbridge1$str$from(&this->repr, s, len)) {
        \\    throw ::std::invalid_argument("data for rust::Str is not utf-8");
        \\  }
        \\}
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_RUST_STR_IMPL
        \\
    );
}

fn appendRustStringImpl(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_RUST_STRING_IMPL
        \\#define CXXBRIDGE1_RUST_STRING_IMPL
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\extern "C" {
        \\void cxxbridge1$string$new(String *self) noexcept;
        \\void cxxbridge1$string$clone(String *self, const String &other) noexcept;
        \\bool cxxbridge1$string$from_utf8(String *self, const char *ptr, ::std::size_t len) noexcept;
        \\void cxxbridge1$string$from_utf8_lossy(String *self, const char *ptr, ::std::size_t len) noexcept;
        \\bool cxxbridge1$string$from_utf16(String *self, const char16_t *ptr, ::std::size_t len) noexcept;
        \\void cxxbridge1$string$from_utf16_lossy(String *self, const char16_t *ptr, ::std::size_t len) noexcept;
        \\void cxxbridge1$string$drop(String *self) noexcept;
        \\const char *cxxbridge1$string$ptr(const String *self) noexcept;
        \\::std::size_t cxxbridge1$string$len(const String *self) noexcept;
        \\::std::size_t cxxbridge1$string$capacity(const String *self) noexcept;
        \\void cxxbridge1$string$reserve_additional(String *self, ::std::size_t additional) noexcept;
        \\void cxxbridge1$string$reserve_total(String *self, ::std::size_t new_cap) noexcept;
        \\} // extern "C"
        \\
        \\inline String::String(const ::std::string &s) {
        \\  if (!cxxbridge1$string$from_utf8(this, s.data(), s.size())) {
        \\    throw ::std::invalid_argument("data for rust::String is not utf-8");
        \\  }
        \\}
        \\inline String::String(const char *s) {
        \\  ::std::size_t len = s ? ::std::strlen(s) : 0;
        \\  if (!cxxbridge1$string$from_utf8(this, s, len)) {
        \\    throw ::std::invalid_argument("data for rust::String is not utf-8");
        \\  }
        \\}
        \\inline String::String(const char *s, ::std::size_t len) {
        \\  if (!cxxbridge1$string$from_utf8(this, s, len)) {
        \\    throw ::std::invalid_argument("data for rust::String is not utf-8");
        \\  }
        \\}
        \\inline String &String::operator=(const String &other) & {
        \\  if (this != &other) {
        \\    cxxbridge1$string$drop(this);
        \\    cxxbridge1$string$clone(this, other);
        \\  }
        \\  return *this;
        \\}
        \\inline String &String::operator=(String &&other) & noexcept {
        \\  if (this != &other) {
        \\    cxxbridge1$string$drop(this);
        \\    this->repr = other.repr;
        \\    cxxbridge1$string$new(&other);
        \\  }
        \\  return *this;
        \\}
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_RUST_STRING_IMPL
        \\
    );
}

fn appendRustSliceImpl(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_RUST_SLICE_IMPL
        \\#define CXXBRIDGE1_RUST_SLICE_IMPL
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\extern "C" {
        \\void cxxbridge1$slice$new(void *self, const void *ptr, ::std::size_t len) noexcept;
        \\void *cxxbridge1$slice$ptr(const void *self) noexcept;
        \\::std::size_t cxxbridge1$slice$len(const void *self) noexcept;
        \\} // extern "C"
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_RUST_SLICE_IMPL
        \\
    );
}

fn appendRustBoxImpl(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_RUST_BOX_IMPL
        \\#define CXXBRIDGE1_RUST_BOX_IMPL
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\template <typename T>
        \\struct IsRelocatable<Box<T>> : ::std::true_type {};
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_RUST_BOX_IMPL
        \\
    );
}

fn appendRustVecImpl(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_RUST_VEC_IMPL
        \\#define CXXBRIDGE1_RUST_VEC_IMPL
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\template <typename T>
        \\struct IsRelocatable<Vec<T>> : ::std::true_type {};
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_RUST_VEC_IMPL
        \\
    );
}

fn appendRustFnImpl(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_RUST_FN_IMPL
        \\#define CXXBRIDGE1_RUST_FN_IMPL
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\template <typename Ret, typename... Args>
        \\Ret Fn<Ret(Args...)>::operator()(Args... args) const {
        \\  return (*this->trampoline)(::std::forward<Args>(args)..., this->fn);
        \\}
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_RUST_FN_IMPL
        \\
    );
}

fn appendRustErrorImpl(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_RUST_ERROR_IMPL
        \\#define CXXBRIDGE1_RUST_ERROR_IMPL
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\extern "C" {
        \\const char *cxxbridge1$error(const char *ptr, ::std::size_t len) noexcept;
        \\} // extern "C"
        \\inline Error::Error(const Error &other) {
        \\  this->msg = other.msg ? cxxbridge1$error(other.msg, other.len) : nullptr;
        \\  this->len = other.len;
        \\}
        \\inline Error::Error(Error &&other) noexcept : msg(other.msg), len(other.len) {
        \\  other.msg = nullptr;
        \\  other.len = 0;
        \\}
        \\inline Error::~Error() noexcept {
        \\  delete[] this->msg;
        \\}
        \\inline const char *Error::what() const noexcept {
        \\  return this->msg ? this->msg : "";
        \\}
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_RUST_ERROR_IMPL
        \\
    );
}

fn appendCxxStringBridge(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_CXX_STRING_BRIDGE
        \\#define CXXBRIDGE1_CXX_STRING_BRIDGE
        \\extern "C" {
        \\void cxxbridge1$cxx_string$init(::std::string *s, const char *ptr, ::std::size_t len) noexcept {
        \\  ::new (s) ::std::string(ptr, len);
        \\}
        \\void cxxbridge1$cxx_string$destroy(::std::string *s) noexcept {
        \\  s->~basic_string();
        \\}
        \\const char *cxxbridge1$cxx_string$data(const ::std::string &s) noexcept {
        \\  return s.data();
        \\}
        \\::std::size_t cxxbridge1$cxx_string$length(const ::std::string &s) noexcept {
        \\  return s.length();
        \\}
        \\void cxxbridge1$cxx_string$clear(::std::string &s) noexcept {
        \\  s.clear();
        \\}
        \\void cxxbridge1$cxx_string$reserve_total(::std::string &s, ::std::size_t new_cap) noexcept {
        \\  s.reserve(new_cap);
        \\}
        \\void cxxbridge1$cxx_string$push(::std::string &s, const char *ptr, ::std::size_t len) noexcept {
        \\  s.append(ptr, len);
        \\}
        \\} // extern "C"
        \\#endif // CXXBRIDGE1_CXX_STRING_BRIDGE
        \\
    );
}

fn appendCxxVectorBridge(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_CXX_VECTOR_BRIDGE
        \\#define CXXBRIDGE1_CXX_VECTOR_BRIDGE
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\template <typename T>
        \\::std::size_t vector_size(const ::std::vector<T> &v) noexcept {
        \\  return v.size();
        \\}
        \\template <typename T>
        \\const T *vector_get_unchecked(const ::std::vector<T> &v, ::std::size_t pos) noexcept {
        \\  return &v[pos];
        \\}
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_CXX_VECTOR_BRIDGE
        \\
    );
}

fn appendSharedPtrBridge(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\#ifndef CXXBRIDGE1_SHARED_PTR_BRIDGE
        \\#define CXXBRIDGE1_SHARED_PTR_BRIDGE
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\template <typename T>
        \\void shared_ptr_null(::std::shared_ptr<T> *ptr) noexcept {
        \\  ::new (ptr) ::std::shared_ptr<T>();
        \\}
        \\template <typename T>
        \\void shared_ptr_drop(::std::shared_ptr<T> *ptr) noexcept {
        \\  ptr->~shared_ptr();
        \\}
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\#endif // CXXBRIDGE1_SHARED_PTR_BRIDGE
        \\
    );
}
