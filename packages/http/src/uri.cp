// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::uri — HTTP URI (`Uri`, `UriBuilder`, RFC 3986 parser, `part!` & `test_parse!` macros)
// 1:1 parity port of crates.io `http` v1.5.0 `src/uri/mod.rs`, `src/uri/builder.rs`, and `src/uri/tests.rs`.

import {
    ByteStr,
    Scheme,
    SchemeResult,
    Port,
    Authority,
    AuthorityResult,
    PathAndQuery,
    PathAndQueryResult,
    UriParts,
    UriErrorKind,
    InvalidUri,
    InvalidUriParts,
    URI_MAX_LEN,
    URI_BUF_MAX,
    URI_CHARS,
    uriBytesEq,
    uriBytesCmp,
    uriHashBytes,
} from "./uri_parts.cp";

const FEATURE_STD: bool = true;

/// Result of parsing a `Uri`.
@[Copy, Clone, Debug]
pub enum UriResult {
    Ok(Uri),
    Err(InvalidUri),
}

/// Result of constructing a `Uri` from `UriParts`.
@[Copy, Clone, Debug]
pub enum UriPartsResult {
    Ok(Uri),
    Err(InvalidUriParts),
}

/// The URI component of a request (`http::Uri`).
///
/// Supports all four RFC 9110 / RFC 3986 HTTP request-target forms:
/// - origin-form (`/path?query`)
/// - absolute-form (`https://example.com:443/path?query`)
/// - authority-form (`example.com:443`)
/// - asterisk-form (`*`)
@[Copy, Clone, Debug]
pub struct Uri {
    /// Optional URI scheme.
    pub scheme_val: Scheme?,
    /// Optional URI authority.
    pub authority_val: Authority?,
    /// Optional URI path and query.
    pub path_and_query_val: PathAndQuery?,

    /// Construct the default `Uri` (`/`).
    pub static fn default(): Uri {
        return Uri {
            scheme_val: null,
            authority_val: null,
            path_and_query_val: PathAndQuery.fromStatic("/"),
        };
    }

    /// Create a new `UriBuilder` (`Uri::builder`).
    pub static fn builder(): UriBuilder {
        return UriBuilder.new();
    }

    /// Convert a static string to a `Uri` (`Uri::from_static`).
    pub static fn fromStatic(src: string): Uri {
        match (Uri.fromStr(src)) {
            UriResult.Ok(u) => return u,
            UriResult.Err(_) => return Uri.default(),
        }
    }

    /// Parse a `Uri` from a string slice (`FromStr`).
    pub static fn fromStr(s: string): UriResult {
        return Uri.fromBytes(s);
    }

    /// Parse a `Uri` from a shared byte buffer (`Uri::from_maybe_shared`).
    pub static fn fromMaybeShared(src: []const u8): UriResult {
        return Uri.fromBytes(src);
    }

