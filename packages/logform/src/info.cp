// logform/src/info.cp — Core LogInfo container, level configs, ANSI color table, and JSON serializer
const std = @import("std");

pub const LogformError = error{
    InvalidFormat,
    OutOfMemory,
};

pub const LEVEL_SYMBOL: []const u8 = "Symbol(level)";
pub const MESSAGE_SYMBOL: []const u8 = "Symbol(message)";
pub const SPLAT_SYMBOL: []const u8 = "Symbol(splat)";

pub struct LevelDef {
    name: []const u8,
    priority: u8,
    color: []const u8,
}

pub const NPM_LEVELS: [7]LevelDef = [
    LevelDef { name: "error", priority: 0, color: "red" },
    LevelDef { name: "warn", priority: 1, color: "yellow" },
    LevelDef { name: "info", priority: 2, color: "green" },
    LevelDef { name: "http", priority: 3, color: "green" },
    LevelDef { name: "verbose", priority: 4, color: "cyan" },
    LevelDef { name: "debug", priority: 5, color: "blue" },
    LevelDef { name: "silly", priority: 6, color: "magenta" },
];

pub const CLI_LEVELS: [7]LevelDef = [
    LevelDef { name: "error", priority: 0, color: "red" },
    LevelDef { name: "warn", priority: 1, color: "yellow" },
    LevelDef { name: "help", priority: 2, color: "cyan" },
    LevelDef { name: "data", priority: 3, color: "grey" },
    LevelDef { name: "info", priority: 4, color: "green" },
    LevelDef { name: "debug", priority: 5, color: "blue" },
    LevelDef { name: "prompt", priority: 6, color: "grey" },
];

pub const SYSLOG_LEVELS: [8]LevelDef = [
    LevelDef { name: "emerg", priority: 0, color: "red" },
    LevelDef { name: "alert", priority: 1, color: "yellow" },
    LevelDef { name: "crit", priority: 2, color: "red" },
    LevelDef { name: "error", priority: 3, color: "red" },
    LevelDef { name: "warning", priority: 4, color: "red" },
    LevelDef { name: "notice", priority: 5, color: "yellow" },
    LevelDef { name: "info", priority: 6, color: "green" },
    LevelDef { name: "debug", priority: 7, color: "blue" },
];

pub enum FieldKind {
    str,
    int,
    float,
    boolean,
    null_val,
    raw_json,
}

pub struct FieldEntry {
    key: []u8,
    kind: FieldKind,
    str_val: []u8 = &.{},
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    bool_val: bool = false,
}

pub struct LogInfo {
    level: []u8,
    raw_level: []u8,
    message: []u8,
    rendered: ([]u8)? = null,
    splat: [][]u8 = &.{},
    fields: std.ArrayList(FieldEntry) = .empty,
    err_stack: ([]u8)? = null,
    err_cause: ([]u8)? = null,
    dropped: bool = false,

    pub static fn init(alloc: std.mem.Allocator, level: []const u8, message: []const u8): LogInfo! {
        return LogInfo {
            level: try unsafe { alloc.dupe(u8, level) },
            raw_level: try unsafe { alloc.dupe(u8, level) },
            message: try unsafe { alloc.dupe(u8, message) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.level); }
        unsafe { alloc.free(_.raw_level); }
        unsafe { alloc.free(_.message); }
        if (r := _.rendered) unsafe { alloc.free(r); }
        for (i of 0.._.splat.len) unsafe { alloc.free(_.splat[i]); }
        if (_.splat.len > 0) unsafe { alloc.free(_.splat); }
        for (i of 0.._.fields.items.len) {
            unsafe { alloc.free(_.fields.items[i].key); }
            if (_.fields.items[i].str_val.len > 0) unsafe { alloc.free(_.fields.items[i].str_val); }
        }
        _.fields.deinit(alloc);
        if (s := _.err_stack) unsafe { alloc.free(s); }
        if (c := _.err_cause) unsafe { alloc.free(c); }
    }

    pub fn setRendered(*_, alloc: std.mem.Allocator, text: []const u8): void! {
        if (old := _.rendered) unsafe { alloc.free(old); }
        _.rendered = try unsafe { alloc.dupe(u8, text) };
    }

