// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// Generic gRPC Client (`tonic::client::Grpc`) and `GrpcService` trait.

import {
    GRPC_CONTENT_TYPE,
    bytesEqual,
    bytesEqualIgnoreAsciiCase,
} from "./metadata_encoding.cp";
import { MetadataValue } from "./metadata_value.cp";
import { MetadataMap } from "./metadata_map.cp";
import {
    Body,
    Code,
    Extensions,
    GrpcMethod,
    Status,
    inferGrpcStatus,
} from "./status.cp";
import {
    Request,
    Response,
    SanitizeHeaders,
} from "./request_response.cp";
import {
    CompressionEncoding,
    DEFAULT_MAX_RECV_MESSAGE_SIZE,
    DEFAULT_MAX_SEND_MESSAGE_SIZE,
    EnabledCompressionEncodings,
    GRPC_ACCEPT_ENCODING_HEADER,
    GRPC_ENCODING_HEADER,
    SingleMessageCompressionOverride,
} from "./codec_compression.cp";
import {
    EncodeBody,
    ProstCodec,
    Streaming,
} from "./codec_framing.cp";

const FEATURE_CHANNEL: bool = true;
const FEATURE_GZIP: bool = true;
const FEATURE_DEFLATE: bool = true;
const FEATURE_ZSTD: bool = true;
const FEATURE_PROST: bool = true;

/// HTTP/2 request envelope constructed by `GrpcClient` and dispatched to a `GrpcService`.
@[Clone, Debug]
pub struct HttpRequestEnvelope {
    /// HTTP method (always `"POST"` for gRPC).
    pub method_buf: [16]u8,
    pub method_len: usize,
    /// Full request path (e.g. `"/helloworld.Greeter/SayHello"`).
    pub path_buf: [256]u8,
    pub path_len: usize,
    /// Optional origin authority/scheme (e.g. `"http://127.0.0.1:50051"`).
    pub origin_buf: [256]u8,
    pub origin_len: usize,
    /// HTTP/2 request headers.
    pub headers: MetadataMap,
    /// HTTP/2 request extensions.
    pub extensions: Extensions,
    /// Encoded gRPC length-prefixed request body.
    pub body: Body,

    /// Creates a new POST `HttpRequestEnvelope` for the given path.
    pub static fn post(req_path: string, hdrs: MetadataMap, exts: Extensions, body_data: Body): HttpRequestEnvelope {
        let mbuf: [16]u8 = [0; 16];
        mbuf[0] = 80; // P
        mbuf[1] = 79; // O
        mbuf[2] = 83; // S
        mbuf[3] = 84; // T
        let pbuf: [256]u8 = [0; 256];
        let plim = req_path.len;
        if (plim > 256) {
            plim = 256;
        }
        let i: usize = 0;
        while (i < plim) {
            pbuf[i] = req_path[i];
            i += 1;
        }
        const obuf: [256]u8 = [0; 256];
        return HttpRequestEnvelope {
            method_buf: mbuf,
            method_len: 4,
            path_buf: pbuf,
            path_len: plim,
            origin_buf: obuf,
            origin_len: 0,
            headers: hdrs,
            extensions: exts,
            body: body_data,
        };
    }

    /// Sets the origin URI prefix for this request envelope.
    pub fn setOrigin(*_, origin_uri: string) {
        let lim = origin_uri.len;
        if (lim > 256) {
            lim = 256;
        }
        let i: usize = 0;
        while (i < lim) {
            _.origin_buf[i] = origin_uri[i];
            i += 1;
        }
        _.origin_len = lim;
    }

    /// Returns the HTTP method string.
    pub fn method(): string {
        return _.method_buf[0.._.method_len];
    }

    /// Returns the gRPC request path.
    pub fn path(): string {
        return _.path_buf[0.._.path_len];
    }

    /// Returns the configured origin URI string.
    pub fn origin(): string {
        return _.origin_buf[0.._.origin_len];
    }
}

/// HTTP/2 response envelope returned by a `GrpcService` or `GrpcServer`.
@[Clone, Debug]
pub struct HttpResponseEnvelope {
    /// HTTP status code (typically `200` for gRPC).
    pub status_code: u16,
    /// Initial HTTP/2 response headers.
    pub headers: MetadataMap,
    /// Trailing HTTP/2 headers (`grpc-status`, `grpc-message`, etc.).
    pub trailers: MetadataMap,
    /// Response extensions.
    pub extensions: Extensions,
    /// Framed response body.
    pub body: Body,

