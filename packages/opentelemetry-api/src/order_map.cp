// Insertion-ordered string-keyed map used by OpenTelemetry attributes & baggage.
// Port of crates.io/opentelemetry_api/src/order_map.rs.

import { Key, Value } from "./common.cp";

/// Entry stored inside `OrderMap`.
pub struct OrderMapEntry {
    pub key: Key,
    pub value: Value,
    pub hash: u64,
}

/// FNV-1a 64-bit hash for fast key indexing.
pub fn hashKeyBytes(s: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        h ^= @as(u64, s[i]);
        h = h *% 0x100000001b3;
    }
    return h;
}

/// Insertion-ordered map from `Key` to `Value` with O(1) hash-assisted lookups.
pub struct OrderMap {
    pub entries: std.ArrayListUnmanaged(OrderMapEntry),
    pub index: std.StringHashMapUnmanaged(usize),

    pub static fn empty(): OrderMap {
        return OrderMap {
            entries: std.ArrayListUnmanaged(OrderMapEntry).empty,
            index: std.StringHashMapUnmanaged(usize).empty,
        };
    }

    pub static fn withCapacity(allocator: std.mem.Allocator, cap: usize): !OrderMap {
        let m = OrderMap.empty();
        try m.entries.ensureTotalCapacity(allocator, cap);
        try m.index.ensureTotalCapacity(allocator, @as(u32, @intCast(cap)));
        return m;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
        _.index.deinit(allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.index.clearRetainingCapacity();
    }

    pub fn containsKey(key: string): bool {
        return _.index.contains(key);
    }

    pub fn getIndexOf(key: string): usize? {
        return _.index.get(key);
    }

    pub fn get(key: string): Value? {
        if (idx := _.index.get(key)) {
            if (idx < _.entries.items.len) {
                return _.entries.items[idx].value;
            }
        }
        return null;
    }

    pub fn getIndex(idx: usize): OrderMapEntry? {
        if (idx >= _.entries.items.len) {
            return null;
        }
        return _.entries.items[idx];
    }

    /// Insert or update `(key, value)`. Returns previous value if key already existed.
    pub fn insert(*_, allocator: std.mem.Allocator, key: string, value: Value): !Value? {
        if (idx := _.index.get(key)) {
            let prev = _.entries.items[idx].value;
            _.entries.items[idx].value = value;
            return prev;
        }
        let new_idx: usize = _.entries.items.len;
        try _.entries.append(allocator, OrderMapEntry {
            key: Key.new(key),
            value: value,
            hash: hashKeyBytes(key),
        });
        try _.index.put(allocator, key, new_idx);
        return null;
    }

    /// Remove `key` in O(1) by swapping with the last entry (does not preserve order).
    pub fn swapRemove(*_, key: string): Value? {
        let idx_opt = _.index.get(key);
        if (idx := idx_opt) {
            * = _.index.remove(key);
            let removed = _.entries.swapRemove(idx);
            if (idx < _.entries.items.len) {
                let moved_key = _.entries.items[idx].key.name;
                if (ptr := _.index.getPtr(moved_key)) {
                    ptr.* = idx;
                }
            }
            return removed.value;
        }
        return null;
    }

    /// Remove `key` while preserving relative insertion order of remaining entries.
    pub fn shiftRemove(*_, key: string): Value? {
        let idx_opt = _.index.get(key);
        if (idx := idx_opt) {
            * = _.index.remove(key);
            let removed = _.entries.orderedRemove(idx);
            let i: usize = idx;
            while (i < _.entries.items.len) : (i += 1) {
                let k = _.entries.items[i].key.name;
                if (ptr := _.index.getPtr(k)) {
                    ptr.* = i;
                }
            }
            return removed.value;
        }
        return null;
    }

    /// Remove and return the last entry, if any.
    pub fn pop(*_): OrderMapEntry? {
        if (_.entries.items.len == 0) {
            return null;
        }
        let last = _.entries.items[_.entries.items.len - 1];
        _.entries.items.len -= 1;
        * = _.index.remove(last.key.name);
        return last;
    }

    /// Move an entry from `from_idx` to `to_idx`, shifting intervening entries.
    pub fn moveIndex(*_, from_idx: usize, to_idx: usize): bool {
        if (from_idx >= _.entries.items.len || to_idx >= _.entries.items.len) {
            return false;
        }
        if (from_idx == to_idx) {
            return true;
        }
        let item = _.entries.orderedRemove(from_idx);
        _.entries.insertAssumeCapacity(to_idx, item);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (ptr := _.index.getPtr(_.entries.items[i].key.name)) {
                ptr.* = i;
            }
        }
        return true;
    }

    /// Retain only entries whose key matches a prefix.
    pub fn retainPrefix(*_, prefix: string) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (!std.mem.startsWith(u8, _.entries.items[i].key.name, prefix)) {
                * = _.shiftRemove(_.entries.items[i].key.name);
            } else {
                i += 1;
            }
        }
    }

    /// Deep-clone this OrderMap into a new allocation.
    pub fn cloneMap(allocator: std.mem.Allocator): !OrderMap {
        let out = try OrderMap.withCapacity(allocator, _.entries.items.len);
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            let e = _.entries.items[i];
            * = try out.insert(allocator, e.key.name, e.value);
        }
        return out;
    }

    /// Check equality with another OrderMap (ignoring insertion order, matching key-value pairs).
    pub fn eq(other: OrderMap): bool {
        if (_.len() != other.len()) { return false; }
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            let e = _.entries.items[i];
            if (ov := other.get(e.key.name)) {
                if (!e.value.eq(ov)) { return false; }
            } else {
                return false;
            }
        }
        return true;
    }
}
