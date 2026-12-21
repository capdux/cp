// Source: crates.io/globwalk@0.9.1 (https://github.com/gilnaa/globwalk, MIT) | Upstream LOC: 478 -> CP LOC: 522 (109.2%)

//! # globwalk — Recursively find files in a directory using gitignore-style globs.
//! Pure CP 1:1 port of `crates.io/globwalk@0.9.1`, composing `packages/globset`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { GlobOverride, GlobSetOptions, OVERRIDE_NONE, OVERRIDE_WHITELIST, OVERRIDE_IGNORE } from "../../globset/src/index.cp";

fn getIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

/// Possible file type filters, mirroring `globwalk::FileType` bitflags.
/// Constants can be OR'd to filter for several types at a time.
pub struct FileType {
    pub bits: u32,

    pub const FILE: FileType = FileType { bits: 0b001 };
    pub const DIR: FileType = FileType { bits: 0b010 };
    pub const SYMLINK: FileType = FileType { bits: 0b100 };

    pub static fn empty(): FileType { return FileType { bits: 0 }; }
    pub static fn all(): FileType { return FileType { bits: 0b111 }; }
    pub static fn fromBits(raw: u32): FileType { return FileType { bits: raw & 0b111 }; }
    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: FileType): bool { return (_.bits & other.bits) == other.bits; }
    pub fn unionWith(other: FileType): FileType { return FileType { bits: _.bits | other.bits }; }
    pub fn intersection(other: FileType): FileType { return FileType { bits: _.bits & other.bits }; }
    pub fn isFile(): bool { return (_.bits & 0b001) != 0; }
    pub fn isDir(): bool { return (_.bits & 0b010) != 0; }
    pub fn isSymlink(): bool { return (_.bits & 0b100) != 0; }
    pub fn eql(other: FileType): bool { return _.bits == other.bits; }
}

/// A directory entry yielded by `GlobWalker`, mirroring `walkdir::DirEntry`.
pub struct DirEntry {
    pub full_path: []u8,
    pub rel_path: []u8,
    pub depth_val: usize,
    pub ftype: FileType,

    /// Full path to this entry (rooted at the walker's base directory).
    pub fn path(): []const u8 {
        return _.full_path;
    }

    /// Path relative to the walker's base directory (using `/` separators).
    pub fn relPath(): []const u8 {
        return _.rel_path;
    }

    /// Final path component (file or directory name).
    pub fn fileName(): []const u8 {
        if (idx := std.mem.lastIndexOfScalar(u8, _.full_path, '/')) {
            return _.full_path[idx + 1 ..];
        }
        return _.full_path;
    }

    /// Depth relative to the base directory (`0` = base, `1` = direct child).
    pub fn depth(): usize {
        return _.depth_val;
    }

    /// File type of this entry.
    pub fn fileType(): FileType {
        return _.ftype;
    }

    /// Releases owned path buffers.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.full_path); }
        unsafe { alloc.free(_.rel_path); }
    }
}

/// Comparator callback for `GlobWalkerBuilder.sortBy`.
/// Return `< 0` if `a < b`, `0` if equal, `> 0` if `a > b`.
pub type SortCompareFn = *const fn (*const DirEntry, *const DirEntry) i32;

/// Normalizes a single glob pattern matching upstream `globwalk::normalize_pattern`.
/// A lone `"*"` is rewritten to `"/*"` so it matches only direct children rather than
/// recursing into every subdirectory.
fn normalizePattern(pattern: []const u8): []const u8 {
    if (std.mem.eql(u8, pattern, "*")) {
        return "/*";
    }
    return pattern;
}

/// Splits a relative pattern or path, normalizing leading `./` or `/`.
fn stripLeadingSlash(p: []const u8): []const u8 {
    if (p.len > 0 and p[0] == '/') {
        return p[1..];
    }
    return p;
}

/// Returns `true` if `s` contains glob meta characters (`*`, `{`, `}`).
fn hasGlobMeta(s: []const u8): bool {
    for (i of 0..s.len) {
        const c = s[i];
        if (c == '*' or c == '{' or c == '}') {
            return true;
        }
    }
    return false;
}

/// Builder for configuring and constructing a `GlobWalker`.
///
/// Mirrors `globwalk::GlobWalkerBuilder`.
pub struct GlobWalkerBuilder {
    alloc: std.mem.Allocator,
    root: []u8,
    patterns: std.ArrayList([]u8),
    min_depth_val: usize,
    max_depth_val: usize,
    follow_links_val: bool,
    max_open_val: usize,
    sort_cmp: SortCompareFn?,
    contents_first_val: bool,
    case_insensitive_val: bool,
    file_type_val: FileType?,