    /// Parse a `Uri` from a byte slice (`parse_full` in `src/uri/mod.rs`).
    pub static fn fromBytes(src: []const u8): UriResult {
        if (src.len == 0) {
            return UriResult.Err(InvalidUri.fromKind(UriErrorKind.Empty));
        }
        if (src.len > URI_MAX_LEN || src.len > URI_BUF_MAX) {
            return UriResult.Err(InvalidUri.fromKind(UriErrorKind.TooLong));
        }

        // Asterisk-form: "*"
        if (src.len == 1 && src[0] == (42 as u8)) {
            return UriResult.Ok(Uri {
                scheme_val: null,
                authority_val: null,
                path_and_query_val: PathAndQuery.fromStatic("*"),
            });
        }

        // Origin-form: starts with '/'
        if (src[0] == (47 as u8)) {
            match (PathAndQuery.fromBytes(src)) {
                PathAndQueryResult.Ok(pq) => {
                    return UriResult.Ok(Uri {
                        scheme_val: null,
                        authority_val: null,
                        path_and_query_val: pq,
                    });
                }
                PathAndQueryResult.Err(e) => return UriResult.Err(e),
            }
        }

        // Search for "://" (absolute-form with scheme + authority)
        let scheme_end: usize = src.len;
        let has_scheme_slashes: bool = false;
        let i: usize = 0;
        while (i + 2 < src.len) : (i += 1) {
            if (src[i] == (58 as u8) && src[i + 1] == (47 as u8) && src[i + 2] == (47 as u8)) {
                scheme_end = i;
                has_scheme_slashes = true;
                break;
            }
            if (src[i] == (47 as u8) || src[i] == (63 as u8) || src[i] == (35 as u8)) {
                break;
            }
        }

        if (has_scheme_slashes) {
            const scheme_slice = src[0..scheme_end];
            let parsed_scheme: Scheme = Scheme.HTTP;
            match (Scheme.fromBytes(scheme_slice)) {
                SchemeResult.Ok(sc) => { parsed_scheme = sc; }
                SchemeResult.Err(e) => return UriResult.Err(e),
            }

            const rest_start = scheme_end + 3;
            let auth_end = src.len;
            let j = rest_start;
            while (j < src.len) : (j += 1) {
                const b = src[j];
                if (b == (47 as u8) || b == (63 as u8) || b == (35 as u8)) {
                    auth_end = j;
                    break;
                }
            }

            const auth_slice = src[rest_start..auth_end];
            let parsed_auth: Authority? = null;
            if (auth_slice.len > 0) {
                match (Authority.fromBytes(auth_slice)) {
                    AuthorityResult.Ok(a) => { parsed_auth = a; }
                    AuthorityResult.Err(e) => return UriResult.Err(e),
                }
            }

            let parsed_pq: PathAndQuery? = null;
            if (auth_end < src.len) {
                const pq_slice = src[auth_end..src.len];
                if (pq_slice.len > 0 && pq_slice[0] != (35 as u8)) {
                    match (PathAndQuery.fromBytes(pq_slice)) {
                        PathAndQueryResult.Ok(pq) => { parsed_pq = pq; }
                        PathAndQueryResult.Err(e) => return UriResult.Err(e),
                    }
                }
            }

            return UriResult.Ok(Uri {
                scheme_val: parsed_scheme,
                authority_val: parsed_auth,
                path_and_query_val: parsed_pq,
            });
        }

        // Check for scheme without "://" (e.g. "urn:isbn:0451450523" or authority-form "host:port")
        let first_colon: usize = src.len;
        let has_slash: bool = false;
        let k: usize = 0;
        while (k < src.len) : (k += 1) {
            if (src[k] == (58 as u8) && first_colon == src.len) {
                first_colon = k;
            }
            if (src[k] == (47 as u8)) {
                has_slash = true;
            }
        }

        // Authority-form (no '/', has valid authority)
        if (!has_slash) {
            match (Authority.fromBytes(src)) {
                AuthorityResult.Ok(a) => {
                    return UriResult.Ok(Uri {
                        scheme_val: null,
                        authority_val: a,
                        path_and_query_val: null,
                    });
                }
                AuthorityResult.Err(_) => {}
            }
        }

        // Relative path-and-query fallback
        match (PathAndQuery.fromBytes(src)) {
            PathAndQueryResult.Ok(pq) => {
                return UriResult.Ok(Uri {
                    scheme_val: null,
                    authority_val: null,
                    path_and_query_val: pq,
                });
            }
            PathAndQueryResult.Err(e) => return UriResult.Err(e),
        }
    }

