// packages/memfs/src/link.cp
// Virtual directory entry (Link / hard link) forming the hierarchical filesystem tree
// Migrated from @jsonjoy.com/fs-core/lib/Link.js

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { SEP } from "./constants.cp";

/// Represents a named directory entry (hard link) pointing to an inode (`node_ino`).
/// Uses stable integer IDs (`id`, `parent_id`, `node_ino`) to avoid dangling pointers across HashMap rehashes.
pub struct Link {
    pub id: u64,
    pub parent_id: u64?,
    pub name: []u8,
    pub node_ino: u64,
    pub is_root: bool,
    /// Map of child entry name -> child Link ID (excludes "." and ".." synthetic entries)
    pub children: std.StringHashMapUnmanaged(u64),
    /// Cached full path steps from root (empty for root "/")
    pub steps: std.ArrayListUnmanaged([]u8),

    /// Initialize the root link ("/")
    pub static fn initRoot(alloc: std.mem.Allocator, id: u64, root_ino: u64): Link! {
        const name = try unsafe { alloc.dupe(u8, "") };
        return Link{
            .id = id,
            .parent_id = null,
            .name = name,
            .node_ino = root_ino,
            .is_root = true,
            .children = std.StringHashMapUnmanaged(u64).empty,
            .steps = std.ArrayListUnmanaged([]u8).empty,
        };
    }

