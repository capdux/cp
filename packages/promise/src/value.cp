const std = @import("std");

pub error PromiseError {
    SelfResolution,
    NotFulfilled,
    NotRejected,
    AggregateRejected,
    InvalidHandle,
    OutOfMemory,
}

pub enum PromiseState: u8 {
    pending = 0,
    fulfilled = 1,
    rejected = 2,
    adopted = 3,
}

pub union(enum) PromiseValue {
    none: void,
    boolean: bool,
    int_val: i64,
    float_val: f64,
    str: []const u8,
    err_msg: []const u8,
    list: []const PromiseValue,
    promise_id: usize,

    pub static fn okInt(v: i64): PromiseValue { return PromiseValue{ .int_val = v }; }
    pub static fn okStr(s: []const u8): PromiseValue { return PromiseValue{ .str = s }; }
    pub static fn okBool(b: bool): PromiseValue { return PromiseValue{ .boolean = b }; }
    pub static fn errStr(msg: []const u8): PromiseValue { return PromiseValue{ .err_msg = msg }; }

    pub fn asInt(): i64? {
        return switch (_) {
            .int_val => |v| v,
            else => null,
        };
    }

    pub fn asStr(): string? {
        return switch (_) {
            .str => |s| s,
            .err_msg => |s| s,
            else => null,
        };
    }

    pub fn asBool(): bool? {
        return switch (_) {
            .boolean => |b| b,
            else => null,
        };
    }

    pub fn asList(): ([]const PromiseValue)? {
        return switch (_) {
            .list => |items| items,
            else => null,
        };
    }
}

pub enum SettledStatus: u8 {
    fulfilled = 1,
    rejected = 2,
}

pub struct SettledResult {
    pub status: SettledStatus,
    pub value: PromiseValue,
}

pub struct HandlerOutcome {
    pub is_error: bool = false,
    pub value: PromiseValue = PromiseValue{ .none = {} },

    pub static fn ok(v: PromiseValue): HandlerOutcome {
        return HandlerOutcome{ .is_error = false, .value = v };
    }

    pub static fn fail(msg: []const u8): HandlerOutcome {
        return HandlerOutcome{ .is_error = true, .value = PromiseValue.errStr(msg) };
    }
}

pub const TransformFn = *const fn (ctx: ?*anyopaque, val: PromiseValue) HandlerOutcome;
pub const FinallyFn = *const fn (ctx: ?*anyopaque) void;
pub const NodeCallbackFn = *const fn (ctx: ?*anyopaque, err: ?[]const u8, val: PromiseValue) void;
