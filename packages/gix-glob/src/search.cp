// packages/gix-glob/src/search.cp
// 1:1 port of gix-glob 0.30.0 `src/search/mod.rs` and `src/search/pattern.rs`

const std = @import("std");
import { Pattern, Case, eqIgnoreAsciiCase, startsWith } from "./pattern.cp";

/// An association of a pattern with its value, along with a sequence number providing a sort order in relation to its peers.
pub struct Mapping<T> {
    /// The pattern itself, like `/target/*`.
    pub pattern: Pattern,
    /// The value associated with the pattern.
    pub value: T,
    /// Typically the line number in the file the pattern was parsed from.
    pub sequence_number: usize,

    pub static fn init(pattern: Pattern, value: T, sequence_number: usize): Mapping<T> {
        return Mapping<T> {
            pattern: pattern,
            value: value,
            sequence_number: sequence_number,
        };
    }

    pub fn deinit(*_) {
        _.pattern.deinit();
    }
}

/// Result returned by `stripBaseHandleRecomputeBasenamePos`.
pub struct StrippedPath {
    /// The path with the base prefix stripped.
    pub path: []const u8,
    /// The recomputed basename start position, if any.
    pub basename_pos: usize?,
}

/// Return `relative_path` as being relative to `base` along with an updated `basename_pos` if it was set.
/// `case` is respected for the comparison.
///
/// This is useful to turn repository-relative paths into paths relative to a particular search base.
pub fn stripBaseHandleRecomputeBasenamePos(
    base: []const u8,
    relative_path: []const u8,
    basename_pos: usize?,
    case: Case,
): StrippedPath? {
    let stripped: []const u8 = "";
    if (case == Case.Sensitive) {
        if (!startsWith(relative_path, base)) {
            return null;
        }
        stripped = relative_path[base.len..];
    } else {
        if (relative_path.len < base.len) {
            return null;
        }
        const rela_dir = relative_path[0..base.len];
        if (!eqIgnoreAsciiCase(rela_dir, base)) {
            return null;
        }
        stripped = relative_path[base.len..];
    }

    let new_basename_pos: usize? = null;
    if (pos := basename_pos) {
        if (pos > base.len) {
            const adj = pos - base.len;
            if (adj != 0) {
                new_basename_pos = adj;
            }
        }
    }

    return StrippedPath {
        path: stripped,
        basename_pos: new_basename_pos,
    };
}

/// Compute parent directory slice of a path (mirrors `std::path::Path::parent()`).
pub fn pathParent(path: []const u8): ([]const u8)? {
    if (path.len == 0) return null;
    let end = path.len;
    while (end > 1 && (path[end - 1] == '/' || path[end - 1] == '\\')) {
        end -= 1;
    }
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') {
            if (i == 0) return path[0..1];
            return path[0..i];
        }
    }
    return "";
}

/// Strip `root` prefix from `parent` path, returning the relative remainder or `null`.
pub fn pathStripPrefix(parent: []const u8, root: []const u8): ([]const u8)? {
    if (root.len == 0) {
        return parent;
    }
    let clean_root = root;
    while (clean_root.len > 0 && (clean_root[clean_root.len - 1] == '/' || clean_root[clean_root.len - 1] == '\\')) {
        clean_root = clean_root[0..clean_root.len - 1];
    }
    if (clean_root.len == 0) {
        if (parent.len > 0 && (parent[0] == '/' || parent[0] == '\\')) {
            return parent[1..];
        }
        return null;
    }
    if (!startsWith(parent, clean_root)) {
        return null;
    }
    if (parent.len == clean_root.len) {
        return "";
    }
    if (parent[clean_root.len] == '/' || parent[clean_root.len] == '\\') {
        return parent[clean_root.len + 1..];
    }
    return null;
}

/// Concrete mapping alias for gitignore-style patterns (value = u8).
pub type IgnoreMapping = Mapping<u8>;

/// Default line-based gitignore-style pattern parser for `SearchList`.
/// Parses each non-empty, non-comment line into a `Mapping<u8>` (value = 0).
pub struct DefaultIgnoreParser {
    pub dummy: u8,

    pub static fn init(): DefaultIgnoreParser {
        return DefaultIgnoreParser { dummy: 0 };
    }

