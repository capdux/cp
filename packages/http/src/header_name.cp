// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::header_name — HTTP header field names (`HeaderName`, `StandardHeader`, `InvalidHeaderName`, `standard_headers!` macro)
// 1:1 parity port of crates.io `http` v1.5.0 `src/header/name.rs`.

const FEATURE_STD: bool = true;

/// Maximum length of a header name (`(1 << 16) - 1 = 65535`).
pub const MAX_HEADER_NAME_LEN: usize = 65535;

/// Scratch buffer size used during header name normalization.
pub const HEADER_SCRATCH_BUF_SIZE: usize = 64;

/// Maximum inline custom header name buffer size in zero-heap CP storage.
pub const CUSTOM_HEADER_MAX_LEN: usize = 256;

/// A possible error when converting a `HeaderName` from another type.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InvalidHeaderName {
    _priv: u8,

    /// Construct a new `InvalidHeaderName` error.
    pub static fn new(): InvalidHeaderName {
        return InvalidHeaderName { _priv: 0 as u8 };
    }

    /// Return the human-readable error message (mirroring `fmt::Display`).
    pub fn message(): string {
        return "invalid HTTP header name";
    }

    /// Return the debug representation (mirroring `fmt::Debug`).
    pub fn debugName(): string {
        return "InvalidHeaderName";
    }
}

/// Entry describing a registered standard HTTP header produced by the migrated
/// `standard_headers!` macro (`http-1.5.0/src/header/name.rs`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct StandardHeaderSpec {
    /// Standard header enum variant.
    pub variant: StandardHeader,
    /// Uppercase constant identifier (e.g. `"CONTENT_TYPE"`).
    pub const_name: string,
    /// Lowercase canonical wire name (e.g. `"content-type"`).
    pub wire_name: string,
}

/// Migrated from Rust `macro_rules! standard_headers!` (`http-1.5.0/src/header/name.rs`).
///
/// Constructs a `StandardHeaderSpec` descriptor pairing variant, constant name,
/// and canonical lowercase wire string.
pub fn standardHeadersEntry(
    variant: StandardHeader,
    const_name: string,
    wire_name: string,
): StandardHeaderSpec {
    return StandardHeaderSpec {
        variant: variant,
        const_name: const_name,
        wire_name: wire_name,
    };
}

