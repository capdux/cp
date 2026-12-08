// In-memory Git index State, entry access/mutation, icase acceleration, and verification (crates.io/gix-index@0.59.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, Ordering, compareBytes } from "gix-hash";
import {
    Version,
    IndexError,
    IndexErrorKind,
    FileTime,
    ByteRange,
    eqlIgnoreAsciiCase,
    rfindByte,
    sliceEql,
} from "./version.cp";
import { Entry, EntryMode, Flags, Stage, StageRaw, Stat, StatOptions } from "./entry.cp";
import { Tree, TreeLookupFn, nextRawTreeEntry } from "./extensions_tree.cp";
import { Link, ResolveUndo, UntrackedCache, FsMonitor } from "./extensions.cp";

/// Configuration related to sparse indexes (mirrors `gix_index::access::sparse::Options`).
pub struct SparseOptions {
    /// `core.sparseCheckout`.
    pub sparse_checkout: bool = false,
    /// `core.sparseCheckoutCone`.
    pub directory_patterns_only: bool = false,
    /// `index.sparse`.
    pub write_sparse_index: bool = false,

    pub static fn default(): SparseOptions {
        return SparseOptions{
            sparse_checkout: false,
            directory_patterns_only: false,
            write_sparse_index: false,
        };
    }

    /// Derive the effective sparse index mode from configuration flags.
    pub fn sparseMode(): SparseMode {
        if (!_.sparse_checkout) return SparseMode.Disabled;
        if (_.directory_patterns_only) {
            if (_.write_sparse_index) {
                return SparseMode.IncludeDirectoriesStoreIncludedEntriesAndExcludedDirs;
            }
            return SparseMode.IncludeDirectoriesStoreAllEntriesSkipUnmatched;
        }
        return SparseMode.IncludeByIgnorePatternStoreAllEntriesSkipUnmatched;
    }
}

/// Effective sparse index mode (mirrors `gix_index::access::sparse::Mode`).
pub enum SparseMode {
    IncludeDirectoriesStoreIncludedEntriesAndExcludedDirs,
    IncludeDirectoriesStoreAllEntriesSkipUnmatched,
    IncludeByIgnorePatternStoreAllEntriesSkipUnmatched,
    Disabled,
}

/// Result of binary searching for an entry by path: `found == true` gives the matched index,
/// `found == false` gives the sorted insertion position.
pub struct EntryIndexSearch {
    pub found: bool,
    pub index: usize,
}

/// Range of entry indices `[start, end)` within `State.entries`.
pub struct EntryRange {
    pub start: usize,
    pub end: usize,

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }
}

/// Directory reference stored inside `AccelerateLookup`.
pub struct DirEntryRef {
    pub entry_index: usize,
    pub path_start: usize,
    pub dir_end: usize,
    pub hash: u64,

    pub fn path(backing: []const u8): []const u8 {
        if (_.path_start > backing.len || _.dir_end > backing.len || _.dir_end < _.path_start) {
            return backing[0..0];
        }
        return backing[_.path_start.._.dir_end];
    }
}

struct IcaseEntrySlot {
    entry_index: usize,
    hash: u64,
}

/// Acceleration index for case-sensitive and case-insensitive (ASCII-folding) lookups.
/// Mirrors `gix_index::AccelerateLookup`.
pub struct AccelerateLookup {
    pub entry_buckets: std.ArrayList(std.ArrayList(IcaseEntrySlot)),
    pub dir_buckets: std.ArrayList(std.ArrayList(DirEntryRef)),
    pub entry_count: usize,
    pub dir_count: usize,

