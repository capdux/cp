// packages/gix-glob/src/pattern.cp
// 1:1 port of gix-glob 0.30.0 `src/pattern.rs`

const std = @import("std");
import { PatternMode, parsePattern, containsByte } from "./parse.cp";
import { WildmatchMode, wildmatch } from "./wildmatch.cp";

/// Describes whether to match a path case sensitively or not.
///
/// Used in `Pattern.matchesRepoRelativePath()`.
pub enum Case {
    /// The case affects the match.
    Sensitive,
    /// Ignore the case of ASCII characters.
    Fold,
}

/// ASCII case-insensitive byte slice equality.
pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        i += 1;
    }
    return true;
}

/// Exact byte slice equality.
pub fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// Returns true if `haystack` starts with `prefix`.
pub fn startsWith(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return bytesEq(haystack[0..prefix.len], prefix);
}

/// Returns true if `haystack` ends with `suffix`.
pub fn endsWith(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    return bytesEq(haystack[haystack.len - suffix.len..], suffix);
}

/// Returns the last index of `needle` in `haystack`, or `null`.
pub fn rfindByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) return i;
    }
    return null;
}

/// A glob pattern optimized for matching paths relative to a root directory.
///
/// For normal globbing, use `wildmatch()` instead.
pub struct Pattern {
    /// The actual pattern bytes (owned when allocated via `fromBytesOwned`, or borrowed slice).
    pub text: []const u8,
    /// Additional information to help accelerate pattern matching.
    pub mode: PatternMode,
    /// The byte position in `text` where raw literal-prefix matching must stop: the first
    /// `*`, `?`, `[`, or `\`, or `null`.
    /// `\` introduces an escape during wildcard matching; a final unmatched `\` makes matching fail.
    pub first_wildcard_pos: usize?,
    /// Optional allocator if `text` is owned by this `Pattern`.
    owned_alloc: std.mem.Allocator?,

    /// Parse the given `text` as pattern, or return `null` if `text` was empty.
    /// Borrows the slice from `raw_text` with zero allocation.
    pub static fn fromBytes(raw_text: []const u8): Pattern? {
        if (parsed := parsePattern(raw_text, true)) {
            return Pattern {
                text: parsed.text,
                mode: parsed.mode,
                first_wildcard_pos: parsed.first_wildcard_pos,
                owned_alloc: null,
            };
        }
        return null;
    }

    /// Parse the given `raw_text` as an owned `Pattern` allocating a copy of `text`.
    pub static fn fromBytesOwned(alloc: std.mem.Allocator, raw_text: []const u8): !Pattern? {
        if (parsed := parsePattern(raw_text, true)) {
            const copy = try alloc.dupe(u8, parsed.text);
            return Pattern {
                text: copy,
                mode: parsed.mode,
                first_wildcard_pos: parsed.first_wildcard_pos,
                owned_alloc: alloc,
            };
        }
        return null;
    }

    /// Parse the given `raw_text` as pattern without supporting leading `!` or `\!`, or return `null` if `raw_text` was empty.
    ///
    /// This assures that `text` remains entirely unaltered, but removes built-in support for negation as well.
    pub static fn fromBytesWithoutNegation(raw_text: []const u8): Pattern? {
        if (parsed := parsePattern(raw_text, false)) {
            return Pattern {
                text: parsed.text,
                mode: parsed.mode,
                first_wildcard_pos: parsed.first_wildcard_pos,
                owned_alloc: null,
            };
        }
        return null;
    }

    /// Parse without negation, allocating an owned copy of `text`.
    pub static fn fromBytesWithoutNegationOwned(alloc: std.mem.Allocator, raw_text: []const u8): !Pattern? {
        if (parsed := parsePattern(raw_text, false)) {
            const copy = try alloc.dupe(u8, parsed.text);
            return Pattern {
                text: copy,
                mode: parsed.mode,
                first_wildcard_pos: parsed.first_wildcard_pos,
                owned_alloc: alloc,
            };
        }
        return null;
    }

    /// Releases owned `text` memory if this pattern was created via an `*Owned` constructor or `clone`.
    pub fn deinit(*_) {
        if (alloc := _.owned_alloc) {
            alloc.free(_.text);
            _.owned_alloc = null;
        }
    }

    /// Clones this pattern with an owned copy of `text`.
    pub fn clone(alloc: std.mem.Allocator): !Pattern {
        const copy = try alloc.dupe(u8, _.text);
        return Pattern {
            text: copy,
            mode: _.mode,
            first_wildcard_pos: _.first_wildcard_pos,
            owned_alloc: alloc,
        };
    }

    /// Return true if a match is negated.
    pub fn isNegative(): bool {
        return _.mode.contains(PatternMode.NEGATIVE);
    }

