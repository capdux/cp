// Additional composable Drain combinators for slog:
// MapError, RuntimeLevelFilter, RingBufferDrain, SamplingDrain, TagFilterDrain,
// KvEnrichingDrain, and FanoutDrain.
const std = @import("std");
import { Level, FilterLevel, SlogError } from "./level.cp";
import { SingleKV, OwnedKVList } from "./kv.cp";
import { Record } from "./record.cp";
import { Drain, CapturedRecord } from "./drain.cp";

// --- 1. MapError (mirrors `slog::MapError`) ---

pub type MapErrorFn = *const fn(err: anyerror) anyerror;

/// Drain combinator that transforms errors returned by an inner drain (mirrors `slog::MapError`).
pub struct MapError {
    inner: Drain,
    mapper: MapErrorFn,

    pub static fn init(inner: Drain, mapper: MapErrorFn): MapError {
        return MapError { inner: inner, mapper: mapper };
    }

    pub fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        _.inner.log(alloc, rec, kvs) catch |e| {
            return _.mapper(e);
        };
    }

    pub fn isEnabled(level: Level): bool {
        return _.inner.isEnabled(level);
    }

    pub fn flush(): !void {
        _.inner.flush() catch |e| {
            return _.mapper(e);
        };
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, mapErrorLog, mapErrorEnabled, mapErrorFlush);
    }
}

fn mapErrorLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *MapError = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn mapErrorEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *MapError = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn mapErrorFlush(ctx: usize): !void {
    let self_ptr: *MapError = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

// --- 2. RuntimeLevelFilter (dynamically adjustable log level threshold) ---

/// Drain wrapper whose `FilterLevel` can be changed dynamically at runtime.
pub struct RuntimeLevelFilter {
    inner: Drain,
    current_level: FilterLevel,
    dropped_count: usize,

    pub static fn init(inner: Drain, initial: FilterLevel): RuntimeLevelFilter {
        return RuntimeLevelFilter {
            inner: inner,
            current_level: initial,
            dropped_count: 0,
        };
    }

    pub fn setLevel(*_, level: FilterLevel) {
        _.current_level = level;
    }

    pub fn getLevel(): FilterLevel {
        return _.current_level;
    }

    pub fn droppedCount(): usize {
        return _.dropped_count;
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        if (_.current_level.accepts(rec.level())) {
            try _.inner.log(alloc, rec, kvs);
        } else {
            _.dropped_count += 1;
        }
    }

    pub fn isEnabled(level: Level): bool {
        return _.current_level.accepts(level) && _.inner.isEnabled(level);
    }

    pub fn flush(): !void {
        try _.inner.flush();
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, runtimeLevelLog, runtimeLevelEnabled, runtimeLevelFlush);
    }
}

