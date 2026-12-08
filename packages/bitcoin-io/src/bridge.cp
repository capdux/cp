// packages/bitcoin-io/src/bridge.cp
// FromStd / ToStd bridging wrappers and buffered reader/writer adapters

import { IoError } from "./error.cp";
import { Reader, BufReader, Writer, ReadVTable, BufReadVTable, WriteVTable } from "./io.cp";
const std = @import("std");

/// Buffered reader wrapping any Reader with an internal fixed buffer.
pub struct BufferedReader {
    inner: Reader,
    buf: [4096]u8,
    pos: usize,
    filled: usize,

    static fn init(inner: Reader): BufferedReader {
        return BufferedReader { inner: inner, buf: undefined, pos: 0, filled: 0 };
    }

    fn getRef(*_): *const Reader {
        return &_.inner;
    }

    fn intoInner(): Reader {
        return _.inner;
    }

    fn buffer(*_): []const u8 {
        return _.buf[_.pos.._.filled];
    }

    fn fillBuf(*_): ([]const u8) ! IoError {
        if (_.pos >= _.filled) {
            _.pos = 0;
            _.filled = try _.inner.read(&_.buf);
        }
        return _.buf[_.pos.._.filled];
    }

    fn consume(*_, amt: usize) {
        _.pos = @min(_.pos + amt, _.filled);
    }

    fn read(*_, out: []u8): usize ! IoError {
        if (_.pos >= _.filled && out.len >= _.buf.len) {
            return _.inner.read(out);
        }
        const avail = try _.fillBuf();
        const n = @min(avail.len, out.len);
        if (n > 0) {
            @memcpy(out[0..n], avail[0..n]);
            _.consume(n);
        }
        return n;
    }

    fn reader(*_): Reader {
        return unsafe { Reader { ptr: @ptrCast(_), vtable: &BUF_READER_R_VTABLE } };
    }

    fn bufReader(*_): BufReader {
        return unsafe { BufReader { ptr: @ptrCast(_), vtable: &BUF_READER_BR_VTABLE } };
    }
}

fn brReadFn(ptr: *anyopaque, buf: []u8): usize ! IoError {
    const b: *BufferedReader = unsafe { @ptrCast(@alignCast(ptr)) };
    return b.read(buf);
}
fn brFillBufFn(ptr: *anyopaque): ([]const u8) ! IoError {
    const b: *BufferedReader = unsafe { @ptrCast(@alignCast(ptr)) };
    return b.fillBuf();
}
fn brConsumeFn(ptr: *anyopaque, amt: usize) {
    const b: *BufferedReader = unsafe { @ptrCast(@alignCast(ptr)) };
    b.consume(amt);
}

const BUF_READER_R_VTABLE = ReadVTable { readFn: &brReadFn };
const BUF_READER_BR_VTABLE = BufReadVTable { readFn: &brReadFn, fillBufFn: &brFillBufFn, consumeFn: &brConsumeFn };

/// Buffered writer wrapping any Writer with an internal 4 KiB buffer.
pub struct BufferedWriter {
    inner: Writer,
    buf: [4096]u8,
    pos: usize,

    static fn init(inner: Writer): BufferedWriter {
        return BufferedWriter { inner: inner, buf: undefined, pos: 0 };
    }

    fn buffered(*_): []const u8 {
        return _.buf[0.._.pos];
    }

    fn flushBuf(*_): void ! IoError {
        if (_.pos > 0) {
            try _.inner.writeAll(_.buf[0.._.pos]);
            _.pos = 0;
        }
    }

    fn write(*_, data: []const u8): usize ! IoError {
        if (_.pos + data.len > _.buf.len) {
            try _.flushBuf();
        }
        if (data.len >= _.buf.len) {
            return _.inner.write(data);
        }
        @memcpy(_.buf[_.pos .. _.pos + data.len], data);
        _.pos += data.len;
        return data.len;
    }

    fn flush(*_): void ! IoError {
        try _.flushBuf();
        try _.inner.flush();
    }

    fn writer(*_): Writer {
        return unsafe { Writer { ptr: @ptrCast(_), vtable: &BUF_WRITER_VTABLE } };
    }
}

fn bwWriteFn(ptr: *anyopaque, data: []const u8): usize ! IoError {
    const b: *BufferedWriter = unsafe { @ptrCast(@alignCast(ptr)) };
    return b.write(data);
}
fn bwFlushFn(ptr: *anyopaque): void ! IoError {
    const b: *BufferedWriter = unsafe { @ptrCast(@alignCast(ptr)) };
    return b.flush();
}

const BUF_WRITER_VTABLE = WriteVTable { writeFn: &bwWriteFn, flushFn: &bwFlushFn };

/// Bridging wrapper from standard/native buffer to bitcoin-io Reader (mirrors FromStd<T>).
pub struct FromStdReader {
    inner: Reader,

    static fn init(inner: Reader): FromStdReader {
        return FromStdReader { inner: inner };
    }

    fn intoInner(): Reader {
        return _.inner;
    }

    fn getRef(*_): *const Reader {
        return &_.inner;
    }

    fn read(*_, buf: []u8): usize ! IoError {
        return _.inner.read(buf);
    }

    fn readExact(*_, buf: []u8): void ! IoError {
        return _.inner.readExact(buf);
    }
}

/// Bridging wrapper from bitcoin-io Writer to standard/native interface (mirrors ToStd<T>).
pub struct ToStdWriter {
    inner: Writer,

    static fn init(inner: Writer): ToStdWriter {
        return ToStdWriter { inner: inner };
    }

    fn intoInner(): Writer {
        return _.inner;
    }

    fn getRef(*_): *const Writer {
        return &_.inner;
    }

    fn write(*_, data: []const u8): usize ! IoError {
        return _.inner.write(data);
    }

    fn writeAll(*_, data: []const u8): void ! IoError {
        return _.inner.writeAll(data);
    }

    fn flush(*_): void ! IoError {
        return _.inner.flush();
    }
}

pub fn fromStd(inner: Reader): FromStdReader {
    return FromStdReader.init(inner);
}

pub fn toStd(inner: Writer): ToStdWriter {
    return ToStdWriter.init(inner);
}
