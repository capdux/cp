// packages/no-std-io2/src/traits.cp — Dynamic Read/Write/Seek interfaces (AnyReader, AnyWriter, AnySeeker) and standard combinators (Empty, Repeat, Sink, Chain, Take, Bytes, Split, Lines, Tee, Counting)
const std = @import("std");
import {
    IoError,
    ErrorKind,
    SizeResult,
    U64Result,
    UnitResult,
    ByteResult,
    SliceResult,
    SeekFrom,
    Initializer,
} from "./error.cp";
import {
    ReadCursor,
    MutCursor,
    VecCursor,
} from "./cursor.cp";
import {
    memchr,
    isValidUtf8,
} from "./util.cp";

/// Type-erased `Read` interface (mirrors `&mut dyn no_std_io2::io::Read`).
pub struct AnyReader {
    pub ctx: *anyopaque,
    pub readFn: *const fn (*anyopaque, []u8) SizeResult,

    pub static fn init(ctx: *anyopaque, readFn: *const fn (*anyopaque, []u8) SizeResult): AnyReader {
        return AnyReader { ctx: ctx, readFn: readFn };
    }

    /// Construct an `AnyReader` from a `*ReadCursor`.
    pub static fn fromReadCursor(c: *ReadCursor): AnyReader {
        return AnyReader {
            ctx: unsafe { @ptrCast(c) },
            readFn: readCursorReadThunk,
        };
    }

    /// Construct an `AnyReader` from a `*MutCursor`.
    pub static fn fromMutCursor(c: *MutCursor): AnyReader {
        return AnyReader {
            ctx: unsafe { @ptrCast(c) },
            readFn: mutCursorReadThunk,
        };
    }

    /// Construct an `AnyReader` from a `*VecCursor`.
    pub static fn fromVecCursor(c: *VecCursor): AnyReader {
        return AnyReader {
            ctx: unsafe { @ptrCast(c) },
            readFn: vecCursorReadThunk,
        };
    }

    /// Pull some bytes from this source into `buf`, returning how many bytes were read.
    pub fn read(buf: []u8): SizeResult {
        return _.readFn(_.ctx, buf);
    }

    /// Read the exact number of bytes required to fill `buf`.
    pub fn readExact(buf: []u8): UnitResult {
        let filled: usize = 0;
        while (filled < buf.len) {
            const r = _.read(buf[filled..]);
            if (err := r.err) {
                if (err.isKind(.Interrupted)) continue;
                return UnitResult.fail(err);
            }
            if (r.value == 0) {
                return UnitResult.fail(IoError.new(.UnexpectedEof, "failed to fill whole buffer"));
            }
            filled += r.value;
        }
        return UnitResult.ok();
    }

    /// Read all bytes until EOF, appending into `out`.
    pub fn readToEnd(out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        let total: usize = 0;
        let chunk: [512]u8 = std.mem.zeroes([512]u8);
        while (true) {
            const r = _.read(chunk[0..]);
            if (err := r.err) {
                if (err.isKind(.Interrupted)) continue;
                return SizeResult.fail(err);
            }
            if (r.value == 0) return SizeResult.ok(total);
            out.appendSlice(allocator, chunk[0..r.value]) catch {
                return SizeResult.failKind(.OutOfMemory);
            };
            total += r.value;
        }
    }

    /// Read all bytes until EOF, validating UTF-8 and appending into `out`.
    pub fn readToString(out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        const startLen = out.items.len;
        const r = _.readToEnd(out, allocator);
        if (r.isErr()) return r;
        if (!isValidUtf8(out.items[startLen..])) {
            out.items.len = startLen;
            return SizeResult.fail(IoError.new(.InvalidData, "stream did not contain valid UTF-8"));
        }
        return r;
    }

    /// Return a `BytesIter` yielding one byte at a time.
    pub fn bytes(): BytesIter {
        return BytesIter.init(_);
    }

    /// Return a `TakeReader` limiting reads to `limit` bytes.
    pub fn take(limit: u64): TakeReader {
        return TakeReader.init(_, limit);
    }

    /// Return a `ChainReader` chaining this reader followed by `next`.
    pub fn chain(next: AnyReader): ChainReader {
        return ChainReader.init(_, next);
    }
}

fn readCursorReadThunk(ctx: *anyopaque, buf: []u8): SizeResult {
    const c: *ReadCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.read(buf);
}

