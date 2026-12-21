// Source: crates.io/eventsource-stream@0.2.3 (https://github.com/jpopesculian/eventsource-stream, MIT OR Apache-2.0) | Upstream LOC: 580 -> CP LOC: 600 (103.4%)
//
// Server-Sent Events (SSE) incremental parser and event stream.
const std = @import("std");
import {
    FieldPair,
    RawEventLine,
    ParsedLine,
    LineParseResult,
    parseLine,
    isLf,
    isCr,
    isSpace,
    isColon,
    isBom,
    isNameChar,
    isAnyChar,
} from "./parser.cp";
import { Utf8Stream, Utf8StreamError } from "./utf8_stream.cp";

pub const EventFieldPair = FieldPair;
pub const EventRawLine = RawEventLine;
pub const EventParsedLine = ParsedLine;
pub const EventLineResult = LineParseResult;
pub const parseEventLine = parseLine;
pub const Utf8ByteStream = Utf8Stream;
pub const Utf8Error = Utf8StreamError;

/// Error returned while decoding or parsing an `EventStream`.
pub const EventStreamError = error {
    InvalidUtf8,
    ParseError,
    OutOfMemory,
};

/// A parsed Server-Sent Event.
pub struct Event {
    /// The event name (defaults to `"message"` when omitted).
    pub event: []u8;
    /// The event data payload.
    pub data: []u8;
    /// The last event ID associated with this event.
    pub id: []u8;
    /// Reconnection delay in milliseconds, if specified by a `retry` field.
    pub retry_ms: u64?;

    pub static fn init(allocator: std.mem.Allocator): !Event {
        return Event {
            event: try unsafe { allocator.alloc(u8, 0) },
            data: try unsafe { allocator.alloc(u8, 0) },
            id: try unsafe { allocator.alloc(u8, 0) },
            retry_ms: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.event); }
        unsafe { allocator.free(_.data); }
        unsafe { allocator.free(_.id); }
    }

    pub fn clone(allocator: std.mem.Allocator): !Event {
        const ev = try unsafe { allocator.dupe(u8, _.event) };
        errdefer { unsafe { allocator.free(ev); } }
        const da = try unsafe { allocator.dupe(u8, _.data) };
        errdefer { unsafe { allocator.free(da); } }
        const id_copy = try unsafe { allocator.dupe(u8, _.id) };
        return Event {
            event: ev,
            data: da,
            id: id_copy,
            retry_ms: _.retry_ms,
        };
    }

    pub fn eql(other: Event): bool {
        return std.mem.eql(u8, _.event, other.event)
            and std.mem.eql(u8, _.data, other.data)
            and std.mem.eql(u8, _.id, other.id)
            and _.retry_ms == other.retry_ms;
    }
}

/// Internal accumulator assembling SSE fields into a complete `Event`.
struct EventBuilder {
    pub event_buf: std.ArrayListUnmanaged(u8) = .empty;
    pub data_buf: std.ArrayListUnmanaged(u8) = .empty;
    pub id_buf: std.ArrayListUnmanaged(u8) = .empty;
    pub retry_ms: u64? = null;
    pub is_complete: bool = false;

    pub static fn init(): EventBuilder {
        return EventBuilder {
            event_buf: .empty,
            data_buf: .empty,
            id_buf: .empty,
            retry_ms: null,
            is_complete: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.event_buf.deinit(allocator);
        _.data_buf.deinit(allocator);
        _.id_buf.deinit(allocator);
    }

    /// Process a single parsed SSE line according to the HTML spec.
    pub fn add(*_, allocator: std.mem.Allocator, raw: RawEventLine): EventStreamError!void {
        switch (raw) {
            .field => |fp| {
                const val = fp.value orelse "";
                if (std.mem.eql(u8, fp.name, "event")) {
                    _.event_buf.clearRetainingCapacity();
                    try _.event_buf.appendSlice(allocator, val);
                } else if (std.mem.eql(u8, fp.name, "data")) {
                    try _.data_buf.appendSlice(allocator, val);
                    try _.data_buf.append(allocator, '\n');
                } else if (std.mem.eql(u8, fp.name, "id")) {
                    if (std.mem.indexOfScalar(u8, val, 0) == null) {
                        _.id_buf.clearRetainingCapacity();
                        try _.id_buf.appendSlice(allocator, val);
                    }
                } else if (std.mem.eql(u8, fp.name, "retry")) {
                    if (ms := parseAsciiDigitsU64(val)) {
                        _.retry_ms = ms;
                    }
                }
            },
            .comment => {},
            .empty => {
                _.is_complete = true;
            },
        }
    }

    /// Dispatch a completed event if `data` is non-empty, resetting per-event buffers
    /// while preserving `id_buf` across events as required by the HTML spec.
    pub fn dispatch(*_, allocator: std.mem.Allocator): EventStreamError!Event? {
        _.is_complete = false;
        const retry = _.retry_ms;
        _.retry_ms = null;

        if (_.data_buf.items.len == 0) {
            _.event_buf.clearRetainingCapacity();
            return null;
        }

        // Strip trailing LF appended by the final "data" field.
        if (_.data_buf.items.len > 0 and isLf(_.data_buf.items[_.data_buf.items.len - 1])) {
            _.data_buf.items.len -= 1;
        }

        const ev_name = if (_.event_buf.items.len == 0)
            try unsafe { allocator.dupe(u8, "message") }
        else
            try unsafe { allocator.dupe(u8, _.event_buf.items) };
        errdefer { unsafe { allocator.free(ev_name); } }

        const data_copy = try unsafe { allocator.dupe(u8, _.data_buf.items) };
        errdefer { unsafe { allocator.free(data_copy); } }

        const id_copy = try unsafe { allocator.dupe(u8, _.id_buf.items) };

        _.event_buf.clearRetainingCapacity();
        _.data_buf.clearRetainingCapacity();

        return Event {
            event: ev_name,
            data: data_copy,
            id: id_copy,
            retry_ms: retry,
        };
    }
}

fn parseAsciiDigitsU64(s: []const u8): u64? {
    if (s.len == 0) {
        return null;
    }
    for (ch of s) {
        if (ch < '0' or ch > '9') {
            return null;
        }
    }
    return std.fmt.parseInt(u64, s, 10) catch null;
}

/// Lifecycle state of an `EventStream`.
pub const EventStreamState = enum {
    not_started,
    started,
    terminated,

    pub fn isTerminated(): bool {
        return _ == .terminated;
    }

    pub fn isStarted(): bool {
        return _ == .started;
    }
};

/// Incremental Server-Sent Events stream parser over arbitrary byte chunks.
pub struct EventStream {
    pub utf8: Utf8Stream;
    pub buffer: std.ArrayListUnmanaged(u8) = .empty;
    pub builder: EventBuilder;
    pub state: EventStreamState;
    pub last_event_id_buf: std.ArrayListUnmanaged(u8) = .empty;