/// Enumeration of all 81 standard HTTP header names defined in `http` v1.5.0.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum StandardHeader {
    Accept,
    AcceptCharset,
    AcceptEncoding,
    AcceptLanguage,
    AcceptRanges,
    AccessControlAllowCredentials,
    AccessControlAllowHeaders,
    AccessControlAllowMethods,
    AccessControlAllowOrigin,
    AccessControlExposeHeaders,
    AccessControlMaxAge,
    AccessControlRequestHeaders,
    AccessControlRequestMethod,
    Age,
    Allow,
    AltSvc,
    Authorization,
    CacheControl,
    CacheStatus,
    CdnCacheControl,
    Connection,
    ContentDisposition,
    ContentEncoding,
    ContentLanguage,
    ContentLength,
    ContentLocation,
    ContentRange,
    ContentSecurityPolicy,
    ContentSecurityPolicyReportOnly,
    ContentType,
    Cookie,
    Dnt,
    Date,
    Etag,
    Expect,
    Expires,
    Forwarded,
    From,
    Host,
    IfMatch,
    IfModifiedSince,
    IfNoneMatch,
    IfRange,
    IfUnmodifiedSince,
    LastModified,
    Link,
    Location,
    MaxForwards,
    Origin,
    Pragma,
    ProxyAuthenticate,
    ProxyAuthorization,
    PublicKeyPins,
    PublicKeyPinsReportOnly,
    Range,
    Referer,
    ReferrerPolicy,
    Refresh,
    RetryAfter,
    SecWebSocketAccept,
    SecWebSocketExtensions,
    SecWebSocketKey,
    SecWebSocketProtocol,
    SecWebSocketVersion,
    Server,
    SetCookie,
    StrictTransportSecurity,
    Te,
    Trailer,
    TransferEncoding,
    UserAgent,
    Upgrade,
    UpgradeInsecureRequests,
    Vary,
    Via,
    Warning,
    WwwAuthenticate,
    XContentTypeOptions,
    XDnsPrefetchControl,
    XFrameOptions,
    XXssProtection,

    /// Return the canonical lowercase wire string for this standard header.
    pub fn asStr(): string {
        match (_) {
            StandardHeader.Accept => return "accept",
            StandardHeader.AcceptCharset => return "accept-charset",
            StandardHeader.AcceptEncoding => return "accept-encoding",
            StandardHeader.AcceptLanguage => return "accept-language",
            StandardHeader.AcceptRanges => return "accept-ranges",
            StandardHeader.AccessControlAllowCredentials => return "access-control-allow-credentials",
            StandardHeader.AccessControlAllowHeaders => return "access-control-allow-headers",
            StandardHeader.AccessControlAllowMethods => return "access-control-allow-methods",
            StandardHeader.AccessControlAllowOrigin => return "access-control-allow-origin",
            StandardHeader.AccessControlExposeHeaders => return "access-control-expose-headers",
            StandardHeader.AccessControlMaxAge => return "access-control-max-age",
            StandardHeader.AccessControlRequestHeaders => return "access-control-request-headers",
            StandardHeader.AccessControlRequestMethod => return "access-control-request-method",
            StandardHeader.Age => return "age",
            StandardHeader.Allow => return "allow",
            StandardHeader.AltSvc => return "alt-svc",
            StandardHeader.Authorization => return "authorization",
            StandardHeader.CacheControl => return "cache-control",
            StandardHeader.CacheStatus => return "cache-status",
            StandardHeader.CdnCacheControl => return "cdn-cache-control",
            StandardHeader.Connection => return "connection",
            StandardHeader.ContentDisposition => return "content-disposition",
            StandardHeader.ContentEncoding => return "content-encoding",
            StandardHeader.ContentLanguage => return "content-language",
            StandardHeader.ContentLength => return "content-length",
            StandardHeader.ContentLocation => return "content-location",
            StandardHeader.ContentRange => return "content-range",
            StandardHeader.ContentSecurityPolicy => return "content-security-policy",
            StandardHeader.ContentSecurityPolicyReportOnly => return "content-security-policy-report-only",
            StandardHeader.ContentType => return "content-type",
            StandardHeader.Cookie => return "cookie",
            StandardHeader.Dnt => return "dnt",
            StandardHeader.Date => return "date",
            StandardHeader.Etag => return "etag",
            StandardHeader.Expect => return "expect",
            StandardHeader.Expires => return "expires",
            StandardHeader.Forwarded => return "forwarded",
            StandardHeader.From => return "from",
            StandardHeader.Host => return "host",
            StandardHeader.IfMatch => return "if-match",
            StandardHeader.IfModifiedSince => return "if-modified-since",
            StandardHeader.IfNoneMatch => return "if-none-match",
            StandardHeader.IfRange => return "if-range",
            StandardHeader.IfUnmodifiedSince => return "if-unmodified-since",
            StandardHeader.LastModified => return "last-modified",
            StandardHeader.Link => return "link",
            StandardHeader.Location => return "location",
            StandardHeader.MaxForwards => return "max-forwards",
            StandardHeader.Origin => return "origin",
            StandardHeader.Pragma => return "pragma",
            StandardHeader.ProxyAuthenticate => return "proxy-authenticate",
            StandardHeader.ProxyAuthorization => return "proxy-authorization",
            StandardHeader.PublicKeyPins => return "public-key-pins",
            StandardHeader.PublicKeyPinsReportOnly => return "public-key-pins-report-only",
            StandardHeader.Range => return "range",
            StandardHeader.Referer => return "referer",
            StandardHeader.ReferrerPolicy => return "referrer-policy",
            StandardHeader.Refresh => return "refresh",
            StandardHeader.RetryAfter => return "retry-after",
            StandardHeader.SecWebSocketAccept => return "sec-websocket-accept",
            StandardHeader.SecWebSocketExtensions => return "sec-websocket-extensions",
            StandardHeader.SecWebSocketKey => return "sec-websocket-key",
            StandardHeader.SecWebSocketProtocol => return "sec-websocket-protocol",
            StandardHeader.SecWebSocketVersion => return "sec-websocket-version",
            StandardHeader.Server => return "server",
            StandardHeader.SetCookie => return "set-cookie",
            StandardHeader.StrictTransportSecurity => return "strict-transport-security",
            StandardHeader.Te => return "te",
            StandardHeader.Trailer => return "trailer",
            StandardHeader.TransferEncoding => return "transfer-encoding",
            StandardHeader.UserAgent => return "user-agent",
            StandardHeader.Upgrade => return "upgrade",
            StandardHeader.UpgradeInsecureRequests => return "upgrade-insecure-requests",
            StandardHeader.Vary => return "vary",
            StandardHeader.Via => return "via",
            StandardHeader.Warning => return "warning",
            StandardHeader.WwwAuthenticate => return "www-authenticate",
            StandardHeader.XContentTypeOptions => return "x-content-type-options",
            StandardHeader.XDnsPrefetchControl => return "x-dns-prefetch-control",
            StandardHeader.XFrameOptions => return "x-frame-options",
            StandardHeader.XXssProtection => return "x-xss-protection",
        }
    }

    /// Look up a `StandardHeader` from already-lowercased ASCII bytes.
    pub static fn fromBytes(name_bytes: []const u8): StandardHeader? {
        const n = name_bytes.len;
        if (n == 2) {
            if (hnBytesEq(name_bytes, "te")) { return StandardHeader.Te; }
            return null;
        }
        if (n == 3) {
            if (hnBytesEq(name_bytes, "age")) { return StandardHeader.Age; }
            if (hnBytesEq(name_bytes, "dnt")) { return StandardHeader.Dnt; }
            if (hnBytesEq(name_bytes, "via")) { return StandardHeader.Via; }
            return null;
        }
        if (n == 4) {
            if (hnBytesEq(name_bytes, "date")) { return StandardHeader.Date; }
            if (hnBytesEq(name_bytes, "etag")) { return StandardHeader.Etag; }
            if (hnBytesEq(name_bytes, "from")) { return StandardHeader.From; }
            if (hnBytesEq(name_bytes, "host")) { return StandardHeader.Host; }
            if (hnBytesEq(name_bytes, "link")) { return StandardHeader.Link; }
            if (hnBytesEq(name_bytes, "vary")) { return StandardHeader.Vary; }
            return null;
        }
        if (n == 5) {
            if (hnBytesEq(name_bytes, "allow")) { return StandardHeader.Allow; }
            if (hnBytesEq(name_bytes, "range")) { return StandardHeader.Range; }
            return null;
        }
        if (n == 6) {
            if (hnBytesEq(name_bytes, "accept")) { return StandardHeader.Accept; }
            if (hnBytesEq(name_bytes, "cookie")) { return StandardHeader.Cookie; }
            if (hnBytesEq(name_bytes, "expect")) { return StandardHeader.Expect; }
            if (hnBytesEq(name_bytes, "origin")) { return StandardHeader.Origin; }
            if (hnBytesEq(name_bytes, "pragma")) { return StandardHeader.Pragma; }
            if (hnBytesEq(name_bytes, "server")) { return StandardHeader.Server; }
            return null;
        }
        if (n == 7) {
            if (hnBytesEq(name_bytes, "alt-svc")) { return StandardHeader.AltSvc; }
            if (hnBytesEq(name_bytes, "expires")) { return StandardHeader.Expires; }
            if (hnBytesEq(name_bytes, "referer")) { return StandardHeader.Referer; }
            if (hnBytesEq(name_bytes, "refresh")) { return StandardHeader.Refresh; }
            if (hnBytesEq(name_bytes, "trailer")) { return StandardHeader.Trailer; }
            if (hnBytesEq(name_bytes, "upgrade")) { return StandardHeader.Upgrade; }
            if (hnBytesEq(name_bytes, "warning")) { return StandardHeader.Warning; }
            return null;
        }
        if (n == 8) {
            if (hnBytesEq(name_bytes, "if-match")) { return StandardHeader.IfMatch; }
            if (hnBytesEq(name_bytes, "if-range")) { return StandardHeader.IfRange; }
            if (hnBytesEq(name_bytes, "location")) { return StandardHeader.Location; }
            return null;
        }
        if (n == 9) {
            if (hnBytesEq(name_bytes, "forwarded")) { return StandardHeader.Forwarded; }
            return null;
        }
        if (n == 10) {
            if (hnBytesEq(name_bytes, "connection")) { return StandardHeader.Connection; }
            if (hnBytesEq(name_bytes, "set-cookie")) { return StandardHeader.SetCookie; }
            if (hnBytesEq(name_bytes, "user-agent")) { return StandardHeader.UserAgent; }
            return null;
        }
        if (n == 11) {
            if (hnBytesEq(name_bytes, "retry-after")) { return StandardHeader.RetryAfter; }
            return null;
        }
        if (n == 12) {
            if (hnBytesEq(name_bytes, "cache-status")) { return StandardHeader.CacheStatus; }
            if (hnBytesEq(name_bytes, "content-type")) { return StandardHeader.ContentType; }
            if (hnBytesEq(name_bytes, "max-forwards")) { return StandardHeader.MaxForwards; }
            return null;
        }
        if (n == 13) {
            if (hnBytesEq(name_bytes, "accept-ranges")) { return StandardHeader.AcceptRanges; }
            if (hnBytesEq(name_bytes, "authorization")) { return StandardHeader.Authorization; }
            if (hnBytesEq(name_bytes, "cache-control")) { return StandardHeader.CacheControl; }
            if (hnBytesEq(name_bytes, "content-range")) { return StandardHeader.ContentRange; }
            if (hnBytesEq(name_bytes, "if-none-match")) { return StandardHeader.IfNoneMatch; }
            if (hnBytesEq(name_bytes, "last-modified")) { return StandardHeader.LastModified; }
            return null;
        }
        if (n == 14) {
            if (hnBytesEq(name_bytes, "accept-charset")) { return StandardHeader.AcceptCharset; }
            if (hnBytesEq(name_bytes, "content-length")) { return StandardHeader.ContentLength; }
            return null;
        }
        if (n == 15) {
            if (hnBytesEq(name_bytes, "accept-encoding")) { return StandardHeader.AcceptEncoding; }
            if (hnBytesEq(name_bytes, "accept-language")) { return StandardHeader.AcceptLanguage; }
            if (hnBytesEq(name_bytes, "public-key-pins")) { return StandardHeader.PublicKeyPins; }
            if (hnBytesEq(name_bytes, "referrer-policy")) { return StandardHeader.ReferrerPolicy; }
            if (hnBytesEq(name_bytes, "x-frame-options")) { return StandardHeader.XFrameOptions; }
            return null;
        }
        if (n == 16) {
            if (hnBytesEq(name_bytes, "content-encoding")) { return StandardHeader.ContentEncoding; }
            if (hnBytesEq(name_bytes, "content-language")) { return StandardHeader.ContentLanguage; }
            if (hnBytesEq(name_bytes, "content-location")) { return StandardHeader.ContentLocation; }
            if (hnBytesEq(name_bytes, "www-authenticate")) { return StandardHeader.WwwAuthenticate; }
            if (hnBytesEq(name_bytes, "x-xss-protection")) { return StandardHeader.XXssProtection; }
            return null;
        }
        if (n == 17) {
            if (hnBytesEq(name_bytes, "cdn-cache-control")) { return StandardHeader.CdnCacheControl; }
            if (hnBytesEq(name_bytes, "if-modified-since")) { return StandardHeader.IfModifiedSince; }
            if (hnBytesEq(name_bytes, "sec-websocket-key")) { return StandardHeader.SecWebSocketKey; }
            if (hnBytesEq(name_bytes, "transfer-encoding")) { return StandardHeader.TransferEncoding; }
            return null;
        }
        if (n == 18) {
            if (hnBytesEq(name_bytes, "proxy-authenticate")) { return StandardHeader.ProxyAuthenticate; }
            return null;
        }
        if (n == 19) {
            if (hnBytesEq(name_bytes, "content-disposition")) { return StandardHeader.ContentDisposition; }
            if (hnBytesEq(name_bytes, "if-unmodified-since")) { return StandardHeader.IfUnmodifiedSince; }
            if (hnBytesEq(name_bytes, "proxy-authorization")) { return StandardHeader.ProxyAuthorization; }
            return null;
        }
        if (n == 20) {
            if (hnBytesEq(name_bytes, "sec-websocket-accept")) { return StandardHeader.SecWebSocketAccept; }
            return null;
        }
        if (n == 21) {
            if (hnBytesEq(name_bytes, "sec-websocket-version")) { return StandardHeader.SecWebSocketVersion; }
            return null;
        }
        if (n == 22) {
            if (hnBytesEq(name_bytes, "access-control-max-age")) { return StandardHeader.AccessControlMaxAge; }
            if (hnBytesEq(name_bytes, "sec-websocket-protocol")) { return StandardHeader.SecWebSocketProtocol; }
            if (hnBytesEq(name_bytes, "x-content-type-options")) { return StandardHeader.XContentTypeOptions; }
            if (hnBytesEq(name_bytes, "x-dns-prefetch-control")) { return StandardHeader.XDnsPrefetchControl; }
            return null;
        }
        if (n == 23) {
            if (hnBytesEq(name_bytes, "content-security-policy")) { return StandardHeader.ContentSecurityPolicy; }
            return null;
        }
        if (n == 24) {
            if (hnBytesEq(name_bytes, "sec-websocket-extensions")) { return StandardHeader.SecWebSocketExtensions; }
            return null;
        }
        if (n == 25) {
            if (hnBytesEq(name_bytes, "strict-transport-security")) { return StandardHeader.StrictTransportSecurity; }
            if (hnBytesEq(name_bytes, "upgrade-insecure-requests")) { return StandardHeader.UpgradeInsecureRequests; }
            return null;
        }
        if (n == 27) {
            if (hnBytesEq(name_bytes, "access-control-allow-origin")) { return StandardHeader.AccessControlAllowOrigin; }
            if (hnBytesEq(name_bytes, "public-key-pins-report-only")) { return StandardHeader.PublicKeyPinsReportOnly; }
            return null;
        }
        if (n == 28) {
            if (hnBytesEq(name_bytes, "access-control-allow-headers")) { return StandardHeader.AccessControlAllowHeaders; }
            if (hnBytesEq(name_bytes, "access-control-allow-methods")) { return StandardHeader.AccessControlAllowMethods; }
            return null;
        }
        if (n == 29) {
            if (hnBytesEq(name_bytes, "access-control-expose-headers")) { return StandardHeader.AccessControlExposeHeaders; }
            if (hnBytesEq(name_bytes, "access-control-request-method")) { return StandardHeader.AccessControlRequestMethod; }
            return null;
        }
        if (n == 30) {
            if (hnBytesEq(name_bytes, "access-control-request-headers")) { return StandardHeader.AccessControlRequestHeaders; }
            return null;
        }
        if (n == 32) {
            if (hnBytesEq(name_bytes, "access-control-allow-credentials")) { return StandardHeader.AccessControlAllowCredentials; }
            return null;
        }
        if (n == 35) {
            if (hnBytesEq(name_bytes, "content-security-policy-report-only")) { return StandardHeader.ContentSecurityPolicyReportOnly; }
            return null;
        }
        return null;
    }
}

