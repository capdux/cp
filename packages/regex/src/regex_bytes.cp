// Source: crates.io/regex (https://github.com/rust-lang/regex)
// Arbitrary-bytes `&[u8]` regular expression API (`BytesRegex`, `BytesMatch`,
// `BytesCaptures`, `BytesCaptureLocations`, `BytesMatches`, `BytesCaptureMatches`,
// `BytesSplit`, `BytesSplitN`, `BytesCaptureNames`, `BytesSubCaptureMatches`,
// and migrated `__bytes_regex!` macro). 1:1 port of `src/regex/bytes.rs`.

import {
    RegexError,
    RegexResult,
    DisplayFmt,
    DebugFmt,
    writeBytesToBuf,
} from "./error.cp";
import {
    CompiledProgram,
    SyntaxConfig,
    MetaConfig,
    SlotTable,
    Span,
    compileProgram,
    execCapturesAt,
    execFindAt,
    execIsMatchAt,
    execShortestMatchAt,
} from "./engine.cp";
import {
    CaptureContext,
    BytesReplacer,
    BytesSliceReplacer,
    expandCaptureTemplate,
} from "./replacer.cp";

const FEATURE_UNICODE: bool = true;
const FEATURE_PERF: bool = true;

/// Lazy-initialized compiled [`BytesRegex`] backing the migrated `__bytes_regex!` macro.
///
/// Mirrors `$crate::__private::Lazy<$crate::bytes::Regex>` in Rust `regex/src/regex/bytes.rs`.
@[Debug]
pub struct LazyBytesRegex {
    /// Original pattern string literal.
    pub pattern: string,
    /// Whether `compiled` has been initialized.
    pub initialized: bool,
    /// Cached compiled `BytesRegex`.
    pub compiled: BytesRegex,

    /// Creates an uninitialized lazy bytes regex handle for `pattern`.
    pub static fn new(pattern: string): LazyBytesRegex {
        return LazyBytesRegex {
            pattern: pattern,
            initialized: false,
            compiled: BytesRegex.fromProgram(CompiledProgram.emptyProgram()),
        };
    }

    /// Compiles the pattern on first access and returns a pointer to the cached [`BytesRegex`].
    pub fn get(*_): *const BytesRegex {
        if (!_.initialized) {
            let res = BytesRegex.new(_.pattern);
            if (res.ok) {
                _.compiled = res.value;
            }
            _.initialized = true;
        }
        return &_.compiled;
    }
}

/// Migrated from Rust `macro_rules! __bytes_regex!` in `src/regex/bytes.rs`.
///
/// Generates a lazy-compiled [`BytesRegex`] accessor method on a target struct.
macro BytesRegexLit(target) {
    pub fn getBytesRegex(*_): *const BytesRegex {
        return _.lazy.get();
    }
}

/// Represents a single match of a regex in a `&[u8]` haystack.
///
/// Unlike [`Match`], byte offsets returned by `BytesMatch` are not required to
/// fall on UTF-8 character boundaries when Unicode mode is disabled.
///
/// Mirrors Rust `regex::bytes::Match<'h>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BytesMatch {
    /// The full byte-slice haystack that was searched.
    pub haystack: []const u8,
    /// Inclusive starting byte offset of the match.
    pub start_pos: usize,
    /// Exclusive ending byte offset of the match.
    pub end_pos: usize,

    /// Creates a new `BytesMatch` from `haystack` and `[start_off, end_off)` byte bounds.
    pub static fn new(haystack: []const u8, start_off: usize, end_off: usize): BytesMatch {
        return BytesMatch {
            haystack: haystack,
            start_pos: start_off,
            end_pos: end_off,
        };
    }

    /// Returns the byte offset of the start of the match in the haystack.
    pub fn start(): usize {
        return _.start_pos;
    }

    /// Returns the byte offset of the end of the match in the haystack.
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

    /// Returns the matched sub-slice of bytes from the haystack.
    pub fn asBytes(): []const u8 {
        return _.haystack[_.start_pos.._.end_pos];
    }
}

