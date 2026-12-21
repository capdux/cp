// Type-erased Extensions map associated with pooled connections.

const std = @import("std");

/// Stored type-erased entry in `Extensions`.
pub struct ExtensionEntry {
    key: []const u8;
    ptr: *anyopaque;
    destroy_fn: (*const fn (std.mem.Allocator, *anyopaque) void)?;
}

/// A type map used to associate arbitrary per-connection metadata (e.g. prepared statement caches).
pub struct Extensions {
    allocator: std.mem.Allocator;
    entries: std.ArrayList(ExtensionEntry);

    pub static fn init(allocator: std.mem.Allocator): Extensions {
        return .{
            .allocator = allocator,
            .entries = std.ArrayList(ExtensionEntry).empty,
        };
    }

    pub fn deinit(*_) {
        _.clear();
        _.entries.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Inserts a typed value into the extensions map, returning the previous value if present.
    pub fn insert(*_, comptime T: type, value: T): (T?)! {
        const key = @typeName(T);
        let box = try unsafe { _.allocator.create(T) };
        box.* = value;

        const destroy_fn = struct {
            static fn call(alloc: std.mem.Allocator, raw: *anyopaque) {
                const typed: *T = unsafe { @ptrCast(@alignCast(raw)) };
                unsafe { alloc.destroy(typed); }
            }
        }.call;

        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                const old_ptr: *T = unsafe { @ptrCast(@alignCast(_.entries.items[i].ptr)) };
                const old_val = old_ptr.*;
                unsafe { _.allocator.destroy(old_ptr); }
                _.entries.items[i].ptr = unsafe { @ptrCast(box) };
                _.entries.items[i].destroy_fn = destroy_fn;
                return old_val;
            }
        }

        try _.entries.append(_.allocator, .{
            .key = key,
            .ptr = unsafe { @ptrCast(box) },
            .destroy_fn = destroy_fn,
        });
        return null;
    }

    /// Returns a shared pointer to the stored value of type `T`, if present.
    pub fn get(comptime T: type): (*const T)? {
        const key = @typeName(T);
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.key, key)) {
                const typed: *const T = unsafe { @ptrCast(@alignCast(entry.ptr)) };
                return typed;
            }
        }
        return null;
    }

    /// Returns a mutable pointer to the stored value of type `T`, if present.
    pub fn getMut(*_, comptime T: type): (*T)? {
        const key = @typeName(T);
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.key, key)) {
                const typed: *T = unsafe { @ptrCast(@alignCast(entry.ptr)) };
                return typed;
            }
        }
        return null;
    }

    /// Removes and returns the stored value of type `T`, if present.
    pub fn remove(*_, comptime T: type): T? {
        const key = @typeName(T);
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                const entry = _.entries.orderedRemove(i);
                const typed: *T = unsafe { @ptrCast(@alignCast(entry.ptr)) };
                const val = typed.*;
                unsafe { _.allocator.destroy(typed); }
                return val;
            }
        }
        return null;
    }

    /// Returns whether an entry of type `T` exists.
    pub fn contains(comptime T: type): bool {
        return _.get(T) != null;
    }

    /// Removes and destroys all stored entries.
    pub fn clear(*_) {
        for (entry of _.entries.items) {
            if (df := entry.destroy_fn) {
                df(_.allocator, entry.ptr);
            }
        }
        _.entries.clearRetainingCapacity();
    }
}
