// Source: crates.io/gix-ignore@0.25.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 380 -> CP LOC: 452 (118.9%)
//
// Parse `.gitignore` files and provide utilities to match against them.
//
// Ported 1:1 from Rust `gix-ignore` 0.25.0 to pure CP.
const std = @import("std");
import {
    Pattern,
    Case,
    WildmatchMode,
    Mapping,
    SearchList,
    stripBaseHandleRecomputeBasenamePos,
    rfindByte,
} from "gix-glob";

export {
    Pattern,
    Case,
    WildmatchMode,
    Mapping,
    SearchList,
} from "gix-glob";

/// The kind of *ignored* item.
///
/// This classification is obtained when checking if a path matches an ignore pattern.
pub enum Kind {
    /// The item is ignored and will be removed to make place for tracked items that are to be checked out.
    ///
    /// This is the default for ignored items.
    /// Another way of thinking about this class is to consider these files *trashable*,
    /// or talk about them as `ignored-and-expendable`.
    Expendable,
    /// An ignored file was additionally marked as *precious* using the `$` prefix to indicate the file shall be kept.
    ///
    /// This means that precious files are treated like untracked files, which also must not be removed,
    /// but won't show up by default as they are also ignored.
    /// One can also talk about them as `ignored-and-precious`.
    Precious,

    /// Return the default `Kind` (`Kind.Expendable`).
    pub static fn default(): Kind {
        return Kind.Expendable;
    }
}

/// A single parsed line item yielded by `Lines.next()`.
pub struct ParsedLine {
    /// Parsed glob pattern.
    pub pattern: Pattern,
    /// 1-based line number within the source buffer.
    pub line_no: usize,
    /// Classification of the ignore entry (`Expendable` or `Precious`).
    pub kind: Kind,
}

/// Detect the byte length of a leading Unicode BOM (UTF-8, UTF-16 LE/BE, UTF-32 LE/BE).
pub fn bomLen(buf: []const u8): usize {
    if (buf.len >= 4) {
        if (buf[0] == 0x00 && buf[1] == 0x00 && buf[2] == 0xFE && buf[3] == 0xFF) return 4;
        if (buf[0] == 0xFF && buf[1] == 0xFE && buf[2] == 0x00 && buf[3] == 0x00) return 4;
    }
    if (buf.len >= 3) {
        if (buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) return 3;
    }
    if (buf.len >= 2) {
        if (buf[0] == 0xFE && buf[1] == 0xFF) return 2;
        if (buf[0] == 0xFF && buf[1] == 0xFE) return 2;
    }
    return 0;
}

/// Truncate non-escaped trailing ASCII space characters (`0x20`) from `buf`.
pub fn truncateNonEscapedTrailingSpaces(buf: []const u8): []const u8 {
    let last_space_pos: usize? = null;
    let i: usize = 0;
    while (i < buf.len) {
        const b = buf[i];
        if (b == ' ') {
            if (last_space_pos == null) {
                last_space_pos = i;
            }
            i += 1;
            continue;
        }
        if (b == '\\') {
            if (i + 1 >= buf.len) {
                return buf;
            }
            // Skip escaped next byte
            i += 2;
            last_space_pos = null;
            continue;
        }
        last_space_pos = null;
        i += 1;
    }

    if (pos := last_space_pos) {
        return buf[0..pos];
    }
    return buf;
}

/// An iterator over line-wise ignore patterns parsed from a buffer.
pub struct Lines {
    pub remaining: []const u8,
    pub line_no: usize,
    /// Only if `true` we will be able to parse precious files (`$` prefix).
    pub support_precious: bool,

    /// Create a new instance from `buf` to parse ignore patterns from.
    ///
    /// If `support_precious` is `true`, we will parse `$` prefixed entries as precious.
    /// This is backward-incompatible as files that actually start with `$` like `$houdini`
    /// will then not be ignored anymore, instead it ignores `houdini`.
    pub static fn new(buf: []const u8, support_precious: bool): Lines {
        const skip = bomLen(buf);
        return Lines {
            remaining: buf[skip..],
            line_no: 0,
            support_precious: support_precious,
        };
    }

    /// Pop the next raw line (stripping trailing `\n` or `\r\n`), or return `null` at EOF.
    fn nextRawLine(*_): ([]const u8)? {
        if (_.remaining.len == 0) {
            return null;
        }
        let nl_pos: usize? = null;
        let i: usize = 0;
        while (i < _.remaining.len) {
            if (_.remaining[i] == '\n') {
                nl_pos = i;
                break;
            }
            i += 1;
        }
        if (pos := nl_pos) {
            let line = _.remaining[0..pos];
            if (line.len > 0 && line[line.len - 1] == '\r') {
                line = line[0..(line.len - 1)];
            }
            _.remaining = _.remaining[(pos + 1)..];
            return line;
        } else {
            const line = _.remaining;
            _.remaining = _.remaining[_.remaining.len..];
            return line;
        }
    }

