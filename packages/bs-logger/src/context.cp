// Log contexts key-value container (bs-logger@0.2.6)
const std = @import("std");

pub struct LogContexts {
    pub const application: string = "application";
    pub const hostname: string = "hostname";
    pub const logLevel: string = "logLevel";
    pub const namespace: string = "namespace";
    pub const package: string = "package";
}

pub struct ContextEntry {
    key: string,
    value: string,
}

pub struct LogContext {
    entries: std.ArrayList(ContextEntry),
    log_level: i32?,

    pub static fn init(): LogContext {
        return LogContext { entries: .empty, log_level: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { alloc.free(e.key); }
            unsafe { alloc.free(e.value); }
        }
        _.entries.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !LogContext {
        let out = LogContext.init();
        out.log_level = _.log_level;
        for (e of _.entries.items) {
            try out.set(alloc, e.key, e.value);
        }
        return out;
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: string, value: string): !void {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                unsafe { alloc.free(_.entries.items[i].value); }
                _.entries.items[i].value = try unsafe { alloc.dupe(u8, value) };
                return;
            }
        }
        try _.entries.append(alloc, ContextEntry {
            key: try unsafe { alloc.dupe(u8, key) },
            value: try unsafe { alloc.dupe(u8, value) },
        });
    }

    pub fn get(key: string): string? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    pub fn mergeSlice(*_, alloc: std.mem.Allocator, extra: []const ContextEntry): !void {
        for (e of extra) {
            try _.set(alloc, e.key, e.value);
        }
    }
}
