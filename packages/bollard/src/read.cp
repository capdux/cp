// Stream decoders and readers for Docker Engine API multiplexed log streams,
// raw TTY streams, and streaming JSON-lines responses.
// Mirrors `crates.io/bollard@0.22.0/src/read.rs` and `LogOutput` from `container.rs`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { BollardError, BollardErrorKind } from "./errors.cp";

/// Stream kind for container / exec log output.
pub enum LogOutputKind: u8 {
    StdIn = 0,
    StdOut = 1,
    StdErr = 2,
    Console = 3,
}

/// Decoded chunk of container log or attach output.
pub struct LogOutput {
    pub kind: LogOutputKind,
    pub message: []u8,

    pub static fn stdIn(alloc: std.mem.Allocator, data: []const u8): !LogOutput {
        return LogOutput {
            kind: LogOutputKind.StdIn,
            message: try unsafe { alloc.dupe(u8, data) },
        };
    }

    pub static fn stdOut(alloc: std.mem.Allocator, data: []const u8): !LogOutput {
        return LogOutput {
            kind: LogOutputKind.StdOut,
            message: try unsafe { alloc.dupe(u8, data) },
        };
    }

    pub static fn stdErr(alloc: std.mem.Allocator, data: []const u8): !LogOutput {
        return LogOutput {
            kind: LogOutputKind.StdErr,
            message: try unsafe { alloc.dupe(u8, data) },
        };
    }

    pub static fn console(alloc: std.mem.Allocator, data: []const u8): !LogOutput {
        return LogOutput {
            kind: LogOutputKind.Console,
            message: try unsafe { alloc.dupe(u8, data) },
        };
    }

    pub fn asBytes(): []const u8 {
        return _.message;
    }

    pub fn isStdOut(): bool {
        return _.kind == LogOutputKind.StdOut;
    }

    pub fn isStdErr(): bool {
        return _.kind == LogOutputKind.StdErr;
    }

    pub fn isStdIn(): bool {
        return _.kind == LogOutputKind.StdIn;
    }

    pub fn isConsole(): bool {
        return _.kind == LogOutputKind.Console;
    }

    pub fn streamName(): []const u8 {
        if (_.kind == LogOutputKind.StdIn) return "stdin";
        if (_.kind == LogOutputKind.StdOut) return "stdout";
        if (_.kind == LogOutputKind.StdErr) return "stderr";
        return "console";
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) {
            unsafe { alloc.free(_.message); }
            _.message = [];
        }
    }
}

/// Encode a single Docker multiplexed stream frame (`[stream_type, 0, 0, 0, len_be_u32, payload...]`).
pub fn encodeMultiplexedFrameAlloc(
    alloc: std.mem.Allocator,
    stream_type: LogOutputKind,
    payload: []const u8,
): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, 8 + payload.len) };
    const tag: u8 = if (stream_type == LogOutputKind.StdIn)
        0
    else if (stream_type == LogOutputKind.StdOut)
        1
    else
        2;
    out[0] = tag;
    out[1] = 0;
    out[2] = 0;
    out[3] = 0;
    const len_u32: u32 = u32(payload.len);
    out[4] = u8((len_u32 >> 24) & 0xFF);
    out[5] = u8((len_u32 >> 16) & 0xFF);
    out[6] = u8((len_u32 >> 8) & 0xFF);
    out[7] = u8(len_u32 & 0xFF);
    if (payload.len > 0) {
        @memcpy(out[8..], payload);
    }
    return out;
}

/// How a log/attach stream is framed.
pub enum StreamFraming: u8 {
    /// Raw output with no frame headers (TTY enabled).
    Raw,
    /// Every chunk is prefixed with an 8-byte stream header (TTY disabled).
    Multiplexed,

    pub static fn fromTty(tty: bool): StreamFraming {
        return if (tty) StreamFraming.Raw else StreamFraming.Multiplexed;
    }
}

/// Internal state machine for `NewlineLogOutputDecoder`.
pub enum LogDecoderStateKind: u8 {
    WaitingHeader,
    WaitingPayload,
}

