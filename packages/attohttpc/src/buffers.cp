// attohttpc/src/buffers.cp
// Incremental byte/line/header/body buffer readers matching crates.io/attohttpc@0.32.0
// (src/parsing/buffers.rs & src/parsing/body_reader.rs).

const std = @import("std");
import { InvalidResponseKind, AttoError, AttoErrorSet } from "./error.cp";

/// Default internal read buffer size (8 KiB, matching upstream `attohttpc`).
pub const DEFAULT_BUF_SIZE: usize = 8192;

/// Maximum allowed HTTP header block size (64 KiB).
pub const MAX_HEADER_BYTES: usize = 65536;

/// Growable sliding read buffer for incremental HTTP line & header parsing (`parsing::buffers::Buf`).
pub struct ReadBuffer {
    pub allocator: std.mem.Allocator,
    pub data: std.ArrayList(u8),
    pub pos: usize,

    pub static fn init(allocator: std.mem.Allocator): ReadBuffer {
        return ReadBuffer {
            allocator: allocator,
            data: .empty,
            pos: 0,
        };
    }

    pub static fn initCapacity(allocator: std.mem.Allocator, cap: usize): !ReadBuffer {
        let data: std.ArrayList(u8) = .empty;
        try data.ensureTotalCapacity(allocator, cap);
        return ReadBuffer {
            allocator: allocator,
            data: data,
            pos: 0,
        };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    /// Feeds additional bytes from the underlying transport into the buffer.
    pub fn pushBytes(*_, chunk: []const u8): !void {
        if (chunk.len == 0) return;
        try _.data.appendSlice(_.allocator, chunk);
    }

    /// Returns the unread slice currently buffered.
    pub fn unread(): []const u8 {
        if (_.pos >= _.data.items.len) return "";
        return _.data.items[_.pos..];
    }

    /// Returns the number of unread bytes available.
    pub fn unreadLen(): usize {
        if (_.pos >= _.data.items.len) return 0;
        return _.data.items.len - _.pos;
    }

    /// Advances the read cursor by `n` bytes (clamped to available bytes).
    pub fn consume(*_, n: usize) {
        if (_.pos + n >= _.data.items.len) {
            _.pos = _.data.items.len;
        } else {
            _.pos += n;
        }
    }

    /// Compacts consumed bytes from the front of the buffer to reclaim memory.
    pub fn compact(*_) {
        if (_.pos == 0) return;
        const rem = _.unreadLen();
        if (rem == 0) {
            _.data.clearRetainingCapacity();
            _.pos = 0;
            return;
        }
        std.mem.copyForwards(u8, _.data.items[0..rem], _.data.items[_.pos..]);
        _.data.items.len = rem;
        _.pos = 0;
    }

    /// Reads the next CRLF-terminated line (excluding `\r\n`), or returns `null` if incomplete.
    pub fn nextLineCrlf(*_): ([]const u8)? {
        const rem = _.unread();
        const idx = std.mem.indexOf(u8, rem, "\r\n") ?? return null;
        const line = rem[0..idx];
        _.pos += idx + 2;
        return line;
    }

    /// Peeks the next CRLF-terminated line without advancing the cursor.
    pub fn peekLineCrlf(): ([]const u8)? {
        const rem = _.unread();
        const idx = std.mem.indexOf(u8, rem, "\r\n") ?? return null;
        return rem[0..idx];
    }

    /// Reads up to `dst.len` bytes into `dst` and returns the number of bytes copied.
    pub fn readInto(*_, dst: []u8): usize {
        const rem = _.unread();
        const n = if (rem.len < dst.len) rem.len else dst.len;
        if (n > 0) {
            @memcpy(dst[0..n], rem[0..n]);
            _.pos += n;
        }
        return n;
    }

    /// Clears all buffered bytes and resets cursor to 0.
    pub fn reset(*_) {
        _.data.clearRetainingCapacity();
        _.pos = 0;
    }
}

/// Framing mode for `BodyReader` (`src/parsing/body_reader.rs`).
pub enum BodyMode: u8 {
    Empty = 0,
    FixedLength = 1,
    Chunked = 2,
    UntilEof = 3,
}

/// Incremental state machine for chunked transfer decoding.
pub enum ChunkPhase: u8 {
    ReadSize = 0,
    ReadData = 1,
    ReadDataCrlf = 2,
    ReadTrailers = 3,
    Finished = 4,
}

/// Incremental HTTP/1.1 response body reader supporting Empty, FixedLength, Chunked, and UntilEof modes.
pub struct BodyReader {
    pub mode: BodyMode,
    pub remaining_fixed: usize,
    pub chunk_phase: ChunkPhase,
    pub chunk_remaining: usize,
    pub total_bytes_read: usize,
    pub eof: bool,
    pub last_error: AttoError,

    pub static fn initEmpty(): BodyReader {
        return BodyReader {
            mode: BodyMode.Empty,
            remaining_fixed: 0,
            chunk_phase: ChunkPhase.Finished,
            chunk_remaining: 0,
            total_bytes_read: 0,
            eof: true,
            last_error: AttoError.ok(),
        };
    }

