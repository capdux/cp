// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// gRPC Request<T>, Response<T>, IntoRequest, IntoStreamingRequest, and SanitizeHeaders.

import {
    GRPC_CONTENT_TYPE,
    MetadataKey,
    bytesEqual,
} from "./metadata_encoding.cp";
import { MetadataValue, formatU64Ascii } from "./metadata_value.cp";
import { MetadataMap } from "./metadata_map.cp";
import {
    Extensions,
    GrpcMethod,
    NetSocketAddr,
    Status,
} from "./status.cp";

const FEATURE_TRANSPORT: bool = true;
const FEATURE_SERVER: bool = true;
const FEATURE_CHANNEL: bool = true;
const FEATURE_CODEGEN: bool = true;

/// Header name for gRPC request timeout (`grpc-timeout`).
pub const GRPC_TIMEOUT_HEADER: string = "grpc-timeout";

/// Whether to sanitize user-supplied metadata headers when converting into HTTP requests/responses.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum SanitizeHeaders {
    /// Strip reserved HTTP/2 and gRPC headers.
    Yes,
    /// Preserve all headers without filtering.
    No,
}

/// Sealed marker trait for `IntoRequest` and `IntoStreamingRequest`.
pub trait RequestSealed {
    /// Returns true if this type can be wrapped into a gRPC `Request`.
    fn isRequestConvertible(): bool;
}

/// Trait implemented by types that can be converted into a unary gRPC `Request`.
/// Mirrors `tonic::IntoRequest<T>`.
pub trait IntoRequest {
    /// Wrap the input message in a `tonic::Request`.
    fn intoRequest(): Request;
}

/// Trait implemented by types that can be converted into a streaming gRPC `Request`.
/// Mirrors `tonic::IntoStreamingRequest`.
pub trait IntoStreamingRequest {
    /// Wrap the input stream in a `tonic::Request`.
    fn intoStreamingRequest(): Request;
}

/// Parts decomposed from a `Request` via `Request.intoParts()`.
@[Clone, Debug]
pub struct RequestParts {
    pub metadata: MetadataMap,
    pub extensions: Extensions,
    pub payload: [4096]u8,
    pub payload_len: usize,
}

/// Parts decomposed from a `Response` via `Response.intoParts()`.
@[Clone, Debug]
pub struct ResponseParts {
    pub metadata: MetadataMap,
    pub payload: [4096]u8,
    pub payload_len: usize,
    pub extensions: Extensions,
}

/// Formats a timeout duration in microseconds into a `grpc-timeout` header value
/// (`<val>u`, `<val>m`, `<val>S`, `<val>M`, or `<val>H`) respecting the 8-digit gRPC limit.
pub fn formatGrpcTimeoutMicros(micros: u64, out: []u8): usize {
    let val = micros;
    let unit: u8 = 117; // 'u'
    if (val > 99999999) {
        val = val / 1000;
        unit = 109; // 'm'
    }
    if (val > 99999999) {
        val = val / 1000;
        unit = 83; // 'S'
    }
    if (val > 99999999) {
        val = val / 60;
        unit = 77; // 'M'
    }
    if (val > 99999999) {
        val = val / 60;
        unit = 72; // 'H'
    }
    if (val > 99999999) {
        val = 99999999;
    }
    let tmp: [24]u8 = [0; 24];
    const n = formatU64Ascii(val, tmp[0..24]);
    if (n == 0 || n + 1 > out.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < n) {
        out[i] = tmp[i];
        i += 1;
    }
    out[n] = unit;
    return n + 1;
}

/// A gRPC request and metadata from an RPC call.
///
/// Mirrors `tonic::Request<T>` with inline zero-alloc payload buffer,
/// `MetadataMap`, and `Extensions`.
@[Clone, Debug]
pub struct Request {
    /// Custom metadata headers attached to the request.
    pub meta: MetadataMap,
    /// Serialized message payload bytes.
    pub msg_buf: [4096]u8,
    /// Byte length of the message payload.
    pub msg_len: usize,
    /// Type-erased HTTP/gRPC extensions (method info, remote/local addr, TLS certs).
    pub ext: Extensions,
    /// Optional request timeout in microseconds (`0` means unset).
    pub timeout_us: u64,