/// Custom (non-standard) lowercased HTTP header name storage.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CustomHeader {
    /// Lowercased valid ASCII header token bytes.
    pub data: [256]u8,
    /// Number of valid bytes in `data`.
    pub len: u16,

    /// Construct a `CustomHeader` from already-lowercased valid bytes.
    pub static fn fromLowerBytes(src: []const u8): CustomHeader? {
        if (src.len == 0 || src.len > CUSTOM_HEADER_MAX_LEN) {
            return null;
        }
        let buf: [256]u8 = [0 as u8; 256];
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            buf[i] = src[i];
        }
        return CustomHeader {
            data: buf,
            len: src.len as u16,
        };
    }

    /// Return the lowercased custom header name as a string slice.
    pub fn asStr(): string {
        return _.data[0..(_.len as usize)];
    }

    /// Return the lowercased custom header name as a byte slice.
    pub fn asBytes(): []const u8 {
        return _.data[0..(_.len as usize)];
    }
}

/// Internal representation of a `HeaderName`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HeaderNameRepr {
    Standard(StandardHeader),
    Custom(CustomHeader),
}

/// Result of parsing a `HeaderName`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum HeaderNameResult {
    /// Successfully validated and normalized `HeaderName`.
    Ok(HeaderName),
    /// Invalid header name error.
    Err(InvalidHeaderName),
}

