// Composable Drain hierarchy for slog:
// Drain, Discard, BufferDrain, MemoryDrain, FdDrain, LevelFilter, Filter,
// Duplicate, Fuse, IgnoreResult, MapError, MutexDrain.
const std = @import("std");
import {
    Level,
    FilterLevel,
    SlogError,
    FlushError,
    DuplicateDrainFlushError,
    MutexDrainError,
} from "./level.cp";
import { Key, LogValue } from "./key.cp";
import { SingleKV, OwnedKVList } from "./kv.cp";
import { Record } from "./record.cp";
import { TextSerializer, JsonSerializer } from "./serializer.cp";

/// Output format for text/JSON buffer and fd drains.
pub enum DrainFormat {
    text,
    json,
}

/// Polymorphic Drain vtable allowing arbitrary composition of filters, duplicators,
/// buffers, and sinks (mirrors `slog::Drain`).
pub type DrainLogFn = *const fn(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList) !void;
pub type DrainEnabledFn = *const fn(ctx: usize, level: Level) bool;
pub type DrainFlushFn = *const fn(ctx: usize) !void;

/// Type-erased composable `Drain` handle (equivalent to `Arc<dyn Drain>`).
pub struct Drain {
    ctx: usize,
    log_fn: DrainLogFn,
    enabled_fn: DrainEnabledFn,
    flush_fn: DrainFlushFn,

    pub static fn init(
        ctx: usize,
        log_fn: DrainLogFn,
        enabled_fn: DrainEnabledFn,
        flush_fn: DrainFlushFn,
    ): Drain {
        return Drain {
            ctx: ctx,
            log_fn: log_fn,
            enabled_fn: enabled_fn,
            flush_fn: flush_fn,
        };
    }

    /// Log a single record with logger contextual key-values.
    pub fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        try _.log_fn(_.ctx, alloc, rec, kvs);
    }

    /// Returns `true` if `level` is enabled by this drain.
    pub fn isEnabled(level: Level): bool {
        return _.enabled_fn(_.ctx, level);
    }

    /// Flush any buffered records to the underlying sink.
    pub fn flush(): !void {
        try _.flush_fn(_.ctx);
    }
}

// --- 1. Discard Drain (no-op) ---

fn discardLog(_ctx: usize, _alloc: std.mem.Allocator, _rec: Record, _kvs: OwnedKVList): !void {
    return;
}

fn discardEnabled(_ctx: usize, _level: Level): bool {
    return false;
}

fn discardFlush(_ctx: usize): !void {
    return;
}

/// Drain that silently discards all log records (mirrors `slog::Discard`).
pub struct Discard {
    _pad: u8,

    pub static fn init(): Discard {
        return Discard { _pad: 0 };
    }

    pub fn asDrain(): Drain {
        return Drain.init(0, discardLog, discardEnabled, discardFlush);
    }

    pub fn log(_alloc: std.mem.Allocator, _rec: Record, _kvs: OwnedKVList): !void {
        return;
    }

    pub fn isEnabled(_level: Level): bool {
        return false;
    }

    pub fn flush(): !void {
        return;
    }
}

// --- 2. BufferDrain (formats records into an in-memory text or JSON byte buffer) ---

pub struct BufferDrain {
    output: std.ArrayListUnmanaged(u8),
    format: DrainFormat,
    record_count: usize,
    flushed_count: usize,

    pub static fn init(format: DrainFormat): BufferDrain {
        return BufferDrain {
            output: std.ArrayListUnmanaged(u8).empty,
            format: format,
            record_count: 0,
            flushed_count: 0,
        };
    }

    pub static fn text(): BufferDrain {
        return BufferDrain.init(DrainFormat.text);
    }

    pub static fn json(): BufferDrain {
        return BufferDrain.init(DrainFormat.json);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.output.deinit(alloc);
    }

    pub fn clear(*_) {
        _.output.clearRetainingCapacity();
        _.record_count = 0;
    }

    pub fn asSlice(): []const u8 {
        return _.output.items;
    }

