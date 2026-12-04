// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// gRPC Status, Code (0..16), HTTP/2 & IO error mappings, GrpcMethod,
// Extensions, TimeoutExpired, ConnectError, and Body framing utilities.

import {
    GRPC_CONTENT_TYPE,
    MetadataKey,
    base64DecodeInto,
    base64EncodeNoPadInto,
    bytesEqual,
    percentDecodeInto,
    percentEncodeInto,
} from "./metadata_encoding.cp";
import { MetadataValue } from "./metadata_value.cp";
import { MetadataMap } from "./metadata_map.cp";

const FEATURE_TRANSPORT: bool = true;
const FEATURE_SERVER: bool = true;
const FEATURE_CHANNEL: bool = true;
const FEATURE_CODEGEN: bool = true;

/// Header name for gRPC status code (`grpc-status`).
pub const GRPC_STATUS_HEADER: string = "grpc-status";

/// Header name for percent-encoded gRPC error message (`grpc-message`).
pub const GRPC_MESSAGE_HEADER: string = "grpc-message";

/// Header name for Base64-encoded binary status details (`grpc-status-details-bin`).
pub const GRPC_STATUS_DETAILS_HEADER: string = "grpc-status-details-bin";

/// Maximum inline byte length for `Status.message`.
pub const MAX_STATUS_MESSAGE_LEN: usize = 512;

/// Maximum inline byte length for `Status.details`.
pub const MAX_STATUS_DETAILS_LEN: usize = 512;