    /// Return true if `text` contains `*`, `?`, or `[`, which classify it as a wildcard pattern.
    ///
    /// Use it to know if `matches()` must be used, or if equality under some definition is sufficient.
    ///
    /// These bytes count even when escaped. Unlike `first_wildcard_pos`, this does not consider
    /// `\` alone sufficient: an escape ends the literal prefix but does not itself classify the pattern as a wildcard.
    pub fn hasWildcard(): bool {
        let i: usize = 0;
        while (i < _.text.len) {
            const b = _.text[i];
            if (b == '*' || b == '?' || b == '[') return true;
            i += 1;
        }
        return false;
    }

    /// Match the given `path` which takes slashes (and only slashes) literally, and is relative to the repository root.
    /// Note that `path` is assumed to be relative to the repository.
    ///
    /// We may take various shortcuts which is when `basename_start_pos` and `is_dir` come into play.
    /// `basename_start_pos` is the index at which the `path`'s basename starts.
    ///
    /// `case` folding can be configured as well.
    /// `mode` is used to control how `wildmatch()` should operate.
    pub fn matchesRepoRelativePath(
        path: []const u8,
        basename_start_pos: usize?,
        is_dir: bool?,
        case: Case,
        mode: WildmatchMode,
    ): bool {
        const dir_flag = is_dir ?? false;
        if (!dir_flag && _.mode.contains(PatternMode.MUST_BE_DIR)) {
            return false;
        }

        const case_flag: WildmatchMode = if (case == Case.Fold) WildmatchMode.ignoreCase() else WildmatchMode.empty();
        const flags = mode.bitOr(case_flag);

        if (_.mode.contains(PatternMode.NO_SUB_DIR) && !_.mode.contains(PatternMode.ABSOLUTE)) {
            const base_start = basename_start_pos ?? 0;
            const basename = if (base_start <= path.len) path[base_start..] else path[path.len..];
            return _.matches(basename, flags);
        } else {
            return _.matches(path, flags);
        }
    }

    /// See if `value` matches this pattern in the given `mode`.
    ///
    /// `mode` can identify `value` as path which won't match the slash character, and can match
    /// strings with cases ignored as well. Note that the case folding performed here is ASCII only.
    ///
    /// Note that this method uses some shortcuts to accelerate simple patterns, but falls back to
    /// `wildmatch()` if these fail.
    pub fn matches(value: []const u8, mode: WildmatchMode): bool {
        if (pos := _.first_wildcard_pos) {
            // "*literal" case, overrides starts-with
            if (_.mode.contains(PatternMode.ENDS_WITH) &&
                (!mode.contains(WildmatchMode.NO_MATCH_SLASH_LITERAL) || !containsByte(value, '/'))) {
                const suffix = _.text[pos + 1..];
                if (mode.contains(WildmatchMode.IGNORE_CASE)) {
                    if (value.len < suffix.len) return false;
                    const start = value.len - suffix.len;
                    return eqIgnoreAsciiCase(suffix, value[start..]);
                } else {
                    return endsWith(value, suffix);
                }
            }

            if (mode.contains(WildmatchMode.IGNORE_CASE)) {
                if (value.len < pos) return false;
                if (!eqIgnoreAsciiCase(value[0..pos], _.text[0..pos])) {
                    return false;
                }
            } else {
                if (!startsWith(value, _.text[0..pos])) {
                    return false;
                }
            }
            return wildmatch(_.text, value, mode);
        } else {
            if (mode.contains(WildmatchMode.IGNORE_CASE)) {
                return eqIgnoreAsciiCase(_.text, value);
            } else {
                return bytesEq(_.text, value);
            }
        }
    }

    /// Format this pattern back into its canonical string representation (e.g. `!/foo/`).
    pub fn toDisplayString(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(alloc);
        if (_.mode.contains(PatternMode.NEGATIVE)) {
            try buf.append(alloc, '!');
        }
        if (_.mode.contains(PatternMode.ABSOLUTE)) {
            try buf.append(alloc, '/');
        }
        try buf.appendSlice(alloc, _.text);
        if (_.mode.contains(PatternMode.MUST_BE_DIR)) {
            try buf.append(alloc, '/');
        }
        return buf.toOwnedSlice(alloc);
    }

    /// Returns true if two patterns have identical text, mode, and first_wildcard_pos.
    pub fn eq(other: Pattern): bool {
        if (!_.mode.eq(other.mode)) return false;
        if (!bytesEq(_.text, other.text)) return false;
        if (a := _.first_wildcard_pos) {
            if (b := other.first_wildcard_pos) {
                return a == b;
            }
            return false;
        } else {
            return other.first_wildcard_pos == null;
        }
    }
}
