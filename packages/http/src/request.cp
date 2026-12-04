// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::request — HTTP request (`Request`, `RequestParts`, `RequestBuilder`)
// 1:1 parity port of crates.io `http` v1.5.0 `src/request.rs`.

import { Error as HttpErr, Result } from "./error.cp";
import { Extensions, ExtensionEntry } from "./extensions.cp";
import { HeaderName, HeaderNameResult } from "./header_name.cp";
import { HeaderValue, HeaderValueResult } from "./header_value.cp";
import { HeaderMap } from "./header_map.cp";
import { Method, MethodResult } from "./method.cp";
import { Uri, UriResult } from "./uri.cp";
import { Version } from "./version.cp";

const FEATURE_STD: bool = true;

/// Component parts of an HTTP `Request` (`http::request::Parts`).
///
/// The HTTP request head consists of a method, URI, version, set of header
/// fields, and protocol extensions.
@[Clone, Debug]
pub struct RequestParts {
    /// The request's method (default: `GET`).
    pub method: Method,
    /// The request's URI (default: `/`).
    pub uri: Uri,
    /// The request's HTTP version (default: `HTTP/1.1`).
    pub version: Version,
    /// The request's headers.
    pub headers: HeaderMap,
    /// The request's extensions.
    pub extensions: Extensions,

    /// Create a new default `RequestParts` (`GET / HTTP/1.1`).
    pub static fn new(): RequestParts {
        return RequestParts {
            method: Method.default(),
            uri: Uri.default(),
            version: Version.default(),
            headers: HeaderMap.new(),
            extensions: Extensions.new(),
        };
    }

    /// Create a new default `RequestParts` (`Default`).
    pub static fn default(): RequestParts {
        return RequestParts.new();
    }
}

/// Result of splitting a `Request<T>` into its head `RequestParts` and body `T`.
@[Clone, Debug]
pub struct RequestSplit<T> {
    /// Head components of the request.
    pub parts: RequestParts,
    /// Body payload of the request.
    pub body: T,
}

/// Represents an HTTP request (`http::Request<T>`).
///
/// An HTTP request consists of a head (`RequestParts`) and a potentially
/// optional generic body `T`.
@[Clone, Debug]
pub struct Request<T> {
    /// Head components (method, URI, version, headers, extensions).
    pub head: RequestParts,
    /// Generic request body payload.
    pub payload: T,

    /// Creates a new `RequestBuilder` to construct a `Request` (`Request::builder`).
    pub static fn builder(): RequestBuilder {
        return RequestBuilder.new();
    }

    /// Creates a new `RequestBuilder` with `GET` method and the given URI (`Request::get`).
    pub static fn get(uri_str: string): RequestBuilder {
        return RequestBuilder.new().method(Method.GET).uriStr(uri_str);
    }

    /// Creates a new `RequestBuilder` with `PUT` method and the given URI (`Request::put`).
    pub static fn put(uri_str: string): RequestBuilder {
        return RequestBuilder.new().method(Method.PUT).uriStr(uri_str);
    }

    /// Creates a new `RequestBuilder` with `POST` method and the given URI (`Request::post`).
    pub static fn post(uri_str: string): RequestBuilder {
        return RequestBuilder.new().method(Method.POST).uriStr(uri_str);
    }

    /// Creates a new `RequestBuilder` with `DELETE` method and the given URI (`Request::delete`).
    pub static fn delete(uri_str: string): RequestBuilder {
        return RequestBuilder.new().method(Method.DELETE).uriStr(uri_str);
    }

    /// Creates a new `RequestBuilder` with `OPTIONS` method and the given URI (`Request::options`).
    pub static fn options(uri_str: string): RequestBuilder {
        return RequestBuilder.new().method(Method.OPTIONS).uriStr(uri_str);
    }

    /// Creates a new `RequestBuilder` with `HEAD` method and the given URI (`Request::head`).
    pub static fn headReq(uri_str: string): RequestBuilder {
        return RequestBuilder.new().method(Method.HEAD).uriStr(uri_str);
    }

    /// Creates a new `RequestBuilder` with `CONNECT` method and the given URI (`Request::connect`).
    pub static fn connect(uri_str: string): RequestBuilder {
        return RequestBuilder.new().method(Method.CONNECT).uriStr(uri_str);
    }

    /// Creates a new `RequestBuilder` with `PATCH` method and the given URI (`Request::patch`).
    pub static fn patch(uri_str: string): RequestBuilder {
        return RequestBuilder.new().method(Method.PATCH).uriStr(uri_str);
    }

    /// Creates a new `RequestBuilder` with `TRACE` method and the given URI (`Request::trace`).
    pub static fn trace(uri_str: string): RequestBuilder {
        return RequestBuilder.new().method(Method.TRACE).uriStr(uri_str);
    }

    /// Creates a new blank `Request` with the given body (`Request::new`).
    pub static fn new(body_val: T): Request<T> {
        return Request<T> {
            head: RequestParts.new(),
            payload: body_val,
        };
    }