/// gRPC status codes used by [`Status`].
///
/// These variants match the canonical gRPC status codes (`0..=16`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Code {
    /// The operation completed successfully (0).
    Ok = 0,
    /// The operation was cancelled (1).
    Cancelled = 1,
    /// Unknown error (2).
    Unknown = 2,
    /// Client specified an invalid argument (3).
    InvalidArgument = 3,
    /// Deadline expired before operation could complete (4).
    DeadlineExceeded = 4,
    /// Some requested entity was not found (5).
    NotFound = 5,
    /// Some entity that we attempted to create already exists (6).
    AlreadyExists = 6,
    /// The caller does not have permission to execute the specified operation (7).
    PermissionDenied = 7,
    /// Some resource has been exhausted (8).
    ResourceExhausted = 8,
    /// The system is not in a state required for the operation's execution (9).
    FailedPrecondition = 9,
    /// The operation was aborted (10).
    Aborted = 10,
    /// Operation was attempted past the valid range (11).
    OutOfRange = 11,
    /// Operation is not implemented or not supported (12).
    Unimplemented = 12,
    /// Internal error (13).
    Internal = 13,
    /// The service is currently unavailable (14).
    Unavailable = 14,
    /// Unrecoverable data loss or corruption (15).
    DataLoss = 15,
    /// The request does not have valid authentication credentials (16).
    Unauthenticated = 16,

    /// Get the `Code` that represents the integer `i`, or `Code.Unknown` if out of range.
    pub static fn fromI32(i: i32): Code {
        if (i == 0) { return Code.Ok; }
        if (i == 1) { return Code.Cancelled; }
        if (i == 2) { return Code.Unknown; }
        if (i == 3) { return Code.InvalidArgument; }
        if (i == 4) { return Code.DeadlineExceeded; }
        if (i == 5) { return Code.NotFound; }
        if (i == 6) { return Code.AlreadyExists; }
        if (i == 7) { return Code.PermissionDenied; }
        if (i == 8) { return Code.ResourceExhausted; }
        if (i == 9) { return Code.FailedPrecondition; }
        if (i == 10) { return Code.Aborted; }
        if (i == 11) { return Code.OutOfRange; }
        if (i == 12) { return Code.Unimplemented; }
        if (i == 13) { return Code.Internal; }
        if (i == 14) { return Code.Unavailable; }
        if (i == 15) { return Code.DataLoss; }
        if (i == 16) { return Code.Unauthenticated; }
        return Code.Unknown;
    }

    /// Converts the ASCII decimal byte representation of a `Code` (as stored in the
    /// `grpc-status` header) into a `Code`. Returns `Code.Unknown` if invalid.
    pub static fn fromBytes(bytes: []const u8): Code {
        if (bytes.len == 1) {
            const c = bytes[0];
            if (c == 48) { return Code.Ok; }
            if (c == 49) { return Code.Cancelled; }
            if (c == 50) { return Code.Unknown; }
            if (c == 51) { return Code.InvalidArgument; }
            if (c == 52) { return Code.DeadlineExceeded; }
            if (c == 53) { return Code.NotFound; }
            if (c == 54) { return Code.AlreadyExists; }
            if (c == 55) { return Code.PermissionDenied; }
            if (c == 56) { return Code.ResourceExhausted; }
            if (c == 57) { return Code.FailedPrecondition; }
            return Code.Unknown;
        }
        if (bytes.len == 2 && bytes[0] == 49) {
            const c = bytes[1];
            if (c == 48) { return Code.Aborted; }
            if (c == 49) { return Code.OutOfRange; }
            if (c == 50) { return Code.Unimplemented; }
            if (c == 51) { return Code.Internal; }
            if (c == 52) { return Code.Unavailable; }
            if (c == 53) { return Code.DataLoss; }
            if (c == 54) { return Code.Unauthenticated; }
            return Code.Unknown;
        }
        return Code.Unknown;
    }

    /// Maps an HTTP status code to a gRPC `Code` per the gRPC over HTTP/2 specification.
    pub static fn fromHttpStatus(http_status: u16): Code {
        if (http_status == 200) { return Code.Ok; }
        if (http_status == 400) { return Code.Internal; }
        if (http_status == 401) { return Code.Unauthenticated; }
        if (http_status == 403) { return Code.PermissionDenied; }
        if (http_status == 404) { return Code.Unimplemented; }
        if (http_status == 429 || http_status == 502 || http_status == 503 || http_status == 504) {
            return Code.Unavailable;
        }
        return Code.Unknown;
    }

    /// Returns the numeric integer value (`0..=16`) of this `Code`.
    pub fn asI32(): i32 {
        return _ as i32;
    }

    /// Returns the numeric `u8` value (`0..=16`) of this `Code`.
    pub fn asU8(): u8 {
        return _ as u8;
    }

    /// Returns the canonical uppercase gRPC status name (e.g. `"OK"`, `"UNAVAILABLE"`).
    pub fn canonicalName(): string {
        if (_ == Code.Ok) { return "OK"; }
        if (_ == Code.Cancelled) { return "CANCELLED"; }
        if (_ == Code.Unknown) { return "UNKNOWN"; }
        if (_ == Code.InvalidArgument) { return "INVALID_ARGUMENT"; }
        if (_ == Code.DeadlineExceeded) { return "DEADLINE_EXCEEDED"; }
        if (_ == Code.NotFound) { return "NOT_FOUND"; }
        if (_ == Code.AlreadyExists) { return "ALREADY_EXISTS"; }
        if (_ == Code.PermissionDenied) { return "PERMISSION_DENIED"; }
        if (_ == Code.ResourceExhausted) { return "RESOURCE_EXHAUSTED"; }
        if (_ == Code.FailedPrecondition) { return "FAILED_PRECONDITION"; }
        if (_ == Code.Aborted) { return "ABORTED"; }
        if (_ == Code.OutOfRange) { return "OUT_OF_RANGE"; }
        if (_ == Code.Unimplemented) { return "UNIMPLEMENTED"; }
        if (_ == Code.Internal) { return "INTERNAL"; }
        if (_ == Code.Unavailable) { return "UNAVAILABLE"; }
        if (_ == Code.DataLoss) { return "DATA_LOSS"; }
        if (_ == Code.Unauthenticated) { return "UNAUTHENTICATED"; }
        return "";
    }

    /// Returns the ASCII decimal header value string (e.g. `"0"`, `"14"`).
    pub fn asHeaderStr(): string {
        if (_ == Code.Ok) { return "0"; }
        if (_ == Code.Cancelled) { return "1"; }
        if (_ == Code.Unknown) { return "2"; }
        if (_ == Code.InvalidArgument) { return "3"; }
        if (_ == Code.DeadlineExceeded) { return "4"; }
        if (_ == Code.NotFound) { return "5"; }
        if (_ == Code.AlreadyExists) { return "6"; }
        if (_ == Code.PermissionDenied) { return "7"; }
        if (_ == Code.ResourceExhausted) { return "8"; }
        if (_ == Code.FailedPrecondition) { return "9"; }
        if (_ == Code.Aborted) { return "10"; }
        if (_ == Code.OutOfRange) { return "11"; }
        if (_ == Code.Unimplemented) { return "12"; }
        if (_ == Code.Internal) { return "13"; }
        if (_ == Code.Unavailable) { return "14"; }
        if (_ == Code.DataLoss) { return "15"; }
        if (_ == Code.Unauthenticated) { return "16"; }
        return "2";
    }

    /// Returns the human-readable description of this `Code`.
    pub fn description(): string {
        if (_ == Code.Ok) { return "The operation completed successfully"; }
        if (_ == Code.Cancelled) { return "The operation was cancelled"; }
        if (_ == Code.Unknown) { return "Unknown error"; }
        if (_ == Code.InvalidArgument) { return "Client specified an invalid argument"; }
        if (_ == Code.DeadlineExceeded) { return "Deadline expired before operation could complete"; }
        if (_ == Code.NotFound) { return "Some requested entity was not found"; }
        if (_ == Code.AlreadyExists) { return "Some entity that we attempted to create already exists"; }
        if (_ == Code.PermissionDenied) { return "The caller does not have permission to execute the specified operation"; }
        if (_ == Code.ResourceExhausted) { return "Some resource has been exhausted"; }
        if (_ == Code.FailedPrecondition) { return "The system is not in a state required for the operation's execution"; }
        if (_ == Code.Aborted) { return "The operation was aborted"; }
        if (_ == Code.OutOfRange) { return "Operation was attempted past the valid range"; }
        if (_ == Code.Unimplemented) { return "Operation is not implemented or not supported"; }
        if (_ == Code.Internal) { return "Internal error"; }
        if (_ == Code.Unavailable) { return "The service is currently unavailable"; }
        if (_ == Code.DataLoss) { return "Unrecoverable data loss or corruption"; }
        if (_ == Code.Unauthenticated) { return "The request does not have valid authentication credentials"; }
        return "Unknown error";
    }

    /// Returns true if this status code is conventionally safe to retry
    /// (`Unavailable`, `ResourceExhausted`, or `Aborted`).
    pub fn isRetryable(): bool {
        return _ == Code.Unavailable
            || _ == Code.ResourceExhausted
            || _ == Code.Aborted;
    }

    /// Converts this `Code` to a `MetadataValue` containing its decimal ASCII code.
    pub fn toMetadataValue(): MetadataValue {
        const s = _.asHeaderStr();
        return MetadataValue.fromRawUnchecked(s, false);
    }
}

