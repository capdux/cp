// Rename and copy tracking engine (`rewrites/tracker.rs`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { EntryMode } from "gix-object";
import { ObjectFinder } from "gix-traverse";
import {
    MAX_SIMILARITY_SCORE,
    Similarity,
    CopySource,
    Copies,
    Rewrites,
    RewriteOutcome,
    Signature,
    sizeAllowsSimilarity,
    pathBasename,
} from "./similarity.cp";
import { isBinaryData } from "./blob_unified.cp";

/// Classification of a raw change fed into `RewritesTracker`.
pub enum TrackedKind {
    Addition,
    Deletion,
    Modification,
    /// Unmodified source file registered only when `CopySource.FromSetOfModifiedFilesAndAllSources` is active.
    SourceOnly,
}

/// An item tracked by `RewritesTracker`.
pub struct TrackedItem {
    pub path: []u8,
    pub mode: EntryMode,
    pub id: ObjectId,
    pub previous_mode: EntryMode?,
    pub previous_id: ObjectId?,
    pub kind: TrackedKind,
    pub emitted: bool,
    pub sig_loaded: bool,
    pub blob_size: usize,
    pub sig: Signature?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        if (s := _.sig) {
            let owned = s;
            owned.deinit(alloc);
            _.sig = null;
        }
    }

    /// Loads this item's blob from `finder` and caches its `Signature`.
    pub fn ensureSignature(*_, alloc: std.mem.Allocator, finder: ObjectFinder, use_previous_id: bool): !void {
        if (_.sig_loaded) return;
        _.sig_loaded = true;
        const target_id = if (use_previous_id) (_.previous_id orelse _.id) else _.id;
        if (target_id.isNull()) {
            _.blob_size = 0;
            return;
        }
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        const found = finder.find(target_id.asOid(), &buf, alloc) orelse {
            _.blob_size = 0;
            return;
        };
        * = found;
        _.blob_size = buf.items.len;
        const is_bin = isBinaryData(buf.items);
        _.sig = try Signature.init(alloc, buf.items, is_bin);
    }
}

/// Kind of emitted change after rename/copy resolution.
pub enum EmittedChangeKind {
    Addition,
    Deletion,
    Modification,
    Rewrite,
}

/// Resolved change emitted by `RewritesTracker.emit`.
pub struct EmittedChange {
    pub kind: EmittedChangeKind,
    /// Destination path (or deleted path for `Deletion`).
    pub location: []u8,
    pub entry_mode: EntryMode,
    pub id: ObjectId,
    /// Source path (for `Rewrite`), or `null` otherwise.
    pub source_location: ([]u8)?,
    pub source_entry_mode: EntryMode?,
    pub source_id: ObjectId?,
    /// `true` if this rewrite is a copy rather than a rename.
    pub copy: bool,
    /// Similarity score (`MAX_SIMILARITY_SCORE` for exact matches).
    pub similarity: Similarity?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.location); }
        if (sl := _.source_location) {
            unsafe { alloc.free(sl); }
        }
    }
}

/// Candidate fuzzy match pair `(src_idx, dst_idx, score)`.
struct FuzzyPair {
    pub src_idx: usize,
    pub dst_idx: usize,
    pub score: u16,
    pub same_basename: bool,
}

fn compareFuzzyPairDesc(a: FuzzyPair, b: FuzzyPair): bool {
    if (a.score != b.score) return a.score > b.score;
    if (a.same_basename != b.same_basename) return a.same_basename;
    if (a.src_idx != b.src_idx) return a.src_idx < b.src_idx;
    return a.dst_idx < b.dst_idx;
}

fn sortFuzzyPairsDesc(items: []FuzzyPair) {
    if (items.len <= 1) return;
    let gap = items.len / 2;
    while (gap > 0) {
        let i = gap;
        while (i < items.len) {
            const key = items[i];
            let j = i;
            while (j >= gap && compareFuzzyPairDesc(key, items[j - gap])) {
                items[j] = items[j - gap];
                j -= gap;
            }
            items[j] = key;
            i += 1;
        }
        gap /= 2;
    }
}

