// High-level change inspection, filtering, summaries, diff inversion, and index application
// (`tree_with_rewrites/change.rs`, `index/change.rs`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { EntryMode } from "gix-object";
import { Similarity } from "./similarity.cp";
import { EmittedChangeKind, EmittedChange } from "./rewrites_tracker.cp";
import { IndexState } from "./index_diff.cp";

/// Predicates and accessors for inspecting an `EmittedChange`.
pub fn changeIsAddition(ch: *const EmittedChange): bool {
    return ch.kind == EmittedChangeKind.Addition;
}

pub fn changeIsDeletion(ch: *const EmittedChange): bool {
    return ch.kind == EmittedChangeKind.Deletion;
}

pub fn changeIsModification(ch: *const EmittedChange): bool {
    return ch.kind == EmittedChangeKind.Modification;
}

pub fn changeIsRename(ch: *const EmittedChange): bool {
    return ch.kind == EmittedChangeKind.Rewrite && !ch.copy;
}

pub fn changeIsCopy(ch: *const EmittedChange): bool {
    return ch.kind == EmittedChangeKind.Rewrite && ch.copy;
}

pub fn changeIsModeChange(ch: *const EmittedChange): bool {
    if (sm := ch.source_entry_mode) {
        return sm.raw != ch.entry_mode.raw;
    }
    return false;
}

pub fn changeIsContentChange(ch: *const EmittedChange): bool {
    if (ch.kind == EmittedChangeKind.Addition || ch.kind == EmittedChangeKind.Deletion) return true;
    if (sid := ch.source_id) {
        return !sid.eql(ch.id);
    }
    return true;
}

pub fn changeSimilarityPercent(ch: *const EmittedChange): u8? {
    if (s := ch.similarity) {
        return s.percentage();
    }
    return null;
}

/// Clones a single `EmittedChange` with newly allocated path strings.
pub fn cloneEmittedChange(alloc: std.mem.Allocator, ch: *const EmittedChange): !EmittedChange {
    const loc = try unsafe { alloc.dupe(u8, ch.location) };
    errdefer { unsafe { alloc.free(loc); } }
    let src_loc: ([]u8)? = null;
    if (sl := ch.source_location) {
        src_loc = try unsafe { alloc.dupe(u8, sl) };
    }
    return EmittedChange {
        kind: ch.kind,
        location: loc,
        entry_mode: ch.entry_mode,
        id: ch.id,
        source_location: src_loc,
        source_entry_mode: ch.source_entry_mode,
        source_id: ch.source_id,
        copy: ch.copy,
        similarity: ch.similarity,
    };
}

/// Aggregate counts across a set of resolved diff changes.
pub struct DiffChangeSummary {
    pub total: usize,
    pub additions: usize,
    pub deletions: usize,
    pub modifications: usize,
    pub renames: usize,
    pub copies: usize,
    pub mode_changes: usize,

    pub static fn fromChanges(changes: []const EmittedChange): DiffChangeSummary {
        let s = DiffChangeSummary {
            total: changes.len,
            additions: 0,
            deletions: 0,
            modifications: 0,
            renames: 0,
            copies: 0,
            mode_changes: 0,
        };
        for (ch of changes) {
            switch (ch.kind) {
                EmittedChangeKind.Addition => s.additions += 1,
                EmittedChangeKind.Deletion => s.deletions += 1,
                EmittedChangeKind.Modification => s.modifications += 1,
                EmittedChangeKind.Rewrite => {
                    if (ch.copy) {
                        s.copies += 1;
                    } else {
                        s.renames += 1;
                    }
                },
            }
            if (changeIsModeChange(&ch)) {
                s.mode_changes += 1;
            }
        }
        return s;
    }

    pub fn isEmpty(): bool {
        return _.total == 0;
    }
}

/// Criteria for filtering `EmittedChange` lists (`git diff --diff-filter=...`).
pub struct ChangeFilter {
    pub include_additions: bool,
    pub include_deletions: bool,
    pub include_modifications: bool,
    pub include_renames: bool,
    pub include_copies: bool,
    pub path_prefix: ([]const u8)?,
    pub path_suffix: ([]const u8)?,
    pub min_similarity_pct: u8?,