/// HTTP/2 RST_STREAM / GOAWAY error reason codes (RFC 7540 Section 7).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum H2Reason {
    NoError = 0,
    ProtocolError = 1,
    InternalError = 2,
    FlowControlError = 3,
    SettingsTimeout = 4,
    StreamClosed = 5,
    FrameSizeError = 6,
    RefusedStream = 7,
    Cancel = 8,
    CompressionError = 9,
    ConnectError = 10,
    EnhanceYourCalm = 11,
    InadequateSecurity = 12,
    Http11Required = 13,

    /// Maps an HTTP/2 error reason to the corresponding gRPC `Code` per PROTOCOL-HTTP2.md.
    pub fn toGrpcCode(): Code {
        if (_ == H2Reason.NoError
            || _ == H2Reason.ProtocolError
            || _ == H2Reason.InternalError
            || _ == H2Reason.FlowControlError
            || _ == H2Reason.SettingsTimeout
            || _ == H2Reason.CompressionError
            || _ == H2Reason.ConnectError) {
            return Code.Internal;
        }
        if (_ == H2Reason.RefusedStream) { return Code.Unavailable; }
        if (_ == H2Reason.Cancel) { return Code.Cancelled; }
        if (_ == H2Reason.EnhanceYourCalm) { return Code.ResourceExhausted; }
        if (_ == H2Reason.InadequateSecurity) { return Code.PermissionDenied; }
        return Code.Unknown;
    }
}