/// Multi-pass Git rename and copy tracker (`gix_diff::rewrites::Tracker`).
pub struct RewritesTracker {
    pub items: std.ArrayList(TrackedItem),
    pub rewrites: Rewrites,

    pub static fn init(rewrites: Rewrites): RewritesTracker {
        return RewritesTracker {
            items: std.ArrayList(TrackedItem).empty,
            rewrites: rewrites,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(alloc);
        }
        _.items.clearRetainingCapacity();
    }

    /// Registers a raw change (addition, deletion, modification, or unmodified source).
    pub fn pushItem(
        *_,
        alloc: std.mem.Allocator,
        path: []const u8,
        mode: EntryMode,
        id: ObjectId,
        previous_mode: EntryMode?,
        previous_id: ObjectId?,
        kind: TrackedKind,
    ): !void {
        const dup = try unsafe { alloc.dupe(u8, path) };
        errdefer { unsafe { alloc.free(dup); } }
        try _.items.append(alloc, TrackedItem {
            path: dup,
            mode: mode,
            id: id,
            previous_mode: previous_mode,
            previous_id: previous_id,
            kind: kind,
            emitted: false,
            sig_loaded: false,
            blob_size: 0,
            sig: null,
        });
    }

    /// Resolves renames and optional copies, appending all resolved `EmittedChange`s to `out`
    /// and returning `RewriteOutcome` statistics.
    pub fn emit(
        *_,
        alloc: std.mem.Allocator,
        finder: ObjectFinder?,
        out: *std.ArrayList(EmittedChange),
    ): !RewriteOutcome {
        let outcome = RewriteOutcome.init(_.rewrites);

        // Collect indices of deletions (rename sources) and additions (rename/copy destinations).
        let del_indices = std.ArrayList(usize).empty;
        defer del_indices.deinit(alloc);
        let add_indices = std.ArrayList(usize).empty;
        defer add_indices.deinit(alloc);

        let idx: usize = 0;
        while (idx < _.items.items.len) {
            const it = _.items.items[idx];
            if (it.mode.isBlobOrSymLink()) {
                switch (it.kind) {
                    TrackedKind.Deletion => try del_indices.append(alloc, idx),
                    TrackedKind.Addition => try add_indices.append(alloc, idx),
                    else => {},
                }
            }
            idx += 1;
        }

        // Track which deletions have already been consumed by a rename.
        let del_used = try unsafe { alloc.alloc(bool, _.items.items.len) };
        defer { unsafe { alloc.free(del_used); } }
        @memset(del_used, false);

        let add_matched = try unsafe { alloc.alloc(bool, _.items.items.len) };
        defer { unsafe { alloc.free(add_matched); } }
        @memset(add_matched, false);

        // === PASS 1: Exact OID rename matching (100% identity) ===
        for (ai of add_indices.items) {
            if (add_matched[ai]) continue;
            const add_item = _.items.items[ai];
            const add_base = pathBasename(add_item.path);

            let best_di: usize? = null;
            let best_same_base = false;
            for (di of del_indices.items) {
                if (del_used[di]) continue;
                const del_item = _.items.items[di];
                if (!del_item.id.eql(add_item.id)) continue;

                // Skip empty blobs unless track_empty is enabled.
                if (!_.rewrites.track_empty && del_item.id.isEmptyBlob()) continue;

                const same_base = std.mem.eql(u8, pathBasename(del_item.path), add_base);
                if (best_di == null || (same_base && !best_same_base)) {
                    best_di = di;
                    best_same_base = same_base;
                }
            }

            if (di := best_di) {
                del_used[di] = true;
                add_matched[ai] = true;
                _.items.items[di].emitted = true;
                _.items.items[ai].emitted = true;
                try _.emitRewrite(alloc, di, ai, false, Similarity.exact(), out);
            }
        }

        // === PASS 2 & 3: Fuzzy similarity rename matching ===
        if (_.rewrites.percentage != null) {
            if (odb := finder) {
                const threshold = _.rewrites.thresholdScore();
                let rem_dels = std.ArrayList(usize).empty;
                defer rem_dels.deinit(alloc);
                let rem_adds = std.ArrayList(usize).empty;
                defer rem_adds.deinit(alloc);

                for (di of del_indices.items) {
                    if (!del_used[di]) try rem_dels.append(alloc, di);
                }
                for (ai of add_indices.items) {
                    if (!add_matched[ai]) try rem_adds.append(alloc, ai);
                }

                // Pass 2: Unique basename fuzzy matching (runs even when limit is exceeded)
                try _.matchUniqueBasenameRenames(
                    alloc,
                    odb,
                    rem_dels.items,
                    rem_adds.items,
                    threshold,
                    del_used,
                    add_matched,
                    &outcome,
                    out,
                );

                // Pass 3: Exhaustive similarity matrix bounded by `rewrites.limit`
                let rem_dels2 = std.ArrayList(usize).empty;
                defer rem_dels2.deinit(alloc);
                let rem_adds2 = std.ArrayList(usize).empty;
                defer rem_adds2.deinit(alloc);
                for (di of rem_dels.items) {
                    if (!del_used[di]) try rem_dels2.append(alloc, di);
                }
                for (ai of rem_adds.items) {
                    if (!add_matched[ai]) try rem_adds2.append(alloc, ai);
                }

                const permutations = rem_dels2.items.len * rem_adds2.items.len;
                const max_perms = if (_.rewrites.limit == 0) std.math.maxInt(usize) else _.rewrites.limit * _.rewrites.limit;
                if (permutations > 0) {
                    if (permutations > max_perms) {
                        outcome.num_similarity_checks_skipped_for_rename_tracking_due_to_limit = permutations;
                    } else {
                        try _.matchExhaustiveRenames(
                            alloc,
                            odb,
                            rem_dels2.items,
                            rem_adds2.items,
                            threshold,
                            del_used,
                            add_matched,
                            &outcome,
                            out,
                        );
                    }
                }
            }
        }

        // === PASS 4: Optional copy detection ===
        if (copies_cfg := _.rewrites.copies) {
            try _.detectCopies(
                alloc,
                finder,
                copies_cfg,
                add_indices.items,
                add_matched,
                &outcome,
                out,
            );
        }

        // === Emit all remaining unmatched changes ===
        for (i of 0.._.items.items.len) {
            const it = _.items.items[i];
            if (it.emitted) continue;
            switch (it.kind) {
                TrackedKind.Addition => {
                    try out.append(alloc, EmittedChange {
                        kind: EmittedChangeKind.Addition,
                        location: try unsafe { alloc.dupe(u8, it.path) },
                        entry_mode: it.mode,
                        id: it.id,
                        source_location: null,
                        source_entry_mode: null,
                        source_id: null,
                        copy: false,
                        similarity: null,
                    });
                },
                TrackedKind.Deletion => {
                    try out.append(alloc, EmittedChange {
                        kind: EmittedChangeKind.Deletion,
                        location: try unsafe { alloc.dupe(u8, it.path) },
                        entry_mode: it.mode,
                        id: it.id,
                        source_location: null,
                        source_entry_mode: null,
                        source_id: null,
                        copy: false,
                        similarity: null,
                    });
                },
                TrackedKind.Modification => {
                    try out.append(alloc, EmittedChange {
                        kind: EmittedChangeKind.Modification,
                        location: try unsafe { alloc.dupe(u8, it.path) },
                        entry_mode: it.mode,
                        id: it.id,
                        source_location: null,
                        source_entry_mode: it.previous_mode,
                        source_id: it.previous_id,
                        copy: false,
                        similarity: null,
                    });
                },
                TrackedKind.SourceOnly => {},
            }
        }

        return outcome;
    }

