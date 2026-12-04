// Source: crates.io/regex (https://github.com/rust-lang/regex)
// Unicode `&str` regular expression API (`Regex`, `Match`, `Captures`, `CaptureLocations`,
// `Matches`, `CaptureMatches`, `Split`, `SplitN`, `CaptureNames`, `SubCaptureMatches`,
// and migrated `regex!` macro). 1:1 port of `src/regex/string.rs`.

import {
    RegexError,
    RegexResult,
    DisplayFmt,
    DebugFmt,
    writeBytesToBuf,
    strEquals,
} from "./error.cp";
import {
    CompiledProgram,
    SyntaxConfig,
    MetaConfig,
    MatchKind,
    WhichCaptures,
    SlotTable,
    Span,
    NO_SLOT,
    compileProgram,
    execCapturesAt,
    execFindAt,
    execIsMatchAt,
    execShortestMatchAt,
    nextUtf8CharLen,
} from "./engine.cp";
import {
    CaptureContext,
    Replacer,
    StrReplacer,
    expandCaptureTemplate,
} from "./replacer.cp";

const FEATURE_UNICODE: bool = true;
const FEATURE_PERF: bool = true;

/// Lazy-initialized compiled [`Regex`] backing the migrated `regex!` macro.
///
/// Mirrors `$crate::__private::Lazy<$crate::Regex>` in Rust `regex/src/regex/string.rs`.
@[Debug]
pub struct LazyRegex {
    /// Original pattern string literal.
    pub pattern: string,
    /// Whether `compiled` has been initialized.
    pub initialized: bool,
    /// Cached compiled `Regex`.
    pub compiled: Regex,

    /// Creates an uninitialized lazy regex handle for `pattern`.
    pub static fn new(pattern: string): LazyRegex {
        return LazyRegex {
            pattern: pattern,
            initialized: false,
            compiled: Regex.fromProgram(CompiledProgram.emptyProgram()),
        };
    }

    /// Compiles the pattern on first access and returns a pointer to the cached [`Regex`].
    pub fn get(*_): *const Regex {
        if (!_.initialized) {
            let res = Regex.new(_.pattern);
            if (res.ok) {
                _.compiled = res.value;
            }
            _.initialized = true;
        }
        return &_.compiled;
    }
}

/// Migrated from Rust `macro_rules! regex!` in `src/regex/string.rs`.
///
/// Generates a lazy-compiled [`Regex`] accessor method on a target struct for
/// convenient zero-boilerplate pattern construction.
macro RegexLit(target) {
    pub fn getRegex(*_): *const Regex {
        return _.lazy.get();
    }
}

/// Represents a single match of a regex in a haystack.
///
/// A `Match` contains both the start and end byte offsets of the match and the
/// actual substring corresponding to the range of those byte offsets. It is
/// guaranteed that `start <= end`. When `start == end`, the match is empty.
///
/// Mirrors Rust `regex::Match<'h>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Match {
    /// The full haystack string that was searched.
    pub haystack: string,
    /// Inclusive starting byte offset of the match.
    pub start_pos: usize,
    /// Exclusive ending byte offset of the match.
    pub end_pos: usize,

    /// Creates a new `Match` from `haystack` and `[start_off, end_off)` byte bounds.
    pub static fn new(haystack: string, start_off: usize, end_off: usize): Match {
        return Match {
            haystack: haystack,
            start_pos: start_off,
            end_pos: end_off,
        };
    }

    /// Returns the byte offset of the start of the match in the haystack.
    ///
    /// The start of the match corresponds to the position where the match
    /// begins and includes the first byte in the match.
    pub fn start(): usize {
        return _.start_pos;
    }

    /// Returns the byte offset of the end of the match in the haystack.
    ///
    /// The end of the match corresponds to the byte immediately following the
    /// last byte in the match.
    pub fn end(): usize {
        return _.end_pos;
    }

    /// Returns `true` if and only if this match has a length of zero.
    pub fn isEmpty(): bool {
        return _.start_pos == _.end_pos;
    }

    /// Returns the length, in bytes, of this match.
    pub fn len(): usize {
        if (_.end_pos <= _.start_pos) {
            return 0;
        }
        return _.end_pos - _.start_pos;
    }

    /// Returns the range over the starting and ending byte offsets of the match.
    pub fn range(): Span {
        return Span.new(_.start_pos, _.end_pos);
    }

    /// Returns the substring of the haystack that matched.
    pub fn asStr(): string {
        return _.haystack[_.start_pos.._.end_pos];
    }
}