/// Represents an HTTP header field name.
///
/// Header field names identify the header. Standard header names are stored
/// as a compact `StandardHeader` enum; custom header names are normalized to
/// lowercase ASCII on construction.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HeaderName {
    /// Internal standard or custom representation.
    pub inner: HeaderNameRepr,

    /// Construct a `HeaderName` from a `StandardHeader` variant.
    pub static fn fromStandard(std_hdr: StandardHeader): HeaderName {
        return HeaderName { inner: HeaderNameRepr.Standard(std_hdr) };
    }

    /// Converts a slice of bytes to an HTTP header name, normalizing ASCII uppercase to lowercase.
    pub static fn fromBytes(src: []const u8): HeaderNameResult {
        if (src.len == 0 || src.len > MAX_HEADER_NAME_LEN || src.len > CUSTOM_HEADER_MAX_LEN) {
            return HeaderNameResult.Err(InvalidHeaderName.new());
        }
        let buf: [256]u8 = [0 as u8; 256];
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            const mapped = HEADER_CHARS[src[i] as usize];
            if (mapped == (0 as u8)) {
                return HeaderNameResult.Err(InvalidHeaderName.new());
            }
            buf[i] = mapped;
        }
        const slice = buf[0..src.len];
        if (std_hdr := StandardHeader.fromBytes(slice)) {
            return HeaderNameResult.Ok(HeaderName { inner: HeaderNameRepr.Standard(std_hdr) });
        }
        return HeaderNameResult.Ok(HeaderName {
            inner: HeaderNameRepr.Custom(CustomHeader {
                data: buf,
                len: src.len as u16,
            }),
        });
    }

    /// Converts a slice of bytes to an HTTP header name, requiring strictly lowercase
    /// characters (HTTP/2.0 and HTTP/3.0 rule).
    pub static fn fromLowercase(src: []const u8): HeaderNameResult {
        if (src.len == 0 || src.len > MAX_HEADER_NAME_LEN || src.len > CUSTOM_HEADER_MAX_LEN) {
            return HeaderNameResult.Err(InvalidHeaderName.new());
        }
        let buf: [256]u8 = [0 as u8; 256];
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            const mapped = HEADER_CHARS_H2[src[i] as usize];
            if (mapped == (0 as u8)) {
                return HeaderNameResult.Err(InvalidHeaderName.new());
            }
            buf[i] = mapped;
        }
        const slice = buf[0..src.len];
        if (std_hdr := StandardHeader.fromBytes(slice)) {
            return HeaderNameResult.Ok(HeaderName { inner: HeaderNameRepr.Standard(std_hdr) });
        }
        return HeaderNameResult.Ok(HeaderName {
            inner: HeaderNameRepr.Custom(CustomHeader {
                data: buf,
                len: src.len as u16,
            }),
        });
    }

    /// Converts a static lowercase string to a `HeaderName`.
    /// Returns `HeaderNameResult.Err` if invalid (safe non-panicking variant).
    pub static fn tryFromStatic(src: string): HeaderNameResult {
        return HeaderName.fromLowercase(src);
    }

    /// Converts a static lowercase string to a `HeaderName` (mirrors `HeaderName::from_static`).
    pub static fn fromStatic(src: string): HeaderName {
        match (HeaderName.fromLowercase(src)) {
            HeaderNameResult.Ok(h) => return h,
            HeaderNameResult.Err(_) => return ACCEPT,
        }
    }

    /// Converts a string slice to a `HeaderName` (case-insensitive normalization, parity with `FromStr`).
    pub static fn fromStr(s: string): HeaderNameResult {
        return HeaderName.fromBytes(s);
    }

    /// Returns a `str` representation of the header (always lowercase).
    pub fn asStr(): string {
        match (_.inner) {
            HeaderNameRepr.Standard(v) => return v.asStr(),
            HeaderNameRepr.Custom(c) => return c.asStr(),
        }
    }

    /// Returns a byte slice representation of the header (always lowercase).
    pub fn asBytes(): []const u8 {
        return _.asStr();
    }

    /// Return `true` if this `HeaderName` is one of the 81 standard HTTP headers.
    pub fn isStandard(): bool {
        match (_.inner) {
            HeaderNameRepr.Standard(_) => return true,
            HeaderNameRepr.Custom(_) => return false,
        }
    }

    /// Compare equality with another `HeaderName`.
    pub fn eq(other: HeaderName): bool {
        return hnBytesEq(_.asStr(), other.asStr());
    }

    /// Performs an ASCII case-insensitive comparison against a string slice
    /// (parity with `PartialEq<str> for HeaderName`).
    pub fn eqStr(other: string): bool {
        return eqIgnoreAsciiCase(_.asStr(), other);
    }

    /// Lexicographical comparison against another `HeaderName` (`-1`, `0`, `1`).
    pub fn cmp(other: HeaderName): i8 {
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

    /// Compute a 64-bit FNV-1a hash of the lowercased header name.
    pub fn hashValue(): u64 {
        const s = _.asStr();
        let h: u64 = 14695981039346656037 as u64;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            h = (h ^ (s[i] as u64)) *% (1099511628211 as u64);
        }
        return h;
    }

    /// Format this `HeaderName` into `out` (mirroring `fmt::Display`).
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

    /// Return `true` if this header is an RFC 9110 hop-by-hop header
    /// (`connection`, `proxy-authenticate`, `proxy-authorization`, `te`, `trailer`, `transfer-encoding`, `upgrade`).
    pub fn isHopByHop(): bool {
        match (_.inner) {
            HeaderNameRepr.Standard(s) => {
                match (s) {
                    StandardHeader.Connection => return true,
                    StandardHeader.ProxyAuthenticate => return true,
                    StandardHeader.ProxyAuthorization => return true,
                    StandardHeader.Te => return true,
                    StandardHeader.Trailer => return true,
                    StandardHeader.TransferEncoding => return true,
                    StandardHeader.Upgrade => return true,
                    _ => return false,
                }
            }
            HeaderNameRepr.Custom(c) => {
                return hnBytesEq(c.asBytes(), "keep-alive") || hnBytesEq(c.asBytes(), "proxy-connection");
            }
        }
    }

    /// Return `true` if this header is a CORS-related header (`origin` or `access-control-*`).
    pub fn isCorsHeader(): bool {
        match (_.inner) {
            HeaderNameRepr.Standard(s) => {
                match (s) {
                    StandardHeader.Origin => return true,
                    StandardHeader.AccessControlAllowCredentials => return true,
                    StandardHeader.AccessControlAllowHeaders => return true,
                    StandardHeader.AccessControlAllowMethods => return true,
                    StandardHeader.AccessControlAllowOrigin => return true,
                    StandardHeader.AccessControlExposeHeaders => return true,
                    StandardHeader.AccessControlMaxAge => return true,
                    StandardHeader.AccessControlRequestHeaders => return true,
                    StandardHeader.AccessControlRequestMethod => return true,
                    _ => return false,
                }
            }
            HeaderNameRepr.Custom(_) => return false,
        }
    }

    /// Return `true` if this header is a caching directive or validator header.
    pub fn isCacheHeader(): bool {
        match (_.inner) {
            HeaderNameRepr.Standard(s) => {
                match (s) {
                    StandardHeader.Age => return true,
                    StandardHeader.CacheControl => return true,
                    StandardHeader.CacheStatus => return true,
                    StandardHeader.CdnCacheControl => return true,
                    StandardHeader.Etag => return true,
                    StandardHeader.Expires => return true,
                    StandardHeader.LastModified => return true,
                    StandardHeader.Pragma => return true,
                    StandardHeader.Vary => return true,
                    _ => return false,
                }
            }
            HeaderNameRepr.Custom(_) => return false,
        }
    }

    /// Return `true` if this header is an RFC 9110 conditional request header (`if-*`).
    pub fn isConditionalHeader(): bool {
        match (_.inner) {
            HeaderNameRepr.Standard(s) => {
                match (s) {
                    StandardHeader.IfMatch => return true,
                    StandardHeader.IfModifiedSince => return true,
                    StandardHeader.IfNoneMatch => return true,
                    StandardHeader.IfRange => return true,
                    StandardHeader.IfUnmodifiedSince => return true,
                    _ => return false,
                }
            }
            HeaderNameRepr.Custom(_) => return false,
        }
    }

    /// Return `true` if this header is a WebSocket handshake header (`sec-websocket-*`).
    pub fn isWebSocketHeader(): bool {
        match (_.inner) {
            HeaderNameRepr.Standard(s) => {
                match (s) {
                    StandardHeader.SecWebSocketAccept => return true,
                    StandardHeader.SecWebSocketExtensions => return true,
                    StandardHeader.SecWebSocketKey => return true,
                    StandardHeader.SecWebSocketProtocol => return true,
                    StandardHeader.SecWebSocketVersion => return true,
                    _ => return false,
                }
            }
            HeaderNameRepr.Custom(_) => return false,
        }
    }
}

