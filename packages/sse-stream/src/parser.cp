// WHATWG SSE incremental streaming parser (crates.io/sse-stream@0.3.0)
const std = @import("std");
import { isDigit } from "cap:ascii";
import { SseError } from "./error";
import { Sse } from "./event";
import { DataBuffer, MAX_RETAINED_CAPACITY } from "./data";
import {
    validateUtf8,
    findDataLineEnd,
    findLineEnd,
    stripPrefix,
    stripLeadingSpace,
} from "./scan";

const BOM_HEADER: []const u8 = "\xEF\xBB\xBF";
const DATA_FIELD_PREFIX: []const u8 = "data:";

/// Cursor over a single input byte slice, mirroring `bytes::Buf`.
pub struct ByteCursor {
    buf: []const u8,
    pos: usize,

    pub static fn init(bytes: []const u8): ByteCursor {
        return ByteCursor { buf: bytes, pos: 0 };
    }

    pub fn hasRemaining(): bool {
        return _.pos < _.buf.len;
    }

    pub fn chunk(): []const u8 {
        return _.buf[_.pos.._.buf.len];
    }

    pub fn advance(*_, count: usize) {
        _.pos += count;
    }

    pub fn remaining(): usize {
        return _.buf.len - _.pos;
    }
}

struct EventBuilder {
    event: ([]u8)?,
    id: ([]u8)?,
    retry: u64?,
    data: DataBuffer,
    has_fields: bool,

    pub static fn init(): EventBuilder {
        return EventBuilder {
            event: null,
            id: null,
            retry: null,
            data: DataBuffer.init(),
            has_fields: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.event != null) {
            unsafe { alloc.free(_.event.?); }
            _.event = null;
        }
        if (_.id != null) {
            unsafe { alloc.free(_.id.?); }
            _.id = null;
        }
        _.retry = null;
        _.data.deinit(alloc);
        _.has_fields = false;
    }

    pub fn dispatch(*_, alloc: std.mem.Allocator) -> SseError!Sse? {
        if (!_.has_fields) {
            return null;
        }
        return try _.finish(alloc);
    }

    pub fn finish(*_, alloc: std.mem.Allocator) -> SseError!Sse {
        _.has_fields = false;
        const ev = _.event;
        _.event = null;
        const id_val = _.id;
        _.id = null;
        const retry_val = _.retry;
        _.retry = null;
        const data_val = try _.data.take(alloc);
        return Sse {
            event: ev,
            data: data_val,
            id: id_val,
            retry: retry_val,
        };
    }

    pub fn pushDataLine(*_, alloc: std.mem.Allocator, value: []const u8) -> SseError!void {
        try _.data.pushLine(alloc, value);
        _.has_fields = true;
    }
}

enum LineModeKind {
    Start,
    Buffered,
    Data,
    Comment,
}

struct LineMode {
    kind: LineModeKind,
    needs_leading_space_check: bool,

    pub static fn start(): LineMode {
        return LineMode { kind: LineModeKind.Start, needs_leading_space_check: false };
    }

    pub static fn buffered(): LineMode {
        return LineMode { kind: LineModeKind.Buffered, needs_leading_space_check: false };
    }

    pub static fn data(needs_space: bool): LineMode {
        return LineMode { kind: LineModeKind.Data, needs_leading_space_check: needs_space };
    }

    pub static fn comment(): LineMode {
        return LineMode { kind: LineModeKind.Comment, needs_leading_space_check: false };
    }
}

struct ParsedEvent {
    consumed: usize,
    event: Sse,
}

/// Incremental WHATWG SSE line/event parser.
pub struct Parser {
    event: EventBuilder,
    mode: LineMode,
    pending_line: std.ArrayList(u8),
    skip_leading_lf: bool,
    first_line: bool,
    strict_fields: bool,

    pub static fn init(): Parser {
        return Parser {
            event: EventBuilder.init(),
            mode: LineMode.start(),
            pending_line: std.ArrayList(u8).empty,
            skip_leading_lf: false,
            first_line: true,
            strict_fields: false,
        };
    }

    pub static fn initStrict(): Parser {
        let p = Parser.init();
        p.strict_fields = true;
        return p;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.event.deinit(alloc);
        _.pending_line.deinit(alloc);
        _.pending_line = std.ArrayList(u8).empty;
        _.mode = LineMode.start();
        _.skip_leading_lf = false;
        _.first_line = true;
    }

    /// Parse the next complete event from `cursor`, advancing it past the consumed bytes.
    pub fn parseBuf(*_, alloc: std.mem.Allocator, cursor: *ByteCursor) -> SseError!Sse? {
        while (cursor.hasRemaining()) {
            const bytes = cursor.chunk();
            const chunk_len = bytes.len;
            const parsed = try _.parseChunk(alloc, bytes);
            if (parsed != null) {
                cursor.advance(parsed.?.consumed);
                return parsed.?.event;
            }
            cursor.advance(chunk_len);
        }
        return null;
    }