/// Result of a single decode step from `NewlineLogOutputDecoder`.
pub struct LogDecodeResult {
    pub has_item: bool,
    pub item: LogOutput,
    pub err: BollardError,

    pub static fn needMore(): LogDecodeResult {
        return LogDecodeResult {
            has_item: false,
            item: LogOutput { kind: LogOutputKind.Console, message: [] },
            err: BollardError.ok(),
        };
    }

    pub static fn some(item: LogOutput): LogDecodeResult {
        return LogDecodeResult {
            has_item: true,
            item: item,
            err: BollardError.ok(),
        };
    }

    pub static fn fail(err: BollardError): LogDecodeResult {
        return LogDecodeResult {
            has_item: false,
            item: LogOutput { kind: LogOutputKind.Console, message: [] },
            err: err,
        };
    }
}

/// Stateful decoder for Docker container/exec log and attach streams.
/// Handles both 8-byte multiplexed Docker stream framing and raw TTY newline-delimited framing.
pub struct NewlineLogOutputDecoder {
    pub state: LogDecoderStateKind,
    pub pending_stream_type: u8,
    pub pending_payload_len: usize,
    pub framing: StreamFraming,
    pub is_tcp: bool,

    pub static fn init(framing: StreamFraming, is_tcp: bool): NewlineLogOutputDecoder {
        return NewlineLogOutputDecoder {
            state: LogDecoderStateKind.WaitingHeader,
            pending_stream_type: 0,
            pending_payload_len: 0,
            framing: framing,
            is_tcp: is_tcp,
        };
    }

    /// Decode the next `LogOutput` frame from `src`, consuming processed bytes from the front.
    pub fn decode(*_, alloc: std.mem.Allocator, src: *OwnedBytes): !LogDecodeResult {
        while (true) {
            if (_.state == LogDecoderStateKind.WaitingHeader) {
                if (src.items.len == 0) {
                    return LogDecodeResult.needMore();
                }

                if (_.framing == StreamFraming.Raw) {
                    if (_.is_tcp) {
                        const msg = try unsafe { alloc.dupe(u8, src.items) };
                        src.clearRetainingCapacity();
                        return LogDecodeResult.some(LogOutput {
                            kind: LogOutputKind.Console,
                            message: msg,
                        });
                    }
                    if (pos := std.mem.indexOfScalar(u8, src.items, '\n')) {
                        const take = pos + 1;
                        const msg = try unsafe { alloc.dupe(u8, src.items[0..take]) };
                        consumeFront(src, take);
                        return LogDecodeResult.some(LogOutput {
                            kind: LogOutputKind.Console,
                            message: msg,
                        });
                    }
                    return LogDecodeResult.needMore();
                }

                // Multiplexed framing requires an 8-byte header: [stream (0-2), 0, 0, 0, size (u32 BE)]
                if (src.items.len < 8) {
                    return LogDecodeResult.needMore();
                }

                const h0 = src.items[0];
                const h1 = src.items[1];
                const h2 = src.items[2];
                const h3 = src.items[3];
                if (h0 > 2 || h1 != 0 || h2 != 0 || h3 != 0) {
                    return LogDecodeResult.fail(BollardError.ioError("invalid multiplexed frame header"));
                }

                const payload_len: usize = (usize(src.items[4]) << 24) |
                    (usize(src.items[5]) << 16) |
                    (usize(src.items[6]) << 8) |
                    usize(src.items[7]);
                consumeFront(src, 8);
                _.pending_stream_type = h0;
                _.pending_payload_len = payload_len;
                _.state = LogDecoderStateKind.WaitingPayload;
            } else {
                const needed = _.pending_payload_len;
                if (src.items.len < needed) {
                    return LogDecodeResult.needMore();
                }
                const msg = try unsafe { alloc.dupe(u8, src.items[0..needed]) };
                consumeFront(src, needed);
                const kind = if (_.pending_stream_type == 0)
                    LogOutputKind.StdIn
                else if (_.pending_stream_type == 1)
                    LogOutputKind.StdOut
                else
                    LogOutputKind.StdErr;
                _.state = LogDecoderStateKind.WaitingHeader;
                _.pending_stream_type = 0;
                _.pending_payload_len = 0;
                return LogDecodeResult.some(LogOutput {
                    kind: kind,
                    message: msg,
                });
            }
        }
    }