    /// Attempt to convert `UriParts` into a validated `Uri` (`Uri::from_parts`).
    pub static fn fromParts(parts: UriParts): UriPartsResult {
        if (sc := parts.scheme) {
            if (auth := parts.authority) {
                * = sc;
                * = auth;
                return UriPartsResult.Ok(Uri {
                    scheme_val: parts.scheme,
                    authority_val: parts.authority,
                    path_and_query_val: parts.path_and_query,
                });
            }
            if (_ := parts.path_and_query) {
                return UriPartsResult.Ok(Uri {
                    scheme_val: parts.scheme,
                    authority_val: null,
                    path_and_query_val: parts.path_and_query,
                });
            }
            return UriPartsResult.Err(InvalidUriParts.fromKind(UriErrorKind.AuthorityMissing));
        }

        if (_ := parts.authority) {
            if (_ := parts.path_and_query) {
                return UriPartsResult.Err(InvalidUriParts.fromKind(UriErrorKind.SchemeMissing));
            }
            return UriPartsResult.Ok(Uri {
                scheme_val: null,
                authority_val: parts.authority,
                path_and_query_val: null,
            });
        }

        if (_ := parts.path_and_query) {
            return UriPartsResult.Ok(Uri {
                scheme_val: null,
                authority_val: null,
                path_and_query_val: parts.path_and_query,
            });
        }

        return UriPartsResult.Ok(Uri.default());
    }

    /// Convert this `Uri` into its constituent `UriParts` (`into_parts`).
    pub fn intoParts(): UriParts {
        return UriParts {
            scheme: _.scheme_val,
            authority: _.authority_val,
            path_and_query: _.path_and_query_val,
        };
    }

    /// Returns the path & query components of the URI, if present.
    pub fn pathAndQuery(): PathAndQuery? {
        return _.path_and_query_val;
    }

    /// Returns the path component of the URI (defaults to `"/"` for absolute URIs without path).
    pub fn path(): string {
        if (pq := _.path_and_query_val) {
            return pq.path();
        }
        if (_ := _.scheme_val) {
            return "/";
        }
        return "";
    }

    /// Returns the scheme component of the URI, if present.
    pub fn scheme(): Scheme? {
        return _.scheme_val;
    }

    /// Returns the scheme as a string slice, if present (`scheme_str`).
    pub fn schemeStr(): string? {
        if (sc := _.scheme_val) {
            return sc.asStr();
        }
        return null;
    }

    /// Returns the authority component of the URI, if present.
    pub fn authority(): Authority? {
        return _.authority_val;
    }

    /// Returns the host of this URI, if an authority is present.
    pub fn host(): string? {
        if (auth := _.authority_val) {
            return auth.host();
        }
        return null;
    }

    /// Returns the port of this URI, if present.
    pub fn port(): Port? {
        if (auth := _.authority_val) {
            return auth.port();
        }
        return null;
    }

    /// Returns the port number as `u16`, if present (`port_u16`).
    pub fn portU16(): u16? {
        if (auth := _.authority_val) {
            return auth.portU16();
        }
        return null;
    }

    /// Returns the query string of this URI, if present.
    pub fn query(): string? {
        if (pq := _.path_and_query_val) {
            return pq.query();
        }
        return null;
    }

    /// Format this `Uri` into a caller-provided buffer (mirrors `fmt::Display`).
    /// Returns the number of bytes written.
    @cfg(FEATURE_STD)
    pub fn formatInto(out: []u8): usize {
        let pos: usize = 0;
        if (sc := _.scheme_val) {
            pos = uriCopyStr(out, pos, sc.asStr());
            pos = uriCopyStr(out, pos, ":");
            if (_ := _.authority_val) {
                pos = uriCopyStr(out, pos, "//");
            }
        }
        if (auth := _.authority_val) {
            pos = uriCopyStr(out, pos, auth.asStr());
        }
        if (pq := _.path_and_query_val) {
            const pqs = pq.asStr();
            if (pqs.len > 0) {
                pos = uriCopyStr(out, pos, pqs);
            } else if (_ := _.scheme_val) {
                pos = uriCopyStr(out, pos, "/");
            }
        } else if (_ := _.scheme_val) {
            pos = uriCopyStr(out, pos, "/");
        }
        return pos;
    }

