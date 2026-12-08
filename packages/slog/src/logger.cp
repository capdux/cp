// Logger: hierarchical contextual structured logger (port of slog::Logger).
const std = @import("std");
import { Level, FilterLevel, SlogError, staticMaxLevel } from "./level.cp";
import { Key, LogValue } from "./key.cp";
import { SingleKV, BorrowedKV, OwnedKVList } from "./kv.cp";
import { Record, RecordLocation, RecordStatic } from "./record.cp";
import { Drain, Discard } from "./drain.cp";

/// Structured contextual logger holding a target `Drain` and an `OwnedKVList` of
/// inherited context fields (mirrors `slog::Logger`).
pub struct Logger {
    drain: Drain,
    kv_list: OwnedKVList,

    /// Create a root `Logger` with the given `Drain` and initial key-value pairs.
    pub static fn root(alloc: std.mem.Allocator, drain: Drain, kvs: []const SingleKV): !Logger {
        const kv_items = try OwnedKVList.fromSlice(alloc, kvs);
        return Logger {
            drain: drain,
            kv_list: kv_items,
        };
    }

    /// Create a root `Logger` with no initial key-value pairs.
    pub static fn rootEmpty(drain: Drain): Logger {
        return Logger {
            drain: drain,
            kv_list: OwnedKVList.init(),
        };
    }

    /// Create a no-op `Logger` backed by `Discard`.
    pub static fn discard(): Logger {
        const d = Discard.init();
        return Logger.rootEmpty(d.asDrain());
    }

    /// Build a child `Logger` inheriting all contextual key-value pairs from this logger
    /// plus `extra` (mirrors `Logger::new`).
    pub fn newChild(alloc: std.mem.Allocator, extra: []const SingleKV): !Logger {
        const child_list = try _.kv_list.extend(alloc, extra);
        return Logger {
            drain: _.drain,
            kv_list: child_list,
        };
    }

    /// Convenience helper to create a child `Logger` with a single additional `(key, value)`.
    pub fn withKv(alloc: std.mem.Allocator, kv: SingleKV): !Logger {
        const one: [1]SingleKV = [kv];
        return try _.newChild(alloc, one[0..1]);
    }

    /// Clone this `Logger` and its contextual key-value list.
    pub fn clone(alloc: std.mem.Allocator): !Logger {
        return Logger {
            drain: _.drain,
            kv_list: try _.kv_list.clone(alloc),
        };
    }

    /// Free memory owned by this logger's `OwnedKVList`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.kv_list.deinit(alloc);
    }

    /// Access the contextual `OwnedKVList` attached to this logger.
    pub fn list(): OwnedKVList {
        return _.kv_list;
    }

    /// Number of contextual key-value pairs attached to this logger.
    pub fn kvCount(): usize {
        return _.kv_list.len();
    }

    /// Nesting depth of child logger scopes.
    pub fn scopeDepth(): usize {
        return _.kv_list.depth();
    }

    /// Log a pre-constructed `Record` to the underlying drain.
    pub fn log(alloc: std.mem.Allocator, rec: Record): !void {
        if (!staticMaxLevel().accepts(rec.level())) {
            return;
        }
        try _.drain.log(alloc, rec, _.kv_list);
    }

    /// Log a message at `level` with optional tag, source location, and statement-local KVs.
    pub fn logFull(
        alloc: std.mem.Allocator,
        level: Level,
        msg: []const u8,
        tag: []const u8,
        loc: RecordLocation,
        kvs: []const SingleKV,
    ): !void {
        const rstatic = RecordStatic.init(loc, level, tag);
        const rec = Record.init(rstatic, msg, BorrowedKV.fromSlice(kvs));
        try _.log(alloc, rec);
    }

    /// Log a message at `level` with statement-local KVs.
    pub fn logWith(
        alloc: std.mem.Allocator,
        level: Level,
        msg: []const u8,
        kvs: []const SingleKV,
    ): !void {
        const rec = Record.simple(level, msg, kvs);
        try _.log(alloc, rec);
    }

    // --- Level convenience methods (mirrors `crit!`, `error!`, `warn!`, `info!`, `debug!`, `trace!`) ---

    pub fn crit(alloc: std.mem.Allocator, msg: []const u8, kvs: []const SingleKV): !void {
        try _.logWith(alloc, Level.critical, msg, kvs);
    }

    pub fn err(alloc: std.mem.Allocator, msg: []const u8, kvs: []const SingleKV): !void {
        try _.logWith(alloc, Level.err, msg, kvs);
    }

    pub fn warn(alloc: std.mem.Allocator, msg: []const u8, kvs: []const SingleKV): !void {
        try _.logWith(alloc, Level.warning, msg, kvs);
    }

    pub fn info(alloc: std.mem.Allocator, msg: []const u8, kvs: []const SingleKV): !void {
        try _.logWith(alloc, Level.info, msg, kvs);
    }

    pub fn debug(alloc: std.mem.Allocator, msg: []const u8, kvs: []const SingleKV): !void {
        try _.logWith(alloc, Level.debug, msg, kvs);
    }

    pub fn trace(alloc: std.mem.Allocator, msg: []const u8, kvs: []const SingleKV): !void {
        try _.logWith(alloc, Level.trace, msg, kvs);
    }

    /// Log a plain message without extra KVs.
    pub fn critMsg(alloc: std.mem.Allocator, msg: []const u8): !void {
        try _.logWith(alloc, Level.critical, msg, &.{});
    }

    pub fn errMsg(alloc: std.mem.Allocator, msg: []const u8): !void {
        try _.logWith(alloc, Level.err, msg, &.{});
    }

    pub fn warnMsg(alloc: std.mem.Allocator, msg: []const u8): !void {
        try _.logWith(alloc, Level.warning, msg, &.{});
    }

    pub fn infoMsg(alloc: std.mem.Allocator, msg: []const u8): !void {
        try _.logWith(alloc, Level.info, msg, &.{});
    }

    pub fn debugMsg(alloc: std.mem.Allocator, msg: []const u8): !void {
        try _.logWith(alloc, Level.debug, msg, &.{});
    }

    pub fn traceMsg(alloc: std.mem.Allocator, msg: []const u8): !void {
        try _.logWith(alloc, Level.trace, msg, &.{});
    }

    // --- Level enablement checks (mirrors `Logger::is_*_enabled`) ---

    pub fn isEnabled(level: Level): bool {
        return staticMaxLevel().accepts(level) && _.drain.isEnabled(level);
    }

    pub fn isCritEnabled(): bool {
        return _.isEnabled(Level.critical);
    }

    pub fn isErrEnabled(): bool {
        return _.isEnabled(Level.err);
    }

    pub fn isWarnEnabled(): bool {
        return _.isEnabled(Level.warning);
    }

    pub fn isInfoEnabled(): bool {
        return _.isEnabled(Level.info);
    }

    pub fn isDebugEnabled(): bool {
        return _.isEnabled(Level.debug);
    }

    pub fn isTraceEnabled(): bool {
        return _.isEnabled(Level.trace);
    }

    /// Flush the underlying drain.
    pub fn flush(): !void {
        try _.drain.flush();
    }
}