    /// Flush remaining bytes at EOF as a `Console` frame after draining all complete frames.
    pub fn decodeEof(*_, alloc: std.mem.Allocator, src: *OwnedBytes): !LogDecodeResult {
        const res = try _.decode(alloc, src);
        if (res.err.isErr() || res.has_item) {
            return res;
        }
        if (src.items.len > 0) {
            const msg = try unsafe { alloc.dupe(u8, src.items) };
            src.clearRetainingCapacity();
            return LogDecodeResult.some(LogOutput {
                kind: LogOutputKind.Console,
                message: msg,
            });
        }
        return LogDecodeResult.needMore();
    }

    /// Convenience helper: decode all frames from a complete byte slice.
    pub static fn decodeAll(
        alloc: std.mem.Allocator,
        data: []const u8,
        framing: StreamFraming,
        is_tcp: bool,
    ): !ManagedVec<LogOutput> {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice(data);

        let decoder = NewlineLogOutputDecoder.init(framing, is_tcp);
        let out = ManagedVec<LogOutput>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < out.items.len) {
                out.items[i].deinit(alloc);
                i += 1;
            }
            out.deinit();
        }

        while (true) {
            const res = try decoder.decode(alloc, &buf);
            if (res.err.isErr()) {
                return error.InvalidMultiplexedHeader;
            }
            if (!res.has_item) break;
            try out.push(res.item);
        }

        const eof_res = try decoder.decodeEof(alloc, &buf);
        if (eof_res.err.isErr()) {
            return error.InvalidMultiplexedHeader;
        }
        if (eof_res.has_item) {
            try out.push(eof_res.item);
        }

        return out;
    }
}

/// Result of decoding one JSON value from a streaming JSON-lines buffer.
pub struct JsonLineDecodeResult {
    pub has_item: bool,
    pub json_slice: []u8,
    pub err: BollardError,

    pub static fn needMore(): JsonLineDecodeResult {
        return JsonLineDecodeResult {
            has_item: false,
            json_slice: [],
            err: BollardError.ok(),
        };
    }

    pub static fn some(slice: []u8): JsonLineDecodeResult {
        return JsonLineDecodeResult {
            has_item: true,
            json_slice: slice,
            err: BollardError.ok(),
        };
    }

    pub static fn fail(err: BollardError): JsonLineDecodeResult {
        return JsonLineDecodeResult {
            has_item: false,
            json_slice: [],
            err: err,
        };
    }
}

/// Stateful decoder for whitespace-separated streaming JSON values (used by Docker image pull,
/// build progress, events, and container stats streams).
/// Handles CRLF/LF/space separators and detects truncated vs malformed JSON values cleanly.
pub struct JsonLineDecoder {
    pub total_decoded: usize,

    pub static fn init(): JsonLineDecoder {
        return JsonLineDecoder { total_decoded: 0 };
    }

    pub fn decode(*_, alloc: std.mem.Allocator, src: *OwnedBytes): !JsonLineDecodeResult {
        return _.decodeInternal(alloc, src, false);
    }

    pub fn decodeEof(*_, alloc: std.mem.Allocator, src: *OwnedBytes): !JsonLineDecodeResult {
        return _.decodeInternal(alloc, src, true);
    }

    fn decodeInternal(*_, alloc: std.mem.Allocator, src: *OwnedBytes, eof: bool): !JsonLineDecodeResult {
        // Skip leading whitespace
        let start: usize = 0;
        while (start < src.items.len && isWs(src.items[start])) {
            start += 1;
        }
        if (start > 0) {
            consumeFront(src, start);
        }
        if (src.items.len == 0) {
            return JsonLineDecodeResult.needMore();
        }

        const first = src.items[0];
        if (first != '{' && first != '[' && first != '"') {
            return JsonLineDecodeResult.fail(BollardError.jsonData("unexpected JSON token in stream", 1));
        }

        const end_pos = scanJsonValueEnd(src.items);
        if (end_pos == 0) {
            if (eof) {
                return JsonLineDecodeResult.fail(BollardError.ioError("bytes remaining on stream"));
            }
            return JsonLineDecodeResult.needMore();
        }

        const item = try unsafe { alloc.dupe(u8, src.items[0..end_pos]) };
        consumeFront(src, end_pos);
        _.total_decoded += 1;
        return JsonLineDecodeResult.some(item);
    }
}

