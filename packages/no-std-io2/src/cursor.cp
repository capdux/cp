// packages/no-std-io2/src/cursor.cp — In-memory Cursor<T> (ReadCursor, MutCursor, VecCursor) implementing Read, BufRead, Write, Seek
const std = @import("std");
import {
    IoError,
    ErrorKind,
    SizeResult,
    U64Result,
    UnitResult,
    SliceResult,
    SeekFrom,
    SeekOrigin,
} from "./error.cp";

/// Compute a new seek position given `curPos`, `totalLen`, and `SeekFrom`.
/// Returns `ErrorKind.InvalidInput` on negative position or overflow.
pub fn computeSeekPos(curPos: u64, totalLen: u64, pos: SeekFrom): U64Result {
    switch (pos.origin) {
        .Start => {
            return U64Result.ok(pos.startPos);
        },
        .End => {
            return addSignedOffset(totalLen, pos.delta);
        },
        .Current => {
            return addSignedOffset(curPos, pos.delta);
        },
    }
}

/// Add a signed `i64` delta to an unsigned `u64` base with checked underflow/overflow.
pub fn addSignedOffset(base: u64, delta: i64): U64Result {
    if (delta >= 0) {
        const addend: u64 = @intCast(delta);
        const res = @addWithOverflow(base, addend);
        if (res[1] != 0) {
            return U64Result.fail(IoError.new(.InvalidInput, "invalid seek to an overflowing position"));
        }
        return U64Result.ok(res[0]);
    } else {
        const sub: u64 = @intCast(-delta);
        if (sub > base) {
            return U64Result.fail(IoError.new(.InvalidInput, "invalid seek to a negative or overflowing position"));
        }
        return U64Result.ok(base - sub);
    }
}

/// A read-only `Cursor<&[u8]>` wrapping an in-memory byte slice with `Read`, `BufRead`, and `Seek`.
/// Mirrors `no_std_io2::io::Cursor<&[u8]>`.
pub struct ReadCursor {
    inner: []const u8,
    pos: u64,

    /// Create a new cursor at position 0.
    pub static fn new(data: []const u8): ReadCursor {
        return ReadCursor { inner: data, pos: 0 };
    }

    /// Consume and return the underlying slice.
    pub fn intoInner(): []const u8 {
        return _.inner;
    }

    /// Return a reference to the underlying slice.
    pub fn getRef(): []const u8 {
        return _.inner;
    }

    /// Return the current cursor position in bytes.
    pub fn position(): u64 {
        return _.pos;
    }

    /// Set the cursor position.
    pub fn setPosition(*_, newPos: u64) {
        _.pos = newPos;
    }

    /// Return the remaining unread slice from `pos` to end.
    pub fn remainingSlice(): []const u8 {
        const lenU64: u64 = @intCast(_.inner.len);
        if (_.pos >= lenU64) return _.inner[_.inner.len..];
        const idx: usize = @intCast(_.pos);
        return _.inner[idx..];
    }

    /// Returns true if no bytes remain to be read.
    pub fn isEmpty(): bool {
        return _.pos >= @as(u64, @intCast(_.inner.len));
    }

    /// Return total length of the underlying slice.
    pub fn totalLen(): usize {
        return _.inner.len;
    }

    /// `BufRead::fill_buf` — return the remaining unread bytes without advancing.
    pub fn fillBuf(): SliceResult {
        return SliceResult.ok(_.remainingSlice());
    }

    /// `BufRead::consume` — advance the cursor by `amt` bytes.
    pub fn consume(*_, amt: usize) {
        _.pos += @as(u64, @intCast(amt));
    }

    /// `Read::read` — copy up to `buf.len` bytes into `buf` and advance cursor.
    pub fn read(*_, buf: []u8): SizeResult {
        const rem = _.remainingSlice();
        const n = if (buf.len < rem.len) buf.len else rem.len;
        if (n > 0) {
            @memcpy(buf[0..n], rem[0..n]);
            _.pos += @as(u64, @intCast(n));
        }
        return SizeResult.ok(n);
    }

    /// `Read::read_exact` — fill `buf` completely or fail with `UnexpectedEof`.
    pub fn readExact(*_, buf: []u8): UnitResult {
        const rem = _.remainingSlice();
        if (buf.len > rem.len) {
            _.pos = @intCast(_.inner.len);
            return UnitResult.fail(IoError.new(.UnexpectedEof, "failed to fill whole buffer"));
        }
        if (buf.len > 0) {
            @memcpy(buf, rem[0..buf.len]);
            _.pos += @as(u64, @intCast(buf.len));
        }
        return UnitResult.ok();
    }