    pub static fn acceptAll(): ChangeFilter {
        return ChangeFilter {
            include_additions: true,
            include_deletions: true,
            include_modifications: true,
            include_renames: true,
            include_copies: true,
            path_prefix: null,
            path_suffix: null,
            min_similarity_pct: null,
        };
    }

    /// Parses a Git `--diff-filter` string (e.g. `"ADM"`, `"RC"`, `"ad"` for exclusions).
    pub static fn fromGitSpec(spec: []const u8): ChangeFilter {
        let has_upper = false;
        for (c of spec) {
            if (c >= 'A' && c <= 'Z') {
                has_upper = true;
                break;
            }
        }
        let f = if (has_upper)
            ChangeFilter {
                include_additions: false,
                include_deletions: false,
                include_modifications: false,
                include_renames: false,
                include_copies: false,
                path_prefix: null,
                path_suffix: null,
                min_similarity_pct: null,
            }
        else
            ChangeFilter.acceptAll();

        for (c of spec) {
            switch (c) {
                'A' => f.include_additions = true,
                'D' => f.include_deletions = true,
                'M' => f.include_modifications = true,
                'R' => f.include_renames = true,
                'C' => f.include_copies = true,
                'a' => f.include_additions = false,
                'd' => f.include_deletions = false,
                'm' => f.include_modifications = false,
                'r' => f.include_renames = false,
                'c' => f.include_copies = false,
                else => {},
            }
        }
        return f;
    }

    pub fn matches(ch: *const EmittedChange): bool {
        const kind_ok = switch (ch.kind) {
            EmittedChangeKind.Addition => _.include_additions,
            EmittedChangeKind.Deletion => _.include_deletions,
            EmittedChangeKind.Modification => _.include_modifications,
            EmittedChangeKind.Rewrite => if (ch.copy) _.include_copies else _.include_renames,
        };
        if (!kind_ok) return false;

        if (pfx := _.path_prefix) {
            if (!std.mem.startsWith(u8, ch.location, pfx)) return false;
        }
        if (sfx := _.path_suffix) {
            if (!std.mem.endsWith(u8, ch.location, sfx)) return false;
        }
        if (min_pct := _.min_similarity_pct) {
            if (ch.kind == EmittedChangeKind.Rewrite) {
                const actual = changeSimilarityPercent(ch) orelse 0;
                if (actual < min_pct) return false;
            }
        }
        return true;
    }
}

/// Filters `changes` using `filter`, returning a newly allocated list of cloned matching changes.
pub fn filterChanges(
    alloc: std.mem.Allocator,
    changes: []const EmittedChange,
    filter: ChangeFilter,
): !std.ArrayList(EmittedChange) {
    let out = std.ArrayList(EmittedChange).empty;
    errdefer {
        for (i of 0..out.items.len) {
            out.items[i].deinit(alloc);
        }
        out.deinit(alloc);
    }
    for (ch of changes) {
        if (filter.matches(&ch)) {
            try out.append(alloc, try cloneEmittedChange(alloc, &ch));
        }
    }
    return out;
}

