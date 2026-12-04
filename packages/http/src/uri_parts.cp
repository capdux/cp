// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::uri_parts — `ByteStr`, `Scheme`, `Port`, `Authority`, `PathAndQuery`, `UriParts`, `InvalidUri`, `InvalidUriParts`
// 1:1 parity port of crates.io `http` v1.5.0 `src/byte_str.rs`, `src/uri/{scheme,port,authority,path}.rs`.

const FEATURE_STD: bool = true;

/// Maximum length of a URI (`u16::MAX - 1 = 65534`).
pub const URI_MAX_LEN: usize = 65534;

/// Maximum length of a URI scheme (`64`).
pub const MAX_SCHEME_LEN: usize = 64;

/// Maximum inline byte capacity for `ByteStr` / URI components in zero-heap CP storage.
pub const URI_BUF_MAX: usize = 512;

/// Sentinel index for absent query separator (`u16::MAX`).
pub const QUERY_NONE: u16 = 65535;

/// Detailed URI parsing error kind (`uri::ErrorKind` in `src/uri/mod.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UriErrorKind {
    InvalidUriChar,
    InvalidScheme,
    InvalidAuthority,
    InvalidPort,
    InvalidFormat,
    SchemeMissing,
    AuthorityMissing,
    PathAndQueryMissing,
    TooLong,
    Empty,
    SchemeTooLong,
}

/// An error resulting from a failed attempt to construct a `Uri`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InvalidUri {
    /// Specific parse failure reason.
    pub kind: UriErrorKind,

    /// Construct a new `InvalidUri` with the given `UriErrorKind`.
    pub static fn fromKind(kind: UriErrorKind): InvalidUri {
        return InvalidUri { kind: kind };
    }

    /// Return `true` if this error represents an empty URI input (`is_empty`).
    pub fn isEmpty(): bool {
        match (_.kind) {
            UriErrorKind.Empty => return true,
            _ => return false,
        }
    }

    /// Return the human-readable error message (mirroring `fmt::Display`).
    pub fn message(): string {
        match (_.kind) {
            UriErrorKind.InvalidUriChar => return "invalid uri character",
            UriErrorKind.InvalidScheme => return "invalid scheme",
            UriErrorKind.InvalidAuthority => return "invalid authority",
            UriErrorKind.InvalidPort => return "invalid port",
            UriErrorKind.InvalidFormat => return "invalid format",
            UriErrorKind.SchemeMissing => return "scheme missing",
            UriErrorKind.AuthorityMissing => return "authority missing",
            UriErrorKind.PathAndQueryMissing => return "path missing",
            UriErrorKind.TooLong => return "uri too long",
            UriErrorKind.Empty => return "empty string",
            UriErrorKind.SchemeTooLong => return "scheme too long",
        }
    }

    /// Return the debug representation name.
    pub fn debugName(): string {
        return "InvalidUri";
    }
}

/// An error resulting from a failed attempt to construct a `Uri` from `UriParts`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InvalidUriParts {
    /// Underlying `InvalidUri` error.
    pub inner: InvalidUri,

    /// Construct an `InvalidUriParts` from an `InvalidUri`.
    pub static fn fromInvalidUri(err: InvalidUri): InvalidUriParts {
        return InvalidUriParts { inner: err };
    }

    /// Construct an `InvalidUriParts` from a `UriErrorKind`.
    pub static fn fromKind(kind: UriErrorKind): InvalidUriParts {
        return InvalidUriParts { inner: InvalidUri.fromKind(kind) };
    }

    /// Return the human-readable error message.
    pub fn message(): string {
        return _.inner.message();
    }

    /// Return the debug representation name.
    pub fn debugName(): string {
        return "InvalidUriParts";
    }
}

/// UTF-8 validated immutable byte string (`crate::byte_str::ByteStr`).
@[Copy, Clone, Debug]
pub struct ByteStr {
    /// Stored UTF-8 bytes.
    pub data: [512]u8,
    /// Valid byte length.
    pub len_bytes: u16,

    /// Construct an empty `ByteStr`.
    pub static fn new(): ByteStr {
        return ByteStr {
            data: [0 as u8; 512],
            len_bytes: 0 as u16,
        };
    }