/// Low-level representation of the byte offsets of each capture group.
///
/// You can think of this as a lower-level [`Captures`], where this type does
/// not support named capturing groups directly and it does not borrow the
/// haystack that these offsets were matched on.
///
/// Primarily, this type is useful when using the lower-level
/// [`Regex.capturesRead`] APIs, which permit amortizing the allocation in
/// which capture match locations are stored.
///
/// Mirrors Rust `regex::CaptureLocations`.
@[Clone, Debug]
pub struct CaptureLocations {
    /// Underlying slot table holding `[start, end)` byte offsets.
    pub slots: SlotTable,

    /// Creates a new empty `CaptureLocations` for `group_len` capture groups.
    pub static fn empty(group_len: usize): CaptureLocations {
        return CaptureLocations {
            slots: SlotTable.empty(group_len),
        };
    }

    /// Returns the start and end positions of the Nth capture group.
    ///
    /// Returns `null` if `i` is not a valid capture group or if the capture
    /// group did not match anything. The positions returned are *always* byte
    /// indices with respect to the original haystack matched.
    pub fn get(i: usize): Span? {
        return _.slots.getSpan(i);
    }

    /// Returns the total number of capture groups (even if they didn't match).
    ///
    /// This is always at least `1` since every regex has at least `1` capturing
    /// group that corresponds to the entire match.
    pub fn len(): usize {
        return _.slots.group_len;
    }

    /// An alias for the [`CaptureLocations.get`] method for backwards
    /// compatibility (mirrors deprecated `CaptureLocations::pos`).
    pub fn pos(i: usize): Span? {
        return _.get(i);
    }
}

/// A type alias for [`CaptureLocations`] for backwards compatibility.
pub type Locations = CaptureLocations;

/// Represents the capture groups for a single match.
///
/// Capture groups refer to parts of a regex enclosed in parentheses. They can
/// be optionally named. The purpose of capture groups is to be able to
/// reference different parts of a match based on the original pattern.
///
/// Mirrors Rust `regex::Captures<'h>`.
@[Clone, Debug]
pub struct Captures {
    /// The full haystack string that was matched against.
    pub haystack: string,
    /// Matched capture group slots.
    pub slots: SlotTable,
    /// Pointer to the compiled program (for named capture group lookup).
    pub prog: *const CompiledProgram,

    /// Returns the [`Match`] associated with the capture group at index `i`.
    ///
    /// If `i` does not correspond to a capture group, or if the capture group
    /// did not participate in the match, then `null` is returned.
    pub fn get(i: usize): Match? {
        if (sp := _.slots.getSpan(i)) {
            return Match.new(_.haystack, sp.start, sp.end);
        }
        return null;
    }

    /// Returns the [`Match`] for the entire regular expression (group `0`).
    ///
    /// Note that this is equivalent to `caps.get(0)`, except that it always
    /// returns a `Match` directly since group 0 is always present.
    pub fn getMatch(): Match {
        if (sp := _.slots.getSpan(0)) {
            return Match.new(_.haystack, sp.start, sp.end);
        }
        return Match.new(_.haystack, 0, 0);
    }

    /// Returns the [`Match`] associated with the capture group named `group_name`.
    ///
    /// If `group_name` isn't a valid capture group or it didn't match anything,
    /// then `null` is returned.
    pub fn name(group_name: string): Match? {
        if (idx := _.prog.findGroupByName(group_name)) {
            return _.get(idx);
        }
        return null;
    }

