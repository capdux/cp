// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// Generic gRPC Server (`tonic::server::Grpc`), UnaryService, ServerStreamingService,
// ClientStreamingService, StreamingService, NamedService, and `TryStatus` macro.

import {
    GRPC_CONTENT_TYPE,
    bytesEqual,
    bytesEqualIgnoreAsciiCase,
} from "./metadata_encoding.cp";
import { MetadataValue } from "./metadata_value.cp";
import { MetadataMap } from "./metadata_map.cp";
import { Body, Code, Extensions, Status } from "./status.cp";
import { Request, Response } from "./request_response.cp";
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
import {
    HttpRequestEnvelope,
    HttpResponseEnvelope,
} from "./client.cp";

const FEATURE_SERVER: bool = true;
const FEATURE_GZIP: bool = true;
const FEATURE_DEFLATE: bool = true;
const FEATURE_ZSTD: bool = true;
const FEATURE_PROST: bool = true;

/// AST macro migrated from Rust `tonic::server::grpc::t!`.
/// Generates an early-return helper method that converts a `Status` error into an HTTP gRPC response.
macro TryStatus(target) {
    pub fn statusToHttp(st: Status): HttpResponseEnvelope {
        return HttpResponseEnvelope.fromStatus(st);
    }
}

/// A trait to provide a static reference to the service's name.
/// This is used for routing service's within the router.
/// Mirrors `tonic::server::NamedService`.
pub trait NamedService {
    /// Returns the fully-qualified gRPC service name (e.g. `"helloworld.Greeter"`).
    fn serviceName(): string;
}

/// A specialization of tower_service::Service for unary RPCs.
/// Mirrors `tonic::server::UnaryService<R>`.
pub trait UnaryService {
    /// Processes a single unary gRPC `Request` and returns a `Response` or `Status` error.
    fn callUnary(req: Request): UnaryServiceOutcome;
}

/// A specialization of tower_service::Service for server-streaming RPCs.
/// Mirrors `tonic::server::ServerStreamingService<R>`.
pub trait ServerStreamingService {
    /// Processes a single gRPC `Request` and returns a stream of response frames.
    fn callServerStreaming(req: Request): ServerStreamOutcome;
}

/// A specialization of tower_service::Service for client-streaming RPCs.
/// Mirrors `tonic::server::ClientStreamingService<R>`.
pub trait ClientStreamingService {
    /// Processes a `Streaming` sequence of client messages and returns a single `Response`.
    fn callClientStreaming(req_headers: MetadataMap, stream: *Streaming): UnaryServiceOutcome;
}

/// A specialization of tower_service::Service for bidirectional streaming RPCs.
/// Mirrors `tonic::server::StreamingService<R>`.
pub trait StreamingService {
    /// Processes a `Streaming` sequence of client messages and returns a stream of response frames.
    fn callBidiStreaming(req_headers: MetadataMap, stream: *Streaming): ServerStreamOutcome;
}

/// Result returned by a unary or client-streaming server handler.
@[Clone, Debug]
pub struct UnaryServiceOutcome {
    pub response: Response?,
    pub status: Status?,

    /// Creates a successful outcome carrying `res`.
    pub static fn ok(res: Response): UnaryServiceOutcome {
        return UnaryServiceOutcome { response: res, status: null };
    }

    /// Creates a failed outcome carrying `st`.
    pub static fn err(st: Status): UnaryServiceOutcome {
        return UnaryServiceOutcome { response: null, status: st };
    }
}

/// Result returned by a server-streaming or bidirectional-streaming server handler.
@[Clone, Debug]
pub struct ServerStreamOutcome {
    pub metadata: MetadataMap,
    pub frames: [8]Response,
    pub frame_count: usize,
    pub status: Status?,

    /// Creates an empty successful stream outcome.
    pub static fn ok(md: MetadataMap): ServerStreamOutcome {
        const empty: [0]u8 = [];
        let arr: [8]Response = [Response.new(empty[0..0]); 8];
        return ServerStreamOutcome {
            metadata: md,
            frames: arr,
            frame_count: 0,
            status: null,
        };
    }