    /// Creates a new `HttpResponseEnvelope` with the given HTTP status code.
    pub static fn new(code: u16, hdrs: MetadataMap, body_data: Body): HttpResponseEnvelope {
        return HttpResponseEnvelope {
            status_code: code,
            headers: hdrs,
            trailers: MetadataMap.new(),
            extensions: Extensions.new(),
            body: body_data,
        };
    }

    /// Creates an HTTP 200 gRPC error response directly from a `Status` (trailers-only).
    pub static fn fromStatus(st: Status): HttpResponseEnvelope {
        let hdrs = st.toHeaderMap();
        * = hdrs.insert("content-type", MetadataValue.fromRawUnchecked(GRPC_CONTENT_TYPE, false));
        return HttpResponseEnvelope {
            status_code: 200,
            headers: hdrs,
            trailers: st.toHeaderMap(),
            extensions: Extensions.new(),
            body: Body.empty(),
        };
    }

    /// Attaches HTTP/2 trailers to this response.
    pub fn setTrailers(*_, tr: MetadataMap) {
        _.trailers = tr;
        _.body.setTrailers(tr);
    }
}

/// Definition of the gRPC trait alias for `tower_service::Service`.
/// Mirrors `tonic::client::GrpcService<ReqBody>`.
pub trait GrpcService {
    /// Checks whether the underlying transport service is ready to accept a request.
    fn pollReady(): bool;

    /// Dispatches an `HttpRequestEnvelope` and returns an `HttpResponseEnvelope`.
    fn call(req: HttpRequestEnvelope): HttpResponseEnvelope;
}

/// Outcome of a unary gRPC client call (`Response` or `Status` error).
@[Clone, Debug]
pub struct UnaryCallResult {
    pub ok_response: Response?,
    pub err_status: Status?,

    /// Creates a successful unary call result.
    pub static fn ok(res: Response): UnaryCallResult {
        return UnaryCallResult { ok_response: res, err_status: null };
    }

    /// Creates a failed unary call result.
    pub static fn err(st: Status): UnaryCallResult {
        return UnaryCallResult { ok_response: null, err_status: st };
    }

    /// Returns true if the call succeeded.
    pub fn isOk(): bool {
        return _.ok_response != null && _.err_status == null;
    }
}

/// Outcome of a server-streaming or bidirectional-streaming gRPC client call.
@[Clone, Debug]
pub struct StreamingCallResult {
    pub metadata: MetadataMap,
    pub stream: Streaming?,
    pub err_status: Status?,

    /// Creates a successful streaming call result.
    pub static fn ok(md: MetadataMap, strm: Streaming): StreamingCallResult {
        return StreamingCallResult { metadata: md, stream: strm, err_status: null };
    }

    /// Creates a failed streaming call result.
    pub static fn err(st: Status): StreamingCallResult {
        return StreamingCallResult { metadata: MetadataMap.new(), stream: null, err_status: st };
    }

    /// Returns true if the streaming call was accepted.
    pub fn isOk(): bool {
        return _.stream != null && _.err_status == null;
    }
}

/// A gRPC client dispatcher (mirrors `tonic::client::Grpc<T>`).
///
/// Handles request header construction (`content-type`, `te: trailers`, `grpc-encoding`,
/// `grpc-accept-encoding`), message framing/compression, max message size enforcement,
/// and response status/trailer decoding for unary, client-streaming, server-streaming,
/// and bidirectional-streaming RPCs.
@[Clone, Debug]
pub struct GrpcClient {
    /// Optional origin URI prepended to outgoing request paths.
    pub origin_buf: [256]u8,
    pub origin_len: usize,
    /// Compression encoding to apply to outgoing request messages.
    pub send_compression_encoding: CompressionEncoding?,
    /// Compression encodings accepted from the server.
    pub accept_compression_encodings: EnabledCompressionEncodings,
    /// Maximum allowed decoded response message size (default 4 MiB).
    pub max_decoding_message_size: usize?,
    /// Maximum allowed encoded request message size (default unbounded).
    pub max_encoding_message_size: usize?,
    /// Whether the underlying channel/transport is ready.
    pub is_ready: bool,

