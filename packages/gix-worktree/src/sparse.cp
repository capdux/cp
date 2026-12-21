// Sparse-checkout pattern loading, cone-mode optimization, and index entry filtering.
// Mirrors crates.io/gix-worktree/src/sparse.rs.

const std = @import("std");
import { exists, isDirectory, readFileSync } from "cap:fs";
import { Glob } from "cap:glob";

/// Case-sensitivity mode for sparse-checkout, ignore, and attribute pattern matching.
pub enum Case: u8 {
    sensitive,
    fold,
}

/// Bitmask flags on a Git index entry (matching `gix_index::entry::Flags`).
pub const FLAG_SKIP_WORKTREE: u32 = 1 << 14;
pub const FLAG_EXTENDED: u32 = 1 << 15;

/// Lightweight index entry descriptor for sparse-checkout pattern application.
pub struct SparseIndexEntry {
    path: []const u8,
    is_dir_or_gitlink: bool,
    flags: u32,

    pub fn isSkipped(): bool {
        return (_.flags & FLAG_SKIP_WORKTREE) != 0;
    }
}

/// Read `info/sparse-checkout` from a worktree's private `git_dir`.
/// Returns `null` if the file does not exist; an empty file returns an empty slice.
pub fn readSparsePatterns(alloc: std.mem.Allocator, git_dir: []const u8): !([]u8)? {
    const path = try std.fmt.allocPrint(alloc, "{s}/info/sparse-checkout", .{git_dir});
    defer { unsafe { alloc.free(path); } }
    if (!exists(path) || isDirectory(path)) return null;
    const raw = readFileSync(path);
    return try unsafe { alloc.dupe(u8, raw) };
}

/// Parsed sparse-checkout / gitignore-style pattern line.
pub struct SparsePattern {
    raw: []u8,
    negative: bool,
    dir_only: bool,
    anchored: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.raw); }
    }

    pub fn isNegative(): bool {
        return _.negative;
    }

    /// Match a repository-relative path (no leading slash) against this pattern.
    pub fn matches(alloc: std.mem.Allocator, path: []const u8, is_dir: bool, case_mode: Case): !bool {
        if (_.dir_only && !is_dir) return false;
        let cmp_path = path;
        let cmp_pat = _.raw;
        let folded_path: ([]u8)? = null;
        let folded_pat: ([]u8)? = null;
        defer {
            if (fp := folded_path) unsafe { alloc.free(fp); }
            if (fp2 := folded_pat) unsafe { alloc.free(fp2); }
        }

        if (case_mode == Case.fold) {
            folded_path = try allocAsciiLower(alloc, path);
            folded_pat = try allocAsciiLower(alloc, _.raw);
            cmp_path = folded_path.?;
            cmp_pat = folded_pat.?;
        }

        if (_.anchored) {
            if (Glob.match(cmp_pat, cmp_path)) return true;
            if (_.dir_only && std.mem.eql(u8, cmp_pat, cmp_path)) return true;
            return false;
        }

        // Unanchored pattern matches either full path or any basename/suffix.
        if (Glob.match(cmp_pat, cmp_path)) return true;
        if (slash := std.mem.lastIndexOfScalar(u8, cmp_path, '/')) {
            if (Glob.match(cmp_pat, cmp_path[slash + 1 ..])) return true;
        }
        return false;
    }
}

/// Helper: allocate ASCII-lowercased copy of `input`.
pub fn allocAsciiLower(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, input.len) };
    let i: usize = 0;
    while (i < input.len) {
        out[i] = std.ascii.toLower(input[i]);
        i += 1;
    }
    return out;
}

/// Parse a `sparse-checkout` pattern buffer into a list of `SparsePattern` entries.
pub fn parseSparsePatterns(alloc: std.mem.Allocator, patterns_bytes: []const u8): !std.ArrayListUnmanaged(SparsePattern) {
    let list = std.ArrayListUnmanaged(SparsePattern).empty;
    errdefer {
        for (*p of list.items) p.deinit(alloc);
        list.deinit(alloc);
    }

    let it = std.mem.splitScalar(u8, patterns_bytes, '\n');
    while (raw_line := it.next()) {
        let line = raw_line;
        if (line.len > 0 && line[line.len - 1] == '\r') line = line[0 .. line.len - 1];
        // Trim unescaped trailing spaces
        while (line.len > 0 && line[line.len - 1] == ' ') {
            if (line.len >= 2 && line[line.len - 2] == '\\') break;
            line = line[0 .. line.len - 1];
        }
        if (line.len == 0 || line[0] == '#') continue;

        let negative = false;
        if (line[0] == '!') {
            negative = true;
            line = line[1..];
        }
        if (line.len == 0) continue;

        let dir_only = false;
        if (line[line.len - 1] == '/') {
            dir_only = true;
            line = line[0 .. line.len - 1];
        }
        let anchored = false;
        if (line.len > 0 && line[0] == '/') {
            anchored = true;
            line = line[1..];
        } else if (std.mem.indexOfScalar(u8, line, '/') != null) {
            anchored = true;
        }

        try list.append(alloc, SparsePattern {
            raw: try unsafe { alloc.dupe(u8, line) },
            negative: negative,
            dir_only: dir_only,
            anchored: anchored,
        });
    }
    return list;
}