    pub static fn init(alloc: std.mem.Allocator, entry_cap: usize): !AccelerateLookup {
        let eb_len: usize = 16;
        while (eb_len < entry_cap && eb_len < 65536) {
            eb_len *= 2;
        }
        const db_target = if (entry_cap / 20 > 8) entry_cap / 20 else 8;
        let db_len: usize = 8;
        while (db_len < db_target && db_len < 16384) {
            db_len *= 2;
        }

        let entry_buckets: std.ArrayList(std.ArrayList(IcaseEntrySlot)) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < entry_buckets.items.len) {
                entry_buckets.items[k].deinit(alloc);
                k += 1;
            }
            entry_buckets.deinit(alloc);
        }
        try entry_buckets.ensureTotalCapacity(alloc, eb_len);
        let i: usize = 0;
        while (i < eb_len) {
            entry_buckets.appendAssumeCapacity(.empty);
            i += 1;
        }

        let dir_buckets: std.ArrayList(std.ArrayList(DirEntryRef)) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < dir_buckets.items.len) {
                dir_buckets.items[k].deinit(alloc);
                k += 1;
            }
            dir_buckets.deinit(alloc);
        }
        try dir_buckets.ensureTotalCapacity(alloc, db_len);
        let j: usize = 0;
        while (j < db_len) {
            dir_buckets.appendAssumeCapacity(.empty);
            j += 1;
        }

        return AccelerateLookup{
            entry_buckets: entry_buckets,
            dir_buckets: dir_buckets,
            entry_count: 0,
            dir_count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entry_buckets.items.len) {
            _.entry_buckets.items[i].deinit(alloc);
            i += 1;
        }
        _.entry_buckets.deinit(alloc);
        let j: usize = 0;
        while (j < _.dir_buckets.items.len) {
            _.dir_buckets.items[j].deinit(alloc);
            j += 1;
        }
        _.dir_buckets.deinit(alloc);
    }

    /// FNV-1a 64-bit hash over ASCII-lowercased bytes.
    pub static fn icaseHash(data: []const u8): u64 {
        let h: u64 = 0xcbf29ce484222325;
        let i: usize = 0;
        while (i < data.len) {
            let b = data[i];
            if (b >= 'A' && b <= 'Z') b += 32;
            h ^= @as(u64, b);
            h = h *% 0x100000001b3;
            i += 1;
        }
        return h;
    }

    fn insertEntry(*_, alloc: std.mem.Allocator, hash: u64, entry_index: usize): !void {
        const mask = _.entry_buckets.items.len - 1;
        const idx: usize = @as(usize, @intCast(hash & @as(u64, @intCast(mask))));
        try _.entry_buckets.items[idx].append(alloc, IcaseEntrySlot{
            entry_index: entry_index,
            hash: hash,
        });
        _.entry_count += 1;
    }

    fn insertDirIfAbsent(
        *_,
        alloc: std.mem.Allocator,
        backing: []const u8,
        hash: u64,
        dir_ref: DirEntryRef,
    ): !bool {
        const mask = _.dir_buckets.items.len - 1;
        const idx: usize = @as(usize, @intCast(hash & @as(u64, @intCast(mask))));
        const bucket = _.dir_buckets.items[idx].items;
        const target_path = dir_ref.path(backing);
        let i: usize = 0;
        while (i < bucket.len) {
            if (bucket[i].hash == hash && sliceEql(bucket[i].path(backing), target_path)) {
                return false;
            }
            i += 1;
        }
        try _.dir_buckets.items[idx].append(alloc, dir_ref);
        _.dir_count += 1;
        return true;
    }
}

/// Result of constructing a `State` from a tree object.
pub struct FromTreeResult {
    pub ok: bool,
    pub state: State,
    pub err: IndexError,
}

/// Validate a single Git path component against basic safety rules (non-empty, not `.`, `..`, `.git`, no `/` or NUL).
pub fn isValidPathComponent(name: []const u8): bool {
    if (name.len == 0) return false;
    if (sliceEql(name, ".") || sliceEql(name, "..")) return false;
    if (eqlIgnoreAsciiCase(name, ".git")) return false;
    let i: usize = 0;
    while (i < name.len) {
        if (name[i] == '/' || name[i] == 0) return false;
        i += 1;
    }
    return true;
}

/// Return `true` if `entry` represents a directory (sparse dir or submodule).
pub fn entryIsDir(entry: Entry): bool {
    return entry.mode.isSparse() || entry.mode.isSubmodule();
}

/// In-memory representation of a Git index file.
/// Mirrors `gix_index::State`.
pub struct State {
    /// Hash algorithm used for object IDs and checksums (`Sha1` or `Sha256`).
    pub object_hash: HashKind,
    /// Creation timestamp of this state (used for racy-git checks).
    pub timestamp: FileTime,
    /// Index format version (`V2`, `V3`, or `V4`).
    pub version: Version,
    /// Sorted list of index entries.
    pub entries_list: std.ArrayList(Entry),
    /// Contiguous append-only byte storage for all entry paths.
    pub path_backing_buf: std.ArrayList(u8),
    /// Whether the index is sparse (contains a `Mode.DIR` entry or `sdir` extension).
    pub is_sparse: bool,

    // Decoded layout markers and extensions
    pub end_of_index_at_decode_time: bool,
    pub offset_table_at_decode_time: bool,
    pub tree_ext: Tree?,
    pub link_ext: Link?,
    pub resolve_undo_ext: ResolveUndo?,
    pub untracked_ext: UntrackedCache?,
    pub fs_monitor_ext: FsMonitor?,

    /// Create a new, empty in-memory index `State` for `object_hash`.
    pub static fn new(object_hash: HashKind): State {
        return State{
            object_hash: object_hash,
            timestamp: FileTime.now(),
            version: Version.V2,
            entries_list: .empty,
            path_backing_buf: .empty,
            is_sparse: false,
            end_of_index_at_decode_time: false,
            offset_table_at_decode_time: false,
            tree_ext: null,
            link_ext: null,
            resolve_undo_ext: null,
            untracked_ext: null,
            fs_monitor_ext: null,
        };
    }