fn runtimeLevelLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *RuntimeLevelFilter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn runtimeLevelEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *RuntimeLevelFilter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn runtimeLevelFlush(ctx: usize): !void {
    let self_ptr: *RuntimeLevelFilter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

// --- 3. SamplingDrain (emits every N-th record, always passing critical/err) ---

/// Rate-limiting drain that forwards every `sample_rate`-th verbose record while
/// optionally always forwarding critical/error records.
pub struct SamplingDrain {
    inner: Drain,
    sample_rate: u64,
    always_pass_errors: bool,
    seen: u64,
    forwarded: u64,

    pub static fn init(inner: Drain, sample_rate: u64, always_pass_errors: bool): SamplingDrain {
        return SamplingDrain {
            inner: inner,
            sample_rate: if (sample_rate == 0) 1 else sample_rate,
            always_pass_errors: always_pass_errors,
            seen: 0,
            forwarded: 0,
        };
    }

    pub fn seenCount(): u64 {
        return _.seen;
    }

    pub fn forwardedCount(): u64 {
        return _.forwarded;
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        const idx = _.seen;
        _.seen += 1;
        if (_.always_pass_errors && rec.level().isAtLeast(Level.err)) {
            _.forwarded += 1;
            try _.inner.log(alloc, rec, kvs);
            return;
        }
        if ((idx % _.sample_rate) == 0) {
            _.forwarded += 1;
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
        return Drain.init(ptr_addr, samplingLog, samplingEnabled, samplingFlush);
    }
}

fn samplingLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *SamplingDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn samplingEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *SamplingDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn samplingFlush(ctx: usize): !void {
    let self_ptr: *SamplingDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

// --- 4. TagFilterDrain (filters records by exact or prefix tag match) ---

pub struct TagFilterDrain {
    inner: Drain,
    required_prefix: []const u8,
    exact_match: bool,

    pub static fn exact(inner: Drain, tag: []const u8): TagFilterDrain {
        return TagFilterDrain {
            inner: inner,
            required_prefix: tag,
            exact_match: true,
        };
    }

    pub static fn prefix(inner: Drain, tag_prefix: []const u8): TagFilterDrain {
        return TagFilterDrain {
            inner: inner,
            required_prefix: tag_prefix,
            exact_match: false,
        };
    }

    pub fn matches(tag: []const u8): bool {
        if (_.exact_match) {
            return std.mem.eql(u8, tag, _.required_prefix);
        }
        return std.mem.startsWith(u8, tag, _.required_prefix);
    }

    pub fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        if (_.matches(rec.tag())) {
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
        return Drain.init(ptr_addr, tagFilterLog, tagFilterEnabled, tagFilterFlush);
    }
}

fn tagFilterLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *TagFilterDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn tagFilterEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *TagFilterDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn tagFilterFlush(ctx: usize): !void {
    let self_ptr: *TagFilterDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

// --- 5. RingBufferDrain (bounded circular buffer retaining latest N records) ---

pub struct RingBufferDrain {
    slots: []CapturedRecord,
    occupied: []bool,
    cap: usize,
    head: usize,
    count: usize,
    total_logged: u64,

    pub static fn init(alloc: std.mem.Allocator, cap_limit: usize): !RingBufferDrain {
        const cap_val = if (cap_limit == 0) 1 else cap_limit;
        let slots = try unsafe { alloc.alloc(CapturedRecord, cap_val) };
        errdefer { unsafe { alloc.free(slots); } }
        let occupied = try unsafe { alloc.alloc(bool, cap_val) };
        for (i of 0..cap_val) {
            occupied[i] = false;
        }
        return RingBufferDrain {
            slots: slots,
            occupied: occupied,
            cap: cap_val,
            head: 0,
            count: 0,
            total_logged: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.cap) {
            if (_.occupied[i]) {
                _.slots[i].deinit(alloc);
                _.occupied[i] = false;
            }
        }
        unsafe { alloc.free(_.slots); }
        unsafe { alloc.free(_.occupied); }
        _.count = 0;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn capacity(): usize {
        return _.cap;
    }

    pub fn totalLogged(): u64 {
        return _.total_logged;
    }

    /// Return the `i`-th oldest record currently stored in the ring (`0..len()`).
    pub fn getOldest(index: usize): CapturedRecord? {
        if (index >= _.count) {
            return null;
        }
        const start = if (_.count < _.cap) 0 else _.head;
        const pos = (start + index) % _.cap;
        if (!_.occupied[pos]) {
            return null;
        }
        return _.slots[pos];
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        const m_dup = unsafe { alloc.dupe(u8, rec.msg()) } catch return SlogError.OutOfMemory;
        const t_dup = unsafe { alloc.dupe(u8, rec.tag()) } catch {
            unsafe { alloc.free(m_dup); }
            return SlogError.OutOfMemory;
        };
        if (_.occupied[_.head]) {
            _.slots[_.head].deinit(alloc);
        }
        _.slots[_.head] = CapturedRecord {
            level: rec.level(),
            msg: m_dup,
            tag: t_dup,
            kv_count: kvs.len() + rec.kvCount(),
        };
        _.occupied[_.head] = true;
        _.head = (_.head + 1) % _.cap;
        if (_.count < _.cap) {
            _.count += 1;
        }
        _.total_logged += 1;
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, ringBufferLog, ringBufferEnabled, ringBufferFlush);
    }
}

fn ringBufferLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *RingBufferDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn ringBufferEnabled(_ctx: usize, _level: Level): bool {
    return true;
}

fn ringBufferFlush(_ctx: usize): !void {
    return;
}

// --- 6. FanoutDrain (broadcasts every log record to up to 8 child drains) ---

pub struct FanoutDrain {
    sinks: [8]Drain,
    sink_count: usize,

    pub static fn init(): FanoutDrain {
        return FanoutDrain {
            sinks: std.mem.zeroes([8]Drain),
            sink_count: 0,
        };
    }

    pub fn addSink(*_, sink: Drain): bool {
        if (_.sink_count >= 8) {
            return false;
        }
        _.sinks[_.sink_count] = sink;
        _.sink_count += 1;
        return true;
    }

    pub fn len(): usize {
        return _.sink_count;
    }

    pub fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        let first_err: anyerror? = null;
        let i: usize = 0;
        while (i < _.sink_count) {
            _.sinks[i].log(alloc, rec, kvs) catch |e| {
                if (first_err == null) {
                    first_err = e;
                }
            };
            i += 1;
        }
        if (fe := first_err) {
            return fe;
        }
    }

    pub fn isEnabled(level: Level): bool {
        let i: usize = 0;
        while (i < _.sink_count) {
            if (_.sinks[i].isEnabled(level)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn flush(): !void {
        let first_err: anyerror? = null;
        let i: usize = 0;
        while (i < _.sink_count) {
            _.sinks[i].flush() catch |e| {
                if (first_err == null) {
                    first_err = e;
                }
            };
            i += 1;
        }
        if (fe := first_err) {
            return fe;
        }
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, fanoutLog, fanoutEnabled, fanoutFlush);
    }
}

fn fanoutLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *FanoutDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn fanoutEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *FanoutDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn fanoutFlush(ctx: usize): !void {
    let self_ptr: *FanoutDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}
