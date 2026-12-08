// Key-Value primitives: SingleKV, BorrowedKV, OwnedKV, OwnedKVList, FnValue, ErrorValue.
const std = @import("std");
import { Key, LogValue, BytesKind } from "./key.cp";

/// A single key-value pair (mirrors `slog::SingleKV`).
pub struct SingleKV {
    key: Key,
    value: LogValue,

    pub static fn init(k: Key, v: LogValue): SingleKV {
        return SingleKV { key: k, value: v };
    }

    pub static fn str(k: []const u8, v: []const u8): SingleKV {
        return SingleKV { key: Key.fromStatic(k), value: LogValue.fromStr(v) };
    }

    pub static fn int(k: []const u8, v: i64): SingleKV {
        return SingleKV { key: Key.fromStatic(k), value: LogValue.fromI64(v) };
    }

    pub static fn uint(k: []const u8, v: u64): SingleKV {
        return SingleKV { key: Key.fromStatic(k), value: LogValue.fromU64(v) };
    }

    pub static fn float(k: []const u8, v: f64): SingleKV {
        return SingleKV { key: Key.fromStatic(k), value: LogValue.fromF64(v) };
    }

    pub static fn flag(k: []const u8, v: bool): SingleKV {
        return SingleKV { key: Key.fromStatic(k), value: LogValue.fromBool(v) };
    }

    pub static fn err(k: []const u8, msg: []const u8): SingleKV {
        return SingleKV { key: Key.fromStatic(k), value: LogValue.fromError(msg) };
    }

    pub static fn bytes(k: []const u8, data: []const u8, kind: BytesKind): SingleKV {
        return SingleKV { key: Key.fromStatic(k), value: LogValue.fromBytes(data, kind) };
    }

    pub static fn none(k: []const u8): SingleKV {
        return SingleKV { key: Key.fromStatic(k), value: LogValue.none() };
    }

    pub fn keyStr(): []const u8 {
        return _.key.asStr();
    }

    pub fn eql(other: SingleKV): bool {
        return _.key.eql(other.key) && _.value.eql(other.value);
    }

    pub fn clone(alloc: std.mem.Allocator): !SingleKV {
        return SingleKV {
            key: try _.key.clone(alloc),
            value: _.value,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.key.deinit(alloc);
    }
}

/// Zero-copy borrowed slice of key-value pairs passed to a single log statement
/// (mirrors `slog::BorrowedKV`).
pub struct BorrowedKV {
    items: []const SingleKV,

    pub static fn empty(): BorrowedKV {
        return BorrowedKV { items: &.{} };
    }

    pub static fn fromSlice(slice: []const SingleKV): BorrowedKV {
        return BorrowedKV { items: slice };
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.len == 0;
    }

    pub fn at(index: usize): SingleKV? {
        if (index >= _.items.len) {
            return null;
        }
        return _.items[index];
    }

    /// Find the last value associated with `key_name` (inner-most scope wins).
    pub fn find(key_name: []const u8): LogValue? {
        let i: usize = _.items.len;
        while (i > 0) {
            i -= 1;
            if (_.items[i].key.eqlStr(key_name)) {
                return _.items[i].value;
            }
        }
        return null;
    }
}

/// Owned key-value container (mirrors `slog::OwnedKV`).
pub struct OwnedKV {
    items: std.ArrayListUnmanaged(SingleKV),

    pub static fn init(): OwnedKV {
        return OwnedKV { items: std.ArrayListUnmanaged(SingleKV).empty };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const SingleKV): !OwnedKV {
        let list = std.ArrayListUnmanaged(SingleKV).empty;
        errdefer list.deinit(alloc);
        for (kv of slice) {
            try list.append(alloc, try kv.clone(alloc));
        }
        return OwnedKV { items: list };
    }

    pub fn push(*_, alloc: std.mem.Allocator, kv: SingleKV): !void {
        try _.items.append(alloc, kv);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn asSlice(): []const SingleKV {
        return _.items.items;
    }

    pub fn asBorrowed(): BorrowedKV {
        return BorrowedKV.fromSlice(_.items.items);
    }

    pub fn clone(alloc: std.mem.Allocator): !OwnedKV {
        return try OwnedKV.fromSlice(alloc, _.items.items);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit(alloc);
    }
}

/// Hierarchical chain of logger context key-value pairs (mirrors `slog::OwnedKVList`).
/// Child loggers extend parent lists so contextual fields are automatically attached
/// to every log record emitted by the logger and its descendants.
pub struct OwnedKVList {
    items: std.ArrayListUnmanaged(SingleKV),
    depth_count: usize,