/// OS I/O error kinds mapped to gRPC status codes (matching `From<std::io::Error> for Status`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum IoErrorKind {
    NotFound,
    PermissionDenied,
    ConnectionRefused,
    ConnectionReset,
    ConnectionAborted,
    NotConnected,
    AddrInUse,
    AddrNotAvailable,
    BrokenPipe,
    AlreadyExists,
    WouldBlock,
    InvalidInput,
    InvalidData,
    TimedOut,
    WriteZero,
    Interrupted,
    UnexpectedEof,
    Other,

    /// Maps an `IoErrorKind` to its canonical gRPC `Code`.
    pub fn toGrpcCode(): Code {
        if (_ == IoErrorKind.BrokenPipe
            || _ == IoErrorKind.WouldBlock
            || _ == IoErrorKind.WriteZero
            || _ == IoErrorKind.Interrupted) {
            return Code.Internal;
        }
        if (_ == IoErrorKind.ConnectionRefused
            || _ == IoErrorKind.ConnectionReset
            || _ == IoErrorKind.NotConnected
            || _ == IoErrorKind.AddrInUse
            || _ == IoErrorKind.AddrNotAvailable) {
            return Code.Unavailable;
        }
        if (_ == IoErrorKind.AlreadyExists) { return Code.AlreadyExists; }
        if (_ == IoErrorKind.ConnectionAborted) { return Code.Aborted; }
        if (_ == IoErrorKind.InvalidData) { return Code.DataLoss; }
        if (_ == IoErrorKind.InvalidInput) { return Code.InvalidArgument; }
        if (_ == IoErrorKind.NotFound) { return Code.NotFound; }
        if (_ == IoErrorKind.PermissionDenied) { return Code.PermissionDenied; }
        if (_ == IoErrorKind.TimedOut) { return Code.DeadlineExceeded; }
        if (_ == IoErrorKind.UnexpectedEof) { return Code.OutOfRange; }
        return Code.Unknown;
    }
}

/// Error returned if a request did not complete within the configured timeout.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct TimeoutExpired {
    pub elapsed_micros: u64,

    /// Creates a new `TimeoutExpired` error.
    pub static fn new(elapsed_micros: u64): TimeoutExpired {
        return TimeoutExpired { elapsed_micros: elapsed_micros };
    }

    /// Returns the canonical display message (`"Timeout expired"`).
    pub fn message(): string {
        return "Timeout expired";
    }
}

/// Wrapper type indicating that an error occurred during the connection process,
/// so that an appropriate `Code.Unavailable` gRPC `Status` can be inferred.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ConnectError {
    pub msg_buf: [256]u8,
    pub msg_len: usize,

    /// Creates a new `ConnectError` with a descriptive message.
    pub static fn new(msg: string): ConnectError {
        let buf: [256]u8 = [0; 256];
        let lim = msg.len;
        if (lim > 256) {
            lim = 256;
        }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = msg[i];
            i += 1;
        }
        return ConnectError { msg_buf: buf, msg_len: lim };
    }

    /// Returns the error description string.
    pub fn message(): string {
        return _.msg_buf[0.._.msg_len];
    }
}

/// A gRPC Method info extension storing the service and method names.
/// Mirrors `tonic::GrpcMethod`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct GrpcMethod {
    pub service_buf: [128]u8,
    pub service_len: usize,
    pub method_buf: [128]u8,
    pub method_len: usize,

    /// Creates a new `GrpcMethod` extension.
    pub static fn new(svc: string, mth: string): GrpcMethod {
        let sbuf: [128]u8 = [0; 128];
        let slim = svc.len;
        if (slim > 128) {
            slim = 128;
        }
        let i: usize = 0;
        while (i < slim) {
            sbuf[i] = svc[i];
            i += 1;
        }
        let mbuf: [128]u8 = [0; 128];
        let mlim = mth.len;
        if (mlim > 128) {
            mlim = 128;
        }
        let j: usize = 0;
        while (j < mlim) {
            mbuf[j] = mth[j];
            j += 1;
        }
        return GrpcMethod {
            service_buf: sbuf,
            service_len: slim,
            method_buf: mbuf,
            method_len: mlim,
        };
    }

    /// Returns the gRPC service name.
    pub fn service(): string {
        return _.service_buf[0.._.service_len];
    }

    /// Returns the gRPC method name.
    pub fn method(): string {
        return _.method_buf[0.._.method_len];
    }
}

/// Network endpoint address (IPv4/IPv6 text + port) stored inside `Extensions`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct NetSocketAddr {
    pub host_buf: [64]u8,
    pub host_len: usize,
    pub port: u16,
    pub is_ipv6: bool,

    /// Creates a new `NetSocketAddr`.
    pub static fn new(addr_host: string, port: u16, is_ipv6: bool): NetSocketAddr {
        let buf: [64]u8 = [0; 64];
        let lim = addr_host.len;
        if (lim > 64) {
            lim = 64;
        }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = addr_host[i];
            i += 1;
        }
        return NetSocketAddr {
            host_buf: buf,
            host_len: lim,
            port: port,
            is_ipv6: is_ipv6,
        };
    }

    /// Returns the host address string.
    pub fn host(): string {
        return _.host_buf[0.._.host_len];
    }
}