    /// Construct a `ByteStr` from a static string slice.
    pub static fn fromStatic(val: string): ByteStr {
        let out = ByteStr.new();
        const n = if (val.len < URI_BUF_MAX) val.len else URI_BUF_MAX;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out.data[i] = val[i];
        }
        out.len_bytes = n as u16;
        return out;
    }

    /// Construct a `ByteStr` from raw bytes without UTF-8 validation.
    pub static fn fromUtf8Unchecked(bytes: []const u8): ByteStr {
        let out = ByteStr.new();
        const n = if (bytes.len < URI_BUF_MAX) bytes.len else URI_BUF_MAX;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out.data[i] = bytes[i];
        }
        out.len_bytes = n as u16;
        return out;
    }

    /// Return the string slice view.
    pub fn asStr(): string {
        return _.data[0..(_.len_bytes as usize)];
    }

    /// Return the byte slice view.
    pub fn asBytes(): []const u8 {
        return _.data[0..(_.len_bytes as usize)];
    }

    /// Return the byte length.
    pub fn len(): usize {
        return _.len_bytes as usize;
    }

    /// Return `true` if empty.
    pub fn isEmpty(): bool {
        return _.len_bytes == (0 as u16);
    }

    /// Compare equality with another `ByteStr`.
    pub fn eq(other: ByteStr): bool {
        return uriBytesEq(_.asBytes(), other.asBytes());
    }

    /// Lexicographical comparison (`-1`, `0`, `1`).
    pub fn cmp(other: ByteStr): i8 {
        return uriBytesCmp(_.asBytes(), other.asBytes());
    }

    /// Compute a 64-bit FNV-1a hash.
    pub fn hashValue(): u64 {
        return uriHashBytes(_.asBytes());
    }
}

/// Internal representation of a URI `Scheme`.
@[Copy, Clone, Debug]
pub enum SchemeProtocol {
    None,
    Http,
    Https,
    Other(ByteStr),
}

/// Result of parsing a `Scheme`.
@[Copy, Clone, Debug]
pub enum SchemeResult {
    Ok(Scheme),
    Err(InvalidUri),
}

/// Represents the scheme component of a URI (`http::uri::Scheme`).
@[Copy, Clone, Debug]
pub struct Scheme {
    /// Underlying scheme storage (fast-path for `http` and `https`).
    pub inner: SchemeProtocol,

    /// HTTP protocol scheme (`"http"`).
    pub const HTTP: Scheme = Scheme { inner: SchemeProtocol.Http };

    /// HTTPS protocol scheme (`"https"`).
    pub const HTTPS: Scheme = Scheme { inner: SchemeProtocol.Https };

    /// Construct a `Scheme` from a string slice (RFC 3986 Section 3.1).
    pub static fn fromStr(s: string): SchemeResult {
        return Scheme.fromBytes(s);
    }

