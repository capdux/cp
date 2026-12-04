// Source: crates.io/regex (https://github.com/rust-lang/regex)
// Multi-pattern `&str` regular expression set (`RegexSet`, `SetMatches`,
// `SetMatchesIter`, `SetMatchesIntoIter`). 1:1 port of `src/regexset/string.rs`.

import { RegexError, RegexResult } from "./error.cp";
import {
    CompiledProgram,
    SyntaxConfig,
    MetaConfig,
    MatchKind,
    WhichCaptures,
    MAX_SET_PATTERNS,
    compileProgram,
    execIsMatchAt,
} from "./engine.cp";

const FEATURE_UNICODE: bool = true;
const FEATURE_PERF: bool = true;

/// A set of matches returned by a [`RegexSet`].
///
/// Mirrors Rust `regex::SetMatches`.
@[Clone, PartialEq, Eq, Debug]
pub struct SetMatches {
    /// Per-pattern match bitmask (`matched_bits[i] == true` if pattern `i` matched).
    pub matched_bits: [64]bool,
    /// Total number of patterns in the originating [`RegexSet`].
    pub pattern_count: usize,
    /// Cached count of patterns that matched.
    pub match_count: usize,

    /// Creates an empty `SetMatches` for `pattern_count` patterns.
    pub static fn empty(pattern_count: usize): SetMatches {
        let cap: usize = pattern_count;
        if (cap > MAX_SET_PATTERNS) {
            cap = MAX_SET_PATTERNS;
        }
        return SetMatches {
            matched_bits: [false; 64],
            pattern_count: cap,
            match_count: 0,
        };
    }

    /// Marks pattern `index` as matched.
    pub fn markMatched(*_, index: usize) {
        if (index < _.pattern_count && !_.matched_bits[index]) {
            _.matched_bits[index] = true;
            _.match_count = _.match_count + 1;
        }
    }

    /// Whether this set contains any matches.
    pub fn matchedAny(): bool {
        return _.match_count > 0;
    }

    /// Whether all regexes in the set matched.
    pub fn matchedAll(): bool {
        return _.match_count == _.pattern_count;
    }

    /// Whether the regex at the given `index` matched.
    ///
    /// The index for a regex is determined by its insertion order upon the
    /// initial construction of a [`RegexSet`], starting at `0`.
    pub fn matched(index: usize): bool {
        if (index >= _.pattern_count) {
            return false;
        }
        return _.matched_bits[index];
    }

    /// The total number of regexes in the set that created these matches.
    ///
    /// **WARNING:** This always returns the same value as [`RegexSet.len`].
    /// In particular, it does *not* return the number of elements yielded by
    /// [`SetMatches.iter`].
    pub fn len(): usize {
        return _.pattern_count;
    }

    /// Returns `true` if the originating set has zero patterns.
    pub fn isEmpty(): bool {
        return _.pattern_count == 0;
    }

    /// Returns a borrowed iterator over the indices of all matching regexes in ascending order.
    pub fn iter(*_): SetMatchesIter {
        return SetMatchesIter {
            matches: _,
            front: 0,
            back: _.pattern_count,
        };
    }

    /// Returns an owning iterator over the indices of all matching regexes in ascending order.
    pub fn intoIter(): SetMatchesIntoIter {
        return SetMatchesIntoIter {
            matches: _,
            front: 0,
            back: _.pattern_count,
        };
    }
}

/// A borrowed iterator over the set of matches from a [`RegexSet`].
///
/// Supports double-ended iteration via `next()` and `nextBack()`.
///
/// Mirrors Rust `regex::SetMatchesIter<'a>`.
@[Clone, Debug]
pub struct SetMatchesIter {
    /// Pointer to the underlying `SetMatches`.
    pub matches: *const SetMatches,
    /// Next front index to inspect.
    pub front: usize,
    /// Exclusive back index to inspect.
    pub back: usize,

    /// Advances from the front and returns the next matching pattern index, or `null`.
    pub fn next(*_): usize? {
        while (_.front < _.back) {
            let idx: usize = _.front;
            _.front = idx + 1;
            if (_.matches.matched_bits[idx]) {
                return idx;
            }
        }
        return null;
    }

    /// Advances from the back and returns the previous matching pattern index, or `null`.
    pub fn nextBack(*_): usize? {
        while (_.front < _.back) {
            _.back = _.back - 1;
            let idx: usize = _.back;
            if (_.matches.matched_bits[idx]) {
                return idx;
            }
        }
        return null;
    }
}

/// An owned iterator over the set of matches from a [`RegexSet`].
///
/// Supports double-ended iteration via `next()` and `nextBack()`.
///
/// Mirrors Rust `regex::SetMatchesIntoIter`.
@[Clone, Debug]
pub struct SetMatchesIntoIter {
    /// Owned copy of `SetMatches`.
    pub matches: SetMatches,
    /// Next front index to inspect.
    pub front: usize,
    /// Exclusive back index to inspect.
    pub back: usize,