/// Scan the end index (exclusive) of a single complete JSON object, array, or string.
/// Returns `0` if the value is incomplete.
fn scanJsonValueEnd(buf: []const u8): usize {
    if (buf.len == 0) return 0;
    const first = buf[0];
    if (first == '"') {
        let i: usize = 1;
        let escaped = false;
        while (i < buf.len) {
            const c = buf[i];
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                return i + 1;
            }
            i += 1;
        }
        return 0;
    }

    let depth: usize = 0;
    let in_str = false;
    let escaped = false;
    let i: usize = 0;
    while (i < buf.len) {
        const c = buf[i];
        if (in_str) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_str = false;
            }
        } else {
            if (c == '"') {
                in_str = true;
            } else if (c == '{' || c == '[') {
                depth += 1;
            } else if (c == '}' || c == ']') {
                if (depth == 0) return 0;
                depth -= 1;
                if (depth == 0) return i + 1;
            }
        }
        i += 1;
    }
    return 0;
}

/// Buffered reader wrapping a byte slice for chunk-by-chunk streaming consumption.
pub struct StreamReader {
    pub data: []const u8,
    pub offset: usize,

    pub static fn init(data: []const u8): StreamReader {
        return StreamReader { data: data, offset: 0 };
    }

    pub fn remaining(): usize {
        return _.data.len - _.offset;
    }

    pub fn isEof(): bool {
        return _.offset >= _.data.len;
    }

    pub fn read(*_, dest: []u8): usize {
        const avail = _.data.len - _.offset;
        if (avail == 0 || dest.len == 0) return 0;
        const n = if (avail < dest.len) avail else dest.len;
        @memcpy(dest[0..n], _.data[_.offset .. _.offset + n]);
        _.offset += n;
        return n;
    }

    pub fn readAllAlloc(*_, alloc: std.mem.Allocator): ![]u8 {
        const rest = _.data[_.offset..];
        _.offset = _.data.len;
        return unsafe { alloc.dupe(u8, rest) };
    }
}

/// Upgraded bidirectional stream abstraction (used by container attach and exec start).
pub struct AsyncUpgraded {
    pub read_buf: OwnedBytes,
    pub write_buf: OwnedBytes,
    pub closed: bool,

    pub static fn init(): AsyncUpgraded {
        return AsyncUpgraded {
            read_buf: OwnedBytes.init(std.heap.page_allocator),
            write_buf: OwnedBytes.init(std.heap.page_allocator),
            closed: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.read_buf.deinit();
        _.write_buf.deinit();
    }

    pub fn feedIncoming(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        if (_.read_buf.buf.len == 0) _.read_buf.alloc = alloc;
        try _.read_buf.appendSlice(data);
    }

    pub fn writeInput(*_, alloc: std.mem.Allocator, data: []const u8): !usize {
        if (_.closed) return 0;
        if (_.write_buf.buf.len == 0) _.write_buf.alloc = alloc;
        try _.write_buf.appendSlice(data);
        return data.len;
    }

    pub fn shutdown(*_) {
        _.closed = true;
    }
}

/// Remove `count` bytes from the front of an `OwnedBytes` buffer in place.
pub fn consumeFront(buf: *OwnedBytes, count: usize) {
    if (count == 0) return;
    if (count >= buf.items.len) {
        buf.clearRetainingCapacity();
        return;
    }
    const rem = buf.items.len - count;
    std.mem.copyForwards(u8, buf.items[0..rem], buf.items[count..]);
    buf.truncate(rem);
}

fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/// Free a list of decoded `LogOutput` items.
pub fn freeLogOutputList(alloc: std.mem.Allocator, list: *ManagedVec<LogOutput>) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(alloc);
        i += 1;
    }
    list.deinit();
}
