// CFB Directory manager: Red-Black tree of directory entries per storage,
// O(1) case-insensitive name index, validation, insertion/rebalancing, and removal.

const std = @import("std");
import { writeU32LE } from "cap:bin";
import {
    DIR_ENTRY_LEN,
    MINI_SECTOR_LEN,
    ROOT_STREAM_ID,
    NO_STREAM,
    CfbError,
    Color,
    ObjType,
    Version,
    Validation,
    Uuid16,
} from "./consts.cp";
import { Timestamp } from "./header.cp";
import { compareNames, makeNameIndexKey, validateNameSlice } from "./path.cp";
import { DirEntry } from "./direntry.cp";
import { Allocator, Chain, SectorInit } from "./sector.cp";

// ========================================================================= //
// Link (Pointer to a Subtree Root in a Storage's Sibling Red-Black Tree)
// ========================================================================= //

/// Represents what points at the root of a subtree in a storage's sibling tree:
/// either the parent storage's `child` field, or a sibling pointer of another node.
union(enum) Link {
    Storage: u32,
    Node: u32,
}

struct ValidateFrame {
    stream_id: u32,
    parent_is_red: bool,
}

struct IndexFrame {
    stream_id: u32,
    parent_id: u32,
}

// ========================================================================= //
// Directory
// ========================================================================= //

/// Manages the CFB directory entry table, sibling Red-Black trees,
/// free-entry reuse stack, and O(1) `(parent_id, name)` lookup index.
pub struct Directory {
    allocator: Allocator,
    dir_entries: std.ArrayList(DirEntry),
    dir_sector_ids: std.ArrayList(u32),
    free_entries: std.ArrayList(u32),
    name_index: std.StringHashMapUnmanaged(u32),

    /// Creates and validates a `Directory` from an `Allocator` and parsed `dir_entries`.
    pub static fn init(
        alloc: std.mem.Allocator,
        allocator: Allocator,
        dir_entries: std.ArrayList(DirEntry),
        dir_start_sector: u32,
        validation: Validation,
    ): !Directory {
        let dir = Directory{
            allocator: allocator,
            dir_entries: dir_entries,
            dir_sector_ids: .empty,
            free_entries: .empty,
            name_index: .empty,
        };
        errdefer dir.deinit(alloc);

        try dir.validate(alloc, validation);

        // Cache the sector IDs of the directory chain.
        let chain = try dir.allocator.openChain(alloc, dir_start_sector, .Dir);
        defer chain.deinit(alloc);
        try dir.dir_sector_ids.appendSlice(alloc, chain.sectorIds());

        // Populate free_entries stack with lowest stream ID on top (pushed in reverse).
        let idx = dir.dir_entries.items.len;
        while (idx > 0) {
            idx -= 1;
            if (dir.dir_entries.items[idx].obj_type == .Unallocated) {
                try dir.free_entries.append(alloc, idx as u32);
            }
        }

        try dir.buildNameIndex(alloc, validation);
        return dir;
    }

