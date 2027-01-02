// packages/epaint/src/util.cp — Fast hashing helpers & RAII list wrapper (epaint::util)
const std = @import("std");
import { ManagedVec } from "cap:col";

/// Allocator-deferred RAII growable list backed by `cap:col.ManagedVec<T>`.
/// Supports zero-argument default initialization (`OwnedList<T>{}`),
/// `std.ArrayListUnmanaged`-compatible method signatures (`append(alloc, x)`, `deinit(alloc)`),
/// and deterministic `~init()` RAII cleanup.
pub struct OwnedList<T> {
    inner: ManagedVec<T>? = null,
    pub items: []T = &.{},

    pub static fn init(): OwnedList<T> {
        return OwnedList<T>{ inner: null, items: &.{} };
    }

    pub static fn initCapacity(alloc: std.mem.Allocator, cap: usize): OwnedList<T>! {
        let out = OwnedList<T>{ inner: ManagedVec<T>.init(alloc), items: &.{} };
        if (cap > 0) {
            const v = &out.inner.?;
            v.reserve(cap)?;
            out.items = v.items;
        }
        return out;
    }

    pub fn ensureTotalCapacity(*_, alloc: std.mem.Allocator, new_cap: usize): !void {
        if (_.inner == null) {
            _.inner = ManagedVec<T>.init(alloc);
        }
        const v = &_.inner.?;
        if (new_cap > v.len) {
            v.reserve(new_cap - v.len)?;
        }
        _.items = v.items;
    }

    pub fn ensureUnusedCapacity(*_, alloc: std.mem.Allocator, additional: usize): !void {
        if (_.inner == null) {
            _.inner = ManagedVec<T>.init(alloc);
        }
        const v = &_.inner.?;
        v.reserve(additional)?;
        _.items = v.items;
    }

    pub fn append(*_, alloc: std.mem.Allocator, item: T): !void {
        if (_.inner == null) {
            _.inner = ManagedVec<T>.init(alloc);
        }
        const v = &_.inner.?;
        v.push(item)?;
        _.items = v.items;
    }

    pub fn appendAssumeCapacity(*_, item: T) {
        if (_.inner != null) {
            const v = &_.inner.?;
            v.appendAssumeCapacity(item);
            _.items = v.items;
        }
    }

    pub fn appendSlice(*_, alloc: std.mem.Allocator, data: []const T): !void {
        if (data.len == 0) return;
        if (_.inner == null) {
            _.inner = ManagedVec<T>.init(alloc);
        }
        const v = &_.inner.?;
        v.appendSlice(data)?;
        _.items = v.items;
    }

    pub fn appendSliceAssumeCapacity(*_, data: []const T) {
        if (data.len == 0) return;
        if (_.inner != null) {
            let v = &_.inner.?;
            @memcpy(v.buf[v.len .. v.len + data.len], data);
            v.len += data.len;
            v.items = v.buf[0..v.len];
            _.items = v.items;
        }
    }

    pub fn resize(*_, alloc: std.mem.Allocator, new_len: usize): !void {
        if (_.inner == null) {
            _.inner = ManagedVec<T>.init(alloc);
        }
        let v = &_.inner.?;
        if (new_len > v.len) {
            v.reserve(new_len - v.len)?;
            v.len = new_len;
            v.items = v.buf[0..new_len];
        } else {
            v.truncate(new_len);
        }
        _.items = v.items;
    }

    pub fn pop(*_): T? {
        if (_.inner != null) {
            const v = &_.inner.?;
            const res = v.pop();
            _.items = v.items;
            return res;
        }
        return null;
    }

    pub fn swapRemove(*_, idx: usize): T {
        const v = &_.inner.?;
        const removed = v.swapRemove(idx).?;
        _.items = v.items;
        return removed;
    }

    pub fn orderedRemove(*_, idx: usize): T {
        const v = &_.inner.?;
        const removed = v.orderedRemove(idx).?;
        _.items = v.items;
        return removed;
    }

    pub fn insert(*_, alloc: std.mem.Allocator, idx: usize, item: T): !void {
        if (_.inner == null) {
            _.inner = ManagedVec<T>.init(alloc);
        }
        const v = &_.inner.?;
        v.insert(idx, item)?;
        _.items = v.items;
    }

    pub fn clearRetainingCapacity(*_) {
        if (_.inner != null) {
            const v = &_.inner.?;
            v.clearRetainingCapacity();
            _.items = v.items;
        } else {
            _.items = &.{};
        }
    }

    pub fn clearAndFree(*_, alloc: std.mem.Allocator) {
        _.deinit(alloc);
    }

    pub fn shrinkRetainingCapacity(*_, new_len: usize) {
        if (_.inner != null) {
            const v = &_.inner.?;
            v.truncate(new_len);
            _.items = v.items;
        }
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ![]T {
        if (_.inner == null) {
            _.inner = ManagedVec<T>.init(alloc);
        }
        const v = &_.inner.?;
        const out = v.toOwnedSlice()?;
        _.items = &.{};
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.inner != null) {
            const v = &_.inner.?;
            v.deinit();
            _.inner = null;
        }
        _.items = &.{};
    }

    ~init() {
        if (_.inner != null) {
            const v = &_.inner.?;
            v.deinit();
            _.inner = null;
        }
        _.items = &.{};
    }
}

/// Fast FNV-1a 64-bit hash over a byte slice (mirrors epaint::util::hash).
pub fn hashBytes(bytes: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    for (b of bytes) {
        h ^= u64(b);
        h *%= 1099511628211;
    }
    return h;
}

/// Mix a 64-bit integer using SplitMix64 finalizer for high avalanche quality.
pub fn hashU64(x_in: u64): u64 {
    let x = x_in;
    x = (x ^ (x >> 30)) *% 0xbf58476d1ce4e5b9;
    x = (x ^ (x >> 27)) *% 0x94d049bb133111eb;
    x = x ^ (x >> 31);
    return x;
}

/// Combine two 64-bit hashes.
pub fn hashCombine(a: u64, b: u64): u64 {
    return hashU64(a ^ (b +% 0x9e3779b97f4a7c15 +% (a << 6) +% (a >> 2)));
}

/// Canonical 64-bit hash of an `f32` (normalizes `-0.0` to `+0.0` and all NaNs to a single bit pattern).
pub fn hashF32(v: f32): u64 {
    if (std.math.isNan(v)) return hashU64(0x7FC00000);
    if (v == 0.0) return hashU64(0);
    return hashU64(u64(@as(u32, @bitCast(v))));
}