    pub fn count(): usize {
        return _.record_count;
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        if (_.format == DrainFormat.json) {
            let js = JsonSerializer.init();
            defer js.deinit(alloc);
            const line = js.formatRecord(alloc, rec, kvs) catch return SlogError.OutOfMemory;
            defer alloc.free(line);
            _.output.appendSlice(alloc, line) catch return SlogError.OutOfMemory;
        } else {
            let ts = TextSerializer.init();
            defer ts.deinit(alloc);
            const line = ts.formatRecord(alloc, rec, kvs) catch return SlogError.OutOfMemory;
            defer alloc.free(line);
            _.output.appendSlice(alloc, line) catch return SlogError.OutOfMemory;
        }
        _.record_count += 1;
    }

    pub fn isEnabled(_level: Level): bool {
        return true;
    }

    pub fn flush(*_): !void {
        _.flushed_count += 1;
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, bufferDrainLog, bufferDrainEnabled, bufferDrainFlush);
    }
}

fn bufferDrainLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *BufferDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn bufferDrainEnabled(_ctx: usize, _level: Level): bool {
    return true;
}

fn bufferDrainFlush(ctx: usize): !void {
    let self_ptr: *BufferDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

// --- 3. MemoryDrain (captures structured records for programmatic inspection) ---

pub struct CapturedRecord {
    level: Level,
    msg: []u8,
    tag: []u8,
    kv_count: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.msg);
        alloc.free(_.tag);
    }
}

pub struct MemoryDrain {
    records: std.ArrayListUnmanaged(CapturedRecord),
    max_records: usize,

    pub static fn init(): MemoryDrain {
        return MemoryDrain {
            records: std.ArrayListUnmanaged(CapturedRecord).empty,
            max_records: 0,
        };
    }

    pub static fn withCapacityLimit(limit: usize): MemoryDrain {
        return MemoryDrain {
            records: std.ArrayListUnmanaged(CapturedRecord).empty,
            max_records: limit,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.records.items.len) {
            _.records.items[i].deinit(alloc);
        }
        _.records.deinit(alloc);
    }

    pub fn len(): usize {
        return _.records.items.len;
    }

    pub fn isEmpty(): bool {
        return _.records.items.len == 0;
    }

    pub fn at(index: usize): CapturedRecord? {
        if (index >= _.records.items.len) {
            return null;
        }
        return _.records.items[index];
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        if (_.max_records > 0 && _.records.items.len >= _.max_records) {
            return SlogError.BufferFull;
        }
        const m_dup = alloc.dupe(u8, rec.msg()) catch return SlogError.OutOfMemory;
        const t_dup = alloc.dupe(u8, rec.tag()) catch {
            alloc.free(m_dup);
            return SlogError.OutOfMemory;
        };
        _.records.append(alloc, CapturedRecord {
            level: rec.level(),
            msg: m_dup,
            tag: t_dup,
            kv_count: kvs.len() + rec.kvCount(),
        }) catch {
            alloc.free(m_dup);
            alloc.free(t_dup);
            return SlogError.OutOfMemory;
        };
    }

    pub fn flush(*_): !void {
        return;
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, memoryDrainLog, memoryDrainEnabled, memoryDrainFlush);
    }
}

fn memoryDrainLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *MemoryDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn memoryDrainEnabled(_ctx: usize, _level: Level): bool {
    return true;
}

fn memoryDrainFlush(_ctx: usize): !void {
    return;
}

// --- 4. FdDrain (writes formatted log lines to a POSIX file descriptor) ---

pub struct FdDrain {
    fd: i32,
    format: DrainFormat,

    pub static fn init(fd: i32, format: DrainFormat): FdDrain {
        return FdDrain { fd: fd, format: format };
    }

    pub static fn stderr(format: DrainFormat): FdDrain {
        return FdDrain { fd: 2, format: format };
    }

    pub static fn stdout(format: DrainFormat): FdDrain {
        return FdDrain { fd: 1, format: format };
    }