/// Low-level representation of the byte offsets of each capture group for
/// [`BytesRegex`].
///
/// Mirrors Rust `regex::bytes::CaptureLocations`.
@[Clone, Debug]
pub struct BytesCaptureLocations {
    /// Underlying slot table holding `[start, end)` byte offsets.
    pub slots: SlotTable,

    /// Creates a new empty `BytesCaptureLocations` for `group_len` capture groups.
    pub static fn empty(group_len: usize): BytesCaptureLocations {
        return BytesCaptureLocations {
            slots: SlotTable.empty(group_len),
        };
    }

    /// Returns the start and end positions of the Nth capture group, or `null`.
    pub fn get(i: usize): Span? {
        return _.slots.getSpan(i);
    }

    /// Returns the total number of capture groups (always `>= 1`).
    pub fn len(): usize {
        return _.slots.group_len;
    }

    /// Deprecated alias for [`BytesCaptureLocations.get`].
    pub fn pos(i: usize): Span? {
        return _.get(i);
    }
}

/// Type alias for [`BytesCaptureLocations`] for backwards compatibility.
pub type BytesLocations = BytesCaptureLocations;

/// Represents the capture groups for a single match in a `&[u8]` haystack.
///
/// Mirrors Rust `regex::bytes::Captures<'h>`.
@[Clone, Debug]
pub struct BytesCaptures {
    /// The full byte-slice haystack that was matched against.
    pub haystack: []const u8,
    /// Matched capture group slots.
    pub slots: SlotTable,
    /// Pointer to the compiled program (for named capture group lookup).
    pub prog: *const CompiledProgram,

    /// Returns the [`BytesMatch`] associated with capture group `i`, or `null`.
    pub fn get(i: usize): BytesMatch? {
        if (sp := _.slots.getSpan(i)) {
            return BytesMatch.new(_.haystack, sp.start, sp.end);
        }
        return null;
    }

    /// Returns the [`BytesMatch`] for the entire regular expression (group `0`).
    pub fn getMatch(): BytesMatch {
        if (sp := _.slots.getSpan(0)) {
            return BytesMatch.new(_.haystack, sp.start, sp.end);
        }
        return BytesMatch.new(_.haystack, 0, 0);
    }

    /// Returns the [`BytesMatch`] associated with named capture group `group_name`, or `null`.
    pub fn name(group_name: string): BytesMatch? {
        if (idx := _.prog.findGroupByName(group_name)) {
            return _.get(idx);
        }
        return null;
    }

    /// Extracts up to `out.len` capture group byte slices into `out`,
    /// returning the number of matched groups extracted.
    pub fn extract(out: [][]const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < out.len) {
            if (m := _.get(i + 1)) {
                out[i] = m.asBytes();
                count = count + 1;
            } else {
                out[i] = _.haystack[0..0];
            }
            i = i + 1;
        }
        return count;
    }

    /// Expands all `$ref` references in `replacement` using this capture match
    /// and writes the result into `dst[dst_pos..]`, returning the new cursor.
    pub fn expand(replacement: []const u8, dst: []u8, dst_pos: usize): usize {
        let ctx = CaptureContext {
            haystack: _.haystack,
            slots: _.slots,
            prog: _.prog,
        };
        return expandCaptureTemplate(&ctx, replacement, dst, dst_pos);
    }

    /// Returns an iterator over all capture group matches in order.
    pub fn iter(): BytesSubCaptureMatches {
        return BytesSubCaptureMatches {
            haystack: _.haystack,
            slots: _.slots,
            next_idx: 0,
        };
    }

    /// Returns the total number of capture groups (always `>= 1`).
    pub fn len(): usize {
        return _.slots.group_len;
    }

    /// Indexes capture group `i`, returning an empty byte slice if unmatched.
    pub fn at(i: usize): []const u8 {
        if (m := _.get(i)) {
            return m.asBytes();
        }
        return _.haystack[0..0];
    }

    /// Indexes capture group `group_name`, returning an empty byte slice if unmatched.
    pub fn atName(group_name: string): []const u8 {
        if (m := _.name(group_name)) {
            return m.asBytes();
        }
        return _.haystack[0..0];
    }
}

