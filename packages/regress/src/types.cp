// packages/regress/src/types.cp — Flags, Range, Match, CompileError, and ECMAScript regex types (mirrors regress::api & regress::types)
const std = @import("std");

/// Maximum capture groups supported per regex match (including group 0 = full match).
pub const MAX_CAPTURES: usize = 32;

/// Regular expression compilation flags (mirrors `regress::Flags`).
pub struct Flags {
    /// `i`: Case-insensitive matching.
    pub icase: bool,
    /// `m`: Multiline (`^` and `$` match at line boundaries).
    pub multiline: bool,
    /// `s`: DotAll (`.` matches line terminators).
    pub dotAll: bool,
    /// `u`: Unicode mode (full UTF-8 code points, Unicode case folding, `\p{...}`).
    pub unicode: bool,
    /// `v`: UnicodeSets mode (ES2024).
    pub unicodeSets: bool,
    /// Disable start-predicate / literal optimizations.
    pub noOpt: bool,

    pub static fn defaultFlags(): Flags {
        return Flags {
            icase: false,
            multiline: false,
            dotAll: false,
            unicode: false,
            unicodeSets: false,
            noOpt: false,
        };
    }

    /// Parse a JS flags string (e.g. `"ims"`, `"gu"`, `"iv"`).
    /// Returns `null` if an unknown or duplicate flag is encountered.
    pub static fn fromStr(s: []const u8): Flags? {
        let f = Flags.defaultFlags();
        let i: usize = 0;
        while (i < s.len) {
            const c = s[i];
            if (c == 'i') {
                if (f.icase) return null;
                f.icase = true;
            } else if (c == 'm') {
                if (f.multiline) return null;
                f.multiline = true;
            } else if (c == 's') {
                if (f.dotAll) return null;
                f.dotAll = true;
            } else if (c == 'u') {
                if (f.unicode or f.unicodeSets) return null;
                f.unicode = true;
            } else if (c == 'v') {
                if (f.unicodeSets or f.unicode) return null;
                f.unicodeSets = true;
            } else if (c == 'g' or c == 'y' or c == 'd') {
                // Valid JS flags accepted for compatibility
            } else {
                return null;
            }
            i += 1;
        }
        return f;
    }

    pub fn isUnicode(): bool {
        return _.unicode or _.unicodeSets;
    }

    pub fn equals(other: Flags): bool {
        return _.icase == other.icase
            and _.multiline == other.multiline
            and _.dotAll == other.dotAll
            and _.unicode == other.unicode
            and _.unicodeSets == other.unicodeSets
            and _.noOpt == other.noOpt;
    }
}

/// Byte range `[start, end)` in the haystack string (mirrors `regress::Range`).
pub struct Range {
    pub start: usize,
    pub end: usize,

    pub static fn init(start: usize, end: usize): Range {
        return Range { start: start, end: end };
    }

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn sliceOf(haystack: []const u8): []const u8 {
        if (_.start >= haystack.len or _.end <= _.start) return "";
        const hi = if (_.end <= haystack.len) _.end else haystack.len;
        return haystack[_.start..hi];
    }

    pub fn equals(other: Range): bool {
        return _.start == other.start and _.end == other.end;
    }
}

/// Named capture group mapping (`name` -> 1-based group index).
pub struct NamedGroupEntry {
    pub name: []const u8,
    pub groupIndex: usize,
}

/// Result of a successful regex match, including the overall range and up to `MAX_CAPTURES` capture groups.
/// Mirrors `regress::Match`.
pub struct Match {
    /// Byte range of the entire match (group 0).
    pub range: Range,
    /// Optional capture ranges for groups `1..groupCount`.
    pub captures: [MAX_CAPTURES]Range?,
    /// Total number of capture groups in the pattern (excluding group 0).
    pub groupCount: usize,

    pub static fn init(range: Range, groupCount: usize): Match {
        return Match {
            range: range,
            captures: std.mem.zeroes([MAX_CAPTURES]Range?),
            groupCount: groupCount,
        };
    }

    /// Start byte offset of the overall match.
    pub fn start(): usize {
        return _.range.start;
    }

    /// End byte offset of the overall match.
    pub fn end(): usize {
        return _.range.end;
    }

    /// Extract the matched substring from `haystack`.
    pub fn asStr(haystack: []const u8): []const u8 {
        return _.range.sliceOf(haystack);
    }

    /// Return the byte range of capture group `idx` (0 = full match, 1.. = capturing groups).
    pub fn group(idx: usize): Range? {
        if (idx == 0) return _.range;
        if (idx > _.groupCount or idx >= MAX_CAPTURES) return null;
        return _.captures[idx];
    }

    /// Extract the matched substring for capture group `idx` from `haystack`.
    pub fn groupStr(idx: usize, haystack: []const u8): ([]const u8)? {
        const r = _.group(idx) orelse return null;
        return r.sliceOf(haystack);
    }

    /// Look up a named capture group's range using the regex's `namedGroups` table.
    pub fn namedGroup(name: []const u8, namedGroups: []const NamedGroupEntry): Range? {
        let i: usize = 0;
        while (i < namedGroups.len) {
            if (std.mem.eql(u8, namedGroups[i].name, name)) {
                return _.group(namedGroups[i].groupIndex);
            }
            i += 1;
        }
        return null;
    }
}

/// Classification of regex compilation errors.
pub enum CompileErrorKind {
    InvalidFlags,
    UnexpectedEof,
    UnmatchedParen,
    UnclosedBracket,
    InvalidRange,
    InvalidQuantifier,
    InvalidEscape,
    InvalidUnicodeProperty,
    InvalidGroupSyntax,
    InvalidBackreference,
    DuplicateGroupName,
    MaxRecursionDepth,
    TooManyCaptures,
    OutOfMemory,
}

/// Error returned when a regex pattern fails to compile (mirrors `regress::Error`).
pub struct CompileError {
    pub kind: CompileErrorKind,
    pub message: []const u8,
    pub offset: usize,

    pub static fn init(kind: CompileErrorKind, message: []const u8, offset: usize): CompileError {
        return CompileError {
            kind: kind,
            message: message,
            offset: offset,
        };
    }

    pub fn isKind(k: CompileErrorKind): bool {
        return _.kind == k;
    }
}
