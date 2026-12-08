// packages/bitcoin-io/src/io.cp
// Core Read, BufRead, Write vtables, SliceReader, SliceWriter, VecWriter, Cursor, Take, Sink, Chain

import { IoError } from "./error.cp";
const std = @import("std");

/// Type-erased Read vtable.
pub struct ReadVTable {
    readFn: *const fn (*anyopaque, []u8): usize ! IoError,
}

pub struct Reader {
    ptr: *anyopaque,
    vtable: *const ReadVTable,

    fn read(*_, buf: []u8): usize ! IoError {
        return _.vtable.readFn(_.ptr, buf);
    }

    fn readExact(*_, buf: []u8): void ! IoError {
        let pos: usize = 0;
        while (pos < buf.len) {
            const n = _.read(buf[pos..]) catch |e| {
                if (e == error.Interrupted) continue;
                return e;
            };
            if (n == 0) return error.UnexpectedEof;
            pos += n;
        }
    }

    fn readToLimit(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), limit: u64): usize ! IoError {
        let total: usize = 0;
        let tmp: [1024]u8 = undefined;
        let rem: u64 = limit;
        while (rem > 0) {
            const want: usize = @intCast(@min(rem, @as(u64, tmp.len)));
            const n = _.read(tmp[0..want]) catch |e| {
                if (e == error.Interrupted) continue;
                return e;
            };
            if (n == 0) break;
            out.appendSlice(alloc, tmp[0..n]) catch return error.OutOfMemory;
            total += n;
            rem -= @as(u64, @intCast(n));
        }
        return total;
    }

    fn take(*_, limit: u64): Take {
        return Take.init(_.*, limit);
    }
}

/// Type-erased BufRead vtable.
pub struct BufReadVTable {
    readFn: *const fn (*anyopaque, []u8): usize ! IoError,
    fillBufFn: *const fn (*anyopaque): ([]const u8) ! IoError,
    consumeFn: *const fn (*anyopaque, usize): void,
}

pub struct BufReader {
    ptr: *anyopaque,
    vtable: *const BufReadVTable,

    fn read(*_, buf: []u8): usize ! IoError {
        return _.vtable.readFn(_.ptr, buf);
    }

    fn fillBuf(*_): ([]const u8) ! IoError {
        return _.vtable.fillBufFn(_.ptr);
    }

    fn consume(*_, amount: usize) {
        _.vtable.consumeFn(_.ptr, amount);
    }

    fn readExact(*_, buf: []u8): void ! IoError {
        let pos: usize = 0;
        while (pos < buf.len) {
            const n = _.read(buf[pos..]) catch |e| {
                if (e == error.Interrupted) continue;
                return e;
            };
            if (n == 0) return error.UnexpectedEof;
            pos += n;
        }
    }

    fn readUntil(*_, alloc: std.mem.Allocator, delim: u8, out: *std.ArrayListUnmanaged(u8)): usize ! IoError {
        let total: usize = 0;
        while (true) {
            const avail = try _.fillBuf();
            if (avail.len == 0) break;
            if (idx := std.mem.indexOfScalar(u8, avail, delim)) {
                const take_n = idx + 1;
                out.appendSlice(alloc, avail[0..take_n]) catch return error.OutOfMemory;
                _.consume(take_n);
                total += take_n;
                break;
            }
            out.appendSlice(alloc, avail) catch return error.OutOfMemory;
            const n = avail.len;
            _.consume(n);
            total += n;
        }
        return total;
    }
}

/// Type-erased Write vtable.
pub struct WriteVTable {
    writeFn: *const fn (*anyopaque, []const u8): usize ! IoError,
    flushFn: *const fn (*anyopaque): void ! IoError,
}

pub struct Writer {
    ptr: *anyopaque,
    vtable: *const WriteVTable,

    fn write(*_, buf: []const u8): usize ! IoError {
        return _.vtable.writeFn(_.ptr, buf);
    }

    fn flush(*_): void ! IoError {
        return _.vtable.flushFn(_.ptr);
    }

