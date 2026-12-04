// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::method — HTTP request method (`Method`, `InvalidMethod`, inline & allocated extensions)
// 1:1 parity port of crates.io `http` v1.5.0 `src/method.rs`.

const FEATURE_STD: bool = true;

/// Maximum inline extension method length (matches `InlineExtension::MAX = 15`).
pub const INLINE_METHOD_MAX: usize = 15;

/// Maximum allocated extension method buffer capacity in zero-heap CP storage.
pub const ALLOCATED_METHOD_MAX: usize = 128;

/// A possible error value when converting `Method` from bytes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InvalidMethod {
    _priv: u8,

    /// Construct a new `InvalidMethod` error.
    pub static fn new(): InvalidMethod {
        return InvalidMethod { _priv: 0 as u8 };
    }

    /// Return the human-readable error message (mirroring `fmt::Display`).
    pub fn message(): string {
        return "invalid HTTP method";
    }

    /// Return the debug representation (mirroring `fmt::Debug`).
    pub fn debugName(): string {
        return "InvalidMethod";
    }
}

/// Inline storage for custom extension HTTP methods of length `<= 15`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InlineExtension {
    /// Raw ASCII token bytes (first `len` bytes are valid RFC 9110 `tchar`s).
    pub data: [15]u8,
    /// Number of valid bytes stored in `data`.
    pub len: u8,

    /// Maximum inline length (`15`).
    pub const MAX: usize = 15;

    /// Validate and construct an `InlineExtension` from `src`.
    pub static fn new(src: []const u8): InlineExtension? {
        if (src.len == 0 || src.len > InlineExtension.MAX) {
            return null;
        }
        let data: [15]u8 = [0 as u8; 15];
        if (!writeCheckedMethod(src, data[0..src.len])) {
            return null;
        }
        return InlineExtension {
            data: data,
            len: src.len as u8,
        };
    }

    /// Return the method token as a string slice.
    pub fn asStr(): string {
        return _.data[0..(_.len as usize)];
    }

    /// Return the method token as a byte slice.
    pub fn asBytes(): []const u8 {
        return _.data[0..(_.len as usize)];
    }
}

/// Extended storage for long custom HTTP methods (`len > 15`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AllocatedExtension {
    /// Raw ASCII token bytes (first `len` bytes are valid RFC 9110 `tchar`s).
    pub data: [128]u8,
    /// Number of valid bytes stored in `data`.
    pub len: u16,

    /// Validate and construct an `AllocatedExtension` from `src`.
    pub static fn new(src: []const u8): AllocatedExtension? {
        if (src.len == 0 || src.len > ALLOCATED_METHOD_MAX) {
            return null;
        }
        let data: [128]u8 = [0 as u8; 128];
        if (!writeCheckedMethod(src, data[0..src.len])) {
            return null;
        }
        return AllocatedExtension {
            data: data,
            len: src.len as u16,
        };
    }

    /// Return the method token as a string slice.
    pub fn asStr(): string {
        return _.data[0..(_.len as usize)];
    }

    /// Return the method token as a byte slice.
    pub fn asBytes(): []const u8 {
        return _.data[0..(_.len as usize)];
    }
}

/// Internal discriminant for `Method`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MethodInner {
    Options,
    Get,
    Post,
    Put,
    Delete,
    Head,
    Trace,
    Connect,
    Patch,
    Query,
    ExtensionInline(InlineExtension),
    ExtensionAllocated(AllocatedExtension),
}

/// Result of parsing a `Method` from bytes or string.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum MethodResult {
    /// Successfully parsed `Method`.
    Ok(Method),
    /// Invalid HTTP method error.
    Err(InvalidMethod),
}