    pub static fn init(): OwnedKVList {
        return OwnedKVList {
            items: std.ArrayListUnmanaged(SingleKV).empty,
            depth_count: 0,
        };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, slice: []const SingleKV): !OwnedKVList {
        let list = std.ArrayListUnmanaged(SingleKV).empty;
        errdefer list.deinit(alloc);
        for (kv of slice) {
            try list.append(alloc, try kv.clone(alloc));
        }
        return OwnedKVList {
            items: list,
            depth_count: if (slice.len > 0) 1 else 0,
        };
    }

    /// Create a new child `OwnedKVList` containing all parent pairs followed by `extra`.
    pub fn extend(alloc: std.mem.Allocator, extra: []const SingleKV): !OwnedKVList {
        let list = std.ArrayListUnmanaged(SingleKV).empty;
        errdefer list.deinit(alloc);
        for (kv of _.items.items) {
            try list.append(alloc, try kv.clone(alloc));
        }
        for (kv of extra) {
            try list.append(alloc, try kv.clone(alloc));
        }
        return OwnedKVList {
            items: list,
            depth_count: _.depth_count + 1,
        };
    }

    /// Append a single key-value pair in place.
    pub fn append(*_, alloc: std.mem.Allocator, kv: SingleKV): !void {
        try _.items.append(alloc, kv);
    }

    /// Total number of key-value pairs in this list.
    pub fn len(): usize {
        return _.items.items.len;
    }

    /// Nesting depth of child logger scopes.
    pub fn depth(): usize {
        return _.depth_count;
    }

    /// Returns `true` if there are no contextual key-value pairs.
    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    /// Returns the flat slice of all contextual key-value pairs (root -> child order).
    pub fn asSlice(): []const SingleKV {
        return _.items.items;
    }

    /// Look up the most recent (innermost) value for `key_name`.
    pub fn findLast(key_name: []const u8): LogValue? {
        let i: usize = _.items.items.len;
        while (i > 0) {
            i -= 1;
            if (_.items.items[i].key.eqlStr(key_name)) {
                return _.items.items[i].value;
            }
        }
        return null;
    }

    pub fn clone(alloc: std.mem.Allocator): !OwnedKVList {
        let out = try OwnedKVList.fromSlice(alloc, _.items.items);
        out.depth_count = _.depth_count;
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit(alloc);
    }
}

/// Callback type for lazily computed values (mirrors `slog::FnValue`).
pub type LazyValueFn = *const fn(ctx: usize) LogValue;

/// Lazy value evaluated only when a log record is actually serialized (mirrors `slog::FnValue`).
pub struct FnValue {
    func: LazyValueFn,
    ctx: usize,

    pub static fn init(func: LazyValueFn, ctx: usize): FnValue {
        return FnValue { func: func, ctx: ctx };
    }

    pub fn evaluate(): LogValue {
        return _.func(_.ctx);
    }
}

/// Structured error wrapper with optional cause chain (mirrors `slog::ErrorValue` / `ErrorRef`).
pub struct ErrorValue {
    description: []const u8,
    cause: ([]const u8)?,

    pub static fn init(desc: []const u8): ErrorValue {
        return ErrorValue { description: desc, cause: null };
    }

    pub static fn withCause(desc: []const u8, cause_msg: []const u8): ErrorValue {
        return ErrorValue { description: desc, cause: cause_msg };
    }

    pub fn toLogValue(): LogValue {
        return LogValue.fromError(_.description);
    }

    /// Format full error chain (`"desc: cause"`) into newly allocated string.
    pub fn formatChain(alloc: std.mem.Allocator): ![]u8 {
        if (c := _.cause) {
            return try std.fmt.allocPrint(alloc, "{s}: {s}", .{ _.description, c });
        }
        return try alloc.dupe(u8, _.description);
    }
}