    /// Construct a new `GlobWalkerBuilder` with a single glob pattern.
    pub static fn new(
        alloc: std.mem.Allocator,
        base: []const u8,
        pattern: []const u8,
    ): !GlobWalkerBuilder {
        const pats: [1][]const u8 = [pattern];
        return GlobWalkerBuilder.fromPatterns(alloc, base, &pats);
    }

    /// Construct a new `GlobWalkerBuilder` from a slice of glob patterns.
    pub static fn fromPatterns(
        alloc: std.mem.Allocator,
        base: []const u8,
        patterns: []const []const u8,
    ): !GlobWalkerBuilder {
        const root_copy = try unsafe { alloc.dupe(u8, base) };
        errdefer { unsafe { alloc.free(root_copy); } }

        let pat_list = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (i of 0..pat_list.items.len) {
                unsafe { alloc.free(pat_list.items[i]); }
            }
            pat_list.deinit();
        }

        for (i of 0..patterns.len) {
            const norm = normalizePattern(patterns[i]);
            const dup = try unsafe { alloc.dupe(u8, norm) };
            try pat_list.push(dup);
        }

        return GlobWalkerBuilder {
            alloc: alloc,
            root: root_copy,
            patterns: pat_list,
            min_depth_val: 0,
            max_depth_val: std.math.maxInt(usize),
            follow_links_val: false,
            max_open_val: 10,
            sort_cmp: null,
            contents_first_val: false,
            case_insensitive_val: false,
            file_type_val: null,
        };
    }

    /// Releases builder resources if `build()` is not called (or after `build()`).
    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.root); }
        for (i of 0.._.patterns.items.len) {
            unsafe { _.alloc.free(_.patterns.items[i]); }
        }
        _.patterns.deinit(_.alloc);
    }

    /// Set the minimum depth of entries yielded by the iterator.
    pub fn minDepth(*_, depth: usize): *GlobWalkerBuilder {
        _.min_depth_val = depth;
        return _;
    }

    /// Set the maximum depth of entries yielded by the iterator.
    pub fn maxDepth(*_, depth: usize): *GlobWalkerBuilder {
        _.max_depth_val = depth;
        return _;
    }

    /// Follow symbolic links (default: `false`).
    pub fn followLinks(*_, yes: bool): *GlobWalkerBuilder {
        _.follow_links_val = yes;
        return _;
    }

    /// Set the maximum number of simultaneously open directory descriptors.
    pub fn maxOpen(*_, n: usize): *GlobWalkerBuilder {
        _.max_open_val = if (n == 0) 1 else n;
        return _;
    }

    /// Set a comparator function for sorting directory entries within each directory.
    pub fn sortBy(*_, cmp: SortCompareFn): *GlobWalkerBuilder {
        _.sort_cmp = cmp;
        return _;
    }

    /// Yield a directory's contents before the directory itself (default: `false`).
    pub fn contentsFirst(*_, yes: bool): *GlobWalkerBuilder {
        _.contents_first_val = yes;
        return _;
    }

    /// Toggle case-insensitive glob matching (default: `false`).
    pub fn caseInsensitive(*_, yes: bool): *GlobWalkerBuilder {
        _.case_insensitive_val = yes;
        return _;
    }

    /// Toggle filtering by `FileType` bitflags.
    pub fn fileType(*_, ft: FileType): *GlobWalkerBuilder {
        _.file_type_val = ft;
        return _;
    }

    /// Finalize and build a `GlobWalker` instance.
    pub fn build(*_): !GlobWalker {
        let opts = GlobSetOptions.defaults();
        opts.case_insensitive = _.case_insensitive_val;

        let ov = GlobOverride.withOptions(opts);
        let owned_rules = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            for (k of 0..owned_rules.items.len) {
                unsafe { _.alloc.free(owned_rules.items[k]); }
            }
            owned_rules.deinit();
        }
        for (i of 0.._.patterns.items.len) {
            const raw_pat = _.patterns.items[i];
            if (raw_pat.len == 0) {
                return error.InvalidGlobPattern;
            }
            // Translate gitignore-style leading '/' and unanchored patterns for GlobOverride.
            const is_neg = raw_pat[0] == '!';
            const body = if (is_neg) raw_pat[1..] else raw_pat;
            if (body.len == 0) {
                return error.InvalidGlobPattern;
            }
            const clean_body = stripLeadingSlash(body);
            const has_slash = std.mem.indexOfScalar(u8, clean_body, '/') != null;
            const anchored = body[0] == '/' or has_slash;

            if (anchored) {
                const rule = if (is_neg)
                    try std.fmt.allocPrint(_.alloc, "!{s}", .{clean_body})
                else
                    try unsafe { _.alloc.dupe(u8, clean_body) };
                errdefer { unsafe { _.alloc.free(rule); } }
                try owned_rules.push(rule);
                if (!ov.add(rule)) {
                    return error.TooManyPatterns;
                }
            } else {
                // Unanchored gitignore pattern matches at any depth (`pat` and `**/pat`).
                const r1 = if (is_neg)
                    try std.fmt.allocPrint(_.alloc, "!{s}", .{clean_body})
                else
                    try unsafe { _.alloc.dupe(u8, clean_body) };
                errdefer { unsafe { _.alloc.free(r1); } }
                try owned_rules.push(r1);
                if (!ov.add(r1)) {
                    return error.TooManyPatterns;
                }
                const r2 = if (is_neg)
                    try std.fmt.allocPrint(_.alloc, "!**/{s}", .{clean_body})
                else
                    try std.fmt.allocPrint(_.alloc, "**/{s}", .{clean_body});
                errdefer { unsafe { _.alloc.free(r2); } }
                try owned_rules.push(r2);
                if (!ov.add(r2)) {
                    return error.TooManyPatterns;
                }
            }
        }

        let walker = GlobWalker {
            alloc: _.alloc,
            root: try unsafe { _.alloc.dupe(u8, _.root) },
            override_rules: ov,
            owned_rules: owned_rules,
            min_depth_val: _.min_depth_val,
            max_depth_val: _.max_depth_val,
            follow_links_val: _.follow_links_val,
            sort_cmp: _.sort_cmp,
            contents_first_val: _.contents_first_val,
            file_type_filter: _.file_type_val,
            entries: std.ArrayList(DirEntry).empty,
            cursor: 0,
        };
        errdefer walker.deinit();

        try walker.scanRoot();
        return walker;
    }
}