/// Type-erased HTTP/gRPC extension map carried by `Request` and `Response`.
/// Mirrors `http::Extensions` re-exported by `tonic::Extensions`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Extensions {
    pub has_grpc_method: bool,
    pub grpc_method: GrpcMethod,
    pub has_remote_addr: bool,
    pub remote_addr: NetSocketAddr,
    pub has_local_addr: bool,
    pub local_addr: NetSocketAddr,
    pub has_peer_cert_count: bool,
    pub peer_cert_count: usize,
    pub compression_disabled: bool,
    pub custom_tag: u64,

    /// Creates an empty `Extensions` container.
    pub static fn new(): Extensions {
        return Extensions {
            has_grpc_method: false,
            grpc_method: GrpcMethod.new("", ""),
            has_remote_addr: false,
            remote_addr: NetSocketAddr.new("", 0, false),
            has_local_addr: false,
            local_addr: NetSocketAddr.new("", 0, false),
            has_peer_cert_count: false,
            peer_cert_count: 0,
            compression_disabled: false,
            custom_tag: 0,
        };
    }

    /// Inserts a `GrpcMethod` extension.
    pub fn insertGrpcMethod(*_, m: GrpcMethod) {
        _.has_grpc_method = true;
        _.grpc_method = m;
    }

    /// Gets the `GrpcMethod` extension if present.
    pub fn getGrpcMethod(): GrpcMethod? {
        if (!_.has_grpc_method) {
            return null;
        }
        return _.grpc_method;
    }

    /// Inserts a remote `NetSocketAddr` extension.
    pub fn insertRemoteAddr(*_, addr: NetSocketAddr) {
        _.has_remote_addr = true;
        _.remote_addr = addr;
    }

    /// Gets the remote `NetSocketAddr` extension if present.
    pub fn getRemoteAddr(): NetSocketAddr? {
        if (!_.has_remote_addr) {
            return null;
        }
        return _.remote_addr;
    }

    /// Inserts a local `NetSocketAddr` extension.
    pub fn insertLocalAddr(*_, addr: NetSocketAddr) {
        _.has_local_addr = true;
        _.local_addr = addr;
    }

    /// Gets the local `NetSocketAddr` extension if present.
    pub fn getLocalAddr(): NetSocketAddr? {
        if (!_.has_local_addr) {
            return null;
        }
        return _.local_addr;
    }

    /// Clears all extensions.
    pub fn clear(*_) {
        _.has_grpc_method = false;
        _.has_remote_addr = false;
        _.has_local_addr = false;
        _.has_peer_cert_count = false;
        _.peer_cert_count = 0;
        _.compression_disabled = false;
        _.custom_tag = 0;
    }

    /// Returns true if no extensions are stored.
    pub fn isEmpty(): bool {
        return !_.has_grpc_method
            && !_.has_remote_addr
            && !_.has_local_addr
            && !_.has_peer_cert_count
            && !_.compression_disabled
            && _.custom_tag == 0;
    }
}

/// A gRPC status describing the result of an RPC call.
///
/// Values can be created using `Status.new(code, msg)` or one of the 17 specialized
/// constructors (`Status.ok`, `Status.notFound`, `Status.unavailable`, etc.).
@[Clone, Debug]
pub struct Status {
    /// The gRPC status code, found in the `grpc-status` header.
    pub status_code: Code,
    /// A relevant error message, found in the `grpc-message` header.
    pub msg_buf: [512]u8,
    pub msg_len: usize,
    /// Binary opaque details, found in the `grpc-status-details-bin` header.
    pub details_buf: [512]u8,
    pub details_len: usize,
    /// Custom metadata, found in the user-defined headers.
    pub meta: MetadataMap,
    /// Optional underlying source error message.
    pub has_source: bool,
    pub source_buf: [256]u8,
    pub source_len: usize,

    /// Creates a new `Status` with the associated code and message.
    pub static fn new(c: Code, msg: string): Status {
        let mbuf: [512]u8 = [0; 512];
        let mlim = msg.len;
        if (mlim > MAX_STATUS_MESSAGE_LEN) {
            mlim = MAX_STATUS_MESSAGE_LEN;
        }
        let i: usize = 0;
        while (i < mlim) {
            mbuf[i] = msg[i];
            i += 1;
        }
        const dbuf: [512]u8 = [0; 512];
        const sbuf: [256]u8 = [0; 256];
        return Status {
            status_code: c,
            msg_buf: mbuf,
            msg_len: mlim,
            details_buf: dbuf,
            details_len: 0,
            meta: MetadataMap.new(),
            has_source: false,
            source_buf: sbuf,
            source_len: 0,
        };
    }

