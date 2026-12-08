// Prelude helpers and per-level metrics drain (StatsDrain) for slog.
const std = @import("std");
import { Level, FilterLevel, SlogError } from "./level.cp";
import { Key, LogValue, BytesKind } from "./key.cp";
import { SingleKV, OwnedKVList } from "./kv.cp";
import { Record } from "./record.cp";
import { Drain, Discard } from "./drain.cp";
import { Logger } from "./logger.cp";

/// Per-level record counters maintained by `StatsDrain`.
pub struct LogStats {
    critical: u64,
    err: u64,
    warning: u64,
    info: u64,
    debug: u64,
    trace: u64,
    errors_from_sink: u64,

    pub static fn zero(): LogStats {
        return LogStats {
            critical: 0,
            err: 0,
            warning: 0,
            info: 0,
            debug: 0,
            trace: 0,
            errors_from_sink: 0,
        };
    }

    /// Increment the counter for `lv`.
    pub fn recordLevel(*_, lv: Level) {
        if (lv == Level.critical) { _.critical += 1; }
        else if (lv == Level.err) { _.err += 1; }
        else if (lv == Level.warning) { _.warning += 1; }
        else if (lv == Level.info) { _.info += 1; }
        else if (lv == Level.debug) { _.debug += 1; }
        else { _.trace += 1; }
    }

    /// Total records observed across all levels.
    pub fn total(): u64 {
        return _.critical + _.err + _.warning + _.info + _.debug + _.trace;
    }

    /// Count of records at `lv`.
    pub fn countFor(lv: Level): u64 {
        if (lv == Level.critical) { return _.critical; }
        if (lv == Level.err) { return _.err; }
        if (lv == Level.warning) { return _.warning; }
        if (lv == Level.info) { return _.info; }
        if (lv == Level.debug) { return _.debug; }
        return _.trace;
    }

    /// Count of records at or above error severity (`critical + err`).
    pub fn errorSeverityCount(): u64 {
        return _.critical + _.err;
    }

    /// Reset all counters to zero.
    pub fn reset(*_) {
        _.critical = 0;
        _.err = 0;
        _.warning = 0;
        _.info = 0;
        _.debug = 0;
        _.trace = 0;
        _.errors_from_sink = 0;
    }
}

/// Transparent pass-through drain that records per-level counts before forwarding to `inner`.
pub struct StatsDrain {
    inner: Drain,
    stats: LogStats,

    pub static fn init(inner: Drain): StatsDrain {
        return StatsDrain {
            inner: inner,
            stats: LogStats.zero(),
        };
    }

    pub fn snapshot(): LogStats {
        return _.stats;
    }

    pub fn reset(*_) {
        _.stats.reset();
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        _.stats.recordLevel(rec.level());
        _.inner.log(alloc, rec, kvs) catch |e| {
            _.stats.errors_from_sink += 1;
            return e;
        };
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
        return Drain.init(ptr_addr, statsDrainLog, statsDrainEnabled, statsDrainFlush);
    }
}

fn statsDrainLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *StatsDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn statsDrainEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *StatsDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn statsDrainFlush(ctx: usize): !void {
    let self_ptr: *StatsDrain = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}

// --- Ergonomic prelude KV constructors (equivalent to `o!(k => v)` / `kv!(k => v)`) ---

pub fn kvStr(k: []const u8, v: []const u8): SingleKV {
    return SingleKV.str(k, v);
}

pub fn kvInt(k: []const u8, v: i64): SingleKV {
    return SingleKV.int(k, v);
}

pub fn kvUint(k: []const u8, v: u64): SingleKV {
    return SingleKV.uint(k, v);
}

pub fn kvFloat(k: []const u8, v: f64): SingleKV {
    return SingleKV.float(k, v);
}

pub fn kvBool(k: []const u8, v: bool): SingleKV {
    return SingleKV.flag(k, v);
}

pub fn kvErr(k: []const u8, msg: []const u8): SingleKV {
    return SingleKV.err(k, msg);
}

pub fn kvBytes(k: []const u8, data: []const u8, kind: BytesKind): SingleKV {
    return SingleKV.bytes(k, data, kind);
}

/// Create a discard logger (no-op sink).
pub fn discardLogger(): Logger {
    return Logger.discard();
}
