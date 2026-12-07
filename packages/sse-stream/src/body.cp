// SSE HTTP body encoder with optional keep-alive support (crates.io/sse-stream@0.3.0)
const std = @import("std");
import { BodyError, bodyErrorFromEncode } from "./error";
import { Sse } from "./event";
import { encodeSse } from "./encode";
import { KeepAlive, KeepAliveStream } from "./keep_alive";

/// Poll result for `SseBody.pollFrame`.
pub enum PollFrame {
    /// No frame is currently available (input stream is pending and keep-alive not due).
    Pending,
    /// A frame of encoded SSE bytes is ready (caller owns the slice).
    Data: []u8,
    /// The body has ended normally.
    EndOfStream,
}

/// Encode queued SSE events as HTTP data frames, optionally emitting keep-alive frames.
///
/// Input and encoding errors are returned once as `BodyError`, then the
/// body ends without sending further events or keep-alives.
pub struct SseBody {
    queue: std.ArrayList(Sse),
    read_idx: usize,
    keep_alive: KeepAliveStream?,
    pending_error: BodyError?,
    input_closed: bool,
    finished: bool,

    /// Create a new `SseBody` without keep-alive.
    pub static fn init(): SseBody {
        return SseBody {
            queue: std.ArrayList(Sse).empty,
            read_idx: 0,
            keep_alive: null,
            pending_error: null,
            input_closed: false,
            finished: false,
        };
    }

    /// Create a new `SseBody` configured with a `KeepAlive` stream at `now_ms`.
    pub static fn initWithKeepAlive(keep_alive: KeepAlive, now_ms: u64): SseBody {
        return SseBody {
            queue: std.ArrayList(Sse).empty,
            read_idx: 0,
            keep_alive: KeepAliveStream.init(keep_alive, now_ms),
            pending_error: null,
            input_closed: false,
            finished: false,
        };
    }

    /// Release all queued events and keep-alive resources.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i = _.read_idx;
        while (i < _.queue.items.len) {
            _.queue.items[i].deinit(alloc);
            i += 1;
        }
        _.queue.deinit(alloc);
        if (_.keep_alive != null) {
            _.keep_alive.?.deinit(alloc);
            _.keep_alive = null;
        }
    }

    /// Whether a keep-alive timer is configured.
    pub fn hasKeepAlive(): bool {
        return _.keep_alive != null;
    }

    /// Whether the body has terminated.
    pub fn isEndStream(): bool {
        return _.finished;
    }

    /// Attach or replace the keep-alive configuration.
    pub fn withKeepAlive(*_, alloc: std.mem.Allocator, keep_alive: KeepAlive, now_ms: u64) {
        if (_.keep_alive != null) {
            _.keep_alive.?.deinit(alloc);
        }
        _.keep_alive = KeepAliveStream.init(keep_alive, now_ms);
    }

    /// Enqueue an `Sse` event to be encoded and emitted. Takes ownership of `event`.
    pub fn pushEvent(*_, alloc: std.mem.Allocator, event: Sse) -> anyerror!void {
        try _.queue.append(alloc, event);
    }

    /// Record an upstream stream error; it will be yielded once and terminate the body.
    pub fn pushStreamError(*_) {
        if (_.pending_error == null) {
            _.pending_error = BodyError.Stream;
        }
    }

    /// Mark the input event stream as closed (EOF).
    pub fn closeInput(*_) {
        _.input_closed = true;
    }

    /// Poll for the next encoded SSE data frame at timestamp `now_ms`.
    pub fn pollFrame(*_, alloc: std.mem.Allocator, now_ms: u64) -> BodyError!PollFrame {
        if (_.finished) {
            return PollFrame.EndOfStream;
        }

        if (_.read_idx < _.queue.items.len) {
            let ev = _.queue.items[_.read_idx];
            _.read_idx += 1;
            defer ev.deinit(alloc);

            const encoded = encodeSse(alloc, &ev) catch |e| {
                _.finished = true;
                return bodyErrorFromEncode(e);
            };
            if (_.keep_alive != null) {
                _.keep_alive.?.reset(now_ms);
            }
            return PollFrame { Data: encoded };
        }

        if (_.pending_error != null) {
            const perr = _.pending_error.?;
            _.pending_error = null;
            _.finished = true;
            return perr;
        }

        if (_.input_closed) {
            _.finished = true;
            return PollFrame.EndOfStream;
        }

        if (_.keep_alive != null) {
            const ka = _.keep_alive.?.pollEvent(alloc, now_ms) catch return BodyError.OutOfMemory;
            if (ka != null) {
                return PollFrame { Data: ka.? };
            }
        }
        return PollFrame.Pending;
    }
}