/// Inverts a diff (`A -> B` becomes `B -> A`):
/// - `Addition` <-> `Deletion`
/// - `Modification` swaps `source_id`/`id` and `source_entry_mode`/`entry_mode`
/// - `Rename` swaps source and destination
/// - `Copy` becomes `Deletion` of the copied destination
pub fn invertChanges(
    alloc: std.mem.Allocator,
    changes: []const EmittedChange,
): !std.ArrayList(EmittedChange) {
    let out = std.ArrayList(EmittedChange).empty;
    errdefer {
        for (i of 0..out.items.len) {
            out.items[i].deinit(alloc);
        }
        out.deinit(alloc);
    }

    for (ch of changes) {
        switch (ch.kind) {
            EmittedChangeKind.Addition => {
                try out.append(alloc, EmittedChange {
                    kind: EmittedChangeKind.Deletion,
                    location: try unsafe { alloc.dupe(u8, ch.location) },
                    entry_mode: ch.entry_mode,
                    id: ch.id,
                    source_location: null,
                    source_entry_mode: null,
                    source_id: null,
                    copy: false,
                    similarity: null,
                });
            },
            EmittedChangeKind.Deletion => {
                try out.append(alloc, EmittedChange {
                    kind: EmittedChangeKind.Addition,
                    location: try unsafe { alloc.dupe(u8, ch.location) },
                    entry_mode: ch.entry_mode,
                    id: ch.id,
                    source_location: null,
                    source_entry_mode: null,
                    source_id: null,
                    copy: false,
                    similarity: null,
                });
            },
            EmittedChangeKind.Modification => {
                try out.append(alloc, EmittedChange {
                    kind: EmittedChangeKind.Modification,
                    location: try unsafe { alloc.dupe(u8, ch.location) },
                    entry_mode: ch.source_entry_mode orelse ch.entry_mode,
                    id: ch.source_id orelse ch.id,
                    source_location: null,
                    source_entry_mode: ch.entry_mode,
                    source_id: ch.id,
                    copy: false,
                    similarity: null,
                });
            },
            EmittedChangeKind.Rewrite => {
                if (ch.copy) {
                    try out.append(alloc, EmittedChange {
                        kind: EmittedChangeKind.Deletion,
                        location: try unsafe { alloc.dupe(u8, ch.location) },
                        entry_mode: ch.entry_mode,
                        id: ch.id,
                        source_location: null,
                        source_entry_mode: null,
                        source_id: null,
                        copy: false,
                        similarity: null,
                    });
                } else {
                    const orig_src = ch.source_location orelse ch.location;
                    const new_loc = try unsafe { alloc.dupe(u8, orig_src) };
                    errdefer { unsafe { alloc.free(new_loc); } }
                    const new_src = try unsafe { alloc.dupe(u8, ch.location) };
                    errdefer { unsafe { alloc.free(new_src); } }
                    try out.append(alloc, EmittedChange {
                        kind: EmittedChangeKind.Rewrite,
                        location: new_loc,
                        entry_mode: ch.source_entry_mode orelse ch.entry_mode,
                        id: ch.source_id orelse ch.id,
                        source_location: new_src,
                        source_entry_mode: ch.entry_mode,
                        source_id: ch.id,
                        copy: false,
                        similarity: ch.similarity,
                    });
                }
            },
        }
    }
    return out;
}

/// Applies a slice of resolved `EmittedChange`s to `base` index, returning a new sorted `IndexState`.
pub fn applyChangesToIndex(
    alloc: std.mem.Allocator,
    base: *const IndexState,
    changes: []const EmittedChange,
): !IndexState {
    let out = IndexState.init();
    errdefer out.deinit(alloc);

    // Copy surviving base entries (excluding deleted paths and non-copy rename sources).
    for (entry of base.entries.items) {
        let removed = false;
        let replaced = false;
        for (ch of changes) {
            if (ch.kind == EmittedChangeKind.Deletion && std.mem.eql(u8, ch.location, entry.path)) {
                removed = true;
                break;
            }
            if (ch.kind == EmittedChangeKind.Rewrite && !ch.copy) {
                if (sl := ch.source_location) {
                    if (std.mem.eql(u8, sl, entry.path)) {
                        removed = true;
                        break;
                    }
                }
            }
            if ((ch.kind == EmittedChangeKind.Modification || ch.kind == EmittedChangeKind.Addition || ch.kind == EmittedChangeKind.Rewrite) &&
                std.mem.eql(u8, ch.location, entry.path))
            {
                replaced = true;
            }
        }
        if (!removed && !replaced) {
            try out.addEntry(alloc, entry.path, entry.id, entry.mode, entry.stat_size);
        }
    }

    // Add all additions, modifications, and rewrite destinations.
    for (ch of changes) {
        switch (ch.kind) {
            EmittedChangeKind.Addition, EmittedChangeKind.Modification, EmittedChangeKind.Rewrite => {
                try out.addEntry(alloc, ch.location, ch.id, ch.entry_mode, 0);
            },
            EmittedChangeKind.Deletion => {},
        }
    }

    out.sort();
    return out;
}

/// Sorts `EmittedChange`s lexicographically by destination `location`.
pub fn sortChangesByLocation(changes: []EmittedChange) {
    if (changes.len <= 1) return;
    let gap = changes.len / 2;
    while (gap > 0) {
        let i = gap;
        while (i < changes.len) {
            const key = changes[i];
            let j = i;
            while (j >= gap && std.mem.order(u8, changes[j - gap].location, key.location) == .gt) {
                changes[j] = changes[j - gap];
                j -= gap;
            }
            changes[j] = key;
            i += 1;
        }
        gap /= 2;
    }
}
