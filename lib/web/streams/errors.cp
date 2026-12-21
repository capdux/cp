// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/errors.cp — Core Error Set, States, AbortSignal & Shared Types
// ============================================================================

const std = @import("std");

pub err StreamError {
    Locked,
    NotLocked,
    Closed,
    Errored,
    Aborted,
    InvalidHighWaterMark,
    InvalidChunkSize,
    InvalidByobBuffer,
    InvalidMinimumFill,
    InvalidAlignment,
    InvalidRespond,
    PartiallyFilledElement,
    NoByobRequest,
    InvalidState,
    Disturbed,
    OutOfMemory,
    CallbackError,
    SinkFailed,
    TransformFailed,
    SourceFailed,
    TypeError,
    DetachedBuffer,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ReadableState {
    Readable,
    Closed,
    Errored,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum WritableState {
    Writable,
    Erroring,
    Closed,
    Errored,
}

pub struct StreamReadResult {
    value: ([]u8)? = null,
    done: bool = false,
}

pub struct ByobReadResult {
    bytes_read: usize = 0,
    done: bool = false,
    filled_view: ([]u8)? = null,
}

/// WHATWG DOM AbortSignal minimal implementation for pipeTo / WritableStreamController integration.
pub struct AbortSignal {
    allocator: std.mem.Allocator? = null,
    aborted: bool = false,
    reason: ([]u8)? = null,

    static fn init(allocator: std.mem.Allocator): AbortSignal {
        return AbortSignal{
            allocator: allocator,
            aborted: false,
            reason: null,
        };
    }

    static fn abortedWith(allocator: std.mem.Allocator, reason: []const u8): AbortSignal {
        let sig = AbortSignal.init(allocator);
        sig.abort(reason);
        return sig;
    }

    fn deinit(*_) {
        if (buf := _.reason) {
            if (alloc := _.allocator) {
                unsafe {
                    alloc.free(buf);
                }
            }
            _.reason = null;
        }
    }

    fn isAborted(): bool {
        return _.aborted;
    }

    fn abortReason(): []const u8 {
        if (buf := _.reason) {
            return buf;
        }
        return if (_.aborted) "AbortError" else "";
    }

    fn abort(*_, reason: []const u8) {
        if (_.aborted) return;
        _.aborted = true;
        if (reason.len > 0) {
            if (alloc := _.allocator) {
                const copied = unsafe { alloc.dupe(u8, reason) } catch null;
                _.reason = copied;
            }
        }
    }
}

/// WHATWG DOM AbortController owning an AbortSignal.
pub struct AbortController {
    signal: AbortSignal = AbortSignal{},

    static fn init(allocator: std.mem.Allocator): AbortController {
        return AbortController{
            signal: AbortSignal.init(allocator),
        };
    }

    fn deinit(*_) {
        _.signal.deinit();
    }

    fn isAborted(): bool {
        return _.signal.isAborted();
    }

    fn abort(*_, reason: []const u8) {
        _.signal.abort(reason);
    }

    fn getSignal(*_): *AbortSignal! {
        unsafe {
            return (*_.signal) as *AbortSignal!;
        }
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PipeOptions {
    prevent_close: bool = false,
    prevent_abort: bool = false,
    prevent_cancel: bool = false,
    signal: (*AbortSignal!)? = null,

    static fn default(): PipeOptions {
        return PipeOptions{
            prevent_close: false,
            prevent_abort: false,
            prevent_cancel: false,
            signal: null,
        };
    }

    static fn withSignal(signal: *AbortSignal!): PipeOptions {
        return PipeOptions{
            prevent_close: false,
            prevent_abort: false,
            prevent_cancel: false,
            signal: signal,
        };
    }

    fn bits(): u8 {
        let b: u8 = 0;
        if (_.prevent_close) b |= 1;
        if (_.prevent_abort) b |= 2;
        if (_.prevent_cancel) b |= 4;
        return b;
    }

    static fn fromBits(raw_bits: u8): PipeOptions? {
        if ((raw_bits & ~u8(7)) != 0) return null;
        return PipeOptions{
            prevent_close: (raw_bits & 1) != 0,
            prevent_abort: (raw_bits & 2) != 0,
            prevent_cancel: (raw_bits & 4) != 0,
            signal: null,
        };
    }
}