/// Return the parent directory of a slash-separated Git path, or `""` for root-level entries.
pub fn parentPath(path: []const u8): []const u8 {
    if (pos := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[0..pos];
    }
    return "";
}

/// Cumulative cone-matching state passed from a directory to its children.
pub enum ConeDecision: u8 {
    /// Recursively includes this path and its entire subtree.
    recursive,
    /// Includes immediate entries while requiring deeper subdirectories to be selected separately.
    parent,
    /// Included as an immediate entry of a parent, but its directory contents are unselected.
    unselected,
    /// Pruned by an unselected ancestor.
    excluded,
}

/// Compiled cone-mode directory sets for O(depth) sparse-checkout matching.
pub struct Cone {
    alloc: std.mem.Allocator,
    full: bool,
    parents: std.StringHashMapUnmanaged(u8),
    recursive: std.StringHashMapUnmanaged(u8),

    pub fn deinit(*_) {
        let it1 = _.parents.keyIterator();
        while (k := it1.next()) unsafe { _.alloc.free(k.*); }
        _.parents.deinit(_.alloc);
        let it2 = _.recursive.keyIterator();
        while (k := it2.next()) unsafe { _.alloc.free(k.*); }
        _.recursive.deinit(_.alloc);
    }

    /// Attempt to build a `Cone` from parsed sparse patterns.
    /// Returns `null` if the patterns are not valid Git cone-mode patterns (caller falls back to general matching).
    pub static fn fromPatterns(alloc: std.mem.Allocator, patterns: []const SparsePattern, case_mode: Case): !Cone? {
        if (patterns.len == 0) return null;

        let cone = Cone {
            alloc: alloc,
            full: false,
            parents: std.StringHashMapUnmanaged(u8).empty,
            recursive: std.StringHashMapUnmanaged(u8).empty,
        };
        errdefer cone.deinit();

        // Standard Git cone-mode prefix:
        //   /*
        //   !/*/
        // followed by pairs or single recursive directory rules `/dir/` (and optionally `/dir/*` + `!/dir/*/`).
        let saw_root_include = false;
        let saw_root_exclude_dirs = false;

        for (pat of patterns) {
            if (std.mem.eql(u8, pat.raw, "*") && pat.anchored && !pat.negative && !pat.dir_only) {
                saw_root_include = true;
                continue;
            }
            if (std.mem.eql(u8, pat.raw, "*") && pat.anchored && pat.negative && pat.dir_only) {
                saw_root_exclude_dirs = true;
                continue;
            }
            if (!pat.anchored) {
                cone.deinit();
                return null;
            }

            if (pat.dir_only && !pat.negative && std.mem.indexOfAny(u8, pat.raw, "*?[") == null) {
                const key = if (case_mode == Case.fold) try allocAsciiLower(alloc, pat.raw) else try unsafe { alloc.dupe(u8, pat.raw) };
                if (!cone.recursive.contains(key)) {
                    try cone.recursive.put(alloc, key, 1);
                } else {
                    unsafe { alloc.free(key); }
                }
                // Register all ancestor directories in `parents`.
                let cur = parentPath(pat.raw);
                while (cur.len > 0) {
                    const pkey = if (case_mode == Case.fold) try allocAsciiLower(alloc, cur) else try unsafe { alloc.dupe(u8, cur) };
                    if (!cone.parents.contains(pkey)) {
                        try cone.parents.put(alloc, pkey, 1);
                    } else {
                        unsafe { alloc.free(pkey); }
                    }
                    cur = parentPath(cur);
                }
                continue;
            }

            // Parent directory cone pair: `/a/b/*` + `!/a/b/*/`
            if (std.mem.endsWith(u8, pat.raw, "/*") && pat.raw.len > 2) {
                const dir_part = pat.raw[0 .. pat.raw.len - 2];
                if (std.mem.indexOfAny(u8, dir_part, "*?[") != null) {
                    cone.deinit();
                    return null;
                }
                const pkey = if (case_mode == Case.fold) try allocAsciiLower(alloc, dir_part) else try unsafe { alloc.dupe(u8, dir_part) };
                if (!cone.parents.contains(pkey)) {
                    try cone.parents.put(alloc, pkey, 1);
                } else {
                    unsafe { alloc.free(pkey); }
                }
                continue;
            }

            // Unrecognized pattern -> not valid cone mode; fall back to full pattern search.
            cone.deinit();
            return null;
        }

        if (!saw_root_include) {
            cone.deinit();
            return null;
        }
        if (!saw_root_exclude_dirs) {
            cone.full = true;
        }
        return cone;
    }