    /// The operation completed successfully.
    pub static fn ok(msg: string): Status { return Status.new(Code.Ok, msg); }

    /// The operation was cancelled (typically by the caller).
    pub static fn cancelled(msg: string): Status { return Status.new(Code.Cancelled, msg); }

    /// Unknown error.
    pub static fn unknown(msg: string): Status { return Status.new(Code.Unknown, msg); }

    /// Client specified an invalid argument.
    pub static fn invalidArgument(msg: string): Status { return Status.new(Code.InvalidArgument, msg); }

    /// Deadline expired before operation could complete.
    pub static fn deadlineExceeded(msg: string): Status { return Status.new(Code.DeadlineExceeded, msg); }

    /// Some requested entity (e.g., file or directory) was not found.
    pub static fn notFound(msg: string): Status { return Status.new(Code.NotFound, msg); }

    /// Some entity that we attempted to create already exists.
    pub static fn alreadyExists(msg: string): Status { return Status.new(Code.AlreadyExists, msg); }

    /// The caller does not have permission to execute the specified operation.
    pub static fn permissionDenied(msg: string): Status { return Status.new(Code.PermissionDenied, msg); }

    /// Some resource has been exhausted (e.g., per-user quota or disk space).
    pub static fn resourceExhausted(msg: string): Status { return Status.new(Code.ResourceExhausted, msg); }

    /// Operation was rejected because the system is not in a required state.
    pub static fn failedPrecondition(msg: string): Status { return Status.new(Code.FailedPrecondition, msg); }

    /// The operation was aborted, typically due to a concurrency issue.
    pub static fn aborted(msg: string): Status { return Status.new(Code.Aborted, msg); }

    /// Operation was attempted past the valid range.
    pub static fn outOfRange(msg: string): Status { return Status.new(Code.OutOfRange, msg); }

    /// Operation is not implemented or not supported/enabled in this service.
    pub static fn unimplemented(msg: string): Status { return Status.new(Code.Unimplemented, msg); }

    /// Internal error.
    pub static fn internal(msg: string): Status { return Status.new(Code.Internal, msg); }

    /// The service is currently unavailable (transient, safe to retry with backoff).
    pub static fn unavailable(msg: string): Status { return Status.new(Code.Unavailable, msg); }

    /// Unrecoverable data loss or corruption.
    pub static fn dataLoss(msg: string): Status { return Status.new(Code.DataLoss, msg); }

    /// The request does not have valid authentication credentials.
    pub static fn unauthenticated(msg: string): Status { return Status.new(Code.Unauthenticated, msg); }

    /// Creates a new `Status` with the associated code, message, and binary details.
    pub static fn withDetails(c: Code, msg: string, det: []const u8): Status {
        return Status.withDetailsAndMetadata(c, msg, det, MetadataMap.new());
    }

    /// Creates a new `Status` with the associated code, message, and custom metadata.
    pub static fn withMetadata(c: Code, msg: string, md: MetadataMap): Status {
        const empty: [0]u8 = [];
        return Status.withDetailsAndMetadata(c, msg, empty[0..0], md);
    }

    /// Creates a new `Status` with code, message, binary details, and custom metadata.
    pub static fn withDetailsAndMetadata(c: Code, msg: string, det: []const u8, md: MetadataMap): Status {
        let st = Status.new(c, msg);
        let dlim = det.len;
        if (dlim > MAX_STATUS_DETAILS_LEN) {
            dlim = MAX_STATUS_DETAILS_LEN;
        }
        let i: usize = 0;
        while (i < dlim) {
            st.details_buf[i] = det[i];
            i += 1;
        }
        st.details_len = dlim;
        st.meta = md;
        return st;
    }

    /// Creates a `Status` from an HTTP/2 error reason.
    @cfg(FEATURE_SERVER)
    pub static fn fromH2Reason(reason: H2Reason): Status {
        return Status.new(reason.toGrpcCode(), "h2 protocol error");
    }

    /// Creates a `Status` from an OS `IoErrorKind`.
    pub static fn fromIoError(kind: IoErrorKind, msg: string): Status {
        return Status.new(kind.toGrpcCode(), msg);
    }