    /// Yield the next valid `(Pattern, line_no, Kind)` entry from the buffer, or `null` when exhausted.
    pub fn next(*_): ParsedLine? {
        while (raw := _.nextRawLine()) {
            let line = raw;
            _.line_no += 1;
            if (line.len == 0) {
                continue;
            }
            const first = line[0];
            if (first == '#') {
                continue;
            }

            let kind = Kind.Expendable;
            let can_negate = true;
            if (_.support_precious && first == '$') {
                line = line[1..];
                kind = Kind.Precious;
                can_negate = false;
            } else {
                const has_second = line.len >= 2;
                const second: u8 = if (has_second) line[1] else 0;
                // Negating a precious entry is contradictory, but that's only true while `$` means
                // precious. Without that support `$` is an ordinary character, and Git parses
                // `!$foo` as a negation of the literal `$foo`.
                if (_.support_precious && first == '!' && has_second && second == '$') {
                    continue;
                }
                if (first == '\\' && has_second && second == '$') {
                    line = line[1..];
                }
            }

            line = truncateNonEscapedTrailingSpaces(line);
            const parsed_pat: Pattern? = if (can_negate)
                Pattern.fromBytes(line)
            else
                Pattern.fromBytesWithoutNegation(line);

            if (pat := parsed_pat) {
                return ParsedLine {
                    pattern: pat,
                    line_no: _.line_no,
                    kind: kind,
                };
            }
        }
        return null;
    }
}

/// Parse git ignore patterns, line by line, from `bytes`.
///
/// If `support_precious` is `true`, we will parse `$` prefixed entries as precious.
/// This is backward-incompatible as files that actually start with `$` like `$houdini`
/// will then not be ignored anymore, instead it ignores `houdini`.
pub fn parse(bytes: []const u8, support_precious: bool): Lines {
    return Lines.new(bytes, support_precious);
}

/// Describes a matching pattern within a search for ignored paths.
pub struct Match {
    /// The glob pattern itself, like `/target/*`.
    pub pattern: *const Pattern,
    /// The path to the source from which the pattern was loaded, or `null` if it was specified by other means.
    pub source: ([]const u8)?,
    /// The kind of pattern this match represents.
    pub kind: Kind,
    /// The line at which the pattern was found in its `source` file, or the occurrence in which it was provided.
    pub sequence_number: usize,
}

/// An implementation of the pattern parser configuration for ignore-patterns.
pub struct Ignore {
    /// If `true`, parse `$` prefixed entries as `Kind.Precious`.
    pub support_precious: bool,

    /// Default configuration (`support_precious = false`).
    pub static fn default(): Ignore {
        return Ignore { support_precious: false };
    }

    /// Construct an `Ignore` parser configuration with explicit precious-file support.
    pub static fn new(support_precious: bool): Ignore {
        return Ignore { support_precious: support_precious };
    }

    /// Parse `bytes` into an owned `ArrayListUnmanaged(Mapping<Kind>)`.
    pub fn bytesToPatterns(
        alloc: std.mem.Allocator,
        bytes: []const u8,
        source: []const u8,
    ): !std.ArrayListUnmanaged(Mapping<Kind>) {
        * = source;
        let out: std.ArrayListUnmanaged(Mapping<Kind>) = .empty;
        errdefer {
            let j: usize = 0;
            while (j < out.items.len) {
                out.items[j].deinit();
                j += 1;
            }
            out.deinit(alloc);
        }
        let it = parse(bytes, _.support_precious);
        while (item := it.next()) {
            const owned_pat = try item.pattern.clone(alloc);
            try out.append(alloc, Mapping<Kind> {
                pattern: owned_pat,
                value: item.kind,
                sequence_number: item.line_no,
            });
        }
        return out;
    }
}

/// Return a match if a pattern in `list` matches `relative_path`, providing a pre-computed `basename_pos`
/// which is the starting position of the basename of `relative_path`.
/// `is_dir` is true if `relative_path` is a directory.
/// `case` specifies whether cases should be folded during matching or not.
pub fn patternMatchingRelativePath(
    list: *const SearchList<Kind>,
    relative_path: []const u8,
    basename_pos: usize?,
    is_dir: bool?,
    case: Case,
): Match? {
    const stripped = stripBaseHandleRecomputeBasenamePos(list.base, relative_path, basename_pos, case) ?? return null;
    const rel = stripped.relative_path;
    const base_pos = stripped.basename_start_pos;

    let i: usize = list.patterns.items.len;
    while (i > 0) {
        i -= 1;
        const pm = &list.patterns.items[i];
        if (pm.pattern.matchesRepoRelativePath(
            rel,
            base_pos,
            is_dir,
            case,
            WildmatchMode.NO_MATCH_SLASH_LITERAL,
        )) {
            let src_slice: ([]const u8)? = null;
            if (s := list.source) {
                src_slice = s;
            }
            return Match {
                pattern: &pm.pattern,
                source: src_slice,
                kind: pm.value,
                sequence_number: pm.sequence_number,
            };
        }
    }
    return null;
}

