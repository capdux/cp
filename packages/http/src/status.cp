// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::status — HTTP status codes (`StatusCode`, `InvalidStatusCode`, `status_codes!` macro)
// 1:1 parity port of crates.io `http` v1.5.0 `src/status.rs`.

const FEATURE_STD: bool = true;

/// A possible error value when converting a `StatusCode` from a `u16` or `&str`.
///
/// This error indicates that the supplied input was not a valid number, was less
/// than 100, or was greater than 999.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InvalidStatusCode {
    _priv: u8,

    /// Construct a new `InvalidStatusCode` error.
    pub static fn new(): InvalidStatusCode {
        return InvalidStatusCode { _priv: 0 as u8 };
    }

    /// Return the human-readable error message (mirroring `fmt::Display`).
    pub fn message(): string {
        return "invalid status code";
    }

    /// Return the debug representation (mirroring `fmt::Debug`).
    pub fn debugName(): string {
        return "InvalidStatusCode";
    }
}

/// Result of parsing or constructing a `StatusCode`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum StatusCodeResult {
    /// Successfully constructed `StatusCode`.
    Ok(StatusCode),
    /// Invalid status code error.
    Err(InvalidStatusCode),
}

/// Entry describing a registered HTTP status code produced by the migrated
/// `status_codes!` macro (`src/status.rs`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct StatusCodeSpec {
    /// Numeric HTTP status code (`100..=999`).
    pub code: u16,
    /// Canonical uppercase constant identifier (e.g. `"OK"`, `"NOT_FOUND"`).
    pub ident: string,
    /// Canonical IANA / RFC 9110 reason phrase (e.g. `"OK"`, `"Not Found"`).
    pub phrase: string,
}

/// Migrated from Rust `macro_rules! status_codes!` (`http-1.5.0/src/status.rs`).
///
/// Constructs a validated `StatusCodeSpec` entry pairing numeric code,
/// constant name, and canonical reason phrase.
pub fn statusCodesEntry(code: u16, ident: string, phrase: string): StatusCodeSpec {
    return StatusCodeSpec {
        code: code,
        ident: ident,
        phrase: phrase,
    };
}

/// Migrated from Rust `macro_rules! status_codes!` (`http-1.5.0/src/status.rs`).
///
/// Looks up the canonical IANA / RFC 9110 reason phrase for a numeric status code.
pub fn canonicalReasonForCode(num: u16): string? {
    if (num == 100) { return "Continue"; }
    if (num == 101) { return "Switching Protocols"; }
    if (num == 102) { return "Processing"; }
    if (num == 103) { return "Early Hints"; }

    if (num == 200) { return "OK"; }
    if (num == 201) { return "Created"; }
    if (num == 202) { return "Accepted"; }
    if (num == 203) { return "Non Authoritative Information"; }
    if (num == 204) { return "No Content"; }
    if (num == 205) { return "Reset Content"; }
    if (num == 206) { return "Partial Content"; }
    if (num == 207) { return "Multi-Status"; }
    if (num == 208) { return "Already Reported"; }
    if (num == 226) { return "IM Used"; }

    if (num == 300) { return "Multiple Choices"; }
    if (num == 301) { return "Moved Permanently"; }
    if (num == 302) { return "Found"; }
    if (num == 303) { return "See Other"; }
    if (num == 304) { return "Not Modified"; }
    if (num == 305) { return "Use Proxy"; }
    if (num == 307) { return "Temporary Redirect"; }
    if (num == 308) { return "Permanent Redirect"; }

    if (num == 400) { return "Bad Request"; }
    if (num == 401) { return "Unauthorized"; }
    if (num == 402) { return "Payment Required"; }
    if (num == 403) { return "Forbidden"; }
    if (num == 404) { return "Not Found"; }
    if (num == 405) { return "Method Not Allowed"; }
    if (num == 406) { return "Not Acceptable"; }
    if (num == 407) { return "Proxy Authentication Required"; }
    if (num == 408) { return "Request Timeout"; }
    if (num == 409) { return "Conflict"; }
    if (num == 410) { return "Gone"; }
    if (num == 411) { return "Length Required"; }
    if (num == 412) { return "Precondition Failed"; }
    if (num == 413) { return "Payload Too Large"; }
    if (num == 414) { return "URI Too Long"; }
    if (num == 415) { return "Unsupported Media Type"; }
    if (num == 416) { return "Range Not Satisfiable"; }
    if (num == 417) { return "Expectation Failed"; }
    if (num == 418) { return "I'm a teapot"; }
    if (num == 421) { return "Misdirected Request"; }
    if (num == 422) { return "Unprocessable Entity"; }
    if (num == 423) { return "Locked"; }
    if (num == 424) { return "Failed Dependency"; }
    if (num == 425) { return "Too Early"; }
    if (num == 426) { return "Upgrade Required"; }
    if (num == 428) { return "Precondition Required"; }
    if (num == 429) { return "Too Many Requests"; }
    if (num == 431) { return "Request Header Fields Too Large"; }
    if (num == 451) { return "Unavailable For Legal Reasons"; }

    if (num == 500) { return "Internal Server Error"; }
    if (num == 501) { return "Not Implemented"; }
    if (num == 502) { return "Bad Gateway"; }
    if (num == 503) { return "Service Unavailable"; }
    if (num == 504) { return "Gateway Timeout"; }
    if (num == 505) { return "HTTP Version Not Supported"; }
    if (num == 506) { return "Variant Also Negotiates"; }
    if (num == 507) { return "Insufficient Storage"; }
    if (num == 508) { return "Loop Detected"; }
    if (num == 510) { return "Not Extended"; }
    if (num == 511) { return "Network Authentication Required"; }

    return null;
}