    /// Creates a `Status` from a `TimeoutExpired` error (`Code.Cancelled`).
    pub static fn fromTimeout(err: TimeoutExpired): Status {
        return Status.cancelled(err.message());
    }

    /// Creates a `Status` from a `ConnectError` (`Code.Unavailable`).
    pub static fn fromConnectError(err: ConnectError): Status {
        return Status.unavailable(err.message());
    }

    /// Extracts a `Status` from a `MetadataMap` representing HTTP/2 headers/trailers.
    /// Parses `grpc-status`, percent-decodes `grpc-message`, and Base64-decodes
    /// `grpc-status-details-bin`.
    pub static fn fromHeaderMap(headers: MetadataMap): Status? {
        const status_val = headers.get(GRPC_STATUS_HEADER) ?? return null;
        const c = Code.fromBytes(status_val.asBytes());

        let msg_buf: [512]u8 = [0; 512];
        let msg_len: usize = 0;
        if (msg_hdr := headers.get(GRPC_MESSAGE_HEADER)) {
            msg_len = percentDecodeInto(msg_hdr.asBytes(), msg_buf[0..512]);
        }

        let det_buf: [512]u8 = [0; 512];
        let det_len: usize = 0;
        if (det_hdr := headers.getBin(GRPC_STATUS_DETAILS_HEADER)) {
            const decoded = base64DecodeInto(det_hdr.asEncodedBytes(), det_buf[0..512]);
            if (decoded > 0) {
                det_len = decoded as usize;
            }
        }

        let other = headers.clone();
        * = other.remove(GRPC_STATUS_HEADER);
        * = other.remove(GRPC_MESSAGE_HEADER);
        * = other.removeBin(GRPC_STATUS_DETAILS_HEADER);

        const sbuf: [256]u8 = [0; 256];
        return Status {
            status_code: c,
            msg_buf: msg_buf,
            msg_len: msg_len,
            details_buf: det_buf,
            details_len: det_len,
            meta: other,
            has_source: false,
            source_buf: sbuf,
            source_len: 0,
        };
    }

    /// Gets the gRPC `Code` of this `Status`.
    pub fn code(): Code {
        return _.status_code;
    }

    /// Returns true if the status code is `Code.Ok`.
    pub fn isOk(): bool {
        return _.status_code == Code.Ok;
    }

    /// Gets the text error message of this `Status`.
    pub fn message(): string {
        return _.msg_buf[0.._.msg_len];
    }

    /// Gets the opaque binary error details of this `Status`.
    pub fn details(): []const u8 {
        return _.details_buf[0.._.details_len];
    }

    /// Gets a copy of the custom metadata.
    pub fn metadata(): MetadataMap {
        return _.meta;
    }

    /// Gets a mutable pointer to the custom metadata.
    pub fn metadataMut(*_): *MetadataMap {
        return &_.meta;
    }

    /// Sets the underlying source error description.
    pub fn setSource(*_, src: string) {
        let lim = src.len;
        if (lim > 256) {
            lim = 256;
        }
        let i: usize = 0;
        while (i < lim) {
            _.source_buf[i] = src[i];
            i += 1;
        }
        _.source_len = lim;
        _.has_source = true;
    }

    /// Returns the underlying source error description if present.
    pub fn source(): string? {
        if (!_.has_source) {
            return null;
        }
        return _.source_buf[0.._.source_len];
    }

    /// Converts this `Status` to an HTTP/2 error reason (`Cancel` or `InternalError`).
    @cfg(FEATURE_SERVER)
    pub fn toH2Reason(): H2Reason {
        if (_.status_code == Code.Cancelled) {
            return H2Reason.Cancel;
        }
        return H2Reason.InternalError;
    }

    /// Serializes this `Status` into HTTP/2 trailer headers inside `header_map`.
    /// Sanitizes user metadata, inserts `grpc-status`, percent-encodes `grpc-message`,
    /// and Base64-encodes `grpc-status-details-bin`.
    pub fn addHeader(header_map: *MetadataMap): bool {
        const sanitized = _.meta.toSanitized();
        header_map.merge(sanitized);

        * = header_map.insert(GRPC_STATUS_HEADER, _.status_code.toMetadataValue());

        if (_.msg_len > 0) {
            let enc: [1024]u8 = [0; 1024];
            const n = percentEncodeInto(_.msg_buf[0.._.msg_len], enc[0..1024]);
            if (n > 0) {
                const mv = MetadataValue.fromRawUnchecked(enc[0..n], false);
                * = header_map.insert(GRPC_MESSAGE_HEADER, mv);
            }
        }

        if (_.details_len > 0) {
            let b64: [1024]u8 = [0; 1024];
            const n = base64EncodeNoPadInto(_.details_buf[0.._.details_len], b64[0..1024]);
            if (n > 0) {
                const mv = MetadataValue.fromRawUnchecked(b64[0..n], true);
                * = header_map.insertBin(GRPC_STATUS_DETAILS_HEADER, mv);
            }
        }

        return true;
    }