/// An iterator over all non-overlapping matches in a `&[u8]` haystack.
///
/// Mirrors Rust `regex::bytes::Matches<'r, 'h>`.
@[Debug]
pub struct BytesMatches {
    /// Pointer to the compiled program.
    pub prog: *const CompiledProgram,
    /// Full byte-slice haystack.
    pub haystack: []const u8,
    /// Current search start offset.
    pub pos: usize,
    /// Previous match end offset.
    pub last_end: usize,
    /// Whether the iterator is exhausted.
    pub done: bool,

    /// Advances the iterator and returns the next non-overlapping [`BytesMatch`], or `null`.
    pub fn next(*_): BytesMatch? {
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
                    _.pos = sp.end + 1;
                }
            } else {
                _.pos = sp.end;
            }
            _.last_end = sp.end;
            return BytesMatch.new(_.haystack, sp.start, sp.end);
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

/// An iterator over all non-overlapping capture matches in a `&[u8]` haystack.
///
/// Mirrors Rust `regex::bytes::CaptureMatches<'r, 'h>`.
@[Debug]
pub struct BytesCaptureMatches {
    /// Pointer to the compiled program.
    pub prog: *const CompiledProgram,
    /// Full byte-slice haystack.
    pub haystack: []const u8,
    /// Current search start offset.
    pub pos: usize,
    /// Whether the iterator is exhausted.
    pub done: bool,

