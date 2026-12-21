// packages/tiny-http/src/util_readers.cp — ByteBuffer, EqualReader, FusedReader, ChunkedDecoder/Encoder, SequentialReader

const std = @import("std");
import { TinyHttpError } from "./common.cp";

/// Growable owned byte buffer used throughout `tiny-http` for buffering headers, bodies, and responses.
pub struct ByteBuffer {
    pub alloc: std.mem.Allocator;
    pub data: []u8;
    pub len: usize = 0;

    pub static fn init(alloc: std.mem.Allocator): ByteBuffer {
        let empty: [0]u8 = [];
        return ByteBuffer { alloc: alloc, data: empty[0..0], len: 0 };
    }

    pub fn asSlice(): []const u8 {
        return _.data[0.._.len];
    }

    pub fn asMutSlice(*_): []u8 {
        return _.data[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn ensureCapacity(*_, needed: usize): !void {
        if (needed <= _.data.len) return;
        let new_cap: usize = if (_.data.len == 0) 256 else _.data.len * 2;
        while (new_cap < needed) new_cap *= 2;
        let new_buf = unsafe { _.alloc.alloc(u8, new_cap) } catch return TinyHttpError.OutOfMemory;
        if (_.len > 0) @memcpy(new_buf[0.._.len], _.data[0.._.len]);
        if (_.data.len > 0) unsafe { _.alloc.free(_.data); }
        _.data = new_buf;
    }

    pub fn appendSlice(*_, bytes: []const u8): !void {
        if (bytes.len == 0) return;
        try _.ensureCapacity(_.len + bytes.len);
        @memcpy(_.data[_.len..(_.len + bytes.len)], bytes);
        _.len += bytes.len;
    }

    pub fn appendByte(*_, b: u8): !void {
        try _.ensureCapacity(_.len + 1);
        _.data[_.len] = b;
        _.len += 1;
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    /// Consume `n` bytes from the front of the buffer (shifting remaining bytes left).
    pub fn consumeFront(*_, n: usize) {
        if (n >= _.len) {
            _.len = 0;
            return;
        }
        const rem = _.len - n;
        for (i of 0..rem) {
            const idx: usize = @intCast(i);
            _.data[idx] = _.data[idx + n];
        }
        _.len = rem;
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        const out = unsafe { _.alloc.alloc(u8, _.len) } catch return TinyHttpError.OutOfMemory;
        if (_.len > 0) @memcpy(out, _.data[0.._.len]);
        _.deinit();
        return out;
    }

    pub fn deinit(*_) {
        if (_.data.len > 0) {
            unsafe { _.alloc.free(_.data); }
            let empty: [0]u8 = [];
            _.data = empty[0..0];
        }
        _.len = 0;
    }
}

/// Reads an exact number of bytes (`expected_size`) from an underlying slice source,
/// mirroring `tiny_http::util::EqualReader`.
pub struct EqualReader {
    pub source: []const u8;
    pub pos: usize = 0;
    pub remaining: usize;

    pub static fn init(source: []const u8, expected_size: usize): EqualReader {
        return EqualReader {
            source: source,
            pos: 0,
            remaining: expected_size,
        };
    }

    pub fn bytesRemaining(): usize {
        return _.remaining;
    }

    pub fn isFinished(): bool {
        return _.remaining == 0;
    }

    /// Read up to `min(out.len, remaining)` bytes into `out`.
    pub fn read(*_, out: []u8): !usize {
        if (_.remaining == 0 or out.len == 0) return 0;
        if (_.pos >= _.source.len) return TinyHttpError.UnexpectedEof;
        const avail = _.source.len - _.pos;
        let to_read = out.len;
        if (to_read > _.remaining) to_read = _.remaining;
        if (to_read > avail) to_read = avail;
        @memcpy(out[0..to_read], _.source[_.pos..(_.pos + to_read)]);
        _.pos += to_read;
        _.remaining -= to_read;
        return to_read;
    }

    /// Drain all remaining bytes into `dst`.
    pub fn readAll(*_, dst: *ByteBuffer): !usize {
        let total: usize = 0;
        let tmp: [1024]u8 = undefined;
        while (_.remaining > 0) {
            const n = try _.read(tmp[0..1024]);
            if (n == 0) break;
            try dst.appendSlice(tmp[0..n]);
            total += n;
        }
        return total;
    }
}

/// Wrapper around a slice reader that permanently returns 0 once EOF has been observed,
/// mirroring `tiny_http::util::FusedReader`.
pub struct FusedReader {
    pub source: []const u8;
    pub pos: usize = 0;
    pub done: bool = false;

    pub static fn init(source: []const u8): FusedReader {
        return FusedReader { source: source, pos: 0, done: false };
    }

    pub fn isFused(): bool {
        return _.done;
    }

    pub fn read(*_, out: []u8): usize {
        if (_.done or out.len == 0) return 0;
        if (_.pos >= _.source.len) {
            _.done = true;
            return 0;
        }
        const avail = _.source.len - _.pos;
        const to_read = if (out.len < avail) out.len else avail;
        @memcpy(out[0..to_read], _.source[_.pos..(_.pos + to_read)]);
        _.pos += to_read;
        if (_.pos >= _.source.len) _.done = true;
        return to_read;
    }
}

/// Chains up to 4 byte-slice segments sequentially (mirrors `tiny_http::util::SequentialReader`).
pub struct SequentialReader {
    pub segments: [4][]const u8 = undefined;
    pub seg_count: usize = 0;
    pub cur_seg: usize = 0;
    pub cur_off: usize = 0;

    pub static fn init(): SequentialReader {
        return SequentialReader { seg_count: 0, cur_seg: 0, cur_off: 0 };
    }

    pub fn addSegment(*_, seg: []const u8): !void {
        if (_.seg_count >= 4) return TinyHttpError.OutOfMemory;
        _.segments[_.seg_count] = seg;
        _.seg_count += 1;
    }

    pub fn read(*_, out: []u8): usize {
        if (out.len == 0) return 0;
        while (_.cur_seg < _.seg_count) {
            const seg = _.segments[_.cur_seg];
            if (_.cur_off >= seg.len) {
                _.cur_seg += 1;
                _.cur_off = 0;
                continue;
            }
            const avail = seg.len - _.cur_off;
            const n = if (out.len < avail) out.len else avail;
            @memcpy(out[0..n], seg[_.cur_off..(_.cur_off + n)]);
            _.cur_off += n;
            return n;
        }
        return 0;
    }
}

/// Parse a hex chunk size line (ignoring optional `;chunk-ext`).
fn parseHexChunkSize(line: []const u8): !usize {
    const semi = std.mem.indexOfScalar(u8, line, ';') orelse line.len;
    let end = semi;
    while (end > 0 and (line[end - 1] == ' ' or line[end - 1] == '\t')) end -= 1;
    let start: usize = 0;
    while (start < end and (line[start] == ' ' or line[start] == '\t')) start += 1;
    if (start >= end) return TinyHttpError.InvalidChunkedEncoding;
    return std.fmt.parseInt(usize, line[start..end], 16) catch return TinyHttpError.InvalidChunkedEncoding;
}

/// Result of decoding an RFC 7230 chunked transfer-encoded payload.
pub struct ChunkedDecodeResult {
    pub decoded: ByteBuffer;
    pub consumed_bytes: usize;

    pub fn deinit(*_) {
        _.decoded.deinit();
    }
}

/// Decode an RFC 7230 `Transfer-Encoding: chunked` body from `raw`, returning the decoded payload
/// and total bytes consumed from `raw` (including the terminating `0\r\n[trailers]\r\n`).
pub fn decodeChunked(alloc: std.mem.Allocator, raw: []const u8): !ChunkedDecodeResult {
    let out = ByteBuffer.init(alloc);
    errdefer out.deinit();
    let pos: usize = 0;

    while (true) {
        const crlf = std.mem.indexOf(u8, raw[pos..], "\r\n") orelse return TinyHttpError.UnexpectedEof;
        const size_line = raw[pos..(pos + crlf)];
        const chunk_len = try parseHexChunkSize(size_line);
        pos += crlf + 2;

        if (chunk_len == 0) {
            // Skip optional trailer headers until empty line `\r\n`
            while (true) {
                if (pos + 2 <= raw.len and raw[pos] == '\r' and raw[pos + 1] == '\n') {
                    pos += 2;
                    break;
                }
                const tr_crlf = std.mem.indexOf(u8, raw[pos..], "\r\n") orelse return TinyHttpError.UnexpectedEof;
                pos += tr_crlf + 2;
            }
            return ChunkedDecodeResult { decoded: out, consumed_bytes: pos };
        }

        if (pos + chunk_len + 2 > raw.len) return TinyHttpError.UnexpectedEof;
        try out.appendSlice(raw[pos..(pos + chunk_len)]);
        pos += chunk_len;
        if (raw[pos] != '\r' or raw[pos + 1] != '\n') return TinyHttpError.InvalidChunkedEncoding;
        pos += 2;
    }
}

/// Encode `payload` into RFC 7230 chunked transfer-coding frames using `chunk_size` slices.
pub fn encodeChunked(
    alloc: std.mem.Allocator,
    payload: []const u8,
    chunk_size: usize,
    dst: *ByteBuffer,
): !void {
    const step = if (chunk_size == 0) @as(usize, 4096) else chunk_size;
    let pos: usize = 0;
    while (pos < payload.len) {
        const rem = payload.len - pos;
        const n = if (rem < step) rem else step;
        const hdr = std.fmt.allocPrint(alloc, "{x}\r\n", .{n}) catch return TinyHttpError.OutOfMemory;
        defer { unsafe { alloc.free(hdr); } }
        try dst.appendSlice(hdr);
        try dst.appendSlice(payload[pos..(pos + n)]);
        try dst.appendSlice("\r\n");
        pos += n;
    }
    try dst.appendSlice("0\r\n\r\n");
}