    /// Creates a new gRPC `Request` wrapping the given message bytes.
    pub static fn new(msg: []const u8): Request {
        let buf: [4096]u8 = [0; 4096];
        let lim = msg.len;
        if (lim > 4096) {
            lim = 4096;
        }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = msg[i];
            i += 1;
        }
        return Request {
            meta: MetadataMap.new(),
            msg_buf: buf,
            msg_len: lim,
            ext: Extensions.new(),
            timeout_us: 0,
        };
    }

    /// Creates a new `Request` from its component parts (`metadata`, `extensions`, `message`).
    pub static fn fromParts(md: MetadataMap, exts: Extensions, msg: []const u8): Request {
        let req = Request.new(msg);
        req.meta = md;
        req.ext = exts;
        return req;
    }

    /// Creates a new `Request` from HTTP headers, extensions, and body payload.
    pub static fn fromHttp(headers: MetadataMap, exts: Extensions, body: []const u8): Request {
        return Request.fromParts(headers, exts, body);
    }

    /// Gets a read-only slice view of the underlying message payload.
    pub fn getRef(): []const u8 {
        return _.msg_buf[0.._.msg_len];
    }

    /// Gets a mutable slice view of the underlying message payload.
    pub fn getMut(*_): []u8 {
        return _.msg_buf[0.._.msg_len];
    }

    /// Replaces the underlying message payload bytes.
    pub fn setMessage(*_, msg: []const u8) {
        let lim = msg.len;
        if (lim > 4096) {
            lim = 4096;
        }
        let i: usize = 0;
        while (i < lim) {
            _.msg_buf[i] = msg[i];
            i += 1;
        }
        _.msg_len = lim;
    }

    /// Gets a copy of the custom request metadata.
    pub fn metadata(): MetadataMap {
        return _.meta;
    }

    /// Gets a mutable pointer to the custom request metadata.
    pub fn metadataMut(*_): *MetadataMap {
        return &_.meta;
    }

    /// Gets a copy of the request extensions.
    pub fn extensions(): Extensions {
        return _.ext;
    }

    /// Gets a mutable pointer to the request extensions.
    pub fn extensionsMut(*_): *Extensions {
        return &_.ext;
    }

    /// Consumes the request and returns its decomposed parts (`metadata`, `extensions`, `payload`).
    pub fn intoParts(): RequestParts {
        return RequestParts {
            metadata: _.meta,
            extensions: _.ext,
            payload: _.msg_buf,
            payload_len: _.msg_len,
        };
    }

    /// Returns the payload byte length.
    pub fn messageLen(): usize {
        return _.msg_len;
    }

    /// Sets the `grpc-timeout` deadline for this request in microseconds and updates the
    /// `grpc-timeout` metadata header.
    pub fn setTimeoutMicros(*_, deadline_micros: u64) {
        _.timeout_us = deadline_micros;
        let buf: [32]u8 = [0; 32];
        const n = formatGrpcTimeoutMicros(deadline_micros, buf[0..32]);
        if (n > 0) {
            const mv = MetadataValue.fromRawUnchecked(buf[0..n], false);
            * = _.meta.insert(GRPC_TIMEOUT_HEADER, mv);
        }
    }

    /// Sets the `grpc-timeout` deadline for this request in milliseconds.
    pub fn setTimeoutMillis(*_, deadline_ms: u64) {
        _.setTimeoutMicros(deadline_ms * 1000);
    }

    /// Returns the configured request timeout in microseconds, or `null` if unset.
    pub fn timeoutMicros(): u64? {
        if (_.timeout_us == 0) {
            return null;
        }
        return _.timeout_us;
    }

    /// Returns the local socket address of the connection if available in extensions.
    pub fn localAddr(): NetSocketAddr? {
        return _.ext.getLocalAddr();
    }

    /// Returns the remote socket address of the connection if available in extensions.
    pub fn remoteAddr(): NetSocketAddr? {
        return _.ext.getRemoteAddr();
    }

    /// Returns the number of peer TLS certificates if available in extensions.
    pub fn peerCertCount(): usize? {
        if (!_.ext.has_peer_cert_count) {
            return null;
        }
        return _.ext.peer_cert_count;
    }

    /// Disables compression for this individual request message.
    pub fn disableCompression(*_) {
        _.ext.compression_disabled = true;
    }

    /// Returns true if compression has been disabled for this request.
    pub fn isCompressionDisabled(): bool {
        return _.ext.compression_disabled;
    }

    /// Prepares outgoing HTTP/2 headers for this request, optionally sanitizing reserved headers.
    pub fn intoHttpHeaders(sanitize: SanitizeHeaders): MetadataMap {
        let out = if (sanitize == SanitizeHeaders.Yes) _.meta.toSanitized() else _.meta.clone();
        * = out.insert("content-type", MetadataValue.fromRawUnchecked(GRPC_CONTENT_TYPE, false));
        * = out.insert("te", MetadataValue.fromRawUnchecked("trailers", false));
        return out;
    }
}

impl RequestSealed for Request {
    fn isRequestConvertible(): bool {
        return true;
    }
}

impl IntoRequest for Request {
    fn intoRequest(): Request {
        return _.clone();
    }
}

impl IntoStreamingRequest for Request {
    fn intoStreamingRequest(): Request {
        return _.clone();
    }
}

/// A gRPC response and metadata from an RPC call.
///
/// Mirrors `tonic::Response<T>`.
@[Clone, Debug]
pub struct Response {
    /// Custom metadata headers attached to the response.
    pub meta: MetadataMap,
    /// Serialized response message payload bytes.
    pub msg_buf: [4096]u8,
    /// Byte length of the response message payload.
    pub msg_len: usize,
    /// Type-erased HTTP/gRPC extensions.
    pub ext: Extensions,

