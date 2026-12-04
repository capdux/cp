// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::response — HTTP response (`Response`, `ResponseParts`, `ResponseBuilder`)
// 1:1 parity port of crates.io `http` v1.5.0 `src/response.rs`.

import { Error as HttpErr, Result } from "./error.cp";
import { Extensions, ExtensionEntry } from "./extensions.cp";
import { HeaderName, HeaderNameResult } from "./header_name.cp";
import { HeaderValue, HeaderValueResult } from "./header_value.cp";
import { HeaderMap } from "./header_map.cp";
import { StatusCode, StatusCodeResult } from "./status.cp";
import { Version } from "./version.cp";

const FEATURE_STD: bool = true;

/// Component parts of an HTTP `Response` (`http::response::Parts`).
///
/// The HTTP response head consists of a status code, version, set of header
/// fields, and protocol extensions.
@[Clone, Debug]
pub struct ResponseParts {
    /// The response's status code (default: `200 OK`).
    pub status: StatusCode,
    /// The response's HTTP version (default: `HTTP/1.1`).
    pub version: Version,
    /// The response's headers.
    pub headers: HeaderMap,
    /// The response's extensions.
    pub extensions: Extensions,

    /// Create a new default `ResponseParts` (`200 OK HTTP/1.1`).
    pub static fn new(): ResponseParts {
        return ResponseParts {
            status: StatusCode.default(),
            version: Version.default(),
            headers: HeaderMap.new(),
            extensions: Extensions.new(),
        };
    }

    /// Create a new default `ResponseParts` (`Default`).
    pub static fn default(): ResponseParts {
        return ResponseParts.new();
    }
}

/// Result of splitting a `Response<T>` into its head `ResponseParts` and body `T`.
@[Clone, Debug]
pub struct ResponseSplit<T> {
    /// Head components of the response.
    pub parts: ResponseParts,
    /// Body payload of the response.
    pub body: T,
}

/// Represents an HTTP response (`http::Response<T>`).
///
/// An HTTP response consists of a head (`ResponseParts`) and a potentially
/// optional generic body `T`.
@[Clone, Debug]
pub struct Response<T> {
    /// Head components (status, version, headers, extensions).
    pub head: ResponseParts,
    /// Generic response body payload.
    pub payload: T,

    /// Creates a new `ResponseBuilder` to construct a `Response` (`Response::builder`).
    pub static fn builder(): ResponseBuilder {
        return ResponseBuilder.new();
    }

    /// Creates a new blank `Response` with the given body (`Response::new`).
    pub static fn new(body_val: T): Response<T> {
        return Response<T> {
            head: ResponseParts.new(),
            payload: body_val,
        };
    }

    /// Creates a new `Response` with the given `ResponseParts` and body (`Response::from_parts`).
    pub static fn fromParts(parts: ResponseParts, body_val: T): Response<T> {
        return Response<T> {
            head: parts,
            payload: body_val,
        };
    }

    /// Consumes a `ResponseBuilder` and constructs a `Result<Response<T> >` with `body_val`.
    pub static fn fromBuilder(b: ResponseBuilder, body_val: T): Result<Response<T> > {
        if (e := b.err) {
            return Result<Response<T> >.err(e);
        }
        return Result<Response<T> >.ok(Response<T> {
            head: b.parts,
            payload: body_val,
        });
    }

    /// Returns the `StatusCode` (`Response::status`).
    pub fn status(): StatusCode {
        return _.head.status;
    }

    /// Sets the `StatusCode` (`Response::status_mut` equivalent).
    pub fn setStatus(*_, s: StatusCode) {
        _.head.status = s;
    }

    /// Returns the HTTP `Version` (`Response::version`).
    pub fn version(): Version {
        return _.head.version;
    }

    /// Sets the HTTP `Version` (`Response::version_mut` equivalent).
    pub fn setVersion(*_, v: Version) {
        _.head.version = v;
    }

    /// Returns a copy of the associated `HeaderMap` (`Response::headers`).
    pub fn headers(): HeaderMap {
        return _.head.headers;
    }

    /// Inserts a header into the response's `HeaderMap`.
    pub fn insertHeader(*_, name: HeaderName, val: HeaderValue): HeaderValue? {
        return _.head.headers.insert(name, val);
    }

    /// Appends a header into the response's `HeaderMap`.
    pub fn appendHeader(*_, name: HeaderName, val: HeaderValue): bool {
        return _.head.headers.append(name, val);
    }

    /// Returns a copy of the associated `Extensions` (`Response::extensions`).
    pub fn extensions(): Extensions {
        return _.head.extensions;
    }

    /// Inserts an extension entry into the response's `Extensions`.
    pub fn insertExtension(*_, entry: ExtensionEntry): ExtensionEntry? {
        return _.head.extensions.insertEntry(entry);
    }