    /// Extracts the full match and up to `out.len` capture group strings into `out`.
    ///
    /// Returns the full match string and writes each non-null capture group
    /// (`1..=out.len`) into `out`, returning the number of extracted groups.
    ///
    /// Mirrors `Captures::extract<const N: usize>(&self) -> (&'h str, [&'h str; N])`.
    pub fn extract(out: []string): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < out.len) {
            if (m := _.get(i + 1)) {
                out[i] = m.asStr();
                count = count + 1;
            } else {
                out[i] = "";
            }
            i = i + 1;
        }
        return count;
    }

    /// Expands all instances of `$ref` in `replacement` to the corresponding
    /// capture group match in `self`, and writes them into `dst[dst_pos..]`.
    ///
    /// Returns the new write cursor position in `dst`.
    pub fn expand(replacement: string, dst: []u8, dst_pos: usize): usize {
        let ctx = CaptureContext {
            haystack: _.haystack,
            slots: _.slots,
            prog: _.prog,
        };
        return expandCaptureTemplate(&ctx, replacement, dst, dst_pos);
    }

    /// Returns an iterator that yields all capture groups in order of their
    /// opening parenthesis in the regex.
    pub fn iter(): SubCaptureMatches {
        return SubCaptureMatches {
            haystack: _.haystack,
            slots: _.slots,
            next_idx: 0,
        };
    }

    /// Returns the total number of capture groups (even if they didn't match).
    ///
    /// This is always at least `1`, since every regex has at least one capture
    /// group that corresponds to the full match.
    pub fn len(): usize {
        return _.slots.group_len;
    }

    /// Indexes a capture group by position `i`, returning `""` if unmatched.
    ///
    /// Mirrors `Index<usize> for Captures`.
    pub fn at(i: usize): string {
        if (m := _.get(i)) {
            return m.asStr();
        }
        return "";
    }

    /// Indexes a capture group by `group_name`, returning `""` if unmatched.
    ///
    /// Mirrors `Index<&str> for Captures`.
    pub fn atName(group_name: string): string {
        if (m := _.name(group_name)) {
            return m.asStr();
        }
        return "";
    }
}

/// An iterator over all non-overlapping matches in a haystack.
///
/// Mirrors Rust `regex::Matches<'r, 'h>`.
@[Debug]
pub struct Matches {
    /// Pointer to the compiled program.
    pub prog: *const CompiledProgram,
    /// Full haystack string.
    pub haystack: string,
    /// Current search start offset.
    pub pos: usize,
    /// Previous match end offset (used to handle empty matches cleanly).
    pub last_end: usize,
    /// Whether we have already yielded an empty match at `haystack.len`.
    pub done: bool,

    /// Advances the iterator and returns the next non-overlapping [`Match`], or `null`.
    pub fn next(*_): Match? {
        if (_.done || _.pos > _.haystack.len) {
            _.done = true;
            return null;
        }
        let sp_opt = execFindAt(_.prog, _.haystack, _.pos);
        if (sp := sp_opt) {
            if (sp.start == sp.end) {
                if (sp.end >= _.haystack.len) {
                    _.done = true;
                } else {
                    let step: usize = nextUtf8CharLen(_.haystack, sp.end);
                    _.pos = sp.end + (if (step > 0) step else 1);
                }
            } else {
                _.pos = sp.end;
            }
            _.last_end = sp.end;
            return Match.new(_.haystack, sp.start, sp.end);
        }
        _.done = true;
        return null;
    }

    /// Consumes the iterator and counts the total number of matches.
    pub fn count(*_): usize {
        let n: usize = 0;
        while (_.next() != null) {
            n = n + 1;
        }
        return n;
    }
}

/// An iterator over all non-overlapping capture matches in a haystack.
///
/// Mirrors Rust `regex::CaptureMatches<'r, 'h>`.
@[Debug]
pub struct CaptureMatches {
    /// Pointer to the compiled program.
    pub prog: *const CompiledProgram,
    /// Full haystack string.
    pub haystack: string,
    /// Current search start offset.
    pub pos: usize,
    /// Whether the iterator is exhausted.
    pub done: bool,