    /// Without an event, the whole chunk is consumed.
    fn parseChunk(*_, alloc: std.mem.Allocator, input: []const u8) -> SseError!ParsedEvent? {
        let bytes = input;
        const original_len = bytes.len;

        if (_.skip_leading_lf) {
            // The previous chunk ended with CR; skip an optional LF completing CRLF.
            _.skip_leading_lf = false;
            const after_lf = stripPrefix(bytes, "\n");
            if (after_lf != null) {
                bytes = after_lf.?;
            }
        }
        if (_.mode.kind != LineModeKind.Start) {
            // Continue a line split across chunks.
            bytes = try _.resumeLine(alloc, bytes);
        }

        while (bytes.len > 0) {
            if (_.mode.kind == LineModeKind.Start) {
                // Only new lines can use the comment, data, and empty-line shortcuts.
                if (bytes[0] == ':') {
                    bytes = _.consumeCommentLine(bytes);
                    continue;
                }
                const after_data = stripPrefix(bytes, DATA_FIELD_PREFIX);
                if (after_data != null) {
                    const bytes_after_data_prefix = after_data.?;
                    _.first_line = false;
                    const value_end = findDataLineEnd(bytes_after_data_prefix);
                    if (value_end == null) {
                        // The data line continues in the next chunk.
                        const fragment = bytes_after_data_prefix;
                        try _.event.data.pushFragment(alloc, stripLeadingSpace(fragment));
                        _.mode = LineMode.data(fragment.len == 0);
                        return null;
                    }

                    const value = bytes_after_data_prefix[0..value_end.?];
                    try _.event.pushDataLine(alloc, stripLeadingSpace(value));
                    const line_end = DATA_FIELD_PREFIX.len + value_end.?;
                    if (line_end + 1 < bytes.len and bytes[line_end] == '\n' and bytes[line_end + 1] == '\n') {
                        // LF followed by an empty LF line completes the event immediately.
                        const ev = try _.event.finish(alloc);
                        return ParsedEvent {
                            consumed: original_len - bytes.len + line_end + 2,
                            event: ev,
                        };
                    }
                    bytes = _.advancePastDelimiter(bytes, line_end);
                    continue;
                }
                if (bytes[0] == '\n' or bytes[0] == '\r') {
                    // An empty new line completes the event without field parsing.
                    _.first_line = false;
                    const ev = try _.event.dispatch(alloc);
                    bytes = _.advancePastDelimiter(bytes, 0);
                    if (ev != null) {
                        return ParsedEvent {
                            consumed: original_len - bytes.len,
                            event: ev.?,
                        };
                    }
                    continue;
                }
            }

            // Other fields and buffered continuations share the general path.
            const line_end = findLineEnd(bytes);
            if (line_end == null) {
                try _.bufferLine(alloc, bytes);
                return null;
            }
            const ev = try _.finishBufferedLine(alloc, bytes[0..line_end.?]);
            bytes = _.advancePastDelimiter(bytes, line_end.?);
            if (ev != null) {
                return ParsedEvent {
                    consumed: original_len - bytes.len,
                    event: ev.?,
                };
            }
        }
        return null;
    }

    fn consumeCommentLine(*_, bytes: []const u8): []const u8 {
        _.first_line = false;
        const line_end = findLineEnd(bytes);
        if (line_end == null) {
            _.mode = LineMode.comment();
            return "";
        }
        const rest = _.advancePastDelimiter(bytes, line_end.?);
        return _.skipIdleBoundary(rest);
    }

    fn resumeLine(*_, alloc: std.mem.Allocator, input: []const u8) -> SseError![]const u8 {
        let bytes = input;
        if (_.mode.kind == LineModeKind.Comment) {
            const line_end = findLineEnd(bytes);
            if (line_end == null) {
                return "";
            }
            _.mode = LineMode.start();
            bytes = _.advancePastDelimiter(bytes, line_end.?);
            return _.skipIdleBoundary(bytes);
        }
        if (_.mode.kind == LineModeKind.Buffered) {
            bytes = try _.resumeDataPrefix(alloc, bytes);
        }
        if (_.mode.kind == LineModeKind.Data) {
            if (_.mode.needs_leading_space_check and bytes.len > 0) {
                bytes = stripLeadingSpace(bytes);
                _.mode.needs_leading_space_check = false;
            }
            const line_end = findLineEnd(bytes);
            if (line_end == null) {
                try _.event.data.pushFragment(alloc, bytes);
                return "";
            }
            try _.event.data.pushFragment(alloc, bytes[0..line_end.?]);
            try _.event.data.finishLine(alloc);
            _.event.has_fields = true;
            _.mode = LineMode.start();
            bytes = _.advancePastDelimiter(bytes, line_end.?);
        }
        return bytes;
    }

