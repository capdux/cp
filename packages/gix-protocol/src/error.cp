// Protocol error types and semantic classifications for `gix-protocol`.
// Ported from `crates.io/gix-protocol@0.69.0`.

const std = @import("std");
import { ErrorClass, IoErrorKind, TransportError } from "gix-transport";

/// Discriminant for `ProtocolError`.
pub enum ProtocolErrorKind {
    None,
    Validation,
    Unsupported,
    Corruption,
    Transport,
    Io,
    OutOfMemory,
    UnexpectedEof,
    InvalidObjectId,
    UnknownLine,
    UnknownSection,
    InvalidRef,
    MissingMapping,
}

/// Unified error type for `gix-protocol` operations preserving `ErrorClass` and retryability.
pub struct ProtocolError {
    pub kind: ProtocolErrorKind = ProtocolErrorKind.None;
    pub err_class: ErrorClass = ErrorClass.None;
    pub io_kind: IoErrorKind = IoErrorKind.Other;
    pub message: []const u8 = "";
    pub detail: []const u8 = "";
    pub owned_detail: ([]u8)? = null;

    /// Construct a non-error sentinel.
    pub static fn ok(): ProtocolError {
        return ProtocolError {};
    }

    /// Return `true` if this represents no error.
    pub fn isOk(): bool {
        return _.kind == .None;
    }

    /// Construct a `Validation` error.
    pub static fn validation(msg: []const u8, detail: []const u8): ProtocolError {
        return ProtocolError {
            kind: ProtocolErrorKind.Validation,
            err_class: ErrorClass.Validation,
            message: msg,
            detail: detail,
        };
    }

    /// Construct an `Unsupported` error.
    pub static fn unsupported(msg: []const u8, detail: []const u8): ProtocolError {
        return ProtocolError {
            kind: ProtocolErrorKind.Unsupported,
            err_class: ErrorClass.Unsupported,
            message: msg,
            detail: detail,
        };
    }

    /// Construct a `Corruption` error.
    pub static fn corruption(msg: []const u8, detail: []const u8): ProtocolError {
        return ProtocolError {
            kind: ProtocolErrorKind.Corruption,
            err_class: ErrorClass.Corruption,
            message: msg,
            detail: detail,
        };
    }

    /// Construct an `InvalidObjectId` corruption error.
    pub static fn invalidObjectId(msg: []const u8): ProtocolError {
        return ProtocolError {
            kind: ProtocolErrorKind.InvalidObjectId,
            err_class: ErrorClass.Corruption,
            message: msg,
        };
    }

    /// Construct an `UnknownLine` corruption error.
    pub static fn unknownLine(detail: []const u8): ProtocolError {
        return ProtocolError {
            kind: ProtocolErrorKind.UnknownLine,
            err_class: ErrorClass.Corruption,
            message: "Encountered an unknown line prefix",
            detail: detail,
        };
    }

    /// Construct an `UnknownSection` corruption error for V2 fetch responses.
    pub static fn unknownSection(detail: []const u8): ProtocolError {
        return ProtocolError {
            kind: ProtocolErrorKind.UnknownSection,
            err_class: ErrorClass.Corruption,
            message: "Unknown or unsupported V2 fetch response section header",
            detail: detail,
        };
    }

    /// Construct an `UnexpectedEof` I/O error.
    pub static fn unexpectedEof(msg: []const u8): ProtocolError {
        return ProtocolError {
            kind: ProtocolErrorKind.UnexpectedEof,
            err_class: ErrorClass.Io,
            io_kind: IoErrorKind.UnexpectedEof,
            message: msg,
        };
    }

    /// Construct an `OutOfMemory` error.
    pub static fn outOfMemory(): ProtocolError {
        return ProtocolError {
            kind: ProtocolErrorKind.OutOfMemory,
            err_class: ErrorClass.ResourceExhausted,
            io_kind: IoErrorKind.OutOfMemory,
            message: "Out of memory",
        };
    }

    /// Wrap a `TransportError` while preserving its classification and I/O kind.
    pub static fn fromTransport(terr: TransportError): ProtocolError {
        return ProtocolError {
            kind: ProtocolErrorKind.Transport,
            err_class: terr.classification(),
            io_kind: terr.io_kind,
            message: terr.message,
            detail: terr.detail,
        };
    }

    /// Return `true` if classified as `Validation`.
    pub fn isValidation(): bool {
        return _.err_class == .Validation;
    }

    /// Return `true` if classified as `Unsupported`.
    pub fn isUnsupported(): bool {
        return _.err_class == .Unsupported;
    }

    /// Return `true` if classified as `Corruption`.
    pub fn isCorrupted(): bool {
        return _.err_class == .Corruption;
    }

    /// Conservative retry check.
    pub fn canRetry(): bool {
        return _.io_kind.canRetry();
    }

    /// Lenient retry check.
    pub fn canRetryLenient(): bool {
        return _.io_kind.canRetryLenient();
    }

    /// Free any owned detail slice.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (d := _.owned_detail) {
            unsafe { alloc.free(d); }
            _.owned_detail = null;
        }
    }
}

/// Unit result carrying either success or a `ProtocolError`.
pub struct ProtocolUnitResult {
    pub ok: bool = true;
    pub err: ProtocolError = ProtocolError {};

    /// Construct a successful result.
    pub static fn success(): ProtocolUnitResult {
        return ProtocolUnitResult { ok: true, err: ProtocolError.ok() };
    }

    /// Construct a failed result.
    pub static fn fail(err: ProtocolError): ProtocolUnitResult {
        return ProtocolUnitResult { ok: false, err: err };
    }

    /// Free owned error memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.err.deinit(alloc);
    }
}