    /// Construct a `Scheme` from a byte slice (RFC 3986 Section 3.1).
    pub static fn fromBytes(src: []const u8): SchemeResult {
        if (src.len == 0) {
            return SchemeResult.Err(InvalidUri.fromKind(UriErrorKind.Empty));
        }
        if (src.len > MAX_SCHEME_LEN) {
            return SchemeResult.Err(InvalidUri.fromKind(UriErrorKind.SchemeTooLong));
        }
        // First character must be ASCII ALPHA
        const first = src[0];
        const is_alpha = (first >= (65 as u8) && first <= (90 as u8)) ||
            (first >= (97 as u8) && first <= (122 as u8));
        if (!is_alpha) {
            return SchemeResult.Err(InvalidUri.fromKind(UriErrorKind.InvalidScheme));
        }
        let lower: [64]u8 = [0 as u8; 64];
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            const mapped = SCHEME_CHARS[src[i] as usize];
            if (mapped == (0 as u8)) {
                return SchemeResult.Err(InvalidUri.fromKind(UriErrorKind.InvalidScheme));
            }
            lower[i] = mapped;
        }
        const slice = lower[0..src.len];
        if (uriBytesEq(slice, "http")) {
            return SchemeResult.Ok(Scheme.HTTP);
        }
        if (uriBytesEq(slice, "https")) {
            return SchemeResult.Ok(Scheme.HTTPS);
        }
        return SchemeResult.Ok(Scheme {
            inner: SchemeProtocol.Other(ByteStr.fromUtf8Unchecked(slice)),
        });
    }

    /// Return a `&str` representation of this `Scheme`.
    pub fn asStr(): string {
        match (_.inner) {
            SchemeProtocol.None => return "",
            SchemeProtocol.Http => return "http",
            SchemeProtocol.Https => return "https",
            SchemeProtocol.Other(b) => return b.asStr(),
        }
    }

    /// Compare equality with another `Scheme` (ASCII case-insensitive per RFC 3986).
    pub fn eq(other: Scheme): bool {
        return uriEqIgnoreAsciiCase(_.asStr(), other.asStr());
    }

    /// Compare equality directly with a string slice (ASCII case-insensitive).
    pub fn eqStr(other: string): bool {
        return uriEqIgnoreAsciiCase(_.asStr(), other);
    }

    /// Lexicographical comparison (`-1`, `0`, `1`).
    pub fn cmp(other: Scheme): i8 {
        return uriBytesCmp(_.asStr(), other.asStr());
    }

    /// Compute a 64-bit hash of the lowercased scheme.
    pub fn hashValue(): u64 {
        return uriHashBytes(_.asStr());
    }

    /// Return `true` if this scheme is `http`.
    pub fn isHttp(): bool {
        return _.eq(Scheme.HTTP);
    }

    /// Return `true` if this scheme is `https`.
    pub fn isHttps(): bool {
        return _.eq(Scheme.HTTPS);
    }

    /// Return the default well-known port for common schemes (`http` -> 80, `https` -> 443,
    /// `ws` -> 80, `wss` -> 443, `ftp` -> 21), or `null` if unknown.
    pub fn defaultPort(): u16? {
        if (_.isHttp() || _.eqStr("ws")) { return 80 as u16; }
        if (_.isHttps() || _.eqStr("wss")) { return 443 as u16; }
        if (_.eqStr("ftp")) { return 21 as u16; }
        return null;
    }
}

/// Result of parsing a `Port`.
@[Copy, Clone, Debug]
pub enum PortResult {
    Ok(Port),
    Err(InvalidUri),
}

/// The port component of a URI (`http::uri::Port`).
@[Copy, Clone, Debug]
pub struct Port {
    /// Parsed 16-bit TCP/UDP port number.
    pub port: u16,
    /// Original decimal string representation.
    pub repr: ByteStr,

    /// Converts a string slice to a `Port`. Must be a valid decimal `u16`.
    pub static fn fromStr(s: string): PortResult {
        if (s.len == 0 || s.len > 5) {
            return PortResult.Err(InvalidUri.fromKind(UriErrorKind.InvalidPort));
        }
        let acc: u32 = 0 as u32;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            const b = s[i];
            if (b < (48 as u8) || b > (57 as u8)) {
                return PortResult.Err(InvalidUri.fromKind(UriErrorKind.InvalidPort));
            }
            acc = acc * (10 as u32) + ((b - (48 as u8)) as u32);
            if (acc > (65535 as u32)) {
                return PortResult.Err(InvalidUri.fromKind(UriErrorKind.InvalidPort));
            }
        }
        return PortResult.Ok(Port {
            port: acc as u16,
            repr: ByteStr.fromStatic(s),
        });
    }

    /// Returns the port number as a `u16`.
    pub fn asU16(): u16 {
        return _.port;
    }

    /// Returns the port number as a `string`.
    pub fn asStr(): string {
        return _.repr.asStr();
    }

    /// Compare equality with another `Port`.
    pub fn eq(other: Port): bool {
        return _.port == other.port;
    }

    /// Compare equality directly with a `u16`.
    pub fn eqU16(other: u16): bool {
        return _.port == other;
    }
}

/// Result of parsing an `Authority`.
@[Copy, Clone, Debug]
pub enum AuthorityResult {
    Ok(Authority),
    Err(InvalidUri),
}

/// Represents the authority component of a URI (`http::uri::Authority`).
///
/// Format: `[ userinfo "@" ] host [ ":" port ]`.
@[Copy, Clone, Debug]
pub struct Authority {
    /// Validated authority string.
    pub data: ByteStr,