    fn emitRewrite(
        *_,
        alloc: std.mem.Allocator,
        src_idx: usize,
        dst_idx: usize,
        is_copy: bool,
        sim: Similarity,
        out: *std.ArrayList(EmittedChange),
    ): !void {
        const src = _.items.items[src_idx];
        const dst = _.items.items[dst_idx];
        const src_id = if (src.kind == TrackedKind.Modification) (src.previous_id orelse src.id) else src.id;
        const src_mode = if (src.kind == TrackedKind.Modification) (src.previous_mode orelse src.mode) else src.mode;

        const loc = try unsafe { alloc.dupe(u8, dst.path) };
        errdefer { unsafe { alloc.free(loc); } }
        const src_loc = try unsafe { alloc.dupe(u8, src.path) };
        errdefer { unsafe { alloc.free(src_loc); } }

        try out.append(alloc, EmittedChange {
            kind: EmittedChangeKind.Rewrite,
            location: loc,
            entry_mode: dst.mode,
            id: dst.id,
            source_location: src_loc,
            source_entry_mode: src_mode,
            source_id: src_id,
            copy: is_copy,
            similarity: sim,
        });
    }

    fn matchUniqueBasenameRenames(
        *_,
        alloc: std.mem.Allocator,
        finder: ObjectFinder,
        rem_dels: []const usize,
        rem_adds: []const usize,
        threshold: u16,
        del_used: []bool,
        add_matched: []bool,
        outcome: *RewriteOutcome,
        out: *std.ArrayList(EmittedChange),
    ): !void {
        for (ai of rem_adds) {
            if (add_matched[ai]) continue;
            const base = pathBasename(_.items.items[ai].path);
            // Find if there is a unique remaining deletion with the exact same basename.
            let unique_di: usize? = null;
            let count: usize = 0;
            for (di of rem_dels) {
                if (del_used[di]) continue;
                if (std.mem.eql(u8, pathBasename(_.items.items[di].path), base)) {
                    unique_di = di;
                    count += 1;
                    if (count > 1) break;
                }
            }
            if (count != 1) continue;
            const di = unique_di.?;

            try _.items.items[di].ensureSignature(alloc, finder, false);
            try _.items.items[ai].ensureSignature(alloc, finder, false);
            const s_del = _.items.items[di].sig orelse continue;
            const s_add = _.items.items[ai].sig orelse continue;
            if (!_.rewrites.track_empty && (s_del.size() == 0 || s_add.size() == 0)) continue;
            if (!sizeAllowsSimilarity(s_del.size(), s_add.size(), threshold)) continue;

            outcome.num_similarity_checks += 1;
            const score = s_del.similarity(&s_add);
            if (score >= threshold) {
                del_used[di] = true;
                add_matched[ai] = true;
                _.items.items[di].emitted = true;
                _.items.items[ai].emitted = true;
                try _.emitRewrite(alloc, di, ai, false, Similarity { raw: score }, out);
            }
        }
    }

