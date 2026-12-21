// FIFO hash value cache for hashery (src/cache.ts)
const std = @import("std");

export struct CacheOptions {
    enabled: bool = true,
    max_size: usize = 4000,
}

export struct Cache {
    allocator: std.mem.Allocator,
    _enabled: bool,
    _max_size: usize,
    _store: std.StringHashMap([]u8),
    _keys: std.ArrayList([]u8),

    pub static fn init(allocator: std.mem.Allocator, options: CacheOptions): Cache {
        return Cache {
            allocator: allocator,
            _enabled: options.enabled,
            _max_size: options.max_size,
            _store: std.StringHashMap([]u8).init(allocator),
            _keys: std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.clear();
        _._store.deinit();
        _._keys.deinit(_.allocator);
    }

    /// Gets whether the cache is enabled.
    pub fn enabled(): bool {
        return _._enabled;
    }

    /// Sets whether the cache is enabled.
    pub fn setEnabled(*_, value: bool) {
        _._enabled = value;
    }

    /// Gets the maximum number of items the cache can hold.
    pub fn maxSize(): usize {
        return _._max_size;
    }

    /// Sets the maximum number of items the cache can hold.
    pub fn setMaxSize(*_, value: usize) {
        _._max_size = value;
    }

    /// Gets the current number of items in the cache.
    pub fn size(): usize {
        return _._store.count();
    }

    /// Gets a value from the cache, or null if not found.
    pub fn get(key: []const u8): ([]const u8)? {
        if (val := _._store.get(key)) {
            return val;
        }
        return null;
    }

    /// Checks if a key exists in the cache.
    pub fn has(key: []const u8): bool {
        return _._store.contains(key);
    }

    /// Sets a value in the cache with FIFO eviction.
    /// If the cache is disabled, this method does nothing.
    /// If the cache is at capacity, the oldest entry is removed before adding the new one.
    pub fn set(*_, key: []const u8, value: []const u8): !void {
        if (!_._enabled) {
            return;
        }
        if (entry := _._store.getEntry(key)) {
            const val_dup = try unsafe { _.allocator.dupe(u8, value) };
            unsafe { _.allocator.free(entry.value_ptr.*); }
            entry.value_ptr.* = val_dup;
            return;
        }
        if (_._max_size == 0) {
            return;
        }
        if (_._store.count() >= _._max_size && _._keys.items.len > 0) {
            const oldest_key = _._keys.orderedRemove(0);
            if (removed := _._store.fetchRemove(oldest_key)) {
                unsafe { _.allocator.free(removed.value); }
            }
            unsafe { _.allocator.free(oldest_key); }
        }
        const key_dup = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(key_dup); } }
        const val_dup = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(val_dup); } }
        try _._keys.append(_.allocator, key_dup);
        try _._store.put(key_dup, val_dup);
    }

    /// Deletes a single entry from the cache.
    pub fn remove(*_, key: []const u8): bool {
        if (removed := _._store.fetchRemove(key)) {
            unsafe { _.allocator.free(removed.value); }
            for (i of 0.._._keys.items.len) {
                if (std.mem.eql(u8, _._keys.items[i], key)) {
                    const k = _._keys.orderedRemove(i);
                    unsafe { _.allocator.free(k); }
                    break;
                }
            }
            return true;
        }
        return false;
    }

    /// Clears all entries from the cache.
    pub fn clear(*_) {
        let it = _._store.iterator();
        while (entry := it.next()) {
            unsafe { _.allocator.free(entry.value_ptr.*); }
        }
        _._store.clearRetainingCapacity();
        for (k of _._keys.items) {
            unsafe { _.allocator.free(k); }
        }
        _._keys.clearRetainingCapacity();
    }
}