    /// Advances the iterator and returns the next non-overlapping [`Captures`], or `null`.
    pub fn next(*_): Captures? {
        if (_.done || _.pos > _.haystack.len) {
            _.done = true;
            return null;
        }
        let slots = SlotTable.empty(_.prog.group_len);
        if (execCapturesAt(_.prog, _.haystack, _.pos, &slots)) {
            if (sp := slots.getSpan(0)) {
                if (sp.start == sp.end) {
                    if (sp.end >= _.haystack.len) {
                        _.done = true;
                    } else {
                        let step: usize = nextUtf8CharLen(_.haystack, sp.end);
                        _.pos = sp.end + (if (step > 0) step else 1);
                    }
                } else {
                    _.pos = sp.end;
                }
                return Captures {
                    haystack: _.haystack,
                    slots: slots,
                    prog: _.prog,
                };
            }
        }
        _.done = true;
        return null;
    }

    /// Consumes the iterator and counts the total number of capture matches.
    pub fn count(*_): usize {
        let n: usize = 0;
        while (_.next() != null) {
            n = n + 1;
        }
        return n;
    }
}

/// An iterator over all substrings delimited by a regex match.
///
/// Mirrors Rust `regex::Split<'r, 'h>`.
@[Debug]
pub struct Split {
    /// Underlying match iterator.
    pub finder: Matches,
    /// Byte offset immediately following the end of the previous match.
    pub last: usize,
    /// Whether the trailing slice after the final match has been yielded.
    pub finished: bool,

    /// Returns the next substring delimited by a match, or `null` when exhausted.
    pub fn next(*_): string? {
        if (_.finished) {
            return null;
        }
        if (m := _.finder.next()) {
            let chunk: string = _.finder.haystack[_.last..m.start()];
            _.last = m.end();
            return chunk;
        }
        _.finished = true;
        return _.finder.haystack[_.last.._.finder.haystack.len];
    }
}

/// An iterator over at most `N` substrings delimited by a regex match.
///
/// The last substring yielded by this iterator will be whatever remains after
/// `N - 1` splits have occurred.
///
/// Mirrors Rust `regex::SplitN<'r, 'h>`.
@[Debug]
pub struct SplitN {
    /// Underlying unlimited split iterator.
    pub splits: Split,
    /// Remaining number of substrings to yield.
    pub limit: usize,

    /// Returns the next delimited substring (at most `limit` total), or `null`.
    pub fn next(*_): string? {
        if (_.limit == 0) {
            return null;
        }
        _.limit = _.limit - 1;
        if (_.limit > 0) {
            return _.splits.next();
        }
        if (_.splits.finished) {
            return null;
        }
        _.splits.finished = true;
        return _.splits.finder.haystack[_.splits.last.._.splits.finder.haystack.len];
    }
}

/// An iterator over the names of all capture groups in a regex.
///
/// Each element is either the capture group's name or `null` for unnamed groups
/// (including group `0`).
///
/// Mirrors Rust `regex::CaptureNames<'r>`.
@[Clone, Debug]
pub struct CaptureNames {
    /// Pointer to the compiled program.
    pub prog: *const CompiledProgram,
    /// Current capture group index.
    pub idx: usize,

    /// Returns the next capture group's optional name, or `null` when exhausted.
    ///
    /// Note: to distinguish between an unnamed group and end-of-iteration,
    /// check `hasNext()` or `len() > 0`.
    pub fn hasNext(): bool {
        return _.idx < _.prog.group_len;
    }

    /// Advances the iterator and returns the group name (`""` if unnamed).
    pub fn next(*_): string? {
        if (_.idx >= _.prog.group_len) {
            return null;
        }
        let entry = _.prog.group_names[_.idx];
        _.idx = _.idx + 1;
        if (entry.has_name) {
            return entry.name;
        }
        return "";
    }

