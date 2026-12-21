// Source: crates.io/no-std-compat@0.4.1 (https://gitlab.com/jD91mZM2/no-std-compat, MIT) | Upstream LOC: 293 -> CP LOC: 262 (89.4%)
// no_std compatibility layer re-exporting core/alloc primitives, collections, string/vec helpers, and prelude.

const std = @import("std");

pub const FEATURE_ALLOC: bool = true;
pub const FEATURE_STD: bool = false;
pub const FEATURE_COMPAT_HASH: bool = true;
pub const FEATURE_COMPAT_SYNC: bool = true;
pub const FEATURE_COMPAT_MACROS: bool = true;

pub const mem = std.mem;
pub const math = std.math;
pub const ascii = std.ascii;
pub const unicode = std.unicode;
pub const fmt = std.fmt;
pub const sort = std.sort;
pub const hash = std.hash;
pub const atomic = std.atomic;
pub const heap = std.heap;
pub const debug = std.debug;

/// Dynamic growable vector (`alloc::vec::Vec<T>` equivalent).
pub fn Vec(comptime T: type): type {
    return struct {
        const Self = @This();
        pub allocator: std.mem.Allocator,
        pub inner: std.ArrayListUnmanaged(T),

        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self{
                .allocator = allocator,
                .inner = std.ArrayListUnmanaged(T).empty,
            };
        }

        pub fn deinit(*_) {
            _.inner.deinit(_.allocator);
        }

        pub fn push(*_, value: T): !void {
            try _.inner.append(_.allocator, value);
        }

        pub fn pop(*_): T? {
            return _.inner.pop();
        }

        pub fn len(): usize {
            return _.inner.items.len;
        }

        pub fn isEmpty(): bool {
            return _.inner.items.len == 0;
        }

        pub fn asSlice(): []const T {
            return _.inner.items;
        }

        pub fn asMutSlice(*_): []T {
            return _.inner.items;
        }

        pub fn clear(*_) {
            _.inner.clearRetainingCapacity();
        }

        pub fn extendFromSlice(*_, items: []const T): !void {
            try _.inner.appendSlice(_.allocator, items);
        }
    };
}

/// Owned UTF-8 string (`alloc::string::String` equivalent).
pub struct String {
    pub allocator: std.mem.Allocator,
    pub bytes: std.ArrayListUnmanaged(u8),

    pub static fn init(allocator: std.mem.Allocator): String {
        return String{
            .allocator = allocator,
            .bytes = std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub static fn from(allocator: std.mem.Allocator, s: []const u8): !String {
        let out = String.init(allocator);
        errdefer out.deinit();
        try out.pushStr(s);
        return out;
    }

    pub fn deinit(*_) {
        _.bytes.deinit(_.allocator);
    }

    pub fn push(*_, ch: u8): !void {
        try _.bytes.append(_.allocator, ch);
    }

    pub fn pushStr(*_, s: []const u8): !void {
        try _.bytes.appendSlice(_.allocator, s);
    }

    pub fn asStr(): []const u8 {
        return _.bytes.items;
    }

    pub fn len(): usize {
        return _.bytes.items.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.items.len == 0;
    }

    pub fn clear(*_) {
        _.bytes.clearRetainingCapacity();
    }

    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.bytes.items.len) {
            _.bytes.items.len = new_len;
        }
    }
}

/// Heap-allocated single value (`alloc::boxed::Box<T>` equivalent).
pub fn Box(comptime T: type): type {
    return struct {
        const Self = @This();
        pub allocator: std.mem.Allocator,
        pub ptr: *T,

        pub static fn init(allocator: std.mem.Allocator, value: T): !Self {
            let p = try unsafe { allocator.create(T) };
            p.* = value;
            return Self{ .allocator = allocator, .ptr = p };
        }

        pub fn deinit(*_) {
            unsafe { _.allocator.destroy(_.ptr); }
        }

        pub fn get(): T {
            return _.ptr.*;
        }

        pub fn set(*_, value: T) {
            _.ptr.* = value;
        }
    };
}

/// Copy-on-write byte string (`alloc::borrow::Cow<'a, str>` equivalent).
pub const CowStr = struct {
    pub data: []const u8,
    pub owned: bool,
    pub allocator: std.mem.Allocator?,

    pub static fn borrowed(s: []const u8): CowStr {
        return CowStr{ .data = s, .owned = false, .allocator = null };
    }

    pub static fn fromOwned(allocator: std.mem.Allocator, s: []const u8): !CowStr {
        const copy = try unsafe { allocator.dupe(u8, s) };
        return CowStr{ .data = copy, .owned = true, .allocator = allocator };
    }

    pub fn deinit(*_) {
        if (_.owned) {
            if (alloc := _.allocator) {
                unsafe { alloc.free(_.data); }
            }
            _.owned = false;
        }
    }

    pub fn asStr(): []const u8 {
        return _.data;
    }

    pub fn isBorrowed(): bool {
        return !_.owned;
    }

    pub fn isOwned(): bool {
        return _.owned;
    }
};

/// `collections` compatibility namespace.
pub const collections = struct {
    pub const StringHashMap = std.StringHashMap;
    pub const AutoHashMap = std.AutoHashMap;
    pub const StringHashMapUnmanaged = std.StringHashMapUnmanaged;
    pub const AutoHashMapUnmanaged = std.AutoHashMapUnmanaged;
};

/// `sync` compatibility namespace (`Arc<T>` atomic ref-counted pointer).
pub fn Arc(comptime T: type): type {
    return struct {
        const Self = @This();
        const Inner = struct {
            pub value: T,
            pub refs: std.atomic.Value(usize),
            pub allocator: std.mem.Allocator,
        };

        pub inner: *Inner,

        pub static fn init(allocator: std.mem.Allocator, value: T): !Self {
            let box = try unsafe { allocator.create(Inner) };
            box.value = value;
            box.refs = std.atomic.Value(usize).init(1);
            box.allocator = allocator;
            return Self{ .inner = box };
        }

        pub fn clone(): Self {
            * = _.inner.refs.fetchAdd(1, .acq_rel);
            return Self{ .inner = _.inner };
        }

        pub fn release(*_) {
            const prev = _.inner.refs.fetchSub(1, .acq_rel);
            if (prev == 1) {
                const alloc = _.inner.allocator;
                unsafe { alloc.destroy(_.inner); }
            }
        }

        pub fn strongCount(): usize {
            return _.inner.refs.load(.acquire);
        }

        pub fn get(): T {
            return _.inner.value;
        }
    };
}

/// `prelude.v1` compatibility re-exports.
pub const prelude = struct {
    pub const v1 = struct {
        pub const VecType = Vec;
        pub const StringType = String;
        pub const BoxType = Box;
        pub const CowStrType = CowStr;
        pub const ArcType = Arc;
    };
};

/// No-op compatibility formatting/debug helpers (mirrors `compat_macros` feature).
pub fn noopPrint(msg: []const u8) {
    * = msg;
}

pub fn dbgValue(comptime T: type, val: T): T {
    return val;
}