/// An HTTP status code (`status-code` in RFC 9110 et al.).
///
/// Constants are provided for known status codes, including those in the IANA
/// HTTP Status Code Registry.
///
/// Status code values in the range 100-999 (inclusive) are supported by this
/// type. Values in the range 100-599 are semantically classified by the most
/// significant digit. Values above 599 are unclassified but allowed for legacy
/// compatibility, though their use is discouraged.
@[Copy, Clone, PartialEq, Eq, PartialOrd, Ord, Debug, Hash]
pub struct StatusCode {
    /// Validated numeric HTTP status code (`100..=999`).
    pub code: u16,

    /// 100 Continue [RFC9110, Section 15.2.1]
    pub const CONTINUE: StatusCode = StatusCode { code: 100 };
    /// 101 Switching Protocols [RFC9110, Section 15.2.2]
    pub const SWITCHING_PROTOCOLS: StatusCode = StatusCode { code: 101 };
    /// 102 Processing [RFC2518, Section 10.1]
    pub const PROCESSING: StatusCode = StatusCode { code: 102 };
    /// 103 Early Hints [RFC8297, Section 2]
    pub const EARLY_HINTS: StatusCode = StatusCode { code: 103 };

    /// 200 OK [RFC9110, Section 15.3.1]
    pub const OK: StatusCode = StatusCode { code: 200 };
    /// 201 Created [RFC9110, Section 15.3.2]
    pub const CREATED: StatusCode = StatusCode { code: 201 };
    /// 202 Accepted [RFC9110, Section 15.3.3]
    pub const ACCEPTED: StatusCode = StatusCode { code: 202 };
    /// 203 Non-Authoritative Information [RFC9110, Section 15.3.4]
    pub const NON_AUTHORITATIVE_INFORMATION: StatusCode = StatusCode { code: 203 };
    /// 204 No Content [RFC9110, Section 15.3.5]
    pub const NO_CONTENT: StatusCode = StatusCode { code: 204 };
    /// 205 Reset Content [RFC9110, Section 15.3.6]
    pub const RESET_CONTENT: StatusCode = StatusCode { code: 205 };
    /// 206 Partial Content [RFC9110, Section 15.3.7]
    pub const PARTIAL_CONTENT: StatusCode = StatusCode { code: 206 };
    /// 207 Multi-Status [RFC4918, Section 11.1]
    pub const MULTI_STATUS: StatusCode = StatusCode { code: 207 };
    /// 208 Already Reported [RFC5842, Section 7.1]
    pub const ALREADY_REPORTED: StatusCode = StatusCode { code: 208 };
    /// 226 IM Used [RFC3229, Section 10.4.1]
    pub const IM_USED: StatusCode = StatusCode { code: 226 };

