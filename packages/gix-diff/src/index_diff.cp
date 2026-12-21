// Git index-to-index diff with optional rename/copy detection (`index/mod.rs`, `index/change.rs`, `index/function.rs`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { EntryMode } from "gix-object";
import { ObjectFinder } from "gix-traverse";
import { eqIgnoreCase } from "cap:ascii";
import { Rewrites, RewriteOutcome, CopySource } from "./similarity.cp";
import {
    TrackedKind,
    EmittedChangeKind,
    EmittedChange,
    RewritesTracker,
} from "./rewrites_tracker.cp";

/// Entry flags matching Git index stage / skip-worktree bits.
pub const INDEX_FLAG_SKIP_WORKTREE: u32 = 1 << 0;
pub const INDEX_FLAG_INTENT_TO_ADD: u32 = 1 << 1;

/// A single entry in a Git index snapshot (`gix_index::Entry` projection).
pub struct IndexEntry {
    pub path: []u8,
    pub id: ObjectId,
    pub mode: EntryMode,
    pub stat_size: u32,
    pub stage: u8,
    pub flags: u32,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
    }

    pub fn isIntentToAdd(): bool {
        return (_.flags & INDEX_FLAG_INTENT_TO_ADD) != 0;
    }

    pub fn isSkipWorktree(): bool {
        return (_.flags & INDEX_FLAG_SKIP_WORKTREE) != 0;
    }
}

/// Sorted collection of Git index entries.
pub struct IndexState {
    pub entries: std.ArrayList(IndexEntry),