    /// Creates a failed stream outcome carrying `st`.
    pub static fn err(st: Status): ServerStreamOutcome {
        const empty: [0]u8 = [];
        let arr: [8]Response = [Response.new(empty[0..0]); 8];
        return ServerStreamOutcome {
            metadata: MetadataMap.new(),
            frames: arr,
            frame_count: 0,
            status: st,
        };
    }

    /// Appends a response frame to the stream outcome (up to 8 inline frames).
    pub fn pushFrame(*_, res: Response): bool {
        if (_.frame_count >= 8) {
            return false;
        }
        _.frames[_.frame_count] = res;
        _.frame_count += 1;
        return true;
    }
}

/// Validates that an incoming HTTP `content-type` header starts with `"application/grpc"`.
pub fn isValidGrpcContentType(headers: MetadataMap): bool {
    const val = headers.get("content-type") ?? return false;
    const s = val.toStr() ?? return false;
    if (s.len < GRPC_CONTENT_TYPE.len) {
        return false;
    }
    if (!bytesEqualIgnoreAsciiCase(s[0..GRPC_CONTENT_TYPE.len], GRPC_CONTENT_TYPE)) {
        return false;
    }
    if (s.len == GRPC_CONTENT_TYPE.len) {
        return true;
    }
    const next_ch = s[GRPC_CONTENT_TYPE.len];
    return next_ch == 43 || next_ch == 59; // '+' or ';'
}

/// Negotiates the response `CompressionEncoding` based on the client's `grpc-accept-encoding`
/// header and the server's enabled `send_compression_encodings`.
pub fn selectServerResponseEncoding(
    req_headers: MetadataMap,
    send_enabled: EnabledCompressionEncodings,
): CompressionEncoding? {
    if (send_enabled.isEmpty()) {
        return null;
    }
    const hdr = req_headers.get(GRPC_ACCEPT_ENCODING_HEADER) ?? return null;
    const s = hdr.toStr() ?? return null;
    const client_accepts = EnabledCompressionEncodings.fromAcceptHeader(s);
    if (send_enabled.isEnabled(CompressionEncoding.Zstd) && client_accepts.isEnabled(CompressionEncoding.Zstd)) {
        return CompressionEncoding.Zstd;
    }
    if (send_enabled.isEnabled(CompressionEncoding.Gzip) && client_accepts.isEnabled(CompressionEncoding.Gzip)) {
        return CompressionEncoding.Gzip;
    }
    if (send_enabled.isEnabled(CompressionEncoding.Deflate) && client_accepts.isEnabled(CompressionEncoding.Deflate)) {
        return CompressionEncoding.Deflate;
    }
    return null;
}

/// A gRPC Server handler (mirrors `tonic::server::Grpc<T>`).
///
/// Wraps a codec configuration and handles inbound unary, client-streaming,
/// server-streaming, and bidirectional-streaming requests over HTTP/2 envelopes.
@[Clone, Debug]
pub struct GrpcServer {
    /// Compression encodings the server accepts for inbound requests.
    pub accept_compression_encodings: EnabledCompressionEncodings,
    /// Compression encodings the server may use for outbound responses.
    pub send_compression_encodings: EnabledCompressionEncodings,
    /// Maximum allowed decoded request message size in bytes.
    pub max_decoding_message_size: usize?,
    /// Maximum allowed encoded response message size in bytes.
    pub max_encoding_message_size: usize?,

    /// Creates a new `GrpcServer` with default settings.
    pub static fn new(): GrpcServer {
        return GrpcServer {
            accept_compression_encodings: EnabledCompressionEncodings.new(),
            send_compression_encodings: EnabledCompressionEncodings.new(),
            max_decoding_message_size: null,
            max_encoding_message_size: null,
        };
    }

    /// Applies both accept and send compression configurations at once.
    pub fn applyCompressionConfig(
        *_,
        accept_encodings: EnabledCompressionEncodings,
        send_encodings: EnabledCompressionEncodings,
    ) {
        _.accept_compression_encodings = accept_encodings;
        _.send_compression_encodings = send_encodings;
    }