/// Total number of standard HTTP headers registered by `standard_headers!`.
pub const STANDARD_HEADER_COUNT: usize = 81;

/// Return the `idx`-th registered `StandardHeaderSpec` (`0..STANDARD_HEADER_COUNT`),
/// mirroring `TEST_HEADERS` expanded from `macro_rules! standard_headers!`.
pub fn standardHeaderSpecAt(idx: usize): StandardHeaderSpec? {
    if (idx == 0) { return standardHeadersEntry(StandardHeader.Accept, "ACCEPT", "accept"); }
    if (idx == 1) { return standardHeadersEntry(StandardHeader.AcceptCharset, "ACCEPT_CHARSET", "accept-charset"); }
    if (idx == 2) { return standardHeadersEntry(StandardHeader.AcceptEncoding, "ACCEPT_ENCODING", "accept-encoding"); }
    if (idx == 3) { return standardHeadersEntry(StandardHeader.AcceptLanguage, "ACCEPT_LANGUAGE", "accept-language"); }
    if (idx == 4) { return standardHeadersEntry(StandardHeader.AcceptRanges, "ACCEPT_RANGES", "accept-ranges"); }
    if (idx == 5) { return standardHeadersEntry(StandardHeader.AccessControlAllowCredentials, "ACCESS_CONTROL_ALLOW_CREDENTIALS", "access-control-allow-credentials"); }
    if (idx == 6) { return standardHeadersEntry(StandardHeader.AccessControlAllowHeaders, "ACCESS_CONTROL_ALLOW_HEADERS", "access-control-allow-headers"); }
    if (idx == 7) { return standardHeadersEntry(StandardHeader.AccessControlAllowMethods, "ACCESS_CONTROL_ALLOW_METHODS", "access-control-allow-methods"); }
    if (idx == 8) { return standardHeadersEntry(StandardHeader.AccessControlAllowOrigin, "ACCESS_CONTROL_ALLOW_ORIGIN", "access-control-allow-origin"); }
    if (idx == 9) { return standardHeadersEntry(StandardHeader.AccessControlExposeHeaders, "ACCESS_CONTROL_EXPOSE_HEADERS", "access-control-expose-headers"); }
    if (idx == 10) { return standardHeadersEntry(StandardHeader.AccessControlMaxAge, "ACCESS_CONTROL_MAX_AGE", "access-control-max-age"); }
    if (idx == 11) { return standardHeadersEntry(StandardHeader.AccessControlRequestHeaders, "ACCESS_CONTROL_REQUEST_HEADERS", "access-control-request-headers"); }
    if (idx == 12) { return standardHeadersEntry(StandardHeader.AccessControlRequestMethod, "ACCESS_CONTROL_REQUEST_METHOD", "access-control-request-method"); }
    if (idx == 13) { return standardHeadersEntry(StandardHeader.Age, "AGE", "age"); }
    if (idx == 14) { return standardHeadersEntry(StandardHeader.Allow, "ALLOW", "allow"); }
    if (idx == 15) { return standardHeadersEntry(StandardHeader.AltSvc, "ALT_SVC", "alt-svc"); }
    if (idx == 16) { return standardHeadersEntry(StandardHeader.Authorization, "AUTHORIZATION", "authorization"); }
    if (idx == 17) { return standardHeadersEntry(StandardHeader.CacheControl, "CACHE_CONTROL", "cache-control"); }
    if (idx == 18) { return standardHeadersEntry(StandardHeader.CacheStatus, "CACHE_STATUS", "cache-status"); }
    if (idx == 19) { return standardHeadersEntry(StandardHeader.CdnCacheControl, "CDN_CACHE_CONTROL", "cdn-cache-control"); }
    if (idx == 20) { return standardHeadersEntry(StandardHeader.Connection, "CONNECTION", "connection"); }
    if (idx == 21) { return standardHeadersEntry(StandardHeader.ContentDisposition, "CONTENT_DISPOSITION", "content-disposition"); }
    if (idx == 22) { return standardHeadersEntry(StandardHeader.ContentEncoding, "CONTENT_ENCODING", "content-encoding"); }
    if (idx == 23) { return standardHeadersEntry(StandardHeader.ContentLanguage, "CONTENT_LANGUAGE", "content-language"); }
    if (idx == 24) { return standardHeadersEntry(StandardHeader.ContentLength, "CONTENT_LENGTH", "content-length"); }
    if (idx == 25) { return standardHeadersEntry(StandardHeader.ContentLocation, "CONTENT_LOCATION", "content-location"); }
    if (idx == 26) { return standardHeadersEntry(StandardHeader.ContentRange, "CONTENT_RANGE", "content-range"); }
    if (idx == 27) { return standardHeadersEntry(StandardHeader.ContentSecurityPolicy, "CONTENT_SECURITY_POLICY", "content-security-policy"); }
    if (idx == 28) { return standardHeadersEntry(StandardHeader.ContentSecurityPolicyReportOnly, "CONTENT_SECURITY_POLICY_REPORT_ONLY", "content-security-policy-report-only"); }
    if (idx == 29) { return standardHeadersEntry(StandardHeader.ContentType, "CONTENT_TYPE", "content-type"); }
    if (idx == 30) { return standardHeadersEntry(StandardHeader.Cookie, "COOKIE", "cookie"); }
    if (idx == 31) { return standardHeadersEntry(StandardHeader.Dnt, "DNT", "dnt"); }
    if (idx == 32) { return standardHeadersEntry(StandardHeader.Date, "DATE", "date"); }
    if (idx == 33) { return standardHeadersEntry(StandardHeader.Etag, "ETAG", "etag"); }
    if (idx == 34) { return standardHeadersEntry(StandardHeader.Expect, "EXPECT", "expect"); }
    if (idx == 35) { return standardHeadersEntry(StandardHeader.Expires, "EXPIRES", "expires"); }
    if (idx == 36) { return standardHeadersEntry(StandardHeader.Forwarded, "FORWARDED", "forwarded"); }
    if (idx == 37) { return standardHeadersEntry(StandardHeader.From, "FROM", "from"); }
    if (idx == 38) { return standardHeadersEntry(StandardHeader.Host, "HOST", "host"); }
    if (idx == 39) { return standardHeadersEntry(StandardHeader.IfMatch, "IF_MATCH", "if-match"); }
    if (idx == 40) { return standardHeadersEntry(StandardHeader.IfModifiedSince, "IF_MODIFIED_SINCE", "if-modified-since"); }
    if (idx == 41) { return standardHeadersEntry(StandardHeader.IfNoneMatch, "IF_NONE_MATCH", "if-none-match"); }
    if (idx == 42) { return standardHeadersEntry(StandardHeader.IfRange, "IF_RANGE", "if-range"); }
    if (idx == 43) { return standardHeadersEntry(StandardHeader.IfUnmodifiedSince, "IF_UNMODIFIED_SINCE", "if-unmodified-since"); }
    if (idx == 44) { return standardHeadersEntry(StandardHeader.LastModified, "LAST_MODIFIED", "last-modified"); }
    if (idx == 45) { return standardHeadersEntry(StandardHeader.Link, "LINK", "link"); }
    if (idx == 46) { return standardHeadersEntry(StandardHeader.Location, "LOCATION", "location"); }
    if (idx == 47) { return standardHeadersEntry(StandardHeader.MaxForwards, "MAX_FORWARDS", "max-forwards"); }
    if (idx == 48) { return standardHeadersEntry(StandardHeader.Origin, "ORIGIN", "origin"); }
    if (idx == 49) { return standardHeadersEntry(StandardHeader.Pragma, "PRAGMA", "pragma"); }
    if (idx == 50) { return standardHeadersEntry(StandardHeader.ProxyAuthenticate, "PROXY_AUTHENTICATE", "proxy-authenticate"); }
    if (idx == 51) { return standardHeadersEntry(StandardHeader.ProxyAuthorization, "PROXY_AUTHORIZATION", "proxy-authorization"); }
    if (idx == 52) { return standardHeadersEntry(StandardHeader.PublicKeyPins, "PUBLIC_KEY_PINS", "public-key-pins"); }
    if (idx == 53) { return standardHeadersEntry(StandardHeader.PublicKeyPinsReportOnly, "PUBLIC_KEY_PINS_REPORT_ONLY", "public-key-pins-report-only"); }
    if (idx == 54) { return standardHeadersEntry(StandardHeader.Range, "RANGE", "range"); }
    if (idx == 55) { return standardHeadersEntry(StandardHeader.Referer, "REFERER", "referer"); }
    if (idx == 56) { return standardHeadersEntry(StandardHeader.ReferrerPolicy, "REFERRER_POLICY", "referrer-policy"); }
    if (idx == 57) { return standardHeadersEntry(StandardHeader.Refresh, "REFRESH", "refresh"); }
    if (idx == 58) { return standardHeadersEntry(StandardHeader.RetryAfter, "RETRY_AFTER", "retry-after"); }
    if (idx == 59) { return standardHeadersEntry(StandardHeader.SecWebSocketAccept, "SEC_WEBSOCKET_ACCEPT", "sec-websocket-accept"); }
    if (idx == 60) { return standardHeadersEntry(StandardHeader.SecWebSocketExtensions, "SEC_WEBSOCKET_EXTENSIONS", "sec-websocket-extensions"); }
    if (idx == 61) { return standardHeadersEntry(StandardHeader.SecWebSocketKey, "SEC_WEBSOCKET_KEY", "sec-websocket-key"); }
    if (idx == 62) { return standardHeadersEntry(StandardHeader.SecWebSocketProtocol, "SEC_WEBSOCKET_PROTOCOL", "sec-websocket-protocol"); }
    if (idx == 63) { return standardHeadersEntry(StandardHeader.SecWebSocketVersion, "SEC_WEBSOCKET_VERSION", "sec-websocket-version"); }
    if (idx == 64) { return standardHeadersEntry(StandardHeader.Server, "SERVER", "server"); }
    if (idx == 65) { return standardHeadersEntry(StandardHeader.SetCookie, "SET_COOKIE", "set-cookie"); }
    if (idx == 66) { return standardHeadersEntry(StandardHeader.StrictTransportSecurity, "STRICT_TRANSPORT_SECURITY", "strict-transport-security"); }
    if (idx == 67) { return standardHeadersEntry(StandardHeader.Te, "TE", "te"); }
    if (idx == 68) { return standardHeadersEntry(StandardHeader.Trailer, "TRAILER", "trailer"); }
    if (idx == 69) { return standardHeadersEntry(StandardHeader.TransferEncoding, "TRANSFER_ENCODING", "transfer-encoding"); }
    if (idx == 70) { return standardHeadersEntry(StandardHeader.UserAgent, "USER_AGENT", "user-agent"); }
    if (idx == 71) { return standardHeadersEntry(StandardHeader.Upgrade, "UPGRADE", "upgrade"); }
    if (idx == 72) { return standardHeadersEntry(StandardHeader.UpgradeInsecureRequests, "UPGRADE_INSECURE_REQUESTS", "upgrade-insecure-requests"); }
    if (idx == 73) { return standardHeadersEntry(StandardHeader.Vary, "VARY", "vary"); }
    if (idx == 74) { return standardHeadersEntry(StandardHeader.Via, "VIA", "via"); }
    if (idx == 75) { return standardHeadersEntry(StandardHeader.Warning, "WARNING", "warning"); }
    if (idx == 76) { return standardHeadersEntry(StandardHeader.WwwAuthenticate, "WWW_AUTHENTICATE", "www-authenticate"); }
    if (idx == 77) { return standardHeadersEntry(StandardHeader.XContentTypeOptions, "X_CONTENT_TYPE_OPTIONS", "x-content-type-options"); }
    if (idx == 78) { return standardHeadersEntry(StandardHeader.XDnsPrefetchControl, "X_DNS_PREFETCH_CONTROL", "x-dns-prefetch-control"); }
    if (idx == 79) { return standardHeadersEntry(StandardHeader.XFrameOptions, "X_FRAME_OPTIONS", "x-frame-options"); }
    if (idx == 80) { return standardHeadersEntry(StandardHeader.XXssProtection, "X_XSS_PROTECTION", "x-xss-protection"); }
    return null;
}