fn mutCursorReadThunk(ctx: *anyopaque, buf: []u8): SizeResult {
    const c: *MutCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.read(buf);
}

fn vecCursorReadThunk(ctx: *anyopaque, buf: []u8): SizeResult {
    const c: *VecCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.read(buf);
}

/// Type-erased `Write` interface (mirrors `&mut dyn no_std_io2::io::Write`).
pub struct AnyWriter {
    pub ctx: *anyopaque,
    pub writeFn: *const fn (*anyopaque, []const u8) SizeResult,
    pub flushFn: *const fn (*anyopaque) UnitResult,

    pub static fn init(
        ctx: *anyopaque,
        writeFn: *const fn (*anyopaque, []const u8) SizeResult,
        flushFn: *const fn (*anyopaque) UnitResult,
    ): AnyWriter {
        return AnyWriter {
            ctx: ctx,
            writeFn: writeFn,
            flushFn: flushFn,
        };
    }

    pub static fn fromMutCursor(c: *MutCursor): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(c) },
            writeFn: mutCursorWriteThunk,
            flushFn: mutCursorFlushThunk,
        };
    }

    pub static fn fromVecCursor(c: *VecCursor): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(c) },
            writeFn: vecCursorWriteThunk,
            flushFn: vecCursorFlushThunk,
        };
    }

    /// Write a buffer into this writer, returning how many bytes were written.
    pub fn write(data: []const u8): SizeResult {
        return _.writeFn(_.ctx, data);
    }

    /// Flush this output stream.
    pub fn flush(): UnitResult {
        return _.flushFn(_.ctx);
    }

    /// Attempt to write an entire buffer into this writer.
    pub fn writeAll(data: []const u8): UnitResult {
        let offset: usize = 0;
        while (offset < data.len) {
            const w = _.write(data[offset..]);
            if (err := w.err) {
                if (err.isKind(.Interrupted)) continue;
                return UnitResult.fail(err);
            }
            if (w.value == 0) {
                return UnitResult.fail(IoError.new(.WriteZero, "failed to write whole buffer"));
            }
            offset += w.value;
        }
        return UnitResult.ok();
    }
}

fn mutCursorWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const c: *MutCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.write(data);
}

fn mutCursorFlushThunk(ctx: *anyopaque): UnitResult {
    const c: *MutCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.flush();
}

fn vecCursorWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const c: *VecCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.write(data);
}

fn vecCursorFlushThunk(ctx: *anyopaque): UnitResult {
    const c: *VecCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.flush();
}

/// Type-erased `Seek` interface (mirrors `&mut dyn no_std_io2::io::Seek`).
pub struct AnySeeker {
    pub ctx: *anyopaque,
    pub seekFn: *const fn (*anyopaque, SeekFrom) U64Result,

    pub static fn fromReadCursor(c: *ReadCursor): AnySeeker {
        return AnySeeker { ctx: unsafe { @ptrCast(c) }, seekFn: readCursorSeekThunk };
    }

    pub static fn fromMutCursor(c: *MutCursor): AnySeeker {
        return AnySeeker { ctx: unsafe { @ptrCast(c) }, seekFn: mutCursorSeekThunk };
    }

    pub static fn fromVecCursor(c: *VecCursor): AnySeeker {
        return AnySeeker { ctx: unsafe { @ptrCast(c) }, seekFn: vecCursorSeekThunk };
    }

    pub fn seek(pos: SeekFrom): U64Result {
        return _.seekFn(_.ctx, pos);
    }

    pub fn rewind(): UnitResult {
        const res = _.seek(SeekFrom.start(0));
        if (err := res.err) return UnitResult.fail(err);
        return UnitResult.ok();
    }

    pub fn streamPosition(): U64Result {
        return _.seek(SeekFrom.current(0));
    }

    pub fn seekRelative(offset: i64): UnitResult {
        const res = _.seek(SeekFrom.current(offset));
        if (err := res.err) return UnitResult.fail(err);
        return UnitResult.ok();
    }
}

fn readCursorSeekThunk(ctx: *anyopaque, pos: SeekFrom): U64Result {
    const c: *ReadCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.seek(pos);
}

fn mutCursorSeekThunk(ctx: *anyopaque, pos: SeekFrom): U64Result {
    const c: *MutCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.seek(pos);
}

