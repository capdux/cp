// libflate — I/O error types and in-memory streaming reader/writer primitives.
// Ported 1:1 from `crates.io/libflate@2.3.2`.

const std = @import("std");

/// Error categories returned by `libflate` encoders and decoders (matching `std::io::ErrorKind`).
pub enum FlateErrorKind {
    None,
    /// Corrupt or malformed DEFLATE/ZLIB/GZIP stream, invalid Huffman code, or checksum mismatch.
    InvalidData,
    /// Input ended before the stream/header/trailer was complete.
    UnexpectedEof,
    /// Non-blocking reader has no more buffered bytes right now; feed more bytes and retry.
    WouldBlock,
    /// Output sink could not accept bytes.
    WriteZero,
    /// Allocation failure.
    OutOfMemory,
}

/// Structured error returned by `libflate` operations.
pub struct FlateError {
    kind: FlateErrorKind;
    message: []const u8;

    pub static fn ok(): FlateError {
        return FlateError { kind: FlateErrorKind.None, message: "" };
    }

    pub static fn invalidData(msg: []const u8): FlateError {
        return FlateError { kind: FlateErrorKind.InvalidData, message: msg };
    }

    pub static fn unexpectedEof(msg: []const u8): FlateError {
        return FlateError { kind: FlateErrorKind.UnexpectedEof, message: msg };
    }

    pub static fn wouldBlock(): FlateError {
        return FlateError { kind: FlateErrorKind.WouldBlock, message: "Would block" };
    }

    pub static fn outOfMemory(): FlateError {
        return FlateError { kind: FlateErrorKind.OutOfMemory, message: "Out of memory" };
    }

    pub fn isOk(): bool {
        return @intFromEnum(_.kind) == @intFromEnum(FlateErrorKind.None);
    }

    pub fn isErr(): bool {
        return !_.isOk();
    }

    pub fn isWouldBlock(): bool {
        return @intFromEnum(_.kind) == @intFromEnum(FlateErrorKind.WouldBlock);
    }

    pub fn isUnexpectedEof(): bool {
        return @intFromEnum(_.kind) == @intFromEnum(FlateErrorKind.UnexpectedEof);
    }

    pub fn isInvalidData(): bool {
        return @intFromEnum(_.kind) == @intFromEnum(FlateErrorKind.InvalidData);
    }
}

/// Result of a byte read operation (`n` bytes read, or `err`).
pub struct ReadResult {
    n: usize;
    err: FlateError;

    pub static fn ok(n: usize): ReadResult {
        return ReadResult { n: n, err: FlateError.ok() };
    }

    pub static fn fail(err: FlateError): ReadResult {
        return ReadResult { n: 0, err: err };
    }

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn isErr(): bool {
        return _.err.isErr();
    }
}

/// In-memory byte stream reader supporting both complete slices (blocking mode)
/// and incremental chunk feeding (non-blocking `WouldBlock` mode).
pub struct ByteReader {
    alloc: std.mem.Allocator;
    owned: bool;
    slice: []const u8;
    buf: std.ArrayListUnmanaged(u8);
    pos: usize;
    eof_reached: bool;

    /// Creates a blocking reader over a borrowed slice `data` (EOF at `data.len`).
    pub static fn fromSlice(alloc: std.mem.Allocator, data: []const u8): ByteReader {
        return ByteReader {
            alloc: alloc,
            owned: false,
            slice: data,
            buf: .empty,
            pos: 0,
            eof_reached: true,
        };
    }

    /// Creates a streaming non-blocking reader that returns `WouldBlock` when
    /// drained until `setEof()` is called.
    pub static fn streaming(alloc: std.mem.Allocator): ByteReader {
        return ByteReader {
            alloc: alloc,
            owned: true,
            slice: "",
            buf: .empty,
            pos: 0,
            eof_reached: false,
        };
    }

    pub fn deinit(*_) {
        if (_.owned) {
            _.buf.deinit(_.alloc);
        }
    }

    /// Appends more input bytes to a streaming reader.
    pub fn feed(*_, chunk: []const u8) {
        if (!_.owned) return;
        // Compact consumed prefix if fully drained
        if (_.pos == _.buf.items.len && _.pos > 0) {
            _.buf.clearRetainingCapacity();
            _.pos = 0;
        }
        _.buf.appendSlice(_.alloc, chunk) catch @panic("libflate: out of memory");
    }

    /// Signals that no more bytes will be fed to this streaming reader.
    pub fn setEof(*_) {
        _.eof_reached = true;
    }

    fn currentSlice(): []const u8 {
        if (_.owned) return _.buf.items;
        return _.slice;
    }

    /// Returns the number of unread bytes currently available.
    pub fn remaining(): usize {
        const s = _.currentSlice();
        if (_.pos >= s.len) return 0;
        return s.len - _.pos;
    }

    /// Reads up to `out.len` bytes into `out`.
    pub fn read(*_, out: []u8): ReadResult {
        if (out.len == 0) return ReadResult.ok(0);
        const s = _.currentSlice();
        if (_.pos >= s.len) {
            if (_.eof_reached) return ReadResult.ok(0);
            return ReadResult.fail(FlateError.wouldBlock());
        }
        const avail = s.len - _.pos;
        const take: usize = if (out.len < avail) out.len else avail;
        let i: usize = 0;
        while (i < take) {
            out[i] = s[_.pos + i];
            i += 1;
        }
        _.pos += take;
        return ReadResult.ok(take);
    }

    /// Reads exactly `out.len` bytes, returning `WouldBlock` or `UnexpectedEof` on shortfall.
    pub fn readExact(*_, out: []u8): FlateError {
        if (out.len == 0) return FlateError.ok();
        const s = _.currentSlice();
        const avail = if (_.pos < s.len) s.len - _.pos else 0;
        if (avail < out.len) {
            if (!_.eof_reached) return FlateError.wouldBlock();
            return FlateError.unexpectedEof("Unexpected EOF while reading exact bytes");
        }
        let i: usize = 0;
        while (i < out.len) {
            out[i] = s[_.pos + i];
            i += 1;
        }
        _.pos += out.len;
        return FlateError.ok();
    }

    /// Reads a single byte.
    pub fn readByte(*_, out_byte: *u8): FlateError {
        let one: [1]u8 = [0];
        const err = _.readExact(one[0..1]);
        if (err.isErr()) return err;
        out_byte.* = one[0];
        return FlateError.ok();
    }
}

/// In-memory byte buffer sink used by `libflate` encoders.
pub struct ByteWriter {
    alloc: std.mem.Allocator;
    buf: std.ArrayListUnmanaged(u8);

    pub static fn init(alloc: std.mem.Allocator): ByteWriter {
        return ByteWriter {
            alloc: alloc,
            buf: .empty,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn writeAll(*_, data: []const u8): FlateError {
        _.buf.appendSlice(_.alloc, data) catch return FlateError.outOfMemory();
        return FlateError.ok();
    }

    pub fn writeByte(*_, b: u8): FlateError {
        _.buf.append(_.alloc, b) catch return FlateError.outOfMemory();
        return FlateError.ok();
    }

    pub fn flush(*_): FlateError {
        return FlateError.ok();
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }
}