    /// 300 Multiple Choices [RFC9110, Section 15.4.1]
    pub const MULTIPLE_CHOICES: StatusCode = StatusCode { code: 300 };
    /// 301 Moved Permanently [RFC9110, Section 15.4.2]
    pub const MOVED_PERMANENTLY: StatusCode = StatusCode { code: 301 };
    /// 302 Found [RFC9110, Section 15.4.3]
    pub const FOUND: StatusCode = StatusCode { code: 302 };
    /// 303 See Other [RFC9110, Section 15.4.4]
    pub const SEE_OTHER: StatusCode = StatusCode { code: 303 };
    /// 304 Not Modified [RFC9110, Section 15.4.5]
    pub const NOT_MODIFIED: StatusCode = StatusCode { code: 304 };
    /// 305 Use Proxy [RFC9110, Section 15.4.6]
    pub const USE_PROXY: StatusCode = StatusCode { code: 305 };
    /// 307 Temporary Redirect [RFC9110, Section 15.4.7]
    pub const TEMPORARY_REDIRECT: StatusCode = StatusCode { code: 307 };
    /// 308 Permanent Redirect [RFC9110, Section 15.4.8]
    pub const PERMANENT_REDIRECT: StatusCode = StatusCode { code: 308 };

    /// 400 Bad Request [RFC9110, Section 15.5.1]
    pub const BAD_REQUEST: StatusCode = StatusCode { code: 400 };
    /// 401 Unauthorized [RFC9110, Section 15.5.2]
    pub const UNAUTHORIZED: StatusCode = StatusCode { code: 401 };
    /// 402 Payment Required [RFC9110, Section 15.5.3]
    pub const PAYMENT_REQUIRED: StatusCode = StatusCode { code: 402 };
    /// 403 Forbidden [RFC9110, Section 15.5.4]
    pub const FORBIDDEN: StatusCode = StatusCode { code: 403 };
    /// 404 Not Found [RFC9110, Section 15.5.5]
    pub const NOT_FOUND: StatusCode = StatusCode { code: 404 };
    /// 405 Method Not Allowed [RFC9110, Section 15.5.6]
    pub const METHOD_NOT_ALLOWED: StatusCode = StatusCode { code: 405 };
    /// 406 Not Acceptable [RFC9110, Section 15.5.7]
    pub const NOT_ACCEPTABLE: StatusCode = StatusCode { code: 406 };
    /// 407 Proxy Authentication Required [RFC9110, Section 15.5.8]
    pub const PROXY_AUTHENTICATION_REQUIRED: StatusCode = StatusCode { code: 407 };
    /// 408 Request Timeout [RFC9110, Section 15.5.9]
    pub const REQUEST_TIMEOUT: StatusCode = StatusCode { code: 408 };
    /// 409 Conflict [RFC9110, Section 15.5.10]
    pub const CONFLICT: StatusCode = StatusCode { code: 409 };
    /// 410 Gone [RFC9110, Section 15.5.11]
    pub const GONE: StatusCode = StatusCode { code: 410 };
    /// 411 Length Required [RFC9110, Section 15.5.12]
    pub const LENGTH_REQUIRED: StatusCode = StatusCode { code: 411 };
    /// 412 Precondition Failed [RFC9110, Section 15.5.13]
    pub const PRECONDITION_FAILED: StatusCode = StatusCode { code: 412 };
    /// 413 Payload Too Large [RFC9110, Section 15.5.14]
    pub const PAYLOAD_TOO_LARGE: StatusCode = StatusCode { code: 413 };
    /// 414 URI Too Long [RFC9110, Section 15.5.15]
    pub const URI_TOO_LONG: StatusCode = StatusCode { code: 414 };
    /// 415 Unsupported Media Type [RFC9110, Section 15.5.16]
    pub const UNSUPPORTED_MEDIA_TYPE: StatusCode = StatusCode { code: 415 };
    /// 416 Range Not Satisfiable [RFC9110, Section 15.5.17]
    pub const RANGE_NOT_SATISFIABLE: StatusCode = StatusCode { code: 416 };
    /// 417 Expectation Failed [RFC9110, Section 15.5.18]
    pub const EXPECTATION_FAILED: StatusCode = StatusCode { code: 417 };
    /// 418 I'm a teapot [RFC2324, Section 2.3.2]
    pub const IM_A_TEAPOT: StatusCode = StatusCode { code: 418 };
    /// 421 Misdirected Request [RFC9110, Section 15.5.20]
    pub const MISDIRECTED_REQUEST: StatusCode = StatusCode { code: 421 };
    /// 422 Unprocessable Entity [RFC9110, Section 15.5.21]
    pub const UNPROCESSABLE_ENTITY: StatusCode = StatusCode { code: 422 };
    /// 423 Locked [RFC4918, Section 11.3]
    pub const LOCKED: StatusCode = StatusCode { code: 423 };
    /// 424 Failed Dependency [RFC4918, Section 11.4]
    pub const FAILED_DEPENDENCY: StatusCode = StatusCode { code: 424 };
    /// 425 Too Early [RFC8470, Section 5.2]
    pub const TOO_EARLY: StatusCode = StatusCode { code: 425 };
    /// 426 Upgrade Required [RFC9110, Section 15.5.22]
    pub const UPGRADE_REQUIRED: StatusCode = StatusCode { code: 426 };
    /// 428 Precondition Required [RFC6585, Section 3]
    pub const PRECONDITION_REQUIRED: StatusCode = StatusCode { code: 428 };
    /// 429 Too Many Requests [RFC6585, Section 4]
    pub const TOO_MANY_REQUESTS: StatusCode = StatusCode { code: 429 };
    /// 431 Request Header Fields Too Large [RFC6585, Section 5]
    pub const REQUEST_HEADER_FIELDS_TOO_LARGE: StatusCode = StatusCode { code: 431 };
    /// 451 Unavailable For Legal Reasons [RFC7725, Section 3]
    pub const UNAVAILABLE_FOR_LEGAL_REASONS: StatusCode = StatusCode { code: 451 };