    fn writeAll(*_, buf: []const u8): void ! IoError {
        let pos: usize = 0;
        while (pos < buf.len) {
            const n = _.write(buf[pos..]) catch |e| {
                if (e == error.Interrupted) continue;
                return e;
            };
            if (n == 0) return error.WriteZero;
            pos += n;
        }
    }
}

/// Reader & BufReader over an immutable byte slice (mirrors `impl Read/BufRead for &[u8]`).
pub struct SliceReader {
    slice: []const u8,

    static fn init(data: []const u8): SliceReader {
        return SliceReader { slice: data };
    }

    fn remaining(): []const u8 {
        return _.slice;
    }

    fn read(*_, buf: []u8): usize ! IoError {
        const n = @min(_.slice.len, buf.len);
        if (n > 0) {
            @memcpy(buf[0..n], _.slice[0..n]);
            _.slice = _.slice[n..];
        }
        return n;
    }

    fn fillBuf(*_): ([]const u8) ! IoError {
        return _.slice;
    }

    fn consume(*_, amount: usize) {
        const n = @min(amount, _.slice.len);
        _.slice = _.slice[n..];
    }

    fn reader(*_): Reader {
        return unsafe { Reader { ptr: @ptrCast(_), vtable: &SLICE_READ_VTABLE } };
    }

    fn bufReader(*_): BufReader {
        return unsafe { BufReader { ptr: @ptrCast(_), vtable: &SLICE_BUFREAD_VTABLE } };
    }
}

fn sliceReadFn(ptr: *anyopaque, buf: []u8): usize ! IoError {
    const s: *SliceReader = unsafe { @ptrCast(@alignCast(ptr)) };
    return s.read(buf);
}
fn sliceFillBufFn(ptr: *anyopaque): ([]const u8) ! IoError {
    const s: *SliceReader = unsafe { @ptrCast(@alignCast(ptr)) };
    return s.fillBuf();
}
fn sliceConsumeFn(ptr: *anyopaque, amount: usize) {
    const s: *SliceReader = unsafe { @ptrCast(@alignCast(ptr)) };
    s.consume(amount);
}

const SLICE_READ_VTABLE = ReadVTable { readFn: &sliceReadFn };
const SLICE_BUFREAD_VTABLE = BufReadVTable { readFn: &sliceReadFn, fillBufFn: &sliceFillBufFn, consumeFn: &sliceConsumeFn };

/// Fixed-capacity writer over a mutable byte slice (mirrors `impl Write for &mut [u8]`).
pub struct SliceWriter {
    slice: []u8,
    written: usize,

    static fn init(buf: []u8): SliceWriter {
        return SliceWriter { slice: buf, written: 0 };
    }

    fn bytesWritten(): []const u8 {
        return _.slice[0.._.written];
    }

    fn remaining(): usize {
        return _.slice.len - _.written;
    }

    fn write(*_, data: []const u8): usize ! IoError {
        const avail = _.slice.len - _.written;
        const n = @min(avail, data.len);
        if (n > 0) {
            @memcpy(_.slice[_.written .. _.written + n], data[0..n]);
            _.written += n;
        }
        return n;
    }

    fn flush(*_): void ! IoError {}

    fn writer(*_): Writer {
        return unsafe { Writer { ptr: @ptrCast(_), vtable: &SLICE_WRITE_VTABLE } };
    }
}

fn sliceWriteFn(ptr: *anyopaque, data: []const u8): usize ! IoError {
    const s: *SliceWriter = unsafe { @ptrCast(@alignCast(ptr)) };
    return s.write(data);
}
fn sliceFlushFn(_ptr: *anyopaque): void ! IoError {
    * = _ptr;
}

const SLICE_WRITE_VTABLE = WriteVTable { writeFn: &sliceWriteFn, flushFn: &sliceFlushFn };

