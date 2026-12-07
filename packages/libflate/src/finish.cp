// `Finish` and related completion wrapper types.
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/finish.rs`).

const std = @import("std");
import { FlateError, ByteWriter } from "./error.cp";

/// `Finish` represents an owned output `ByteWriter` paired with an optional
/// `FlateError` that may have occurred during `finish()`.
///
/// Logically equivalent to Rust's `Finish<W, io::Error>` (`Result<W, (W, E)>`):
/// even on error, the underlying writer/buffer is preserved and inspectable.
pub struct Finish {
    value: ByteWriter;
    err: FlateError;

    /// Makes a new `Finish` instance from an output writer and an error status.
    pub static fn new(value: ByteWriter, err: FlateError): Finish {
        return Finish {
            value: value,
            err: err,
        };
    }

    /// Creates a succeeded `Finish` wrapping `value`.
    pub static fn ok(value: ByteWriter): Finish {
        return Finish {
            value: value,
            err: FlateError.ok(),
        };
    }

    /// Creates a failed `Finish` preserving `value` alongside `err`.
    pub static fn fail(value: ByteWriter, err: FlateError): Finish {
        return Finish {
            value: value,
            err: err,
        };
    }

    /// Releases the underlying `ByteWriter` buffer.
    pub fn deinit(*_) {
        _.value.deinit();
    }

    /// Returns `true` if no error occurred during completion.
    pub fn isOk(): bool {
        return _.err.isOk();
    }

    /// Returns `true` if an error occurred during completion.
    pub fn isErr(): bool {
        return _.err.isErr();
    }

    /// Returns the recorded error status (`FlateError.ok()` on success).
    pub fn getError(): FlateError {
        return _.err;
    }

    /// Returns a read-only slice of the encoded bytes produced so far.
    pub fn asSlice(): []const u8 {
        return _.value.asSlice();
    }

    /// Unwraps and returns the inner `ByteWriter`, panicking if an error occurred.
    pub fn intoResult(*_): ByteWriter {
        if (_.err.isErr()) {
            @panic(_.err.message);
        }
        return _.value;
    }
}

/// Completion policy matching `AutoFinish` (checked / panic on error) vs
/// `AutoFinishUnchecked` (ignore completion error).
pub enum AutoFinishMode {
    /// Panics if completion returns an error (matches `AutoFinish`).
    Checked,
    /// Silently ignores completion errors (matches `AutoFinishUnchecked`).
    Unchecked,
}

/// Lightweight completion status for non-buffer `Complete` operations.
pub struct CompleteResult {
    err: FlateError;

    pub static fn ok(): CompleteResult {
        return CompleteResult { err: FlateError.ok() };
    }

    pub static fn fail(err: FlateError): CompleteResult {
        return CompleteResult { err: err };
    }

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn isErr(): bool {
        return _.err.isErr();
    }

    /// Applies `AutoFinishMode`: panics in `Checked` mode if `isErr()`, no-op in `Unchecked` mode.
    pub fn applyMode(mode: AutoFinishMode) {
        if (_.err.isErr() && @intFromEnum(mode) == @intFromEnum(AutoFinishMode.Checked)) {
            @panic(_.err.message);
        }
    }
}