    pub fn setMessage(*_, alloc: std.mem.Allocator, text: []const u8): void! {
        unsafe { alloc.free(_.message); }
        _.message = try unsafe { alloc.dupe(u8, text) };
    }

    pub fn setLevel(*_, alloc: std.mem.Allocator, text: []const u8): void! {
        unsafe { alloc.free(_.level); }
        _.level = try unsafe { alloc.dupe(u8, text) };
    }

    pub fn setSplat(*_, alloc: std.mem.Allocator, items: []const []const u8): void! {
        for (i of 0.._.splat.len) unsafe { alloc.free(_.splat[i]); }
        if (_.splat.len > 0) unsafe { alloc.free(_.splat); }
        let arr = try unsafe { alloc.alloc([]u8, items.len) };
        for (i of 0..items.len) arr[i] = try unsafe { alloc.dupe(u8, items[i]) };
        _.splat = arr;
    }

    pub fn setFieldStr(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): void! {
        for (i of 0.._.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].key, key)) {
                if (_.fields.items[i].str_val.len > 0) unsafe { alloc.free(_.fields.items[i].str_val); }
                _.fields.items[i].kind = .str;
                _.fields.items[i].str_val = try unsafe { alloc.dupe(u8, val) };
                return;
            }
        }
        try _.fields.append(alloc, FieldEntry {
            key: try unsafe { alloc.dupe(u8, key) },
            kind: .str,
            str_val: try unsafe { alloc.dupe(u8, val) },
        });
    }

    pub fn setFieldRawJson(*_, alloc: std.mem.Allocator, key: []const u8, raw: []const u8): void! {
        for (i of 0.._.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].key, key)) {
                if (_.fields.items[i].str_val.len > 0) unsafe { alloc.free(_.fields.items[i].str_val); }
                _.fields.items[i].kind = .raw_json;
                _.fields.items[i].str_val = try unsafe { alloc.dupe(u8, raw) };
                return;
            }
        }
        try _.fields.append(alloc, FieldEntry {
            key: try unsafe { alloc.dupe(u8, key) },
            kind: .raw_json,
            str_val: try unsafe { alloc.dupe(u8, raw) },
        });
    }

    pub fn setFieldInt(*_, alloc: std.mem.Allocator, key: []const u8, val: i64): void! {
        for (i of 0.._.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].key, key)) {
                if (_.fields.items[i].str_val.len > 0) { unsafe { alloc.free(_.fields.items[i].str_val); } _.fields.items[i].str_val = &.{}; }
                _.fields.items[i].kind = .int;
                _.fields.items[i].int_val = val;
                return;
            }
        }
        try _.fields.append(alloc, FieldEntry { key: try unsafe { alloc.dupe(u8, key) }, kind: .int, int_val: val });
    }

    pub fn setFieldBool(*_, alloc: std.mem.Allocator, key: []const u8, val: bool): void! {
        for (i of 0.._.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].key, key)) {
                if (_.fields.items[i].str_val.len > 0) { unsafe { alloc.free(_.fields.items[i].str_val); } _.fields.items[i].str_val = &.{}; }
                _.fields.items[i].kind = .boolean;
                _.fields.items[i].bool_val = val;
                return;
            }
        }
        try _.fields.append(alloc, FieldEntry { key: try unsafe { alloc.dupe(u8, key) }, kind: .boolean, bool_val: val });
    }

    pub fn getFieldStr(key: []const u8): ([]const u8)? {
        for (i of 0.._.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].key, key)) {
                if (_.fields.items[i].kind == .str or _.fields.items[i].kind == .raw_json) return _.fields.items[i].str_val;
                return null;
            }
        }
        return null;
    }

    pub fn removeField(*_, alloc: std.mem.Allocator, key: []const u8): bool {
        for (i of 0.._.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].key, key)) {
                const removed = _.fields.orderedRemove(i);
                unsafe { alloc.free(removed.key); }
                if (removed.str_val.len > 0) unsafe { alloc.free(removed.str_val); }
                return true;
            }
        }
        return false;
    }
}