    /// Initialize a child link under `parent_id` with given `name` and target `node_ino`
    pub static fn initChild(
        alloc: std.mem.Allocator,
        id: u64,
        parent_id: u64,
        parent_steps: []const []u8,
        name: []const u8,
        node_ino: u64,
    ): Link! {
        const owned_name = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(owned_name); } }

        let steps = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (i of 0..steps.items.len) {
                unsafe { alloc.free(steps.items[i]); }
            }
            steps.deinit();
        }

        for (i of 0..parent_steps.len) {
            try steps.push(try unsafe { alloc.dupe(u8, parent_steps[i]) });
        }
        try steps.push(try unsafe { alloc.dupe(u8, name) });

        return Link{
            .id = id,
            .parent_id = parent_id,
            .name = owned_name,
            .node_ino = node_ino,
            .is_root = false,
            .children = std.StringHashMapUnmanaged(u64).empty,
            .steps = steps,
        };
    }

    /// Free all heap allocations owned by this Link (keys in `children`, `name`, `steps`)
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let it = _.children.keyIterator();
        while (key_ptr := it.next()) {
            unsafe { alloc.free(key_ptr.*); }
        }
        _.children.deinit(alloc);

        for (i of 0.._.steps.items.len) {
            unsafe { alloc.free(_.steps.items[i]); }
        }
        _.steps.deinit(alloc);

        unsafe { alloc.free(_.name); }
        _.name = &.{};
    }

    /// Get child Link ID by name (handles "." and "..")
    pub fn getChildId(child_name: []const u8): u64? {
        if (std.mem.eql(u8, child_name, ".")) {
            return _.id;
        }
        if (std.mem.eql(u8, child_name, "..")) {
            if (pid := _.parent_id) {
                return pid;
            }
            return _.id;
        }
        return _.children.get(child_name);
    }

    /// Insert or replace a child entry mapping `child_name -> child_id`
    pub fn setChild(*_, alloc: std.mem.Allocator, child_name: []const u8, child_id: u64): void! {
        if (existing := _.children.getEntry(child_name)) {
            existing.value_ptr.* = child_id;
            return;
        }
        const key = try unsafe { alloc.dupe(u8, child_name) };
        errdefer { unsafe { alloc.free(key); } }
        try _.children.put(alloc, key, child_id);
    }

    /// Remove a child entry by name; returns removed child Link ID if present
    pub fn removeChild(*_, alloc: std.mem.Allocator, child_name: []const u8): u64? {
        if (kv := _.children.fetchRemove(child_name)) {
            unsafe { alloc.free(kv.key); }
            return kv.value;
        }
        return null;
    }

    /// Check if this directory link has a direct child with `child_name`
    pub fn hasChild(child_name: []const u8): bool {
        return _.children.contains(child_name);
    }

    /// Number of direct children (excluding "." and "..")
    pub fn childCount(): usize {
        return _.children.count();
    }

    /// Check if directory has no children
    pub fn isEmptyDir(): bool {
        return _.children.count() == 0;
    }

    /// Rebuild `steps` from a new parent's steps and a new name (used during rename)
    pub fn rebuildSteps(
        *_,
        alloc: std.mem.Allocator,
        parent_steps: []const []u8,
        new_name: []const u8,
    ): void! {
        const owned_name = try unsafe { alloc.dupe(u8, new_name) };
        errdefer { unsafe { alloc.free(owned_name); } }

        let new_steps = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (i of 0..new_steps.items.len) {
                unsafe { alloc.free(new_steps.items[i]); }
            }
            new_steps.deinit();
        }

        for (i of 0..parent_steps.len) {
            try new_steps.push(try unsafe { alloc.dupe(u8, parent_steps[i]) });
        }
        try new_steps.push(try unsafe { alloc.dupe(u8, new_name) });

        // Replace old data
        for (i of 0.._.steps.items.len) {
            unsafe { alloc.free(_.steps.items[i]); }
        }
        _.steps.deinit(alloc);
        unsafe { alloc.free(_.name); }

        _.name = owned_name;
        _.steps = new_steps;
    }

    /// Compute the full absolute POSIX path of this link ("/" for root)
    pub fn getPath(alloc: std.mem.Allocator): ([]u8)! {
        if (_.is_root || _.steps.items.len == 0) {
            return unsafe { alloc.dupe(u8, "/") };
        }
        let out = OwnedBytes.init(alloc);
        for (i of 0.._.steps.items.len) {
            try out.appendByte(SEP);
            try out.appendSlice(_.steps.items[i]);
        }
        return out.toOwnedSlice();
    }

    /// Compute the parent directory's full absolute POSIX path
    pub fn getParentPath(alloc: std.mem.Allocator): ([]u8)! {
        if (_.is_root || _.steps.items.len <= 1) {
            return unsafe { alloc.dupe(u8, "/") };
        }
        let out = OwnedBytes.init(alloc);
        for (i of 0..(_.steps.items.len - 1)) {
            try out.appendByte(SEP);
            try out.appendSlice(_.steps.items[i]);
        }
        return out.toOwnedSlice();
    }

    /// Return the base name of this link
    pub fn getName(): []const u8 {
        return _.name;
    }

    /// Collect all child names (caller owns both slices and list)
    pub fn collectChildNames(alloc: std.mem.Allocator): std.ArrayListUnmanaged([]u8)! {
        let names = std.ArrayListUnmanaged([]u8).empty;
        errdefer {
            for (i of 0..names.items.len) {
                unsafe { alloc.free(names.items[i]); }
            }
            names.deinit(alloc);
        }
        let it = _.children.keyIterator();
        while (key_ptr := it.next()) {
            try names.append(alloc, try unsafe { alloc.dupe(u8, key_ptr.*) });
        }
        return names;
    }

    /// Collect all child Link IDs (caller owns list)
    pub fn collectChildIds(alloc: std.mem.Allocator): std.ArrayListUnmanaged(u64)! {
        let ids = std.ArrayListUnmanaged(u64).empty;
        errdefer ids.deinit(alloc);
        let it = _.children.valueIterator();
        while (val_ptr := it.next()) {
            try ids.append(alloc, val_ptr.*);
        }
        return ids;
    }

    /// Collect all child names sorted lexicographically (deterministic POSIX order)
    pub fn collectSortedChildNames(alloc: std.mem.Allocator): std.ArrayListUnmanaged([]u8)! {
        let names = try _.collectChildNames(alloc);
        sortStringSlices(names.items);
        return names;
    }
}

/// Simple lexicographical insertion/shell sort for string slices (deterministic ordering)
pub fn sortStringSlices(items: [][]u8) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && std.mem.order(u8, items[j - 1], key) == .gt) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}