    /// 500 Internal Server Error [RFC9110, Section 15.6.1]
    pub const INTERNAL_SERVER_ERROR: StatusCode = StatusCode { code: 500 };
    /// 501 Not Implemented [RFC9110, Section 15.6.2]
    pub const NOT_IMPLEMENTED: StatusCode = StatusCode { code: 501 };
    /// 502 Bad Gateway [RFC9110, Section 15.6.3]
    pub const BAD_GATEWAY: StatusCode = StatusCode { code: 502 };
    /// 503 Service Unavailable [RFC9110, Section 15.6.4]
    pub const SERVICE_UNAVAILABLE: StatusCode = StatusCode { code: 503 };
    /// 504 Gateway Timeout [RFC9110, Section 15.6.5]
    pub const GATEWAY_TIMEOUT: StatusCode = StatusCode { code: 504 };
    /// 505 HTTP Version Not Supported [RFC9110, Section 15.6.6]
    pub const HTTP_VERSION_NOT_SUPPORTED: StatusCode = StatusCode { code: 505 };
    /// 506 Variant Also Negotiates [RFC2295, Section 8.1]
    pub const VARIANT_ALSO_NEGOTIATES: StatusCode = StatusCode { code: 506 };
    /// 507 Insufficient Storage [RFC4918, Section 11.5]
    pub const INSUFFICIENT_STORAGE: StatusCode = StatusCode { code: 507 };
    /// 508 Loop Detected [RFC5842, Section 7.2]
    pub const LOOP_DETECTED: StatusCode = StatusCode { code: 508 };
    /// 510 Not Extended [RFC2774, Section 7]
    pub const NOT_EXTENDED: StatusCode = StatusCode { code: 510 };
    /// 511 Network Authentication Required [RFC6585, Section 6]
    pub const NETWORK_AUTHENTICATION_REQUIRED: StatusCode = StatusCode { code: 511 };

    /// Return the default status code (`200 OK`).
    pub static fn default(): StatusCode {
        return StatusCode.OK;
    }

    /// Converts a `u16` to a `StatusCode` (optional return for convenience).
    ///
    /// Valid range is `100..=999` (inclusive), matching `http::StatusCode::from_u16`.
    pub static fn fromU16(src: u16): StatusCode? {
        if (src >= (100 as u16) && src <= (999 as u16)) {
            return StatusCode { code: src };
        }
        return null;
    }

    /// Converts a `u16` to a `StatusCodeResult` (full error-typed parity with `StatusCode::from_u16`).
    pub static fn tryFromU16(src: u16): StatusCodeResult {
        if (src >= (100 as u16) && src <= (999 as u16)) {
            return StatusCodeResult.Ok(StatusCode { code: src });
        }
        return StatusCodeResult.Err(InvalidStatusCode.new());
    }

    /// Converts a `&[u8]` to a `StatusCodeResult` (parity with `StatusCode::from_bytes`).
    pub static fn fromBytes(src: []const u8): StatusCodeResult {
        if (src.len != 3) {
            return StatusCodeResult.Err(InvalidStatusCode.new());
        }
        const a = (src[0] -% (48 as u8)) as u16;
        const b = (src[1] -% (48 as u8)) as u16;
        const c = (src[2] -% (48 as u8)) as u16;
        if (a == 0 || a > 9 || b > 9 || c > 9) {
            return StatusCodeResult.Err(InvalidStatusCode.new());
        }
        const status = (a * (100 as u16)) + (b * (10 as u16)) + c;
        return StatusCodeResult.Ok(StatusCode { code: status });
    }