    /// Creates a new gRPC `Response` wrapping the given message bytes.
    pub static fn new(msg: []const u8): Response {
        let buf: [4096]u8 = [0; 4096];
        let lim = msg.len;
        if (lim > 4096) {
            lim = 4096;
        }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = msg[i];
            i += 1;
        }
        return Response {
            meta: MetadataMap.new(),
            msg_buf: buf,
            msg_len: lim,
            ext: Extensions.new(),
        };
    }

    /// Creates a new `Response` from its component parts (`metadata`, `message`, `extensions`).
    pub static fn fromParts(md: MetadataMap, msg: []const u8, exts: Extensions): Response {
        let res = Response.new(msg);
        res.meta = md;
        res.ext = exts;
        return res;
    }

    /// Creates a new `Response` from HTTP headers, body payload, and extensions.
    pub static fn fromHttp(headers: MetadataMap, body: []const u8, exts: Extensions): Response {
        return Response.fromParts(headers, body, exts);
    }

    /// Gets a read-only slice view of the underlying message payload.
    pub fn getRef(): []const u8 {
        return _.msg_buf[0.._.msg_len];
    }

    /// Gets a mutable slice view of the underlying message payload.
    pub fn getMut(*_): []u8 {
        return _.msg_buf[0.._.msg_len];
    }

    /// Replaces the underlying response message payload bytes.
    pub fn setMessage(*_, msg: []const u8) {
        let lim = msg.len;
        if (lim > 4096) {
            lim = 4096;
        }
        let i: usize = 0;
        while (i < lim) {
            _.msg_buf[i] = msg[i];
            i += 1;
        }
        _.msg_len = lim;
    }

    /// Gets a copy of the custom response metadata.
    pub fn metadata(): MetadataMap {
        return _.meta;
    }

    /// Gets a mutable pointer to the custom response metadata.
    pub fn metadataMut(*_): *MetadataMap {
        return &_.meta;
    }

    /// Gets a copy of the response extensions.
    pub fn extensions(): Extensions {
        return _.ext;
    }

    /// Gets a mutable pointer to the response extensions.
    pub fn extensionsMut(*_): *Extensions {
        return &_.ext;
    }

    /// Consumes the response and returns its decomposed parts.
    pub fn intoParts(): ResponseParts {
        return ResponseParts {
            metadata: _.meta,
            payload: _.msg_buf,
            payload_len: _.msg_len,
            extensions: _.ext,
        };
    }

    /// Returns the response payload byte length.
    pub fn messageLen(): usize {
        return _.msg_len;
    }

    /// Disables compression for this individual response message.
    pub fn disableCompression(*_) {
        _.ext.compression_disabled = true;
    }

    /// Returns true if compression has been disabled for this response.
    pub fn isCompressionDisabled(): bool {
        return _.ext.compression_disabled;
    }

    /// Converts this response's metadata into outgoing HTTP/2 headers with `content-type: application/grpc`.
    pub fn intoHttpHeaders(): MetadataMap {
        let out = _.meta.toSanitized();
        * = out.insert("content-type", MetadataValue.fromRawUnchecked(GRPC_CONTENT_TYPE, false));
        return out;
    }
}

/// Converts an HTTP/2 `Request` into a `Response` carrying the same payload and metadata
/// (useful for echo services and testing middleware pipelines).
pub fn echoRequestToResponse(req: Request): Response {
    return Response.fromParts(req.metadata(), req.getRef(), req.extensions());
}

/// Extracts a `GrpcMethod` extension from a `Request` if attached by the router/client.
pub fn requestGrpcMethod(req: Request): GrpcMethod? {
    return req.extensions().getGrpcMethod();
}

/// Attaches a `GrpcMethod` extension (`service`, `method`) to `req`.
pub fn setRequestGrpcMethod(req: *Request, svc: string, mth: string) {
    req.extensionsMut().insertGrpcMethod(GrpcMethod.new(svc, mth));
}

/// Copies all non-reserved custom metadata headers from `src` into `dst`.
pub fn propagateMetadata(src: MetadataMap, dst: *MetadataMap) {
    const clean = src.toSanitized();
    dst.merge(clean);
}

/// Extracts the `authorization` bearer token string from a `Request`'s metadata if present.
/// Strips the leading `"Bearer "` prefix when present.
pub fn extractBearerToken(req: Request): string? {
    const val = req.metadata().get("authorization") ?? return null;
    const raw = val.toStr() ?? return null;
    if (raw.len >= 7 && bytesEqual(raw[0..7], "Bearer ")) {
        return raw[7..raw.len];
    }
    return raw;
}

/// Injects an `authorization: Bearer <token>` sensitive metadata header into `req`.
pub fn setBearerToken(req: *Request, token: string): bool {
    let buf: [512]u8 = [0; 512];
    const prefix = "Bearer ";
    if (prefix.len + token.len > 512) {
        return false;
    }
    let i: usize = 0;
    while (i < prefix.len) {
        buf[i] = prefix[i];
        i += 1;
    }
    let j: usize = 0;
    while (j < token.len) {
        buf[prefix.len + j] = token[j];
        j += 1;
    }
    let mv = MetadataValue.fromRawUnchecked(buf[0..(prefix.len + token.len)], false);
    mv.setSensitive(true);
    * = req.metadataMut().insert("authorization", mv);
    return true;
}