    /// `Read::read_to_end` — append all remaining bytes into `out`.
    pub fn readToEnd(*_, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        const rem = _.remainingSlice();
        if (rem.len == 0) return SizeResult.ok(0);
        out.appendSlice(allocator, rem) catch {
            return SizeResult.failKind(.OutOfMemory);
        };
        _.pos += @as(u64, @intCast(rem.len));
        return SizeResult.ok(rem.len);
    }

    /// `BufRead::read_until` — read bytes into `out` until `delim` (inclusive) or EOF.
    pub fn readUntil(
        *_,
        delim: u8,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): SizeResult {
        const rem = _.remainingSlice();
        if (rem.len == 0) return SizeResult.ok(0);
        let take: usize = rem.len;
        let i: usize = 0;
        while (i < rem.len) {
            if (rem[i] == delim) {
                take = i + 1;
                break;
            }
            i += 1;
        }
        out.appendSlice(allocator, rem[0..take]) catch {
            return SizeResult.failKind(.OutOfMemory);
        };
        _.pos += @as(u64, @intCast(take));
        return SizeResult.ok(take);
    }

    /// `BufRead::read_line` — read bytes until `\n` (inclusive) or EOF.
    pub fn readLine(*_, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        return _.readUntil('\n', out, allocator);
    }

    /// `Seek::seek` — reposition the cursor.
    pub fn seek(*_, pos: SeekFrom): U64Result {
        const next = computeSeekPos(_.pos, @intCast(_.inner.len), pos);
        if (next.isErr()) return next;
        _.pos = next.value;
        return next;
    }

    /// `Seek::rewind` — reset cursor to 0.
    pub fn rewind(*_): UnitResult {
        _.pos = 0;
        return UnitResult.ok();
    }

    /// `Seek::stream_position` — return current position.
    pub fn streamPosition(): U64Result {
        return U64Result.ok(_.pos);
    }

    /// `Seek::stream_len` — return total length in bytes.
    pub fn streamLen(): U64Result {
        return U64Result.ok(@intCast(_.inner.len));
    }
}

/// A mutable fixed-capacity `Cursor<&mut [u8]>` supporting `Read`, `BufRead`, `Write`, and `Seek`.
/// Mirrors `no_std_io2::io::Cursor<&mut [u8]>`.
pub struct MutCursor {
    inner: []u8,
    pos: u64,

    pub static fn new(buf: []u8): MutCursor {
        return MutCursor { inner: buf, pos: 0 };
    }

    pub fn getRef(): []const u8 {
        return _.inner;
    }

    pub fn getMut(*_): []u8 {
        return _.inner;
    }

    pub fn intoInner(): []u8 {
        return _.inner;
    }

    pub fn position(): u64 {
        return _.pos;
    }

    pub fn setPosition(*_, newPos: u64) {
        _.pos = newPos;
    }

    pub fn remainingSlice(): []const u8 {
        const lenU64: u64 = @intCast(_.inner.len);
        if (_.pos >= lenU64) return _.inner[_.inner.len..];
        const idx: usize = @intCast(_.pos);
        return _.inner[idx..];
    }

    pub fn writtenSlice(): []const u8 {
        const idx: usize = if (_.pos >= @as(u64, @intCast(_.inner.len))) _.inner.len else @intCast(_.pos);
        return _.inner[0..idx];
    }

    pub fn isEmpty(): bool {
        return _.pos >= @as(u64, @intCast(_.inner.len));
    }

    pub fn fillBuf(): SliceResult {
        return SliceResult.ok(_.remainingSlice());
    }

    pub fn consume(*_, amt: usize) {
        _.pos += @as(u64, @intCast(amt));
    }

    pub fn read(*_, buf: []u8): SizeResult {
        const rem = _.remainingSlice();
        const n = if (buf.len < rem.len) buf.len else rem.len;
        if (n > 0) {
            @memcpy(buf[0..n], rem[0..n]);
            _.pos += @as(u64, @intCast(n));
        }
        return SizeResult.ok(n);
    }

    pub fn readExact(*_, buf: []u8): UnitResult {
        const rem = _.remainingSlice();
        if (buf.len > rem.len) {
            _.pos = @intCast(_.inner.len);
            return UnitResult.failKind(.UnexpectedEof);
        }
        if (buf.len > 0) {
            @memcpy(buf, rem[0..buf.len]);
            _.pos += @as(u64, @intCast(buf.len));
        }
        return UnitResult.ok();
    }

    /// `Write::write` — write as many bytes as fit into the fixed slice starting at `pos`.
    pub fn write(*_, data: []const u8): SizeResult {
        const lenU64: u64 = @intCast(_.inner.len);
        if (_.pos >= lenU64) return SizeResult.ok(0);
        const start: usize = @intCast(_.pos);
        const avail = _.inner.len - start;
        const n = if (data.len < avail) data.len else avail;
        if (n > 0) {
            @memcpy(_.inner[start..start + n], data[0..n]);
            _.pos += @as(u64, @intCast(n));
        }
        return SizeResult.ok(n);
    }