    /// Convert a static string to an `Authority`.
    pub static fn fromStatic(src: string): Authority {
        match (Authority.fromStr(src)) {
            AuthorityResult.Ok(a) => return a,
            AuthorityResult.Err(_) => return Authority { data: ByteStr.fromStatic(src) },
        }
    }

    /// Attempt to convert a byte slice into an `Authority`.
    pub static fn fromBytes(src: []const u8): AuthorityResult {
        if (src.len == 0) {
            return AuthorityResult.Err(InvalidUri.fromKind(UriErrorKind.Empty));
        }
        if (src.len > URI_BUF_MAX) {
            return AuthorityResult.Err(InvalidUri.fromKind(UriErrorKind.TooLong));
        }
        if (!validateAuthorityBytes(src)) {
            return AuthorityResult.Err(InvalidUri.fromKind(UriErrorKind.InvalidAuthority));
        }
        return AuthorityResult.Ok(Authority {
            data: ByteStr.fromUtf8Unchecked(src),
        });
    }

    /// Attempt to convert a string slice into an `Authority`.
    pub static fn fromStr(s: string): AuthorityResult {
        return Authority.fromBytes(s);
    }

    /// Attempt to convert a shared byte slice into an `Authority` (`from_maybe_shared`).
    pub static fn fromMaybeShared(src: []const u8): AuthorityResult {
        return Authority.fromBytes(src);
    }

    /// Return the authority as a `&str`.
    pub fn asStr(): string {
        return _.data.asStr();
    }

    /// Get the host of this `Authority` (stripping optional `userinfo@` and `:port`).
    pub fn host(): string {
        const s = _.asStr();
        let start: usize = 0;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i] == (64 as u8)) { // '@'
                start = i + 1;
            }
        }
        const host_port = s[start..s.len];
        if (host_port.len == 0) {
            return "";
        }
        // IPv6 literal `[...]`
        if (host_port[0] == (91 as u8)) { // '['
            let j: usize = 1;
            while (j < host_port.len) : (j += 1) {
                if (host_port[j] == (93 as u8)) { // ']'
                    return host_port[0..(j + 1)];
                }
            }
            return host_port;
        }
        let colon_pos: usize = host_port.len;
        let k: usize = 0;
        while (k < host_port.len) : (k += 1) {
            if (host_port[k] == (58 as u8)) { // ':'
                colon_pos = k;
                break;
            }
        }
        return host_port[0..colon_pos];
    }

    /// Get the port part of this `Authority` as a `string?`, if present.
    pub fn portStr(): string? {
        const s = _.asStr();
        let start: usize = 0;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i] == (64 as u8)) {
                start = i + 1;
            }
        }
        const host_port = s[start..s.len];
        if (host_port.len == 0) {
            return null;
        }
        let search_from: usize = 0;
        if (host_port[0] == (91 as u8)) { // '['
            let j: usize = 1;
            while (j < host_port.len) : (j += 1) {
                if (host_port[j] == (93 as u8)) {
                    search_from = j + 1;
                    break;
                }
            }
        }
        let k = search_from;
        while (k < host_port.len) : (k += 1) {
            if (host_port[k] == (58 as u8)) {
                if (k + 1 < host_port.len) {
                    return host_port[(k + 1)..host_port.len];
                }
                return null;
            }
        }
        return null;
    }

    /// Get the parsed `Port` of this `Authority`, if present.
    pub fn port(): Port? {
        if (ps := _.portStr()) {
            match (Port.fromStr(ps)) {
                PortResult.Ok(p) => return p,
                PortResult.Err(_) => return null,
            }
        }
        return null;
    }

    /// Get the parsed `u16` port number of this `Authority`, if present.
    pub fn portU16(): u16? {
        if (p := _.port()) {
            return p.asU16();
        }
        return null;
    }

    /// Compare equality with another `Authority` (ASCII case-insensitive).
    pub fn eq(other: Authority): bool {
        return uriEqIgnoreAsciiCase(_.asStr(), other.asStr());
    }

    /// Compare equality directly with a string slice.
    pub fn eqStr(other: string): bool {
        return uriEqIgnoreAsciiCase(_.asStr(), other);
    }

    /// Lexicographical comparison (`-1`, `0`, `1`).
    pub fn cmp(other: Authority): i8 {
        return uriBytesCmp(_.asStr(), other.asStr());
    }

    /// Compute a 64-bit hash of the authority.
    pub fn hashValue(): u64 {
        return uriHashBytes(_.asStr());
    }

    /// Return the optional `userinfo` prefix before `'@'` in this `Authority`, or `null`.
    pub fn userinfo(): string? {
        const s = _.asStr();
        let at_pos: usize = s.len;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i] == (64 as u8)) {
                at_pos = i;
            }
        }
        if (at_pos < s.len) {
            return s[0..at_pos];
        }
        return null;
    }

    /// Return `true` if the host component is an IPv6 bracketed literal (`[...]`).
    pub fn isIpv6Host(): bool {
        const h = _.host();
        return h.len >= 2 && h[0] == (91 as u8) && h[h.len - 1] == (93 as u8);
    }
}

