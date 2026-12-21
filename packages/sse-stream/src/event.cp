// SSE event block model (crates.io/sse-stream@0.3.0)
const std = @import("std");
import { EncodeError } from "./error";
import { encodeSse } from "./encode";

/// A raw SSE event block. Fields are not inherited from previous blocks.
///
/// Metadata-only blocks are returned too; this type does not implement the
/// browser EventSource connection or reconnection state machine.
pub struct Sse {
    /// Explicit event type. Must not contain CR/LF when encoded.
    pub event: ([]u8)?,
    /// Data joined with LF; `null` and an empty data field are distinct.
    pub data: ([]u8)?,
    /// Explicit id. Must not contain CR/LF/NULL when encoded.
    pub id: ([]u8)?,
    /// Explicit reconnection delay, in milliseconds.
    pub retry: u64?,

    /// Create an empty SSE event block.
    pub static fn default(): Sse {
        return Sse {
            event: null,
            data: null,
            id: null,
            retry: null,
        };
    }

    /// Release all owned field buffers allocated with `alloc`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.event != null) {
            unsafe { alloc.free(_.event.?); }
            _.event = null;
        }
        if (_.data != null) {
            unsafe { alloc.free(_.data.?); }
            _.data = null;
        }
        if (_.id != null) {
            unsafe { alloc.free(_.id.?); }
            _.id = null;
        }
        _.retry = null;
    }

    /// Deep-clone this SSE event block using `alloc`.
    pub fn clone(alloc: std.mem.Allocator) -> anyerror!Sse {
        let out = Sse.default();
        errdefer out.deinit(alloc);
        if (_.event != null) {
            out.event = try unsafe { alloc.dupe(u8, _.event.?) };
        }
        if (_.data != null) {
            out.data = try unsafe { alloc.dupe(u8, _.data.?) };
        }
        if (_.id != null) {
            out.id = try unsafe { alloc.dupe(u8, _.id.?) };
        }
        out.retry = _.retry;
        return out;
    }

    /// Whether the block contains an explicit event field (including an empty one).
    pub fn isEvent(): bool { return _.event != null; }

    /// Whether the block has no explicit event field.
    pub fn isMessage(): bool { return _.event == null; }

    /// Set the explicit event type (copies `value` into `alloc`).
    pub fn withEvent(*_, alloc: std.mem.Allocator, value: []const u8) -> anyerror!void {
        if (_.event != null) {
            unsafe { alloc.free(_.event.?); }
            _.event = null;
        }
        _.event = try unsafe { alloc.dupe(u8, value) };
    }

    /// Set the data payload (copies `value` into `alloc`).
    /// Encoding normalizes CRLF and CR to LF, preserving empty lines.
    pub fn withData(*_, alloc: std.mem.Allocator, value: []const u8) -> anyerror!void {
        if (_.data != null) {
            unsafe { alloc.free(_.data.?); }
            _.data = null;
        }
        _.data = try unsafe { alloc.dupe(u8, value) };
    }

    /// Set the explicit id (copies `value` into `alloc`).
    pub fn withId(*_, alloc: std.mem.Allocator, value: []const u8) -> anyerror!void {
        if (_.id != null) {
            unsafe { alloc.free(_.id.?); }
            _.id = null;
        }
        _.id = try unsafe { alloc.dupe(u8, value) };
    }

    /// Set the reconnection delay in milliseconds.
    pub fn withRetry(*_, retry_ms: u64) {
        _.retry = retry_ms;
    }

    /// Set the reconnection delay from a nanosecond duration (clamped to u64 ms).
    pub fn withRetryDurationNs(*_, duration_ns: u128) {
        const ms = duration_ns / 1_000_000;
        if (ms > @as(u128, std.math.maxInt(u64))) {
            _.retry = std.math.maxInt(u64);
        } else {
            _.retry = @intCast(ms);
        }
    }

    /// Encode this block into owned SSE wire bytes, normalizing data line endings to LF.
    pub fn encode(alloc: std.mem.Allocator) -> EncodeError![]u8 {
        return encodeSse(alloc, _);
    }

    /// Compare two SSE event blocks for structural equality.
    pub fn eql(other: *const Sse): bool {
        if (!optSliceEq(_.event, other.event)) return false;
        if (!optSliceEq(_.data, other.data)) return false;
        if (!optSliceEq(_.id, other.id)) return false;
        return _.retry == other.retry;
    }
}

fn optSliceEq(a: ([]u8)?, b: ([]u8)?): bool {
    if (a == null and b == null) return true;
    if (a == null or b == null) return false;
    return std.mem.eql(u8, a.?, b.?);
}