    /// Format this `Uri` into a `ByteStr`.
    pub fn toByteStr(): ByteStr {
        let out = ByteStr.new();
        const n = _.formatInto(out.data[0..URI_BUF_MAX]);
        out.len_bytes = n as u16;
        return out;
    }

    /// Compare equality with another `Uri` (RFC 3986 normalized comparison).
    pub fn eq(other: Uri): bool {
        const a = _.toByteStr();
        const b = other.toByteStr();
        return a.eq(b);
    }

    /// Compare equality directly against a string slice.
    pub fn eqStr(other: string): bool {
        match (Uri.fromStr(other)) {
            UriResult.Ok(u) => return _.eq(u),
            UriResult.Err(_) => return false,
        }
    }

    /// Lexicographical comparison with another `Uri` (`-1`, `0`, `1`).
    pub fn cmp(other: Uri): i8 {
        const a = _.toByteStr();
        const b = other.toByteStr();
        return a.cmp(b);
    }

    /// Compute a 64-bit hash of this `Uri`.
    pub fn hashValue(): u64 {
        const bs = _.toByteStr();
        return bs.hashValue();
    }

    /// Return `true` if this `Uri` is in absolute-form (has a scheme).
    pub fn isAbsolute(): bool {
        if (_ := _.scheme_val) {
            return true;
        }
        return false;
    }

    /// Return `true` if this `Uri` is in origin-form (no scheme, no authority, path starts with `'/'`).
    pub fn isOriginForm(): bool {
        if (_ := _.scheme_val) { return false; }
        if (_ := _.authority_val) { return false; }
        const p = _.path();
        return p.len > 0 && p[0] == (47 as u8);
    }

    /// Return `true` if this `Uri` is in authority-form (no scheme, has authority, no path).
    pub fn isAuthorityForm(): bool {
        if (_ := _.scheme_val) { return false; }
        if (_ := _.path_and_query_val) { return false; }
        if (_ := _.authority_val) { return true; }
        return false;
    }

    /// Return `true` if this `Uri` is in asterisk-form (`*`).
    pub fn isAsteriskForm(): bool {
        if (_ := _.scheme_val) { return false; }
        if (_ := _.authority_val) { return false; }
        const p = _.path();
        return p.len == 1 && p[0] == (42 as u8);
    }

    /// Return the effective port number (explicit port, or scheme default port if known).
    pub fn effectivePort(): u16? {
        if (p := _.portU16()) {
            return p;
        }
        if (sc := _.scheme_val) {
            return sc.defaultPort();
        }
        return null;
    }

    /// Format the origin (`scheme://authority`) into `out`, returning bytes written.
    /// Returns `0` if either scheme or authority is absent.
    pub fn formatOriginInto(out: []u8): usize {
        if (sc := _.scheme_val) {
            if (auth := _.authority_val) {
                let pos: usize = 0;
                pos = uriCopyStr(out, pos, sc.asStr());
                pos = uriCopyStr(out, pos, "://");
                pos = uriCopyStr(out, pos, auth.asStr());
                return pos;
            }
        }
        return 0;
    }
}

/// A builder for `Uri`s (`http::uri::Builder` from `src/uri/builder.rs`).
@[Copy, Clone, Debug]
pub struct UriBuilder {
    /// Accumulated URI parts.
    pub parts: UriParts,
    /// Deferred parse error if any builder step failed.
    pub err: InvalidUri?,

    /// Creates a new default instance of `UriBuilder`.
    pub static fn new(): UriBuilder {
        return UriBuilder {
            parts: UriParts.default(),
            err: null,
        };
    }

    /// Creates a new default instance of `UriBuilder` (`Default`).
    pub static fn default(): UriBuilder {
        return UriBuilder.new();
    }

