// BucketBackend: arena-bucket backend with stable references and zero-alloc internStatic (crates.io/string-interner@0.20.0)
const std = @import("std");
import {
    InternerError,
    expectValidSymbol,
    SymbolEntry,
} from "./symbol";

/// Reference to an interned string stored in a stable bucket or static memory.
pub struct InternedStr {
    pub slice: []const u8,

    pub static fn new(val: []const u8): InternedStr {
        return InternedStr { slice: val };
    }

    pub fn asStr(): []const u8 {
        return _.slice;
    }

    pub fn eql(other: InternedStr): bool {
        return std.mem.eql(u8, _.slice, other.slice);
    }
}

/// Fixed-capacity string buffer that never reallocates in place,
/// guaranteeing stable slice pointers for all pushed strings.
pub struct FixedString {
    buf: []u8,
    used: usize,

    pub static fn init(): FixedString {
        return FixedString {
            buf: &.{},
            used: 0,
        };
    }

    /// Allocate a fixed-capacity buffer of `cap` bytes.
    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize) -> InternerError!FixedString {
        if (cap == 0) return FixedString.init();
        const mem = unsafe { alloc.alloc(u8, cap) } catch return InternerError.OutOfMemory;
        return FixedString {
            buf: mem,
            used: 0,
        };
    }

    /// Release the underlying fixed buffer if non-empty.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.buf.len > 0) {
            unsafe { alloc.free(_.buf); }
            _.buf = &.{};
            _.used = 0;
        }
    }

    /// Hand over ownership of the backing allocation and reset to empty.
    pub fn finish(*_): []u8 {
        const out = _.buf;
        _.buf = &.{};
        _.used = 0;
        return out;
    }

    pub fn capacity(): usize {
        return _.buf.len;
    }

    pub fn len(): usize {
        return _.used;
    }

    /// Append `str_val` if capacity permits, returning a stable `InternedStr` slice.
    pub fn pushStr(*_, str_val: []const u8): InternedStr? {
        if (_.buf.len < _.used + str_val.len) {
            return null;
        }
        const start = _.used;
        const end = start + str_val.len;
        if (str_val.len > 0) {
            @memcpy(_.buf[start..end], str_val);
        }
        _.used = end;
        return InternedStr.new(_.buf[start..end]);
    }
}

/// Compute the next power of two >= `n` (clamped on overflow).
fn nextPowerOfTwo(n: usize): usize {
    if (n <= 1) return 1;
    let p: usize = 1;
    while (p < n) {
        const ov = @shlWithOverflow(p, 1);
        if (ov[1] != 0) return n;
        p = ov[0];
    }
    return p;
}

