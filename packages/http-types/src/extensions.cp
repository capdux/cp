// Type-keyed protocol extensions map for `Request` and `Response`.
// Ported 1:1 from crates.io/http-types@2.12.0 src/extensions.rs.

import { ManagedVec } from "cap:col";

const std = @import("std");

/// A single entry stored in `Extensions`, keyed by a unique `type_id` string.
pub struct ExtensionEntry {
    pub type_id: []const u8,
    pub ptr: *anyopaque,
}

/// A type map of protocol extensions attached to an HTTP `Request` or `Response`.
///
/// Mirrors `http_types::Extensions`. Because CP uses explicit pointer ownership,
/// entries are stored by a caller-chosen type key (e.g. `"MySession"` or `@typeName(T)`)
/// alongside an opaque pointer `*anyopaque`.
pub struct Extensions {
    pub entries: ManagedVec<ExtensionEntry>,
    pub allocator: std.mem.Allocator,

    /// Create an empty `Extensions` map.
    pub static fn init(allocator: std.mem.Allocator): Extensions {
        return Extensions {
            entries: ManagedVec<ExtensionEntry>.init(allocator),
            allocator: allocator,
        };
    }

    /// Free the internal storage (does not free pointed-to values).
    pub fn deinit(*_) {
        _.entries.deinit();
    }

    /// Insert an extension pointer under `type_id`.
    /// Returns the previous pointer if an entry with `type_id` already existed.
    pub fn insert(*_, type_id: []const u8, ptr: *anyopaque): !((*anyopaque)?) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].type_id, type_id)) {
                const prev = _.entries.items[i].ptr;
                _.entries.items[i].ptr = ptr;
                return prev;
            }
            i += 1;
        }
        try _.entries.push(ExtensionEntry {
            type_id: type_id,
            ptr: ptr,
        });
        return null;
    }

    /// Retrieve a pointer to an extension previously inserted under `type_id`.
    pub fn get(type_id: []const u8): (*anyopaque)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].type_id, type_id)) {
                return _.entries.items[i].ptr;
            }
            i += 1;
        }
        return null;
    }

    /// Remove and return the extension pointer for `type_id`, if present.
    pub fn remove(*_, type_id: []const u8): (*anyopaque)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].type_id, type_id)) {
                const prev = _.entries.items[i].ptr;
                * = _.entries.orderedRemove(i);
                return prev;
            }
            i += 1;
        }
        return null;
    }

    /// Check whether an extension with `type_id` is present.
    pub fn contains(type_id: []const u8): bool {
        return _.get(type_id) != null;
    }

    /// Clear all extension entries.
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    /// Return the number of stored extensions.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns `true` if no extensions are stored.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }
}
