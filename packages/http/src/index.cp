// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http — Unified 1:1 Parity Port of crates.io `http` v1.5.0
//
// Re-exports the complete official Rust `http` API surface:
// - `version.cp`: `Version`, `HttpVersionKind`
// - `status.cp`: `StatusCode`, `InvalidStatusCode`, `StatusCodeSpec`, `status_codes!`
// - `method.cp`: `Method`, `InvalidMethod`, `InlineExtension`, `AllocatedExtension`
// - `extensions.cp`: `Extensions`, `ExtensionEntry`, `IdHasher`, `AnyClone`
// - `header_name.cp`: `HeaderName`, `StandardHeader`, `CustomHeader`, `HdrName`, 81 constants, `standard_headers!`
// - `header_value.cp`: `HeaderValue`, `InvalidHeaderValue`, `ToStrError`, `from_integers!`
// - `header_map.cp`: `HeaderMap`, `MaxSizeReached`, `IntoHeaderName`, `AsHeaderName`, `probe_loop!`, `insert_phase_one!`
// - `header_map_entry.cp`: `Entry`, `OccupiedEntry`, `VacantEntry`, `GetAll`, `Iter`, `Keys`, `Values`, `Drain`, `IntoIter`
// - `uri_parts.cp`: `ByteStr`, `Scheme`, `Port`, `Authority`, `PathAndQuery`, `UriParts`, `InvalidUri`, `InvalidUriParts`
// - `uri.cp`: `Uri`, `UriBuilder`, `part!`, `test_parse!`
// - `error.cp`: `Error`, `ErrorKind`, `Result`, `if_downcast_into!`
// - `request.cp`: `Request`, `RequestParts`, `RequestBuilder`
// - `response.cp`: `Response`, `ResponseParts`, `ResponseBuilder`

export * from "./version.cp";
export * from "./status.cp";
export * from "./method.cp";
export * from "./extensions.cp";
export * from "./header_name.cp";
export * from "./header_value.cp";
export * from "./header_map.cp";
export * from "./header_map_entry.cp";
export * from "./uri_parts.cp";
export * from "./uri.cp";
export * from "./error.cp";
export * from "./request.cp";
export * from "./response.cp";

import { Method, MethodInner, MethodResult } from "./method.cp";
import { Version, HttpVersionKind } from "./version.cp";
import { HeaderName, HeaderNameResult } from "./header_name.cp";
import { eqAscii } from "../../unicase/src/index.cp";

// ============================================================================
// Backward-Compatible Legacy Thin Wrappers (preserved from original `@cap/http`)
// ============================================================================

/// Legacy HTTP method tag: unknown.
pub const METHOD_UNKNOWN: u8 = 0;
/// Legacy HTTP method tag: `GET`.
pub const METHOD_GET: u8 = 1;
/// Legacy HTTP method tag: `HEAD`.
pub const METHOD_HEAD: u8 = 2;
/// Legacy HTTP method tag: `POST`.
pub const METHOD_POST: u8 = 3;
/// Legacy HTTP method tag: `PUT`.
pub const METHOD_PUT: u8 = 4;
/// Legacy HTTP method tag: `DELETE`.
pub const METHOD_DELETE: u8 = 5;
/// Legacy HTTP method tag: `CONNECT`.
pub const METHOD_CONNECT: u8 = 6;
/// Legacy HTTP method tag: `OPTIONS`.
pub const METHOD_OPTIONS: u8 = 7;
/// Legacy HTTP method tag: `TRACE`.
pub const METHOD_TRACE: u8 = 8;
/// Legacy HTTP method tag: `PATCH`.
pub const METHOD_PATCH: u8 = 9;

/// Legacy HTTP version tag: unknown.
pub const HTTP_UNKNOWN: u8 = 0;
/// Legacy HTTP version tag: `HTTP/0.9`.
pub const HTTP_09: u8 = 1;
/// Legacy HTTP version tag: `HTTP/1.0`.
pub const HTTP_10: u8 = 2;
/// Legacy HTTP version tag: `HTTP/1.1`.
pub const HTTP_11: u8 = 3;
/// Legacy HTTP version tag: `HTTP/2.0`.
pub const HTTP_2: u8 = 4;
/// Legacy HTTP version tag: `HTTP/3.0`.
pub const HTTP_3: u8 = 5;

