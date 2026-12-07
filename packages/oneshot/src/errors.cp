// packages/oneshot/src/errors.cp
// Error types for oneshot channel send and receive operations matching crates.io/oneshot@0.2.1.

const std = @import("std");

/// Low-level Zig/CP error set for fallible channel operations.
pub const OneshotError = error{
    SendClosed,
    RecvClosed,
    Empty,
    Disconnected,
    Timeout,
    OutOfMemory,
    AlreadyConsumed,
    InvalidRawPointer,
};

/// An error returned when trying to send on a closed channel (`Sender.send`).
///
/// The unsent message is retained inside `SendError(T)` and can be recovered via
/// `intoInner()` or inspected via `asInner()`.
pub fn SendError(comptime T: type): type {
    return struct {
        const Self = @This();
        value: T,
        consumed: bool = false,

        /// Construct a `SendError` carrying the unsent `value`.
        pub static fn init(val: T): Self {
            return Self{
                .value = val,
                .consumed = false,
            };
        }

        /// Consume the error and return the unsent message (`SendError::into_inner`).
        pub fn intoInner(*_): T {
            _.consumed = true;
            return _.value;
        }

        /// Borrow a read-only pointer to the unsent message (`SendError::as_inner`).
        pub fn asInner(): *const T {
            return &_.value;
        }

        /// Borrow a mutable pointer to the unsent message.
        pub fn asInnerMut(*_): *T {
            return &_.value;
        }

        /// Return whether the inner value has already been moved out.
        pub fn isConsumed(): bool {
            return _.consumed;
        }

        /// Human-readable error message matching upstream `Display`.
        pub static fn message(): string {
            return "sending on a closed channel";
        }

        /// Diagnostic tag matching upstream `Debug`.
        pub static fn debugName(): string {
            return "SendError(_)";
        }
    };
}

/// Result union returned by `Sender.send` so callers can recover the rejected payload
/// without losing ownership.
pub fn SendResult(comptime T: type): type {
    return union(enum) {
        const Self = @This();
        ok: void,
        err: SendError(T),

        /// Return true if the message was delivered successfully.
        pub fn isOk(): bool {
            return switch (_) {
                .ok => true,
                .err => false,
            };
        }

        /// Return true if the receiver was already closed.
        pub fn isErr(): bool {
            return !_.isOk();
        }

        /// Unwrap the `SendError(T)` if sending failed, or null on success.
        pub fn unwrapErr(): SendError(T)? {
            return switch (_) {
                .ok => null,
                .err => |e| e,
            };
        }

        /// Extract the rejected value if sending failed, or null on success.
        pub fn intoErrValue(*_): T? {
            return switch (_) {
                .ok => null,
                .err => |*e| e.intoInner(),
            };
        }
    };
}

/// An error returned from blocking receive methods (`Receiver.recv`, `Receiver.recvRef`)
/// when the corresponding `Sender` was dropped without sending a message.
pub struct RecvError {
    _unused: u8 = 0,

    pub static fn init(): RecvError {
        return RecvError{};
    }

    /// Human-readable error description matching upstream `Display`.
    pub fn message(): string {
        return "receiving on a closed channel";
    }

    pub fn eql(other: RecvError): bool {
        * = other;
        return true;
    }
}

/// Result union returned by `Receiver.recv` and `Receiver.recvRef`.
pub fn RecvResult(comptime T: type): type {
    return union(enum) {
        const Self = @This();
        ok: T,
        err: RecvError,

        pub fn isOk(): bool {
            return switch (_) {
                .ok => true,
                .err => false,
            };
        }

        pub fn isErr(): bool {
            return !_.isOk();
        }

        pub fn unwrap(): T {
            return switch (_) {
                .ok => |v| v,
                .err => @panic("called RecvResult.unwrap() on an err value"),
            };
        }

        pub fn unwrapOr(fallback: T): T {
            return switch (_) {
                .ok => |v| v,
                .err => fallback,
            };
        }

        pub fn toOptional(): T? {
            return switch (_) {
                .ok => |v| v,
                .err => null,
            };
        }
    };
}