    /// Enables compressing outbound responses with `encoding`.
    pub fn sendCompressed(*_, encoding: CompressionEncoding) {
        _.send_compression_encodings.enable(encoding);
    }

    /// Enables decompressing inbound requests with `encoding`.
    pub fn acceptCompressed(*_, encoding: CompressionEncoding) {
        _.accept_compression_encodings.enable(encoding);
    }

    /// Limits the maximum size of a decoded inbound message in bytes.
    pub fn maxDecodingMessageSize(*_, limit: usize) {
        _.max_decoding_message_size = limit;
    }

    /// Limits the maximum size of an encoded outbound message in bytes.
    pub fn maxEncodingMessageSize(*_, limit: usize) {
        _.max_encoding_message_size = limit;
    }

    /// Validates incoming request headers and extracts the negotiated request `CompressionEncoding`.
    pub fn validateRequestEncoding(headers: MetadataMap): Status? {
        if (enc := CompressionEncoding.fromEncodingHeader(headers)) {
            if (!_.accept_compression_encodings.isEnabled(enc)) {
                return Status.unimplemented("Content is compressed with an unsupported encoding");
            }
        }
        return null;
    }

    /// Maps an inbound `HttpRequestEnvelope` into a `Streaming` request decoder.
    pub fn mapRequestStreaming(env: HttpRequestEnvelope): Streaming {
        const enc = CompressionEncoding.fromEncodingHeader(env.headers);
        let strm = Streaming.newRequest(enc, _.max_decoding_message_size);
        * = strm.feedBytes(env.body.asBytes());
        strm.markEof();
        return strm;
    }

    /// Maps an inbound `HttpRequestEnvelope` into a unary `Request` or returns a `Status` error.
    pub fn mapRequestUnary(env: HttpRequestEnvelope): UnaryRequestDecode {
        if (err := _.validateRequestEncoding(env.headers)) {
            return UnaryRequestDecode.err(err);
        }
        let strm = _.mapRequestStreaming(env);
        const msg_res = strm.message();
        if (st := msg_res.err) {
            return UnaryRequestDecode.err(st);
        }
        if (payload := msg_res.payload()) {
            const req = Request.fromHttp(env.headers, env.extensions, payload);
            return UnaryRequestDecode.ok(req);
        }
        return UnaryRequestDecode.err(Status.internal("Missing request message"));
    }

    /// Encodes a `UnaryServiceOutcome` into an `HttpResponseEnvelope` with proper gRPC headers,
    /// optional response compression, and `grpc-status: 0` trailers.
    pub fn mapResponseUnary(
        outcome: UnaryServiceOutcome,
        accept_encoding: CompressionEncoding?,
    ): HttpResponseEnvelope {
        if (st := outcome.status) {
            return HttpResponseEnvelope.fromStatus(st);
        }
        const res = outcome.response ?? return HttpResponseEnvelope.fromStatus(Status.internal("Missing response"));
        const override_mode = if (res.isCompressionDisabled())
            SingleMessageCompressionOverride.Disable
        else
            SingleMessageCompressionOverride.Inherit;

        let encoder = EncodeBody.newServer(
            accept_encoding,
            override_mode,
            _.max_encoding_message_size,
        );
        if (enc_err := encoder.pushMessage(res.getRef())) {
            return HttpResponseEnvelope.fromStatus(enc_err);
        }
        const trailers = encoder.finishWithStatus(Status.ok(""));

        let hdrs = res.intoHttpHeaders();
        if (enc := accept_encoding) {
            if (override_mode == SingleMessageCompressionOverride.Inherit && enc != CompressionEncoding.Identity) {
                * = hdrs.insert(GRPC_ENCODING_HEADER, enc.toMetadataValue());
            }
        }
        if (!_.accept_compression_encodings.isEmpty()) {
            let abuf: [64]u8 = [0; 64];
            const n = _.accept_compression_encodings.formatAcceptHeader(abuf[0..64]);
            if (n > 0) {
                * = hdrs.insert(GRPC_ACCEPT_ENCODING_HEADER, MetadataValue.fromRawUnchecked(abuf[0..n], false));
            }
        }
        let env = HttpResponseEnvelope.new(200, hdrs, encoder.intoBody());
        env.setTrailers(trailers);
        return env;
    }

