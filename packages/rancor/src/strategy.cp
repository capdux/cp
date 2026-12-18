// Core rancor error strategies: Failure, Panic, Infallible, Source, Trace, Strategy, and Error
const std = @import("std");
import { BoxedError, ErrorNode } from "./boxed_error";

/// Default message for `NoneError` when unwrapping a `null` optional.
pub const NONE_ERROR_MESSAGE: []const u8 = "`Option` is `None`, expected `Some`";

/// Default message for `Failure` when no detailed error info is retained.
pub const FAILURE_MESSAGE: []const u8 = "failed without error information";

/// An error type representing a `null` optional converted via `OptionExt`.
pub struct NoneError {
    _marker: u8 = 0,

    pub static fn new(): NoneError {
        return NoneError { _marker: 0 };
    }

    pub fn message(): []const u8 {
        return NONE_ERROR_MESSAGE;
    }
}

/// A type that can never be produced (mirrors `core::convert::Infallible`).
/// Functions returning `Outcome(T, Infallible)` are guaranteed to succeed.
pub struct Infallible {
    _never: u0 = 0,

    /// Mark an `Infallible` branch as unreachable (mirrors `unreachable_checked`).
    pub fn intoUnreachable(): noreturn {
        unreachable;
    }

    pub fn trace(trace_text: []const u8): Infallible {
        * = trace_text;
        unreachable;
    }
}

/// Safe unreachable helper for `Never`-like error types (`Infallible` / `Panic`).
pub fn unreachableChecked(comptime T: type, val: T): noreturn {
    * = val;
    unreachable;
}

/// An error type that does not occupy any space, panicking immediately on creation.
/// Because panicking occurs immediately upon creation, no trace info is collected.
pub struct Panic {
    _never: u0 = 0,

    /// Immediately panic with the given error message (mirrors `Source::new for Panic`).
    pub static fn new(msg: []const u8): noreturn {
        @panic(msg);
    }

    pub fn trace(trace_text: []const u8): Panic {
        * = trace_text;
        unreachable;
    }

    pub fn message(): []const u8 {
        return "panic";
    }
}

/// An error type that only preserves success or failure, discarding all error details.
/// Zero-allocation, zero-overhead error strategy for hot paths.
pub struct Failure {
    _marker: u8 = 0,

    /// Construct a `Failure`, discarding the source message (mirrors `Source::new for Failure`).
    pub static fn new(msg: []const u8): Failure {
        * = msg;
        return Failure { _marker: 0 };
    }

    /// Construct a `Failure` from any error value.
    pub static fn fromAnyError(err_val: anyerror): Failure {
        * = err_val;
        return Failure { _marker: 0 };
    }

    /// Discard trace information and return `Failure` unchanged (mirrors `Trace::trace for Failure`).
    pub fn trace(trace_text: []const u8): Failure {
        * = trace_text;
        return _;
    }

    /// Standard display message for `Failure`.
    pub fn message(): []const u8 {
        return FAILURE_MESSAGE;
    }

    /// Equality check (all `Failure` values are equal).
    pub fn eql(other: Failure): bool {
        return _._marker == other._marker;
    }

    /// No-op deinit so `Failure` shares the same lifecycle API as `BoxedError`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
    }
}

/// Discriminant for dynamic `Source` / `Trace` strategy selection.
pub enum SourceKind {
    /// Zero-cost failure sentinel (discards messages and traces).
    Failure,
    /// Single-pointer heap-boxed error preserving full messages and trace chains.
    Boxed,
    /// Immediate panic on error creation.
    Panic,
}

