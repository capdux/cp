// packages/no-std-io2/src/impls.cp — SliceReader, SliceWriter, VecWriter, RingBufferIo, LimitedWriter, BroadcastWriter, ChunkedReader
// Mirrors `no_std_io2::io::impls` plus zero-alloc embedded/no_std streaming primitives.
const std = @import("std");
import {
    IoError,
    ErrorKind,
    SizeResult,
    UnitResult,
    SliceResult,
} from "./error.cp";
import {
    AnyReader,
    AnyWriter,
} from "./traits.cp";
import {
    memchr,
} from "./util.cp";

/// Direct slice reader mirroring `impl Read + BufRead for &[u8]`.
/// Advances its internal slice window in-place as bytes are consumed.
pub struct SliceReader {
    pub slice: []const u8,

    pub static fn init(data: []const u8): SliceReader {
        return SliceReader { slice: data };
    }

    pub fn remaining(): usize {
        return _.slice.len;
    }

    pub fn isEmpty(): bool {
        return _.slice.len == 0;
    }

    pub fn fillBuf(): SliceResult {
        return SliceResult.ok(_.slice);
    }

    pub fn consume(*_, amt: usize) {
        const step = if (amt < _.slice.len) amt else _.slice.len;
        _.slice = _.slice[step..];
    }

    pub fn read(*_, out: []u8): SizeResult {
        const n = if (out.len < _.slice.len) out.len else _.slice.len;
        if (n > 0) {
            @memcpy(out[0..n], _.slice[0..n]);
            _.slice = _.slice[n..];
        }
        return SizeResult.ok(n);
    }

    pub fn readExact(*_, out: []u8): UnitResult {
        if (out.len > _.slice.len) {
            _.slice = _.slice[_.slice.len..];
            return UnitResult.fail(IoError.new(.UnexpectedEof, "failed to fill whole buffer"));
        }
        if (out.len > 0) {
            @memcpy(out, _.slice[0..out.len]);
            _.slice = _.slice[out.len..];
        }
        return UnitResult.ok();
    }

    pub fn readUntil(*_, delim: u8, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        if (_.slice.len == 0) return SizeResult.ok(0);
        let take: usize = _.slice.len;
        if (idx := memchr(delim, _.slice)) {
            take = idx + 1;
        }
        out.appendSlice(allocator, _.slice[0..take]) catch {
            return SizeResult.failKind(.OutOfMemory);
        };
        _.slice = _.slice[take..];
        return SizeResult.ok(take);
    }

    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: sliceReaderReadThunk };
    }
}

fn sliceReaderReadThunk(ctx: *anyopaque, out: []u8): SizeResult {
    const r: *SliceReader = unsafe { @ptrCast(@alignCast(ctx)) };
    return r.read(out);
}

/// Direct mutable slice writer mirroring `impl Write for &mut [u8]`.
/// Shrinks its remaining slice window as bytes are written.
pub struct SliceWriter {
    pub slice: []u8,
    pub totalWritten: usize,

    pub static fn init(buf: []u8): SliceWriter {
        return SliceWriter { slice: buf, totalWritten: 0 };
    }

    pub fn remaining(): usize {
        return _.slice.len;
    }

    pub fn writtenCount(): usize {
        return _.totalWritten;
    }

    pub fn write(*_, data: []const u8): SizeResult {
        const n = if (data.len < _.slice.len) data.len else _.slice.len;
        if (n > 0) {
            @memcpy(_.slice[0..n], data[0..n]);
            _.slice = _.slice[n..];
            _.totalWritten += n;
        }
        return SizeResult.ok(n);
    }

    pub fn writeAll(*_, data: []const u8): UnitResult {
        if (data.len > _.slice.len) {
            const n = _.slice.len;
            if (n > 0) {
                @memcpy(_.slice[0..n], data[0..n]);
                _.slice = _.slice[n..];
                _.totalWritten += n;
            }
            return UnitResult.fail(IoError.new(.WriteZero, "failed to write whole buffer"));
        }
        if (data.len > 0) {
            @memcpy(_.slice[0..data.len], data);
            _.slice = _.slice[data.len..];
            _.totalWritten += data.len;
        }
        return UnitResult.ok();
    }