    fn matchExhaustiveRenames(
        *_,
        alloc: std.mem.Allocator,
        finder: ObjectFinder,
        rem_dels: []const usize,
        rem_adds: []const usize,
        threshold: u16,
        del_used: []bool,
        add_matched: []bool,
        outcome: *RewriteOutcome,
        out: *std.ArrayList(EmittedChange),
    ): !void {
        for (di of rem_dels) {
            try _.items.items[di].ensureSignature(alloc, finder, false);
        }
        for (ai of rem_adds) {
            try _.items.items[ai].ensureSignature(alloc, finder, false);
        }

        let candidates = std.ArrayList(FuzzyPair).empty;
        defer candidates.deinit(alloc);

        for (di of rem_dels) {
            const s_del = _.items.items[di].sig orelse continue;
            if (!_.rewrites.track_empty && s_del.size() == 0) continue;
            const del_base = pathBasename(_.items.items[di].path);

            for (ai of rem_adds) {
                const s_add = _.items.items[ai].sig orelse continue;
                if (!_.rewrites.track_empty && s_add.size() == 0) continue;
                if (!sizeAllowsSimilarity(s_del.size(), s_add.size(), threshold)) continue;

                outcome.num_similarity_checks += 1;
                const score = s_del.similarity(&s_add);
                if (score >= threshold) {
                    try candidates.append(alloc, FuzzyPair {
                        src_idx: di,
                        dst_idx: ai,
                        score: score,
                        same_basename: std.mem.eql(u8, del_base, pathBasename(_.items.items[ai].path)),
                    });
                }
            }
        }

        sortFuzzyPairsDesc(candidates.items);

        for (pair of candidates.items) {
            if (del_used[pair.src_idx] || add_matched[pair.dst_idx]) continue;
            del_used[pair.src_idx] = true;
            add_matched[pair.dst_idx] = true;
            _.items.items[pair.src_idx].emitted = true;
            _.items.items[pair.dst_idx].emitted = true;
            try _.emitRewrite(alloc, pair.src_idx, pair.dst_idx, false, Similarity { raw: pair.score }, out);
        }
    }