    pub static fn initFixed(content_length: usize): BodyReader {
        return BodyReader {
            mode: BodyMode.FixedLength,
            remaining_fixed: content_length,
            chunk_phase: ChunkPhase.Finished,
            chunk_remaining: 0,
            total_bytes_read: 0,
            eof: content_length == 0,
            last_error: AttoError.ok(),
        };
    }

    pub static fn initChunked(): BodyReader {
        return BodyReader {
            mode: BodyMode.Chunked,
            remaining_fixed: 0,
            chunk_phase: ChunkPhase.ReadSize,
            chunk_remaining: 0,
            total_bytes_read: 0,
            eof: false,
            last_error: AttoError.ok(),
        };
    }

    pub static fn initUntilEof(): BodyReader {
        return BodyReader {
            mode: BodyMode.UntilEof,
            remaining_fixed: 0,
            chunk_phase: ChunkPhase.Finished,
            chunk_remaining: 0,
            total_bytes_read: 0,
            eof: false,
            last_error: AttoError.ok(),
        };
    }

    pub fn isEof(): bool {
        return _.eof;
    }

    /// Reads decoded body bytes from `buf` into `dst`. Returns 0 when EOF or awaiting more input.
    pub fn readFromBuffer(*_, buf: *ReadBuffer, dst: []u8): !usize {
        if (_.eof or dst.len == 0) return 0;

        switch (_.mode) {
            BodyMode.Empty => {
                _.eof = true;
                return 0;
            },
            BodyMode.FixedLength => {
                const want = if (dst.len < _.remaining_fixed) dst.len else _.remaining_fixed;
                const n = buf.readInto(dst[0..want]);
                _.remaining_fixed -= n;
                _.total_bytes_read += n;
                if (_.remaining_fixed == 0) _.eof = true;
                return n;
            },
            BodyMode.UntilEof => {
                const n = buf.readInto(dst);
                _.total_bytes_read += n;
                return n;
            },
            BodyMode.Chunked => {
                return _.readChunkedStep(buf, dst);
            },
        }
    }

    fn readChunkedStep(*_, buf: *ReadBuffer, dst: []u8): !usize {
        while (true) {
            switch (_.chunk_phase) {
                ChunkPhase.Finished => {
                    _.eof = true;
                    return 0;
                },
                ChunkPhase.ReadSize => {
                    const line = buf.nextLineCrlf() ?? return 0;
                    let trimmed = line;
                    if (semi := std.mem.indexOfScalar(u8, trimmed, ';')) {
                        trimmed = trimmed[0..semi];
                    }
                    trimmed = std.mem.trim(u8, trimmed, " \t");
                    if (trimmed.len == 0) {
                        _.last_error = AttoError.invalidResponse(InvalidResponseKind.ChunkSize);
                        return AttoErrorSet.InvalidResponse;
                    }
                    const sz = std.fmt.parseInt(usize, trimmed, 16) catch {
                        _.last_error = AttoError.invalidResponse(InvalidResponseKind.ChunkSize);
                        return AttoErrorSet.InvalidResponse;
                    };
                    if (sz == 0) {
                        _.chunk_phase = ChunkPhase.ReadTrailers;
                    } else {
                        _.chunk_remaining = sz;
                        _.chunk_phase = ChunkPhase.ReadData;
                    }
                },
                ChunkPhase.ReadData => {
                    const want = if (dst.len < _.chunk_remaining) dst.len else _.chunk_remaining;
                    const n = buf.readInto(dst[0..want]);
                    if (n == 0) return 0;
                    _.chunk_remaining -= n;
                    _.total_bytes_read += n;
                    if (_.chunk_remaining == 0) {
                        _.chunk_phase = ChunkPhase.ReadDataCrlf;
                    }
                    return n;
                },
                ChunkPhase.ReadDataCrlf => {
                    if (buf.unreadLen() < 2) return 0;
                    const rem = buf.unread();
                    if (rem[0] != '\r' or rem[1] != '\n') {
                        _.last_error = AttoError.invalidResponse(InvalidResponseKind.Chunk);
                        return AttoErrorSet.InvalidResponse;
                    }
                    buf.consume(2);
                    _.chunk_phase = ChunkPhase.ReadSize;
                },
                ChunkPhase.ReadTrailers => {
                    const tline = buf.nextLineCrlf() ?? return 0;
                    if (tline.len == 0) {
                        _.chunk_phase = ChunkPhase.Finished;
                        _.eof = true;
                        return 0;
                    }
                },
            }
        }
    }

    /// Drains all remaining body bytes available in `buf` into an owned slice.
    pub fn readAllFromBufferAlloc(*_, allocator: std.mem.Allocator, buf: *ReadBuffer): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let tmp: [4096]u8 = undefined;
        while (!_.eof) {
            const n = try _.readFromBuffer(buf, tmp[0..]);
            if (n == 0) {
                if (_.mode == BodyMode.UntilEof) {
                    _.eof = true;
                }
                break;
            }
            try out.appendSlice(allocator, tmp[0..n]);
        }
        return out.toOwnedSlice(allocator);
    }
}

export {
    DEFAULT_BUF_SIZE,
    MAX_HEADER_BYTES,
    ReadBuffer,
    BodyMode,
    ChunkPhase,
    BodyReader,
};
