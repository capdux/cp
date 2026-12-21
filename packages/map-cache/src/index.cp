// Source: npm/map-cache@0.2.2 (https://github.com/jonschlinkert/map-cache, MIT) | Upstream LOC: 100 -> CP LOC: 93 (93.0%)
const std = @import("std");

/// Prototype-pollution guard matching upstream `key === '__proto__'`.
fn isProtoKey(key: []const u8): bool {
    return std.mem.eql(u8, key, "__proto__");
}

/// Creates a cache object to store key/value pairs with owned string keys.
pub fn MapCache(comptime V: type): type {
    return struct {
        const Self = @This();

        allocator: std.mem.Allocator,
        data: std.StringHashMap(V),

        /// Initialize an empty `MapCache`.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self {
                .allocator = allocator,
                .data = std.StringHashMap(V).init(allocator),
            };
        }

        /// Release all stored keys and internal map storage.
        pub fn deinit(*_) {
            let it = _.data.keyIterator();
            while (key_ptr := it.next()) {
                unsafe { _.allocator.free(key_ptr.*); }
            }
            _.data.deinit();
        }

        /// Adds `value` to `key` on the cache. Returns `*Self` for chaining.
        /// Ignores `"__proto__"` keys to prevent prototype pollution.
        pub fn set(*_, key: []const u8, value: V): !*Self {
            if (!isProtoKey(key)) {
                const gop = try _.data.getOrPut(key);
                if (!gop.found_existing) {
                    gop.key_ptr.* = try unsafe { _.allocator.dupe(u8, key) };
                }
                gop.value_ptr.* = value;
            }
            return _;
        }

        /// Gets the cached value for `key`, or `null` if absent or `"__proto__"`.
        pub fn get(key: []const u8): V? {
            if (isProtoKey(key)) {
                return null;
            }
            return _.data.get(key);
        }

        /// Checks if a cached value for `key` exists.
        pub fn has(key: []const u8): bool {
            if (isProtoKey(key)) {
                return false;
            }
            return _.data.contains(key);
        }

        /// Removes `key` and its value from the cache.
        /// Returns `true` if the entry was removed, else `false`.
        pub fn del(*_, key: []const u8): bool {
            if (isProtoKey(key)) {
                return false;
            }
            if (kv := _.data.fetchRemove(key)) {
                unsafe { _.allocator.free(kv.key); }
                return true;
            }
            return false;
        }

        /// Removes all entries from the cache.
        pub fn clear(*_) {
            let it = _.data.keyIterator();
            while (key_ptr := it.next()) {
                unsafe { _.allocator.free(key_ptr.*); }
            }
            _.data.clearRetainingCapacity();
        }

        /// Returns the number of cached entries.
        pub fn count(): usize {
            return _.data.count();
        }
    };
}

/// Default string-to-string `MapCache` specialization.
pub const StringMapCache = MapCache([]const u8);