/// Result of parsing a `PathAndQuery`.
@[Copy, Clone, Debug]
pub enum PathAndQueryResult {
    Ok(PathAndQuery),
    Err(InvalidUri),
}

/// Represents the path and query component of a URI (`http::uri::PathAndQuery`).
@[Copy, Clone, Debug]
pub struct PathAndQuery {
    /// Validated path and optional `?query` bytes (fragment stripped).
    pub data: ByteStr,
    /// Byte offset of `'?'` in `data`, or `QUERY_NONE` if no query is present.
    pub query_pos: u16,

    /// Construct an empty `PathAndQuery` (internal use by `UriBuilder`).
    pub static fn empty(): PathAndQuery {
        return PathAndQuery {
            data: ByteStr.new(),
            query_pos: QUERY_NONE,
        };
    }

    /// Construct a `PathAndQuery` from a static string slice.
    pub static fn fromStatic(src: string): PathAndQuery {
        match (PathAndQuery.fromStr(src)) {
            PathAndQueryResult.Ok(pq) => return pq,
            PathAndQueryResult.Err(_) => return PathAndQuery {
                data: ByteStr.fromStatic(src),
                query_pos: QUERY_NONE,
            },
        }
    }

    /// Attempt to convert a byte slice into a `PathAndQuery`.
    pub static fn fromBytes(src: []const u8): PathAndQueryResult {
        if (src.len == 0) {
            return PathAndQueryResult.Err(InvalidUri.fromKind(UriErrorKind.Empty));
        }
        if (src.len > URI_BUF_MAX) {
            return PathAndQueryResult.Err(InvalidUri.fromKind(UriErrorKind.TooLong));
        }
        let end_len: usize = src.len;
        let q_pos: u16 = QUERY_NONE;
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            const b = src[i];
            if (b == (35 as u8)) { // '#' fragment terminates path & query
                end_len = i;
                break;
            }
            if (b == (63 as u8) && q_pos == QUERY_NONE) { // '?'
                q_pos = i as u16;
                continue;
            }
            if (URI_CHARS[b as usize] == (0 as u8)) {
                return PathAndQueryResult.Err(InvalidUri.fromKind(UriErrorKind.InvalidUriChar));
            }
        }
        if (end_len == 0) {
            return PathAndQueryResult.Err(InvalidUri.fromKind(UriErrorKind.Empty));
        }
        return PathAndQueryResult.Ok(PathAndQuery {
            data: ByteStr.fromUtf8Unchecked(src[0..end_len]),
            query_pos: q_pos,
        });
    }

    /// Attempt to convert a string slice into a `PathAndQuery`.
    pub static fn fromStr(s: string): PathAndQueryResult {
        return PathAndQuery.fromBytes(s);
    }

    /// Attempt to convert a shared byte slice into a `PathAndQuery`.
    pub static fn fromMaybeShared(src: []const u8): PathAndQueryResult {
        return PathAndQuery.fromBytes(src);
    }

    /// Return the full path and query as a `&str`.
    pub fn asStr(): string {
        return _.data.asStr();
    }

    /// Return the path component (everything before `'?'`).
    pub fn path(): string {
        const s = _.asStr();
        if (_.query_pos == QUERY_NONE) {
            if (s.len == 0) {
                return "/";
            }
            return s;
        }
        const q = _.query_pos as usize;
        if (q == 0) {
            return "/";
        }
        return s[0..q];
    }

    /// Return the query component (everything after `'?'`), or `null` if absent.
    pub fn query(): string? {
        if (_.query_pos == QUERY_NONE) {
            return null;
        }
        const s = _.asStr();
        const start = (_.query_pos as usize) + 1;
        if (start > s.len) {
            return "";
        }
        return s[start..s.len];
    }

    /// Compare equality with another `PathAndQuery`.
    pub fn eq(other: PathAndQuery): bool {
        return uriBytesEq(_.asStr(), other.asStr());
    }

    /// Compare equality directly with a string slice.
    pub fn eqStr(other: string): bool {
        return uriBytesEq(_.asStr(), other);
    }

    /// Lexicographical comparison (`-1`, `0`, `1`).
    pub fn cmp(other: PathAndQuery): i8 {
        return uriBytesCmp(_.asStr(), other.asStr());
    }

    /// Compute a 64-bit hash.
    pub fn hashValue(): u64 {
        return uriHashBytes(_.asStr());
    }
}