    /// `Write::write_all` — write all bytes or fail with `WriteZero`.
    pub fn writeAll(*_, data: []const u8): UnitResult {
        const res = _.write(data);
        if (err := res.err) return UnitResult.fail(err);
        if (res.value < data.len) {
            return UnitResult.fail(IoError.new(.WriteZero, "failed to write whole buffer"));
        }
        return UnitResult.ok();
    }

    pub fn flush(*_): UnitResult {
        return UnitResult.ok();
    }

    pub fn seek(*_, pos: SeekFrom): U64Result {
        const next = computeSeekPos(_.pos, @intCast(_.inner.len), pos);
        if (next.isErr()) return next;
        _.pos = next.value;
        return next;
    }

    pub fn rewind(*_): UnitResult {
        _.pos = 0;
        return UnitResult.ok();
    }
}

/// A growable heap-backed `Cursor<Vec<u8>>` supporting `Read`, `BufRead`, `Write` (auto-growing with zero-fill on seek past end), and `Seek`.
/// Mirrors `no_std_io2::io::Cursor<alloc::vec::Vec<u8>>`.
pub struct VecCursor {
    buf: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
    pos: u64,

    pub static fn init(allocator: std.mem.Allocator): VecCursor {
        return VecCursor {
            buf: std.ArrayListUnmanaged(u8).empty,
            allocator: allocator,
            pos: 0,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, initial: []const u8): VecCursor? {
        let c = VecCursor.init(allocator);
        if (initial.len > 0) {
            c.buf.appendSlice(allocator, initial) catch return null;
        }
        return c;
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn getRef(): []const u8 {
        return _.buf.items;
    }

    pub fn position(): u64 {
        return _.pos;
    }

    pub fn setPosition(*_, newPos: u64) {
        _.pos = newPos;
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn isEmpty(): bool {
        return _.pos >= @as(u64, @intCast(_.buf.items.len));
    }

    pub fn remainingSlice(): []const u8 {
        const lenU64: u64 = @intCast(_.buf.items.len);
        if (_.pos >= lenU64) return _.buf.items[_.buf.items.len..];
        const idx: usize = @intCast(_.pos);
        return _.buf.items[idx..];
    }

    pub fn fillBuf(): SliceResult {
        return SliceResult.ok(_.remainingSlice());
    }

    pub fn consume(*_, amt: usize) {
        _.pos += @as(u64, @intCast(amt));
    }

    pub fn read(*_, out: []u8): SizeResult {
        const rem = _.remainingSlice();
        const n = if (out.len < rem.len) out.len else rem.len;
        if (n > 0) {
            @memcpy(out[0..n], rem[0..n]);
            _.pos += @as(u64, @intCast(n));
        }
        return SizeResult.ok(n);
    }

    pub fn readExact(*_, out: []u8): UnitResult {
        const rem = _.remainingSlice();
        if (out.len > rem.len) {
            _.pos = @intCast(_.buf.items.len);
            return UnitResult.failKind(.UnexpectedEof);
        }
        if (out.len > 0) {
            @memcpy(out, rem[0..out.len]);
            _.pos += @as(u64, @intCast(out.len));
        }
        return UnitResult.ok();
    }

    /// `Write::write` — zero-fills any gap if `pos > len` and writes `data`.
    pub fn write(*_, data: []const u8): SizeResult {
        const start: usize = @intCast(_.pos);
        const end = start + data.len;
        if (start > _.buf.items.len) {
            const oldLen = _.buf.items.len;
            _.buf.resize(_.allocator, end) catch {
                return SizeResult.failKind(.OutOfMemory);
            };
            @memset(_.buf.items[oldLen..start], 0);
        } else if (end > _.buf.items.len) {
            _.buf.resize(_.allocator, end) catch {
                return SizeResult.failKind(.OutOfMemory);
            };
        }
        if (data.len > 0) {
            @memcpy(_.buf.items[start..end], data);
        }
        _.pos = @intCast(end);
        return SizeResult.ok(data.len);
    }

    pub fn writeAll(*_, data: []const u8): UnitResult {
        const res = _.write(data);
        if (err := res.err) return UnitResult.fail(err);
        return UnitResult.ok();
    }

    pub fn flush(*_): UnitResult {
        return UnitResult.ok();
    }

    pub fn seek(*_, pos: SeekFrom): U64Result {
        const next = computeSeekPos(_.pos, @intCast(_.buf.items.len), pos);
        if (next.isErr()) return next;
        _.pos = next.value;
        return next;
    }

    pub fn rewind(*_): UnitResult {
        _.pos = 0;
        return UnitResult.ok();
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.pos = 0;
    }
}