fn vecCursorSeekThunk(ctx: *anyopaque, pos: SeekFrom): U64Result {
    const c: *VecCursor = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.seek(pos);
}

/// Copy all bytes from `AnyReader` to `AnyWriter` using a 1024-byte stack buffer.
pub fn copyAny(reader: AnyReader, writer: AnyWriter): U64Result {
    let buf: [1024]u8 = std.mem.zeroes([1024]u8);
    let total: u64 = 0;
    while (true) {
        const r = reader.read(buf[0..]);
        if (err := r.err) {
            if (err.isKind(.Interrupted)) continue;
            return U64Result.fail(err);
        }
        if (r.value == 0) return U64Result.ok(total);
        const w = writer.writeAll(buf[0..r.value]);
        if (err := w.err) return U64Result.fail(err);
        total += @as(u64, @intCast(r.value));
    }
}

// ============================================================================
// Standard Combinators: BytesIter, ChainReader, TakeReader, Empty, Repeat, Sink
// ============================================================================

/// An iterator over `u8` values of a reader (mirrors `no_std_io2::io::Bytes<R>`).
pub struct BytesIter {
    inner: AnyReader,

    pub static fn init(inner: AnyReader): BytesIter {
        return BytesIter { inner: inner };
    }

    pub fn next(*_): ByteResult {
        let one: [1]u8 = std.mem.zeroes([1]u8);
        while (true) {
            const r = _.inner.read(one[0..]);
            if (err := r.err) {
                if (err.isKind(.Interrupted)) continue;
                return ByteResult.fail(err);
            }
            if (r.value == 0) return ByteResult.eof();
            return ByteResult.some(one[0]);
        }
    }
}

/// Adaptor to chain together two readers (mirrors `no_std_io2::io::Chain<T, U>`).
pub struct ChainReader {
    first: AnyReader,
    second: AnyReader,
    doneFirst: bool,

    pub static fn init(first: AnyReader, second: AnyReader): ChainReader {
        return ChainReader {
            first: first,
            second: second,
            doneFirst: false,
        };
    }

    pub fn read(*_, buf: []u8): SizeResult {
        if (!_.doneFirst) {
            const r = _.first.read(buf);
            if (r.isErr()) return r;
            if (r.value == 0 and buf.len > 0) {
                _.doneFirst = true;
            } else {
                return r;
            }
        }
        return _.second.read(buf);
    }

    pub fn isDoneFirst(): bool {
        return _.doneFirst;
    }

    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: chainReadThunk };
    }
}

fn chainReadThunk(ctx: *anyopaque, buf: []u8): SizeResult {
    const c: *ChainReader = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.read(buf);
}

/// Reader adaptor which limits the bytes read from an underlying reader
/// (mirrors `no_std_io2::io::Take<T>`).
pub struct TakeReader {
    inner: AnyReader,
    remaining: u64,

    pub static fn init(inner: AnyReader, maxBytes: u64): TakeReader {
        return TakeReader {
            inner: inner,
            remaining: maxBytes,
        };
    }

    pub fn limit(): u64 {
        return _.remaining;
    }

    pub fn setLimit(*_, newLimit: u64) {
        _.remaining = newLimit;
    }

    pub fn read(*_, buf: []u8): SizeResult {
        if (_.remaining == 0 or buf.len == 0) return SizeResult.ok(0);
        const maxU64: u64 = if (@as(u64, @intCast(buf.len)) < _.remaining) @as(u64, @intCast(buf.len)) else _.remaining;
        const maxLen: usize = @intCast(maxU64);
        const r = _.inner.read(buf[0..maxLen]);
        if (r.isOk()) {
            _.remaining -= @as(u64, @intCast(r.value));
        }
        return r;
    }

    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: takeReadThunk };
    }
}

fn takeReadThunk(ctx: *anyopaque, buf: []u8): SizeResult {
    const t: *TakeReader = unsafe { @ptrCast(@alignCast(ctx)) };
    return t.read(buf);
}

/// A reader which is always at EOF (mirrors `std::io::Empty`).
pub struct EmptyReader {
    dummy: u8,

    pub static fn init(): EmptyReader {
        return EmptyReader { dummy: 0 };
    }

    pub fn read(buf: []u8): SizeResult {
        * = buf;
        return SizeResult.ok(0);
    }

    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: emptyReadThunk };
    }
}

fn emptyReadThunk(ctx: *anyopaque, buf: []u8): SizeResult {
    * = ctx;
    * = buf;
    return SizeResult.ok(0);
}