    /// Returns the exact number of remaining capture group names.
    pub fn len(): usize {
        if (_.idx >= _.prog.group_len) {
            return 0;
        }
        return _.prog.group_len - _.idx;
    }
}

/// An iterator over all capture group matches in a single [`Captures`] value.
///
/// Mirrors Rust `regex::SubCaptureMatches<'c, 'h>`.
@[Clone, Debug]
pub struct SubCaptureMatches {
    /// The full haystack string.
    pub haystack: string,
    /// Matched capture group slots.
    pub slots: SlotTable,
    /// Current group index.
    pub next_idx: usize,

    /// Returns `true` if there are remaining capture groups to inspect.
    pub fn hasNext(): bool {
        return _.next_idx < _.slots.group_len;
    }

    /// Advances the iterator and returns the next capture group [`Match`], or `null` if unmatched/done.
    pub fn next(*_): Match? {
        if (_.next_idx >= _.slots.group_len) {
            return null;
        }
        let i: usize = _.next_idx;
        _.next_idx = i + 1;
        if (sp := _.slots.getSpan(i)) {
            return Match.new(_.haystack, sp.start, sp.end);
        }
        return null;
    }

    /// Returns the exact number of remaining capture groups.
    pub fn len(): usize {
        if (_.next_idx >= _.slots.group_len) {
            return 0;
        }
        return _.slots.group_len - _.next_idx;
    }
}

/// A compiled regular expression for searching Unicode `&str` haystacks.
///
/// A `Regex` can be used to search haystacks, split haystacks into substrings,
/// or replace substrings in a haystack with a different substring. All
/// positions returned are **byte offsets** guaranteed to lie on UTF-8 character
/// boundaries.
///
/// Mirrors Rust `regex::Regex`.
@[Clone, Debug]
pub struct Regex {
    /// Compiled Thompson NFA program.
    pub prog: CompiledProgram,

    /// Wraps an already-compiled [`CompiledProgram`] into a [`Regex`].
    pub static fn fromProgram(prog: CompiledProgram): Regex {
        return Regex { prog: prog };
    }

    /// Compiles a regular expression. Once compiled, it can be used repeatedly
    /// to search, split or replace text in a haystack.
    ///
    /// If an invalid expression is given, then an error is returned.
    pub static fn new(re: string): RegexResult<Regex> {
        let cfg = SyntaxConfig.defaultConfig();
        let meta = MetaConfig.defaultConfig();
        let compiled = compileProgram(re, cfg, meta);
        if (!compiled.ok) {
            return RegexResult<Regex> {
                ok: false,
                value: Regex.fromProgram(CompiledProgram.emptyProgram()),
                err: compiled.err,
            };
        }
        return RegexResult<Regex> {
            ok: true,
            value: Regex.fromProgram(compiled.value),
            err: RegexError.syntax(""),
        };
    }

    /// Parses a string into a [`Regex`] (mirrors `core::str::FromStr`).
    pub static fn fromStr(s: string): RegexResult<Regex> {
        return Regex.new(s);
    }

    /// Returns `true` if and only if there is a match for the regex anywhere
    /// in the haystack given.
    pub fn isMatch(*_, haystack: string): bool {
        return _.isMatchAt(haystack, 0);
    }

    /// This routine searches for the first match of this regex in the haystack
    /// given, and if found, returns not only the start and end byte offsets,
    /// but also the matching substring.
    pub fn find(*_, haystack: string): Match? {
        return _.findAt(haystack, 0);
    }

    /// Returns an iterator that yields successive non-overlapping matches in
    /// the given haystack.
    pub fn findIter(*_, haystack: string): Matches {
        return Matches {
            prog: &_.prog,
            haystack: haystack,
            pos: 0,
            last_end: 0,
            done: false,
        };
    }

    /// Searches the haystack for the first match and returns the capture group
    /// matches in a [`Captures`] value.
    pub fn captures(*_, haystack: string): Captures? {
        return _.capturesAt(haystack, 0);
    }