/// The various constituent parts of a `Uri` (`http::uri::Parts`).
@[Copy, Clone, Debug]
pub struct UriParts {
    /// Optional URI scheme (e.g. `http`, `https`).
    pub scheme: Scheme?,
    /// Optional URI authority (e.g. `example.com:8080`).
    pub authority: Authority?,
    /// Optional URI path and query (e.g. `/index.html?a=1`).
    pub path_and_query: PathAndQuery?,

    /// Construct an empty `UriParts` with all components set to `null`.
    pub static fn default(): UriParts {
        return UriParts {
            scheme: null,
            authority: null,
            path_and_query: null,
        };
    }

    /// Construct a `UriParts` from explicit optional components.
    pub static fn new(
        scheme: Scheme?,
        authority: Authority?,
        path_and_query: PathAndQuery?,
    ): UriParts {
        return UriParts {
            scheme: scheme,
            authority: authority,
            path_and_query: path_and_query,
        };
    }
}

/// Validate RFC 3986 authority bytes (`[userinfo@]host[:port]`).
pub fn validateAuthorityBytes(src: []const u8): bool {
    if (src.len == 0) {
        return false;
    }
    let in_brackets: bool = false;
    let saw_bracket_close: bool = false;
    let colon_after_host: usize = src.len;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const b = src[i];
        if (b == (91 as u8)) { // '['
            if (in_brackets || saw_bracket_close) { return false; }
            in_brackets = true;
            continue;
        }
        if (b == (93 as u8)) { // ']'
            if (!in_brackets) { return false; }
            in_brackets = false;
            saw_bracket_close = true;
            continue;
        }
        if (b == (64 as u8)) { // '@'
            if (in_brackets) { return false; }
            saw_bracket_close = false;
            colon_after_host = src.len;
            continue;
        }
        if (b == (58 as u8) && !in_brackets) { // ':'
            colon_after_host = i;
            continue;
        }
        if (URI_CHARS[b as usize] == (0 as u8)) {
            return false;
        }
    }
    if (in_brackets) {
        return false;
    }
    if (colon_after_host < src.len) {
        const port_slice = src[(colon_after_host + 1)..src.len];
        if (port_slice.len > 0) {
            let acc: u32 = 0 as u32;
            let p: usize = 0;
            while (p < port_slice.len) : (p += 1) {
                const c = port_slice[p];
                if (c < (48 as u8) || c > (57 as u8)) {
                    return false;
                }
                acc = acc * (10 as u32) + ((c - (48 as u8)) as u32);
                if (acc > (65535 as u32)) {
                    return false;
                }
            }
        }
    }
    return true;
}