    /// Advances from the front and returns the next matching pattern index, or `null`.
    pub fn next(*_): usize? {
        while (_.front < _.back) {
            let idx: usize = _.front;
            _.front = idx + 1;
            if (_.matches.matched_bits[idx]) {
                return idx;
            }
        }
        return null;
    }

    /// Advances from the back and returns the previous matching pattern index, or `null`.
    pub fn nextBack(*_): usize? {
        while (_.front < _.back) {
            _.back = _.back - 1;
            let idx: usize = _.back;
            if (_.matches.matched_bits[idx]) {
                return idx;
            }
        }
        return null;
    }
}

/// Match multiple (possibly overlapping) regular expressions in a single scan
/// over a `&str` haystack.
///
/// Mirrors Rust `regex::RegexSet`.
@[Clone, Debug]
pub struct RegexSet {
    /// Compiled NFA programs for each pattern in the set.
    pub progs: [64]CompiledProgram,
    /// Original pattern strings in insertion order.
    pub pat_strs: [64]string,
    /// Number of active patterns (`0..=MAX_SET_PATTERNS`).
    pub count: usize,

    /// Creates a new `RegexSet` with the given slice of regular expression patterns.
    ///
    /// If any expression is invalid or exceeds the size limit, an error is returned.
    pub static fn new(exprs: []const string): RegexResult<RegexSet> {
        let cfg = SyntaxConfig.defaultConfig();
        let meta = MetaConfig.defaultConfig();
        meta.match_kind = MatchKind.All;
        meta.which_captures = WhichCaptures.None;
        return RegexSet.newWithConfig(exprs, cfg, meta);
    }

    /// Internal constructor compiling `exprs` with explicit `SyntaxConfig` and `MetaConfig`.
    pub static fn newWithConfig(
        exprs: []const string,
        cfg: SyntaxConfig,
        meta: MetaConfig,
    ): RegexResult<RegexSet> {
        if (exprs.len > MAX_SET_PATTERNS) {
            return RegexResult<RegexSet> {
                ok: false,
                value: RegexSet.empty(),
                err: RegexError.compiledTooBig(MAX_SET_PATTERNS),
            };
        }
        let set = RegexSet.empty();
        let i: usize = 0;
        while (i < exprs.len) {
            let res = compileProgram(exprs[i], cfg, meta);
            if (!res.ok) {
                return RegexResult<RegexSet> {
                    ok: false,
                    value: RegexSet.empty(),
                    err: res.err,
                };
            }
            set.progs[i] = res.value;
            set.pat_strs[i] = exprs[i];
            i = i + 1;
        }
        set.count = exprs.len;
        return RegexResult<RegexSet> {
            ok: true,
            value: set,
            err: RegexError.syntax(""),
        };
    }

    /// Creates an empty regex set, which is guaranteed to never match anything.
    pub static fn empty(): RegexSet {
        return RegexSet {
            progs: [CompiledProgram.emptyProgram(); 64],
            pat_strs: [""; 64],
            count: 0,
        };
    }

    /// Returns `true` if and only if one of the regexes in this set matches
    /// the haystack given.
    pub fn isMatch(*_, haystack: string): bool {
        return _.isMatchAt(haystack, 0);
    }

    /// Returns `true` if and only if one of the regexes in this set matches
    /// the haystack starting at byte offset `start`.
    pub fn isMatchAt(*_, haystack: string, start: usize): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (execIsMatchAt(&_.progs[i], haystack, start)) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    /// Returns the set of regular expressions that match in the given haystack.
    pub fn matches(*_, haystack: string): SetMatches {
        return _.matchesAt(haystack, 0);
    }

    /// Returns the set of regular expressions that match in `haystack`
    /// starting at byte offset `start`.
    pub fn matchesAt(*_, haystack: string, start: usize): SetMatches {
        let sm = SetMatches.empty(_.count);
        let i: usize = 0;
        while (i < _.count) {
            if (execIsMatchAt(&_.progs[i], haystack, start)) {
                sm.markMatched(i);
            }
            i = i + 1;
        }
        return sm;
    }

    /// Low-level match routine writing boolean match results into `out_matches`.
    ///
    /// Returns `true` if at least one regex in the set matched.
    pub fn matchesReadAt(*_, out_matches: []bool, haystack: string, start: usize): bool {
        let any_matched: bool = false;
        let i: usize = 0;
        while (i < _.count) {
            let m: bool = execIsMatchAt(&_.progs[i], haystack, start);
            if (i < out_matches.len) {
                out_matches[i] = m;
            }
            if (m) {
                any_matched = true;
            }
            i = i + 1;
        }
        return any_matched;
    }

    /// Deprecated alias for [`RegexSet.matchesReadAt`] (mirrors `RegexSet::read_matches_at`).
    pub fn readMatchesAt(*_, out_matches: []bool, haystack: string, start: usize): bool {
        return _.matchesReadAt(out_matches, haystack, start);
    }

    /// Returns the total number of regular expressions in this set.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns `true` if this set contains no regular expressions.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns the slice of original pattern strings in this set.
    pub fn patterns(*_): []const string {
        return _.pat_strs[0.._.count];
    }
}