    pub fn flush(*_): UnitResult {
        return UnitResult.ok();
    }

    pub fn asWriter(*_): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(_) },
            writeFn: sliceWriterWriteThunk,
            flushFn: sliceWriterFlushThunk,
        };
    }
}

fn sliceWriterWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const w: *SliceWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return w.write(data);
}

fn sliceWriterFlushThunk(ctx: *anyopaque): UnitResult {
    * = ctx;
    return UnitResult.ok();
}

/// Growable `Vec<u8>` writer mirroring `impl Write for alloc::vec::Vec<u8>`.
pub struct VecWriter {
    pub buf: std.ArrayListUnmanaged(u8),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): VecWriter {
        return VecWriter {
            buf: std.ArrayListUnmanaged(u8).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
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

    pub fn write(*_, data: []const u8): SizeResult {
        _.buf.appendSlice(_.allocator, data) catch {
            return SizeResult.failKind(.OutOfMemory);
        };
        return SizeResult.ok(data.len);
    }

    pub fn writeAll(*_, data: []const u8): UnitResult {
        const r = _.write(data);
        if (err := r.err) return UnitResult.fail(err);
        return UnitResult.ok();
    }

    pub fn writeByte(*_, b: u8): UnitResult {
        _.buf.append(_.allocator, b) catch {
            return UnitResult.failKind(.OutOfMemory);
        };
        return UnitResult.ok();
    }

    pub fn flush(*_): UnitResult {
        return UnitResult.ok();
    }

    pub fn asWriter(*_): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(_) },
            writeFn: vecWriterWriteThunk,
            flushFn: vecWriterFlushThunk,
        };
    }
}

fn vecWriterWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const w: *VecWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return w.write(data);
}

fn vecWriterFlushThunk(ctx: *anyopaque): UnitResult {
    * = ctx;
    return UnitResult.ok();
}

/// Fixed-capacity stack circular FIFO buffer implementing both `AnyReader` and `AnyWriter`
/// with zero heap allocation (ideal for `no_std` embedded streams).
pub const RING_BUFFER_CAP: usize = 2048;

pub struct RingBufferIo {
    buf: [RING_BUFFER_CAP]u8,
    head: usize,
    tail: usize,
    count: usize,
    cap: usize,

    pub static fn init(maxCap: usize): RingBufferIo {
        const effCap = if (maxCap == 0) 1 else if (maxCap > RING_BUFFER_CAP) RING_BUFFER_CAP else maxCap;
        return RingBufferIo {
            buf: std.mem.zeroes([RING_BUFFER_CAP]u8),
            head: 0,
            tail: 0,
            count: 0,
            cap: effCap,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn capacity(): usize {
        return _.cap;
    }

    pub fn freeSpace(): usize {
        return _.cap - _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn isFull(): bool {
        return _.count == _.cap;
    }

    pub fn clear(*_) {
        _.head = 0;
        _.tail = 0;
        _.count = 0;
    }

    pub fn write(*_, data: []const u8): SizeResult {
        const avail = _.cap - _.count;
        const n = if (data.len < avail) data.len else avail;
        let i: usize = 0;
        while (i < n) {
            _.buf[_.tail] = data[i];
            _.tail = (_.tail + 1) % _.cap;
            i += 1;
        }
        _.count += n;
        return SizeResult.ok(n);
    }

    pub fn read(*_, out: []u8): SizeResult {
        const n = if (out.len < _.count) out.len else _.count;
        let i: usize = 0;
        while (i < n) {
            out[i] = _.buf[_.head];
            _.head = (_.head + 1) % _.cap;
            i += 1;
        }
        _.count -= n;
        return SizeResult.ok(n);
    }

    pub fn peek(offset: usize): u8? {
        if (offset >= _.count) return null;
        return _.buf[(_.head + offset) % _.cap];
    }

    pub fn flush(*_): UnitResult {
        return UnitResult.ok();
    }

    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: ringReadThunk };
    }

    pub fn asWriter(*_): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(_) },
            writeFn: ringWriteThunk,
            flushFn: ringFlushThunk,
        };
    }
}