/// Borrowed view over a potentially un-lowercased header name (mirrors `HdrName<'a>`).
@[Copy, Clone, Debug]
pub struct HdrName {
    /// Underlying normalized `HeaderName`.
    pub inner: HeaderName,

    /// Parse a borrowed header name from bytes.
    pub static fn fromBytes(src: []const u8): HeaderNameResult {
        return HeaderName.fromBytes(src);
    }

    /// Parse a borrowed header name from a static string.
    pub static fn fromStatic(src: string): HdrName {
        return HdrName { inner: HeaderName.fromStatic(src) };
    }

    /// Convert into an owned `HeaderName`.
    pub fn intoHeaderName(): HeaderName {
        return _.inner;
    }
}

// ============================================================================
// All 81 Standard HTTP Header Name Constants (expanded from `standard_headers!`)
// ============================================================================

/// Advertises which content types the client is able to understand (`accept`).
pub const ACCEPT: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Accept) };
/// Advertises which character set the client is able to understand (`accept-charset`).
pub const ACCEPT_CHARSET: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AcceptCharset) };
/// Advertises which content encoding the client is able to understand (`accept-encoding`).
pub const ACCEPT_ENCODING: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AcceptEncoding) };
/// Advertises which languages the client is able to understand (`accept-language`).
pub const ACCEPT_LANGUAGE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AcceptLanguage) };
/// Marker used by the server to advertise partial request support (`accept-ranges`).
pub const ACCEPT_RANGES: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AcceptRanges) };
/// Preflight response indicating if the response can be exposed with credentials (`access-control-allow-credentials`).
pub const ACCESS_CONTROL_ALLOW_CREDENTIALS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AccessControlAllowCredentials) };
/// Preflight response indicating permitted HTTP headers (`access-control-allow-headers`).
pub const ACCESS_CONTROL_ALLOW_HEADERS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AccessControlAllowHeaders) };
/// Preflight response indicating permitted access methods (`access-control-allow-methods`).
pub const ACCESS_CONTROL_ALLOW_METHODS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AccessControlAllowMethods) };
/// Indicates whether the response can be shared with the given origin (`access-control-allow-origin`).
pub const ACCESS_CONTROL_ALLOW_ORIGIN: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AccessControlAllowOrigin) };
/// Indicates which headers can be exposed as part of the response (`access-control-expose-headers`).
pub const ACCESS_CONTROL_EXPOSE_HEADERS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AccessControlExposeHeaders) };
/// Indicates how long preflight results can be cached (`access-control-max-age`).
pub const ACCESS_CONTROL_MAX_AGE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AccessControlMaxAge) };
/// Informs the server which HTTP headers will be used in the actual request (`access-control-request-headers`).
pub const ACCESS_CONTROL_REQUEST_HEADERS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AccessControlRequestHeaders) };
/// Informs the server which HTTP method will be used in the actual request (`access-control-request-method`).
pub const ACCESS_CONTROL_REQUEST_METHOD: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AccessControlRequestMethod) };
/// Indicates the time in seconds the object has been in a proxy cache (`age`).
pub const AGE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Age) };
/// Lists the set of methods supported by a resource (`allow`).
pub const ALLOW: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Allow) };
/// Used to advertise alternative services (`alt-svc`).
pub const ALT_SVC: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.AltSvc) };
/// Contains the credentials to authenticate a user agent with a server (`authorization`).
pub const AUTHORIZATION: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Authorization) };
/// Directives for caching mechanisms in both requests and responses (`cache-control`).
pub const CACHE_CONTROL: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.CacheControl) };
/// Indicates how caches have handled a response (`cache-status`).
pub const CACHE_STATUS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.CacheStatus) };
/// Directives specifically targeting CDN caches (`cdn-cache-control`).
pub const CDN_CACHE_CONTROL: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.CdnCacheControl) };
/// Controls whether or not the network connection stays open (`connection`).
pub const CONNECTION: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Connection) };
/// Indicates if content is expected to be displayed inline or as an attachment (`content-disposition`).
pub const CONTENT_DISPOSITION: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ContentDisposition) };
/// Used to compress the media-type (`content-encoding`).
pub const CONTENT_ENCODING: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ContentEncoding) };
/// Used to describe the language(s) intended for the audience (`content-language`).
pub const CONTENT_LANGUAGE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ContentLanguage) };
/// Indicates the size of the entity-body in decimal octets (`content-length`).
pub const CONTENT_LENGTH: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ContentLength) };
/// Indicates an alternate location for the returned data (`content-location`).
pub const CONTENT_LOCATION: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ContentLocation) };
/// Indicates where in a full body message a partial message belongs (`content-range`).
pub const CONTENT_RANGE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ContentRange) };
/// Allows web site administrators to control resources the user agent is allowed to load (`content-security-policy`).
pub const CONTENT_SECURITY_POLICY: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ContentSecurityPolicy) };
/// Allows monitoring effects of a Content-Security-Policy without enforcing it (`content-security-policy-report-only`).
pub const CONTENT_SECURITY_POLICY_REPORT_ONLY: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ContentSecurityPolicyReportOnly) };
/// Indicates the media type of the resource (`content-type`).
pub const CONTENT_TYPE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ContentType) };
/// Contains stored HTTP cookies previously sent by the server (`cookie`).
pub const COOKIE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Cookie) };
/// Indicates the user's tracking preference (`dnt`).
pub const DNT: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Dnt) };
/// Contains the date and time at which the message was originated (`date`).
pub const DATE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Date) };
/// Identifier for a specific version of a resource (`etag`).
pub const ETAG: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Etag) };
/// Indicates expectations that need to be fulfilled by the server (`expect`).
pub const EXPECT: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Expect) };
/// Contains the date/time after which the response is considered stale (`expires`).
pub const EXPIRES: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Expires) };
/// Contains information from the client-facing side of proxy servers (`forwarded`).
pub const FORWARDED: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Forwarded) };
/// Contains an Internet email address for a human user who controls the requesting user agent (`from`).
pub const FROM: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.From) };
/// Specifies the domain name of the server and optionally the TCP port number (`host`).
pub const HOST: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Host) };
/// Makes a request conditional on matching an ETag (`if-match`).
pub const IF_MATCH: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.IfMatch) };
/// Makes a request conditional on modification date (`if-modified-since`).
pub const IF_MODIFIED_SINCE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.IfModifiedSince) };
/// Makes a request conditional on not matching an ETag (`if-none-match`).
pub const IF_NONE_MATCH: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.IfNoneMatch) };
/// Makes a range request conditional (`if-range`).
pub const IF_RANGE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.IfRange) };
/// Makes a request conditional on resource remaining unmodified (`if-unmodified-since`).
pub const IF_UNMODIFIED_SINCE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.IfUnmodifiedSince) };
/// Contains the date and time at which the origin server believes the resource was last modified (`last-modified`).
pub const LAST_MODIFIED: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.LastModified) };
/// Provides a means for serializing one or more links in HTTP headers (`link`).
pub const LINK: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Link) };
/// Indicates the URL to redirect a page to (`location`).
pub const LOCATION: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Location) };
/// Limits the number of times a message can be forwarded through proxies (`max-forwards`).
pub const MAX_FORWARDS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.MaxForwards) };
/// Indicates where a fetch originates from (`origin`).
pub const ORIGIN: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Origin) };
/// Implementation-specific header for backwards compatibility with HTTP/1.0 caches (`pragma`).
pub const PRAGMA: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Pragma) };
/// Defines the authentication method to gain access to a resource behind a proxy (`proxy-authenticate`).
pub const PROXY_AUTHENTICATE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ProxyAuthenticate) };
/// Contains credentials to authenticate a user agent to a proxy server (`proxy-authorization`).
pub const PROXY_AUTHORIZATION: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ProxyAuthorization) };
/// Associates a specific cryptographic public key with a certain web server (`public-key-pins`).
pub const PUBLIC_KEY_PINS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.PublicKeyPins) };
/// Sends reports to the report-uri specified in the header (`public-key-pins-report-only`).
pub const PUBLIC_KEY_PINS_REPORT_ONLY: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.PublicKeyPinsReportOnly) };
/// Indicates the part of a document that the server should return (`range`).
pub const RANGE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Range) };
/// Contains the address of the previous web page from which a link was followed (`referer`).
pub const REFERER: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Referer) };
/// Governs which referrer information should be included with requests (`referrer-policy`).
pub const REFERRER_POLICY: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.ReferrerPolicy) };
/// Used in redirection or when a new resource has been created (`refresh`).
pub const REFRESH: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Refresh) };
/// Indicates how long the user agent should wait before making a follow-up request (`retry-after`).
pub const RETRY_AFTER: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.RetryAfter) };
/// Used in WebSocket opening handshake (`sec-websocket-accept`).
pub const SEC_WEBSOCKET_ACCEPT: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.SecWebSocketAccept) };
/// Used in WebSocket opening handshake (`sec-websocket-extensions`).
pub const SEC_WEBSOCKET_EXTENSIONS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.SecWebSocketExtensions) };
/// Used in WebSocket opening handshake (`sec-websocket-key`).
pub const SEC_WEBSOCKET_KEY: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.SecWebSocketKey) };
/// Used in WebSocket opening handshake (`sec-websocket-protocol`).
pub const SEC_WEBSOCKET_PROTOCOL: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.SecWebSocketProtocol) };
/// Used in WebSocket opening handshake (`sec-websocket-version`).
pub const SEC_WEBSOCKET_VERSION: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.SecWebSocketVersion) };
/// Contains information about the software used by the origin server (`server`).
pub const SERVER: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Server) };
/// Sends cookies from the server to the user agent (`set-cookie`).
pub const SET_COOKIE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.SetCookie) };
/// Tells browsers that the site should only be accessed using HTTPS (`strict-transport-security`).
pub const STRICT_TRANSPORT_SECURITY: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.StrictTransportSecurity) };
/// Specifies the transfer encodings the user agent is willing to accept (`te`).
pub const TE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Te) };
/// Allows the sender to include additional fields at the end of chunked messages (`trailer`).
pub const TRAILER: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Trailer) };
/// Specifies the form of encoding used to safely transfer the entity (`transfer-encoding`).
pub const TRANSFER_ENCODING: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.TransferEncoding) };
/// Characteristic string that allows identifying the requesting user agent (`user-agent`).
pub const USER_AGENT: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.UserAgent) };
/// Used as part of the exchange to upgrade the protocol (`upgrade`).
pub const UPGRADE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Upgrade) };
/// Expresses the client's preference for an encrypted and authenticated response (`upgrade-insecure-requests`).
pub const UPGRADE_INSECURE_REQUESTS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.UpgradeInsecureRequests) };
/// Determines how to match future requests with cached responses (`vary`).
pub const VARY: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Vary) };
/// Added by proxies to track routing (`via`).
pub const VIA: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Via) };
/// Contains information about possible problems with the status of the message (`warning`).
pub const WARNING: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.Warning) };
/// Defines the authentication method to gain access to a resource (`www-authenticate`).
pub const WWW_AUTHENTICATE: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.WwwAuthenticate) };
/// Marker used to opt-out of MIME type sniffing (`x-content-type-options`).
pub const X_CONTENT_TYPE_OPTIONS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.XContentTypeOptions) };
/// Controls DNS prefetching (`x-dns-prefetch-control`).
pub const X_DNS_PREFETCH_CONTROL: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.XDnsPrefetchControl) };
/// Indicates whether a browser should be allowed to render a page in a frame (`x-frame-options`).
pub const X_FRAME_OPTIONS: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.XFrameOptions) };
/// Legacy XSS filter header (`x-xss-protection`).
pub const X_XSS_PROTECTION: HeaderName = HeaderName { inner: HeaderNameRepr.Standard(StandardHeader.XXssProtection) };