/// The Request Method (VERB).
///
/// Contains constants for standard HTTP methods (`GET`, `POST`, `PUT`, `DELETE`,
/// `HEAD`, `OPTIONS`, `CONNECT`, `PATCH`, `TRACE`, `QUERY`) as well as support
/// for arbitrary RFC 9110 extension methods (inline up to 15 bytes, extended
/// above 15 bytes).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Method {
    /// Internal representation of the HTTP method.
    pub inner: MethodInner,

    /// GET
    pub const GET: Method = Method { inner: MethodInner.Get };
    /// POST
    pub const POST: Method = Method { inner: MethodInner.Post };
    /// PUT
    pub const PUT: Method = Method { inner: MethodInner.Put };
    /// DELETE
    pub const DELETE: Method = Method { inner: MethodInner.Delete };
    /// HEAD
    pub const HEAD: Method = Method { inner: MethodInner.Head };
    /// OPTIONS
    pub const OPTIONS: Method = Method { inner: MethodInner.Options };
    /// CONNECT
    pub const CONNECT: Method = Method { inner: MethodInner.Connect };
    /// PATCH
    pub const PATCH: Method = Method { inner: MethodInner.Patch };
    /// TRACE
    pub const TRACE: Method = Method { inner: MethodInner.Trace };
    /// QUERY
    pub const QUERY: Method = Method { inner: MethodInner.Query };

    /// Return the default HTTP method (`Method.GET`).
    pub static fn default(): Method {
        return Method.GET;
    }

    /// Converts a slice of bytes to an HTTP method.
    pub static fn fromBytes(src: []const u8): MethodResult {
        const n = src.len;
        if (n == 0) {
            return MethodResult.Err(InvalidMethod.new());
        }
        if (n == 3) {
            if (methodBytesEq(src, "GET")) { return MethodResult.Ok(Method.GET); }
            if (methodBytesEq(src, "PUT")) { return MethodResult.Ok(Method.PUT); }
            return Method.extensionInline(src);
        }
        if (n == 4) {
            if (methodBytesEq(src, "POST")) { return MethodResult.Ok(Method.POST); }
            if (methodBytesEq(src, "HEAD")) { return MethodResult.Ok(Method.HEAD); }
            return Method.extensionInline(src);
        }
        if (n == 5) {
            if (methodBytesEq(src, "PATCH")) { return MethodResult.Ok(Method.PATCH); }
            if (methodBytesEq(src, "TRACE")) { return MethodResult.Ok(Method.TRACE); }
            if (methodBytesEq(src, "QUERY")) { return MethodResult.Ok(Method.QUERY); }
            return Method.extensionInline(src);
        }
        if (n == 6) {
            if (methodBytesEq(src, "DELETE")) { return MethodResult.Ok(Method.DELETE); }
            return Method.extensionInline(src);
        }
        if (n == 7) {
            if (methodBytesEq(src, "OPTIONS")) { return MethodResult.Ok(Method.OPTIONS); }
            if (methodBytesEq(src, "CONNECT")) { return MethodResult.Ok(Method.CONNECT); }
            return Method.extensionInline(src);
        }
        if (n <= InlineExtension.MAX) {
            return Method.extensionInline(src);
        }
        if (alloc := AllocatedExtension.new(src)) {
            return MethodResult.Ok(Method { inner: MethodInner.ExtensionAllocated(alloc) });
        }
        return MethodResult.Err(InvalidMethod.new());
    }

    /// Converts a string slice to an HTTP method (parity with `FromStr` / `TryFrom<&str>`).
    pub static fn fromStr(src: string): MethodResult {
        return Method.fromBytes(src);
    }

    static fn extensionInline(src: []const u8): MethodResult {
        if (inl := InlineExtension.new(src)) {
            return MethodResult.Ok(Method { inner: MethodInner.ExtensionInline(inl) });
        }
        return MethodResult.Err(InvalidMethod.new());
    }

    /// Whether a method is considered "safe", meaning the request is
    /// essentially read-only (`GET`, `HEAD`, `OPTIONS`, `TRACE`, `QUERY`).
    pub fn isSafe(): bool {
        match (_.inner) {
            MethodInner.Get => return true,
            MethodInner.Head => return true,
            MethodInner.Options => return true,
            MethodInner.Trace => return true,
            MethodInner.Query => return true,
            _ => return false,
        }
    }

    /// Whether a method is considered "idempotent", meaning the request has
    /// the same result if executed multiple times (`PUT`, `DELETE`, or any safe method).
    pub fn isIdempotent(): bool {
        match (_.inner) {
            MethodInner.Put => return true,
            MethodInner.Delete => return true,
            _ => return _.isSafe(),
        }
    }

    /// Return a `&str` representation of the HTTP method.
    pub fn asStr(): string {
        match (_.inner) {
            MethodInner.Options => return "OPTIONS",
            MethodInner.Get => return "GET",
            MethodInner.Post => return "POST",
            MethodInner.Put => return "PUT",
            MethodInner.Delete => return "DELETE",
            MethodInner.Head => return "HEAD",
            MethodInner.Trace => return "TRACE",
            MethodInner.Connect => return "CONNECT",
            MethodInner.Patch => return "PATCH",
            MethodInner.Query => return "QUERY",
            MethodInner.ExtensionInline(inl) => return inl.asStr(),
            MethodInner.ExtensionAllocated(alloc) => return alloc.asStr(),
        }
    }

    /// Return the raw ASCII bytes of the HTTP method.
    pub fn asBytes(): []const u8 {
        return _.asStr();
    }

    /// Compare equality with another `Method`.
    pub fn eq(other: Method): bool {
        return methodBytesEq(_.asStr(), other.asStr());
    }

    /// Compare equality directly with a string slice (parity with `PartialEq<str>`).
    pub fn eqStr(other: string): bool {
        return methodBytesEq(_.asStr(), other);
    }

    /// Lexicographical comparison with another `Method` (`-1`, `0`, `1`).
    pub fn cmp(other: Method): i8 {
        const a = _.asStr();
        const b = other.asStr();
        const min_len = if (a.len < b.len) a.len else b.len;
        let i: usize = 0;
        while (i < min_len) : (i += 1) {
            if (a[i] < b[i]) { return -1 as i8; }
            if (a[i] > b[i]) { return 1 as i8; }
        }
        if (a.len < b.len) { return -1 as i8; }
        if (a.len > b.len) { return 1 as i8; }
        return 0 as i8;
    }

    /// Compute a 64-bit FNV-1a hash of this `Method`.
    pub fn hashValue(): u64 {
        const s = _.asStr();
        let h: u64 = 14695981039346656037 as u64;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            h = (h ^ (s[i] as u64)) *% (1099511628211 as u64);
        }
        return h;
    }

    /// Format this `Method` into `out` (mirroring `fmt::Display` / `fmt::Debug`).
    @cfg(FEATURE_STD)
    pub fn displayFmt(out: []u8): usize {
        const s = _.asStr();
        const n = if (s.len < out.len) s.len else out.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out[i] = s[i];
        }
        return n;
    }
}