/// An error returned when failing to receive a message in the non-blocking `Receiver.tryRecv`.
pub enum TryRecvError {
    /// The channel is still open, but no message has been sent yet.
    Empty,

    /// The channel is closed: either the sender was dropped before sending, or the message
    /// has already been extracted.
    Disconnected,

    /// Human-readable description matching upstream `Display`.
    pub fn message(): string {
        return switch (_) {
            .Empty => "receiving on an empty channel",
            .Disconnected => "receiving on a closed channel",
        };
    }

    pub fn isEmpty(): bool {
        return _ == TryRecvError.Empty;
    }

    pub fn isDisconnected(): bool {
        return _ == TryRecvError.Disconnected;
    }
}

/// Result union returned by `Receiver.tryRecv`.
pub fn TryRecvResult(comptime T: type): type {
    return union(enum) {
        const Self = @This();
        ok: T,
        err: TryRecvError,

        pub fn isOk(): bool {
            return switch (_) {
                .ok => true,
                .err => false,
            };
        }

        pub fn isEmpty(): bool {
            return switch (_) {
                .ok => false,
                .err => |e| e == TryRecvError.Empty,
            };
        }

        pub fn isDisconnected(): bool {
            return switch (_) {
                .ok => false,
                .err => |e| e == TryRecvError.Disconnected,
            };
        }

        pub fn unwrap(): T {
            return switch (_) {
                .ok => |v| v,
                .err => @panic("called TryRecvResult.unwrap() on an err value"),
            };
        }

        pub fn unwrapOr(fallback: T): T {
            return switch (_) {
                .ok => |v| v,
                .err => fallback,
            };
        }
    };
}

/// An error returned when failing to receive a message within a timeout or deadline.
pub enum RecvTimeoutError {
    /// No message arrived before the timeout elapsed; the channel is still open.
    Timeout,

    /// The channel is closed and no message will arrive.
    Disconnected,

    /// Human-readable description matching upstream `Display`.
    pub fn message(): string {
        return switch (_) {
            .Timeout => "timed out waiting on channel",
            .Disconnected => "channel is empty and sending half is closed",
        };
    }

    pub fn isTimeout(): bool {
        return _ == RecvTimeoutError.Timeout;
    }

    pub fn isDisconnected(): bool {
        return _ == RecvTimeoutError.Disconnected;
    }
}

/// Result union returned by `Receiver.recvTimeout` and `Receiver.recvDeadline`.
pub fn RecvTimeoutResult(comptime T: type): type {
    return union(enum) {
        const Self = @This();
        ok: T,
        err: RecvTimeoutError,

        pub fn isOk(): bool {
            return switch (_) {
                .ok => true,
                .err => false,
            };
        }

        pub fn isTimeout(): bool {
            return switch (_) {
                .ok => false,
                .err => |e| e == RecvTimeoutError.Timeout,
            };
        }

        pub fn isDisconnected(): bool {
            return switch (_) {
                .ok => false,
                .err => |e| e == RecvTimeoutError.Disconnected,
            };
        }

        pub fn unwrap(): T {
            return switch (_) {
                .ok => |v| v,
                .err => @panic("called RecvTimeoutResult.unwrap() on an err value"),
            };
        }

        pub fn unwrapOr(fallback: T): T {
            return switch (_) {
                .ok => |v| v,
                .err => fallback,
            };
        }
    };
}

/// Poll outcome for non-blocking / async-style `AsyncReceiver.poll`.
pub fn PollResult(comptime T: type): type {
    return union(enum) {
        pending: void,
        ready: RecvResult(T),

        pub fn isPending(): bool {
            return switch (_) {
                .pending => true,
                .ready => false,
            };
        }

        pub fn isReady(): bool {
            return !_.isPending();
        }
    };
}
