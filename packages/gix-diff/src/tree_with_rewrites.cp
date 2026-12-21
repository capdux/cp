// High-level tree diff with rename/copy tracking and directory rename detection
// (`tree_with_rewrites/mod.rs`, `change.rs`, `directories.rs`, `function.rs`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { EntryMode } from "gix-object";
import { ObjectFinder, DepthFirstState, Recorder as TraverseRecorder, depthfirst } from "gix-traverse";
import {
    Rewrites,
    RewriteOutcome,
    CopySource,
    Similarity,
    pathDirname,
} from "./similarity.cp";
import {
    TreeLocationMode,
    TreeChangeKind,
    TreeDiffState,
    TreeDiffOptions,
    TreeDiffRecorder,
    diffTrees,
} from "./tree_diff.cp";
import {
    TrackedKind,
    EmittedChangeKind,
    EmittedChange,
    RewritesTracker,
} from "./rewrites_tracker.cp";

/// Options for `diffTreesWithRewrites`.
pub struct TreeWithRewritesOptions {
    pub location: TreeLocationMode?,
    pub rewrites: Rewrites?,
    pub detect_directory_renames: bool,

    pub static fn defaultValue(): TreeWithRewritesOptions {
        return TreeWithRewritesOptions {
            location: TreeLocationMode.Path,
            rewrites: Rewrites.defaultValue(),
            detect_directory_renames: false,
        };
    }
}

/// A detected directory rename (`old_dir -> new_dir`) inferred from file rename counts.
pub struct DirectoryRename {
    pub source_dir: []u8,
    pub dest_dir: []u8,
    pub file_count: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.source_dir); }
        unsafe { alloc.free(_.dest_dir); }
    }
}

/// Map of detected directory renames (`tree_with_rewrites/directories.rs`).
pub struct DirectoryRenameMap {
    pub entries: std.ArrayList(DirectoryRename),

    pub static fn init(): DirectoryRenameMap {
        return DirectoryRenameMap {
            entries: std.ArrayList(DirectoryRename).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    /// Looks up the inferred destination directory for `source_dir`, if any.
    pub fn findDestination(source_dir: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.source_dir, source_dir)) {
                return e.dest_dir;
            }
        }
        return null;
    }

    /// Infers directory renames from a slice of `EmittedChange`s: if all/majority
    /// renamed files from `src_dir` moved to a single `dst_dir` (`src_dir != dst_dir`),
    /// records `src_dir -> dst_dir`.
    pub static fn computeFromChanges(
        alloc: std.mem.Allocator,
        changes: []const EmittedChange,
    ): !DirectoryRenameMap {
        let map = DirectoryRenameMap.init();
        errdefer map.deinit(alloc);

        // Count (src_dir, dst_dir) pairs across non-copy renames.
        for (ch of changes) {
            if (ch.kind != EmittedChangeKind.Rewrite || ch.copy) continue;
            const src_path = ch.source_location orelse continue;
            const sdir = pathDirname(src_path);
            const ddir = pathDirname(ch.location);
            if (sdir.len == 0 || ddir.len == 0) continue;
            if (std.mem.eql(u8, sdir, ddir)) continue;

            let found = false;
            for (i of 0..map.entries.items.len) {
                if (std.mem.eql(u8, map.entries.items[i].source_dir, sdir) &&
                    std.mem.eql(u8, map.entries.items[i].dest_dir, ddir))
                {
                    map.entries.items[i].file_count += 1;
                    found = true;
                    break;
                }
            }
            if (!found) {
                const sd = try unsafe { alloc.dupe(u8, sdir) };
                errdefer { unsafe { alloc.free(sd); } }
                const dd = try unsafe { alloc.dupe(u8, ddir) };
                errdefer { unsafe { alloc.free(dd); } }
                try map.entries.append(alloc, DirectoryRename {
                    source_dir: sd,
                    dest_dir: dd,
                    file_count: 1,
                });
            }
        }

        return map;
    }
}

/// Complete output of `diffTreesWithRewrites`.
pub struct TreeWithRewritesOutcome {
    pub changes: std.ArrayList(EmittedChange),
    pub rewrite_outcome: RewriteOutcome?,
    pub directory_renames: DirectoryRenameMap,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.changes.items.len) {
            _.changes.items[i].deinit(alloc);
        }
        _.changes.deinit(alloc);
        _.directory_renames.deinit(alloc);
    }

    /// Counts how many changes match a given `EmittedChangeKind`.
    pub fn countKind(k: EmittedChangeKind): usize {
        let n: usize = 0;
        for (ch of _.changes.items) {
            if (ch.kind == k) n += 1;
        }
        return n;
    }
}