pub fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void! {
    try out.append(alloc, '"');
    for (i of 0..s.len) {
        const c = s[i];
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => {
                if (c < 0x20) {
                    let esc_buf: [6]u8 = undefined;
                    const esc = std.fmt.bufPrint(&esc_buf, "\\u{x:0>4}", .{c}) catch unreachable;
                    try out.appendSlice(alloc, esc);
                } else {
                    try out.append(alloc, c);
                }
            },
        }
    }
    try out.append(alloc, '"');
}

pub fn appendFieldValueJson(alloc: std.mem.Allocator, out: *std.ArrayList(u8), f: FieldEntry): void! {
    let num_buf: [64]u8 = undefined;
    switch (f.kind) {
        .str => try appendJsonEscaped(alloc, out, f.str_val),
        .raw_json => try out.appendSlice(alloc, f.str_val),
        .int => {
            const s = std.fmt.bufPrint(&num_buf, "{d}", .{f.int_val}) catch unreachable;
            try out.appendSlice(alloc, s);
        },
        .float => {
            const s = std.fmt.bufPrint(&num_buf, "{d}", .{f.float_val}) catch unreachable;
            try out.appendSlice(alloc, s);
        },
        .boolean => try out.appendSlice(alloc, if (f.bool_val) "true" else "false"),
        .null_val => try out.appendSlice(alloc, "null"),
    }
}

pub struct AnsiPair { open: []const u8, close: []const u8 }

pub fn lookupAnsiColor(name: []const u8): AnsiPair? {
    if (std.mem.eql(u8, name, "black")) return AnsiPair { open: "\x1b[30m", close: "\x1b[39m" };
    if (std.mem.eql(u8, name, "red")) return AnsiPair { open: "\x1b[31m", close: "\x1b[39m" };
    if (std.mem.eql(u8, name, "green")) return AnsiPair { open: "\x1b[32m", close: "\x1b[39m" };
    if (std.mem.eql(u8, name, "yellow")) return AnsiPair { open: "\x1b[33m", close: "\x1b[39m" };
    if (std.mem.eql(u8, name, "blue")) return AnsiPair { open: "\x1b[34m", close: "\x1b[39m" };
    if (std.mem.eql(u8, name, "magenta")) return AnsiPair { open: "\x1b[35m", close: "\x1b[39m" };
    if (std.mem.eql(u8, name, "cyan")) return AnsiPair { open: "\x1b[36m", close: "\x1b[39m" };
    if (std.mem.eql(u8, name, "white")) return AnsiPair { open: "\x1b[37m", close: "\x1b[39m" };
    if (std.mem.eql(u8, name, "gray") or std.mem.eql(u8, name, "grey")) return AnsiPair { open: "\x1b[90m", close: "\x1b[39m" };
    if (std.mem.eql(u8, name, "bold")) return AnsiPair { open: "\x1b[1m", close: "\x1b[22m" };
    if (std.mem.eql(u8, name, "dim")) return AnsiPair { open: "\x1b[2m", close: "\x1b[22m" };
    if (std.mem.eql(u8, name, "italic")) return AnsiPair { open: "\x1b[3m", close: "\x1b[23m" };
    if (std.mem.eql(u8, name, "underline")) return AnsiPair { open: "\x1b[4m", close: "\x1b[24m" };
    if (std.mem.eql(u8, name, "inverse")) return AnsiPair { open: "\x1b[7m", close: "\x1b[27m" };
    if (std.mem.eql(u8, name, "bgRed")) return AnsiPair { open: "\x1b[41m", close: "\x1b[49m" };
    if (std.mem.eql(u8, name, "bgGreen")) return AnsiPair { open: "\x1b[42m", close: "\x1b[49m" };
    if (std.mem.eql(u8, name, "bgYellow")) return AnsiPair { open: "\x1b[43m", close: "\x1b[49m" };
    if (std.mem.eql(u8, name, "bgBlue")) return AnsiPair { open: "\x1b[44m", close: "\x1b[49m" };
    return null;
}
