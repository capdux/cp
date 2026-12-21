// Memoization cache for recursive call detection (src/cache.ts)
const std = @import("std");

/// Checks whether two slices of keys are element-wise equal.
export fn arrayEqual(a: []const usize, b: []const usize): bool {
    if (a.len != b.len) {
        return false;
    }
    for (i of 0..a.len) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

export struct CacheEntry {
    key: []usize,
    value: usize,
}

/// Simple linear-scan cache keyed by an array of usize arguments,
/// used to avoid infinite recursion during recursive type resolution.
export struct CallCache {
    allocator: std.mem.Allocator,
    _entries: std.ArrayList(CacheEntry),

    pub static fn init(allocator: std.mem.Allocator): CallCache {
        return CallCache {
            allocator: allocator,
            _entries: std.ArrayList(CacheEntry).empty,
        };
    }

    pub fn deinit(*_) {
        for (entry of _._entries.items) {
            unsafe { _.allocator.free(entry.key); }
        }
        _._entries.deinit(_.allocator);
    }

    pub fn get(key: []const usize): usize? {
        for (entry of _._entries.items) {
            if (arrayEqual(entry.key, key)) {
                return entry.value;
            }
        }
        return null;
    }

    pub fn set(*_, key: []const usize, value: usize): !void {
        for (i of 0.._._entries.items.len) {
            if (arrayEqual(_._entries.items[i].key, key)) {
                _._entries.items[i].value = value;
                return;
            }
        }
        const key_dup = try unsafe { _.allocator.dupe(usize, key) };
        errdefer { unsafe { _.allocator.free(key_dup); } }
        try _._entries.append(_.allocator, CacheEntry {
            key: key_dup,
            value: value,
        });
    }

    pub fn delete(*_, key: []const usize): bool {
        for (i of 0.._._entries.items.len) {
            if (arrayEqual(_._entries.items[i].key, key)) {
                const removed = _._entries.orderedRemove(i);
                unsafe { _.allocator.free(removed.key); }
                return true;
            }
        }
        return false;
    }

    pub fn len(): usize {
        return _._entries.items.len;
    }
}