/// RFC 3986 valid scheme character table (normalizes ASCII uppercase to lowercase).
pub const SCHEME_CHARS: [256]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 43, 0, 45, 46, 0, 48, 49,
    50, 51, 52, 53, 54, 55, 56, 57, 0, 0,
    0, 0, 0, 0, 0, 97, 98, 99, 100, 101,
    102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
    112, 113, 114, 115, 116, 117, 118, 119, 120, 121,
    122, 0, 0, 0, 0, 0, 0, 97, 98, 99,
    100, 101, 102, 103, 104, 105, 106, 107, 108, 109,
    110, 111, 112, 113, 114, 115, 116, 117, 118, 119,
    120, 121, 122, 0, 0, 0, 0, 0, 0, 0,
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

/// Valid URI character lookup table (`URI_CHARS` in `http-1.5.0/src/uri/mod.rs`).
pub const URI_CHARS: [256]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 33, 0, 35, 36, 37, 38, 39,
    40, 41, 42, 43, 44, 45, 46, 47, 48, 49,
    50, 51, 52, 53, 54, 55, 56, 57, 58, 59,
    0, 61, 0, 63, 64, 65, 66, 67, 68, 69,
    70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 87, 88, 89,
    90, 91, 0, 93, 0, 95, 0, 97, 98, 99,
    100, 101, 102, 103, 104, 105, 106, 107, 108, 109,
    110, 111, 112, 113, 114, 115, 116, 117, 118, 119,
    120, 121, 122, 0, 0, 0, 126, 0, 0, 0,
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

/// Exact byte-slice equality helper.
pub fn uriBytesEq(a: []const u8, b: []const u8): bool {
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

/// ASCII case-insensitive equality helper.
pub fn uriEqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= (65 as u8) && ca <= (90 as u8)) { ca = ca + (32 as u8); }
        if (cb >= (65 as u8) && cb <= (90 as u8)) { cb = cb + (32 as u8); }
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

/// Lexicographical byte-slice comparison (`-1`, `0`, `1`).
pub fn uriBytesCmp(a: []const u8, b: []const u8): i8 {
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

/// 64-bit FNV-1a hash for byte slices.
pub fn uriHashBytes(bytes: []const u8): u64 {
    let h: u64 = 14695981039346656037 as u64;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        h = (h ^ (bytes[i] as u64)) *% (1099511628211 as u64);
    }
    return h;
}

/// Path/query byte classification constants (`src/uri/path.rs`).
pub const PATH_CLASS_VALID: u8 = 0;
pub const PATH_CLASS_QUERY: u8 = 1;
pub const PATH_CLASS_FRAGMENT: u8 = 2;
pub const PATH_CLASS_HIGH: u8 = 3;
pub const PATH_CLASS_INVALID: u8 = 4;

/// Result of scanning a `PathAndQuery` byte slice (`Scanned` in `src/uri/path.rs`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ScannedPath {
    /// Byte length up to (excluding) any `'#'` fragment.
    pub end_pos: usize,
    /// Byte offset of `'?'`, or `QUERY_NONE` if absent.
    pub query_pos: u16,
    /// `true` if any non-ASCII high bytes (`>= 128`) were encountered.
    pub has_high_bytes: bool,
}

/// Result of `scanPathAndQuery`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum ScanPathResult {
    Ok(ScannedPath),
    Err(UriErrorKind),
}

/// Classify a single path byte according to `build_path_map()` in `http-1.5.0/src/uri/path.rs`.
pub fn classifyPathByte(b: u8): u8 {
    if (b == (63 as u8)) { return PATH_CLASS_QUERY; }
    if (b == (35 as u8)) { return PATH_CLASS_FRAGMENT; }
    if (b >= (128 as u8)) { return PATH_CLASS_HIGH; }
    if (URI_CHARS[b as usize] != (0 as u8)) { return PATH_CLASS_VALID; }
    return PATH_CLASS_INVALID;
}

/// Classify a single query byte according to `build_query_map()` in `http-1.5.0/src/uri/path.rs`.
pub fn classifyQueryByte(b: u8): u8 {
    if (b == (35 as u8)) { return PATH_CLASS_FRAGMENT; }
    if (b >= (128 as u8)) { return PATH_CLASS_HIGH; }
    if (URI_CHARS[b as usize] != (0 as u8)) { return PATH_CLASS_VALID; }
    return PATH_CLASS_INVALID;
}