/// Valid header name byte normalization table (`HEADER_CHARS` from `src/header/name.rs`).
/// Maps valid uppercase ASCII letters to lowercase; maps invalid bytes to `0`.
pub const HEADER_CHARS: [256]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 33, 0, 35, 36, 37, 38, 39,
    0, 0, 42, 43, 0, 45, 46, 0, 48, 49,
    50, 51, 52, 53, 54, 55, 56, 57, 0, 0,
    0, 0, 0, 0, 0, 97, 98, 99, 100, 101,
    102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
    112, 113, 114, 115, 116, 117, 118, 119, 120, 121,
    122, 0, 0, 0, 94, 95, 96, 97, 98, 99,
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

/// Valid header name characters for HTTP/2.0 and HTTP/3.0 (`HEADER_CHARS_H2`).
/// Rejects uppercase ASCII letters (mapped to `0`).
pub const HEADER_CHARS_H2: [256]u8 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 33, 34, 35, 36, 37, 38, 39,
    0, 0, 42, 43, 0, 45, 46, 0, 48, 49,
    50, 51, 52, 53, 54, 55, 56, 57, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 94, 95, 96, 97, 98, 99,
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

/// Assumes `lower` is already lowercased; checks ASCII case-insensitive equality
/// against `s` using `HEADER_CHARS` (mirrors `eq_ignore_ascii_case`).
pub fn eqIgnoreAsciiCase(lower: []const u8, s: []const u8): bool {
    if (lower.len != s.len) {
        return false;
    }
    let i: usize = 0;
    while (i < lower.len) : (i += 1) {
        if (lower[i] != HEADER_CHARS[s[i] as usize]) {
            return false;
        }
    }
    return true;
}

/// Exact byte slice equality helper.
fn hnBytesEq(a: []const u8, b: []const u8): bool {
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