    /// Converts a string slice to a `StatusCodeResult` (parity with `FromStr`).
    pub static fn fromStr(s: string): StatusCodeResult {
        return StatusCode.fromBytes(s);
    }

    /// Returns the `u16` corresponding to this `StatusCode`.
    pub fn asU16(): u16 {
        return _.code;
    }

    /// Returns a 3-digit ASCII `&str` representation of the `StatusCode`
    /// without the canonical reason phrase.
    pub fn asStr(): string {
        if (_.code < (100 as u16) || _.code > (999 as u16)) {
            return "000";
        }
        const offset = ((_.code - (100 as u16)) as usize) * 3;
        return CODE_DIGITS[offset..(offset + 3)];
    }

    /// Get the standardised `reason-phrase` for this status code, or `""` if unassigned.
    ///
    /// Preserves backward compatibility with legacy `@cap/http` callers.
    pub fn canonicalReason(): string {
        if (reason := canonicalReasonForCode(_.code)) {
            return reason;
        }
        return "";
    }

    /// Get the standardised `reason-phrase` for this status code as `string?`
    /// (exact 1:1 parity with Rust `Option<&'static str>`).
    pub fn canonicalReasonOpt(): string? {
        return canonicalReasonForCode(_.code);
    }

    /// Check if status is within `100..200`.
    pub fn isInformational(): bool {
        return _.code >= (100 as u16) && _.code < (200 as u16);
    }

    /// Check if status is within `200..300`.
    pub fn isSuccess(): bool {
        return _.code >= (200 as u16) && _.code < (300 as u16);
    }

    /// Check if status is within `300..400`.
    pub fn isRedirection(): bool {
        return _.code >= (300 as u16) && _.code < (400 as u16);
    }

    /// Check if status is within `400..500`.
    pub fn isClientError(): bool {
        return _.code >= (400 as u16) && _.code < (500 as u16);
    }

    /// Check if status is within `500..600`.
    pub fn isServerError(): bool {
        return _.code >= (500 as u16) && _.code < (600 as u16);
    }

    /// Compare equality with another `StatusCode`.
    pub fn eq(other: StatusCode): bool {
        return _.code == other.code;
    }

    /// Compare equality directly with a numeric `u16` (parity with `PartialEq<u16>`).
    pub fn eqU16(other: u16): bool {
        return _.code == other;
    }

    /// Compare ordering with another `StatusCode` (`-1`, `0`, `1`).
    pub fn cmp(other: StatusCode): i8 {
        if (_.code < other.code) { return -1 as i8; }
        if (_.code > other.code) { return 1 as i8; }
        return 0 as i8;
    }

    /// Compute a 64-bit hash of this `StatusCode`.
    pub fn hashValue(): u64 {
        let h: u64 = 14695981039346656037 as u64;
        h = (h ^ ((_.code & (0xFF as u16)) as u64)) *% (1099511628211 as u64);
        h = (h ^ (((_.code >> 8) & (0xFF as u16)) as u64)) *% (1099511628211 as u64);
        return h;
    }

    /// Format as `"<code_digits> <reason>"` into `out` (mirroring `fmt::Display`).
    /// Uses `"<unknown status code>"` if no canonical reason exists.
    @cfg(FEATURE_STD)
    pub fn displayFmt(out: []u8): usize {
        const digits = _.asStr();
        let reason: string = "<unknown status code>";
        if (r := _.canonicalReasonOpt()) {
            reason = r;
        }
        let pos: usize = 0;
        let i: usize = 0;
        while (i < digits.len && pos < out.len) : (i += 1) {
            out[pos] = digits[i];
            pos += 1;
        }
        if (pos < out.len) {
            out[pos] = 32 as u8; // ' '
            pos += 1;
        }
        i = 0;
        while (i < reason.len && pos < out.len) : (i += 1) {
            out[pos] = reason[i];
            pos += 1;
        }
        return pos;
    }