    /// Encodes a `ServerStreamOutcome` (0..N response frames) into an `HttpResponseEnvelope`.
    pub fn mapResponseStream(
        outcome: ServerStreamOutcome,
        accept_encoding: CompressionEncoding?,
    ): HttpResponseEnvelope {
        if (st := outcome.status) {
            return HttpResponseEnvelope.fromStatus(st);
        }
        let encoder = EncodeBody.newServer(
            accept_encoding,
            SingleMessageCompressionOverride.Inherit,
            _.max_encoding_message_size,
        );
        let i: usize = 0;
        while (i < outcome.frame_count) {
            if (enc_err := encoder.pushMessage(outcome.frames[i].getRef())) {
                return HttpResponseEnvelope.fromStatus(enc_err);
            }
            i += 1;
        }
        const trailers = encoder.finishWithStatus(Status.ok(""));

        let hdrs = outcome.metadata.toSanitized();
        * = hdrs.insert("content-type", MetadataValue.fromRawUnchecked(GRPC_CONTENT_TYPE, false));
        if (enc := accept_encoding) {
            if (enc != CompressionEncoding.Identity) {
                * = hdrs.insert(GRPC_ENCODING_HEADER, enc.toMetadataValue());
            }
        }
        let env = HttpResponseEnvelope.new(200, hdrs, encoder.intoBody());
        env.setTrailers(trailers);
        return env;
    }

    /// Handles a unary gRPC request envelope by negotiating encoding, decoding the request,
    /// invoking the provided `handler` outcome, and encoding the HTTP/2 response envelope.
    pub fn handleUnaryOutcome(env: HttpRequestEnvelope, outcome: UnaryServiceOutcome): HttpResponseEnvelope {
        if (err := _.validateRequestEncoding(env.headers)) {
            return HttpResponseEnvelope.fromStatus(err);
        }
        const resp_enc = selectServerResponseEncoding(env.headers, _.send_compression_encodings);
        return _.mapResponseUnary(outcome, resp_enc);
    }

    /// Handles a server-streaming gRPC request envelope and encodes all frames + trailers.
    pub fn handleServerStreamOutcome(env: HttpRequestEnvelope, outcome: ServerStreamOutcome): HttpResponseEnvelope {
        if (err := _.validateRequestEncoding(env.headers)) {
            return HttpResponseEnvelope.fromStatus(err);
        }
        const resp_enc = selectServerResponseEncoding(env.headers, _.send_compression_encodings);
        return _.mapResponseStream(outcome, resp_enc);
    }
}

/// Decoded inbound unary request or gRPC `Status` error.
@[Clone, Debug]
pub struct UnaryRequestDecode {
    pub request: Request?,
    pub status: Status?,

    /// Creates a successful decode result.
    pub static fn ok(req: Request): UnaryRequestDecode {
        return UnaryRequestDecode { request: req, status: null };
    }

    /// Creates a failed decode result.
    pub static fn err(st: Status): UnaryRequestDecode {
        return UnaryRequestDecode { request: null, status: st };
    }
}

/// Per-RPC server call context storing peer metadata, staged response headers/trailers,
/// deadline budget, and cancellation state.
@[Clone, Debug]
pub struct ServerCallContext {
    pub path_buf: [256]u8,
    pub path_len: usize,
    pub request_headers: MetadataMap,
    pub initial_response_headers: MetadataMap,
    pub trailing_metadata: MetadataMap,
    pub deadline_micros: u64,
    pub cancelled: bool,
    pub response_compression_disabled: bool,