    pub static fn init(): EventStream {
        return EventStream {
            utf8: Utf8Stream.init(),
            buffer: .empty,
            builder: EventBuilder.init(),
            state: .not_started,
            last_event_id_buf: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.utf8.deinit(allocator);
        _.buffer.deinit(allocator);
        _.builder.deinit(allocator);
        _.last_event_id_buf.deinit(allocator);
    }

    /// Set the last event ID of the stream (useful for resuming a stream).
    pub fn setLastEventId(*_, allocator: std.mem.Allocator, id: []const u8): !void {
        _.last_event_id_buf.clearRetainingCapacity();
        try _.last_event_id_buf.appendSlice(allocator, id);
        _.builder.id_buf.clearRetainingCapacity();
        try _.builder.id_buf.appendSlice(allocator, id);
    }

    /// Get the last event ID observed by this stream.
    pub fn lastEventId(): []const u8 {
        return _.last_event_id_buf.items;
    }

    pub fn isTerminated(): bool {
        return _.state.isTerminated();
    }

    /// Feed a raw byte chunk into the stream (handles split UTF-8 and optional leading BOM).
    pub fn pushChunk(*_, allocator: std.mem.Allocator, chunk: []const u8): EventStreamError!void {
        if (_.state.isTerminated()) {
            return;
        }
        const text = try _.utf8.push(allocator, chunk);
        defer { unsafe { allocator.free(text); } }
        if (text.len == 0) {
            return;
        }
        let slice: []const u8 = text;
        if (!_.state.isStarted()) {
            _.state = .started;
            // Strip leading UTF-8 BOM (U+FEFF = 0xEF 0xBB 0xBF) if present.
            if (slice.len >= 3 and slice[0] == 0xEF and slice[1] == 0xBB and slice[2] == 0xBF) {
                slice = slice[3..];
            }
        }
        try _.buffer.appendSlice(allocator, slice);
    }

    /// Signal end-of-stream and validate any trailing buffered UTF-8 bytes.
    pub fn finish(*_, allocator: std.mem.Allocator): EventStreamError!void {
        if (_.state.isTerminated()) {
            return;
        }
        if (tail := try _.utf8.finish(allocator)) {
            defer { unsafe { allocator.free(tail); } }
            try _.buffer.appendSlice(allocator, tail);
        }
        // If buffer ends with a bare '\r', finalize it as an EOL now that EOF is reached.
        if (_.buffer.items.len > 0 and _.buffer.items[_.buffer.items.len - 1] == '\r') {
            try _.buffer.append(allocator, '\n');
        }
        _.state = .terminated;
    }

    /// Poll the next complete `Event` from buffered input, or `null` if more data is needed.
    pub fn nextEvent(*_, allocator: std.mem.Allocator): EventStreamError!Event? {
        while (_.buffer.items.len > 0) {
            switch (parseLine(_.buffer.items)) {
                .ok => |parsed| {
                    const consumed = _.buffer.items.len - parsed.rest.len;
                    try _.builder.add(allocator, parsed.line);
                    const rem_len = _.buffer.items.len - consumed;
                    std.mem.copyForwards(u8, _.buffer.items[0..rem_len], _.buffer.items[consumed..]);
                    _.buffer.items.len = rem_len;
                    if (_.builder.is_complete) {
                        if (ev := try _.builder.dispatch(allocator)) {
                            _.last_event_id_buf.clearRetainingCapacity();
                            try _.last_event_id_buf.appendSlice(allocator, ev.id);
                            return ev;
                        }
                    }
                },
                .incomplete => return null,
            }
        }
        return null;
    }

    /// Convenience helper: parse an entire byte slice into an owned slice of `Event`s.
    pub static fn collectAll(allocator: std.mem.Allocator, input: []const u8): EventStreamError![]Event {
        let stream = EventStream.init();
        defer stream.deinit(allocator);
        try stream.pushChunk(allocator, input);
        try stream.finish(allocator);
        let out: std.ArrayListUnmanaged(Event) = .empty;
        errdefer {
            for (i of 0..out.items.len) {
                out.items[i].deinit(allocator);
            }
            out.deinit(allocator);
        }
        while (ev := try stream.nextEvent(allocator)) {
            try out.append(allocator, ev);
        }
        return try out.toOwnedSlice(allocator);
    }
}
