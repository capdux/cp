// Source: npm/caseless@0.12.0 (https://github.com/mikeal/caseless, Apache-2.0) | Upstream LOC: 67 -> CP LOC: 220 (328.4%)

const std = @import("std");

/// Errors returned by `Caseless` operations.
pub const CaselessError = error{
    HeaderNotFound,
    OutOfMemory,
};

/// A single key/value pair stored in a `Caseless` dictionary.
pub struct HeaderEntry {
    pub key: []const u8,
    pub value: []const u8,
}

/// Case-insensitive dictionary wrapper, ideal for HTTP headers.
/// Preserves the original casing of keys while performing case-insensitive
/// lookups, updates, swaps, and deletions.
pub struct Caseless {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(HeaderEntry),

    /// Create an empty `Caseless` dictionary.
    pub static fn init(allocator: std.mem.Allocator): Caseless {
        return Caseless {
            allocator: allocator,
            items: std.ArrayListUnmanaged(HeaderEntry).empty,
        };
    }

    /// Create a `Caseless` dictionary populated from initial header entries.
    pub static fn fromEntries(allocator: std.mem.Allocator, initial: []const HeaderEntry): !Caseless {
        let c = Caseless.init(allocator);
        errdefer c.deinit();
        let i: usize = 0;
        while (i < initial.len) {
            * = try c.set(initial[i].key, initial[i].value, true);
            i += 1;
        }
        return c;
    }

    /// Free all owned keys, values, and backing storage.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.allocator.free(_.items.items[i].key);
            _.allocator.free(_.items.items[i].value);
            i += 1;
        }
        _.items.deinit(_.allocator);
    }

    /// Internal case-insensitive key lookup returning the entry index.
    fn findIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.ascii.eqlIgnoreCase(_.items.items[i].key, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Check whether a header matching `name` (case-insensitively) exists.
    /// Returns the stored key with its original casing, or `null` if absent.
    pub fn has(name: []const u8): ([]const u8)? {
        if (idx := _.findIndex(name)) {
            return _.items.items[idx].key;
        }
        return null;
    }

    /// Get the value associated with `name` (case-insensitively), or `null`.
    pub fn get(name: []const u8): ([]const u8)? {
        if (idx := _.findIndex(name)) {
            return _.items.items[idx].value;
        }
        return null;
    }

    /// Set a header value.
    /// - If `clobber` is `true`, overwrites any existing matching header value.
    /// - If `clobber` is `false` and a matching header exists, appends `"," ++ value`.
    /// Returns the existing key (original casing) if one existed, or `null`.
    pub fn set(*_, name: []const u8, value: []const u8, clobber: bool): !([]const u8)? {
        if (idx := _.findIndex(name)) {
            const existing_key = _.items.items[idx].key;
            if (!clobber) {
                const old_val = _.items.items[idx].value;
                const combined = try std.fmt.allocPrint(_.allocator, "{s},{s}", .{ old_val, value });
                _.allocator.free(old_val);
                _.items.items[idx].value = combined;
            } else {
                const new_val = try _.allocator.dupe(u8, value);
                _.allocator.free(_.items.items[idx].value);
                _.items.items[idx].value = new_val;
            }
            return existing_key;
        }

        const key_copy = try _.allocator.dupe(u8, name);
        errdefer _.allocator.free(key_copy);
        const val_copy = try _.allocator.dupe(u8, value);
        errdefer _.allocator.free(val_copy);

        try _.items.append(_.allocator, HeaderEntry {
            key: key_copy,
            value: val_copy,
        });
        return null;
    }

    /// Set a header value with default `clobber = true`.
    pub fn setDefault(*_, name: []const u8, value: []const u8): !([]const u8)? {
        return try _.set(name, value, true);
    }

    /// Set multiple headers at once (mirrors `caseless.set(obj, clobber)`).
    pub fn setAll(*_, batch: []const HeaderEntry, clobber: bool): !usize {
        let i: usize = 0;
        while (i < batch.len) {
            * = try _.set(batch[i].key, batch[i].value, clobber);
            i += 1;
        }
        return batch.len;
    }

    /// Swap the casing of an existing header key to `name`.
    /// If `name` already matches the exact stored casing, this is a no-op.
    /// Returns `CaselessError.HeaderNotFound` if no matching header exists.
    pub fn swap(*_, name: []const u8): CaselessError!bool {
        const idx = _.findIndex(name) orelse return CaselessError.HeaderNotFound;
        if (std.mem.eql(u8, _.items.items[idx].key, name)) {
            return false;
        }
        const new_key = _.allocator.dupe(u8, name) catch return CaselessError.OutOfMemory;
        _.allocator.free(_.items.items[idx].key);
        _.items.items[idx].key = new_key;
        return true;
    }

    /// Delete a header matching `name` (case-insensitively).
    /// Returns `true` if a header was removed, `false` otherwise.
    pub fn del(*_, name: []const u8): bool {
        if (idx := _.findIndex(name)) {
            const removed = _.items.orderedRemove(idx);
            _.allocator.free(removed.key);
            _.allocator.free(removed.value);
            return true;
        }
        return false;
    }

    /// Return the number of stored headers.
    pub fn count(): usize {
        return _.items.items.len;
    }

    /// Return a read-only slice of all stored header entries.
    pub fn entries(): []const HeaderEntry {
        return _.items.items;
    }
}

/// Factory function mirroring `module.exports = function (dict) { return new Caseless(dict) }`.
pub fn caseless(allocator: std.mem.Allocator): Caseless {
    return Caseless.init(allocator);
}

/// HTTP response/request header wrapper produced by `httpify()`.
/// Mirrors `resp.setHeader`, `resp.hasHeader`, `resp.getHeader`,
/// `resp.removeHeader`, and `resp.headers`.
pub struct Httpified {
    pub inner: Caseless,

    pub static fn init(allocator: std.mem.Allocator, initial_headers: []const HeaderEntry): !Httpified {
        return Httpified {
            inner: try Caseless.fromEntries(allocator, initial_headers),
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    /// Mirrors `resp.setHeader(key, value, clobber)`.
    /// If `value` is `null` (JS `undefined`), does nothing and returns `null`.
    pub fn setHeader(*_, key: []const u8, value: ([]const u8)?, clobber: bool): !([]const u8)? {
        const val = value orelse return null;
        return try _.inner.set(key, val, clobber);
    }

    /// Mirrors `resp.hasHeader(key)`.
    pub fn hasHeader(key: []const u8): ([]const u8)? {
        return _.inner.has(key);
    }

    /// Mirrors `resp.getHeader(key)`.
    pub fn getHeader(key: []const u8): ([]const u8)? {
        return _.inner.get(key);
    }

    /// Mirrors `resp.removeHeader(key)`.
    pub fn removeHeader(*_, key: []const u8): bool {
        return _.inner.del(key);
    }

    /// Mirrors `resp.headers`.
    pub fn headers(): []const HeaderEntry {
        return _.inner.entries();
    }
}

/// Mirrors `caseless.httpify(resp, headers)`.
pub fn httpify(allocator: std.mem.Allocator, initial_headers: []const HeaderEntry): !Httpified {
    return try Httpified.init(allocator, initial_headers);
}