    /// Free all heap allocations owned by this `State`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries_list.deinit(alloc);
        _.path_backing_buf.deinit(alloc);
        if (_.tree_ext != null) {
            let t = _.tree_ext.?;
            t.deinit(alloc);
            _.tree_ext = null;
        }
        if (_.link_ext != null) {
            let l = _.link_ext.?;
            l.deinit(alloc);
            _.link_ext = null;
        }
        if (_.resolve_undo_ext != null) {
            let r = _.resolve_undo_ext.?;
            r.deinit(alloc);
            _.resolve_undo_ext = null;
        }
        if (_.untracked_ext != null) {
            let u = _.untracked_ext.?;
            u.deinit(alloc);
            _.untracked_ext = null;
        }
        if (_.fs_monitor_ext != null) {
            let f = _.fs_monitor_ext.?;
            f.deinit(alloc);
            _.fs_monitor_ext = null;
        }
    }

    /// Deep-clone this `State`.
    pub fn clone(alloc: std.mem.Allocator): !State {
        let out = State.new(_.object_hash);
        errdefer out.deinit(alloc);
        out.timestamp = _.timestamp;
        out.version = _.version;
        out.is_sparse = _.is_sparse;
        out.end_of_index_at_decode_time = _.end_of_index_at_decode_time;
        out.offset_table_at_decode_time = _.offset_table_at_decode_time;
        try out.entries_list.appendSlice(alloc, _.entries_list.items);
        try out.path_backing_buf.appendSlice(alloc, _.path_backing_buf.items);
        if (_.tree_ext != null) out.tree_ext = try _.tree_ext.?.clone(alloc);
        if (_.link_ext != null) out.link_ext = try _.link_ext.?.clone(alloc);
        if (_.resolve_undo_ext != null) out.resolve_undo_ext = try _.resolve_undo_ext.?.clone(alloc);
        if (_.untracked_ext != null) out.untracked_ext = try _.untracked_ext.?.clone(alloc);
        if (_.fs_monitor_ext != null) out.fs_monitor_ext = try _.fs_monitor_ext.?.clone(alloc);
        return out;
    }

    /// Build an index `State` by recursively traversing `tree_id` using `lookup`.
    /// Mirrors `gix_index::State::from_tree`.
    pub static fn fromTree(
        alloc: std.mem.Allocator,
        tree_id: ObjectId,
        ctx: *anyopaque,
        lookup: TreeLookupFn,
    ): FromTreeResult {
        let st = State.new(tree_id.kind());
        let prefix: std.ArrayList(u8) = .empty;
        defer prefix.deinit(alloc);

        const err = collectTreeEntriesRecursive(alloc, ctx, lookup, tree_id, &prefix, &st);
        if (err.isErr()) {
            st.deinit(alloc);
            return FromTreeResult{
                ok: false,
                state: State.new(tree_id.kind()),
                err: err,
            };
        }
        st.sortEntries();
        return FromTreeResult{
            ok: true,
            state: st,
            err: IndexError.ok(),
        };
    }

    // -----------------------------------------------------------------------
    // Accessors
    // -----------------------------------------------------------------------

    pub fn getVersion(): Version {
        return _.version;
    }

    pub fn getTimestamp(): FileTime {
        return _.timestamp;
    }

    pub fn setTimestamp(*_, ts: FileTime) {
        _.timestamp = ts;
    }

    pub fn objectHash(): HashKind {
        return _.object_hash;
    }

    pub fn entries(): []const Entry {
        return _.entries_list.items;
    }

    pub fn entriesMut(*_): []Entry {
        return _.entries_list.items;
    }

    pub fn pathBacking(): []const u8 {
        return _.path_backing_buf.items;
    }

    pub fn entry(idx: usize): Entry {
        return _.entries_list.items[idx];
    }

    pub fn entryPath(idx: usize): []const u8 {
        return _.entries_list.items[idx].pathIn(_.path_backing_buf.items);
    }

    pub fn isSparse(): bool {
        return _.is_sparse;
    }

    pub fn tree(): Tree? {
        return _.tree_ext;
    }

    pub fn treeMut(*_): (*Tree)? {
        if (_.tree_ext == null) return null;
        return &_.tree_ext.?;
    }

    pub fn removeTree(*_): Tree? {
        const t = _.tree_ext;
        _.tree_ext = null;
        return t;
    }

    pub fn link(): Link? {
        return _.link_ext;
    }

    pub fn takeLink(*_): Link? {
        const l = _.link_ext;
        _.link_ext = null;
        return l;
    }

    pub fn resolveUndo(): ResolveUndo? {
        return _.resolve_undo_ext;
    }

    pub fn removeResolveUndo(*_): ResolveUndo? {
        const r = _.resolve_undo_ext;
        _.resolve_undo_ext = null;
        return r;
    }

    pub fn untracked(): UntrackedCache? {
        return _.untracked_ext;
    }

    pub fn fsMonitor(): FsMonitor? {
        return _.fs_monitor_ext;
    }

    pub fn hadEndOfIndexMarker(): bool {
        return _.end_of_index_at_decode_time;
    }

    pub fn hadOffsetTable(): bool {
        return _.offset_table_at_decode_time;
    }

    // -----------------------------------------------------------------------
    // Lookups
    // -----------------------------------------------------------------------

    /// Binary search for `path` (any stage). Returns `found: true` with matched index,
    /// or `found: false` with the sorted insertion position.
    pub fn entryIndexByPath(path: []const u8): EntryIndexSearch {
        const items = _.entries_list.items;
        const backing = _.path_backing_buf.items;
        let low: usize = 0;
        let high: usize = items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ord = compareBytes(items[mid].pathIn(backing), path);
            if (ord == Ordering.Equal) {
                return EntryIndexSearch{ found: true, index: mid };
            } else if (ord == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        return EntryIndexSearch{ found: false, index: low };
    }

    /// Walk across contiguous same-path entries toward lower (`Ordering.Less`) or higher (`Ordering.Greater`) stages.
    fn walkEntryStages(path: []const u8, base: usize, direction: Ordering): usize? {
        const items = _.entries_list.items;
        const backing = _.path_backing_buf.items;
        if (direction == Ordering.Equal) return base;
        if (direction == Ordering.Greater) {
            let best: usize? = null;
            let i = base + 1;
            while (i < items.len && sliceEql(items[i].pathIn(backing), path)) {
                best = i;
                i += 1;
            }
            return best;
        }
        // Ordering.Less
        let best: usize? = null;
        let i = base;
        while (i > 0) {
            i -= 1;
            if (!sliceEql(items[i].pathIn(backing), path)) break;
            best = i;
        }
        return best;
    }

    fn entryIndexByIdxAndStage(
        path: []const u8,
        idx: usize,
        wanted_stage: StageRaw,
        stage_cmp: Ordering,
    ): usize? {
        const items = _.entries_list.items;
        const backing = _.path_backing_buf.items;
        if (stage_cmp == Ordering.Equal) return idx;
        if (stage_cmp == Ordering.Greater) {
            let i = idx;
            while (i > 0) {
                i -= 1;
                if (!sliceEql(items[i].pathIn(backing), path)) break;
                if (items[i].stageRaw() == wanted_stage) return i;
            }
            return null;
        }
        // Ordering.Less -> search forward
        let i = idx + 1;
        while (i < items.len) {
            if (!sliceEql(items[i].pathIn(backing), path)) break;
            if (items[i].stageRaw() == wanted_stage) return i;
            i += 1;
        }
        return null;
    }

    /// Find the index of the entry matching `path` and `stage`, or `null`.
    pub fn entryIndexByPathAndStage(path: []const u8, stage: Stage): usize? {
        const search = _.entryIndexByPath(path);
        if (!search.found) return null;
        const cur_stage = _.entries_list.items[search.index].stage();
        return _.entryIndexByIdxAndStage(path, search.index, stage.toRaw(), cur_stage.cmp(stage));
    }

    /// Find the entry index within `entries[0..upper_bound]` matching `path` and `stage`.
    pub fn entryIndexByPathAndStageBounded(path: []const u8, stage: Stage, upper_bound: usize): usize? {
        const items = _.entries_list.items;
        const backing = _.path_backing_buf.items;
        let low: usize = 0;
        let high: usize = if (upper_bound < items.len) upper_bound else items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const path_ord = compareBytes(items[mid].pathIn(backing), path);
            const ord = if (path_ord != Ordering.Equal) path_ord else items[mid].stage().cmp(stage);
            if (ord == Ordering.Equal) return mid;
            if (ord == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        return null;
    }

    /// Return the entry matching `path` and `stage`, or `null`.
    pub fn entryByPathAndStage(path: []const u8, stage: Stage): Entry? {
        const idx = _.entryIndexByPathAndStage(path, stage) ?? return null;
        return _.entries_list.items[idx];
    }

    /// Return a mutable pointer to the entry matching `path` and `stage`, or `null`.
    pub fn entryMutByPathAndStage(*_, path: []const u8, stage: Stage): (*Entry)? {
        const idx = _.entryIndexByPathAndStage(path, stage) ?? return null;
        return &_.entries_list.items[idx];
    }

    /// Return the entry at `path` at stage 0 (unconflicted) or stage 2 (ours) in a merge conflict.
    pub fn entryByPath(path: []const u8): Entry? {
        const search = _.entryIndexByPath(path);
        if (!search.found) return null;
        const stage_at_idx = _.entries_list.items[search.index].stageRaw();
        if (stage_at_idx == 0 || stage_at_idx == 2) {
            return _.entries_list.items[search.index];
        }
        const cmp_to_ours = if (stage_at_idx < 2) Ordering.Less else Ordering.Greater;
        const resolved = _.entryIndexByIdxAndStage(path, search.index, Stage.Ours.toRaw(), cmp_to_ours) ?? return null;
        return _.entries_list.items[resolved];
    }

    /// Return the range `[start, end)` of all entries matching `path` across all stages, or `null`.
    pub fn entryRange(path: []const u8): EntryRange? {
        const search = _.entryIndexByPath(path);
        if (!search.found) return null;
        const start = _.walkEntryStages(path, search.index, Ordering.Less) ?? search.index;
        const end = (_.walkEntryStages(path, search.index, Ordering.Greater) ?? search.index) + 1;
        return EntryRange{ start: start, end: end };
    }

    /// Return the slice of all entries matching `path` across all stages, or `null`.
    pub fn entrySliceByPath(path: []const u8): ([]const Entry)? {
        const r = _.entryRange(path) ?? return null;
        return _.entries_list.items[r.start..r.end];
    }

    /// Return the range `[start, end)` of all entries sharing literal byte `prefix`, or `null`.
    pub fn prefixedEntriesRange(prefix: []const u8): EntryRange? {
        const items = _.entries_list.items;
        const backing = _.path_backing_buf.items;
        if (prefix.len == 0) {
            return EntryRange{ start: 0, end: items.len };
        }

        // Partition point for lower bound.
        let low: usize = 0;
        let high_s: usize = items.len;
        while (low < high_s) {
            const mid = low + (high_s - low) / 2;
            const p = items[mid].pathIn(backing);
            let is_before = false;
            if (p.len >= prefix.len) {
                is_before = compareBytes(p[0..prefix.len], prefix) == Ordering.Less;
            } else {
                is_before = compareBytes(p, prefix[0..p.len]) != Ordering.Greater;
            }
            if (is_before) {
                low = mid + 1;
            } else {
                high_s = mid;
            }
        }

        // Partition point for upper bound starting at `low`.
        let hi_lo: usize = low;
        let hi_hi: usize = items.len;
        while (hi_lo < hi_hi) {
            const mid = hi_lo + (hi_hi - hi_lo) / 2;
            const p = items[mid].pathIn(backing);
            const matches_or_less = p.len >= prefix.len && compareBytes(p[0..prefix.len], prefix) != Ordering.Greater;
            if (matches_or_less) {
                hi_lo = mid + 1;
            } else {
                hi_hi = mid;
            }
        }
        let high = hi_lo;

        if (low >= items.len) return null;
        if (items[low].stageRaw() != 0) {
            low = _.walkEntryStages(items[low].pathIn(backing), low, Ordering.Less) ?? low;
        }
        if (high < items.len && items[high].stageRaw() != 0) {
            high = _.walkEntryStages(items[high].pathIn(backing), high, Ordering.Less) ?? high;
        }
        if (low == high) return null;
        return EntryRange{ start: low, end: high };
    }

    /// Return the slice of entries sharing `prefix`, or `null`.
    pub fn prefixedEntries(prefix: []const u8): ([]const Entry)? {
        const r = _.prefixedEntriesRange(prefix) ?? return null;
        return _.entries_list.items[r.start..r.end];
    }

    /// Return an entry inside `directory` or the directory entry itself (submodule/sparse), case-sensitively.
    pub fn entryClosestToDirectoryOrDirectory(directory: []const u8): Entry? {
        const search = _.entryIndexByPath(directory);
        if (search.found) {
            const e = _.entries_list.items[search.index];
            if (entryIsDir(e)) return e;
            return null;
        }
        const items = _.entries_list.items;
        const backing = _.path_backing_buf.items;
        let i = search.index;
        while (i < items.len) {
            const p = items[i].pathIn(backing);
            if (p.len <= directory.len) break;
            if (!sliceEql(p[0..directory.len], directory)) break;
            const ch = p[directory.len];
            if (ch > '/') break;
            if (ch == '/') return items[i];
            i += 1;
        }
        return null;
    }

    /// Return `true` if `path` is a directory containing entries in the index (or a submodule/sparse dir).
    pub fn pathIsDirectory(path: []const u8): bool {
        return _.entryClosestToDirectoryOrDirectory(path) != null;
    }

    // -----------------------------------------------------------------------
    // Case-insensitive accelerated lookups
    // -----------------------------------------------------------------------

    /// Build an `AccelerateLookup` table for fast case-sensitive and case-insensitive queries.
    pub fn prepareIcaseBacking(alloc: std.mem.Allocator): !AccelerateLookup {
        const items = _.entries_list.items;
        const backing = _.path_backing_buf.items;
        let out = try AccelerateLookup.init(alloc, items.len);
        errdefer out.deinit(alloc);

        let idx: usize = 0;
        while (idx < items.len) {
            const e = items[idx];
            const entry_path = e.pathIn(backing);
            const h = AccelerateLookup.icaseHash(entry_path);
            try out.insertEntry(alloc, h, idx);
            if (entryIsDir(e)) {
                * = try out.insertDirIfAbsent(alloc, backing, h, DirEntryRef{
                    entry_index: idx,
                    path_start: e.path.start,
                    dir_end: e.path.end,
                    hash: h,
                });
            }

            let last_pos = entry_path.len;
            while (slash_idx := rfindByte(entry_path[0..last_pos], '/')) {
                const dir_slice = entry_path[0..slash_idx];
                last_pos = slash_idx;
                const dir_hash = AccelerateLookup.icaseHash(dir_slice);
                const inserted = try out.insertDirIfAbsent(alloc, backing, dir_hash, DirEntryRef{
                    entry_index: idx,
                    path_start: e.path.start,
                    dir_end: e.path.start + dir_slice.len,
                    hash: dir_hash,
                });
                if (!inserted) break;
            }
            idx += 1;
        }
        return out;
    }

    /// Look up an entry by `path` using `lookup`, optionally ignoring ASCII case.
    pub fn entryByPathIcase(path: []const u8, ignore_case: bool, lookup: AccelerateLookup): Entry? {
        if (lookup.entry_buckets.items.len == 0) return null;
        const h = AccelerateLookup.icaseHash(path);
        const mask = lookup.entry_buckets.items.len - 1;
        const bidx: usize = @as(usize, @intCast(h & @as(u64, @intCast(mask))));
        const bucket = lookup.entry_buckets.items[bidx].items;
        const backing = _.path_backing_buf.items;
        let i: usize = 0;
        while (i < bucket.len) {
            if (bucket[i].hash == h) {
                const e = _.entries_list.items[bucket[i].entry_index];
                const ep = e.pathIn(backing);
                if (sliceEql(ep, path)) return e;
                if (ignore_case && eqlIgnoreAsciiCase(ep, path)) return e;
            }
            i += 1;
        }
        return null;
    }

    /// Look up a directory entry or closest entry inside `directory` using `lookup`.
    pub fn entryClosestToDirectoryOrDirectoryIcase(
        directory: []const u8,
        ignore_case: bool,
        lookup: AccelerateLookup,
    ): Entry? {
        if (lookup.dir_buckets.items.len == 0) return null;
        const h = AccelerateLookup.icaseHash(directory);
        const mask = lookup.dir_buckets.items.len - 1;
        const bidx: usize = @as(usize, @intCast(h & @as(u64, @intCast(mask))));
        const bucket = lookup.dir_buckets.items[bidx].items;
        const backing = _.path_backing_buf.items;
        let i: usize = 0;
        while (i < bucket.len) {
            if (bucket[i].hash == h) {
                const dp = bucket[i].path(backing);
                if (sliceEql(dp, directory)) return _.entries_list.items[bucket[i].entry_index];
                if (ignore_case && eqlIgnoreAsciiCase(dp, directory)) return _.entries_list.items[bucket[i].entry_index];
            }
            i += 1;
        }
        return null;
    }

    /// Check whether `path` is a directory using `lookup` with optional ASCII case-insensitivity.
    pub fn pathIsDirectoryIcase(path: []const u8, ignore_case: bool, lookup: AccelerateLookup): bool {
        return _.entryClosestToDirectoryOrDirectoryIcase(path, ignore_case, lookup) != null;
    }

    // -----------------------------------------------------------------------
    // Mutation
    // -----------------------------------------------------------------------

    /// Append a new entry to the end of `entries` without maintaining sort order.
    /// Call `sortEntries()` afterwards before performing path lookups.
    pub fn dangerouslyPushEntry(
        *_,
        alloc: std.mem.Allocator,
        stat: Stat,
        id: ObjectId,
        flags: Flags,
        mode: EntryMode,
        path: []const u8,
    ): !void {
        const start = _.path_backing_buf.items.len;
        try _.path_backing_buf.appendSlice(alloc, path);
        const end = _.path_backing_buf.items.len;
        if (mode.isSparse()) _.is_sparse = true;
        try _.entries_list.append(alloc, Entry{
            stat: stat,
            id: id,
            flags: flags,
            mode: mode,
            path: ByteRange.new(start, end),
        });
    }

    /// Sort all entries by `(path, stage)` using Git's index ordering.
    pub fn sortEntries(*_) {
        const items = _.entries_list.items;
        if (items.len < 2) return;
        const ctx = EntrySortCtx{ backing: _.path_backing_buf.items };
        std.mem.sort(Entry, items, ctx, entryLessThan);
    }

    /// Remove and return the entry at `index` (preserving order).
    pub fn removeEntryAtIndex(*_, index: usize): Entry {
        return _.entries_list.orderedRemove(index);
    }

    /// Remove all entries for which `predicate(ctx, index, path, *entry)` returns `true`.
    pub fn removeEntries(
        *_,
        comptime Ctx: type,
        ctx: *Ctx,
        predicate: fn (*Ctx, usize, []const u8, *Entry): bool,
    ) {
        const backing = _.path_backing_buf.items;
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        const total = _.entries_list.items.len;
        while (read_idx < total) {
            let item = _.entries_list.items[read_idx];
            const path = item.pathIn(backing);
            const remove_it = predicate(ctx, read_idx, path, &item);
            if (!remove_it) {
                _.entries_list.items[write_idx] = item;
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.entries_list.items.len = write_idx;
    }

    /// Reuse stat metadata, flags, and valid caches from `source` in a single linear pass.
    /// Mirrors `gix_index::State::copy_metadata_from`.
    pub fn copyMetadataFrom(*_, alloc: std.mem.Allocator, source: State): IndexError {
        if (_.object_hash != source.object_hash) {
            return IndexError.fail(
                IndexErrorKind.HashKindMismatch,
                "Cannot reuse index metadata across different object-hash kinds",
            );
        }
        const e1 = _.verifyEntries();
        if (e1.isErr()) return e1;
        const e2 = source.verifyEntries();
        if (e2.isErr()) return e2;
        const e3 = source.verifyExtensions();
        if (e3.isErr()) return e3;

        let new_tree: Tree? = null;
        if (source.tree_ext != null) {
            new_tree = source.tree_ext.?.clone(alloc) catch {
                return IndexError.fail(IndexErrorKind.OutOfMemory, "Failed to clone TREE cache");
            };
        }
        let new_untr: UntrackedCache? = null;
        if (source.untracked_ext != null) {
            new_untr = source.untracked_ext.?.clone(alloc) catch {
                if (new_tree != null) {
                    let t = new_tree.?;
                    t.deinit(alloc);
                }
                return IndexError.fail(IndexErrorKind.OutOfMemory, "Failed to clone UNTR cache");
            };
        }

        const self_backing = _.path_backing_buf.items;
        const src_backing = source.path_backing_buf.items;
        const src_entries = source.entries_list.items;
        let old_idx: usize = 0;

        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            const path = _.entries_list.items[i].pathIn(self_backing);
            _.entries_list.items[i].flags.remove(Flags.FSMONITOR_VALID);

            while (old_idx < src_entries.len && compareBytes(src_entries[old_idx].pathIn(src_backing), path) == Ordering.Less) {
                invalidateCaches(alloc, src_entries[old_idx].pathIn(src_backing), &new_tree, &new_untr);
                old_idx += 1;
            }

            let matched_old: Entry? = null;
            if (old_idx < src_entries.len && sliceEql(src_entries[old_idx].pathIn(src_backing), path)) {
                matched_old = src_entries[old_idx];
                old_idx += 1;
            }

            if (matched_old != null) {
                const old = matched_old.?;
                const cur = _.entries_list.items[i];
                const reuse_mask = Flags.REMOVE.bitOr(Flags.INTENT_TO_ADD);
                if (cur.stage() == Stage.Unconflicted
                    && old.stage() == Stage.Unconflicted
                    && cur.mode.eql(old.mode)
                    && cur.id.eql(old.id)
                    && !old.flags.intersects(reuse_mask)
                    && !cur.flags.intersects(reuse_mask))
                {
                    _.entries_list.items[i].stat = old.stat;
                    const keep_flags = Flags.ASSUME_VALID.bitOr(Flags.SKIP_WORKTREE).bitOr(Flags.UPTODATE);
                    _.entries_list.items[i].flags.insert(old.flags.bitAnd(keep_flags));
                    if (_.entries_list.items[i].flags.contains(Flags.SKIP_WORKTREE)) {
                        _.entries_list.items[i].flags.insert(Flags.EXTENDED);
                    }
                    if (_.entries_list.items[i].stat.isRacy(source.timestamp, StatOptions.default())) {
                        _.entries_list.items[i].stat.size = 0;
                        _.entries_list.items[i].flags.remove(Flags.UPTODATE);
                    }
                } else {
                    invalidateCaches(alloc, path, &new_tree, &new_untr);
                }
            } else {
                invalidateCaches(alloc, path, &new_tree, &new_untr);
            }
            i += 1;
        }

        while (old_idx < src_entries.len) {
            invalidateCaches(alloc, src_entries[old_idx].pathIn(src_backing), &new_tree, &new_untr);
            old_idx += 1;
        }

        // Replace extensions cleanly.
        if (_.tree_ext != null) {
            let old_t = _.tree_ext.?;
            old_t.deinit(alloc);
        }
        if (_.untracked_ext != null) {
            let old_u = _.untracked_ext.?;
            old_u.deinit(alloc);
        }
        if (_.link_ext != null) {
            let old_l = _.link_ext.?;
            old_l.deinit(alloc);
            _.link_ext = null;
        }
        if (_.resolve_undo_ext != null) {
            let old_r = _.resolve_undo_ext.?;
            old_r.deinit(alloc);
            _.resolve_undo_ext = null;
        }
        if (_.fs_monitor_ext != null) {
            let old_f = _.fs_monitor_ext.?;
            old_f.deinit(alloc);
            _.fs_monitor_ext = null;
        }

        _.timestamp = source.timestamp;
        _.version = source.version;
        _.tree_ext = new_tree;
        _.untracked_ext = new_untr;
        _.offset_table_at_decode_time = false;
        _.end_of_index_at_decode_time = false;
        return IndexError.ok();
    }

    // -----------------------------------------------------------------------
    // Verification
    // -----------------------------------------------------------------------

    /// Verify that all entries are strictly ordered by `(path, stage)`.
    pub fn verifyEntries(): IndexError {
        const items = _.entries_list.items;
        const backing = _.path_backing_buf.items;
        let i: usize = 1;
        while (i < items.len) {
            if (items[i - 1].cmpIn(items[i], backing) != Ordering.Less) {
                return IndexError.fail(
                    IndexErrorKind.EntryOrderViolation,
                    "Index entries are not strictly sorted by (path, stage)",
                );
            }
            i += 1;
        }
        return IndexError.ok();
    }

    /// Verify cached extensions structurally (without object database lookups).
    pub fn verifyExtensions(): IndexError {
        if (_.tree_ext != null) {
            const t = _.tree_ext.?;
            const e1 = t.verify();
            if (e1.isErr()) return e1;
            const e2 = t.verifyEntriesCount(_.entries_list.items.len);
            if (e2.isErr()) return e2;
        }
        return IndexError.ok();
    }

    /// Verify cached extensions both structurally and against an object store lookup callback.
    pub fn verifyExtensionsWithLookup(ctx: *anyopaque, lookup: TreeLookupFn): IndexError {
        if (_.tree_ext != null) {
            const t = _.tree_ext.?;
            const e1 = t.verifyWithLookup(ctx, lookup);
            if (e1.isErr()) return e1;
            const e2 = t.verifyEntriesCount(_.entries_list.items.len);
            if (e2.isErr()) return e2;
        }
        return IndexError.ok();
    }

    /// Format all entries into `out` for debugging.
    pub fn formatDebug(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        const backing = _.path_backing_buf.items;
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            try _.entries_list.items[i].formatDebug(alloc, out, backing);
            try out.append(alloc, '\n');
            i += 1;
        }
    }
}

struct EntrySortCtx {
    backing: []const u8,
}

fn entryLessThan(ctx: EntrySortCtx, a: Entry, b: Entry): bool {
    return a.cmpIn(b, ctx.backing) == Ordering.Less;
}

fn invalidateCaches(
    alloc: std.mem.Allocator,
    path: []const u8,
    tree: *(Tree?),
    untracked: *(UntrackedCache?),
) {
    if (tree.* != null) {
        tree.*.?.invalidatePath(alloc, path);
    }
    if (untracked.* != null) {
        untracked.*.?.invalidatePath(alloc, path);
    }
}

fn collectTreeEntriesRecursive(
    alloc: std.mem.Allocator,
    ctx: *anyopaque,
    lookup: TreeLookupFn,
    tree_id: ObjectId,
    prefix: *std.ArrayList(u8),
    state: *State,
): IndexError {
    const raw_opt = lookup(ctx, tree_id);
    if (raw_opt == null) {
        return IndexError.fail(IndexErrorKind.NotFound, "Tree object not found in object store");
    }
    let cursor = raw_opt.?;
    while (cursor.len > 0) {
        const te_opt = nextRawTreeEntry(cursor, tree_id.kind());
        if (te_opt == null) {
            return IndexError.fail(IndexErrorKind.CorruptEntry, "Failed to decode tree entry");
        }
        const te = te_opt.?;
        cursor = te.rest;
        if (!isValidPathComponent(te.filename)) {
            return IndexError.fail(IndexErrorKind.InvalidPath, "Invalid path component in tree");
        }

        const saved_len = prefix.items.len;
        if (saved_len > 0) {
            prefix.append(alloc, '/') catch {
                return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory building path");
            };
        }
        prefix.appendSlice(alloc, te.filename) catch {
            return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory building path");
        };

        if (te.mode == 0o040000) {
            const sub_err = collectTreeEntriesRecursive(alloc, ctx, lookup, te.oid, prefix, state);
            if (sub_err.isErr()) return sub_err;
        } else {
            const mode = EntryMode.fromTreeModeRaw(te.mode) ?? EntryMode.FILE;
            state.dangerouslyPushEntry(alloc, Stat.default(), te.oid, Flags.empty(), mode, prefix.items) catch {
                return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory pushing tree entry");
            };
        }
        prefix.items.len = saved_len;
    }
    return IndexError.ok();
}