/// General-purpose `rancor::Error` type.
/// Behaves like `BoxedError` when constructed with an allocator, or `Failure` in zero-cost mode.
pub const RancorError = union(enum) {
    boxed: BoxedError,
    failure: Failure,

    /// Create a detailed `RancorError` backed by `BoxedError`.
    pub static fn new(alloc: std.mem.Allocator, msg: []const u8): !RancorError {
        return RancorError { .boxed = try BoxedError.new(alloc, msg) };
    }

    /// Create a zero-cost `RancorError` backed by `Failure`.
    pub static fn newFailure(msg: []const u8): RancorError {
        return RancorError { .failure = Failure.new(msg) };
    }

    /// Attach a trace frame to this error.
    pub fn trace(alloc: std.mem.Allocator, trace_text: []const u8): !RancorError {
        return switch (_) {
            .boxed => |b| RancorError { .boxed = try b.trace(alloc, trace_text) },
            .failure => |f| RancorError { .failure = f.trace(trace_text) },
        };
    }

    /// Return the primary error message.
    pub fn message(): []const u8 {
        return switch (_) {
            .boxed => |b| b.message(),
            .failure => |f| f.message(),
        };
    }

    /// Return the immediate source node if boxed, or `null` for `Failure`.
    pub fn source(): (*const ErrorNode)? {
        return switch (_) {
            .boxed => |b| b.source(),
            .failure => null,
        };
    }

    /// Returns true if this error carries heap-allocated diagnostic details.
    pub fn isBoxed(): bool {
        return switch (_) {
            .boxed => true,
            .failure => false,
        };
    }

    /// Release resources if boxed; no-op for `Failure`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_) {
            .boxed => |*b| b.deinit(alloc),
            .failure => {},
        }
    }
};

/// Polymorphic `Trace` adapter for adding context to any rancor error type `E`.
pub fn Trace(comptime E: type): type {
    return struct {
        pub static fn addTrace(err_val: E, alloc: std.mem.Allocator, trace_text: []const u8): !E {
            if (E == Failure) {
                return err_val.trace(trace_text);
            } else if (E == BoxedError) {
                return err_val.trace(alloc, trace_text);
            } else if (E == RancorError) {
                return err_val.trace(alloc, trace_text);
            } else if (E == Infallible || E == Panic) {
                return err_val.trace(trace_text);
            } else {
                return err_val;
            }
        }
    };
}

/// Polymorphic `Source` constructor for creating any rancor error type `E` from a message.
pub fn Source(comptime E: type): type {
    return struct {
        pub static fn new(alloc: std.mem.Allocator, msg: []const u8): !E {
            if (E == Failure) {
                return Failure.new(msg);
            } else if (E == BoxedError) {
                return BoxedError.new(alloc, msg);
            } else if (E == RancorError) {
                return RancorError.new(alloc, msg);
            } else if (E == Panic) {
                Panic.new(msg);
            } else {
                @compileError("Unsupported rancor Source error type");
            }
        }

        pub static fn fromNone(alloc: std.mem.Allocator): !E {
            return @This().new(alloc, NONE_ERROR_MESSAGE);
        }
    };
}

/// Equips a type `T` with an associated error strategy `E` without changing its memory layout.
/// Mirrors `#[repr(transparent)] pub struct Strategy<T, E>` in Rust `rancor`.
pub fn Strategy(comptime T: type, comptime E: type): type {
    return struct {
        pub const ErrorType = E;
        pub const TargetType = T;

        inner: *T,

        /// Wrap a mutable pointer to `T` in a `Strategy(T, E)` view.
        pub static fn wrap(ptr: *T): @This() {
            return @This() { inner: ptr };
        }

        /// Read-only access to the underlying `T`.
        pub fn deref(): *const T {
            return _.inner;
        }

        /// Mutable access to the underlying `T`.
        pub fn derefMut(*_): *T {
            return _.inner;
        }

        /// Construct an error of this strategy's associated `ErrorType`.
        pub static fn makeError(alloc: std.mem.Allocator, msg: []const u8): !E {
            return Source(E).new(alloc, msg);
        }

        /// Attach a trace frame to an error of this strategy's associated `ErrorType`.
        pub static fn addTrace(err_val: E, alloc: std.mem.Allocator, trace_text: []const u8): !E {
            return Trace(E).addTrace(err_val, alloc, trace_text);
        }
    };
}