/// RFC 9110 Section 9.1 valid HTTP method token byte table (`METHOD_CHARS`).
/// Zero indicates an invalid character; non-zero holds the valid ASCII byte.
const METHOD_CHARS: [256]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 33, 0, 35, 36, 37, 38, 39,
    0, 0, 42, 43, 0, 45, 46, 0, 48, 49,
    50, 51, 52, 53, 54, 55, 56, 57, 0, 0,
    0, 0, 0, 0, 0, 65, 66, 67, 68, 69,
    70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 87, 88, 89,
    90, 0, 0, 0, 94, 95, 96, 97, 98, 99,
    100, 101, 102, 103, 104, 105, 106, 107, 108, 109,
    110, 111, 112, 113, 114, 115, 116, 117, 118, 119,
    120, 121, 122, 0, 124, 0, 126, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0,
];

/// Validate and copy `src` into `dst`, returning `false` on any invalid RFC 9110 `tchar`.
fn writeCheckedMethod(src: []const u8, dst: []u8): bool {
    if (src.len > dst.len) {
        return false;
    }
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const b = METHOD_CHARS[src[i] as usize];
        if (b == (0 as u8)) {
            return false;
        }
        dst[i] = b;
    }
    return true;
}

/// Exact byte-slice equality helper.
fn methodBytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}
