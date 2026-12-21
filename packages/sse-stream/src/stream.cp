// Streaming SSE decoder over byte chunks (crates.io/sse-stream@0.3.0)
const std = @import("std");
import { SseError } from "./error";
import { Sse } from "./event";
import { Parser, ByteCursor } from "./parser";

/// An SSE decoder over a sequence of byte chunks.
///
/// Input chunks may contain multiple events or fragments of an event.
/// Returns raw blocks, including metadata-only blocks, without inheriting
/// ids or retry values across blocks. Unknown fields are ignored by default;
/// `initStrict()` rejects them with `SseError.UnknownField`.
///
/// Any decoding error is returned once, then the stream ends. EOF discards
/// an incomplete final block and releases parser buffers.
pub struct SseByteStream {
    chunks: std.ArrayList([]u8),
    chunk_idx: usize,
    pending_pos: usize,
    parser: Parser,
    input_closed: bool,
    pending_body_err: bool,
    finished: bool,

    /// Create a new SSE byte stream decoder with default lenient field handling.
    pub static fn init(): SseByteStream {
        return SseByteStream {
            chunks: std.ArrayList([]u8).empty,
            chunk_idx: 0,
            pending_pos: 0,
            parser: Parser.init(),
            input_closed: false,
            pending_body_err: false,
            finished: false,
        };
    }

    /// Create a new SSE byte stream decoder that rejects unknown fields.
    pub static fn initStrict(): SseByteStream {
        return SseByteStream {
            chunks: std.ArrayList([]u8).empty,
            chunk_idx: 0,
            pending_pos: 0,
            parser: Parser.initStrict(),
            input_closed: false,
            pending_body_err: false,
            finished: false,
        };
    }

    /// Release all buffered chunks and parser state.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i = _.chunk_idx;
        while (i < _.chunks.items.len) {
            unsafe { alloc.free(_.chunks.items[i]); }
            i += 1;
        }
        _.chunks.deinit(alloc);
        _.parser.deinit(alloc);
        _.finished = true;
    }

    /// Push a chunk of incoming bytes into the decoder queue (copies `bytes`).
    pub fn pushChunk(*_, alloc: std.mem.Allocator, bytes: []const u8) -> anyerror!void {
        if (bytes.len == 0 or _.finished) return;
        const owned = try unsafe { alloc.dupe(u8, bytes) };
        try _.chunks.append(alloc, owned);
    }

    /// Signal an upstream transport/body error.
    pub fn pushBodyError(*_) {
        _.pending_body_err = true;
    }

    /// Signal EOF on the input byte stream.
    pub fn finishInput(*_) {
        _.input_closed = true;
    }

    /// Whether the stream has terminated (equivalent to `FusedStream::is_terminated`).
    pub fn isTerminated(): bool {
        return _.finished;
    }

    /// Pull the next decoded `Sse` event, or `null` if more input is needed or EOF reached.
    pub fn nextEvent(*_, alloc: std.mem.Allocator) -> SseError!Sse? {
        if (_.finished) {
            return null;
        }

        while (_.chunk_idx < _.chunks.items.len) {
            const buf = _.chunks.items[_.chunk_idx];
            let cursor = ByteCursor { buf: buf, pos: _.pending_pos };
            const ev = _.parser.parseBuf(alloc, &cursor) catch |e| {
                _.terminate(alloc);
                return e;
            };
            if (ev != null) {
                if (cursor.hasRemaining()) {
                    _.pending_pos = cursor.pos;
                } else {
                    unsafe { alloc.free(buf); }
                    _.chunk_idx += 1;
                    _.pending_pos = 0;
                }
                return ev.?;
            }
            unsafe { alloc.free(buf); }
            _.chunk_idx += 1;
            _.pending_pos = 0;
        }

        if (_.pending_body_err) {
            _.pending_body_err = false;
            _.terminate(alloc);
            return SseError.Body;
        }

        if (_.input_closed) {
            _.terminate(alloc);
            return null;
        }

        return null;
    }

    fn terminate(*_, alloc: std.mem.Allocator) {
        _.finished = true;
        let i = _.chunk_idx;
        while (i < _.chunks.items.len) {
            unsafe { alloc.free(_.chunks.items[i]); }
            i += 1;
        }
        _.chunks.clearRetainingCapacity();
        _.chunk_idx = 0;
        _.pending_pos = 0;
        _.parser.deinit(alloc);
    }
}

/// High-level SSE stream wrapper matching `SseStream<B>` in upstream `sse-stream`.
pub struct SseStream {
    inner: SseByteStream,

    pub static fn init(): SseStream {
        return SseStream { inner: SseByteStream.init() };
    }

    pub static fn initStrict(): SseStream {
        return SseStream { inner: SseByteStream.initStrict() };
    }

    pub static fn fromBytes(alloc: std.mem.Allocator, bytes: []const u8) -> anyerror!SseStream {
        let s = SseStream.init();
        errdefer s.deinit(alloc);
        try s.pushChunk(alloc, bytes);
        s.finishInput();
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    pub fn pushChunk(*_, alloc: std.mem.Allocator, bytes: []const u8) -> anyerror!void {
        return _.inner.pushChunk(alloc, bytes);
    }

    pub fn pushBodyError(*_) {
        _.inner.pushBodyError();
    }

    pub fn finishInput(*_) {
        _.inner.finishInput();
    }

    pub fn isTerminated(): bool {
        return _.inner.isTerminated();
    }

    pub fn nextEvent(*_, alloc: std.mem.Allocator) -> SseError!Sse? {
        return _.inner.nextEvent(alloc);
    }
}