    /// Returns the response body (`Response::body`).
    pub fn body(): T {
        return _.payload;
    }

    /// Replaces the response body in place (`Response::body_mut` equivalent).
    pub fn setBody(*_, body_val: T) {
        _.payload = body_val;
    }

    /// Consumes the response, returning just the body (`Response::into_body`).
    pub fn intoBody(): T {
        return _.payload;
    }

    /// Consumes the response, returning the head `ResponseParts` and body (`Response::into_parts`).
    pub fn intoParts(): ResponseSplit<T> {
        return ResponseSplit<T> {
            parts: _.head,
            body: _.payload,
        };
    }

    /// Return `true` if the response status is informational (`100..200`).
    pub fn isInformational(): bool {
        return _.head.status.isInformational();
    }

    /// Return `true` if the response status is success (`200..300`).
    pub fn isSuccess(): bool {
        return _.head.status.isSuccess();
    }

    /// Return `true` if the response status is redirection (`300..400`).
    pub fn isRedirection(): bool {
        return _.head.status.isRedirection();
    }

    /// Return `true` if the response status is client error (`400..500`).
    pub fn isClientError(): bool {
        return _.head.status.isClientError();
    }

    /// Return `true` if the response status is server error (`500..600`).
    pub fn isServerError(): bool {
        return _.head.status.isServerError();
    }

    /// Look up the first value for header `name`.
    pub fn headerGet(name: HeaderName): HeaderValue? {
        return _.head.headers.get(name);
    }

    /// Look up the first value for header `name` by string (case-insensitive).
    pub fn headerGetStr(name: string): HeaderValue? {
        return _.head.headers.getStr(name);
    }

    /// Return `true` if the response contains header `name`.
    pub fn hasHeader(name: HeaderName): bool {
        return _.head.headers.containsKey(name);
    }

    /// Remove header `name` from the response, returning its first value if present.
    pub fn removeHeader(*_, name: HeaderName): HeaderValue? {
        return _.head.headers.remove(name);
    }

    /// Remove all headers from the response.
    pub fn clearHeaders(*_) {
        _.head.headers.clear();
    }

    /// Parse the `Content-Length` header as `u64`, if present and valid.
    pub fn contentLength(): u64? {
        if (v := _.head.headers.getStr("content-length")) {
            return v.parseU64();
        }
        return null;
    }

    /// Return the `Content-Type` header value, if present.
    pub fn contentType(): HeaderValue? {
        return _.head.headers.getStr("content-type");
    }

    /// Return the `Location` redirect header value, if present.
    pub fn location(): HeaderValue? {
        return _.head.headers.getStr("location");
    }

    /// Serialize the HTTP/1.1 response status-line and headers into `out`,
    /// terminating with `\r\n\r\n`. Returns the number of bytes written.
    @cfg(FEATURE_STD)
    pub fn formatHttp1Head(out: []u8): usize {
        let pos: usize = 0;
        pos = respCopyStr(out, pos, _.head.version.asStr());
        pos = respCopyStr(out, pos, " ");
        pos = respCopyStr(out, pos, _.head.status.asStr());
        const reason = _.head.status.canonicalReason();
        if (reason.len > 0) {
            pos = respCopyStr(out, pos, " ");
            pos = respCopyStr(out, pos, reason);
        }
        pos = respCopyStr(out, pos, "\r\n");
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (_.head.headers.entries[i].occupied) {
                pos = respCopyStr(out, pos, _.head.headers.entries[i].key.asStr());
                pos = respCopyStr(out, pos, ": ");
                pos = respCopyBytes(out, pos, _.head.headers.entries[i].value.asBytes());
                pos = respCopyStr(out, pos, "\r\n");
            }
        }
        pos = respCopyStr(out, pos, "\r\n");
        return pos;
    }
}

/// An HTTP response builder (`http::response::Builder`).
///
/// Accumulates status code, version, headers, and extensions while deferring
/// any parse errors until `body(body_val)` is called.
@[Clone, Debug]
pub struct ResponseBuilder {
    /// Accumulated response head parts.
    pub parts: ResponseParts,
    /// First deferred error encountered during builder configuration, if any.
    pub err: HttpErr?,

    /// Creates a new default instance of `ResponseBuilder`.
    pub static fn new(): ResponseBuilder {
        return ResponseBuilder {
            parts: ResponseParts.new(),
            err: null,
        };
    }

    /// Creates a new default instance of `ResponseBuilder` (`Default`).
    pub static fn default(): ResponseBuilder {
        return ResponseBuilder.new();
    }