/// Growable heap writer over ArrayListUnmanaged(u8) (mirrors `impl Write for Vec<u8>`).
pub struct VecWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    static fn init(alloc: std.mem.Allocator): VecWriter {
        return VecWriter { alloc: alloc, buf: std.ArrayListUnmanaged(u8).empty };
    }

    fn items(): []const u8 {
        return _.buf.items;
    }

    fn len(): usize {
        return _.buf.items.len;
    }

    fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    fn write(*_, data: []const u8): usize ! IoError {
        _.buf.appendSlice(_.alloc, data) catch return error.OutOfMemory;
        return data.len;
    }

    fn flush(*_): void ! IoError {}

    fn writer(*_): Writer {
        return unsafe { Writer { ptr: @ptrCast(_), vtable: &VEC_WRITE_VTABLE } };
    }

    fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }
}

fn vecWriteFn(ptr: *anyopaque, data: []const u8): usize ! IoError {
    const v: *VecWriter = unsafe { @ptrCast(@alignCast(ptr)) };
    return v.write(data);
}
fn vecFlushFn(_ptr: *anyopaque): void ! IoError {
    * = _ptr;
}

const VEC_WRITE_VTABLE = WriteVTable { writeFn: &vecWriteFn, flushFn: &vecFlushFn };

/// In-memory Cursor wrapping an immutable byte buffer (mirrors bitcoin_io::Cursor<&[u8]>).
pub struct Cursor {
    inner: []const u8,
    pos: u64,

    static fn init(inner: []const u8): Cursor {
        return Cursor { inner: inner, pos: 0 };
    }

    fn intoInner(): []const u8 {
        return _.inner;
    }

    fn getRef(): []const u8 {
        return _.inner;
    }

    fn position(): u64 {
        return _.pos;
    }

    fn setPosition(*_, pos: u64) {
        _.pos = pos;
    }

    fn remainingSlice(): []const u8 {
        const p: usize = @intCast(@min(_.pos, @as(u64, _.inner.len)));
        return _.inner[p..];
    }

    fn fillBuf(*_): ([]const u8) ! IoError {
        return _.remainingSlice();
    }

    fn consume(*_, amt: usize) {
        _.pos = @min(_.pos + @as(u64, amt), @as(u64, _.inner.len));
    }

    fn read(*_, buf: []u8): usize ! IoError {
        const rem = _.remainingSlice();
        const n = @min(rem.len, buf.len);
        if (n > 0) {
            @memcpy(buf[0..n], rem[0..n]);
            _.pos += @as(u64, @intCast(n));
        }
        return n;
    }

    fn readExact(*_, buf: []u8): void ! IoError {
        const rem = _.remainingSlice();
        if (rem.len < buf.len) {
            _.pos = @intCast(_.inner.len);
            return error.UnexpectedEof;
        }
        @memcpy(buf, rem[0..buf.len]);
        _.pos += @as(u64, @intCast(buf.len));
    }

    fn reader(*_): Reader {
        return unsafe { Reader { ptr: @ptrCast(_), vtable: &CURSOR_READ_VTABLE } };
    }

    fn bufReader(*_): BufReader {
        return unsafe { BufReader { ptr: @ptrCast(_), vtable: &CURSOR_BUFREAD_VTABLE } };
    }
}

fn cursorReadFn(ptr: *anyopaque, buf: []u8): usize ! IoError {
    const c: *Cursor = unsafe { @ptrCast(@alignCast(ptr)) };
    return c.read(buf);
}
fn cursorFillBufFn(ptr: *anyopaque): ([]const u8) ! IoError {
    const c: *Cursor = unsafe { @ptrCast(@alignCast(ptr)) };
    return c.fillBuf();
}
fn cursorConsumeFn(ptr: *anyopaque, amt: usize) {
    const c: *Cursor = unsafe { @ptrCast(@alignCast(ptr)) };
    c.consume(amt);
}

const CURSOR_READ_VTABLE = ReadVTable { readFn: &cursorReadFn };
const CURSOR_BUFREAD_VTABLE = BufReadVTable { readFn: &cursorReadFn, fillBufFn: &cursorFillBufFn, consumeFn: &cursorConsumeFn };

