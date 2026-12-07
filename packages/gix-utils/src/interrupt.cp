// packages/gix-utils/src/interrupt.cp — Interruptible iterators, readers, and writers (mirrors gix_utils::interrupt)

const std = @import("std");
import { Vec } from "cap:collections";

/// Thread-safe atomic boolean interrupt flag.
pub struct AtomicFlag {
    raw: std.atomic.Value<bool> = std.atomic.Value<bool>.init(false);

    pub static fn init(initial: bool): AtomicFlag {
        return AtomicFlag { raw: std.atomic.Value<bool>.init(initial) };
    }

    pub fn load(): bool {
        return _.raw.load(.monotonic);
    }

    pub fn store(*_, val: bool) {
        _.raw.store(val, .monotonic);
    }

    pub fn trigger(*_) {
        _.store(true);
    }

    pub fn reset(*_) {
        _.store(false);
    }
}

/// Slice iterator that stops yielding when `should_interrupt` becomes `true`.
pub struct InterruptSliceIter<T> {
    items: []const T;
    index: usize = 0;
    should_interrupt: *const AtomicFlag;

    pub static fn new(items: []const T, flag: *const AtomicFlag): InterruptSliceIter<T> {
        return InterruptSliceIter<T> {
            items: items,
            index: 0,
            should_interrupt: flag,
        };
    }

    pub fn next(*_): T? {
        if (_.should_interrupt.load()) return null;
        if (_.index >= _.items.len) return null;
        const item = _.items[_.index];
        _.index += 1;
        return item;
    }
}

/// Result of an interruptible read/write operation.
pub struct InterruptIoResult {
    pub count: usize = 0;
    pub interrupted: bool = false;

    pub fn isOk(): bool {
        return !_.interrupted;
    }
}

/// Wrapper around an in-memory byte slice reader that checks `should_interrupt` on every read.
pub struct InterruptReader {
    pub data: []const u8;
    pub pos: usize = 0;
    pub should_interrupt: *const AtomicFlag;

    pub static fn new(data: []const u8, flag: *const AtomicFlag): InterruptReader {
        return InterruptReader { data: data, pos: 0, should_interrupt: flag };
    }

    pub fn read(*_, out: []u8): InterruptIoResult {
        if (_.should_interrupt.load()) {
            return InterruptIoResult { count: 0, interrupted: true };
        }
        const avail = _.data.len - _.pos;
        const n = if (avail < out.len) avail else out.len;
        if (n > 0) {
            @memcpy(out[0..n], _.data[_.pos .. _.pos + n]);
            _.pos += n;
        }
        return InterruptIoResult { count: n, interrupted: false };
    }

    pub fn fillBuf(): []const u8 {
        return _.data[_.pos..];
    }

    pub fn consume(*_, amt: usize) {
        const avail = _.data.len - _.pos;
        _.pos += if (amt < avail) amt else avail;
    }
}

/// Wrapper around a `Vec<u8>` writer that checks `should_interrupt` on every write.
pub struct InterruptWriter {
    pub out: *Vec<u8>;
    pub should_interrupt: *const AtomicFlag;

    pub static fn new(out: *Vec<u8>, flag: *const AtomicFlag): InterruptWriter {
        return InterruptWriter { out: out, should_interrupt: flag };
    }

    pub fn write(*_, buf: []const u8): InterruptIoResult {
        if (_.should_interrupt.load()) {
            return InterruptIoResult { count: 0, interrupted: true };
        }
        for (i of 0..buf.len) {
            _.out.push(buf[i]);
        }
        return InterruptIoResult { count: buf.len, interrupted: false };
    }

    /// Flush is intentionally never interrupted, preferring consistency (mirrors upstream).
    pub fn flush(*_): bool {
        return true;
    }
}