    /// Returns an iterator that yields successive non-overlapping [`Captures`]
    /// in the given haystack.
    pub fn capturesIter(*_, haystack: string): CaptureMatches {
        return CaptureMatches {
            prog: &_.prog,
            haystack: haystack,
            pos: 0,
            done: false,
        };
    }

    /// Returns an iterator of substrings of `haystack` separated by a match of
    /// the regex.
    pub fn split(*_, haystack: string): Split {
        return Split {
            finder: _.findIter(haystack),
            last: 0,
            finished: false,
        };
    }

    /// Returns an iterator of at most `limit` substrings of `haystack`
    /// separated by a match of the regex.
    pub fn splitn(*_, haystack: string, limit: usize): SplitN {
        return SplitN {
            splits: _.split(haystack),
            limit: limit,
        };
    }

    /// Replaces the leftmost-first match with `rep` into `dst`, returning the
    /// total number of bytes written.
    ///
    /// Supports `$0`, `$1`, `$name`, `${name}`, and `$$` expansion.
    pub fn replace(*_, haystack: string, rep: string, dst: []u8): usize {
        let r = StrReplacer.new(rep);
        return _.replacenWith(haystack, 1, &r, dst);
    }

    /// Replaces all non-overlapping matches in `haystack` with `rep` into `dst`,
    /// returning the total number of bytes written.
    pub fn replaceAll(*_, haystack: string, rep: string, dst: []u8): usize {
        let r = StrReplacer.new(rep);
        return _.replacenWith(haystack, 0, &r, dst);
    }

    /// Replaces at most `limit` non-overlapping matches in `haystack` with `rep`
    /// into `dst`, returning the total number of bytes written.
    ///
    /// If `limit == 0`, all non-overlapping matches are replaced.
    pub fn replacen(*_, haystack: string, limit: usize, rep: string, dst: []u8): usize {
        let r = StrReplacer.new(rep);
        return _.replacenWith(haystack, limit, &r, dst);
    }

    /// Generic replacement of at most `limit` matches using any [`Replacer`]
    /// implementation `rep`, writing into `dst` and returning bytes written.
    ///
    /// If `limit == 0`, all non-overlapping matches are replaced.
    pub fn replacenWith<R>(*_, haystack: string, limit: usize, rep: *R, dst: []u8): usize {
        // Fast path: if replacer has no capture expansion, use `findIter`
        if (lit := rep.noExpansion()) {
            let it = _.findIter(haystack);
            let out: usize = 0;
            let last_match: usize = 0;
            let count: usize = 0;
            while (true) {
                if (limit > 0 && count >= limit) {
                    break;
                }
                if (m := it.next()) {
                    out = writeBytesToBuf(dst, out, haystack[last_match..m.start()]);
                    out = writeBytesToBuf(dst, out, lit);
                    last_match = m.end();
                    count = count + 1;
                } else {
                    break;
                }
            }
            out = writeBytesToBuf(dst, out, haystack[last_match..haystack.len]);
            return out;
        }

        // General path: expand captures for each match
        let cit = _.capturesIter(haystack);
        let out: usize = 0;
        let last_match: usize = 0;
        let count: usize = 0;
        while (true) {
            if (limit > 0 && count >= limit) {
                break;
            }
            if (caps := cit.next()) {
                let m = caps.getMatch();
                out = writeBytesToBuf(dst, out, haystack[last_match..m.start()]);
                let ctx = CaptureContext {
                    haystack: haystack,
                    slots: caps.slots,
                    prog: &_.prog,
                };
                out = rep.replaceAppend(&ctx, dst, out);
                last_match = m.end();
                count = count + 1;
            } else {
                break;
            }
        }
        out = writeBytesToBuf(dst, out, haystack[last_match..haystack.len]);
        return out;
    }

    /// Returns the end byte offset of the shortest match in `haystack`, or `null`.
    @cfg(FEATURE_PERF)
    pub fn shortestMatch(*_, haystack: string): usize? {
        return _.shortestMatchAt(haystack, 0);
    }

