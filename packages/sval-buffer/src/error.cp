// Error types for `sval-buffer` (`src/error.rs`).

const std = @import("std");

/// Classification of buffering errors matching `sval_buffer::ErrorKind`.
pub enum BufferErrorKind {
    /// Received an unexpected token type while buffering.
    Unsupported,
    /// The streamed value was invalid (e.g., mismatched container end or corrupt buffer).
    InvalidValue,
    /// Received a fragment call outside of an active text/binary container.
    OutsideContainer,
    /// Buffering required heap allocation in a no-alloc context.
    NoAlloc,
    /// Heap allocation failed.
    OutOfMemory,
}

/// An error encountered while buffering `sval` values or fragments.
pub struct BufferError {
    pub kind: BufferErrorKind,
    pub actual: []const u8,
    pub expected: []const u8,
    pub detail: []const u8,

    pub static fn unsupported(expected: []const u8, actual: []const u8): BufferError {
        return BufferError {
            kind: BufferErrorKind.Unsupported,
            actual: actual,
            expected: expected,
            detail: "",
        };
    }

    pub static fn invalidValue(reason: []const u8): BufferError {
        return BufferError {
            kind: BufferErrorKind.InvalidValue,
            actual: "",
            expected: "",
            detail: reason,
        };
    }

    pub static fn outsideContainer(method: []const u8): BufferError {
        return BufferError {
            kind: BufferErrorKind.OutsideContainer,
            actual: "",
            expected: "",
            detail: method,
        };
    }

    pub static fn noAlloc(method: []const u8): BufferError {
        return BufferError {
            kind: BufferErrorKind.NoAlloc,
            actual: "",
            expected: "",
            detail: method,
        };
    }

    pub static fn outOfMemory(): BufferError {
        return BufferError {
            kind: BufferErrorKind.OutOfMemory,
            actual: "",
            expected: "",
            detail: "out of memory",
        };
    }

    /// Formats a human-readable error message matching `sval_buffer::Error::fmt`.
    pub fn formatMessage(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_.kind) {
            BufferErrorKind.Unsupported => {
                try out.appendSlice(alloc, "unexpected ");
                try out.appendSlice(alloc, _.actual);
                try out.appendSlice(alloc, ", expected ");
                try out.appendSlice(alloc, _.expected);
            },
            BufferErrorKind.InvalidValue => {
                try out.appendSlice(alloc, "the value is invalid: ");
                try out.appendSlice(alloc, _.detail);
            },
            BufferErrorKind.OutsideContainer => {
                try out.appendSlice(alloc, "expected a fragment while buffering ");
                try out.appendSlice(alloc, _.detail);
            },
            BufferErrorKind.NoAlloc => {
                try out.appendSlice(alloc, "cannot allocate for ");
                try out.appendSlice(alloc, _.detail);
            },
            BufferErrorKind.OutOfMemory => {
                try out.appendSlice(alloc, "out of memory while buffering");
            },
        }
    }

    pub fn eql(other: BufferError): bool {
        return _.kind == other.kind &&
            std.mem.eql(u8, _.actual, other.actual) &&
            std.mem.eql(u8, _.expected, other.expected) &&
            std.mem.eql(u8, _.detail, other.detail);
    }
}