    /// Advances the iterator and returns the next [`BytesCaptures`], or `null`.
    pub fn next(*_): BytesCaptures? {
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
                        _.pos = sp.end + 1;
                    }
                } else {
                    _.pos = sp.end;
                }
                return BytesCaptures {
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

/// An iterator over all byte sub-slices delimited by a [`BytesRegex`] match.
///
/// Mirrors Rust `regex::bytes::Split<'r, 'h>`.
@[Debug]
pub struct BytesSplit {
    /// Underlying bytes match iterator.
    pub finder: BytesMatches,
    /// Byte offset immediately following the end of the previous match.
    pub last: usize,
    /// Whether the trailing slice has already been yielded.
    pub finished: bool,

    /// Returns the next byte sub-slice delimited by a match, or `null`.
    pub fn next(*_): ([]const u8)? {
        if (_.finished) {
            return null;
        }
        if (m := _.finder.next()) {
            let chunk = _.finder.haystack[_.last..m.start()];
            _.last = m.end();
            return chunk;
        }
        _.finished = true;
        return _.finder.haystack[_.last.._.finder.haystack.len];
    }
}

/// An iterator over at most `N` byte sub-slices delimited by a [`BytesRegex`] match.
///
/// Mirrors Rust `regex::bytes::SplitN<'r, 'h>`.
@[Debug]
pub struct BytesSplitN {
    /// Underlying unlimited bytes split iterator.
    pub splits: BytesSplit,
    /// Remaining number of sub-slices to yield.
    pub limit: usize,

    /// Returns the next delimited byte sub-slice (at most `limit` total), or `null`.
    pub fn next(*_): ([]const u8)? {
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

/// An iterator over the names of all capture groups in a [`BytesRegex`].
///
/// Mirrors Rust `regex::bytes::CaptureNames<'r>`.
@[Clone, Debug]
pub struct BytesCaptureNames {
    /// Pointer to the compiled program.
    pub prog: *const CompiledProgram,
    /// Current capture group index.
    pub idx: usize,

    /// Returns `true` if there are remaining capture group names.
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

/// An iterator over all capture group matches in a single [`BytesCaptures`].
///
/// Mirrors Rust `regex::bytes::SubCaptureMatches<'c, 'h>`.
@[Clone, Debug]
pub struct BytesSubCaptureMatches {
    /// Full byte-slice haystack.
    pub haystack: []const u8,
    /// Matched capture group slots.
    pub slots: SlotTable,
    /// Current group index.
    pub next_idx: usize,

    /// Returns `true` if there are remaining capture groups to inspect.
    pub fn hasNext(): bool {
        return _.next_idx < _.slots.group_len;
    }

    /// Advances the iterator and returns the next capture group [`BytesMatch`], or `null`.
    pub fn next(*_): BytesMatch? {
        if (_.next_idx >= _.slots.group_len) {
            return null;
        }
        let i: usize = _.next_idx;
        _.next_idx = i + 1;
        if (sp := _.slots.getSpan(i)) {
            return BytesMatch.new(_.haystack, sp.start, sp.end);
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

/// A compiled regular expression for searching arbitrary `&[u8]` haystacks.
///
/// Unlike [`Regex`], a `BytesRegex` can match invalid UTF-8 sequences when
/// Unicode mode is disabled (`(?-u)` or `BytesRegexBuilder.unicode(false)`).
///
/// Mirrors Rust `regex::bytes::Regex`.
@[Clone, Debug]
pub struct BytesRegex {
    /// Compiled Thompson NFA program (with `utf8_empty = false`).
    pub prog: CompiledProgram,

    /// Wraps an already-compiled [`CompiledProgram`] into a [`BytesRegex`].
    pub static fn fromProgram(prog: CompiledProgram): BytesRegex {
        return BytesRegex { prog: prog };
    }

    /// Compiles a regular expression for searching arbitrary byte slices.
    pub static fn new(re: string): RegexResult<BytesRegex> {
        let cfg = SyntaxConfig.defaultConfig();
        cfg.utf8 = false;
        let meta = MetaConfig.defaultConfig();
        meta.utf8_empty = false;
        let compiled = compileProgram(re, cfg, meta);
        if (!compiled.ok) {
            return RegexResult<BytesRegex> {
                ok: false,
                value: BytesRegex.fromProgram(CompiledProgram.emptyProgram()),
                err: compiled.err,
            };
        }
        return RegexResult<BytesRegex> {
            ok: true,
            value: BytesRegex.fromProgram(compiled.value),
            err: RegexError.syntax(""),
        };
    }

    /// Parses a string into a [`BytesRegex`] (mirrors `core::str::FromStr`).
    pub static fn fromStr(s: string): RegexResult<BytesRegex> {
        return BytesRegex.new(s);
    }

    /// Returns `true` if and only if there is a match anywhere in `haystack`.
    pub fn isMatch(*_, haystack: []const u8): bool {
        return _.isMatchAt(haystack, 0);
    }

    /// Searches for the first match of this regex in `haystack`.
    pub fn find(*_, haystack: []const u8): BytesMatch? {
        return _.findAt(haystack, 0);
    }

    /// Returns an iterator yielding successive non-overlapping matches in `haystack`.
    pub fn findIter(*_, haystack: []const u8): BytesMatches {
        return BytesMatches {
            prog: &_.prog,
            haystack: haystack,
            pos: 0,
            last_end: 0,
            done: false,
        };
    }

    /// Searches `haystack` for the first capture match.
    pub fn captures(*_, haystack: []const u8): BytesCaptures? {
        return _.capturesAt(haystack, 0);
    }

    /// Returns an iterator yielding successive non-overlapping [`BytesCaptures`].
    pub fn capturesIter(*_, haystack: []const u8): BytesCaptureMatches {
        return BytesCaptureMatches {
            prog: &_.prog,
            haystack: haystack,
            pos: 0,
            done: false,
        };
    }

    /// Returns an iterator of byte sub-slices separated by matches of this regex.
    pub fn split(*_, haystack: []const u8): BytesSplit {
        return BytesSplit {
            finder: _.findIter(haystack),
            last: 0,
            finished: false,
        };
    }

    /// Returns an iterator of at most `limit` byte sub-slices separated by matches.
    pub fn splitn(*_, haystack: []const u8, limit: usize): BytesSplitN {
        return BytesSplitN {
            splits: _.split(haystack),
            limit: limit,
        };
    }

    /// Replaces the leftmost-first match in `haystack` with `rep` into `dst`.
    pub fn replace(*_, haystack: []const u8, rep: []const u8, dst: []u8): usize {
        let r = BytesSliceReplacer.new(rep);
        return _.replacenWith(haystack, 1, &r, dst);
    }

    /// Replaces all non-overlapping matches in `haystack` with `rep` into `dst`.
    pub fn replaceAll(*_, haystack: []const u8, rep: []const u8, dst: []u8): usize {
        let r = BytesSliceReplacer.new(rep);
        return _.replacenWith(haystack, 0, &r, dst);
    }

    /// Replaces at most `limit` non-overlapping matches in `haystack` with `rep` into `dst`.
    pub fn replacen(*_, haystack: []const u8, limit: usize, rep: []const u8, dst: []u8): usize {
        let r = BytesSliceReplacer.new(rep);
        return _.replacenWith(haystack, limit, &r, dst);
    }

    /// Generic replacement of at most `limit` matches using any [`BytesReplacer`]
    /// implementation `rep`, writing into `dst` and returning bytes written.
    pub fn replacenWith<R>(*_, haystack: []const u8, limit: usize, rep: *R, dst: []u8): usize {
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
    pub fn shortestMatch(*_, haystack: []const u8): usize? {
        return _.shortestMatchAt(haystack, 0);
    }

    /// Returns the end byte offset of the shortest match starting at `start`, or `null`.
    @cfg(FEATURE_PERF)
    pub fn shortestMatchAt(*_, haystack: []const u8, start: usize): usize? {
        return execShortestMatchAt(&_.prog, haystack, start);
    }

    /// Returns `true` if there is a match in `haystack` starting at `start`.
    pub fn isMatchAt(*_, haystack: []const u8, start: usize): bool {
        return execIsMatchAt(&_.prog, haystack, start);
    }

    /// Searches for the first match in `haystack` starting at `start`.
    pub fn findAt(*_, haystack: []const u8, start: usize): BytesMatch? {
        if (sp := execFindAt(&_.prog, haystack, start)) {
            return BytesMatch.new(haystack, sp.start, sp.end);
        }
        return null;
    }

    /// Searches for the first capture match in `haystack` starting at `start`.
    pub fn capturesAt(*_, haystack: []const u8, start: usize): BytesCaptures? {
        let slots = SlotTable.empty(_.prog.group_len);
        if (execCapturesAt(&_.prog, haystack, start, &slots)) {
            return BytesCaptures {
                haystack: haystack,
                slots: slots,
                prog: &_.prog,
            };
        }
        return null;
    }

    /// Low-level capture search writing offsets into `locs`.
    pub fn capturesRead(*_, locs: *BytesCaptureLocations, haystack: []const u8): BytesMatch? {
        return _.capturesReadAt(locs, haystack, 0);
    }

    /// Low-level capture search starting at `start`, writing offsets into `locs`.
    pub fn capturesReadAt(*_, locs: *BytesCaptureLocations, haystack: []const u8, start: usize): BytesMatch? {
        if (execCapturesAt(&_.prog, haystack, start, &locs.slots)) {
            if (sp := locs.slots.getSpan(0)) {
                return BytesMatch.new(haystack, sp.start, sp.end);
            }
        }
        return null;
    }

    /// Deprecated alias for [`BytesRegex.capturesReadAt`].
    pub fn readCapturesAt(*_, locs: *BytesCaptureLocations, haystack: []const u8, start: usize): BytesMatch? {
        return _.capturesReadAt(locs, haystack, start);
    }

    /// Returns the original pattern string of this regex.
    pub fn asStr(): string {
        return _.prog.pattern;
    }

    /// Returns an iterator over the capture names in this regex.
    pub fn captureNames(*_): BytesCaptureNames {
        return BytesCaptureNames {
            prog: &_.prog,
            idx: 0,
        };
    }

    /// Returns the number of capture groups in this regex (always `>= 1`).
    pub fn capturesLen(): usize {
        return _.prog.group_len;
    }

    /// Returns the static number of capture groups if all groups always participate.
    pub fn staticCapturesLen(): usize? {
        return _.prog.staticCapturesLen();
    }

    /// Returns a fresh empty [`BytesCaptureLocations`] sized for this regex.
    pub fn captureLocations(): BytesCaptureLocations {
        return BytesCaptureLocations.empty(_.prog.group_len);
    }

    /// Deprecated alias for [`BytesRegex.captureLocations`].
    pub fn locations(): BytesCaptureLocations {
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

impl DisplayFmt for BytesRegex {
    fn fmtDisplay(buf: []u8): usize {
        return _.fmtDisplay(buf);
    }
}

impl DebugFmt for BytesRegex {
    fn fmtDebug(buf: []u8): usize {
        return _.fmtDebug(buf);
    }
}