    /// Initialize a `UriBuilder` from an existing `Uri` (`From<Uri>`).
    pub static fn fromUri(uri: Uri): UriBuilder {
        return UriBuilder {
            parts: uri.intoParts(),
            err: null,
        };
    }

    /// Set the `Scheme` for this URI.
    pub fn scheme(sc: Scheme): UriBuilder {
        let next = _;
        if (_ := next.err) {
            return next;
        }
        next.parts.scheme = sc;
        return next;
    }

    /// Parse and set the `Scheme` from a string slice.
    pub fn schemeStr(sc: string): UriBuilder {
        let next = _;
        if (_ := next.err) {
            return next;
        }
        match (Scheme.fromStr(sc)) {
            SchemeResult.Ok(parsed) => {
                next.parts.scheme = parsed;
            }
            SchemeResult.Err(e) => {
                next.err = e;
            }
        }
        return next;
    }

    /// Set the `Authority` for this URI.
    pub fn authority(auth: Authority): UriBuilder {
        let next = _;
        if (_ := next.err) {
            return next;
        }
        next.parts.authority = auth;
        return next;
    }

    /// Parse and set the `Authority` from a string slice.
    pub fn authorityStr(auth: string): UriBuilder {
        let next = _;
        if (_ := next.err) {
            return next;
        }
        match (Authority.fromStr(auth)) {
            AuthorityResult.Ok(parsed) => {
                next.parts.authority = parsed;
            }
            AuthorityResult.Err(e) => {
                next.err = e;
            }
        }
        return next;
    }

    /// Set the `PathAndQuery` for this URI.
    pub fn pathAndQuery(pq: PathAndQuery): UriBuilder {
        let next = _;
        if (_ := next.err) {
            return next;
        }
        next.parts.path_and_query = pq;
        return next;
    }

    /// Parse and set the `PathAndQuery` from a string slice.
    /// An empty string yields `PathAndQuery.empty()` (matching Rust `uri::Builder::path_and_query`).
    pub fn pathAndQueryStr(pq: string): UriBuilder {
        let next = _;
        if (_ := next.err) {
            return next;
        }
        if (pq.len == 0) {
            next.parts.path_and_query = PathAndQuery.empty();
            return next;
        }
        match (PathAndQuery.fromStr(pq)) {
            PathAndQueryResult.Ok(parsed) => {
                next.parts.path_and_query = parsed;
            }
            PathAndQueryResult.Err(e) => {
                next.err = e;
            }
        }
        return next;
    }

    /// Consume this builder and construct a validated `Uri`.
    pub fn build(): UriResult {
        if (e := _.err) {
            return UriResult.Err(e);
        }
        match (Uri.fromParts(_.parts)) {
            UriPartsResult.Ok(u) => return UriResult.Ok(u),
            UriPartsResult.Err(ep) => return UriResult.Err(ep.inner),
        }
    }
}

// ============================================================================
// Migrated Rust `macro_rules! part!` & `macro_rules! test_parse!` (`src/uri/tests.rs`)
// ============================================================================

/// Migrated from Rust `macro_rules! part!` (`http-1.5.0/src/uri/tests.rs`).
/// Parses a `Scheme` string into an optional `Scheme`.
pub fn uriPartScheme(s: string): Scheme? {
    match (Scheme.fromStr(s)) {
        SchemeResult.Ok(v) => return v,
        SchemeResult.Err(_) => return null,
    }
}

/// Migrated from Rust `macro_rules! part!` (`http-1.5.0/src/uri/tests.rs`).
/// Parses an `Authority` string into an optional `Authority`.
pub fn uriPartAuthority(s: string): Authority? {
    match (Authority.fromStr(s)) {
        AuthorityResult.Ok(v) => return v,
        AuthorityResult.Err(_) => return null,
    }
}

/// Migrated from Rust `macro_rules! part!` (`http-1.5.0/src/uri/tests.rs`).
/// Parses a `PathAndQuery` string into an optional `PathAndQuery`.
pub fn uriPartPathAndQuery(s: string): PathAndQuery? {
    match (PathAndQuery.fromStr(s)) {
        PathAndQueryResult.Ok(v) => return v,
        PathAndQueryResult.Err(_) => return null,
    }
}