/// A reader which yields one byte over and over and over (mirrors `std::io::Repeat`).
pub struct RepeatReader {
    byte: u8,

    pub static fn init(byte: u8): RepeatReader {
        return RepeatReader { byte: byte };
    }

    pub fn read(buf: []u8): SizeResult {
        if (buf.len > 0) {
            @memset(buf, _.byte);
        }
        return SizeResult.ok(buf.len);
    }

    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: repeatReadThunk };
    }
}

fn repeatReadThunk(ctx: *anyopaque, buf: []u8): SizeResult {
    const r: *RepeatReader = unsafe { @ptrCast(@alignCast(ctx)) };
    return r.read(buf);
}

/// A writer which will move data into the void (mirrors `std::io::Sink`).
pub struct SinkWriter {
    discarded: u64,

    pub static fn init(): SinkWriter {
        return SinkWriter { discarded: 0 };
    }

    pub fn write(*_, data: []const u8): SizeResult {
        _.discarded += @as(u64, @intCast(data.len));
        return SizeResult.ok(data.len);
    }

    pub fn flush(*_): UnitResult {
        return UnitResult.ok();
    }

    pub fn bytesDiscarded(): u64 {
        return _.discarded;
    }

    pub fn asWriter(*_): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(_) },
            writeFn: sinkWriteThunk,
            flushFn: sinkFlushThunk,
        };
    }
}

fn sinkWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const s: *SinkWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return s.write(data);
}

fn sinkFlushThunk(ctx: *anyopaque): UnitResult {
    * = ctx;
    return UnitResult.ok();
}

/// Counting reader wrapper tracking total bytes read.
pub struct CountingReader {
    inner: AnyReader,
    bytesRead: u64,

    pub static fn init(inner: AnyReader): CountingReader {
        return CountingReader { inner: inner, bytesRead: 0 };
    }

    pub fn read(*_, buf: []u8): SizeResult {
        const r = _.inner.read(buf);
        if (r.isOk()) {
            _.bytesRead += @as(u64, @intCast(r.value));
        }
        return r;
    }

    pub fn count(): u64 {
        return _.bytesRead;
    }

    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: countingReadThunk };
    }
}

fn countingReadThunk(ctx: *anyopaque, buf: []u8): SizeResult {
    const c: *CountingReader = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.read(buf);
}

/// Counting writer wrapper tracking total bytes written and flush count.
pub struct CountingWriter {
    inner: AnyWriter,
    bytesWritten: u64,
    flushes: u64,

    pub static fn init(inner: AnyWriter): CountingWriter {
        return CountingWriter { inner: inner, bytesWritten: 0, flushes: 0 };
    }

    pub fn write(*_, data: []const u8): SizeResult {
        const w = _.inner.write(data);
        if (w.isOk()) {
            _.bytesWritten += @as(u64, @intCast(w.value));
        }
        return w;
    }

    pub fn flush(*_): UnitResult {
        _.flushes += 1;
        return _.inner.flush();
    }

    pub fn count(): u64 {
        return _.bytesWritten;
    }

    pub fn flushCount(): u64 {
        return _.flushes;
    }

    pub fn asWriter(*_): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(_) },
            writeFn: countingWriteThunk,
            flushFn: countingFlushThunk,
        };
    }
}

fn countingWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const c: *CountingWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.write(data);
}

fn countingFlushThunk(ctx: *anyopaque): UnitResult {
    const c: *CountingWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return c.flush();
}

/// Tee reader that mirrors every byte read from `reader` into `writer`.
pub struct TeeReader {
    reader: AnyReader,
    writer: AnyWriter,

    pub static fn init(reader: AnyReader, writer: AnyWriter): TeeReader {
        return TeeReader { reader: reader, writer: writer };
    }

    pub fn read(*_, buf: []u8): SizeResult {
        const r = _.reader.read(buf);
        if (r.isErr() or r.value == 0) return r;
        const w = _.writer.writeAll(buf[0..r.value]);
        if (err := w.err) return SizeResult.fail(err);
        return r;
    }

    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: teeReadThunk };
    }
}

fn teeReadThunk(ctx: *anyopaque, buf: []u8): SizeResult {
    const t: *TeeReader = unsafe { @ptrCast(@alignCast(ctx)) };
    return t.read(buf);
}