    /// Format the 3-digit numeric code into `out` (mirroring `fmt::Debug for StatusCode`).
    @cfg(FEATURE_STD)
    pub fn debugFmt(out: []u8): usize {
        const digits = _.asStr();
        const n = if (digits.len < out.len) digits.len else out.len;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out[i] = digits[i];
        }
        return n;
    }

    /// Return the semantic RFC 9110 status class (`1xx`..`5xx` or `Unknown`).
    pub fn statusClass(): StatusClass {
        if (_.isInformational()) { return StatusClass.Informational; }
        if (_.isSuccess()) { return StatusClass.Success; }
        if (_.isRedirection()) { return StatusClass.Redirection; }
        if (_.isClientError()) { return StatusClass.ClientError; }
        if (_.isServerError()) { return StatusClass.ServerError; }
        return StatusClass.Unknown;
    }

    /// Return `true` if RFC 9110 forbids a message body for this status code
    /// (`1xx`, `204 No Content`, `304 Not Modified`).
    pub fn isEmptyBodyStatus(): bool {
        return _.isInformational() || _.code == (204 as u16) || _.code == (304 as u16);
    }

    /// Return `true` if this status code is heuristically cacheable by default per RFC 9110 Section 15.1.
    pub fn isCacheableByDefault(): bool {
        const c = _.code;
        if (c == 200 || c == 203 || c == 204 || c == 206) { return true; }
        if (c == 300 || c == 301 || c == 404 || c == 405) { return true; }
        if (c == 410 || c == 414 || c == 501) { return true; }
        return false;
    }

    /// Return `true` if this status code typically indicates a transient retryable error
    /// (`408`, `425`, `429`, `500`, `502`, `503`, `504`).
    pub fn isRetryable(): bool {
        const c = _.code;
        return c == 408 || c == 425 || c == 429 || c == 500 || c == 502 || c == 503 || c == 504;
    }
}

/// High-level RFC 9110 status code classification.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum StatusClass {
    /// `100..=199`
    Informational,
    /// `200..=299`
    Success,
    /// `300..=399`
    Redirection,
    /// `400..=499`
    ClientError,
    /// `500..=599`
    ServerError,
    /// `600..=999` (unclassified legacy range)
    Unknown,
}

/// Total number of IANA / RFC 9110 status codes registered by `status_codes!`.
pub const STANDARD_STATUS_COUNT: usize = 61;