    /// Releases all memory owned by this `Directory`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.dir_entries.items.len) : (i += 1) {
            _.dir_entries.items[i].deinit(alloc);
        }
        _.dir_entries.deinit(alloc);
        _.dir_sector_ids.deinit(alloc);
        _.free_entries.deinit(alloc);
        _.clearNameIndex(alloc);
        _.name_index.deinit(alloc);
        _.allocator.deinit(alloc);
    }

    fn clearNameIndex(*_, alloc: std.mem.Allocator) {
        let it = _.name_index.keyIterator();
        while (key_ptr := it.next()) {
            alloc.free(key_ptr.*);
        }
        _.name_index.clearRetainingCapacity();
    }

    /// Inserts or replaces an entry in `name_index`, managing key ownership cleanly.
    fn putNameIndex(*_, alloc: std.mem.Allocator, parent_id: u32, name: string, stream_id: u32): !bool {
        const key = try makeNameIndexKey(alloc, parent_id, name);
        if (existing := _.name_index.getPtr(key)) {
            alloc.free(key);
            existing.* = stream_id;
            return true;
        }
        try _.name_index.put(alloc, key, stream_id);
        return false;
    }

    /// Removes `(parent_id, name)` from `name_index` and frees its owned key.
    fn removeNameIndex(*_, alloc: std.mem.Allocator, parent_id: u32, name: string): !void {
        const key = try makeNameIndexKey(alloc, parent_id, name);
        defer alloc.free(key);
        if (kv := _.name_index.fetchRemove(key)) {
            alloc.free(kv.key);
        }
    }

    /// Moves all index entries of the sibling tree rooted at `child` from `old_parent` to `new_parent`.
    fn rekeyChildren(*_, alloc: std.mem.Allocator, child: u32, old_parent: u32, new_parent: u32): !void {
        let stack: std.ArrayList(u32) = .empty;
        defer stack.deinit(alloc);
        try stack.append(alloc, child);
        while (stack.items.len > 0) {
            const stream_id = stack.pop().?;
            if (stream_id == NO_STREAM) continue;
            const entry = _.dirEntry(stream_id);
            const left = entry.left_sibling;
            const right = entry.right_sibling;
            const name_slice = entry.name;
            try stack.append(alloc, left);
            try stack.append(alloc, right);
            try _.removeNameIndex(alloc, old_parent, name_slice);
            * = try _.putNameIndex(alloc, new_parent, name_slice, stream_id);
        }
    }

    /// Walks all reachable directory entries from root and populates `name_index`.
    fn buildNameIndex(*_, alloc: std.mem.Allocator, validation: Validation): !void {
        _.clearNameIndex(alloc);
        let stack: std.ArrayList(IndexFrame) = .empty;
        defer stack.deinit(alloc);
        try stack.append(alloc, IndexFrame{
            stream_id: ROOT_STREAM_ID,
            parent_id: ROOT_STREAM_ID,
        });
        while (stack.items.len > 0) {
            const frame = stack.pop().?;
            const entry = _.dirEntry(frame.stream_id);
            if (frame.stream_id != ROOT_STREAM_ID) {
                const existed = try _.putNameIndex(alloc, frame.parent_id, entry.name, frame.stream_id);
                if (existed && validation.isStrict()) {
                    return CfbError.MalformedDirectory;
                }
            }
            if (entry.left_sibling != NO_STREAM) {
                try stack.append(alloc, IndexFrame{
                    stream_id: entry.left_sibling,
                    parent_id: frame.parent_id,
                });
            }
            if (entry.right_sibling != NO_STREAM) {
                try stack.append(alloc, IndexFrame{
                    stream_id: entry.right_sibling,
                    parent_id: frame.parent_id,
                });
            }
            if (entry.child != NO_STREAM) {
                try stack.append(alloc, IndexFrame{
                    stream_id: entry.child,
                    parent_id: frame.stream_id,
                });
            }
        }
    }

    // --------------------------------------------------------------------- //
    // Read-Only Accessors & Queries
    // --------------------------------------------------------------------- //

    pub fn version(): Version {
        return _.allocator.version();
    }

    pub fn sectorLen(): usize {
        return _.allocator.sectorLen();
    }

    pub fn asBytes(): []const u8 {
        return _.allocator.asBytes();
    }

    pub fn toBytes(alloc: std.mem.Allocator): ![]u8 {
        return _.allocator.toBytes(alloc);
    }

    pub fn intoBytes(*_, alloc: std.mem.Allocator): ![]u8 {
        let i: usize = 0;
        while (i < _.dir_entries.items.len) : (i += 1) {
            _.dir_entries.items[i].deinit(alloc);
        }
        _.dir_entries.deinit(alloc);
        _.dir_sector_ids.deinit(alloc);
        _.free_entries.deinit(alloc);
        _.clearNameIndex(alloc);
        _.name_index.deinit(alloc);
        return _.allocator.intoBytes(alloc);
    }

    /// Looks up the stream ID for a chain of path component names starting at root.
    pub fn streamIdForNameChain(alloc: std.mem.Allocator, names: []const string): !u32? {
        let stream_id: u32 = ROOT_STREAM_ID;
        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            const next_id = (try _.streamIdForChild(alloc, stream_id, names[i])) ?? return null;
            stream_id = next_id;
        }
        return stream_id;
    }

    /// Looks up the stream ID of a direct child named `name` inside `parent_id`.
    pub fn streamIdForChild(alloc: std.mem.Allocator, parent_id: u32, name: string): !u32? {
        const key = try makeNameIndexKey(alloc, parent_id, name);
        defer alloc.free(key);
        return _.name_index.get(key);
    }

    pub fn openChain(*_, alloc: std.mem.Allocator, start_sector_id: u32, init_kind: SectorInit): !Chain {
        return _.allocator.openChain(alloc, start_sector_id, init_kind);
    }

    pub fn nextSector(sector_id: u32): !u32 {
        return _.allocator.next(sector_id);
    }

    pub fn dirSectorIds(): []const u32 {
        return _.dir_sector_ids.items;
    }

    /// Returns all reachable non-root stream IDs sorted in ascending order.
    pub fn reachableStreamIds(alloc: std.mem.Allocator): !std.ArrayList(u32) {
        let ids: std.ArrayList(u32) = .empty;
        errdefer ids.deinit(alloc);
        let it = _.name_index.valueIterator();
        while (val_ptr := it.next()) {
            try ids.append(alloc, val_ptr.*);
        }
        std.mem.sort(u32, ids.items, {}, std.sort.asc(u32));
        return ids;
    }

    pub fn rootDirEntry(): DirEntry {
        return _.dir_entries.items[ROOT_STREAM_ID as usize];
    }

    pub fn dirEntry(stream_id: u32): DirEntry {
        return _.dir_entries.items[stream_id as usize];
    }

    fn dirEntryMut(*_, stream_id: u32): *DirEntry {
        return &_.dir_entries.items[stream_id as usize];
    }

    // --------------------------------------------------------------------- //
    // Directory Tree Validation
    // --------------------------------------------------------------------- //

    /// Validates the entire directory tree: root existence, root stream length
    /// alignment, acyclicity, object types, RB-tree red-red constraint (strict),
    /// sibling bounds, and MS-CFB shortlex BST ordering.
    pub fn validate(alloc: std.mem.Allocator, validation: Validation): !void {
        if (_.dir_entries.items.len == 0) {
            return CfbError.MalformedDirectory;
        }
        const root = _.rootDirEntry();
        if ((root.stream_len % (MINI_SECTOR_LEN as u64)) != 0) {
            return CfbError.MalformedDirectory;
        }

        let visited: std.AutoHashMapUnmanaged(u32, u8) = .empty;
        defer visited.deinit(alloc);
        let stack: std.ArrayList(ValidateFrame) = .empty;
        defer stack.deinit(alloc);
        try stack.append(alloc, ValidateFrame{
            stream_id: ROOT_STREAM_ID,
            parent_is_red: false,
        });

        while (stack.items.len > 0) {
            const frame = stack.pop().?;
            if (visited.contains(frame.stream_id)) {
                return CfbError.MalformedDirectory;
            }
            try visited.put(alloc, frame.stream_id, 1);

            const entry = _.dirEntry(frame.stream_id);
            if (frame.stream_id == ROOT_STREAM_ID) {
                if (entry.obj_type != .Root) {
                    return CfbError.MalformedDirectory;
                }
            } else if (entry.obj_type != .Storage && entry.obj_type != .Stream) {
                return CfbError.MalformedDirectory;
            }

            const node_is_red = entry.color == .Red;
            if (frame.parent_is_red && node_is_red && validation.isStrict()) {
                return CfbError.MalformedDirectory;
            }

            if (entry.left_sibling != NO_STREAM) {
                if ((entry.left_sibling as usize) >= _.dir_entries.items.len) {
                    return CfbError.MalformedDirectory;
                }
                const left_entry = _.dirEntry(entry.left_sibling);
                if (compareNames(left_entry.name, entry.name) != .Less) {
                    return CfbError.MalformedDirectory;
                }
                try stack.append(alloc, ValidateFrame{
                    stream_id: entry.left_sibling,
                    parent_is_red: node_is_red,
                });
            }

            if (entry.right_sibling != NO_STREAM) {
                if ((entry.right_sibling as usize) >= _.dir_entries.items.len) {
                    return CfbError.MalformedDirectory;
                }
                const right_entry = _.dirEntry(entry.right_sibling);
                if (compareNames(entry.name, right_entry.name) != .Less) {
                    return CfbError.MalformedDirectory;
                }
                try stack.append(alloc, ValidateFrame{
                    stream_id: entry.right_sibling,
                    parent_is_red: node_is_red,
                });
            }

            if (entry.child != NO_STREAM) {
                if ((entry.child as usize) >= _.dir_entries.items.len) {
                    return CfbError.MalformedDirectory;
                }
                try stack.append(alloc, ValidateFrame{
                    stream_id: entry.child,
                    parent_is_red: false,
                });
            }
        }
    }

    // --------------------------------------------------------------------- //
    // Red-Black Tree Rotations & Rebalancing
    // --------------------------------------------------------------------- //

    fn setColor(*_, alloc: std.mem.Allocator, stream_id: u32, color: Color, dirty: *std.ArrayList(u32)): !void {
        _.dirEntryMut(stream_id).color = color;
        try dirty.append(alloc, stream_id);
    }

    fn relink(*_, alloc: std.mem.Allocator, up: Link, old: u32, new_id: u32, dirty: *std.ArrayList(u32)): !void {
        switch (up) {
            .Storage => |parent_id| {
                _.dirEntryMut(parent_id).child = new_id;
                try dirty.append(alloc, parent_id);
            },
            .Node => |node_id| {
                const node = _.dirEntryMut(node_id);
                if (node.left_sibling == old) {
                    node.left_sibling = new_id;
                } else {
                    node.right_sibling = new_id;
                }
                try dirty.append(alloc, node_id);
            },
        }
    }

    fn rotateLeft(*_, alloc: std.mem.Allocator, x: u32, up: Link, dirty: *std.ArrayList(u32)): !void {
        const y = _.dirEntry(x).right_sibling;
        const y_left = _.dirEntry(y).left_sibling;
        _.dirEntryMut(x).right_sibling = y_left;
        _.dirEntryMut(y).left_sibling = x;
        try _.relink(alloc, up, x, y, dirty);
        try dirty.append(alloc, x);
        try dirty.append(alloc, y);
    }

    fn rotateRight(*_, alloc: std.mem.Allocator, x: u32, up: Link, dirty: *std.ArrayList(u32)): !void {
        const y = _.dirEntry(x).left_sibling;
        const y_right = _.dirEntry(y).right_sibling;
        _.dirEntryMut(x).left_sibling = y_right;
        _.dirEntryMut(y).right_sibling = x;
        try _.relink(alloc, up, x, y, dirty);
        try dirty.append(alloc, x);
        try dirty.append(alloc, y);
    }

    /// Standard Red-Black tree insertion fixup using `path` from sibling-tree root
    /// down to the newly inserted red leaf.
    fn rebalanceAfterInsert(
        *_,
        alloc: std.mem.Allocator,
        parent_id: u32,
        path: *std.ArrayList(u32),
        dirty: *std.ArrayList(u32),
    ): !void {
        while (true) {
            const depth = path.items.len;
            const node = path.items[depth - 1];
            if (depth == 1) {
                try _.setColor(alloc, node, .Black, dirty);
                return;
            }
            const parent = path.items[depth - 2];
            if (_.dirEntry(parent).color == .Black) {
                return;
            }
            if (depth == 2) {
                try _.setColor(alloc, parent, .Black, dirty);
                return;
            }
            const grandparent = path.items[depth - 3];
            const gp_entry = _.dirEntry(grandparent);
            const parent_is_left = gp_entry.left_sibling == parent;
            const uncle = if (parent_is_left) gp_entry.right_sibling else gp_entry.left_sibling;
            if (uncle != NO_STREAM && _.dirEntry(uncle).color == .Red) {
                try _.setColor(alloc, parent, .Black, dirty);
                try _.setColor(alloc, uncle, .Black, dirty);
                try _.setColor(alloc, grandparent, .Red, dirty);
                path.shrinkRetainingCapacity(depth - 2);
                continue;
            }
            const node_is_left = _.dirEntry(parent).left_sibling == node;
            const above_gp: Link = if (depth >= 4)
                Link{ .Node = path.items[depth - 4] }
            else
                Link{ .Storage = parent_id };
            if (parent_is_left) {
                if (!node_is_left) {
                    try _.rotateLeft(alloc, parent, Link{ .Node = grandparent }, dirty);
                }
                const pivot = _.dirEntry(grandparent).left_sibling;
                try _.setColor(alloc, pivot, .Black, dirty);
                try _.setColor(alloc, grandparent, .Red, dirty);
                try _.rotateRight(alloc, grandparent, above_gp, dirty);
            } else {
                if (node_is_left) {
                    try _.rotateRight(alloc, parent, Link{ .Node = grandparent }, dirty);
                }
                const pivot = _.dirEntry(grandparent).right_sibling;
                try _.setColor(alloc, pivot, .Black, dirty);
                try _.setColor(alloc, grandparent, .Red, dirty);
                try _.rotateLeft(alloc, grandparent, above_gp, dirty);
            }
            return;
        }
    }

    // --------------------------------------------------------------------- //
    // Directory Entry Insert, Remove & Persistence
    // --------------------------------------------------------------------- //

    /// Inserts a new storage or stream entry under `parent_id`, rebalances the
    /// Red-Black sibling tree, persists all modified entries, and returns the new stream ID.
    pub fn insertDirEntry(
        *_,
        alloc: std.mem.Allocator,
        parent_id: u32,
        name: string,
        obj_type: ObjType,
    ): !u32 {
        try validateNameSlice(name);
        const stream_id = try _.allocateDirEntry(alloc);
        const ts: Timestamp = if (obj_type == .Storage) Timestamp.now() else Timestamp.zero();
        let new_entry = try DirEntry.init(alloc, name, obj_type, ts);
        new_entry.color = .Red;

        _.dirEntryMut(stream_id).deinit(alloc);
        _.dirEntryMut(stream_id).* = new_entry;

        let path: std.ArrayList(u32) = .empty;
        defer path.deinit(alloc);

        let sibling_id = _.dirEntry(parent_id).child;
        let last_ord: i32 = 0; // -1 = Less, 1 = Greater
        while (sibling_id != NO_STREAM) {
            try path.append(alloc, sibling_id);
            const sib = _.dirEntry(sibling_id);
            const ord = compareNames(name, sib.name);
            switch (ord) {
                .Less => {
                    last_ord = -1;
                    sibling_id = sib.left_sibling;
                },
                .Greater => {
                    last_ord = 1;
                    sibling_id = sib.right_sibling;
                },
                .Equal => {
                    return CfbError.AlreadyExists;
                },
            }
        }

        let dirty: std.ArrayList(u32) = .empty;
        defer dirty.deinit(alloc);
        try dirty.append(alloc, stream_id);

        if (path.items.len == 0) {
            _.dirEntryMut(parent_id).child = stream_id;
            try dirty.append(alloc, parent_id);
        } else {
            const leaf_id = path.items[path.items.len - 1];
            const leaf = _.dirEntryMut(leaf_id);
            if (last_ord < 0) {
                leaf.left_sibling = stream_id;
            } else {
                leaf.right_sibling = stream_id;
            }
            try dirty.append(alloc, leaf_id);
        }

        try path.append(alloc, stream_id);
        try _.rebalanceAfterInsert(alloc, parent_id, &path, &dirty);
        * = try _.putNameIndex(alloc, parent_id, name, stream_id);

        // Sort and deduplicate dirty IDs, then write each touched entry to disk.
        std.mem.sort(u32, dirty.items, {}, std.sort.asc(u32));
        let prev_written: u32 = NO_STREAM;
        let i: usize = 0;
        while (i < dirty.items.len) : (i += 1) {
            const tid = dirty.items[i];
            if (tid != prev_written) {
                try _.writeDirEntry(alloc, tid);
                prev_written = tid;
            }
        }
        return stream_id;
    }

    /// Removes the directory entry named `name` under `parent_id`, restructures
    /// the sibling BST, updates disk records, and recycles its stream ID.
    pub fn removeDirEntry(*_, alloc: std.mem.Allocator, parent_id: u32, name: string): !void {
        let stream_ids: std.ArrayList(u32) = .empty;
        defer stream_ids.deinit(alloc);

        let stream_id = _.dirEntry(parent_id).child;
        while (true) {
            if (stream_id == NO_STREAM) return CfbError.NotFound;
            try stream_ids.append(alloc, stream_id);
            const entry = _.dirEntry(stream_id);
            const ord = compareNames(name, entry.name);
            switch (ord) {
                .Equal => break,
                .Less => stream_id = entry.left_sibling,
                .Greater => stream_id = entry.right_sibling,
            }
        }

        try _.removeNameIndex(alloc, parent_id, name);

        let replacement_id: u32 = NO_STREAM;
        while (true) {
            const left_sib = _.dirEntry(stream_id).left_sibling;
            const right_sib = _.dirEntry(stream_id).right_sibling;
            if (left_sib == NO_STREAM && right_sib == NO_STREAM) {
                break;
            } else if (left_sib == NO_STREAM) {
                replacement_id = right_sib;
                break;
            } else if (right_sib == NO_STREAM) {
                replacement_id = left_sib;
                break;
            }

            // Find in-order predecessor (rightmost node in left subtree).
            let pred_id = left_sib;
            while (true) {
                try stream_ids.append(alloc, pred_id);
                const next_id = _.dirEntry(pred_id).right_sibling;
                if (next_id == NO_STREAM) break;
                pred_id = next_id;
            }

            let pred_entry = try _.dirEntry(pred_id).clone(alloc);
            pred_entry.left_sibling = left_sib;
            pred_entry.right_sibling = right_sib;
            pred_entry.color = _.dirEntry(stream_id).color;

            // Persist predecessor into `stream_id` slot.
            let slot_buf: [DIR_ENTRY_LEN]u8 = [0; DIR_ENTRY_LEN];
            try pred_entry.writeTo(&slot_buf, 0);
            try _.writeWithinDirEntry(alloc, stream_id, 0, &slot_buf);

            // Re-index predecessor and its children (if it's a storage) under `stream_id`.
            * = try _.putNameIndex(alloc, parent_id, pred_entry.name, stream_id);
            try _.rekeyChildren(alloc, pred_entry.child, pred_id, stream_id);

            _.dirEntryMut(stream_id).deinit(alloc);
            _.dirEntryMut(stream_id).* = pred_entry;
            stream_id = pred_id;
        }

        // Pop the removed node from the traversal stack.
        * = stream_ids.pop();
        const removed_is_red = _.dirEntry(stream_id).color == .Red;

        if (stream_ids.items.len > 0) {
            const sib_id = stream_ids.items[stream_ids.items.len - 1];
            let id_buf: [4]u8 = [0; 4];
            * = writeU32LE(&id_buf, 0, replacement_id);
            if (_.dirEntry(sib_id).left_sibling == stream_id) {
                _.dirEntryMut(sib_id).left_sibling = replacement_id;
                try _.writeWithinDirEntry(alloc, sib_id, 68, &id_buf);
            } else {
                _.dirEntryMut(sib_id).right_sibling = replacement_id;
                try _.writeWithinDirEntry(alloc, sib_id, 72, &id_buf);
            }
        } else {
            _.dirEntryMut(parent_id).child = replacement_id;
            let id_buf: [4]u8 = [0; 4];
            * = writeU32LE(&id_buf, 0, replacement_id);
            try _.writeWithinDirEntry(alloc, parent_id, 76, &id_buf);
        }

        // Prevent a red-red violation or red root when splicing in replacement.
        if (replacement_id != NO_STREAM && !removed_is_red) {
            const parent_is_red = if (stream_ids.items.len > 0)
                _.dirEntry(stream_ids.items[stream_ids.items.len - 1]).color == .Red
            else
                true;
            if (parent_is_red && _.dirEntry(replacement_id).color == .Red) {
                _.dirEntryMut(replacement_id).color = .Black;
                try _.writeDirEntry(alloc, replacement_id);
            }
        }

        try _.freeDirEntry(alloc, stream_id);
    }

    /// Allocates a free directory slot (or extends the directory chain by one sector).
    fn allocateDirEntry(*_, alloc: std.mem.Allocator): !u32 {
        if (_.free_entries.items.len > 0) {
            return _.free_entries.pop().?;
        }
        const entries_per_sector = _.version().dirEntriesPerSector();
        if (_.dir_entries.items.len >= _.dir_sector_ids.items.len * entries_per_sector) {
            const last_sec = _.dir_sector_ids.items[_.dir_sector_ids.items.len - 1];
            const new_sec = try _.allocator.extendChain(alloc, last_sec, .Dir);
            try _.dir_sector_ids.append(alloc, new_sec);
            try _.updateNumDirSectors();
        }
        const stream_id = _.dir_entries.items.len as u32;
        try _.dir_entries.append(alloc, DirEntry.unallocated());
        return stream_id;
    }

    /// Updates `num_dir_sectors` in the header when version is V4.
    fn updateNumDirSectors(*_): !void {
        if (_.version() == .V4) {
            try _.allocator.writeHeaderU32(40, _.dir_sector_ids.items.len as u32);
        }
    }

    /// Marks `stream_id` unallocated on disk and in memory, and pushes it to `free_entries`.
    fn freeDirEntry(*_, alloc: std.mem.Allocator, stream_id: u32): !void {
        const unalloc = DirEntry.unallocated();
        let slot_buf: [DIR_ENTRY_LEN]u8 = [0; DIR_ENTRY_LEN];
        try unalloc.writeTo(&slot_buf, 0);
        try _.writeWithinDirEntry(alloc, stream_id, 0, &slot_buf);
        _.dirEntryMut(stream_id).deinit(alloc);
        _.dirEntryMut(stream_id).* = unalloc;
        try _.free_entries.append(alloc, stream_id);
    }

    /// Writes the full 128-byte record of `stream_id` to its directory sector slot.
    pub fn writeDirEntry(*_, alloc: std.mem.Allocator, stream_id: u32): !void {
        let slot_buf: [DIR_ENTRY_LEN]u8 = [0; DIR_ENTRY_LEN];
        try _.dirEntry(stream_id).writeTo(&slot_buf, 0);
        try _.writeWithinDirEntry(alloc, stream_id, 0, &slot_buf);
    }

    /// Writes bytes at `offset_within_dir_entry` inside the slot of `stream_id`.
    fn writeWithinDirEntry(
        *_,
        alloc: std.mem.Allocator,
        stream_id: u32,
        offset_within_dir_entry: u64,
        src: []const u8,
    ): !void {
        const per_sec = _.version().dirEntriesPerSector() as u32;
        const idx_in_sec = stream_id % per_sec;
        const sec_idx = (stream_id / per_sec) as usize;
        if (sec_idx >= _.dir_sector_ids.items.len) {
            return CfbError.SectorOutOfBounds;
        }
        const dir_sector = _.dir_sector_ids.items[sec_idx];
        try _.allocator.writeSubsector(
            alloc,
            dir_sector,
            idx_in_sec,
            DIR_ENTRY_LEN,
            offset_within_dir_entry,
            src,
        );
    }

    // --------------------------------------------------------------------- //
    // Typed Mutators (Update In-Memory Entry + Persist to Disk)
    // --------------------------------------------------------------------- //

    pub fn updateStreamLocation(
        *_,
        alloc: std.mem.Allocator,
        stream_id: u32,
        start_sector: u32,
        stream_len: u64,
    ): !void {
        const entry = _.dirEntryMut(stream_id);
        entry.start_sector = start_sector;
        entry.stream_len = stream_len;
        try _.writeDirEntry(alloc, stream_id);
    }

    pub fn updateRootStreamLocation(
        *_,
        alloc: std.mem.Allocator,
        start_sector: u32,
        stream_len: u64,
    ): !void {
        try _.updateStreamLocation(alloc, ROOT_STREAM_ID, start_sector, stream_len);
    }

    pub fn updateRootStreamLen(*_, alloc: std.mem.Allocator, stream_len: u64): !void {
        _.dirEntryMut(ROOT_STREAM_ID).stream_len = stream_len;
        try _.writeDirEntry(alloc, ROOT_STREAM_ID);
    }

    pub fn updateClsid(*_, alloc: std.mem.Allocator, stream_id: u32, clsid: Uuid16): !void {
        _.dirEntryMut(stream_id).clsid = clsid;
        try _.writeDirEntry(alloc, stream_id);
    }

    pub fn updateStateBits(*_, alloc: std.mem.Allocator, stream_id: u32, bits: u32): !void {
        _.dirEntryMut(stream_id).state_bits = bits;
        try _.writeDirEntry(alloc, stream_id);
    }

    pub fn updateCreatedTime(*_, alloc: std.mem.Allocator, stream_id: u32, ts: Timestamp): !void {
        const entry = _.dirEntryMut(stream_id);
        if (entry.obj_type != .Stream) {
            entry.creation_time = ts;
            try _.writeDirEntry(alloc, stream_id);
        }
    }

    pub fn updateModifiedTime(*_, alloc: std.mem.Allocator, stream_id: u32, ts: Timestamp): !void {
        const entry = _.dirEntryMut(stream_id);
        if (entry.obj_type != .Stream) {
            entry.modified_time = ts;
            try _.writeDirEntry(alloc, stream_id);
        }
    }

    pub fn updateMetadata(
        *_,
        alloc: std.mem.Allocator,
        stream_id: u32,
        state_bits: u32,
        clsid: Uuid16,
        creation_time: Timestamp,
        modified_time: Timestamp,
    ): !void {
        const entry = _.dirEntryMut(stream_id);
        entry.state_bits = state_bits;
        if (entry.obj_type != .Stream) {
            entry.clsid = clsid;
            entry.creation_time = creation_time;
            entry.modified_time = modified_time;
        }
        try _.writeDirEntry(alloc, stream_id);
    }

    // --------------------------------------------------------------------- //
    // Delegated Allocator I/O
    // --------------------------------------------------------------------- //

    pub fn beginChain(*_, alloc: std.mem.Allocator, init_kind: SectorInit): !u32 {
        return _.allocator.beginChain(alloc, init_kind);
    }

    pub fn extendChain(*_, alloc: std.mem.Allocator, start_sector_id: u32, init_kind: SectorInit): !u32 {
        return _.allocator.extendChain(alloc, start_sector_id, init_kind);
    }

    pub fn freeChain(*_, alloc: std.mem.Allocator, start_sector_id: u32): !void {
        try _.allocator.freeChain(alloc, start_sector_id);
    }

    pub fn readSectorBytes(sector_id: u32, offset_within_sector: u64, dst: []u8): !void {
        try _.allocator.readSectorBytes(sector_id, offset_within_sector, dst);
    }

    pub fn writeSectorBytes(
        *_,
        alloc: std.mem.Allocator,
        sector_id: u32,
        offset_within_sector: u64,
        src: []const u8,
    ): !void {
        try _.allocator.writeSectorBytes(alloc, sector_id, offset_within_sector, src);
    }

    pub fn writeHeaderU32(*_, offset: u64, value: u32): !void {
        try _.allocator.writeHeaderU32(offset, value);
    }

    pub fn flush(*_): !void {
        try _.allocator.flush();
    }
}