/// Thin wrapper: parse an HTTP method string into a legacy `METHOD_*` constant.
pub fn parseMethod(s: string): u8 {
    match (Method.fromStr(s)) {
        MethodResult.Err(_) => return METHOD_UNKNOWN,
        MethodResult.Ok(m) => {
            match (m.inner) {
                MethodInner.Get => return METHOD_GET,
                MethodInner.Head => return METHOD_HEAD,
                MethodInner.Post => return METHOD_POST,
                MethodInner.Put => return METHOD_PUT,
                MethodInner.Delete => return METHOD_DELETE,
                MethodInner.Connect => return METHOD_CONNECT,
                MethodInner.Options => return METHOD_OPTIONS,
                MethodInner.Trace => return METHOD_TRACE,
                MethodInner.Patch => return METHOD_PATCH,
                _ => return METHOD_UNKNOWN,
            }
        }
    }
}

/// Thin wrapper: return the canonical uppercase method string for a legacy `METHOD_*` tag.
pub fn methodAsStr(m: u8): string {
    if (m == METHOD_GET) { return Method.GET.asStr(); }
    if (m == METHOD_HEAD) { return Method.HEAD.asStr(); }
    if (m == METHOD_POST) { return Method.POST.asStr(); }
    if (m == METHOD_PUT) { return Method.PUT.asStr(); }
    if (m == METHOD_DELETE) { return Method.DELETE.asStr(); }
    if (m == METHOD_CONNECT) { return Method.CONNECT.asStr(); }
    if (m == METHOD_OPTIONS) { return Method.OPTIONS.asStr(); }
    if (m == METHOD_TRACE) { return Method.TRACE.asStr(); }
    if (m == METHOD_PATCH) { return Method.PATCH.asStr(); }
    return "";
}

/// Thin wrapper: returns `true` for safe legacy `METHOD_*` tags.
pub fn isSafeMethod(m: u8): bool {
    return m == METHOD_GET || m == METHOD_HEAD || m == METHOD_OPTIONS || m == METHOD_TRACE;
}

/// Thin wrapper: returns `true` for idempotent legacy `METHOD_*` tags.
pub fn isIdempotentMethod(m: u8): bool {
    return isSafeMethod(m) || m == METHOD_PUT || m == METHOD_DELETE;
}

/// Thin wrapper: parse an HTTP version token into a legacy `HTTP_*` constant.
pub fn parseHttpVersion(s: string): u8 {
    if (v := Version.fromStr(s)) {
        match (v.kind) {
            HttpVersionKind.Http09 => return HTTP_09,
            HttpVersionKind.Http10 => return HTTP_10,
            HttpVersionKind.Http11 => return HTTP_11,
            HttpVersionKind.H2 => return HTTP_2,
            HttpVersionKind.H3 => return HTTP_3,
        }
    }
    return HTTP_UNKNOWN;
}

/// Thin wrapper: return the canonical HTTP version string for a legacy `HTTP_*` tag.
pub fn httpVersionAsStr(v: u8): string {
    if (v == HTTP_09) { return Version.HTTP_09.asStr(); }
    if (v == HTTP_10) { return Version.HTTP_10.asStr(); }
    if (v == HTTP_11) { return Version.HTTP_11.asStr(); }
    if (v == HTTP_2) { return Version.HTTP_2.asStr(); }
    if (v == HTTP_3) { return Version.HTTP_3.asStr(); }
    return "";
}

/// Thin wrapper: validate an HTTP header field-name per RFC 9110.
pub fn isValidHeaderName(name: string): bool {
    match (HeaderName.fromStr(name)) {
        HeaderNameResult.Ok(_) => return true,
        HeaderNameResult.Err(_) => return false,
    }
}

/// Thin wrapper: ASCII case-insensitive HTTP header name equality via `@cap/unicase`.
pub fn headerNameEq(a: string, b: string): bool {
    return eqAscii(a, b);
}
