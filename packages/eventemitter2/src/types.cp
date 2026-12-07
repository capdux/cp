const std = @import("std");
import { strEq } from "cap:ascii";

pub const DEFAULT_MAX_LISTENERS: usize = 10;
pub const DEFAULT_DELIMITER: []const u8 = ".";
pub const EVENT_NEW_LISTENER: []const u8 = "newListener";
pub const EVENT_REMOVE_LISTENER: []const u8 = "removeListener";
pub const EVENT_ERROR: []const u8 = "error";

pub const EmitterError = error{
    InvalidMaxListeners,
    InvalidTtl,
    UnhandledError,
    Timeout,
    Canceled,
    InvalidEvent,
    DuplicateObserver,
    NotListening,
};

pub struct PayloadPair {
    key: []const u8,
    val: []const u8,
}

/// Typed event argument payload passed to listeners.
pub const EventPayload = union(enum) {
    none,
    int_val: i64,
    uint_val: u64,
    float_val: f64,
    bool_val: bool,
    str_val: []const u8,
    bytes_val: []const u8,
    pair: PayloadPair,
    list: []const []const u8,
    ptr: (*anyopaque)?,

    pub static fn empty(): EventPayload {
        return .none;
    }

    pub static fn fromInt(v: i64): EventPayload {
        return EventPayload { .int_val = v };
    }

    pub static fn fromUint(v: u64): EventPayload {
        return EventPayload { .uint_val = v };
    }

    pub static fn fromFloat(v: f64): EventPayload {
        return EventPayload { .float_val = v };
    }

    pub static fn fromBool(v: bool): EventPayload {
        return EventPayload { .bool_val = v };
    }

    pub static fn fromStr(s: []const u8): EventPayload {
        return EventPayload { .str_val = s };
    }

    pub static fn fromBytes(b: []const u8): EventPayload {
        return EventPayload { .bytes_val = b };
    }

    pub static fn fromPair(k: []const u8, v: []const u8): EventPayload {
        return EventPayload { .pair = PayloadPair { key: k, val: v } };
    }

    pub static fn fromList(items: []const []const u8): EventPayload {
        return EventPayload { .list = items };
    }

    pub static fn fromPtr(p: (*anyopaque)?): EventPayload {
        return EventPayload { .ptr = p };
    }

    pub fn isNone(): bool {
        return switch (_.*) {
            .none => true,
            else => false,
        };
    }

    pub fn asInt(): i64? {
        return switch (_.*) {
            .int_val => |v| v,
            else => null,
        };
    }

    pub fn asStr(): ([]const u8)? {
        return switch (_.*) {
            .str_val => |s| s,
            else => null,
        };
    }

    pub fn asBool(): bool? {
        return switch (_.*) {
            .bool_val => |b| b,
            else => null,
        };
    }

    pub fn eql(other: EventPayload): bool {
        return switch (_.*) {
            .none => switch (other) { .none => true, else => false },
            .int_val => |a| switch (other) { .int_val => |b| a == b, else => false },
            .uint_val => |a| switch (other) { .uint_val => |b| a == b, else => false },
            .float_val => |a| switch (other) { .float_val => |b| a == b, else => false },
            .bool_val => |a| switch (other) { .bool_val => |b| a == b, else => false },
            .str_val => |a| switch (other) { .str_val => |b| strEq(a, b), else => false },
            .bytes_val => |a| switch (other) { .bytes_val => |b| std.mem.eql(u8, a, b), else => false },
            .pair => |a| switch (other) { .pair => |b| strEq(a.key, b.key) && strEq(a.val, b.val), else => false },
            .list => |a| switch (other) {
                .list => |b| blk: {
                    if (a.len != b.len) break :blk false;
                    for (i of 0..a.len) {
                        if (!strEq(a[i], b[i])) break :blk false;
                    }
                    break :blk true;
                },
                else => false,
            },
            .ptr => |a| switch (other) { .ptr => |b| a == b, else => false },
        };
    }
};

pub const AsyncOutcome = union(enum) {
    ok: EventPayload,
    err: []const u8,
};

pub type ListenerFn = *const fn ((*anyopaque)?, []const u8, EventPayload) void;
pub type AsyncListenerFn = *const fn ((*anyopaque)?, []const u8, EventPayload) AsyncOutcome;
pub type FilterFn = *const fn ((*anyopaque)?, []const u8, EventPayload) bool;

pub struct EmitterOptions {
    wildcard: bool = false,
    delimiter: []const u8 = DEFAULT_DELIMITER,
    new_listener: bool = false,
    remove_listener: bool = false,
    max_listeners: usize = DEFAULT_MAX_LISTENERS,
    verbose_memory_leak: bool = false,
    ignore_errors: bool = false,
}

pub struct ListenerOptions {
    objectify: bool = false,
    async_flag: bool = false,
    promisify: bool = false,
    next_tick: bool = false,
}

pub struct ListenerEntry {
    id: u64,
    event_pattern: []u8,
    callback: ListenerFn?,
    async_callback: AsyncListenerFn?,
    ctx: (*anyopaque)? = null,
    ttl: usize? = null,
    options: ListenerOptions = ListenerOptions {},
    active: bool = true,
}

pub struct AnyListenerEntry {
    id: u64,
    callback: ListenerFn,
    ctx: (*anyopaque)? = null,
    active: bool = true,
}

pub struct ListenerHandle {
    id: u64,
    event_pattern: []const u8,
    is_any: bool = false,
}

pub struct MemoryLeakWarning {
    event_name: []u8,
    count: usize,
    max_listeners: usize,
    verbose: bool,
}

pub struct WaitForOptions {
    timeout_ms: u64 = 0,
    filter: FilterFn? = null,
    filter_ctx: (*anyopaque)? = null,
    handle_error: bool = false,
    overload: bool = false,
}

pub const WaitForState = enum {
    pending,
    resolved,
    rejected,
    timed_out,
    canceled,
};

pub struct WaitForEntry {
    id: u64,
    event_pattern: []u8,
    filter: FilterFn? = null,
    filter_ctx: (*anyopaque)? = null,
    handle_error: bool = false,
    deadline_ms: u64 = 0,
    has_timeout: bool = false,
    state: WaitForState = .pending,
    matched_event: ([]u8)? = null,
    result_payload: EventPayload = .none,
    err_msg: ([]const u8)? = null,
}

pub struct EventMapping {
    source_event: []const u8,
    target_event: []const u8,
}

pub struct EmitAsyncResult {
    alloc: std.mem.Allocator,
    outcomes: std.ArrayListUnmanaged(AsyncOutcome) = .{},

    pub static fn init(alloc: std.mem.Allocator): EmitAsyncResult {
        return EmitAsyncResult { alloc: alloc };
    }

    pub fn deinit(*_) {
        _.outcomes.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.outcomes.items.len;
    }

    pub fn hasErrors(): bool {
        for (o of _.outcomes.items) {
            switch (o) {
                .err => return true,
                .ok => {},
            }
        }
        return false;
    }

    pub fn okCount(): usize {
        let count: usize = 0;
        for (o of _.outcomes.items) {
            switch (o) {
                .ok => count += 1,
                .err => {},
            }
        }
        return count;
    }
}
