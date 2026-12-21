// Complete `cxx.cc` C++ runtime implementation emitter (1:1 port of dtolnay/cxx `src/cxx.cc`).
// Provides full non-inline method bodies for `rust::Str`, `rust::String`, `rust::Error`,
// `std::ostream` insertion operators, UTF-8/UTF-16 conversion shims, and `std::string`
// bridge extern "C" symbols required at link time by `cxx-build`.

const std = @import("std");

pub struct RuntimeCcOptions {
    pub enable_exceptions: bool;
    pub enable_ostream: bool;
    pub enable_utf16: bool;
    pub include_cxx_header_path: []const u8;

    pub static fn default(): RuntimeCcOptions {
        return RuntimeCcOptions{
            .enable_exceptions = true,
            .enable_ostream = true,
            .enable_utf16 = true,
            .include_cxx_header_path = "rust/cxx.h",
        };
    }
}

pub fn emitFullCxxRuntimeCcAlloc(alloc: std.mem.Allocator, opts: RuntimeCcOptions): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);

    const inc_hdr = try std.fmt.allocPrint(alloc, "#include \"{s}\"\n", .{opts.include_cxx_header_path});
    defer { unsafe { alloc.free(inc_hdr); } }
    try buf.appendSlice(alloc, inc_hdr);

    try buf.appendSlice(alloc,
        \\#include <cstring>
        \\#include <memory>
        \\#include <new>
        \\#include <stdexcept>
        \\#include <string>
        \\
    );
    if (opts.enable_ostream) {
        try buf.appendSlice(alloc, "#include <iostream>\n");
    }
    try buf.append(alloc, '\n');

    try appendExternCDecls(alloc, &buf, opts);
    try appendStrMethodsCc(alloc, &buf, opts);
    try appendStringMethodsCc(alloc, &buf, opts);
    if (opts.enable_exceptions) {
        try appendErrorMethodsCc(alloc, &buf);
    }
    try appendCxxStringExportsCc(alloc, &buf);
    try appendPanicAndExceptionExportsCc(alloc, &buf, opts);

    return try buf.toOwnedSlice(alloc);
}

