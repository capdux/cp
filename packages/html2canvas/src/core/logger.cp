// Structured diagnostic logger (port of core/logger.ts)
const std = @import("std");
import { ManagedVec } from "cap:col";

pub enum LogLevel {
    Debug,
    Info,
    Warn,
    Error,
}

pub struct LogEntry {
    pub level: LogLevel,
    pub elapsed_ms: i64,
    pub message: []const u8,
}

pub struct LoggerOptions {
    pub id: []const u8 = "#1",
    pub enabled: bool = false,
}

pub struct Logger {
    pub id: []const u8,
    pub enabled: bool,
    pub start_ms: i64,
    pub tick: i64,
    pub entries: ManagedVec<LogEntry>,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, opts: LoggerOptions): Logger {
        return Logger {
            id: opts.id,
            enabled: opts.enabled,
            start_ms: 0,
            tick: 0,
            entries: ManagedVec<LogEntry>.init(alloc),
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        for (entry of _.entries.items) {
            unsafe { _.alloc.free(entry.message); }
        }
        _.entries.deinit();
    }

    pub fn getTime(*_): i64 {
        _.tick += 1;
        return _.tick - _.start_ms;
    }

    fn record(*_, level: LogLevel, msg: []const u8) {
        if (!_.enabled) return;
        const copy = unsafe { _.alloc.dupe(u8, msg) } catch return;
        const elapsed = _.getTime();
        _.entries.push(LogEntry {
            level: level,
            elapsed_ms: elapsed,
            message: copy,
        }) catch {
            unsafe { _.alloc.free(copy); }
        };
    }

    pub fn debug(*_, msg: []const u8) {
        _.record(LogLevel.Debug, msg);
    }

    pub fn info(*_, msg: []const u8) {
        _.record(LogLevel.Info, msg);
    }

    pub fn warn(*_, msg: []const u8) {
        _.record(LogLevel.Warn, msg);
    }

    pub fn errorLog(*_, msg: []const u8) {
        _.record(LogLevel.Error, msg);
    }

    pub fn entryCount(): usize {
        return _.entries.items.len;
    }

    pub fn clear(*_) {
        for (entry of _.entries.items) {
            unsafe { _.alloc.free(entry.message); }
        }
        _.entries.clearRetainingCapacity();
    }
}