    /// Creates a new `GrpcClient` with default settings.
    pub static fn new(): GrpcClient {
        const obuf: [256]u8 = [0; 256];
        return GrpcClient {
            origin_buf: obuf,
            origin_len: 0,
            send_compression_encoding: null,
            accept_compression_encodings: EnabledCompressionEncodings.new(),
            max_decoding_message_size: null,
            max_encoding_message_size: null,
            is_ready: true,
        };
    }

    /// Creates a new `GrpcClient` with a configured origin URI.
    pub static fn withOrigin(origin: string): GrpcClient {
        let client = GrpcClient.new();
        let lim = origin.len;
        if (lim > 256) {
            lim = 256;
        }
        let i: usize = 0;
        while (i < lim) {
            client.origin_buf[i] = origin[i];
            i += 1;
        }
        client.origin_len = lim;
        return client;
    }

    /// Enables compressing outgoing requests with `encoding`.
    pub fn sendCompressed(*_, encoding: CompressionEncoding) {
        _.send_compression_encoding = encoding;
    }

    /// Enables accepting compressed responses with `encoding`.
    pub fn acceptCompressed(*_, encoding: CompressionEncoding) {
        _.accept_compression_encodings.enable(encoding);
    }

    /// Limits the maximum size of a decoded response message in bytes.
    pub fn maxDecodingMessageSize(*_, limit: usize) {
        _.max_decoding_message_size = limit;
    }

    /// Limits the maximum size of an encoded request message in bytes.
    pub fn maxEncodingMessageSize(*_, limit: usize) {
        _.max_encoding_message_size = limit;
    }

    /// Checks if the inner transport service is ready to send a request.
    /// Returns `null` if ready, or `Status.unavailable` if not ready.
    pub fn ready(): Status? {
        if (!_.is_ready) {
            return Status.unavailable("Service was not ready");
        }
        return null;
    }

    /// Prepares an `HttpRequestEnvelope` for the given gRPC `path` and `Request`.
    pub fn prepareRequest(req: Request, path: string): HttpRequestEnvelope {
        const override_mode = if (req.isCompressionDisabled())
            SingleMessageCompressionOverride.Disable
        else
            SingleMessageCompressionOverride.Inherit;

        let encoder = EncodeBody.newClient(
            _.send_compression_encoding,
            override_mode,
            _.max_encoding_message_size,
        );
        * = encoder.pushMessage(req.getRef());

        let hdrs = req.intoHttpHeaders(SanitizeHeaders.Yes);
        if (enc := _.send_compression_encoding) {
            if (override_mode == SingleMessageCompressionOverride.Inherit && enc != CompressionEncoding.Identity) {
                * = hdrs.insert(GRPC_ENCODING_HEADER, enc.toMetadataValue());
            }
        }
        if (!_.accept_compression_encodings.isEmpty()) {
            let accept_buf: [64]u8 = [0; 64];
            const n = _.accept_compression_encodings.formatAcceptHeader(accept_buf[0..64]);
            if (n > 0) {
                * = hdrs.insert(GRPC_ACCEPT_ENCODING_HEADER, MetadataValue.fromRawUnchecked(accept_buf[0..n], false));
            }
        }

        let env = HttpRequestEnvelope.post(path, hdrs, req.extensions(), encoder.intoBody());
        if (_.origin_len > 0) {
            env.setOrigin(_.origin_buf[0.._.origin_len]);
        }
        return env;
    }

    /// Validates an incoming `HttpResponseEnvelope` and builds a `Streaming` decoder.
    pub fn createResponseStream(resp: HttpResponseEnvelope): StreamingCallResult {
        if (st := Status.fromHeaderMap(resp.headers)) {
            if (!st.isOk()) {
                return StreamingCallResult.err(st);
            }
        }
        if (resp.status_code != 200) {
            const st = inferGrpcStatus(resp.trailers, resp.status_code)
                ?? Status.unknown("Non-200 HTTP response without gRPC status");
            return StreamingCallResult.err(st);
        }
        const encoding = CompressionEncoding.fromEncodingHeader(resp.headers);
        if (enc := encoding) {
            if (!_.accept_compression_encodings.isEnabled(enc)) {
                return StreamingCallResult.err(
                    Status.unimplemented("Content is compressed with an unsupported encoding"),
                );
            }
        }
        let strm = Streaming.newResponse(resp.status_code, encoding, _.max_decoding_message_size);
        * = strm.feedBytes(resp.body.asBytes());
        if (resp.body.has_trailers) {
            strm.feedTrailers(resp.body.trailers);
        } else if (!resp.trailers.isEmpty()) {
            strm.feedTrailers(resp.trailers);
        } else {
            strm.markEof();
        }
        return StreamingCallResult.ok(resp.headers, strm);
    }