/// An iterator which emits glob-matched directory entries.
///
/// Mirrors `globwalk::GlobWalker`.
pub struct GlobWalker {
    alloc: std.mem.Allocator,
    root: []u8,
    override_rules: GlobOverride,
    owned_rules: std.ArrayList([]u8),
    min_depth_val: usize,
    max_depth_val: usize,
    follow_links_val: bool,
    sort_cmp: SortCompareFn?,
    contents_first_val: bool,
    file_type_filter: FileType?,
    entries: std.ArrayList(DirEntry),
    cursor: usize,

    /// Releases all memory owned by this walker and any unconsumed entries.
    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.root); }
        for (k of 0.._.owned_rules.items.len) {
            unsafe { _.alloc.free(_.owned_rules.items[k]); }
        }
        _.owned_rules.deinit(_.alloc);
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    /// Returns the next matching `DirEntry` (borrowed view valid until `deinit`),
    /// or `null` when iteration is complete.
    pub fn next(*_): (*const DirEntry)? {
        if (_.cursor >= _.entries.items.len) {
            return null;
        }
        const ptr = &_.entries.items[_.cursor];
        _.cursor += 1;
        return ptr;
    }

    /// Returns the total number of matched entries discovered.
    pub fn count(): usize {
        return _.entries.items.len;
    }

    /// Resets the iterator cursor back to the beginning.
    pub fn reset(*_) {
        _.cursor = 0;
    }

    fn matchesFileType(ft: FileType): bool {
        if (filter := _.file_type_filter) {
            if (ft.isEmpty()) {
                return false;
            }
            return filter.contains(ft);
        }
        return true;
    }

    fn scanRoot(*_): !void {
        if (_.max_depth_val == 0) {
            return;
        }
        try _.scanDir("", 1);
    }

    fn scanDir(*_, rel_dir: []const u8, cur_depth: usize): !void {
        if (cur_depth > _.max_depth_val) {
            return;
        }

        const io = getIo();
        const trimmed_root = std.mem.trimEnd(u8, _.root, "/");
        const open_path = if (rel_dir.len == 0)
            try unsafe { _.alloc.dupe(u8, _.root) }
        else if (trimmed_root.len == 0)
            try std.fmt.allocPrint(_.alloc, "/{s}", .{rel_dir})
        else
            try std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ trimmed_root, rel_dir });
        defer { unsafe { _.alloc.free(open_path); } }

        let dir = std.Io.Dir.openDir(.cwd(), io, open_path, .{ .iterate = true }) catch return;
        defer dir.close(io);

        let children = std.ArrayList(DirEntry).empty;
        defer {
            for (i of 0..children.items.len) {
                children.items[i].deinit(_.alloc);
            }
            children.deinit(_.alloc);
        }

        let it = dir.iterate();
        while (ent := it.next(io) catch null) {
            const ft = switch (ent.kind) {
                .directory => FileType.DIR,
                .file => FileType.FILE,
                .sym_link => FileType.SYMLINK,
                else => FileType.empty(),
            };

            const child_rel = if (rel_dir.len == 0)
                try unsafe { _.alloc.dupe(u8, ent.name) }
            else
                try std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ rel_dir, ent.name });
            errdefer { unsafe { _.alloc.free(child_rel); } }

            const child_full = if (trimmed_root.len == 0)
                try std.fmt.allocPrint(_.alloc, "/{s}", .{child_rel})
            else
                try std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ trimmed_root, child_rel });
            errdefer { unsafe { _.alloc.free(child_full); } }

            try children.append(_.alloc, DirEntry {
                full_path: child_full,
                rel_path: child_rel,
                depth_val: cur_depth,
                ftype: ft,
            });
        }

        // Optional per-directory sorting matching `walkdir::WalkDir::sort_by`.
        if (cmp := _.sort_cmp) {
            let n = children.items.len;
            let i: usize = 1;
            while (i < n) {
                let j = i;
                while (j > 0 and cmp(&children.items[j - 1], &children.items[j]) > 0) {
                    const tmp = children.items[j - 1];
                    children.items[j - 1] = children.items[j];
                    children.items[j] = tmp;
                    j -= 1;
                }
                i += 1;
            }
        }

        for (i of 0..children.items.len) {
            const item = children.items[i];
            const is_dir = item.ftype.isDir();
            const match_res = _.override_rules.matched(item.rel_path);

            // If directory is explicitly ignored, skip descending into it.
            if (is_dir and match_res == OVERRIDE_IGNORE) {
                continue;
            }

            const should_emit = match_res == OVERRIDE_WHITELIST and
                cur_depth >= _.min_depth_val and
                _.matchesFileType(item.ftype);

            if (!_.contents_first_val and should_emit) {
                try _.entries.append(_.alloc, DirEntry {
                    full_path: try unsafe { _.alloc.dupe(u8, item.full_path) },
                    rel_path: try unsafe { _.alloc.dupe(u8, item.rel_path) },
                    depth_val: item.depth_val,
                    ftype: item.ftype,
                });
            }

            if (is_dir and cur_depth < _.max_depth_val) {
                try _.scanDir(item.rel_path, cur_depth + 1);
            } else if (_.follow_links_val and item.ftype.isSymlink() and cur_depth < _.max_depth_val) {
                try _.scanDir(item.rel_path, cur_depth + 1);
            }

            if (_.contents_first_val and should_emit) {
                try _.entries.append(_.alloc, DirEntry {
                    full_path: try unsafe { _.alloc.dupe(u8, item.full_path) },
                    rel_path: try unsafe { _.alloc.dupe(u8, item.rel_path) },
                    depth_val: item.depth_val,
                    ftype: item.ftype,
                });
            }
        }
    }
}