    /// Set the HTTP `StatusCode` for this response (`Builder::status`).
    pub fn status(s: StatusCode): ResponseBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        next.parts.status = s;
        return next;
    }

    /// Validate and set the HTTP `StatusCode` from a `u16`.
    pub fn statusU16(code: u16): ResponseBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        match (StatusCode.tryFromU16(code)) {
            StatusCodeResult.Ok(parsed) => {
                next.parts.status = parsed;
            }
            StatusCodeResult.Err(e) => {
                next.err = HttpErr.fromStatusCode(e);
            }
        }
        return next;
    }

    /// Parse and set the HTTP `StatusCode` from a string slice.
    pub fn statusStr(code_str: string): ResponseBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        match (StatusCode.fromStr(code_str)) {
            StatusCodeResult.Ok(parsed) => {
                next.parts.status = parsed;
            }
            StatusCodeResult.Err(e) => {
                next.err = HttpErr.fromStatusCode(e);
            }
        }
        return next;
    }

    /// Set the HTTP `Version` for this response (`Builder::version`).
    pub fn version(v: Version): ResponseBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        next.parts.version = v;
        return next;
    }

    /// Appends a header `(HeaderName, HeaderValue)` to this response (`Builder::header`).
    pub fn header(key: HeaderName, val: HeaderValue): ResponseBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        * = next.parts.headers.append(key, val);
        return next;
    }

    /// Parses and appends a header from string key and value slices.
    pub fn headerStr(key: string, val: string): ResponseBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        match (HeaderName.fromStr(key)) {
            HeaderNameResult.Err(e) => {
                next.err = HttpErr.fromHeaderName(e);
                return next;
            }
            HeaderNameResult.Ok(k) => {
                match (HeaderValue.fromStr(val)) {
                    HeaderValueResult.Err(ve) => {
                        next.err = HttpErr.fromHeaderValue(ve);
                        return next;
                    }
                    HeaderValueResult.Ok(v) => {
                        * = next.parts.headers.append(k, v);
                        return next;
                    }
                }
            }
        }
    }

    /// Get the `HeaderMap` currently configured on this builder (`Builder::headers_ref`).
    pub fn headersRef(): HeaderMap? {
        if (_ := _.err) {
            return null;
        }
        return _.parts.headers;
    }

    /// Adds an `ExtensionEntry` to this builder (`Builder::extension`).
    pub fn extension(entry: ExtensionEntry): ResponseBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        * = next.parts.extensions.insertEntry(entry);
        return next;
    }

    /// Get the `Extensions` currently configured on this builder (`Builder::extensions_ref`).
    pub fn extensionsRef(): Extensions? {
        if (_ := _.err) {
            return null;
        }
        return _.parts.extensions;
    }

    /// Consumes this builder and constructs a `Result<Response<string> >` with a string body.
    pub fn bodyStr(body_val: string): Result<Response<string> > {
        if (e := _.err) {
            return Result<Response<string> >.err(e);
        }
        return Result<Response<string> >.ok(Response<string> {
            head: _.parts,
            payload: body_val,
        });
    }

    /// Consumes this builder and constructs a `Result<Response<[]const u8> >` with a byte-slice body.
    pub fn bodyBytes(body_val: []const u8): Result<Response<[]const u8> > {
        if (e := _.err) {
            return Result<Response<[]const u8> >.err(e);
        }
        return Result<Response<[]const u8> >.ok(Response<[]const u8> {
            head: _.parts,
            payload: body_val,
        });
    }

    /// Consumes this builder and constructs a `Result<Response<u8> >` with an empty unit body (`0`).
    pub fn bodyEmpty(): Result<Response<u8> > {
        if (e := _.err) {
            return Result<Response<u8> >.err(e);
        }
        return Result<Response<u8> >.ok(Response<u8> {
            head: _.parts,
            payload: 0 as u8,
        });
    }

    /// Return `true` if no error has occurred during builder configuration.
    pub fn isOk(): bool {
        if (_ := _.err) {
            return false;
        }
        return true;
    }

    /// Return `true` if a deferred error is recorded on this builder.
    pub fn isErr(): bool {
        return !_.isOk();
    }

    /// Return the deferred error on this builder, if any.
    pub fn getError(): HttpErr? {
        return _.err;
    }
}

/// Copy `src` into `out[pos..]` and return updated offset.
fn respCopyStr(out: []u8, pos: usize, src: string): usize {
    let p = pos;
    let i: usize = 0;
    while (i < src.len && p < out.len) : (i += 1) {
        out[p] = src[i];
        p += 1;
    }
    return p;
}

/// Copy `src` bytes into `out[pos..]` and return updated offset.
fn respCopyBytes(out: []u8, pos: usize, src: []const u8): usize {
    let p = pos;
    let i: usize = 0;
    while (i < src.len && p < out.len) : (i += 1) {
        out[p] = src[i];
        p += 1;
    }
    return p;
}