    /// Returns the end byte offset of the shortest match in `haystack` starting
    /// at byte offset `start`, or `null`.
    @cfg(FEATURE_PERF)
    pub fn shortestMatchAt(*_, haystack: string, start: usize): usize? {
        return execShortestMatchAt(&_.prog, haystack, start);
    }

    /// Returns `true` if there is a match in `haystack` starting at byte offset `start`.
    pub fn isMatchAt(*_, haystack: string, start: usize): bool {
        return execIsMatchAt(&_.prog, haystack, start);
    }

    /// Searches for the first match in `haystack` starting at byte offset `start`.
    pub fn findAt(*_, haystack: string, start: usize): Match? {
        if (sp := execFindAt(&_.prog, haystack, start)) {
            return Match.new(haystack, sp.start, sp.end);
        }
        return null;
    }

    /// Searches for the first capture match in `haystack` starting at byte offset `start`.
    pub fn capturesAt(*_, haystack: string, start: usize): Captures? {
        let slots = SlotTable.empty(_.prog.group_len);
        if (execCapturesAt(&_.prog, haystack, start, &slots)) {
            return Captures {
                haystack: haystack,
                slots: slots,
                prog: &_.prog,
            };
        }
        return null;
    }

    /// Low-level capture search writing offsets into a caller-supplied [`CaptureLocations`].
    pub fn capturesRead(*_, locs: *CaptureLocations, haystack: string): Match? {
        return _.capturesReadAt(locs, haystack, 0);
    }

    /// Low-level capture search starting at `start`, writing offsets into `locs`.
    pub fn capturesReadAt(*_, locs: *CaptureLocations, haystack: string, start: usize): Match? {
        if (execCapturesAt(&_.prog, haystack, start, &locs.slots)) {
            if (sp := locs.slots.getSpan(0)) {
                return Match.new(haystack, sp.start, sp.end);
            }
        }
        return null;
    }

    /// Deprecated alias for [`Regex.capturesReadAt`] (mirrors `Regex::read_captures_at`).
    pub fn readCapturesAt(*_, locs: *CaptureLocations, haystack: string, start: usize): Match? {
        return _.capturesReadAt(locs, haystack, start);
    }

    /// Returns the original string of this regex.
    pub fn asStr(): string {
        return _.prog.pattern;
    }

    /// Returns an iterator over the capture names in this regex.
    pub fn captureNames(*_): CaptureNames {
        return CaptureNames {
            prog: &_.prog,
            idx: 0,
        };
    }

    /// Returns the number of capture groups in this regex (always `>= 1`).
    pub fn capturesLen(): usize {
        return _.prog.group_len;
    }

    /// Returns the total number of capturing groups that appear in every
    /// possible match, or `null` if some groups are optional.
    pub fn staticCapturesLen(): usize? {
        return _.prog.staticCapturesLen();
    }

    /// Returns a fresh empty [`CaptureLocations`] sized for this regex.
    pub fn captureLocations(): CaptureLocations {
        return CaptureLocations.empty(_.prog.group_len);
    }

    /// Deprecated alias for [`Regex.captureLocations`] (mirrors `Regex::locations`).
    pub fn locations(): CaptureLocations {
        return _.captureLocations();
    }

    /// Formats the original pattern string into `buf` (`Display`).
    pub fn fmtDisplay(buf: []u8): usize {
        return writeBytesToBuf(buf, 0, _.prog.pattern);
    }

    /// Formats the original pattern string into `buf` (`Debug`).
    pub fn fmtDebug(buf: []u8): usize {
        return writeBytesToBuf(buf, 0, _.prog.pattern);
    }
}

impl DisplayFmt for Regex {
    fn fmtDisplay(buf: []u8): usize {
        return _.fmtDisplay(buf);
    }
}

impl DebugFmt for Regex {
    fn fmtDebug(buf: []u8): usize {
        return _.fmtDebug(buf);
    }
}
