// Interruption wrappers for iterators, readers, and writers mirroring `crates.io/gix-features@0.50.0/src/interrupt.rs`.

const std = @import("std");

/// Thread-safe atomic boolean interrupt flag.
pub struct AtomicFlag {
    raw: std.atomic.Value(bool),

    pub static fn init(initial: bool): AtomicFlag {
        return AtomicFlag { raw: std.atomic.Value(bool).init(initial) };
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

/// Result of an interruptible read or write call.
pub struct InterruptIoResult {
    pub bytes: usize,
    pub interrupted: bool,
}

/// Slice iterator that stops yielding once `should_interrupt` becomes true.
pub struct InterruptSliceIter<T> {
    items: []const T,
    pos: usize,
    should_interrupt: *const AtomicFlag,

    pub static fn new(items: []const T, should_interrupt: *const AtomicFlag): InterruptSliceIter<T> {
        return InterruptSliceIter<T> { items: items, pos: 0, should_interrupt: should_interrupt };
    }

    pub fn next(*_): T? {
        if (_.should_interrupt.load()) return null;
        if (_.pos >= _.items.len) return null;
        const v = _.items[_.pos];
        _.pos += 1;
        return v;
    }
}

/// Result status for an interruptible iterator that reports an explicit error once interrupted.
pub enum IterErrStatus {
    Item,
    Interrupted,
    Done,
}

/// Yielded step of `InterruptIterWithErr`.
pub struct IterErrItem<T> {
    pub status: IterErrStatus,
    pub value: T?,
    pub err_msg: []const u8,
}

/// Wraps a slice and yields items until exhausted or `should_interrupt` becomes true,
/// in which case it emits a single `IterErrStatus.Interrupted` error and then terminates.
pub struct InterruptIterWithErr<T> {
    items: []const T,
    pos: usize,
    should_interrupt: *const AtomicFlag,
    err_msg: []const u8,
    finished: bool,

    pub static fn new(items: []const T, err_msg: []const u8, should_interrupt: *const AtomicFlag): InterruptIterWithErr<T> {
        return InterruptIterWithErr<T> {
            items: items,
            pos: 0,
            should_interrupt: should_interrupt,
            err_msg: err_msg,
            finished: false,
        };
    }

    pub fn next(*_): IterErrItem<T> {
        if (_.finished) {
            return IterErrItem<T> { status: IterErrStatus.Done, value: null, err_msg: "" };
        }
        if (_.should_interrupt.load()) {
            _.finished = true;
            return IterErrItem<T> { status: IterErrStatus.Interrupted, value: null, err_msg: _.err_msg };
        }
        if (_.pos >= _.items.len) {
            _.finished = true;
            return IterErrItem<T> { status: IterErrStatus.Done, value: null, err_msg: "" };
        }
        const v = _.items[_.pos];
        _.pos += 1;
        return IterErrItem<T> { status: IterErrStatus.Item, value: v, err_msg: "" };
    }

    pub fn remaining(): usize {
        if (_.finished or _.pos >= _.items.len) return 0;
        return _.items.len - _.pos;
    }
}

/// Buffered interrupt-aware slice reader supporting `fillBuf` / `consume`.
pub struct InterruptBufReader {
    data: []const u8,
    pos: usize,
    pub should_interrupt: *const AtomicFlag,

    pub static fn new(data: []const u8, should_interrupt: *const AtomicFlag): InterruptBufReader {
        return InterruptBufReader { data: data, pos: 0, should_interrupt: should_interrupt };
    }

    pub fn read(*_, dst: []u8): InterruptIoResult {
        if (_.should_interrupt.load()) {
            return InterruptIoResult { bytes: 0, interrupted: true };
        }
        if (_.pos >= _.data.len) {
            return InterruptIoResult { bytes: 0, interrupted: false };
        }
        const n = @min(dst.len, _.data.len - _.pos);
        @memcpy(dst[0..n], _.data[_.pos..(_.pos + n)]);
        _.pos += n;
        return InterruptIoResult { bytes: n, interrupted: false };
    }

    pub fn fillBuf(): []const u8 {
        if (_.pos >= _.data.len) return "";
        return _.data[_.pos..];
    }

    pub fn consume(*_, amt: usize) {
        _.pos = @min(_.data.len, _.pos + amt);
    }
}

/// Interrupt-aware byte writer targeting an `ArrayList(u8)`.
pub struct InterruptWriter {
    alloc: std.mem.Allocator,
    pub buf: std.ArrayList(u8),
    pub should_interrupt: *const AtomicFlag,

    pub static fn init(alloc: std.mem.Allocator, should_interrupt: *const AtomicFlag): InterruptWriter {
        return InterruptWriter { alloc: alloc, buf: .empty, should_interrupt: should_interrupt };
    }

    pub fn write(*_, src: []const u8): InterruptIoResult {
        if (_.should_interrupt.load()) {
            return InterruptIoResult { bytes: 0, interrupted: true };
        }
        _.buf.appendSlice(_.alloc, src) catch {
            return InterruptIoResult { bytes: 0, interrupted: true };
        };
        return InterruptIoResult { bytes: src.len, interrupted: false };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }
}