    fn resumeDataPrefix(*_, alloc: std.mem.Allocator, bytes: []const u8) -> SseError![]const u8 {
        const pending = _.pending_line.items;
        if (pending.len >= DATA_FIELD_PREFIX.len or !std.mem.startsWith(u8, DATA_FIELD_PREFIX, pending)) {
            return bytes;
        }
        const missing = DATA_FIELD_PREFIX[pending.len..DATA_FIELD_PREFIX.len];
        if (bytes.len < missing.len) {
            if (std.mem.startsWith(u8, missing, bytes)) {
                _.pending_line.appendSlice(alloc, bytes) catch return SseError.OutOfMemory;
                return "";
            }
        } else {
            const rest = stripPrefix(bytes, missing);
            if (rest != null) {
                _.pending_line.clearRetainingCapacity();
                _.first_line = false;
                _.mode = LineMode.data(true);
                return rest.?;
            }
        }
        return bytes;
    }

    fn bufferLine(*_, alloc: std.mem.Allocator, bytes: []const u8) -> SseError!void {
        _.pending_line.appendSlice(alloc, bytes) catch return SseError.OutOfMemory;
        _.mode = LineMode.buffered();
    }

    fn finishBufferedLine(*_, alloc: std.mem.Allocator, line: []const u8) -> SseError!Sse? {
        if (_.mode.kind == LineModeKind.Start) {
            return _.parseLine(alloc, line);
        }
        let complete_line = _.pending_line;
        _.pending_line = std.ArrayList(u8).empty;
        complete_line.appendSlice(alloc, line) catch {
            complete_line.deinit(alloc);
            return SseError.OutOfMemory;
        };
        _.mode = LineMode.start();
        const result = _.parseLine(alloc, complete_line.items);
        if (complete_line.capacity <= MAX_RETAINED_CAPACITY) {
            complete_line.clearRetainingCapacity();
            _.pending_line = complete_line;
        } else {
            complete_line.deinit(alloc);
        }
        return result;
    }

    /// Interpret one complete SSE line according to WHATWG EventSource rules.
    fn parseLine(*_, alloc: std.mem.Allocator, raw_line: []const u8) -> SseError!Sse? {
        let line = raw_line;
        if (_.first_line) {
            _.first_line = false;
            const after_bom = stripPrefix(line, BOM_HEADER);
            if (after_bom != null) {
                line = after_bom.?;
            }
        }
        if (line.len == 0) {
            return _.event.dispatch(alloc);
        }

        let name: []const u8 = line;
        let raw_value: []const u8 = "";
        const colon = std.mem.indexOfScalar(u8, line, ':');
        if (colon != null) {
            name = line[0..colon.?];
            raw_value = line[colon.? + 1..line.len];
        }
        const value = stripLeadingSpace(raw_value);

        if (std.mem.eql(u8, name, "data")) {
            try _.event.pushDataLine(alloc, value);
        } else if (std.mem.eql(u8, name, "event")) {
            const valid = try validateUtf8(value);
            if (_.event.event != null) {
                unsafe { alloc.free(_.event.event.?); }
                _.event.event = null;
            }
            _.event.event = unsafe { alloc.dupe(u8, valid) } catch return SseError.OutOfMemory;
            _.event.has_fields = true;
        } else if (std.mem.eql(u8, name, "id")) {
            // NULL invalidates the value, not the field name.
            if (std.mem.indexOfScalar(u8, value, 0) == null) {
                const valid = try validateUtf8(value);
                if (_.event.id != null) {
                    unsafe { alloc.free(_.event.id.?); }
                    _.event.id = null;
                }
                _.event.id = unsafe { alloc.dupe(u8, valid) } catch return SseError.OutOfMemory;
                _.event.has_fields = true;
            }
        } else if (std.mem.eql(u8, name, "retry")) {
            const valid = try validateUtf8(value);
            if (valid.len > 0 and allAsciiDigits(valid)) {
                const parsed = std.fmt.parseInt(u64, valid, 10) catch null;
                if (parsed != null) {
                    _.event.retry = parsed.?;
                    _.event.has_fields = true;
                }
            }
        } else if (name.len == 0) {
            // Comment line — ignored
        } else if (_.strict_fields) {
            return SseError.UnknownField;
        }
        return null;
    }

    fn skipIdleBoundary(*_, bytes: []const u8): []const u8 {
        if (_.event.has_fields or bytes.len == 0) {
            return bytes;
        }
        if (bytes[0] == '\n') {
            return bytes[1..bytes.len];
        }
        if (bytes[0] == '\r') {
            return _.advancePastDelimiter(bytes, 0);
        }
        return bytes;
    }

    fn advancePastDelimiter(*_, bytes: []const u8, line_end: usize): []const u8 {
        const rest = bytes[line_end + 1..bytes.len];
        if (bytes[line_end] == '\r') {
            const after_lf = stripPrefix(rest, "\n");
            if (after_lf != null) {
                return after_lf.?;
            }
            if (rest.len == 0) {
                _.skip_leading_lf = true;
            }
        }
        return rest;
    }
}

fn allAsciiDigits(s: []const u8): bool {
    for (i of 0..s.len) {
        if (!isDigit(s[i])) return false;
    }
    return true;
}