    pub fn bytesToPatterns(alloc: std.mem.Allocator, bytes: []const u8, _source: []const u8): !std.ArrayListUnmanaged(IgnoreMapping) {
        let out: std.ArrayListUnmanaged(IgnoreMapping) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) {
                out.items[k].deinit();
                k += 1;
            }
            out.deinit(alloc);
        }

        let start: usize = 0;
        let line_no: usize = 1;
        let i: usize = 0;
        while (i <= bytes.len) {
            if (i == bytes.len || bytes[i] == '\n') {
                let end = i;
                if (end > start && bytes[end - 1] == '\r') {
                    end -= 1;
                }
                const line = bytes[start..end];
                if (line.len > 0 && line[0] != '#') {
                    if (pat := try Pattern.fromBytesOwned(alloc, line)) {
                        try out.append(alloc, Mapping<u8>.init(pat, 0, line_no));
                    }
                }
                start = i + 1;
                line_no += 1;
            }
            i += 1;
        }
        return out;
    }
}

/// A list of patterns which optionally know where they were loaded from and what their base is.
///
/// Knowing their base which is relative to a source directory, it will ignore all paths to match against
/// that don't also start with said base.
pub struct SearchList<T> {
    /// Patterns and their associated data in the order they were loaded in or specified,
    /// the line number in its source file or its sequence number.
    ///
    /// During matching, this order is reversed.
    pub patterns: std.ArrayListUnmanaged(Mapping<T>),

    /// The path from which the patterns were read, or `null` if the patterns
    /// don't originate in a file on disk.
    pub source: ([]u8)?,

    /// The parent directory of source, or `null` if the patterns are _global_ to match against the repository root.
    /// It's processed to contain slashes only and to end with a trailing slash, and is relative to the repository root.
    pub base: ([]u8)?,

    /// Allocator owning `patterns`, `source`, and `base`.
    alloc: std.mem.Allocator,

    /// Create an empty `SearchList`.
    pub static fn initEmpty(alloc: std.mem.Allocator): SearchList<T> {
        return SearchList<T> {
            patterns: .empty,
            source: null,
            base: null,
            alloc: alloc,
        };
    }

    /// Release all memory owned by this `SearchList`.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.patterns.items.len) {
            _.patterns.items[i].deinit();
            i += 1;
        }
        _.patterns.deinit(_.alloc);
        if (s := _.source) {
            _.alloc.free(s);
            _.source = null;
        }
        if (b := _.base) {
            _.alloc.free(b);
            _.base = null;
        }
    }

    /// Construct a `SearchList` from already-parsed `patterns`, a `source_file` path, and optional `root`.
    ///
    /// If `root` is non-null, `source_file`'s parent is stripped relative to `root`, normalized to `/`
    /// separators with a trailing `/`, and stored as `base`.
    pub static fn fromParsed(
        alloc: std.mem.Allocator,
        patterns: std.ArrayListUnmanaged(Mapping<T>),
        source_file: []const u8,
        root: ([]const u8)?,
    ): !SearchList<T> {
        let base_buf: ([]u8)? = null;
        if (r := root) {
            const parent = pathParent(source_file) ?? return error.InvalidInput;
            if (rel := pathStripPrefix(parent, r)) {
                if (rel.len > 0) {
                    let b = try alloc.alloc(u8, rel.len + 1);
                    let idx: usize = 0;
                    while (idx < rel.len) {
                        b[idx] = if (rel[idx] == '\\') '/' else rel[idx];
                        idx += 1;
                    }
                    b[rel.len] = '/';
                    base_buf = b;
                }
            }
        }
        errdefer {
            if (b := base_buf) alloc.free(b);
        }
        const src_copy = try alloc.dupe(u8, source_file);
        return SearchList<T> {
            patterns: patterns,
            source: src_copy,
            base: base_buf,
            alloc: alloc,
        };
    }

    /// If this list is anchored to a base path, return `relative_path` as being relative to our base and return
    /// an updated `basename_pos` as well if it was set.
    /// `case` is respected for the comparison.
    pub fn stripBase(
        relative_path: []const u8,
        basename_pos: usize?,
        case: Case,
    ): StrippedPath? {
        if (b := _.base) {
            return stripBaseHandleRecomputeBasenamePos(b, relative_path, basename_pos, case);
        }
        return StrippedPath {
            path: relative_path,
            basename_pos: basename_pos,
        };
    }
}

/// Build a `SearchList<u8>` from raw bytes using `DefaultIgnoreParser`.
pub fn searchListFromBytes(
    alloc: std.mem.Allocator,
    bytes: []const u8,
    source_file: []const u8,
    root: ([]const u8)?,
): !SearchList<u8> {
    const parser = DefaultIgnoreParser.init();
    const patterns = try parser.bytesToPatterns(alloc, bytes, source_file);
    return SearchList<u8>.fromParsed(alloc, patterns, source_file, root);
}