/// An interner backend inspired by matklad's bucket interner.
///
/// Allocates exponentially growing fixed buckets (`FixedString`) so previously
/// interned string slices remain address-stable for the lifetime of the backend,
/// and supports zero-allocation `internStatic` for `'static` slices.
pub fn BucketBackend(comptime S: type): type {
    return struct {
        const Self = @This();
        pub const Symbol = S;
        pub const Entry = SymbolEntry(S);

        spans: std.ArrayList(InternedStr),
        head: FixedString,
        full: std.ArrayList([]u8),

        /// Iterator yielding `(symbol, string)` pairs in insertion order.
        pub const Iter = struct {
            backend: Self,
            index: usize,

            pub fn next(*_): Entry? {
                if (_.index >= _.backend.spans.items.len) return null;
                const id = _.index;
                _.index += 1;
                const sym = S.tryFromUsize(id) ?? return null;
                return Entry {
                    symbol: sym,
                    str: _.backend.spans.items[id].asStr(),
                };
            }

            pub fn remaining(): usize {
                return _.backend.spans.items.len - _.index;
            }
        };

        /// Create a new empty `BucketBackend`.
        pub static fn init(): Self {
            return Self {
                spans: std.ArrayList(InternedStr).empty,
                head: FixedString.init(),
                full: std.ArrayList([]u8).empty,
            };
        }

        /// Create a new `BucketBackend` preallocated for `cap` strings.
        pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize) -> InternerError!Self {
            let spans = std.ArrayList(InternedStr).initCapacity(alloc, cap) catch return InternerError.OutOfMemory;
            errdefer spans.deinit(alloc);
            let head = try FixedString.withCapacity(alloc, cap);
            return Self {
                spans: spans,
                head: head,
                full: std.ArrayList([]u8).empty,
            };
        }

        /// Release all buckets and span metadata.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.spans.deinit(alloc);
            _.head.deinit(alloc);
            for (i of 0.._.full.items.len) {
                if (_.full.items[i].len > 0) {
                    unsafe { alloc.free(_.full.items[i]); }
                }
            }
            _.full.deinit(alloc);
        }

        /// Deep-clone this backend by compacting all interned strings into a single head bucket.
        pub fn clone(alloc: std.mem.Allocator) -> InternerError!Self {
            let total_bytes: usize = 0;
            for (i of 0.._.spans.items.len) {
                total_bytes += _.spans.items[i].asStr().len;
            }
            let new_head = try FixedString.withCapacity(alloc, total_bytes);
            errdefer new_head.deinit(alloc);
            let new_spans = std.ArrayList(InternedStr).initCapacity(alloc, _.spans.items.len) catch return InternerError.OutOfMemory;
            errdefer new_spans.deinit(alloc);
            for (i of 0.._.spans.items.len) {
                const s = _.spans.items[i].asStr();
                const interned = new_head.pushStr(s) ?? return InternerError.OutOfMemory;
                new_spans.append(alloc, interned) catch return InternerError.OutOfMemory;
            }
            return Self {
                spans: new_spans,
                head: new_head,
                full: std.ArrayList([]u8).empty,
            };
        }

        pub fn len(): usize {
            return _.spans.items.len;
        }

        pub fn isEmpty(): bool {
            return _.spans.items.len == 0;
        }

        fn allocInBucket(*_, alloc: std.mem.Allocator, str_val: []const u8) -> InternerError!InternedStr {
            const cap = _.head.capacity();
            if (cap < _.head.len() + str_val.len) {
                const base = if (cap > str_val.len) cap else str_val.len;
                const new_cap = nextPowerOfTwo(base + 1);
                let new_head = try FixedString.withCapacity(alloc, new_cap);
                const old_buf = _.head.finish();
                if (old_buf.len > 0) {
                    _.full.append(alloc, old_buf) catch {
                        unsafe { alloc.free(old_buf); }
                        new_head.deinit(alloc);
                        return InternerError.OutOfMemory;
                    };
                }
                _.head = new_head;
            }
            return _.head.pushStr(str_val) ?? return InternerError.OutOfMemory;
        }

        fn pushSpan(*_, alloc: std.mem.Allocator, interned: InternedStr) -> InternerError!S {
            const sym = try expectValidSymbol(S, _.spans.items.len);
            _.spans.append(alloc, interned) catch return InternerError.OutOfMemory;
            return sym;
        }

        /// Intern `str_val` into a stable bucket and return its symbol.
        pub fn intern(*_, alloc: std.mem.Allocator, str_val: []const u8) -> InternerError!S {
            const interned = try _.allocInBucket(alloc, str_val);
            return _.pushSpan(alloc, interned);
        }

        /// Intern a static string slice without copying it into a bucket.
        pub fn internStatic(*_, alloc: std.mem.Allocator, str_val: []const u8) -> InternerError!S {
            return _.pushSpan(alloc, InternedStr.new(str_val));
        }

        /// Shrink metadata vectors (intentionally leaves `head` untouched to keep refs valid).
        pub fn shrinkToFit(*_, alloc: std.mem.Allocator) {
            _.spans.shrinkAndFree(alloc, _.spans.items.len);
            _.full.shrinkAndFree(alloc, _.full.items.len);
        }

        /// Resolve `symbol` to its stable string slice, or `null` if out of bounds.
        pub fn resolve(symbol: S): ([]const u8)? {
            const idx = symbol.toUsize();
            if (idx >= _.spans.items.len) return null;
            return _.spans.items[idx].asStr();
        }

        /// Unchecked resolution; caller guarantees `symbol` came from this backend.
        pub fn resolveUnchecked(symbol: S): []const u8 {
            return _.spans.items[symbol.toUsize()].asStr();
        }

        /// Create an iterator over all `(symbol, string)` entries.
        pub fn iter(): Iter {
            return Iter {
                backend: _,
                index: 0,
            };
        }

        /// Compare two `BucketBackend` instances for sequence equality.
        pub fn eql(other: *const Self): bool {
            if (_.spans.items.len != other.spans.items.len) return false;
            for (i of 0.._.spans.items.len) {
                if (!_.spans.items[i].eql(other.spans.items[i])) return false;
            }
            return true;
        }
    };
}
