// Ref-counted dynamic atom storage and AtomStore (mirroring hstr/src/dynamic.rs & global_store.rs).
const std = @import("std");
import {
    TaggedValue,
    MAX_INLINE_LEN,
    DYNAMIC_TAG,
    INLINE_TAG,
    TAG_MASK,
} from "./tagged_value.cp";
import { Wtf8 } from "./wtf8.cp";

/// Computes a fast 64-bit hash over `text` (used for bucket lookup and fast-path inequality).
pub fn calcHash(text: []const u8): u64 {
    return std.hash.Wyhash.hash(0x9e3779b97f4a7c15, text);
}

/// Heap-allocated, reference-counted interned string entry.
/// Aligned to >= 8 bytes so its pointer always has low 2 bits == DYNAMIC_TAG (0b00).
pub struct AtomEntry {
    pub ref_count: usize,
    pub hash: u64,
    pub data: []u8,
    pub alloc: std.mem.Allocator,

    pub static fn create(alloc: std.mem.Allocator, text: []const u8, hash_val: u64): !*AtomEntry {
        let entry = try unsafe { alloc.create(AtomEntry) };
        errdefer { unsafe { alloc.destroy(entry); } }
        const dup = try unsafe { alloc.dupe(u8, text) };
        entry.* = AtomEntry {
            ref_count: 1,
            hash: hash_val,
            data: dup,
            alloc: alloc,
        };
        return entry;
    }

    pub fn retain(*_) {
        _.ref_count += 1;
    }

    pub fn release(*_) {
        std.debug.assert(_.ref_count > 0);
        _.ref_count -= 1;
        if (_.ref_count == 0) {
            const a = _.alloc;
            const buf = _.data;
            a.free(buf);
            a.destroy(_);
        }
    }

    pub fn strongCount(): usize {
        return _.ref_count;
    }

    pub fn asBytes(): []const u8 {
        return _.data;
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn toTagged(*_): TaggedValue {
        const addr: usize = unsafe { @intFromPtr(_) };
        return TaggedValue.newPtr(addr);
    }

    pub static fn fromTagged(tv: TaggedValue): *AtomEntry {
        std.debug.assert(tv.isDynamic());
        return unsafe { @ptrFromInt(tv.getPtrAddr()) };
    }
}

/// Hash-table bucket slot for `AtomStore` (open addressing with linear probing).
struct StoreSlot {
    entry: (*AtomEntry)?,
    hash: u64,
}

/// An interning store for `Atom` and `Wtf8Atom` values.
///
/// Strings of length <= `MAX_INLINE_LEN` (7 bytes) are stored inline inside `TaggedValue`
/// with zero heap allocation. Longer strings are deduplicated in the store's hash table so
/// equal strings share a single `*AtomEntry` pointer, enabling O(1) equality checks.
pub struct AtomStore {
    pub alloc: std.mem.Allocator,
    slots: []StoreSlot,
    count: usize,