fn ringReadThunk(ctx: *anyopaque, out: []u8): SizeResult {
    const rb: *RingBufferIo = unsafe { @ptrCast(@alignCast(ctx)) };
    return rb.read(out);
}

fn ringWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const rb: *RingBufferIo = unsafe { @ptrCast(@alignCast(ctx)) };
    return rb.write(data);
}

fn ringFlushThunk(ctx: *anyopaque): UnitResult {
    * = ctx;
    return UnitResult.ok();
}

/// Writer wrapper that caps total bytes written to `maxBytes`.
pub struct LimitedWriter {
    inner: AnyWriter,
    remaining: usize,

    pub static fn init(inner: AnyWriter, maxBytes: usize): LimitedWriter {
        return LimitedWriter { inner: inner, remaining: maxBytes };
    }

    pub fn remainingBytes(): usize {
        return _.remaining;
    }

    pub fn write(*_, data: []const u8): SizeResult {
        if (_.remaining == 0 or data.len == 0) return SizeResult.ok(0);
        const n = if (data.len < _.remaining) data.len else _.remaining;
        const w = _.inner.write(data[0..n]);
        if (w.isOk()) {
            _.remaining -= w.value;
        }
        return w;
    }

    pub fn flush(*_): UnitResult {
        return _.inner.flush();
    }

    pub fn asWriter(*_): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(_) },
            writeFn: limitedWriteThunk,
            flushFn: limitedFlushThunk,
        };
    }
}

fn limitedWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const lw: *LimitedWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return lw.write(data);
}

fn limitedFlushThunk(ctx: *anyopaque): UnitResult {
    const lw: *LimitedWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return lw.flush();
}

/// Fan-out writer that forwards every write and flush to two `AnyWriter` destinations.
pub struct BroadcastWriter {
    first: AnyWriter,
    second: AnyWriter,

    pub static fn init(first: AnyWriter, second: AnyWriter): BroadcastWriter {
        return BroadcastWriter { first: first, second: second };
    }

    pub fn write(*_, data: []const u8): SizeResult {
        const w1 = _.first.writeAll(data);
        if (err := w1.err) return SizeResult.fail(err);
        const w2 = _.second.writeAll(data);
        if (err := w2.err) return SizeResult.fail(err);
        return SizeResult.ok(data.len);
    }

    pub fn flush(*_): UnitResult {
        const f1 = _.first.flush();
        if (f1.isErr()) return f1;
        return _.second.flush();
    }

    pub fn asWriter(*_): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(_) },
            writeFn: broadcastWriteThunk,
            flushFn: broadcastFlushThunk,
        };
    }
}

fn broadcastWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const bw: *BroadcastWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return bw.write(data);
}

fn broadcastFlushThunk(ctx: *anyopaque): UnitResult {
    const bw: *BroadcastWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return bw.flush();
}

/// Reader wrapper that yields at most `maxChunk` bytes per `read` call.
/// Useful for verifying partial-read handling in `BufReader`, `readExact`, and `copy`.
pub struct ChunkedReader {
    inner: AnyReader,
    maxChunk: usize,

    pub static fn init(inner: AnyReader, maxChunk: usize): ChunkedReader {
        return ChunkedReader {
            inner: inner,
            maxChunk: if (maxChunk == 0) 1 else maxChunk,
        };
    }

    pub fn read(*_, out: []u8): SizeResult {
        const n = if (out.len < _.maxChunk) out.len else _.maxChunk;
        return _.inner.read(out[0..n]);
    }

    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: chunkedReadThunk };
    }
}

fn chunkedReadThunk(ctx: *anyopaque, out: []u8): SizeResult {
    const cr: *ChunkedReader = unsafe { @ptrCast(@alignCast(ctx)) };
    return cr.read(out);
}