    pub static fn init(): IndexState {
        return IndexState {
            entries: std.ArrayList(IndexEntry).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    /// Appends an entry (call `sort()` if entries are not already in ascending byte order).
    pub fn addEntry(
        *_,
        alloc: std.mem.Allocator,
        path: []const u8,
        id: ObjectId,
        mode: EntryMode,
        stat_size: u32,
    ): !void {
        const dup = try unsafe { alloc.dupe(u8, path) };
        errdefer { unsafe { alloc.free(dup); } }
        try _.entries.append(alloc, IndexEntry {
            path: dup,
            id: id,
            mode: mode,
            stat_size: stat_size,
            stage: 0,
            flags: 0,
        });
    }

    /// Sorts entries lexicographically by `(path, stage)` matching Git's index order.
    pub fn sort(*_) {
        let items = _.entries.items;
        if (items.len <= 1) return;
        let gap = items.len / 2;
        while (gap > 0) {
            let i = gap;
            while (i < items.len) {
                const key = items[i];
                let j = i;
                while (j >= gap && compareIndexEntry(items[j - gap], key) > 0) {
                    items[j] = items[j - gap];
                    j -= gap;
                }
                items[j] = key;
                i += 1;
            }
            gap /= 2;
        }
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

fn compareBytesLex(a: []const u8, b: []const u8): i8 {
    const n = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < n) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
        i += 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn compareIndexEntry(a: IndexEntry, b: IndexEntry): i8 {
    const c = compareBytesLex(a.path, b.path);
    if (c != 0) return c;
    if (a.stage < b.stage) return -1;
    if (a.stage > b.stage) return 1;
    return 0;
}

/// Options controlling `diffIndices`.
pub struct IndexDiffOptions {
    pub rewrites: Rewrites?,
    pub ignore_submodules: bool,
    pub path_prefix_filter: ([]const u8)?,

    pub static fn defaultValue(): IndexDiffOptions {
        return IndexDiffOptions {
            rewrites: null,
            ignore_submodules: false,
            path_prefix_filter: null,
        };
    }
}

/// Output of `diffIndices`.
pub struct IndexDiffOutcome {
    pub changes: std.ArrayList(EmittedChange),
    pub rewrite_outcome: RewriteOutcome?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.changes.items.len) {
            _.changes.items[i].deinit(alloc);
        }
        _.changes.deinit(alloc);
    }

    pub fn countKind(k: EmittedChangeKind): usize {
        let n: usize = 0;
        for (ch of _.changes.items) {
            if (ch.kind == k) n += 1;
        }
        return n;
    }
}

fn matchesPrefixFilter(path: []const u8, prefix_opt: ([]const u8)?): bool {
    const pfx = prefix_opt orelse return true;
    if (pfx.len == 0) return true;
    if (!std.mem.startsWith(u8, path, pfx)) return false;
    return path.len == pfx.len || path[pfx.len] == '/' || pfx[pfx.len - 1] == '/';
}

/// Computes the O(N + M) sorted merge-walk diff between two Git indices (`lhs` -> `rhs`),
/// optionally performing rename/copy tracking via `RewritesTracker`.
pub fn diffIndices(
    alloc: std.mem.Allocator,
    lhs: *const IndexState,
    rhs: *const IndexState,
    finder: ObjectFinder?,
    opts: IndexDiffOptions,
): !IndexDiffOutcome {
    let out_changes = std.ArrayList(EmittedChange).empty;
    errdefer {
        for (i of 0..out_changes.items.len) {
            out_changes.items[i].deinit(alloc);
        }
        out_changes.deinit(alloc);
    }

    const use_tracker = opts.rewrites != null;
    let tracker = RewritesTracker.init(opts.rewrites orelse Rewrites.defaultValue());
    defer tracker.deinit(alloc);

    const track_all_sources = if (rw := opts.rewrites)
        (if (cp := rw.copies) cp.source == CopySource.FromSetOfModifiedFilesAndAllSources else false)
    else
        false;

    const l_items = lhs.entries.items;
    const r_items = rhs.entries.items;
    let li: usize = 0;
    let ri: usize = 0;

    while (li < l_items.len || ri < r_items.len) {
        // Skip stage > 0 (merge conflict stages) and optionally submodules or non-matching prefixes.
        while (li < l_items.len && (l_items[li].stage != 0 ||
            (opts.ignore_submodules && l_items[li].mode.isCommit()) ||
            !matchesPrefixFilter(l_items[li].path, opts.path_prefix_filter)))
        {
            li += 1;
        }
        while (ri < r_items.len && (r_items[ri].stage != 0 ||
            (opts.ignore_submodules && r_items[ri].mode.isCommit()) ||
            !matchesPrefixFilter(r_items[ri].path, opts.path_prefix_filter)))
        {
            ri += 1;
        }
        if (li >= l_items.len && ri >= r_items.len) break;

        if (li < l_items.len && ri < r_items.len) {
            const le = l_items[li];
            const re = r_items[ri];
            const cmp = compareBytesLex(le.path, re.path);
            if (cmp < 0) {
                if (use_tracker) {
                    try tracker.pushItem(alloc, le.path, le.mode, le.id, null, null, TrackedKind.Deletion);
                } else {
                    try out_changes.append(alloc, EmittedChange {
                        kind: EmittedChangeKind.Deletion,
                        location: try unsafe { alloc.dupe(u8, le.path) },
                        entry_mode: le.mode,
                        id: le.id,
                        source_location: null,
                        source_entry_mode: null,
                        source_id: null,
                        copy: false,
                        similarity: null,
                    });
                }
                li += 1;
            } else if (cmp > 0) {
                if (use_tracker) {
                    try tracker.pushItem(alloc, re.path, re.mode, re.id, null, null, TrackedKind.Addition);
                } else {
                    try out_changes.append(alloc, EmittedChange {
                        kind: EmittedChangeKind.Addition,
                        location: try unsafe { alloc.dupe(u8, re.path) },
                        entry_mode: re.mode,
                        id: re.id,
                        source_location: null,
                        source_entry_mode: null,
                        source_id: null,
                        copy: false,
                        similarity: null,
                    });
                }
                ri += 1;
            } else {
                // Same path in both indices
                if (!le.id.eql(re.id) || le.mode.raw != re.mode.raw) {
                    if (use_tracker) {
                        try tracker.pushItem(alloc, re.path, re.mode, re.id, le.mode, le.id, TrackedKind.Modification);
                    } else {
                        try out_changes.append(alloc, EmittedChange {
                            kind: EmittedChangeKind.Modification,
                            location: try unsafe { alloc.dupe(u8, re.path) },
                            entry_mode: re.mode,
                            id: re.id,
                            source_location: null,
                            source_entry_mode: le.mode,
                            source_id: le.id,
                            copy: false,
                            similarity: null,
                        });
                    }
                } else if (track_all_sources) {
                    try tracker.pushItem(alloc, le.path, le.mode, le.id, null, null, TrackedKind.SourceOnly);
                }
                li += 1;
                ri += 1;
            }
        } else if (li < l_items.len) {
            const le = l_items[li];
            if (use_tracker) {
                try tracker.pushItem(alloc, le.path, le.mode, le.id, null, null, TrackedKind.Deletion);
            } else {
                try out_changes.append(alloc, EmittedChange {
                    kind: EmittedChangeKind.Deletion,
                    location: try unsafe { alloc.dupe(u8, le.path) },
                    entry_mode: le.mode,
                    id: le.id,
                    source_location: null,
                    source_entry_mode: null,
                    source_id: null,
                    copy: false,
                    similarity: null,
                });
            }
            li += 1;
        } else {
            const re = r_items[ri];
            if (use_tracker) {
                try tracker.pushItem(alloc, re.path, re.mode, re.id, null, null, TrackedKind.Addition);
            } else {
                try out_changes.append(alloc, EmittedChange {
                    kind: EmittedChangeKind.Addition,
                    location: try unsafe { alloc.dupe(u8, re.path) },
                    entry_mode: re.mode,
                    id: re.id,
                    source_location: null,
                    source_entry_mode: null,
                    source_id: null,
                    copy: false,
                    similarity: null,
                });
            }
            ri += 1;
        }
    }

    if (use_tracker) {
        const rw_out = try tracker.emit(alloc, finder, &out_changes);
        return IndexDiffOutcome {
            changes: out_changes,
            rewrite_outcome: rw_out,
        };
    }

    return IndexDiffOutcome {
        changes: out_changes,
        rewrite_outcome: null,
    };
}