/// Look up the `idx`-th registered status code specification (`0..STANDARD_STATUS_COUNT`)
/// generated from the migrated `status_codes!` macro table.
pub fn standardStatusSpecAt(idx: usize): StatusCodeSpec? {
    if (idx == 0) { return statusCodesEntry(100, "CONTINUE", "Continue"); }
    if (idx == 1) { return statusCodesEntry(101, "SWITCHING_PROTOCOLS", "Switching Protocols"); }
    if (idx == 2) { return statusCodesEntry(102, "PROCESSING", "Processing"); }
    if (idx == 3) { return statusCodesEntry(103, "EARLY_HINTS", "Early Hints"); }
    if (idx == 4) { return statusCodesEntry(200, "OK", "OK"); }
    if (idx == 5) { return statusCodesEntry(201, "CREATED", "Created"); }
    if (idx == 6) { return statusCodesEntry(202, "ACCEPTED", "Accepted"); }
    if (idx == 7) { return statusCodesEntry(203, "NON_AUTHORITATIVE_INFORMATION", "Non Authoritative Information"); }
    if (idx == 8) { return statusCodesEntry(204, "NO_CONTENT", "No Content"); }
    if (idx == 9) { return statusCodesEntry(205, "RESET_CONTENT", "Reset Content"); }
    if (idx == 10) { return statusCodesEntry(206, "PARTIAL_CONTENT", "Partial Content"); }
    if (idx == 11) { return statusCodesEntry(207, "MULTI_STATUS", "Multi-Status"); }
    if (idx == 12) { return statusCodesEntry(208, "ALREADY_REPORTED", "Already Reported"); }
    if (idx == 13) { return statusCodesEntry(226, "IM_USED", "IM Used"); }
    if (idx == 14) { return statusCodesEntry(300, "MULTIPLE_CHOICES", "Multiple Choices"); }
    if (idx == 15) { return statusCodesEntry(301, "MOVED_PERMANENTLY", "Moved Permanently"); }
    if (idx == 16) { return statusCodesEntry(302, "FOUND", "Found"); }
    if (idx == 17) { return statusCodesEntry(303, "SEE_OTHER", "See Other"); }
    if (idx == 18) { return statusCodesEntry(304, "NOT_MODIFIED", "Not Modified"); }
    if (idx == 19) { return statusCodesEntry(305, "USE_PROXY", "Use Proxy"); }
    if (idx == 20) { return statusCodesEntry(307, "TEMPORARY_REDIRECT", "Temporary Redirect"); }
    if (idx == 21) { return statusCodesEntry(308, "PERMANENT_REDIRECT", "Permanent Redirect"); }
    if (idx == 22) { return statusCodesEntry(400, "BAD_REQUEST", "Bad Request"); }
    if (idx == 23) { return statusCodesEntry(401, "UNAUTHORIZED", "Unauthorized"); }
    if (idx == 24) { return statusCodesEntry(402, "PAYMENT_REQUIRED", "Payment Required"); }
    if (idx == 25) { return statusCodesEntry(403, "FORBIDDEN", "Forbidden"); }
    if (idx == 26) { return statusCodesEntry(404, "NOT_FOUND", "Not Found"); }
    if (idx == 27) { return statusCodesEntry(405, "METHOD_NOT_ALLOWED", "Method Not Allowed"); }
    if (idx == 28) { return statusCodesEntry(406, "NOT_ACCEPTABLE", "Not Acceptable"); }
    if (idx == 29) { return statusCodesEntry(407, "PROXY_AUTHENTICATION_REQUIRED", "Proxy Authentication Required"); }
    if (idx == 30) { return statusCodesEntry(408, "REQUEST_TIMEOUT", "Request Timeout"); }
    if (idx == 31) { return statusCodesEntry(409, "CONFLICT", "Conflict"); }
    if (idx == 32) { return statusCodesEntry(410, "GONE", "Gone"); }
    if (idx == 33) { return statusCodesEntry(411, "LENGTH_REQUIRED", "Length Required"); }
    if (idx == 34) { return statusCodesEntry(412, "PRECONDITION_FAILED", "Precondition Failed"); }
    if (idx == 35) { return statusCodesEntry(413, "PAYLOAD_TOO_LARGE", "Payload Too Large"); }
    if (idx == 36) { return statusCodesEntry(414, "URI_TOO_LONG", "URI Too Long"); }
    if (idx == 37) { return statusCodesEntry(415, "UNSUPPORTED_MEDIA_TYPE", "Unsupported Media Type"); }
    if (idx == 38) { return statusCodesEntry(416, "RANGE_NOT_SATISFIABLE", "Range Not Satisfiable"); }
    if (idx == 39) { return statusCodesEntry(417, "EXPECTATION_FAILED", "Expectation Failed"); }
    if (idx == 40) { return statusCodesEntry(418, "IM_A_TEAPOT", "I'm a teapot"); }
    if (idx == 41) { return statusCodesEntry(421, "MISDIRECTED_REQUEST", "Misdirected Request"); }
    if (idx == 42) { return statusCodesEntry(422, "UNPROCESSABLE_ENTITY", "Unprocessable Entity"); }
    if (idx == 43) { return statusCodesEntry(423, "LOCKED", "Locked"); }
    if (idx == 44) { return statusCodesEntry(424, "FAILED_DEPENDENCY", "Failed Dependency"); }
    if (idx == 45) { return statusCodesEntry(425, "TOO_EARLY", "Too Early"); }
    if (idx == 46) { return statusCodesEntry(426, "UPGRADE_REQUIRED", "Upgrade Required"); }
    if (idx == 47) { return statusCodesEntry(428, "PRECONDITION_REQUIRED", "Precondition Required"); }
    if (idx == 48) { return statusCodesEntry(429, "TOO_MANY_REQUESTS", "Too Many Requests"); }
    if (idx == 49) { return statusCodesEntry(431, "REQUEST_HEADER_FIELDS_TOO_LARGE", "Request Header Fields Too Large"); }
    if (idx == 50) { return statusCodesEntry(451, "UNAVAILABLE_FOR_LEGAL_REASONS", "Unavailable For Legal Reasons"); }
    if (idx == 51) { return statusCodesEntry(500, "INTERNAL_SERVER_ERROR", "Internal Server Error"); }
    if (idx == 52) { return statusCodesEntry(501, "NOT_IMPLEMENTED", "Not Implemented"); }
    if (idx == 53) { return statusCodesEntry(502, "BAD_GATEWAY", "Bad Gateway"); }
    if (idx == 54) { return statusCodesEntry(503, "SERVICE_UNAVAILABLE", "Service Unavailable"); }
    if (idx == 55) { return statusCodesEntry(504, "GATEWAY_TIMEOUT", "Gateway Timeout"); }
    if (idx == 56) { return statusCodesEntry(505, "HTTP_VERSION_NOT_SUPPORTED", "HTTP Version Not Supported"); }
    if (idx == 57) { return statusCodesEntry(506, "VARIANT_ALSO_NEGOTIATES", "Variant Also Negotiates"); }
    if (idx == 58) { return statusCodesEntry(507, "INSUFFICIENT_STORAGE", "Insufficient Storage"); }
    if (idx == 59) { return statusCodesEntry(508, "LOOP_DETECTED", "Loop Detected"); }
    if (idx == 60) { return statusCodesEntry(510, "NOT_EXTENDED", "Not Extended"); }
    if (idx == 61) { return statusCodesEntry(511, "NETWORK_AUTHENTICATION_REQUIRED", "Network Authentication Required"); }
    return null;
}

