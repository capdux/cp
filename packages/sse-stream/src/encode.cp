// SSE event and comment encoding (crates.io/sse-stream@0.3.0)
const std = @import("std");
import { EncodeError } from "./error";
import { Sse } from "./event";

const EVENT_PREFIX: []const u8 = "event: ";
const DATA_PREFIX: []const u8 = "data: ";
const ID_PREFIX: []const u8 = "id: ";
const RETRY_PREFIX: []const u8 = "retry: ";
const COMMENT_PREFIX: []const u8 = ": ";

/// Normalized text lines for SSE `data:` or `: ` comment encoding.
struct TextLines {
    borrowed: []const u8,
    owned: ([]u8)?,
    extra_lines: usize,

    pub static fn init(alloc: std.mem.Allocator, value: []const u8) -> anyerror!TextLines {
        const has_newlines = std.mem.indexOfAny(u8, value, "\r\n") != null;
        if (!has_newlines) {
            return TextLines {
                borrowed: value,
                owned: null,
                extra_lines: 0,
            };
        }
        return TextLines.multiline(alloc, value);
    }

    static fn multiline(alloc: std.mem.Allocator, value: []const u8) -> anyerror!TextLines {
        const has_cr = std.mem.indexOfScalar(u8, value, '\r') != null;
        if (!has_cr) {
            let count: usize = 0;
            for (i of 0..value.len) {
                if (value[i] == '\n') count += 1;
            }
            return TextLines {
                borrowed: value,
                owned: null,
                extra_lines: count,
            };
        }

        // Normalize CRLF -> LF and lone CR -> LF
        let buf = try std.ArrayList(u8).initCapacity(alloc, value.len);
        errdefer buf.deinit(alloc);
        let i: usize = 0;
        let extra: usize = 0;
        while (i < value.len) {
            if (value[i] == '\r') {
                try buf.append(alloc, '\n');
                extra += 1;
                if (i + 1 < value.len and value[i + 1] == '\n') {
                    i += 2;
                } else {
                    i += 1;
                }
            } else {
                if (value[i] == '\n') extra += 1;
                try buf.append(alloc, value[i]);
                i += 1;
            }
        }
        const owned = try buf.toOwnedSlice(alloc);
        return TextLines {
            borrowed: owned,
            owned: owned,
            extra_lines: extra,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned != null) {
            unsafe { alloc.free(_.owned.?); }
            _.owned = null;
        }
    }

    pub fn encodedLen(prefix: []const u8): usize {
        return _.borrowed.len + prefix.len + 1 + _.extra_lines * prefix.len;
    }

    pub fn write(alloc: std.mem.Allocator, output: *std.ArrayList(u8), prefix: []const u8) -> anyerror!void {
        if (_.extra_lines == 0) {
            try writeLine(alloc, output, prefix, _.borrowed);
        } else {
            try _.writeMultiline(alloc, output, prefix);
        }
    }

    fn writeMultiline(alloc: std.mem.Allocator, output: *std.ArrayList(u8), prefix: []const u8) -> anyerror!void {
        // `splitScalar` retains trailing empty lines, matching Rust `str::split('\n')`.
        let it = std.mem.splitScalar(u8, _.borrowed, '\n');
        while (line := it.next()) {
            try writeLine(alloc, output, prefix, line);
        }
    }
}

fn writeLine(alloc: std.mem.Allocator, output: *std.ArrayList(u8), prefix: []const u8, value: []const u8) -> anyerror!void {
    try output.appendSlice(alloc, prefix);
    try output.appendSlice(alloc, value);
    try output.append(alloc, '\n');
}

/// Encode an `Sse` event block, normalizing data line endings to LF.
///
/// Returns `EncodeError.InvalidEvent` if `event` contains CR/LF, or
/// `EncodeError.InvalidId` if `id` contains CR/LF/NULL.
pub fn encodeSse(alloc: std.mem.Allocator, event: *const Sse) -> EncodeError![]u8 {
    if (event.event != null) {
        if (std.mem.indexOfAny(u8, event.event.?, "\r\n") != null) {
            return EncodeError.InvalidEvent;
        }
    }
    if (event.id != null) {
        const id_val = event.id.?;
        for (i of 0..id_val.len) {
            const b = id_val[i];
            if (b == '\r' or b == '\n' or b == 0) {
                return EncodeError.InvalidId;
            }
        }
    }

    let retry_buf: [24]u8 = undefined;
    let retry_slice: ([]const u8)? = null;
    if (event.retry != null) {
        retry_slice = std.fmt.bufPrint(&retry_buf, "{d}", .{event.retry.?}) catch unreachable;
    }

    let data_lines: TextLines? = null;
    if (event.data != null) {
        data_lines = TextLines.init(alloc, event.data.?) catch return EncodeError.OutOfMemory;
    }
    defer {
        if (data_lines != null) {
            data_lines.?.deinit(alloc);
        }
    }

    let capacity: usize = 1;
    if (event.event != null) {
        capacity += EVENT_PREFIX.len + event.event.?.len + 1;
    }
    if (data_lines != null) {
        capacity += data_lines.?.encodedLen(DATA_PREFIX);
    }
    if (event.id != null) {
        capacity += ID_PREFIX.len + event.id.?.len + 1;
    }
    if (retry_slice != null) {
        capacity += RETRY_PREFIX.len + retry_slice.?.len + 1;
    }

    let output = std.ArrayList(u8).initCapacity(alloc, capacity) catch return EncodeError.OutOfMemory;
    errdefer output.deinit(alloc);

    if (event.event != null) {
        writeLine(alloc, &output, EVENT_PREFIX, event.event.?) catch return EncodeError.OutOfMemory;
    }
    if (data_lines != null) {
        data_lines.?.write(alloc, &output, DATA_PREFIX) catch return EncodeError.OutOfMemory;
    }
    if (event.id != null) {
        writeLine(alloc, &output, ID_PREFIX, event.id.?) catch return EncodeError.OutOfMemory;
    }
    if (retry_slice != null) {
        writeLine(alloc, &output, RETRY_PREFIX, retry_slice.?) catch return EncodeError.OutOfMemory;
    }
    output.append(alloc, '\n') catch return EncodeError.OutOfMemory;
    return output.toOwnedSlice(alloc) catch return EncodeError.OutOfMemory;
}

/// Encode a comment string as SSE comment lines terminated by an empty line.
pub fn encodeComment(alloc: std.mem.Allocator, comment: []const u8) -> anyerror![]u8 {
    let lines = try TextLines.init(alloc, comment);
    defer lines.deinit(alloc);
    let output = try std.ArrayList(u8).initCapacity(alloc, lines.encodedLen(COMMENT_PREFIX) + 1);
    errdefer output.deinit(alloc);
    try lines.write(alloc, &output, COMMENT_PREFIX);
    try output.append(alloc, '\n');
    return output.toOwnedSlice(alloc);
}