    /// Executes a unary RPC given a prepared `HttpResponseEnvelope` from the transport layer.
    pub fn decodeUnaryResponse(resp: HttpResponseEnvelope): UnaryCallResult {
        const stream_res = _.createResponseStream(resp);
        if (st := stream_res.err_status) {
            return UnaryCallResult.err(st);
        }
        let strm = stream_res.stream ?? return UnaryCallResult.err(Status.internal("Missing response stream"));
        const msg_res = strm.message();
        if (st := msg_res.err) {
            return UnaryCallResult.err(st);
        }
        if (payload := msg_res.payload()) {
            let out_md = stream_res.metadata.clone();
            if (tr := strm.trailers()) {
                if (st := Status.fromHeaderMap(tr)) {
                    if (!st.isOk()) {
                        return UnaryCallResult.err(st);
                    }
                }
                out_md.merge(tr);
            }
            return UnaryCallResult.ok(Response.fromParts(out_md, payload, resp.extensions));
        }
        return UnaryCallResult.err(Status.internal("Missing response message"));
    }

    /// Prepares a client-streaming `HttpRequestEnvelope` from multiple payload frames.
    pub fn prepareClientStreamingRequest(
        base_req: Request,
        frames: []const []const u8,
        path: string,
    ): HttpRequestEnvelope {
        const override_mode = if (base_req.isCompressionDisabled())
            SingleMessageCompressionOverride.Disable
        else
            SingleMessageCompressionOverride.Inherit;

        let encoder = EncodeBody.newClient(
            _.send_compression_encoding,
            override_mode,
            _.max_encoding_message_size,
        );
        let i: usize = 0;
        while (i < frames.len) {
            * = encoder.pushMessage(frames[i]);
            i += 1;
        }
        let hdrs = base_req.intoHttpHeaders(SanitizeHeaders.Yes);
        if (enc := _.send_compression_encoding) {
            if (override_mode == SingleMessageCompressionOverride.Inherit && enc != CompressionEncoding.Identity) {
                * = hdrs.insert(GRPC_ENCODING_HEADER, enc.toMetadataValue());
            }
        }
        let env = HttpRequestEnvelope.post(path, hdrs, base_req.extensions(), encoder.intoBody());
        if (_.origin_len > 0) {
            env.setOrigin(_.origin_buf[0.._.origin_len]);
        }
        return env;
    }
}

/// gRPC ServiceConfig retry policy for automatic client retries on transient status codes
/// (`Unavailable`, `ResourceExhausted`, `Aborted`, or custom retryable code mask).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RetryPolicy {
    /// Maximum total attempts including the initial attempt (must be >= 1).
    pub max_attempts: u32,
    /// Initial backoff delay in milliseconds.
    pub initial_backoff_ms: u64,
    /// Maximum backoff delay cap in milliseconds.
    pub max_backoff_ms: u64,
    /// Backoff multiplier scaled by 100 (e.g. `150` = 1.5x, `200` = 2.0x).
    pub backoff_multiplier_pct: u32,
    /// Bitmask of retryable gRPC status codes (bit `i` = `Code` `i`).
    pub retryable_codes_mask: u32,

    /// Creates a standard gRPC retry policy retrying `Unavailable` up to 3 attempts.
    pub static fn default(): RetryPolicy {
        return RetryPolicy {
            max_attempts: 3,
            initial_backoff_ms: 100,
            max_backoff_ms: 5000,
            backoff_multiplier_pct: 200,
            retryable_codes_mask: (1 << 14), // Code.Unavailable
        };
    }

    /// Marks `code` as retryable in this policy.
    pub fn allowRetryCode(*_, c: Code) {
        const bit: u5 = (c.asU8() & 31) as u5;
        _.retryable_codes_mask = _.retryable_codes_mask | ((1 as u32) << bit);
    }

    /// Returns true if `c` is retryable and `attempt < max_attempts`.
    pub fn shouldRetry(c: Code, attempt: u32): bool {
        if (attempt >= _.max_attempts) {
            return false;
        }
        const bit: u5 = (c.asU8() & 31) as u5;
        return (_.retryable_codes_mask & ((1 as u32) << bit)) != 0;
    }

    /// Computes the backoff delay in milliseconds before retry `attempt` (1-indexed).
    pub fn backoffForAttempt(attempt: u32): u64 {
        let delay = _.initial_backoff_ms;
        let i: u32 = 1;
        while (i < attempt && delay < _.max_backoff_ms) {
            delay = (delay * (_.backoff_multiplier_pct as u64)) / 100;
            i += 1;
        }
        if (delay > _.max_backoff_ms) {
            return _.max_backoff_ms;
        }
        return delay;
    }
}