/// Expectation descriptor for migrated `macro_rules! test_parse!` (`http-1.5.0/src/uri/tests.rs`).
@[Copy, Clone, Debug]
pub struct UriParseExpectation {
    /// Expected scheme string (or `null`).
    pub scheme: string?,
    /// Expected host string (or `null`).
    pub host: string?,
    /// Expected port number (or `null`).
    pub port: u16?,
    /// Expected path string.
    pub path: string,
    /// Expected query string (or `null`).
    pub query: string?,
}

/// Migrated from Rust `macro_rules! test_parse!` (`http-1.5.0/src/uri/tests.rs`).
///
/// Parses `orig_str`, verifies all expected URI components (`scheme`, `host`,
/// `port`, `path`, `query`), and verifies round-trip formatting parity.
pub fn verifyUriParse(orig_str: string, expected: UriParseExpectation): bool {
    match (Uri.fromStr(orig_str)) {
        UriResult.Err(_) => return false,
        UriResult.Ok(u) => {
            if (exp_s := expected.scheme) {
                if (got_s := u.schemeStr()) {
                    if (!uriBytesEq(got_s, exp_s)) { return false; }
                } else {
                    return false;
                }
            } else {
                if (_ := u.schemeStr()) { return false; }
            }

            if (exp_h := expected.host) {
                if (got_h := u.host()) {
                    if (!uriBytesEq(got_h, exp_h)) { return false; }
                } else {
                    return false;
                }
            } else {
                if (_ := u.host()) { return false; }
            }

            if (exp_p := expected.port) {
                if (got_p := u.portU16()) {
                    if (got_p != exp_p) { return false; }
                } else {
                    return false;
                }
            } else {
                if (_ := u.portU16()) { return false; }
            }

            if (!uriBytesEq(u.path(), expected.path)) {
                return false;
            }

            if (exp_q := expected.query) {
                if (got_q := u.query()) {
                    if (!uriBytesEq(got_q, exp_q)) { return false; }
                } else {
                    return false;
                }
            } else {
                if (_ := u.query()) { return false; }
            }

            // Round-trip check
            const formatted = u.toByteStr();
            match (Uri.fromStr(formatted.asStr())) {
                UriResult.Ok(roundtrip) => return roundtrip.eq(u),
                UriResult.Err(_) => return false,
            }
        }
    }
}

/// Copy `src` into `out[pos..]` and return updated cursor.
fn uriCopyStr(out: []u8, pos: usize, src: string): usize {
    let p = pos;
    let i: usize = 0;
    while (i < src.len && p < out.len) : (i += 1) {
        out[p] = src[i];
        p += 1;
    }
    return p;
}

/// A single `key=value` query parameter parsed from a URI query string.
@[Copy, Clone, Debug]
pub struct QueryParam {
    /// Parameter key (before `'='`).
    pub key: ByteStr,
    /// Parameter value (after `'='`, empty if no `'='` present).
    pub value: ByteStr,
    /// Whether `'='` was present in the parameter segment.
    pub has_equals: bool,
}

/// Zero-allocation iterator over `'&'`-separated `key=value` pairs in a URI query string.
@[Copy, Clone, Debug]
pub struct QueryIter {
    /// Underlying query string buffer (without leading `'?'`).
    pub query: ByteStr,
    /// Current scan byte offset.
    pub pos: usize,

    /// Construct a `QueryIter` from a `Uri`.
    pub static fn fromUri(u: Uri): QueryIter {
        if (q := u.query()) {
            return QueryIter {
                query: ByteStr.fromStatic(q),
                pos: 0,
            };
        }
        return QueryIter {
            query: ByteStr.new(),
            pos: 0,
        };
    }

