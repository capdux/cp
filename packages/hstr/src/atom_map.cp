// Fast O(1) hash set & string-to-value map keyed by interned `Atom`, plus string-view utilities.
const std = @import("std");
import { Atom } from "./atom.cp";
import { AtomStore } from "./store.cp";

struct AtomSetSlot {
    atom: Atom?,
    hash: u64,
}

/// A hash set of `Atom` values leveraging precomputed hashes and O(1) pointer/inline equality.
pub struct AtomSet {
    pub alloc: std.mem.Allocator,
    slots: []AtomSetSlot,
    count: usize,

    pub static fn init(alloc: std.mem.Allocator): AtomSet {
        return AtomSet {
            alloc: alloc,
            slots: &.{},
            count: 0,
        };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, initial_cap: usize): !AtomSet {
        let cap: usize = 16;
        while (cap < initial_cap * 2) {
            cap *= 2;
        }
        let slots = try unsafe { alloc.alloc(AtomSetSlot, cap) };
        for (i of 0..cap) {
            slots[i] = AtomSetSlot { atom: null, hash: 0 };
        }
        return AtomSet { alloc: alloc, slots: slots, count: 0 };
    }

    pub fn deinit(*_) {
        for (i of 0.._.slots.len) {
            if (a := _.slots[i].atom) {
                a.deinit();
                _.slots[i].atom = null;
            }
        }
        if (_.slots.len > 0) {
            unsafe { _.alloc.free(_.slots); }
        }
        _.slots = &.{};
        _.count = 0;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    fn grow(*_): !void {
        const new_cap: usize = if (_.slots.len == 0) 32 else _.slots.len * 2;
        let new_slots = try unsafe { _.alloc.alloc(AtomSetSlot, new_cap) };
        for (i of 0..new_cap) {
            new_slots[i] = AtomSetSlot { atom: null, hash: 0 };
        }
        const mask = new_cap - 1;
        for (i of 0.._.slots.len) {
            if (a := _.slots[i].atom) {
                const h = _.slots[i].hash;
                let idx: usize = @intCast(h & @as(u64, mask));
                while (new_slots[idx].atom != null) {
                    idx = (idx + 1) & mask;
                }
                new_slots[idx] = AtomSetSlot { atom: a, hash: h };
            }
        }
        if (_.slots.len > 0) {
            unsafe { _.alloc.free(_.slots); }
        }
        _.slots = new_slots;
    }

    /// Inserts a cloned copy of `atom` into the set. Returns `true` if newly inserted.
    pub fn insert(*_, atom: Atom): !bool {
        if (_.slots.len == 0 || (_.count + 1) * 4 >= _.slots.len * 3) {
            try _.grow();
        }
        const h = atom.hashVal();
        const mask = _.slots.len - 1;
        let idx: usize = @intCast(h & @as(u64, mask));
        while (true) {
            if (existing := _.slots[idx].atom) {
                if (_.slots[idx].hash == h && existing.eql(atom)) {
                    return false;
                }
                idx = (idx + 1) & mask;
            } else {
                _.slots[idx] = AtomSetSlot { atom: atom.clone(), hash: h };
                _.count += 1;
                return true;
            }
        }
    }

    /// Returns `true` if `atom` is present in the set.
    pub fn contains(atom: Atom): bool {
        if (_.slots.len == 0) return false;
        const h = atom.hashVal();
        const mask = _.slots.len - 1;
        let idx: usize = @intCast(h & @as(u64, mask));
        while (true) {
            if (existing := _.slots[idx].atom) {
                if (_.slots[idx].hash == h && existing.eql(atom)) {
                    return true;
                }
                idx = (idx + 1) & mask;
            } else {
                return false;
            }
        }
    }

    /// Returns `true` if an atom matching raw string `s` is present in the set.
    pub fn containsStr(s: []const u8): bool {
        if (_.slots.len == 0) return false;
        const h = std.hash.Wyhash.hash(0x9e3779b97f4a7c15, s);
        const mask = _.slots.len - 1;
        let idx: usize = @intCast(h & @as(u64, mask));
        while (true) {
            if (existing := _.slots[idx].atom) {
                if (_.slots[idx].hash == h && existing.eqlStr(s)) {
                    return true;
                }
                idx = (idx + 1) & mask;
            } else {
                return false;
            }
        }
    }

    /// Removes `atom` from the set and rebuilds the probe chain. Returns `true` if removed.
    pub fn remove(*_, atom: Atom): !bool {
        if (!_.contains(atom)) return false;
        const cap = _.slots.len;
        let new_slots = try unsafe { _.alloc.alloc(AtomSetSlot, cap) };
        for (i of 0..cap) {
            new_slots[i] = AtomSetSlot { atom: null, hash: 0 };
        }
        const mask = cap - 1;
        let kept: usize = 0;
        for (i of 0.._.slots.len) {
            if (existing := _.slots[i].atom) {
                if (existing.eql(atom)) {
                    existing.deinit();
                } else {
                    const h = _.slots[i].hash;
                    let idx: usize = @intCast(h & @as(u64, mask));
                    while (new_slots[idx].atom != null) {
                        idx = (idx + 1) & mask;
                    }
                    new_slots[idx] = AtomSetSlot { atom: existing, hash: h };
                    kept += 1;
                }
            }
        }
        unsafe { _.alloc.free(_.slots); }
        _.slots = new_slots;
        _.count = kept;
        return true;
    }

    /// Clears all entries from the set, releasing their references.
    pub fn clear(*_) {
        for (i of 0.._.slots.len) {
            if (a := _.slots[i].atom) {
                a.deinit();
                _.slots[i].atom = null;
            }
        }
        _.count = 0;
    }
}

struct AtomIntSlot {
    key: Atom?,
    hash: u64,
    value: i64,
}

/// A specialized fast hash map from `Atom` to `i64` (e.g., symbol IDs, token tags, counts).
pub struct AtomIntMap {
    pub alloc: std.mem.Allocator,
    slots: []AtomIntSlot,
    count: usize,

