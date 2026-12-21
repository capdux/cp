// Types, constants, log levels, and global state for roarr (npm/roarr@7.21.7)
const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

pub const ROARR_LOG_FORMAT_VERSION: []const u8 = "2.0.0";
pub const MAX_ONCE_ENTRIES: usize = 1000;
pub const DEFAULT_MAX_BREADTH: usize = 20;
pub const DEFAULT_MAX_DEPTH: usize = 10;

pub const LogLevels = struct {
    pub const trace: u8 = 10;
    pub const debug: u8 = 20;
    pub const info: u8 = 30;
    pub const warn: u8 = 40;
    pub const err: u8 = 50;
    pub const fatal: u8 = 60;
};

pub const LogLevelName = enum {
    trace,
    debug,
    info,
    warn,
    err,
    fatal,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .trace => "trace",
            .debug => "debug",
            .info => "info",
            .warn => "warn",
            .err => "error",
            .fatal => "fatal",
        };
    }

    pub fn numeric(): u8 {
        return switch (_) {
            .trace => LogLevels.trace,
            .debug => LogLevels.debug,
            .info => LogLevels.info,
            .warn => LogLevels.warn,
            .err => LogLevels.err,
            .fatal => LogLevels.fatal,
        };
    }
};

pub fn getLogLevelName(numeric_level: u8): []const u8 {
    if (numeric_level <= 10) return "trace";
    if (numeric_level <= 20) return "debug";
    if (numeric_level <= 30) return "info";
    if (numeric_level <= 40) return "warn";
    if (numeric_level <= 50) return "error";
    return "fatal";
}

pub fn getLogLevelEnum(numeric_level: u8): LogLevelName {
    if (numeric_level <= 10) return .trace;
    if (numeric_level <= 20) return .debug;
    if (numeric_level <= 30) return .info;
    if (numeric_level <= 40) return .warn;
    if (numeric_level <= 50) return .err;
    return .fatal;
}

pub fn parseLogLevelName(name: []const u8): u8? {
    if (eqIgnoreCase(name, "trace")) return LogLevels.trace;
    if (eqIgnoreCase(name, "debug")) return LogLevels.debug;
    if (eqIgnoreCase(name, "info")) return LogLevels.info;
    if (eqIgnoreCase(name, "warn") || eqIgnoreCase(name, "warning")) return LogLevels.warn;
    if (eqIgnoreCase(name, "error") || eqIgnoreCase(name, "err")) return LogLevels.err;
    if (eqIgnoreCase(name, "fatal")) return LogLevels.fatal;
    return null;
}

pub fn isTruthy(val: ([]const u8)?): bool {
    const s = val orelse return false;
    if (s.len == 0) return false;
    if (std.mem.eql(u8, s, "1")) return true;
    if (eqIgnoreCase(s, "true")) return true;
    if (eqIgnoreCase(s, "yes")) return true;
    if (eqIgnoreCase(s, "on")) return true;
    return false;
}

pub const ContextValueKind = enum {
    null_val,
    bool_val,
    int_val,
    float_val,
    str_val,
    raw_json,
};

pub struct ContextValue {
    pub kind: ContextValueKind,
    pub b: bool = false,
    pub i: i64 = 0,
    pub f: f64 = 0.0,
    pub s: []const u8 = "",

    pub static fn nil(): ContextValue {
        return ContextValue { kind: .null_val };
    }
    pub static fn boolean(v: bool): ContextValue {
        return ContextValue { kind: .bool_val, b: v };
    }
    pub static fn integer(v: i64): ContextValue {
        return ContextValue { kind: .int_val, i: v };
    }
    pub static fn float(v: f64): ContextValue {
        return ContextValue { kind: .float_val, f: v };
    }
    pub static fn text(v: []const u8): ContextValue {
        return ContextValue { kind: .str_val, s: v };
    }
    pub static fn rawJson(v: []const u8): ContextValue {
        return ContextValue { kind: .raw_json, s: v };
    }
}

pub struct ContextField {
    pub key: []const u8,
    pub value: ContextValue,

    pub static fn str(k: []const u8, v: []const u8): ContextField {
        return ContextField { key: k, value: ContextValue.text(v) };
    }
    pub static fn int(k: []const u8, v: i64): ContextField {
        return ContextField { key: k, value: ContextValue.integer(v) };
    }
    pub static fn float(k: []const u8, v: f64): ContextField {
        return ContextField { key: k, value: ContextValue.float(v) };
    }
    pub static fn boolean(k: []const u8, v: bool): ContextField {
        return ContextField { key: k, value: ContextValue.boolean(v) };
    }
    pub static fn nil(k: []const u8): ContextField {
        return ContextField { key: k, value: ContextValue.nil() };
    }
    pub static fn raw(k: []const u8, v: []const u8): ContextField {
        return ContextField { key: k, value: ContextValue.rawJson(v) };
    }
}

pub struct OwnedContextField {
    pub key: []u8,
    pub kind: ContextValueKind,
    pub b: bool = false,
    pub i: i64 = 0,
    pub f: f64 = 0.0,
    pub s: []u8 = "",