/// Internal helper matching a single `SearchList<Kind>` against `relative_path`.
fn matchListRelativePath(
    list: *const SearchList<Kind>,
    relative_path: []const u8,
    basename_pos: usize?,
    is_dir: bool?,
    case: Case,
): Match? {
    return patternMatchingRelativePath(list, relative_path, basename_pos, is_dir, case);
}

/// Like `patternMatchingRelativePath()`, but returns the index of the pattern
/// that matched `relative_path`, instead of the match itself.
pub fn patternIdxMatchingRelativePath(
    list: *const SearchList<Kind>,
    relative_path: []const u8,
    basename_pos: usize?,
    is_dir: bool?,
    case: Case,
): usize? {
    const stripped = stripBaseHandleRecomputeBasenamePos(list.base, relative_path, basename_pos, case) ?? return null;
    const rel = stripped.relative_path;
    const base_pos = stripped.basename_start_pos;

    let i: usize = list.patterns.items.len;
    while (i > 0) {
        i -= 1;
        const pm = &list.patterns.items[i];
        if (pm.pattern.matchesRepoRelativePath(
            rel,
            base_pos,
            is_dir,
            case,
            WildmatchMode.NO_MATCH_SLASH_LITERAL,
        )) {
            return i;
        }
    }
    return null;
}

/// A grouping of lists of patterns while possibly keeping associated to their base path in order to find matches.
///
/// Pattern lists with base path are queryable relative to that base, otherwise they are relative to the repository root.
pub struct Search {
    /// A list of pattern lists, each representing patterns from a file or specified by hand,
    /// in the order they were specified in. When matching, this order is reversed.
    pub patterns: std.ArrayListUnmanaged(SearchList<Kind>),
    /// Allocator owning all pattern lists.
    pub alloc: std.mem.Allocator,

    /// Create an empty `Search`.
    pub static fn default(alloc: std.mem.Allocator): Search {
        return Search {
            patterns: .empty,
            alloc: alloc,
        };
    }

    /// Release all memory held by this `Search` and its pattern lists.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.patterns.items.len) {
            _.patterns.items[i].deinit();
            i += 1;
        }
        _.patterns.deinit(_.alloc);
    }

    /// Parse a slice of override ignore patterns, using slashes as path separators.
    /// `ignore_cfg` controls how bytes are parsed into ignore patterns.
    pub static fn fromOverrides(
        alloc: std.mem.Allocator,
        override_patterns: []const []const u8,
        ignore_cfg: Ignore,
    ): !Search {
        let search = Search.default(alloc);
        errdefer search.deinit();

        let list = SearchList<Kind>.initEmpty(alloc);
        errdefer list.deinit();

        let i: usize = 0;
        while (i < override_patterns.len) {
            let it = parse(override_patterns[i], ignore_cfg.support_precious);
            if (item := it.next()) {
                const owned_pat = try item.pattern.clone(alloc);
                try list.patterns.append(alloc, Mapping<Kind> {
                    pattern: owned_pat,
                    value: item.kind,
                    sequence_number: i + 1,
                });
            }
            i += 1;
        }

        try search.patterns.append(alloc, list);
        return search;
    }

    /// Add patterns as parsed from `bytes`, providing their `source` path and possibly their `root` path,
    /// the path they are relative to. This also means that `source` is contained within `root` if `root` is provided.
    /// Use `ignore_cfg` to control how ignore patterns are parsed.
    pub fn addPatternsBuffer(
        *_,
        bytes: []const u8,
        source: []const u8,
        root: ([]const u8)?,
        ignore_cfg: Ignore,
    ): !void {
        const parsed_mappings = try ignore_cfg.bytesToPatterns(_.alloc, bytes, source);
        let list = try SearchList<Kind>.fromParsed(_.alloc, parsed_mappings, source, root);
        errdefer list.deinit();
        try _.patterns.append(_.alloc, list);
    }

    /// Match `relative_path` and return the first match if found (searching pattern lists in reverse order).
    /// `is_dir` is true if `relative_path` is a directory.
    /// `case` specifies whether cases should be folded during matching or not.
    pub fn patternMatchingRelativePath(
        relative_path: []const u8,
        is_dir: bool?,
        case: Case,
    ): Match? {
        const slash_pos = rfindByte(relative_path, '/');
        let basename_pos: usize? = null;
        if (p := slash_pos) {
            basename_pos = p + 1;
        }

        let i: usize = _.patterns.items.len;
        while (i > 0) {
            i -= 1;
            const list_ptr = &_.patterns.items[i];
            if (m := matchListRelativePath(list_ptr, relative_path, basename_pos, is_dir, case)) {
                return m;
            }
        }
        return null;
    }
}
