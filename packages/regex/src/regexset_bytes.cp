// Source: crates.io/regex (https://github.com/rust-lang/regex)
// Multi-pattern `&[u8]` regular expression set (`BytesRegexSet`, `BytesSetMatches`,
// `BytesSetMatchesIter`, `BytesSetMatchesIntoIter`). 1:1 port of `src/regexset/bytes.rs`.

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

/// A set of matches returned by a [`BytesRegexSet`].
///
/// Mirrors Rust `regex::bytes::SetMatches`.
@[Clone, PartialEq, Eq, Debug]
pub struct BytesSetMatches {
    /// Per-pattern match bitmask (`matched_bits[i] == true` if pattern `i` matched).
    pub matched_bits: [64]bool,
    /// Total number of patterns in the originating [`BytesRegexSet`].
    pub pattern_count: usize,
    /// Cached count of patterns that matched.
    pub match_count: usize,

    /// Creates an empty `BytesSetMatches` for `pattern_count` patterns.
    pub static fn empty(pattern_count: usize): BytesSetMatches {
        let cap: usize = pattern_count;
        if (cap > MAX_SET_PATTERNS) {
            cap = MAX_SET_PATTERNS;
        }
        return BytesSetMatches {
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
    pub fn matched(index: usize): bool {
        if (index >= _.pattern_count) {
            return false;
        }
        return _.matched_bits[index];
    }

    /// The total number of regexes in the set that created these matches.
    pub fn len(): usize {
        return _.pattern_count;
    }

    /// Returns `true` if the originating set has zero patterns.
    pub fn isEmpty(): bool {
        return _.pattern_count == 0;
    }

    /// Returns a borrowed iterator over the indices of all matching regexes.
    pub fn iter(*_): BytesSetMatchesIter {
        return BytesSetMatchesIter {
            matches: _,
            front: 0,
            back: _.pattern_count,
        };
    }

    /// Returns an owning iterator over the indices of all matching regexes.
    pub fn intoIter(): BytesSetMatchesIntoIter {
        return BytesSetMatchesIntoIter {
            matches: _,
            front: 0,
            back: _.pattern_count,
        };
    }
}

/// A borrowed iterator over the set of matches from a [`BytesRegexSet`].
///
/// Mirrors Rust `regex::bytes::SetMatchesIter<'a>`.
@[Clone, Debug]
pub struct BytesSetMatchesIter {
    /// Pointer to the underlying `BytesSetMatches`.
    pub matches: *const BytesSetMatches,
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

/// An owned iterator over the set of matches from a [`BytesRegexSet`].
///
/// Mirrors Rust `regex::bytes::SetMatchesIntoIter`.
@[Clone, Debug]
pub struct BytesSetMatchesIntoIter {
    /// Owned copy of `BytesSetMatches`.
    pub matches: BytesSetMatches,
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
/// over a `&[u8]` haystack.
///
/// Mirrors Rust `regex::bytes::RegexSet`.
@[Clone, Debug]
pub struct BytesRegexSet {
    /// Compiled NFA programs for each pattern in the set.
    pub progs: [64]CompiledProgram,
    /// Original pattern strings in insertion order.
    pub pat_strs: [64]string,
    /// Number of active patterns (`0..=MAX_SET_PATTERNS`).
    pub count: usize,

    /// Creates a new `BytesRegexSet` with the given slice of regular expression patterns.
    pub static fn new(exprs: []const string): RegexResult<BytesRegexSet> {
        let cfg = SyntaxConfig.defaultConfig();
        cfg.utf8 = false;
        let meta = MetaConfig.defaultConfig();
        meta.match_kind = MatchKind.All;
        meta.utf8_empty = false;
        meta.which_captures = WhichCaptures.None;
        return BytesRegexSet.newWithConfig(exprs, cfg, meta);
    }

    /// Internal constructor compiling `exprs` with explicit `SyntaxConfig` and `MetaConfig`.
    pub static fn newWithConfig(
        exprs: []const string,
        cfg: SyntaxConfig,
        meta: MetaConfig,
    ): RegexResult<BytesRegexSet> {
        if (exprs.len > MAX_SET_PATTERNS) {
            return RegexResult<BytesRegexSet> {
                ok: false,
                value: BytesRegexSet.empty(),
                err: RegexError.compiledTooBig(MAX_SET_PATTERNS),
            };
        }
        let set = BytesRegexSet.empty();
        let i: usize = 0;
        while (i < exprs.len) {
            let res = compileProgram(exprs[i], cfg, meta);
            if (!res.ok) {
                return RegexResult<BytesRegexSet> {
                    ok: false,
                    value: BytesRegexSet.empty(),
                    err: res.err,
                };
            }
            set.progs[i] = res.value;
            set.pat_strs[i] = exprs[i];
            i = i + 1;
        }
        set.count = exprs.len;
        return RegexResult<BytesRegexSet> {
            ok: true,
            value: set,
            err: RegexError.syntax(""),
        };
    }

    /// Creates an empty bytes regex set, which never matches anything.
    pub static fn empty(): BytesRegexSet {
        return BytesRegexSet {
            progs: [CompiledProgram.emptyProgram(); 64],
            pat_strs: [""; 64],
            count: 0,
        };
    }

    /// Returns `true` if and only if one of the regexes in this set matches `haystack`.
    pub fn isMatch(*_, haystack: []const u8): bool {
        return _.isMatchAt(haystack, 0);
    }

    /// Returns `true` if one of the regexes in this set matches `haystack` starting at `start`.
    pub fn isMatchAt(*_, haystack: []const u8, start: usize): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (execIsMatchAt(&_.progs[i], haystack, start)) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    /// Returns the set of regular expressions that match in `haystack`.
    pub fn matches(*_, haystack: []const u8): BytesSetMatches {
        return _.matchesAt(haystack, 0);
    }

    /// Returns the set of regular expressions that match in `haystack` starting at `start`.
    pub fn matchesAt(*_, haystack: []const u8, start: usize): BytesSetMatches {
        let sm = BytesSetMatches.empty(_.count);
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
    pub fn matchesReadAt(*_, out_matches: []bool, haystack: []const u8, start: usize): bool {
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

    /// Deprecated alias for [`BytesRegexSet.matchesReadAt`].
    pub fn readMatchesAt(*_, out_matches: []bool, haystack: []const u8, start: usize): bool {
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