    /// Creates a new `Request` with the given `RequestParts` and body (`Request::from_parts`).
    pub static fn fromParts(parts: RequestParts, body_val: T): Request<T> {
        return Request<T> {
            head: parts,
            payload: body_val,
        };
    }

    /// Consumes a `RequestBuilder` and constructs a `Result<Request<T> >` with `body_val`.
    pub static fn fromBuilder(b: RequestBuilder, body_val: T): Result<Request<T> > {
        if (e := b.err) {
            return Result<Request<T> >.err(e);
        }
        return Result<Request<T> >.ok(Request<T> {
            head: b.parts,
            payload: body_val,
        });
    }

    /// Returns the associated `Method` (`Request::method`).
    pub fn method(): Method {
        return _.head.method;
    }

    /// Sets the associated `Method` (`Request::method_mut` equivalent).
    pub fn setMethod(*_, m: Method) {
        _.head.method = m;
    }

    /// Returns the associated `Uri` (`Request::uri`).
    pub fn uri(): Uri {
        return _.head.uri;
    }

    /// Sets the associated `Uri` (`Request::uri_mut` equivalent).
    pub fn setUri(*_, u: Uri) {
        _.head.uri = u;
    }

    /// Returns the associated HTTP `Version` (`Request::version`).
    pub fn version(): Version {
        return _.head.version;
    }

    /// Sets the associated HTTP `Version` (`Request::version_mut` equivalent).
    pub fn setVersion(*_, v: Version) {
        _.head.version = v;
    }

    /// Returns a copy of the associated `HeaderMap` (`Request::headers`).
    pub fn headers(): HeaderMap {
        return _.head.headers;
    }

    /// Inserts a header into the request's `HeaderMap` (`headers_mut().insert(...)`).
    pub fn insertHeader(*_, name: HeaderName, val: HeaderValue): HeaderValue? {
        return _.head.headers.insert(name, val);
    }

    /// Appends a header into the request's `HeaderMap` (`headers_mut().append(...)`).
    pub fn appendHeader(*_, name: HeaderName, val: HeaderValue): bool {
        return _.head.headers.append(name, val);
    }

    /// Returns a copy of the associated `Extensions` (`Request::extensions`).
    pub fn extensions(): Extensions {
        return _.head.extensions;
    }

    /// Inserts an extension entry into the request's `Extensions`.
    pub fn insertExtension(*_, entry: ExtensionEntry): ExtensionEntry? {
        return _.head.extensions.insertEntry(entry);
    }

    /// Returns the request body (`Request::body`).
    pub fn body(): T {
        return _.payload;
    }

    /// Replaces the request body in place (`Request::body_mut` equivalent).
    pub fn setBody(*_, body_val: T) {
        _.payload = body_val;
    }

    /// Consumes the request, returning just the body (`Request::into_body`).
    pub fn intoBody(): T {
        return _.payload;
    }

    /// Consumes the request, returning the head `RequestParts` and body (`Request::into_parts`).
    pub fn intoParts(): RequestSplit<T> {
        return RequestSplit<T> {
            parts: _.head,
            body: _.payload,
        };
    }

    /// Look up the first value for header `name` (`req.headers().get(name)`).
    pub fn headerGet(name: HeaderName): HeaderValue? {
        return _.head.headers.get(name);
    }

    /// Look up the first value for header `name` by string (case-insensitive).
    pub fn headerGetStr(name: string): HeaderValue? {
        return _.head.headers.getStr(name);
    }

    /// Return `true` if the request contains header `name`.
    pub fn hasHeader(name: HeaderName): bool {
        return _.head.headers.containsKey(name);
    }

    /// Remove header `name` from the request, returning its first value if present.
    pub fn removeHeader(*_, name: HeaderName): HeaderValue? {
        return _.head.headers.remove(name);
    }

    /// Remove all headers from the request.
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

    /// Return the `Host` header value, if present.
    pub fn hostHeader(): HeaderValue? {
        return _.head.headers.getStr("host");
    }

    /// Serialize the HTTP/1.1 request start-line and headers into `out`,
    /// terminating with `\r\n\r\n`. Returns the number of bytes written.
    @cfg(FEATURE_STD)
    pub fn formatHttp1Head(out: []u8): usize {
        let pos: usize = 0;
        pos = reqCopyStr(out, pos, _.head.method.asStr());
        pos = reqCopyStr(out, pos, " ");
        const uri_bs = _.head.uri.toByteStr();
        pos = reqCopyStr(out, pos, uri_bs.asStr());
        pos = reqCopyStr(out, pos, " ");
        pos = reqCopyStr(out, pos, _.head.version.asStr());
        pos = reqCopyStr(out, pos, "\r\n");
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (_.head.headers.entries[i].occupied) {
                pos = reqCopyStr(out, pos, _.head.headers.entries[i].key.asStr());
                pos = reqCopyStr(out, pos, ": ");
                pos = reqCopyBytes(out, pos, _.head.headers.entries[i].value.asBytes());
                pos = reqCopyStr(out, pos, "\r\n");
            }
        }
        pos = reqCopyStr(out, pos, "\r\n");
        return pos;
    }
}