    /// Evaluate the cone decision for `path` given its immediate parent's `ConeDecision`.
    pub fn decide(path: []const u8, parent: ConeDecision): ConeDecision {
        return switch (parent) {
            .recursive => ConeDecision.recursive,
            .excluded => ConeDecision.excluded,
            .parent => blk: {
                if (_.recursive.contains(path)) break :blk ConeDecision.recursive;
                if (_.parents.contains(path)) break :blk ConeDecision.parent;
                break :blk ConeDecision.unselected;
            },
            .unselected => ConeDecision.excluded,
        };
    }
}

/// Evaluate the last matching pattern in `patterns` for `(path, is_dir)`.
/// Returns `true` if included, `false` if excluded, `null` if no pattern matched.
fn matchPatternsLast(
    alloc: std.mem.Allocator,
    patterns: []const SparsePattern,
    path: []const u8,
    is_dir: bool,
    case_mode: Case,
): !bool? {
    let i: usize = patterns.len;
    while (i > 0) {
        i -= 1;
        if (try patterns[i].matches(alloc, path, is_dir, case_mode)) {
            return !patterns[i].isNegative();
        }
    }
    return null;
}

/// Evaluate whether `path` is included in non-cone mode by checking `path` and its ancestors.
fn matchGeneralWithAncestors(
    alloc: std.mem.Allocator,
    patterns: []const SparsePattern,
    path: []const u8,
    is_dir: bool,
    case_mode: Case,
): !bool {
    if (direct := try matchPatternsLast(alloc, patterns, path, is_dir, case_mode)) {
        return direct;
    }
    let cur = parentPath(path);
    while (cur.len > 0) {
        if (anc := try matchPatternsLast(alloc, patterns, cur, true, case_mode)) {
            return anc;
        }
        cur = parentPath(cur);
    }
    return false;
}

/// Evaluate cone-mode inclusion for `path` by walking its ancestors from root down.
fn evalConePath(alloc: std.mem.Allocator, cone: *const Cone, raw_path: []const u8, case_mode: Case): !bool {
    let path = raw_path;
    let folded: ([]u8)? = null;
    defer if (f := folded) unsafe { alloc.free(f); }
    if (case_mode == Case.fold) {
        folded = try allocAsciiLower(alloc, raw_path);
        path = folded.?;
    }

    let state = ConeDecision.parent;
    let i: usize = 0;
    while (i < path.len) {
        if (path[i] == '/') {
            state = cone.decide(path[0..i], state);
            if (state == ConeDecision.recursive) return true;
            if (state == ConeDecision.excluded) return false;
        }
        i += 1;
    }
    const final_dec = cone.decide(path, state);
    return final_dec != ConeDecision.excluded;
}

/// Mark entries excluded by `patterns_bytes` with `FLAG_SKIP_WORKTREE | FLAG_EXTENDED`.
///
/// If `cone_mode` is true and the patterns are valid cone-mode patterns, uses O(depth) cone matching;
/// otherwise falls back to general gitignore-style sparse pattern matching.
pub fn applySparsePatterns(
    alloc: std.mem.Allocator,
    entries: *std.ArrayListUnmanaged(SparseIndexEntry),
    patterns_bytes: []const u8,
    cone_mode: bool,
    case_mode: Case,
): !void {
    let patterns = try parseSparsePatterns(alloc, patterns_bytes);
    defer {
        for (*p of patterns.items) p.deinit(alloc);
        patterns.deinit(alloc);
    }

    let cone_opt: Cone? = if (cone_mode) try Cone.fromPatterns(alloc, patterns.items, case_mode) else null;
    defer if (cone_opt != null) cone_opt.?.deinit();

    if (cone_opt != null && cone_opt.?.full) return;

    for (*entry of entries.items) {
        const included = if (cone_opt != null)
            try evalConePath(alloc, &cone_opt.?, entry.path, case_mode)
        else
            try matchGeneralWithAncestors(alloc, patterns.items, entry.path, entry.is_dir_or_gitlink, case_mode);

        if (!included) {
            entry.flags |= FLAG_SKIP_WORKTREE | FLAG_EXTENDED;
        }
    }
}