    /// Serializes this `Status` into a fresh `MetadataMap` of gRPC headers/trailers.
    pub fn toHeaderMap(): MetadataMap {
        let out = MetadataMap.new();
        * = _.addHeader(&out);
        return out;
    }
}

/// Infers a gRPC `Status` from optional HTTP/2 trailers or falls back to the HTTP status code.
/// Returns `null` when the RPC succeeded (`Code.Ok` in trailers) or HTTP 200 without trailers.
pub fn inferGrpcStatus(trailers: MetadataMap?, http_status: u16): Status? {
    if (tr := trailers) {
        if (st := Status.fromHeaderMap(tr)) {
            if (st.code() == Code.Ok) {
                return null;
            }
            return st;
        }
    }
    if (http_status == 200) {
        return null;
    }
    const c = Code.fromHttpStatus(http_status);
    return Status.new(c, "grpc-status header missing, mapped from HTTP status code");
}

/// Body size hint matching `http_body::SizeHint`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct BodySizeHint {
    pub lower: u64,
    pub has_upper: bool,
    pub upper: u64,

    /// Creates a `BodySizeHint` with an exact byte size.
    pub static fn withExact(val: u64): BodySizeHint {
        return BodySizeHint { lower: val, has_upper: true, upper: val };
    }

    /// Creates an unbounded `BodySizeHint`.
    pub static fn unbounded(): BodySizeHint {
        return BodySizeHint { lower: 0, has_upper: false, upper: 0 };
    }

    /// Returns the exact size if `lower == upper`, else `null`.
    pub fn exact(): u64? {
        if (_.has_upper && _.lower == _.upper) {
            return _.lower;
        }
        return null;
    }
}

/// Discriminant for `Body` internal storage.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum BodyKind {
    Empty,
    Full,
    Stream,
}

/// A body type used in `tonic` for HTTP/2 gRPC payloads.
/// Mirrors `tonic::body::Body`.
@[Clone, Debug]
pub struct Body {
    pub kind: BodyKind,
    pub data_buf: [4096]u8,
    pub data_len: usize,
    pub trailers: MetadataMap,
    pub has_trailers: bool,
    pub end_stream: bool,

    /// Creates a new empty `Body`.
    pub static fn empty(): Body {
        const buf: [4096]u8 = [0; 4096];
        return Body {
            kind: BodyKind.Empty,
            data_buf: buf,
            data_len: 0,
            trailers: MetadataMap.new(),
            has_trailers: false,
            end_stream: true,
        };
    }

    /// Creates a new `Body` from raw payload bytes.
    pub static fn fromBytes(src: []const u8): Body {
        if (src.len == 0) {
            return Body.empty();
        }
        let buf: [4096]u8 = [0; 4096];
        let lim = src.len;
        if (lim > 4096) {
            lim = 4096;
        }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = src[i];
            i += 1;
        }
        return Body {
            kind: BodyKind.Full,
            data_buf: buf,
            data_len: lim,
            trailers: MetadataMap.new(),
            has_trailers: false,
            end_stream: false,
        };
    }

    /// Returns the payload bytes currently buffered in this `Body`.
    pub fn asBytes(): []const u8 {
        return _.data_buf[0.._.data_len];
    }

    /// Attaches HTTP/2 trailers to this `Body`.
    pub fn setTrailers(*_, tr: MetadataMap) {
        _.trailers = tr;
        _.has_trailers = true;
    }

    /// Returns true if the body has reached end-of-stream.
    pub fn isEndStream(): bool {
        return _.kind == BodyKind.Empty || _.end_stream;
    }

    /// Returns the size hint for this `Body`.
    pub fn sizeHint(): BodySizeHint {
        if (_.kind == BodyKind.Empty) {
            return BodySizeHint.withExact(0);
        }
        return BodySizeHint.withExact(_.data_len as u64);
    }
}