    pub static fn fromField(allocator: std.mem.Allocator, field: ContextField): !OwnedContextField {
        const kcopy = try unsafe { allocator.dupe(u8, field.key) };
        errdefer { unsafe { allocator.free(kcopy); } }
        const scopy: []u8 = if (field.value.kind == .str_val || field.value.kind == .raw_json)
            try unsafe { allocator.dupe(u8, field.value.s) }
        else
            try unsafe { allocator.alloc(u8, 0) };
        return OwnedContextField {
            key: kcopy,
            kind: field.value.kind,
            b: field.value.b,
            i: field.value.i,
            f: field.value.f,
            s: scopy,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !OwnedContextField {
        const kcopy = try unsafe { allocator.dupe(u8, _.key) };
        errdefer { unsafe { allocator.free(kcopy); } }
        const scopy: []u8 = if (_.kind == .str_val || _.kind == .raw_json)
            try unsafe { allocator.dupe(u8, _.s) }
        else
            try unsafe { allocator.alloc(u8, 0) };
        return OwnedContextField {
            key: kcopy,
            kind: _.kind,
            b: _.b,
            i: _.i,
            f: _.f,
            s: scopy,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        if ((_.kind == .str_val || _.kind == .raw_json) && _.s.len > 0) {
            unsafe { allocator.free(_.s); }
        }
    }
}

pub struct RoarrRecord {
    pub sequence: []u8,
    pub time: i64,
    pub version: []const u8,
    pub text: []u8,
    pub log_level: u8,
    pub context_fields: std.ArrayListUnmanaged(OwnedContextField) = .empty,

    pub fn getField(key: []const u8): OwnedContextField? {
        for (f of _.context_fields.items) {
            if (std.mem.eql(u8, f.key, key)) return f;
        }
        return null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.sequence); }
        unsafe { allocator.free(_.text); }
        for (i of 0.._.context_fields.items.len) {
            _.context_fields.items[i].deinit(allocator);
        }
        _.context_fields.deinit(allocator);
    }
}

pub struct PrintfArg {
    pub kind: ContextValueKind,
    pub b: bool = false,
    pub i: i64 = 0,
    pub f: f64 = 0.0,
    pub s: []const u8 = "",

    pub static fn str(v: []const u8): PrintfArg { return PrintfArg { kind: .str_val, s: v }; }
    pub static fn int(v: i64): PrintfArg { return PrintfArg { kind: .int_val, i: v }; }
    pub static fn float(v: f64): PrintfArg { return PrintfArg { kind: .float_val, f: v }; }
    pub static fn boolean(v: bool): PrintfArg { return PrintfArg { kind: .bool_val, b: v }; }
    pub static fn nil(): PrintfArg { return PrintfArg { kind: .null_val }; }
}

pub struct RoarrGlobalState {
    pub allocator: std.mem.Allocator,
    pub sequence: u64 = 0,
    pub sequence_root: ([]u8)? = null,
    pub nested_sequence: u64 = 0,
    pub versions: [1][]const u8 = [ROARR_LOG_FORMAT_VERSION],
    pub once_keys: std.ArrayListUnmanaged([]u8) = .empty,
    pub enabled: bool = true,
    pub min_level: u8 = LogLevels.trace,
    pub max_breadth: usize = DEFAULT_MAX_BREADTH,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,

    pub static fn init(allocator: std.mem.Allocator): RoarrGlobalState {
        return RoarrGlobalState {
            allocator: allocator,
            sequence: 0,
            sequence_root: null,
            nested_sequence: 0,
            versions: [ROARR_LOG_FORMAT_VERSION],
            once_keys: .empty,
            enabled: true,
            min_level: LogLevels.trace,
            max_breadth: DEFAULT_MAX_BREADTH,
            max_depth: DEFAULT_MAX_DEPTH,
        };
    }

    pub fn nextSequence(*_): ![]u8 {
        if (root := _.sequence_root) {
            const cur = _.nested_sequence;
            _.nested_sequence += 1;
            return std.fmt.allocPrint(_.allocator, "{s}.{d}", .{ root, cur });
        }
        const cur = _.sequence;
        _.sequence += 1;
        return std.fmt.allocPrint(_.allocator, "{d}", .{cur});
    }

    pub fn hasOnceKey(key: []const u8): bool {
        for (k of _.once_keys.items) {
            if (std.mem.eql(u8, k, key)) return true;
        }
        return false;
    }

    pub fn recordOnceKey(*_, key: []const u8): !bool {
        if (_.hasOnceKey(key)) return false;
        if (_.once_keys.items.len >= MAX_ONCE_ENTRIES) {
            for (k of _.once_keys.items) {
                unsafe { _.allocator.free(k); }
            }
            _.once_keys.clearRetainingCapacity();
        }
        const dup = try unsafe { _.allocator.dupe(u8, key) };
        try _.once_keys.append(_.allocator, dup);
        return true;
    }

    pub fn clearOnceKeys(*_) {
        for (k of _.once_keys.items) {
            unsafe { _.allocator.free(k); }
        }
        _.once_keys.clearRetainingCapacity();
    }

    pub fn deinit(*_) {
        if (root := _.sequence_root) {
            unsafe { _.allocator.free(root); }
            _.sequence_root = null;
        }
        _.clearOnceKeys();
        _.once_keys.deinit(_.allocator);
    }
}