    /// Construct a `QueryIter` directly from a query string slice.
    pub static fn fromStr(q: string): QueryIter {
        return QueryIter {
            query: ByteStr.fromStatic(q),
            pos: 0,
        };
    }

    /// Advance and return the next `QueryParam`, or `null` when exhausted.
    pub fn next(*_): QueryParam? {
        const bytes = _.query.asBytes();
        const total = bytes.len;
        while (_.pos < total) {
            const start = _.pos;
            let eq_pos: usize = total;
            while (_.pos < total && bytes[_.pos] != (38 as u8)) : (_.pos += 1) { // '&'
                if (bytes[_.pos] == (61 as u8) && eq_pos == total) { // '='
                    eq_pos = _.pos;
                }
            }
            const end = _.pos;
            if (_.pos < total && bytes[_.pos] == (38 as u8)) {
                _.pos += 1;
            }
            if (end == start) {
                continue;
            }
            if (eq_pos < end) {
                return QueryParam {
                    key: ByteStr.fromUtf8Unchecked(bytes[start..eq_pos]),
                    value: ByteStr.fromUtf8Unchecked(bytes[(eq_pos + 1)..end]),
                    has_equals: true,
                };
            }
            return QueryParam {
                key: ByteStr.fromUtf8Unchecked(bytes[start..end]),
                value: ByteStr.new(),
                has_equals: false,
            };
        }
        return null;
    }
}

/// Look up the first query parameter matching `key` in `u`, or `null` if absent.
pub fn uriFindQueryParam(u: Uri, key: string): ByteStr? {
    let it = QueryIter.fromUri(u);
    while (param := it.next()) {
        if (uriBytesEq(param.key.asBytes(), key)) {
            return param.value;
        }
    }
    return null;
}

/// RFC 3986 Section 5.2.4 `remove_dot_segments`: normalize `.` and `..` path segments
/// into a canonical `ByteStr` path.
pub fn normalizeUriPath(path: string): ByteStr {
    if (path.len == 0) {
        return ByteStr.fromStatic("/");
    }
    let seg_starts: [64]usize = [0; 64];
    let seg_ends: [64]usize = [0; 64];
    let seg_count: usize = 0;
    const leading_slash = path[0] == (47 as u8);
    const trailing_slash = path.len > 1 && path[path.len - 1] == (47 as u8);

    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == (47 as u8)) : (i += 1) {}
        const start = i;
        while (i < path.len && path[i] != (47 as u8)) : (i += 1) {}
        const end = i;
        if (end == start) {
            continue;
        }
        const seg = path[start..end];
        if (seg.len == 1 && seg[0] == (46 as u8)) {
            continue;
        }
        if (seg.len == 2 && seg[0] == (46 as u8) && seg[1] == (46 as u8)) {
            if (seg_count > 0) {
                seg_count -= 1;
            }
            continue;
        }
        if (seg_count < 64) {
            seg_starts[seg_count] = start;
            seg_ends[seg_count] = end;
            seg_count += 1;
        }
    }

    let out = ByteStr.new();
    let pos: usize = 0;
    if (leading_slash) {
        out.data[pos] = 47 as u8;
        pos += 1;
    }
    let s: usize = 0;
    while (s < seg_count) : (s += 1) {
        if (s > 0 && pos < URI_BUF_MAX) {
            out.data[pos] = 47 as u8;
            pos += 1;
        }
        let j = seg_starts[s];
        while (j < seg_ends[s] && pos < URI_BUF_MAX) : (j += 1) {
            out.data[pos] = path[j];
            pos += 1;
        }
    }
    if (trailing_slash && seg_count > 0 && pos < URI_BUF_MAX) {
        out.data[pos] = 47 as u8;
        pos += 1;
    }
    if (pos == 0) {
        out.data[0] = 47 as u8;
        pos = 1;
    }
    out.len_bytes = pos as u16;
    return out;
}