    pub fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        let line: []u8 = undefined;
        if (_.format == DrainFormat.json) {
            let js = JsonSerializer.init();
            defer js.deinit(alloc);
            line = js.formatRecord(alloc, rec, kvs) catch return SlogError.OutOfMemory;
        } else {
            let ts = TextSerializer.init();
            defer ts.deinit(alloc);
            line = ts.formatRecord(alloc, rec, kvs) catch return SlogError.OutOfMemory;
        }
        defer alloc.free(line);

        let written: usize = 0;
        while (written < line.len) {
            const rc = std.os.linux.write(_.fd, line[written..].ptr, line.len - written);
            const e = std.os.linux.errno(rc);
            if (e == .INTR) {
                continue;
            }
            if (e != .SUCCESS) {
                return SlogError.IoError;
            }
            if (rc == 0) {
                return SlogError.IoError;
            }
            written += rc;
        }
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, fdDrainLog, fdDrainEnabled, fdDrainFlush);
    }
}

fn fdDrainLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *FdDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn fdDrainEnabled(_ctx: usize, _level: Level): bool {
    return true;
}

fn fdDrainFlush(_ctx: usize): !void {
    return;
}

// --- 5. LevelFilter (mirrors `slog::LevelFilter`) ---

pub struct LevelFilter {
    inner: Drain,
    max_level: FilterLevel,

    pub static fn init(inner: Drain, level: Level): LevelFilter {
        return LevelFilter {
            inner: inner,
            max_level: level.toFilterLevel(),
        };
    }

    pub static fn fromFilterLevel(inner: Drain, level: FilterLevel): LevelFilter {
        return LevelFilter {
            inner: inner,
            max_level: level,
        };
    }

    pub fn isEnabled(level: Level): bool {
        return _.max_level.accepts(level) && _.inner.isEnabled(level);
    }

    pub fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        if (_.max_level.accepts(rec.level())) {
            try _.inner.log(alloc, rec, kvs);
        }
    }

    pub fn flush(): !void {
        try _.inner.flush();
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, levelFilterLog, levelFilterEnabled, levelFilterFlush);
    }
}

fn levelFilterLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *LevelFilter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn levelFilterEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *LevelFilter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn levelFilterFlush(ctx: usize): !void {
    let self_ptr: *LevelFilter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

// --- 6. Filter (custom predicate drain, mirrors `slog::Filter`) ---

pub type RecordPredicateFn = *const fn(rec: Record) bool;

pub struct Filter {
    inner: Drain,
    predicate: RecordPredicateFn,

    pub static fn init(inner: Drain, predicate: RecordPredicateFn): Filter {
        return Filter { inner: inner, predicate: predicate };
    }

    pub fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        if (_.predicate(rec)) {
            try _.inner.log(alloc, rec, kvs);
        }
    }

    pub fn isEnabled(level: Level): bool {
        return _.inner.isEnabled(level);
    }

    pub fn flush(): !void {
        try _.inner.flush();
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, filterDrainLog, filterDrainEnabled, filterDrainFlush);
    }
}

fn filterDrainLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *Filter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn filterDrainEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *Filter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn filterDrainFlush(ctx: usize): !void {
    let self_ptr: *Filter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

// --- 7. Duplicate (fan-out to two child drains, mirrors `slog::Duplicate`) ---

pub struct Duplicate {
    first: Drain,
    second: Drain,

    pub static fn init(d1: Drain, d2: Drain): Duplicate {
        return Duplicate { first: d1, second: d2 };
    }

    pub fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        let first_err: anyerror? = null;
        _.first.log(alloc, rec, kvs) catch |e| {
            first_err = e;
        };
        let second_err: anyerror? = null;
        _.second.log(alloc, rec, kvs) catch |e| {
            second_err = e;
        };
        if (e1 := first_err) {
            return e1;
        }
        if (e2 := second_err) {
            return e2;
        }
    }

    pub fn isEnabled(level: Level): bool {
        return _.first.isEnabled(level) || _.second.isEnabled(level);
    }

    pub fn flush(): !void {
        let err1: anyerror? = null;
        _.first.flush() catch |e| {
            err1 = e;
        };
        let err2: anyerror? = null;
        _.second.flush() catch |e| {
            err2 = e;
        };
        if (e1 := err1) {
            return e1;
        }
        if (e2 := err2) {
            return e2;
        }
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, duplicateDrainLog, duplicateDrainEnabled, duplicateDrainFlush);
    }
}