    fn detectCopies(
        *_,
        alloc: std.mem.Allocator,
        finder: ObjectFinder?,
        copies_cfg: Copies,
        add_indices: []const usize,
        add_matched: []bool,
        outcome: *RewriteOutcome,
        out: *std.ArrayList(EmittedChange),
    ): !void {
        // Build candidate copy source list.
        let sources = std.ArrayList(usize).empty;
        defer sources.deinit(alloc);
        let si_idx: usize = 0;
        while (si_idx < _.items.items.len) {
            const it = _.items.items[si_idx];
            if (it.mode.isBlobOrSymLink()) {
                switch (it.kind) {
                    TrackedKind.Deletion, TrackedKind.Modification => try sources.append(alloc, si_idx),
                    TrackedKind.SourceOnly => {
                        if (copies_cfg.source == CopySource.FromSetOfModifiedFilesAndAllSources) {
                            try sources.append(alloc, si_idx);
                        }
                    },
                    TrackedKind.Addition => {},
                }
            }
            si_idx += 1;
        }

        // Exact OID copy pass
        for (ai of add_indices) {
            if (add_matched[ai]) continue;
            const add_item = _.items.items[ai];
            if (!_.rewrites.track_empty && add_item.id.isEmptyBlob()) continue;

            for (si of sources.items) {
                const src_item = _.items.items[si];
                const src_id = if (src_item.kind == TrackedKind.Modification) (src_item.previous_id orelse src_item.id) else src_item.id;
                if (src_id.eql(add_item.id)) {
                    add_matched[ai] = true;
                    _.items.items[ai].emitted = true;
                    try _.emitRewrite(alloc, si, ai, true, Similarity.exact(), out);
                    break;
                }
            }
        }

        // Fuzzy copy pass
        if (copies_cfg.percentage != null) {
            if (odb := finder) {
                const threshold = copies_cfg.thresholdScore();
                let rem_adds = std.ArrayList(usize).empty;
                defer rem_adds.deinit(alloc);
                for (ai of add_indices) {
                    if (!add_matched[ai]) try rem_adds.append(alloc, ai);
                }
                const perms = sources.items.len * rem_adds.items.len;
                const max_perms = if (_.rewrites.limit == 0) std.math.maxInt(usize) else _.rewrites.limit * _.rewrites.limit;
                if (perms > max_perms) {
                    outcome.num_similarity_checks_skipped_for_copy_tracking_due_to_limit = perms;
                    return;
                }

                for (si of sources.items) {
                    const use_prev = _.items.items[si].kind == TrackedKind.Modification;
                    try _.items.items[si].ensureSignature(alloc, odb, use_prev);
                }
                for (ai of rem_adds.items) {
                    try _.items.items[ai].ensureSignature(alloc, odb, false);
                }

                for (ai of rem_adds.items) {
                    const s_add = _.items.items[ai].sig orelse continue;
                    if (!_.rewrites.track_empty && s_add.size() == 0) continue;

                    let best_si: usize? = null;
                    let best_score: u16 = 0;
                    for (si of sources.items) {
                        const s_src = _.items.items[si].sig orelse continue;
                        if (!_.rewrites.track_empty && s_src.size() == 0) continue;
                        if (!sizeAllowsSimilarity(s_src.size(), s_add.size(), threshold)) continue;

                        outcome.num_similarity_checks += 1;
                        const score = s_src.similarity(&s_add);
                        if (score >= threshold && score > best_score) {
                            best_score = score;
                            best_si = si;
                        }
                    }

                    if (si := best_si) {
                        add_matched[ai] = true;
                        _.items.items[ai].emitted = true;
                        try _.emitRewrite(alloc, si, ai, true, Similarity { raw: best_score }, out);
                    }
                }
            }
        }
    }
}