/// Per-RPC client call context tracking attempt count, deadline, metadata, and byte counters.
@[Clone, Debug]
pub struct ClientCallContext {
    pub path_buf: [256]u8,
    pub path_len: usize,
    pub attempt: u32,
    pub deadline_micros: u64,
    pub request_headers: MetadataMap,
    pub response_headers: MetadataMap,
    pub response_trailers: MetadataMap,
    pub bytes_sent: u64,
    pub bytes_received: u64,
    pub cancelled: bool,

    /// Creates a new `ClientCallContext` for the given RPC path.
    pub static fn new(rpc_path: string, deadline_us: u64): ClientCallContext {
        let buf: [256]u8 = [0; 256];
        let lim = rpc_path.len;
        if (lim > 256) { lim = 256; }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = rpc_path[i];
            i += 1;
        }
        return ClientCallContext {
            path_buf: buf,
            path_len: lim,
            attempt: 1,
            deadline_micros: deadline_us,
            request_headers: MetadataMap.new(),
            response_headers: MetadataMap.new(),
            response_trailers: MetadataMap.new(),
            bytes_sent: 0,
            bytes_received: 0,
            cancelled: false,
        };
    }

    /// Returns the RPC path string.
    pub fn rpcPath(): string {
        return _.path_buf[0.._.path_len];
    }

    /// Cancels this in-flight client RPC call.
    pub fn cancel(*_) {
        _.cancelled = true;
    }

    /// Records an attempt increment during retry.
    pub fn nextAttempt(*_) {
        _.attempt += 1;
    }

    /// Records transmitted and received wire byte counts.
    pub fn recordTraffic(*_, sent: u64, recv: u64) {
        _.bytes_sent += sent;
        _.bytes_received += recv;
    }
}

/// Client-side bidirectional streaming session managing outbound `EncodeBody` and inbound `Streaming`.
@[Clone, Debug]
pub struct ClientBidiStream {
    pub outbound: EncodeBody,
    pub inbound: Streaming,
    pub send_closed: bool,
    pub frames_sent: u64,
    pub frames_received: u64,

    /// Creates a new `ClientBidiStream` with optional send/recv compression.
    pub static fn new(
        send_enc: CompressionEncoding?,
        recv_enc: CompressionEncoding?,
        max_send: usize?,
        max_recv: usize?,
    ): ClientBidiStream {
        return ClientBidiStream {
            outbound: EncodeBody.newClient(send_enc, SingleMessageCompressionOverride.Inherit, max_send),
            inbound: Streaming.newResponse(200, recv_enc, max_recv),
            send_closed: false,
            frames_sent: 0,
            frames_received: 0,
        };
    }

    /// Enqueues an outbound message payload frame onto the bidirectional stream.
    pub fn sendFrame(*_, payload: []const u8): Status? {
        if (_.send_closed) {
            return Status.failedPrecondition("Cannot send frame after half-close");
        }
        if (err := _.outbound.pushMessage(payload)) {
            return err;
        }
        _.frames_sent += 1;
        return null;
    }

    /// Half-closes the client send side of the bidirectional stream.
    pub fn closeSend(*_) {
        _.send_closed = true;
        _.outbound.finished = true;
    }

    /// Feeds raw server response bytes into the inbound decoder.
    pub fn feedServerBytes(*_, chunk: []const u8): bool {
        return _.inbound.feedBytes(chunk);
    }

    /// Feeds server trailers and marks end-of-stream.
    pub fn feedServerTrailers(*_, tr: MetadataMap) {
        _.inbound.feedTrailers(tr);
    }
}