/// Full path-and-query state-machine scanner (`scan_path_and_query` in `src/uri/path.rs`).
pub fn scanPathAndQuery(bytes: []const u8): ScanPathResult {
    if (bytes.len == 0) {
        return ScanPathResult.Err(UriErrorKind.Empty);
    }
    if (bytes.len > URI_MAX_LEN) {
        return ScanPathResult.Err(UriErrorKind.TooLong);
    }
    let q_pos: u16 = QUERY_NONE;
    let in_query: bool = false;
    let has_high: bool = false;
    let end_pos: usize = bytes.len;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        const cls = if (in_query) classifyQueryByte(bytes[i]) else classifyPathByte(bytes[i]);
        if (cls == PATH_CLASS_VALID) {
            continue;
        }
        if (cls == PATH_CLASS_QUERY) {
            q_pos = i as u16;
            in_query = true;
            continue;
        }
        if (cls == PATH_CLASS_FRAGMENT) {
            end_pos = i;
            break;
        }
        if (cls == PATH_CLASS_HIGH) {
            has_high = true;
            continue;
        }
        return ScanPathResult.Err(UriErrorKind.InvalidUriChar);
    }
    if (end_pos == 0) {
        return ScanPathResult.Err(UriErrorKind.Empty);
    }
    return ScanPathResult.Ok(ScannedPath {
        end_pos: end_pos,
        query_pos: q_pos,
        has_high_bytes: has_high,
    });
}

/// Detailed error variants from `validate_authority_bytes` (`AuthorityError` in `src/uri/authority.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AuthorityError {
    Empty,
    TooLong,
    InvalidAuthority,
    InvalidPort,
    InvalidUriChar,
}

/// Detailed RFC 3986 authority validator (`validate_authority_bytes` in `src/uri/authority.rs`).
/// Returns `null` on success or the specific `AuthorityError` on failure.
pub fn validateAuthorityDetailed(s: []const u8): AuthorityError? {
    if (s.len == 0) {
        return AuthorityError.Empty;
    }
    if (s.len > URI_MAX_LEN) {
        return AuthorityError.TooLong;
    }
    let in_brackets: bool = false;
    let saw_close_bracket: bool = false;
    let colon_pos: usize = s.len;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == (91 as u8)) {
            if (in_brackets || saw_close_bracket) { return AuthorityError.InvalidAuthority; }
            in_brackets = true;
            continue;
        }
        if (b == (93 as u8)) {
            if (!in_brackets) { return AuthorityError.InvalidAuthority; }
            in_brackets = false;
            saw_close_bracket = true;
            continue;
        }
        if (b == (64 as u8)) {
            if (in_brackets) { return AuthorityError.InvalidAuthority; }
            saw_close_bracket = false;
            colon_pos = s.len;
            continue;
        }
        if (b == (58 as u8) && !in_brackets) {
            if (colon_pos != s.len) { return AuthorityError.InvalidAuthority; }
            colon_pos = i;
            continue;
        }
        if (in_brackets) {
            const is_hex = (b >= (48 as u8) && b <= (57 as u8)) ||
                (b >= (65 as u8) && b <= (70 as u8)) ||
                (b >= (97 as u8) && b <= (102 as u8)) ||
                b == (58 as u8) || b == (46 as u8);
            if (!is_hex) { return AuthorityError.InvalidAuthority; }
            continue;
        }
        if (URI_CHARS[b as usize] == (0 as u8)) {
            return AuthorityError.InvalidUriChar;
        }
    }
    if (in_brackets) {
        return AuthorityError.InvalidAuthority;
    }
    if (colon_pos < s.len) {
        const port_slice = s[(colon_pos + 1)..s.len];
        if (port_slice.len > 5) {
            return AuthorityError.InvalidPort;
        }
        let acc: u32 = 0 as u32;
        let p: usize = 0;
        while (p < port_slice.len) : (p += 1) {
            const c = port_slice[p];
            if (c < (48 as u8) || c > (57 as u8)) {
                return AuthorityError.InvalidPort;
            }
            acc = acc * (10 as u32) + ((c - (48 as u8)) as u32);
            if (acc > (65535 as u32)) {
                return AuthorityError.InvalidPort;
            }
        }
    }
    return null;
}