fn duplicateDrainLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *Duplicate = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn duplicateDrainEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *Duplicate = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn duplicateDrainFlush(ctx: usize): !void {
    let self_ptr: *Duplicate = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

// --- 8. Fuse, IgnoreResult, and MutexDrain (mirrors `slog::Fuse`, `IgnoreResult`, `Mutex`) ---

/// Drain combinator that latches into a fused error state upon the first inner failure
/// (mirrors `slog::Fuse`).
pub struct Fuse {
    inner: Drain,
    tripped: bool,

    pub static fn init(inner: Drain): Fuse {
        return Fuse { inner: inner, tripped: false };
    }

    pub fn isTripped(): bool {
        return _.tripped;
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        if (_.tripped) {
            return SlogError.DrainFused;
        }
        _.inner.log(alloc, rec, kvs) catch {
            _.tripped = true;
            return SlogError.DrainFused;
        };
    }

    pub fn isEnabled(level: Level): bool {
        return !_.tripped && _.inner.isEnabled(level);
    }

    pub fn flush(*_): !void {
        if (_.tripped) {
            return SlogError.DrainFused;
        }
        _.inner.flush() catch {
            _.tripped = true;
            return SlogError.DrainFused;
        };
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, fuseDrainLog, fuseDrainEnabled, fuseDrainFlush);
    }
}

fn fuseDrainLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *Fuse = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn fuseDrainEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *Fuse = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn fuseDrainFlush(ctx: usize): !void {
    let self_ptr: *Fuse = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

/// Drain combinator that silently ignores any error returned by the inner drain
/// (mirrors `slog::IgnoreResult`).
pub struct IgnoreResult {
    inner: Drain,
    ignored_errors: usize,

    pub static fn init(inner: Drain): IgnoreResult {
        return IgnoreResult { inner: inner, ignored_errors: 0 };
    }

    pub fn ignoredErrorCount(): usize {
        return _.ignored_errors;
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        _.inner.log(alloc, rec, kvs) catch {
            _.ignored_errors += 1;
        };
    }

    pub fn isEnabled(level: Level): bool {
        return _.inner.isEnabled(level);
    }

    pub fn flush(*_): !void {
        _.inner.flush() catch {
            _.ignored_errors += 1;
        };
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, ignoreResultLog, ignoreResultEnabled, ignoreResultFlush);
    }
}

fn ignoreResultLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *IgnoreResult = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn ignoreResultEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *IgnoreResult = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn ignoreResultFlush(ctx: usize): !void {
    let self_ptr: *IgnoreResult = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

/// Mutex-guarded drain wrapper with poison state tracking (mirrors `impl Drain for Mutex<D>`).
pub struct MutexDrain {
    inner: Drain,
    poisoned: bool,
    lock_count: usize,

    pub static fn init(inner: Drain): MutexDrain {
        return MutexDrain {
            inner: inner,
            poisoned: false,
            lock_count: 0,
        };
    }

    pub fn isPoisoned(): bool {
        return _.poisoned;
    }

    pub fn markPoisoned(*_) {
        _.poisoned = true;
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        if (_.poisoned) {
            return SlogError.MutexPoisoned;
        }
        _.lock_count += 1;
        try _.inner.log(alloc, rec, kvs);
    }

    pub fn isEnabled(level: Level): bool {
        return !_.poisoned && _.inner.isEnabled(level);
    }

    pub fn flush(*_): !void {
        if (_.poisoned) {
            return SlogError.MutexPoisoned;
        }
        try _.inner.flush();
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, mutexDrainLog, mutexDrainEnabled, mutexDrainFlush);
    }
}

fn mutexDrainLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *MutexDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn mutexDrainEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *MutexDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn mutexDrainFlush(ctx: usize): !void {
    let self_ptr: *MutexDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}