    pub static fn init(alloc: std.mem.Allocator): AtomIntMap {
        return AtomIntMap {
            alloc: alloc,
            slots: &.{},
            count: 0,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.slots.len) {
            if (k := _.slots[i].key) {
                k.deinit();
                _.slots[i].key = null;
            }
        }
        if (_.slots.len > 0) {
            unsafe { _.alloc.free(_.slots); }
        }
        _.slots = &.{};
        _.count = 0;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    fn grow(*_): !void {
        const new_cap: usize = if (_.slots.len == 0) 32 else _.slots.len * 2;
        let new_slots = try unsafe { _.alloc.alloc(AtomIntSlot, new_cap) };
        for (i of 0..new_cap) {
            new_slots[i] = AtomIntSlot { key: null, hash: 0, value: 0 };
        }
        const mask = new_cap - 1;
        for (i of 0.._.slots.len) {
            if (k := _.slots[i].key) {
                const h = _.slots[i].hash;
                let idx: usize = @intCast(h & @as(u64, mask));
                while (new_slots[idx].key != null) {
                    idx = (idx + 1) & mask;
                }
                new_slots[idx] = AtomIntSlot { key: k, hash: h, value: _.slots[i].value };
            }
        }
        if (_.slots.len > 0) {
            unsafe { _.alloc.free(_.slots); }
        }
        _.slots = new_slots;
    }

    /// Inserts or updates `key -> value`, returning the previous value if present.
    pub fn put(*_, key: Atom, value: i64): !i64? {
        if (_.slots.len == 0 || (_.count + 1) * 4 >= _.slots.len * 3) {
            try _.grow();
        }
        const h = key.hashVal();
        const mask = _.slots.len - 1;
        let idx: usize = @intCast(h & @as(u64, mask));
        while (true) {
            if (existing := _.slots[idx].key) {
                if (_.slots[idx].hash == h && existing.eql(key)) {
                    const prev = _.slots[idx].value;
                    _.slots[idx].value = value;
                    return prev;
                }
                idx = (idx + 1) & mask;
            } else {
                _.slots[idx] = AtomIntSlot { key: key.clone(), hash: h, value: value };
                _.count += 1;
                return null;
            }
        }
    }

    /// Looks up `key` in O(1) time.
    pub fn get(key: Atom): i64? {
        if (_.slots.len == 0) return null;
        const h = key.hashVal();
        const mask = _.slots.len - 1;
        let idx: usize = @intCast(h & @as(u64, mask));
        while (true) {
            if (existing := _.slots[idx].key) {
                if (_.slots[idx].hash == h && existing.eql(key)) {
                    return _.slots[idx].value;
                }
                idx = (idx + 1) & mask;
            } else {
                return null;
            }
        }
    }

    /// Convenience helper: intern `text` into `store` and associate it with `value`.
    pub fn putStr(*_, store: *AtomStore, text: []const u8, value: i64): !i64? {
        const a = try Atom.newIn(store, text);
        defer a.deinit();
        return _.put(a, value);
    }
}

/// Interns a slice of strings into `store`, returning an owned slice of `Atom`s.
pub fn internMany(store: *AtomStore, alloc: std.mem.Allocator, texts: []const []const u8): ![]Atom {
    let out = try unsafe { alloc.alloc(Atom, texts.len) };
    let created: usize = 0;
    errdefer {
        for (i of 0..created) {
            out[i].deinit();
        }
        unsafe { alloc.free(out); }
    }
    for (i of 0..texts.len) {
        out[i] = try Atom.newIn(store, texts[i]);
        created += 1;
    }
    return out;
}

/// Releases all atoms in a slice returned by `internMany` and frees the slice.
pub fn freeAtoms(alloc: std.mem.Allocator, atoms: []Atom) {
    for (i of 0..atoms.len) {
        atoms[i].deinit();
    }
    unsafe { alloc.free(atoms); }
}