/// Diffs two Git trees (`lhs_tree` -> `rhs_tree`) with optional Git rename/copy tracking
/// and directory rename inference.
pub fn diffTreesWithRewrites(
    alloc: std.mem.Allocator,
    lhs_tree: ObjectId?,
    rhs_tree: ObjectId?,
    finder: ObjectFinder,
    opts: TreeWithRewritesOptions,
): !TreeWithRewritesOutcome {
    let diff_state = TreeDiffState.init();
    defer diff_state.deinit(alloc);
    let rec = TreeDiffRecorder.init();
    defer rec.deinit(alloc);
    rec.trackLocation(opts.location);

    try diffTrees(alloc, lhs_tree, rhs_tree, &diff_state, finder, TreeDiffOptions.defaultValue(), &rec);

    let out_changes = std.ArrayList(EmittedChange).empty;
    errdefer {
        for (i of 0..out_changes.items.len) {
            out_changes.items[i].deinit(alloc);
        }
        out_changes.deinit(alloc);
    }

    if (rw_opts := opts.rewrites) {
        let tracker = RewritesTracker.init(rw_opts);
        defer tracker.deinit(alloc);

        for (ch of rec.records.items) {
            const tk: TrackedKind = switch (ch.kind) {
                TreeChangeKind.Addition => TrackedKind.Addition,
                TreeChangeKind.Deletion => TrackedKind.Deletion,
                TreeChangeKind.Modification => TrackedKind.Modification,
            };
            try tracker.pushItem(
                alloc,
                ch.path,
                ch.entry_mode,
                ch.oid,
                ch.previous_entry_mode,
                ch.previous_oid,
                tk,
            );
        }

        // If copy detection over all sources is requested, traverse the full LHS tree and register
        // unmodified files as `TrackedKind.SourceOnly`.
        if (copies := rw_opts.copies) {
            if (copies.source == CopySource.FromSetOfModifiedFilesAndAllSources) {
                if (lhs_id := lhs_tree) {
                    if (!lhs_id.isNull()) {
                        let df_rec = TraverseRecorder.init();
                        defer df_rec.deinit(alloc);
                        let df_state = DepthFirstState.init();
                        defer df_state.deinit(alloc);
                        try depthfirst(alloc, lhs_id, &df_state, finder, df_rec.asVisit());

                        for (entry of df_rec.records.items) {
                            if (!entry.mode.isBlobOrSymLink()) continue;
                            // Skip paths already present in the raw diff.
                            let already_tracked = false;
                            for (ch of rec.records.items) {
                                if (std.mem.eql(u8, ch.path, entry.filepath)) {
                                    already_tracked = true;
                                    break;
                                }
                            }
                            if (!already_tracked) {
                                try tracker.pushItem(
                                    alloc,
                                    entry.filepath,
                                    entry.mode,
                                    entry.oid,
                                    null,
                                    null,
                                    TrackedKind.SourceOnly,
                                );
                            }
                        }
                    }
                }
            }
        }

        const rw_outcome = try tracker.emit(alloc, finder, &out_changes);
        const dir_map = if (opts.detect_directory_renames)
            try DirectoryRenameMap.computeFromChanges(alloc, out_changes.items)
        else
            DirectoryRenameMap.init();

        return TreeWithRewritesOutcome {
            changes: out_changes,
            rewrite_outcome: rw_outcome,
            directory_renames: dir_map,
        };
    }

    // No rewrite tracking requested: emit raw changes directly.
    for (ch of rec.records.items) {
        const ek: EmittedChangeKind = switch (ch.kind) {
            TreeChangeKind.Addition => EmittedChangeKind.Addition,
            TreeChangeKind.Deletion => EmittedChangeKind.Deletion,
            TreeChangeKind.Modification => EmittedChangeKind.Modification,
        };
        try out_changes.append(alloc, EmittedChange {
            kind: ek,
            location: try unsafe { alloc.dupe(u8, ch.path) },
            entry_mode: ch.entry_mode,
            id: ch.oid,
            source_location: null,
            source_entry_mode: ch.previous_entry_mode,
            source_id: ch.previous_oid,
            copy: false,
            similarity: null,
        });
    }

    return TreeWithRewritesOutcome {
        changes: out_changes,
        rewrite_outcome: null,
        directory_renames: DirectoryRenameMap.init(),
    };
}