/// Reader adapter that reads at most `limit` bytes from an underlying Reader.
pub struct Take {
    inner: Reader,
    limit_val: u64,

    static fn init(inner: Reader, max_limit: u64): Take {
        return Take { inner: inner, limit_val: max_limit };
    }

    fn limit(): u64 {
        return _.limit_val;
    }

    fn setLimit(*_, max_limit: u64) {
        _.limit_val = max_limit;
    }

    fn intoInner(): Reader {
        return _.inner;
    }

    fn getRef(*_): *const Reader {
        return &_.inner;
    }

    fn read(*_, buf: []u8): usize ! IoError {
        if (_.limit_val == 0) return 0;
        const max_n: usize = @intCast(@min(@as(u64, buf.len), _.limit_val));
        const n = try _.inner.read(buf[0..max_n]);
        _.limit_val -= @as(u64, @intCast(n));
        return n;
    }

    fn reader(*_): Reader {
        return unsafe { Reader { ptr: @ptrCast(_), vtable: &TAKE_READ_VTABLE } };
    }
}

fn takeReadFn(ptr: *anyopaque, buf: []u8): usize ! IoError {
    const t: *Take = unsafe { @ptrCast(@alignCast(ptr)) };
    return t.read(buf);
}

const TAKE_READ_VTABLE = ReadVTable { readFn: &takeReadFn };

/// Writer that discards all data written to it (mirrors bitcoin_io::Sink).
pub struct Sink {
    bytes_discarded: u64,

    static fn init(): Sink {
        return Sink { bytes_discarded: 0 };
    }

    fn write(*_, buf: []const u8): usize ! IoError {
        _.bytes_discarded += @as(u64, @intCast(buf.len));
        return buf.len;
    }

    fn flush(*_): void ! IoError {}

    fn writer(*_): Writer {
        return unsafe { Writer { ptr: @ptrCast(_), vtable: &SINK_WRITE_VTABLE } };
    }
}

fn sinkWriteFn(ptr: *anyopaque, buf: []const u8): usize ! IoError {
    const s: *Sink = unsafe { @ptrCast(@alignCast(ptr)) };
    return s.write(buf);
}
fn sinkFlushFn(_ptr: *anyopaque): void ! IoError {
    * = _ptr;
}

const SINK_WRITE_VTABLE = WriteVTable { writeFn: &sinkWriteFn, flushFn: &sinkFlushFn };

pub fn sink(): Sink {
    return Sink.init();
}

/// Chains two Readers sequentially (reads first until EOF, then second).
pub struct Chain {
    first: Reader,
    second: Reader,
    done_first: bool,

    static fn init(first: Reader, second: Reader): Chain {
        return Chain { first: first, second: second, done_first: false };
    }

    fn read(*_, buf: []u8): usize ! IoError {
        if (!_.done_first) {
            const n = try _.first.read(buf);
            if (n > 0) return n;
            if (buf.len > 0) _.done_first = true;
        }
        return _.second.read(buf);
    }

    fn reader(*_): Reader {
        return unsafe { Reader { ptr: @ptrCast(_), vtable: &CHAIN_READ_VTABLE } };
    }
}

fn chainReadFn(ptr: *anyopaque, buf: []u8): usize ! IoError {
    const c: *Chain = unsafe { @ptrCast(@alignCast(ptr)) };
    return c.read(buf);
}

const CHAIN_READ_VTABLE = ReadVTable { readFn: &chainReadFn };

/// Copies all bytes from `src` to `dst`, returning total bytes copied.
pub fn copy(src: *Reader, dst: *Writer): u64 ! IoError {
    let buf: [4096]u8 = undefined;
    let total: u64 = 0;
    while (true) {
        const n = src.read(&buf) catch |e| {
            if (e == error.Interrupted) continue;
            return e;
        };
        if (n == 0) break;
        try dst.writeAll(buf[0..n]);
        total += @as(u64, @intCast(n));
    }
    return total;
}