fn appendExternCDecls(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), opts: RuntimeCcOptions): !void {
    try buf.appendSlice(alloc,
        \\namespace rust {
        \\inline namespace cxxbridge1 {
        \\
        \\extern "C" {
        \\void cxxbridge1$str$new(repr::PtrLen *self) noexcept;
        \\void cxxbridge1$str$ref(repr::PtrLen *self, const ::std::string &s) noexcept;
        \\bool cxxbridge1$str$from(repr::PtrLen *self, const char *ptr, ::std::size_t len) noexcept;
        \\const char *cxxbridge1$str$ptr(const repr::PtrLen *self) noexcept;
        \\::std::size_t cxxbridge1$str$len(const repr::PtrLen *self) noexcept;
        \\
        \\void cxxbridge1$string$new(String *self) noexcept;
        \\void cxxbridge1$string$clone(String *self, const String &other) noexcept;
        \\bool cxxbridge1$string$from_utf8(String *self, const char *ptr, ::std::size_t len) noexcept;
        \\void cxxbridge1$string$from_utf8_lossy(String *self, const char *ptr, ::std::size_t len) noexcept;
        \\
    );
    if (opts.enable_utf16) {
        try buf.appendSlice(alloc,
            \\bool cxxbridge1$string$from_utf16(String *self, const char16_t *ptr, ::std::size_t len) noexcept;
            \\void cxxbridge1$string$from_utf16_lossy(String *self, const char16_t *ptr, ::std::size_t len) noexcept;
            \\
        );
    }
    try buf.appendSlice(alloc,
        \\void cxxbridge1$string$drop(String *self) noexcept;
        \\const char *cxxbridge1$string$ptr(const String *self) noexcept;
        \\::std::size_t cxxbridge1$string$len(const String *self) noexcept;
        \\::std::size_t cxxbridge1$string$capacity(const String *self) noexcept;
        \\void cxxbridge1$string$reserve_additional(String *self, ::std::size_t additional) noexcept;
        \\void cxxbridge1$string$reserve_total(String *self, ::std::size_t new_cap) noexcept;
        \\} // extern "C"
        \\
    );
}

fn appendStrMethodsCc(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), opts: RuntimeCcOptions): !void {
    try buf.appendSlice(alloc,
        \\Str::Str() noexcept {
        \\  cxxbridge1$str$new(&this->repr);
        \\}
        \\
        \\Str::Str(const ::std::string &s) {
        \\  if (!cxxbridge1$str$from(&this->repr, s.data(), s.size())) {
        \\    throw ::std::invalid_argument("data for rust::Str is not utf-8");
        \\  }
        \\}
        \\
        \\Str::Str(const char *s) {
        \\  ::std::size_t len = s ? ::std::strlen(s) : 0;
        \\  if (!cxxbridge1$str$from(&this->repr, s, len)) {
        \\    throw ::std::invalid_argument("data for rust::Str is not utf-8");
        \\  }
        \\}
        \\
        \\Str::Str(const char *s, ::std::size_t len) {
        \\  if (!cxxbridge1$str$from(&this->repr, s, len)) {
        \\    throw ::std::invalid_argument("data for rust::Str is not utf-8");
        \\  }
        \\}
        \\
        \\Str Str::lossy(const char *s, ::std::size_t len) noexcept {
        \\  Str out;
        \\  out.repr.ptr = const_cast<char *>(s);
        \\  out.repr.len = len;
        \\  return out;
        \\}
        \\
        \\const char *Str::data() const noexcept {
        \\  return cxxbridge1$str$ptr(&this->repr);
        \\}
        \\
        \\::std::size_t Str::size() const noexcept {
        \\  return cxxbridge1$str$len(&this->repr);
        \\}
        \\
        \\::std::size_t Str::length() const noexcept {
        \\  return cxxbridge1$str$len(&this->repr);
        \\}
        \\
        \\bool Str::empty() const noexcept {
        \\  return this->size() == 0;
        \\}
        \\
        \\::std::string Str::to_string() const {
        \\  return ::std::string(this->data(), this->size());
        \\}
        \\
    );
    if (opts.enable_ostream) {
        try buf.appendSlice(alloc,
            \\::std::ostream &operator<<(::std::ostream &os, const Str &s) {
            \\  os.write(s.data(), static_cast<::std::streamsize>(s.size()));
            \\  return os;
            \\}
            \\
        );
    }
}

fn appendStringMethodsCc(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), opts: RuntimeCcOptions): !void {
    try buf.appendSlice(alloc,
        \\String::String() noexcept {
        \\  cxxbridge1$string$new(this);
        \\}
        \\
        \\String::String(const String &other) {
        \\  cxxbridge1$string$clone(this, other);
        \\}
        \\
        \\String::String(String &&other) noexcept : repr(other.repr) {
        \\  cxxbridge1$string$new(&other);
        \\}
        \\
        \\String::~String() noexcept {
        \\  cxxbridge1$string$drop(this);
        \\}
        \\
        \\String::String(const ::std::string &s) {
        \\  if (!cxxbridge1$string$from_utf8(this, s.data(), s.size())) {
        \\    throw ::std::invalid_argument("data for rust::String is not utf-8");
        \\  }
        \\}
        \\
        \\String::String(const char *s) {
        \\  ::std::size_t len = s ? ::std::strlen(s) : 0;
        \\  if (!cxxbridge1$string$from_utf8(this, s, len)) {
        \\    throw ::std::invalid_argument("data for rust::String is not utf-8");
        \\  }
        \\}
        \\
        \\String::String(const char *s, ::std::size_t len) {
        \\  if (!cxxbridge1$string$from_utf8(this, s, len)) {
        \\    throw ::std::invalid_argument("data for rust::String is not utf-8");
        \\  }
        \\}
        \\
        \\String String::lossy(const ::std::string &s) noexcept {
        \\  String out;
        \\  cxxbridge1$string$drop(&out);
        \\  cxxbridge1$string$from_utf8_lossy(&out, s.data(), s.size());
        \\  return out;
        \\}
        \\
        \\String String::lossy(const char *s) noexcept {
        \\  ::std::size_t len = s ? ::std::strlen(s) : 0;
        \\  return String::lossy(s, len);
        \\}
        \\
        \\String String::lossy(const char *s, ::std::size_t len) noexcept {
        \\  String out;
        \\  cxxbridge1$string$drop(&out);
        \\  cxxbridge1$string$from_utf8_lossy(&out, s, len);
        \\  return out;
        \\}
        \\
    );
    if (opts.enable_utf16) {
        try buf.appendSlice(alloc,
            \\String::String(const char16_t *s) {
            \\  ::std::size_t len = 0;
            \\  if (s) {
            \\    while (s[len] != 0) ++len;
            \\  }
            \\  if (!cxxbridge1$string$from_utf16(this, s, len)) {
            \\    throw ::std::invalid_argument("data for rust::String is not utf-16");
            \\  }
            \\}
            \\
            \\String::String(const char16_t *s, ::std::size_t len) {
            \\  if (!cxxbridge1$string$from_utf16(this, s, len)) {
            \\    throw ::std::invalid_argument("data for rust::String is not utf-16");
            \\  }
            \\}
            \\
            \\String String::lossy(const char16_t *s) noexcept {
            \\  ::std::size_t len = 0;
            \\  if (s) {
            \\    while (s[len] != 0) ++len;
            \\  }
            \\  return String::lossy(s, len);
            \\}
            \\
            \\String String::lossy(const char16_t *s, ::std::size_t len) noexcept {
            \\  String out;
            \\  cxxbridge1$string$drop(&out);
            \\  cxxbridge1$string$from_utf16_lossy(&out, s, len);
            \\  return out;
            \\}
            \\
        );
    }
    try buf.appendSlice(alloc,
        \\String &String::operator=(const String &other) & {
        \\  if (this != &other) {
        \\    cxxbridge1$string$drop(this);
        \\    cxxbridge1$string$clone(this, other);
        \\  }
        \\  return *this;
        \\}
        \\
        \\String &String::operator=(String &&other) & noexcept {
        \\  if (this != &other) {
        \\    cxxbridge1$string$drop(this);
        \\    this->repr = other.repr;
        \\    cxxbridge1$string$new(&other);
        \\  }
        \\  return *this;
        \\}
        \\
        \\String::operator ::std::string() const {
        \\  return ::std::string(this->data(), this->size());
        \\}
        \\
        \\const char *String::data() const noexcept {
        \\  return cxxbridge1$string$ptr(this);
        \\}
        \\
        \\::std::size_t String::size() const noexcept {
        \\  return cxxbridge1$string$len(this);
        \\}
        \\
        \\::std::size_t String::length() const noexcept {
        \\  return cxxbridge1$string$len(this);
        \\}
        \\
        \\bool String::empty() const noexcept {
        \\  return this->size() == 0;
        \\}
        \\
        \\const char *String::c_str() noexcept {
        \\  ::std::size_t len = this->size();
        \\  cxxbridge1$string$reserve_additional(this, 1);
        \\  char *ptr = const_cast<char *>(this->data());
        \\  ptr[len] = '\0';
        \\  return ptr;
        \\}
        \\
        \\::std::size_t String::capacity() const noexcept {
        \\  return cxxbridge1$string$capacity(this);
        \\}
        \\
        \\void String::reserve(::std::size_t new_cap) noexcept {
        \\  cxxbridge1$string$reserve_total(this, new_cap);
        \\}
        \\
        \\void String::swap(String &rhs) noexcept {
        \\  ::std::swap(this->repr, rhs.repr);
        \\}
        \\
    );
    if (opts.enable_ostream) {
        try buf.appendSlice(alloc,
            \\::std::ostream &operator<<(::std::ostream &os, const String &s) {
            \\  os.write(s.data(), static_cast<::std::streamsize>(s.size()));
            \\  return os;
            \\}
            \\
        );
    }
}