/// Construct a new `GlobWalkerBuilder` from a glob pattern.
///
/// If `pattern` is an absolute path, splits it into the longest non-glob base
/// directory prefix and the remaining glob pattern. Otherwise searches `"."`.
/// Mirrors `globwalk::glob_builder`.
pub fn globBuilder(alloc: std.mem.Allocator, pattern: []const u8): !GlobWalkerBuilder {
    if (pattern.len > 0 and pattern[0] == '/') {
        let base_buf = OwnedBytes.init(alloc);
        let pat_buf = OwnedBytes.init(alloc);

        let globbing = false;
        let it = std.mem.splitScalar(u8, pattern[1..], '/');
        while (comp := it.next()) {
            if (comp.len == 0) {
                continue;
            }
            if (!globbing and hasGlobMeta(comp)) {
                globbing = true;
            }
            if (globbing) {
                if (pat_buf.items.len > 0) {
                    try pat_buf.appendByte('/');
                }
                try pat_buf.appendSlice(comp);
            } else {
                try base_buf.appendByte('/');
                try base_buf.appendSlice(comp);
            }
        }
        const base_str: []const u8 = if (base_buf.items.len == 0) "/" else base_buf.items;
        const pat_str: []const u8 = if (pat_buf.items.len == 0) "*" else pat_buf.items;
        return GlobWalkerBuilder.new(alloc, base_str, pat_str);
    }
    return GlobWalkerBuilder.new(alloc, ".", pattern);
}

/// Construct and immediately build a `GlobWalker` for `pattern`.
///
/// Mirrors `globwalk::glob`.
pub fn glob(alloc: std.mem.Allocator, pattern: []const u8): !GlobWalker {
    let builder = try globBuilder(alloc, pattern);
    defer builder.deinit();
    return builder.build();
}
