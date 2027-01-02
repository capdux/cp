import { ManagedVec } from "cap:col";
const std = @import("std");

pub err JakeError {
    OutOfMemory,
    TaskNotFound,
    CyclicDependency,
    TaskFailed,
    InvalidArgument,
    InvalidRule,
    FileNotFound,
    CommandFailed,
    NamespaceNotFound,
    InvalidVersion,
    DirtyRepository,
}

pub enum LogLevel {
    Info,
    Warn,
    Error,
}

pub struct LogRecord {
    pub level: LogLevel = LogLevel.Info,
    pub message: []u8 = "",
}

pub struct Logger {
    pub quiet: bool = false,
    pub capture: bool = true,
    pub records: ManagedVec<LogRecord> = ManagedVec<LogRecord>.init(std.heap.page_allocator),

    pub static fn init(quiet: bool): Logger {
        return Logger{
            quiet: quiet,
            capture: true,
            records: ManagedVec<LogRecord>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (r of _.records.items) {
            if (r.message.len > 0) unsafe { allocator.free(r.message); }
        }
        _.records.deinit();
    }

    pub fn log(*_, allocator: std.mem.Allocator, msg: []const u8): !void {
        if (_.quiet) return;
        if (_.capture) {
            if (_.records.buf.len == 0) _.records.alloc = allocator;
            try _.records.push(LogRecord{
                level: LogLevel.Info,
                message: try unsafe { allocator.dupe(u8, msg) },
            });
        }
    }

    pub fn warn(*_, allocator: std.mem.Allocator, msg: []const u8): !void {
        if (_.quiet) return;
        if (_.capture) {
            if (_.records.buf.len == 0) _.records.alloc = allocator;
            try _.records.push(LogRecord{
                level: LogLevel.Warn,
                message: try unsafe { allocator.dupe(u8, msg) },
            });
        }
    }

    pub fn err(*_, allocator: std.mem.Allocator, msg: []const u8): !void {
        if (_.capture) {
            if (_.records.buf.len == 0) _.records.alloc = allocator;
            try _.records.push(LogRecord{
                level: LogLevel.Error,
                message: try unsafe { allocator.dupe(u8, msg) },
            });
        }
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (r of _.records.items) {
            if (r.message.len > 0) unsafe { allocator.free(r.message); }
        }
        _.records.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.records.items.len;
    }

    pub fn lastMessage(): ([]const u8)? {
        if (_.records.items.len == 0) return null;
        return _.records.items[_.records.items.len - 1].message;
    }
}