/// An HTTP request builder (`http::request::Builder`).
///
/// Accumulates method, URI, version, headers, and extensions while deferring
/// any parse errors until `buildBody(body)` is called.
@[Clone, Debug]
pub struct RequestBuilder {
    /// Accumulated request head parts.
    pub parts: RequestParts,
    /// First deferred error encountered during builder configuration, if any.
    pub err: HttpErr?,

    /// Creates a new default instance of `RequestBuilder`.
    pub static fn new(): RequestBuilder {
        return RequestBuilder {
            parts: RequestParts.new(),
            err: null,
        };
    }

    /// Creates a new default instance of `RequestBuilder` (`Default`).
    pub static fn default(): RequestBuilder {
        return RequestBuilder.new();
    }

    /// Set the HTTP `Method` for this request (`Builder::method`).
    pub fn method(m: Method): RequestBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        next.parts.method = m;
        return next;
    }

    /// Parse and set the HTTP `Method` from a string slice.
    pub fn methodStr(m: string): RequestBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        match (Method.fromStr(m)) {
            MethodResult.Ok(parsed) => {
                next.parts.method = parsed;
            }
            MethodResult.Err(e) => {
                next.err = HttpErr.fromMethod(e);
            }
        }
        return next;
    }

    /// Get the HTTP `Method` currently configured on this builder (`Builder::method_ref`).
    pub fn methodRef(): Method? {
        if (_ := _.err) {
            return null;
        }
        return _.parts.method;
    }

    /// Set the `Uri` for this request (`Builder::uri`).
    pub fn uri(u: Uri): RequestBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        next.parts.uri = u;
        return next;
    }

    /// Parse and set the `Uri` from a string slice.
    pub fn uriStr(u: string): RequestBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        match (Uri.fromStr(u)) {
            UriResult.Ok(parsed) => {
                next.parts.uri = parsed;
            }
            UriResult.Err(e) => {
                next.err = HttpErr.fromUri(e);
            }
        }
        return next;
    }

    /// Get the `Uri` currently configured on this builder (`Builder::uri_ref`).
    pub fn uriRef(): Uri? {
        if (_ := _.err) {
            return null;
        }
        return _.parts.uri;
    }

    /// Set the HTTP `Version` for this request (`Builder::version`).
    pub fn version(v: Version): RequestBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        next.parts.version = v;
        return next;
    }

    /// Get the HTTP `Version` currently configured on this builder (`Builder::version_ref`).
    pub fn versionRef(): Version? {
        if (_ := _.err) {
            return null;
        }
        return _.parts.version;
    }

    /// Appends a header `(HeaderName, HeaderValue)` to this request (`Builder::header`).
    pub fn header(key: HeaderName, val: HeaderValue): RequestBuilder {
        let next = _.clone();
        if (_ := next.err) {
            return next;
        }
        * = next.parts.headers.append(key, val);
        return next;
    }

    /// Parses and appends a header from string key and value slices.
    pub fn headerStr(key: string, val: string): RequestBuilder {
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
    pub fn extension(entry: ExtensionEntry): RequestBuilder {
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

    /// Consumes this builder and constructs a `Result<Request<string> >` with a string body.
    pub fn bodyStr(body_val: string): Result<Request<string> > {
        if (e := _.err) {
            return Result<Request<string> >.err(e);
        }
        return Result<Request<string> >.ok(Request<string> {
            head: _.parts,
            payload: body_val,
        });
    }

    /// Consumes this builder and constructs a `Result<Request<[]const u8> >` with a byte-slice body.
    pub fn bodyBytes(body_val: []const u8): Result<Request<[]const u8> > {
        if (e := _.err) {
            return Result<Request<[]const u8> >.err(e);
        }
        return Result<Request<[]const u8> >.ok(Request<[]const u8> {
            head: _.parts,
            payload: body_val,
        });
    }

    /// Consumes this builder and constructs a `Result<Request<u8> >` with an empty unit body (`0`).
    pub fn bodyEmpty(): Result<Request<u8> > {
        if (e := _.err) {
            return Result<Request<u8> >.err(e);
        }
        return Result<Request<u8> >.ok(Request<u8> {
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
fn reqCopyStr(out: []u8, pos: usize, src: string): usize {
    let p = pos;
    let i: usize = 0;
    while (i < src.len && p < out.len) : (i += 1) {
        out[p] = src[i];
        p += 1;
    }
    return p;
}

/// Copy `src` bytes into `out[pos..]` and return updated offset.
fn reqCopyBytes(out: []u8, pos: usize, src: []const u8): usize {
    let p = pos;
    let i: usize = 0;
    while (i < src.len && p < out.len) : (i += 1) {
        out[p] = src[i];
        p += 1;
    }
    return p;
}