/// Reverse-lookup a `StatusCode` by its canonical IANA reason phrase (ASCII case-insensitive).
pub fn statusFromCanonicalReason(reason: string): StatusCode? {
    let i: usize = 0;
    while (i <= STANDARD_STATUS_COUNT) : (i += 1) {
        if (spec := standardStatusSpecAt(i)) {
            if (statusEqAscii(spec.phrase, reason)) {
                return StatusCode { code: spec.code };
            }
        }
    }
    return null;
}

/// ASCII case-insensitive equality helper for status reason phrases.
fn statusEqAscii(a: string, b: string): bool {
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

/// Packed 3-ASCII-digit status code lookup table for `[100, 999]` (900 codes, 2700 bytes).
/// Mirrors `CODE_DIGITS` in `http-1.5.0/src/status.rs`.
const CODE_DIGITS: string =
    "100101102103104105106107108109110111112113114115116117118119" ++
    "120121122123124125126127128129130131132133134135136137138139" ++
    "140141142143144145146147148149150151152153154155156157158159" ++
    "160161162163164165166167168169170171172173174175176177178179" ++
    "180181182183184185186187188189190191192193194195196197198199" ++
    "200201202203204205206207208209210211212213214215216217218219" ++
    "220221222223224225226227228229230231232233234235236237238239" ++
    "240241242243244245246247248249250251252253254255256257258259" ++
    "260261262263264265266267268269270271272273274275276277278279" ++
    "280281282283284285286287288289290291292293294295296297298299" ++
    "300301302303304305306307308309310311312313314315316317318319" ++
    "320321322323324325326327328329330331332333334335336337338339" ++
    "340341342343344345346347348349350351352353354355356357358359" ++
    "360361362363364365366367368369370371372373374375376377378379" ++
    "380381382383384385386387388389390391392393394395396397398399" ++
    "400401402403404405406407408409410411412413414415416417418419" ++
    "420421422423424425426427428429430431432433434435436437438439" ++
    "440441442443444445446447448449450451452453454455456457458459" ++
    "460461462463464465466467468469470471472473474475476477478479" ++
    "480481482483484485486487488489490491492493494495496497498499" ++
    "500501502503504505506507508509510511512513514515516517518519" ++
    "520521522523524525526527528529530531532533534535536537538539" ++
    "540541542543544545546547548549550551552553554555556557558559" ++
    "560561562563564565566567568569570571572573574575576577578579" ++
    "580581582583584585586587588589590591592593594595596597598599" ++
    "600601602603604605606607608609610611612613614615616617618619" ++
    "620621622623624625626627628629630631632633634635636637638639" ++
    "640641642643644645646647648649650651652653654655656657658659" ++
    "660661662663664665666667668669670671672673674675676677678679" ++
    "680681682683684685686687688689690691692693694695696697698699" ++
    "700701702703704705706707708709710711712713714715716717718719" ++
    "720721722723724725726727728729730731732733734735736737738739" ++
    "740741742743744745746747748749750751752753754755756757758759" ++
    "760761762763764765766767768769770771772773774775776777778779" ++
    "780781782783784785786787788789790791792793794795796797798799" ++
    "800801802803804805806807808809810811812813814815816817818819" ++
    "820821822823824825826827828829830831832833834835836837838839" ++
    "840841842843844845846847848849850851852853854855856857858859" ++
    "860861862863864865866867868869870871872873874875876877878879" ++
    "880881882883884885886887888889890891892893894895896897898899" ++
    "900901902903904905906907908909910911912913914915916917918919" ++
    "920921922923924925926927928929930931932933934935936937938939" ++
    "940941942943944945946947948949950951952953954955956957958959" ++
    "960961962963964965966967968969970971972973974975976977978979" ++
    "980981982983984985986987988989990991992993994995996997998999";