fn appendErrorMethodsCc(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
        \\Error::Error(const Error &other) : msg(nullptr), len(other.len) {
        \\  if (other.msg) {
        \\    char *copy = new char[other.len + 1];
        \\    ::std::memcpy(copy, other.msg, other.len);
        \\    copy[other.len] = '\0';
        \\    this->msg = copy;
        \\  }
        \\}
        \\
        \\Error::Error(Error &&other) noexcept : msg(other.msg), len(other.len) {
        \\  other.msg = nullptr;
        \\  other.len = 0;
        \\}
        \\
        \\Error::~Error() noexcept {
        \\  delete[] this->msg;
        \\}
        \\
        \\Error &Error::operator=(const Error &other) {
        \\  if (this != &other) {
        \\    delete[] this->msg;
        \\    this->msg = nullptr;
        \\    this->len = other.len;
        \\    if (other.msg) {
        \\      char *copy = new char[other.len + 1];
        \\      ::std::memcpy(copy, other.msg, other.len);
        \\      copy[other.len] = '\0';
        \\      this->msg = copy;
        \\    }
        \\  }
        \\  return *this;
        \\}
        \\
        \\Error &Error::operator=(Error &&other) noexcept {
        \\  if (this != &other) {
        \\    delete[] this->msg;
        \\    this->msg = other.msg;
        \\    this->len = other.len;
        \\    other.msg = nullptr;
        \\    other.len = 0;
        \\  }
        \\  return *this;
        \\}
        \\
        \\const char *Error::what() const noexcept {
        \\  return this->msg ? this->msg : "";
        \\}
        \\
        \\} // namespace cxxbridge1
        \\} // namespace rust
        \\
    );
}

fn appendCxxStringExportsCc(alloc: std.mem.Allocator, buf: *std.ArrayList(u8)): !void {
    try buf.appendSlice(alloc,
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
        \\
    );
}

fn appendPanicAndExceptionExportsCc(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), opts: RuntimeCcOptions): !void {
    if (!opts.enable_exceptions) {
        return;
    }
    try buf.appendSlice(alloc,
        \\extern "C" {
        \\const char *cxxbridge1$error(const char *ptr, ::std::size_t len) noexcept {
        \\  char *copy = new (::std::nothrow) char[len + 1];
        \\  if (!copy) return nullptr;
        \\  if (len > 0 && ptr) {
        \\    ::std::memcpy(copy, ptr, len);
        \\  }
        \\  copy[len] = '\0';
        \\  return copy;
        \\}
        \\} // extern "C"
        \\
    );
}
