// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// Unified public exports for pure CP `tonic` gRPC over HTTP/2 framework
// (1:1 parity with crates.io/tonic 0.13.1: status, metadata, request/response,
// codec/compression/prost framing, client, server, service/interceptor/router,
// transport/channel/endpoint/server/TLS/timeout, macros & codegen).

const FEATURE_TRANSPORT: bool = true;
const FEATURE_SERVER: bool = true;
const FEATURE_CHANNEL: bool = true;
const FEATURE_ROUTER: bool = true;
const FEATURE_CODEGEN: bool = true;
const FEATURE_PROST: bool = true;
const FEATURE_GZIP: bool = true;
const FEATURE_DEFLATE: bool = true;
const FEATURE_ZSTD: bool = true;
const FEATURE_TLS_RING: bool = true;
const FEATURE_TLS_AWS_LC: bool = true;
const FEATURE_TLS_NATIVE_ROOTS: bool = true;
const FEATURE_TLS_WEBPKI_ROOTS: bool = true;

// ============================================================================
// 1. Metadata Subsystem (`tonic::metadata`)
// ============================================================================
export * from "./metadata_encoding.cp";
export * from "./metadata_value.cp";
export * from "./metadata_map.cp";

// ============================================================================
// 2. Status, Code, Extensions & Body (`tonic::{Status, Code, Extensions, GrpcMethod, body}`)
// ============================================================================
export * from "./status.cp";

// ============================================================================
// 3. Request & Response Envelopes (`tonic::{Request, Response, IntoRequest, IntoStreamingRequest}`)
// ============================================================================
export * from "./request_response.cp";

// ============================================================================
// 4. Codec, Compression & Length-Prefixed Framing (`tonic::codec`)
// ============================================================================
export * from "./codec_compression.cp";
export * from "./codec_framing.cp";

// ============================================================================
// 5. Generic Client, Server & Middleware Services (`tonic::{client, server, service}`)
// ============================================================================
export * from "./client.cp";
export * from "./server.cp";
export * from "./service.cp";

// ============================================================================
// 6. Transport Layer (`tonic::transport::{Error, Certificate, Identity, Endpoint, Channel, Server, ...}`)
// ============================================================================
export * from "./transport_error_tls.cp";
export * from "./transport_channel_service.cp";
export * from "./transport_channel.cp";
export * from "./transport_server.cp";

// ============================================================================
// 7. Macros & Codegen Support (`tonic::{include_proto!, include_file_descriptor_set!, codegen}`)
// ============================================================================
export * from "./macros_codegen.cp";

// ============================================================================
// 8. Legacy Backward-Compatible Thin Wrappers (original `@cap/grpc-frame` API)
// ============================================================================
import { Code } from "./status.cp";
import {
    GRPC_FRAME_INCOMPLETE,
    GRPC_FRAME_INVALID,
    GRPC_FRAME_OK,
    GrpcFrameHeader,
    decodeGrpcFrameHeader,
    encodeGrpcFrame,
} from "./codec_framing.cp";
import {
    formatGrpcTimeoutMillis,
    tryParseGrpcTimeoutMicros,
} from "./transport_channel_service.cp";

/// Canonical gRPC status code `OK` (0).
pub const STATUS_OK: u8 = 0;
/// Canonical gRPC status code `CANCELLED` (1).
pub const STATUS_CANCELLED: u8 = 1;
/// Canonical gRPC status code `UNKNOWN` (2).
pub const STATUS_UNKNOWN: u8 = 2;
/// Canonical gRPC status code `INVALID_ARGUMENT` (3).
pub const STATUS_INVALID_ARGUMENT: u8 = 3;
/// Canonical gRPC status code `DEADLINE_EXCEEDED` (4).
pub const STATUS_DEADLINE_EXCEEDED: u8 = 4;
/// Canonical gRPC status code `NOT_FOUND` (5).
pub const STATUS_NOT_FOUND: u8 = 5;
/// Canonical gRPC status code `ALREADY_EXISTS` (6).
pub const STATUS_ALREADY_EXISTS: u8 = 6;
/// Canonical gRPC status code `PERMISSION_DENIED` (7).
pub const STATUS_PERMISSION_DENIED: u8 = 7;
/// Canonical gRPC status code `RESOURCE_EXHAUSTED` (8).
pub const STATUS_RESOURCE_EXHAUSTED: u8 = 8;
/// Canonical gRPC status code `FAILED_PRECONDITION` (9).
pub const STATUS_FAILED_PRECONDITION: u8 = 9;
/// Canonical gRPC status code `ABORTED` (10).
pub const STATUS_ABORTED: u8 = 10;
/// Canonical gRPC status code `OUT_OF_RANGE` (11).
pub const STATUS_OUT_OF_RANGE: u8 = 11;
/// Canonical gRPC status code `UNIMPLEMENTED` (12).
pub const STATUS_UNIMPLEMENTED: u8 = 12;
/// Canonical gRPC status code `INTERNAL` (13).
pub const STATUS_INTERNAL: u8 = 13;
/// Canonical gRPC status code `UNAVAILABLE` (14).
pub const STATUS_UNAVAILABLE: u8 = 14;
/// Canonical gRPC status code `DATA_LOSS` (15).
pub const STATUS_DATA_LOSS: u8 = 15;
/// Canonical gRPC status code `UNAUTHENTICATED` (16).
pub const STATUS_UNAUTHENTICATED: u8 = 16;

/// Legacy frame decode result: complete frame available (`0`).
pub const GRPC_OK: i32 = GRPC_FRAME_OK;
/// Legacy frame decode result: more bytes needed (`1`).
pub const GRPC_INCOMPLETE: i32 = GRPC_FRAME_INCOMPLETE;
/// Legacy frame decode result: illegal compression flag (`-1`).
pub const GRPC_INVALID: i32 = GRPC_FRAME_INVALID;

/// Legacy wrapper: returns the canonical gRPC status name for codes `0..16`, or `""` for unknown codes.
pub fn statusName(code: u8): string {
    if (code > 16) {
        return "";
    }
    return Code.fromI32(code as i32).canonicalName();
}

/// Legacy wrapper: returns true if the gRPC status code is conventionally safe to retry
/// (`UNAVAILABLE`, `RESOURCE_EXHAUSTED`, or `ABORTED`).
pub fn isRetryableStatus(code: u8): bool {
    if (code > 16) {
        return false;
    }
    return Code.fromI32(code as i32).isRetryable();
}

/// Legacy wrapper: encodes a gRPC Length-Prefixed Message into `out`.
pub fn encodeFrame(compressed: bool, payload: []const u8, out: []u8): usize {
    return encodeGrpcFrame(compressed, payload, out);
}

/// Legacy wrapper: decodes a 5-byte gRPC Length-Prefixed Message header into `out`.
pub fn decodeHeader(data: []const u8, out: *GrpcFrameHeader): i32 {
    return decodeGrpcFrameHeader(data, out);
}

/// Legacy wrapper: parses a `grpc-timeout` header into microseconds (`-1` on error).
pub fn parseTimeoutMicros(header: string): i64 {
    return tryParseGrpcTimeoutMicros(header);
}

/// Legacy wrapper: formats a timeout in milliseconds into a valid `grpc-timeout` header.
pub fn formatTimeoutMillis(ms: u64, out: []u8): usize {
    return formatGrpcTimeoutMillis(ms, out);
}