    pub static fn init(alloc: std.mem.Allocator): !AtomStore {
        return AtomStore.withCapacity(alloc, 64);
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, initial_cap: usize): !AtomStore {
        let cap: usize = 16;
        while (cap < initial_cap * 2) {
            cap *= 2;
        }
        let slots = try unsafe { alloc.alloc(StoreSlot, cap) };
        for (i of 0..cap) {
            slots[i] = StoreSlot { entry: null, hash: 0 };
        }
        return AtomStore {
            alloc: alloc,
            slots: slots,
            count: 0,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.slots.len) {
            if (e := _.slots[i].entry) {
                e.release();
                _.slots[i].entry = null;
            }
        }
        unsafe { _.alloc.free(_.slots); }
        _.slots = &.{};
        _.count = 0;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn capacity(): usize {
        return _.slots.len;
    }

    fn grow(*_): !void {
        const new_cap = if (_.slots.len == 0) 64 else _.slots.len * 2;
        let new_slots = try unsafe { _.alloc.alloc(StoreSlot, new_cap) };
        for (i of 0..new_cap) {
            new_slots[i] = StoreSlot { entry: null, hash: 0 };
        }
        const mask = new_cap - 1;
        for (i of 0.._.slots.len) {
            if (e := _.slots[i].entry) {
                const h = _.slots[i].hash;
                let idx: usize = @intCast(h & @as(u64, mask));
                while (new_slots[idx].entry != null) {
                    idx = (idx + 1) & mask;
                }
                new_slots[idx] = StoreSlot { entry: e, hash: h };
            }
        }
        if (_.slots.len > 0) {
            unsafe { _.alloc.free(_.slots); }
        }
        _.slots = new_slots;
    }

    /// Look up or insert `text` in the store, returning a retained `*AtomEntry` for the caller.
    pub fn insertEntry(*_, text: []const u8, hash_val: u64): !*AtomEntry {
        if (_.slots.len == 0 || (_.count + 1) * 4 >= _.slots.len * 3) {
            try _.grow();
        }
        const mask = _.slots.len - 1;
        let idx: usize = @intCast(hash_val & @as(u64, mask));
        while (true) {
            if (e := _.slots[idx].entry) {
                if (_.slots[idx].hash == hash_val && std.mem.eql(u8, e.data, text)) {
                    e.retain();
                    return e;
                }
                idx = (idx + 1) & mask;
            } else {
                const new_entry = try AtomEntry.create(_.alloc, text, hash_val);
                // Store holds 1 ref, caller gets 1 ref => ref_count == 2
                new_entry.retain();
                _.slots[idx] = StoreSlot { entry: new_entry, hash: hash_val };
                _.count += 1;
                return new_entry;
            }
        }
    }

    /// Interns `text` and returns a `TaggedValue` (inline if <= 7 bytes, dynamic pointer otherwise).
    pub fn internTagged(*_, text: []const u8): !TaggedValue {
        if (text.len <= MAX_INLINE_LEN) {
            return TaggedValue.newInline(text).?;
        }
        const h = calcHash(text);
        const entry = try _.insertEntry(text, h);
        return entry.toTagged();
    }

    /// Checks whether a dynamic string `text` is currently interned in this store.
    pub fn contains(text: []const u8): bool {
        if (text.len <= MAX_INLINE_LEN || _.slots.len == 0) return false;
        const h = calcHash(text);
        const mask = _.slots.len - 1;
        let idx: usize = @intCast(h & @as(u64, mask));
        while (true) {
            if (e := _.slots[idx].entry) {
                if (_.slots[idx].hash == h && std.mem.eql(u8, e.data, text)) {
                    return true;
                }
                idx = (idx + 1) & mask;
            } else {
                return false;
            }
        }
    }

    /// Garbage-collects entries that are only referenced by the store itself (`strongCount() <= 1`).
    /// Rebuilds the hash table to eliminate tombstones and preserve probe invariants.
    pub fn gc(*_): !usize {
        if (_.count == 0) return 0;
        const cap = _.slots.len;
        let new_slots = try unsafe { _.alloc.alloc(StoreSlot, cap) };
        for (i of 0..cap) {
            new_slots[i] = StoreSlot { entry: null, hash: 0 };
        }
        const mask = cap - 1;
        let kept: usize = 0;
        let freed: usize = 0;
        for (i of 0.._.slots.len) {
            if (e := _.slots[i].entry) {
                if (e.strongCount() > 1) {
                    const h = _.slots[i].hash;
                    let idx: usize = @intCast(h & @as(u64, mask));
                    while (new_slots[idx].entry != null) {
                        idx = (idx + 1) & mask;
                    }
                    new_slots[idx] = StoreSlot { entry: e, hash: h };
                    kept += 1;
                } else {
                    e.release();
                    freed += 1;
                }
            }
        }
        unsafe { _.alloc.free(_.slots); }
        _.slots = new_slots;
        _.count = kept;
        return freed;
    }

    /// Drops every entry from the store and resets to default capacity.
    /// Live atoms retain their own reference to their `AtomEntry` and remain valid.
    pub fn clear(*_): !void {
        for (i of 0.._.slots.len) {
            if (e := _.slots[i].entry) {
                e.release();
                _.slots[i].entry = null;
            }
        }
        if (_.slots.len > 0) {
            unsafe { _.alloc.free(_.slots); }
        }
        let fresh = try unsafe { _.alloc.alloc(StoreSlot, 64) };
        for (i of 0..64) {
            fresh[i] = StoreSlot { entry: null, hash: 0 };
        }
        _.slots = fresh;
        _.count = 0;
    }

    /// Merges all entries from `other` into this store (useful for multi-threaded worker merging).
    pub fn mergeFrom(*_, other: *const AtomStore): !usize {
        let merged: usize = 0;
        for (i of 0..other.slots.len) {
            if (e := other.slots[i].entry) {
                if (!_.contains(e.data)) {
                    const inserted = try _.insertEntry(e.data, e.hash);
                    // Drop the extra caller ref so only the store holds it.
                    inserted.release();
                    merged += 1;
                }
            }
        }
        return merged;
    }
}

/// Creates a standalone uninterned `TaggedValue` (inline if <= 7 bytes, heap `AtomEntry` otherwise).
pub fn uninternedTagged(alloc: std.mem.Allocator, text: []const u8): !TaggedValue {
    if (text.len <= MAX_INLINE_LEN) {
        return TaggedValue.newInline(text).?;
    }
    const h = calcHash(text);
    const entry = try AtomEntry.create(alloc, text, h);
    return entry.toTagged();
}

/// Retains a `TaggedValue` (increments ref count if dynamic, no-op if inline).
pub fn retainTagged(tv: TaggedValue): TaggedValue {
    if (tv.isDynamic()) {
        const e = AtomEntry.fromTagged(tv);
        e.retain();
    }
    return tv;
}

/// Releases a `TaggedValue` (decrements ref count and frees if 0; no-op if inline).
pub fn releaseTagged(tv: TaggedValue) {
    if (tv.isDynamic()) {
        const e = AtomEntry.fromTagged(tv);
        e.release();
    }
}

/// Returns the byte length of a `TaggedValue`.
pub fn taggedLen(tv: TaggedValue): usize {
    if (tv.isInline()) {
        return tv.inlineLen();
    }
    return AtomEntry.fromTagged(tv).len();
}

/// Returns the precomputed or inline hash of a `TaggedValue`.
pub fn taggedHash(tv: TaggedValue): u64 {
    if (tv.isInline()) {
        let buf: [7]u8 = undefined;
        const s = tv.copyInlineTo(&buf);
        return calcHash(s);
    }
    return AtomEntry.fromTagged(tv).hash;
}

/// O(1) fast-path equality for two `TaggedValue` instances (falls back to content compare across stores).
pub fn taggedEql(a: TaggedValue, b: TaggedValue): bool {
    if (a.raw == b.raw) return true;
    if (a.isInline() || b.isInline()) return false;
    const ea = AtomEntry.fromTagged(a);
    const eb = AtomEntry.fromTagged(b);
    if (ea.hash != eb.hash) return false;
    return std.mem.eql(u8, ea.data, eb.data);
}

/// Equality check against a raw byte slice.
pub fn taggedEqlBytes(tv: TaggedValue, bytes: []const u8): bool {
    if (tv.isInline()) {
        return tv.inlineEqlBytes(bytes);
    }
    return std.mem.eql(u8, AtomEntry.fromTagged(tv).data, bytes);
}

/// Lexicographical comparison between two `TaggedValue` instances.
pub fn taggedCmp(a: TaggedValue, b: TaggedValue): std.math.Order {
    if (a.raw == b.raw) return .eq;
    let buf_a: [7]u8 = undefined;
    let buf_b: [7]u8 = undefined;
    const sa: []const u8 = if (a.isInline()) a.copyInlineTo(&buf_a) else AtomEntry.fromTagged(a).data;
    const sb: []const u8 = if (b.isInline()) b.copyInlineTo(&buf_b) else AtomEntry.fromTagged(b).data;
    return std.mem.order(u8, sa, sb);
}