    /// Creates a new `ServerCallContext` from an inbound `HttpRequestEnvelope`.
    pub static fn fromEnvelope(env: HttpRequestEnvelope, deadline_us: u64): ServerCallContext {
        let buf: [256]u8 = [0; 256];
        const p = env.path();
        let lim = p.len;
        if (lim > 256) { lim = 256; }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = p[i];
            i += 1;
        }
        return ServerCallContext {
            path_buf: buf,
            path_len: lim,
            request_headers: env.headers,
            initial_response_headers: MetadataMap.new(),
            trailing_metadata: MetadataMap.new(),
            deadline_micros: deadline_us,
            cancelled: false,
            response_compression_disabled: false,
        };
    }

    /// Adds an initial response metadata header.
    pub fn addInitialHeader(*_, key: string, val: MetadataValue): bool {
        * = _.initial_response_headers.append(key, val);
        return true;
    }

    /// Adds a trailing metadata header to be sent with the final `grpc-status`.
    pub fn addTrailingMetadata(*_, key: string, val: MetadataValue): bool {
        * = _.trailing_metadata.append(key, val);
        return true;
    }

    /// Marks the server-side RPC context as cancelled (e.g. client `RST_STREAM`).
    pub fn markCancelled(*_) {
        _.cancelled = true;
    }

    /// Disables compression for this call's response frames.
    pub fn disableResponseCompression(*_) {
        _.response_compression_disabled = true;
    }

    /// Returns the inbound gRPC path string.
    pub fn rpcPath(): string {
        return _.path_buf[0.._.path_len];
    }
}

/// Standard gRPC Health Checking Protocol serving status (`grpc.health.v1.HealthCheckResponse.ServingStatus`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum ServingStatus {
    Unknown = 0,
    Serving = 1,
    NotServing = 2,
    ServiceUnknown = 3,
}

/// Entry mapping a service name to its current `ServingStatus`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct HealthServiceEntry {
    pub active: bool,
    pub name_buf: [128]u8,
    pub name_len: usize,
    pub status: ServingStatus,

    pub static fn empty(): HealthServiceEntry {
        const buf: [128]u8 = [0; 128];
        return HealthServiceEntry {
            active: false,
            name_buf: buf,
            name_len: 0,
            status: ServingStatus.Unknown,
        };
    }
}

/// Built-in gRPC Health Checking service (`grpc.health.v1.Health`) compatible with `tonic-health`.
@[Clone, Debug]
pub struct HealthReporter {
    pub entries: [32]HealthServiceEntry,
    pub count: usize,

    /// Creates a new `HealthReporter` with overall server status `""` set to `Serving`.
    pub static fn new(): HealthReporter {
        let arr: [32]HealthServiceEntry = [HealthServiceEntry.empty(); 32];
        let rep = HealthReporter { entries: arr, count: 0 };
        * = rep.setServiceStatus("", ServingStatus.Serving);
        return rep;
    }

    /// Updates the `ServingStatus` for `svc_name` (`""` represents the overall server health).
    pub fn setServiceStatus(*_, svc_name: string, st: ServingStatus): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].active && bytesEqual(_.entries[i].name_buf[0.._.entries[i].name_len], svc_name)) {
                _.entries[i].status = st;
                return true;
            }
            i += 1;
        }
        if (_.count >= 32) {
            return false;
        }
        let lim = svc_name.len;
        if (lim > 128) { lim = 128; }
        let j: usize = 0;
        while (j < lim) {
            _.entries[_.count].name_buf[j] = svc_name[j];
            j += 1;
        }
        _.entries[_.count].name_len = lim;
        _.entries[_.count].status = st;
        _.entries[_.count].active = true;
        _.count += 1;
        return true;
    }

    /// Marks `svc_name` as `Serving`.
    pub fn setServing(*_, svc_name: string): bool {
        return _.setServiceStatus(svc_name, ServingStatus.Serving);
    }

    /// Marks `svc_name` as `NotServing`.
    pub fn setNotServing(*_, svc_name: string): bool {
        return _.setServiceStatus(svc_name, ServingStatus.NotServing);
    }

    /// Queries the `ServingStatus` of `svc_name`, returning `ServiceUnknown` if unregistered.
    pub fn check(svc_name: string): ServingStatus {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].active && bytesEqual(_.entries[i].name_buf[0.._.entries[i].name_len], svc_name)) {
                return _.entries[i].status;
            }
            i += 1;
        }
        return ServingStatus.ServiceUnknown;
    }
}

impl NamedService for HealthReporter {
    fn serviceName(): string {
        return "grpc.health.v1.Health";
    }
}
