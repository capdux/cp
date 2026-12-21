// packages/actix-router/src/resource.cp — ResourceDef pattern compiler, matcher & URL generator
// Ported 1:1 from actix-router 0.5.6 `src/resource.rs`

import {
    MAX_PATTERNS,
    Patterns,
    PatternsKind,
    PatternIter,
    sliceEq,
    startsWith,
    endsWith,
    findByte,
    fnv1aHash,
    insertSlash,
} from "./pattern.cp";
import { Path, PathItem } from "./path.cp";
import { MAX_CANDIDATES, regexFindCandidates } from "./matcher.cp";

/// Maximum number of dynamic segments allowed in a single `ResourceDef` pattern.
pub const MAX_DYNAMIC_SEGMENTS: usize = 16;

/// Maximum number of tokens (const + var) in a compiled single pattern.
pub const MAX_PATTERN_TOKENS: usize = 36;

/// Default regex for `{name}` dynamic segments (matches one or more non-`/` characters).
pub const DEFAULT_SEGMENT_PATTERN: string = "[^/]+";

/// Default regex for `{name}*` tail segments (matches all remaining characters).
pub const DEFAULT_TAIL_PATTERN: string = ".*";

/// Kind of segment in a parsed resource pattern.
pub enum PatternSegmentKind {
    /// Literal constant slice of the pattern.
    Const,
    /// Dynamic variable segment `{name}` or `{name:regex}`.
    Var,
    /// Dynamic tail wildcard segment `{name}*`.
    Tail,
}

/// A single parsed segment in a `ResourceDef` pattern.
pub struct PatternSegment {
    /// Segment kind (`Const`, `Var`, or `Tail`).
    pub kind: PatternSegmentKind,
    /// Literal text (for `Const`) or variable name (for `Var` / `Tail`).
    pub text: []const u8,
    /// Regex pattern for `Var` / `Tail` (`"[^/]+"`, `".*"`, or custom regex).
    pub regex_pat: []const u8,

    /// Default empty segment.
    pub static fn empty(): PatternSegment {
        return PatternSegment {
            kind: PatternSegmentKind.Const,
            text: "",
            regex_pat: "",
        };
    }

    /// Literal constant segment.
    pub static fn constSeg(val: []const u8): PatternSegment {
        return PatternSegment {
            kind: PatternSegmentKind.Const,
            text: val,
            regex_pat: "",
        };
    }

    /// Dynamic variable segment.
    pub static fn varSeg(name: []const u8, regex_pat: []const u8): PatternSegment {
        return PatternSegment {
            kind: PatternSegmentKind.Var,
            text: name,
            regex_pat: regex_pat,
        };
    }

    /// Tail wildcard segment (`{name}*`).
    pub static fn tailSeg(name: []const u8): PatternSegment {
        return PatternSegment {
            kind: PatternSegmentKind.Tail,
            text: name,
            regex_pat: DEFAULT_TAIL_PATTERN,
        };
    }
}

/// A single compiled route pattern (either static fast-path or dynamic token sequence).
pub struct CompiledPattern {
    /// Original pattern string.
    pub raw: []const u8,
    /// Whether this pattern is purely static (no `{...}` or `*`).
    pub is_static: bool,
    /// Whether this pattern ends with a `{name}*` tail segment.
    pub has_tail: bool,
    /// Parsed segments in order.
    pub segments: [36]PatternSegment,
    /// Active segment count.
    pub seg_count: usize,
    /// Number of dynamic (`Var` or `Tail`) segments.
    pub dyn_count: usize,
    /// Whether parsing succeeded (false if malformed braces or `> MAX_DYNAMIC_SEGMENTS`).
    pub valid: bool,

    /// Empty invalid pattern placeholder.
    pub static fn empty(): CompiledPattern {
        return CompiledPattern {
            raw: "",
            is_static: true,
            has_tail: false,
            segments: [PatternSegment.empty(); 36],
            seg_count: 0,
            dyn_count: 0,
            valid: false,
        };
    }

    /// Compile a single pattern string into tokens.
    pub static fn compile(pattern: []const u8): CompiledPattern {
        let cp = CompiledPattern.empty();
        cp.raw = pattern;

        const has_brace = findByte(pattern, '{') != null;
        if (!has_brace && !endsWith(pattern, "*")) {
            cp.is_static = true;
            cp.segments[0] = PatternSegment.constSeg(pattern);
            cp.seg_count = 1;
            cp.valid = true;
            return cp;
        }

        cp.is_static = false;
        let unprocessed = pattern;

        while (true) {
            const brace_opt = findByte(unprocessed, '{');
            if (brace_opt == null) break;
            const idx = brace_opt.?;

            if (idx > 0) {
                if (cp.seg_count >= MAX_PATTERN_TOKENS) return cp;
                cp.segments[cp.seg_count] = PatternSegment.constSeg(unprocessed[0..idx]);
                cp.seg_count += 1;
            }

            const rem = unprocessed[idx..unprocessed.len];
            // Find matching closing '}' respecting nested braces (e.g. `{id:\d{2,4}}`)
            let nesting: usize = 0;
            let close_opt: usize? = null;
            let j: usize = 0;
            while (j < rem.len) {
                if (rem[j] == '{') {
                    nesting += 1;
                } else if (rem[j] == '}') {
                    nesting -= 1;
                    if (nesting == 0) {
                        close_opt = j;
                        break;
                    }
                }
                j += 1;
            }
            if (close_opt == null) return cp; // Malformed unclosed '{'
            const close_idx = close_opt.?;

            const param_inner = rem[1..close_idx];
            let after = rem[close_idx + 1..rem.len];
            const is_tail = sliceEq(after, "*");

            if (cp.seg_count >= MAX_PATTERN_TOKENS) return cp;
            if (cp.dyn_count >= MAX_DYNAMIC_SEGMENTS) return cp;

            const colon_opt = findByte(param_inner, ':');
            if (colon_idx := colon_opt) {
                if (is_tail) return cp; // Custom regex is not supported for tail match
                const var_name = param_inner[0..colon_idx];
                const custom_re = param_inner[colon_idx + 1..param_inner.len];
                cp.segments[cp.seg_count] = PatternSegment.varSeg(var_name, custom_re);
                cp.seg_count += 1;
            } else if (is_tail) {
                after = after[1..after.len];
                cp.has_tail = true;
                cp.segments[cp.seg_count] = PatternSegment.tailSeg(param_inner);
                cp.seg_count += 1;
            } else {
                cp.segments[cp.seg_count] = PatternSegment.varSeg(param_inner, DEFAULT_SEGMENT_PATTERN);
                cp.seg_count += 1;
            }

            cp.dyn_count += 1;
            unprocessed = after;
        }

        if (endsWith(unprocessed, "*")) {
            // Unnamed tail segment is invalid
            return cp;
        }

        if (!cp.has_tail && unprocessed.len > 0) {
            if (cp.seg_count >= MAX_PATTERN_TOKENS) return cp;
            cp.segments[cp.seg_count] = PatternSegment.constSeg(unprocessed);
            cp.seg_count += 1;
        }

        cp.valid = true;
        return cp;
    }

    /// Static fast-path matching respecting exact vs prefix segment boundaries.
    fn staticMatch(path: []const u8, is_prefix: bool): usize? {
        if (!startsWith(path, _.raw)) return null;
        const rem_len = path.len - _.raw.len;
        if (!is_prefix) {
            if (rem_len == 0) return _.raw.len;
            return null;
        }
        // Prefix match: remainder must be empty or begin with '/'
        if (rem_len == 0 || path[_.raw.len] == '/') {
            return _.raw.len;
        }
        return null;
    }

    /// Recursive backtracking matcher for dynamic segments.
    fn matchFrom(
        seg_idx: usize,
        path: []const u8,
        pos: usize,
        is_prefix: bool,
        cap_names: *[16][]const u8,
        cap_items: *[16]PathItem,
        cap_idx: usize,
    ): usize? {
        if (seg_idx >= _.seg_count) {
            if (_.has_tail) {
                return pos;
            }
            if (is_prefix) {
                if (pos == path.len || path[pos] == '/') return pos;
                return null;
            }
            if (pos == path.len) return pos;
            return null;
        }

        const seg = _.segments[seg_idx];
        if (seg.kind == PatternSegmentKind.Const) {
            if (pos + seg.text.len > path.len) return null;
            if (!startsWith(path[pos..path.len], seg.text)) return null;
            return _.matchFrom(
                seg_idx + 1,
                path,
                pos + seg.text.len,
                is_prefix,
                cap_names,
                cap_items,
                cap_idx,
            );
        }

        // Dynamic Var or Tail segment
        let cands: [64]usize = [0; 64];
        const cand_count = regexFindCandidates(seg.regex_pat, path, pos, cands[0..64]);
        let ci: usize = 0;
        while (ci < cand_count) {
            const end_pos = cands[ci];
            if (cap_idx < MAX_DYNAMIC_SEGMENTS) {
                cap_names[cap_idx] = seg.text;
                cap_items[cap_idx] = PathItem.segment(pos as u16, end_pos as u16);
            }
            const res = _.matchFrom(
                seg_idx + 1,
                path,
                end_pos,
                is_prefix,
                cap_names,
                cap_items,
                cap_idx + 1,
            );
            if (res != null) return res;
            ci += 1;
        }
        return null;
    }
}

/// Key-value pair used for `ResourceDef.resourcePathFromPairs`.
pub struct ParamPair {
    pub key: []const u8,
    pub val: []const u8,
}

/// Describes the set of URL paths that match a resource.
///
/// Supports static resources, prefix resources, dynamic `{param}` segments,
/// custom `{param:regex}` segments, `{tail}*` wildcard segments, and
/// multi-pattern resources.
pub struct ResourceDef {
    /// Numeric resource ID (default `0`).
    id_val: u16,
    /// Optional resource name.
    name_val: ([]const u8)?,
    /// Source pattern(s) that generated this resource definition.
    patterns_val: Patterns,
    /// Whether this resource performs prefix matching.
    is_prefix_val: bool,
    /// Compiled patterns (1 for single pattern, `N` for multi-pattern).
    compiled: [MAX_PATTERNS]CompiledPattern,
    /// Active number of compiled patterns.
    compiled_count: usize,
    /// Optional heap-owned joined/slash-prefixed string storage.
    owned_buf: [1024]u8,
    /// Active bytes used in `owned_buf`.
    owned_len: usize,

    /// Internal constructor from a `Patterns` collection and `is_prefix` flag.
    static fn construct(pats: Patterns, is_prefix: bool): ResourceDef {
        let rdef = ResourceDef {
            id_val: 0,
            name_val: null,
            patterns_val: pats,
            is_prefix_val: is_prefix,
            compiled: [CompiledPattern.empty(); MAX_PATTERNS],
            compiled_count: 0,
            owned_buf: [0; 1024],
            owned_len: 0,
        };
        let i: usize = 0;
        while (i < pats.count && i < MAX_PATTERNS) {
            rdef.compiled[i] = CompiledPattern.compile(pats.items[i]);
            i += 1;
        }
        rdef.compiled_count = i;
        return rdef;
    }

    /// Construct a new exact-match `ResourceDef` from a single pattern string.
    pub static fn new(path: []const u8): ResourceDef {
        return ResourceDef.construct(Patterns.single(path), false);
    }

    /// Construct a new exact-match `ResourceDef` from multiple pattern strings.
    pub static fn fromList(paths: []const []const u8): ResourceDef {
        return ResourceDef.construct(Patterns.fromSlice(paths), false);
    }

    /// Construct a new prefix-match `ResourceDef` from a single pattern string.
    pub static fn prefix(path: []const u8): ResourceDef {
        return ResourceDef.construct(Patterns.single(path), true);
    }

    /// Construct a new prefix-match `ResourceDef` from multiple pattern strings.
    pub static fn prefixList(paths: []const []const u8): ResourceDef {
        return ResourceDef.construct(Patterns.fromSlice(paths), true);
    }

    /// Construct a prefix `ResourceDef`, ensuring a leading `'/'` if `path` is non-empty.
    pub static fn rootPrefix(path: []const u8): ResourceDef {
        if (path.len == 0 || path[0] == '/') {
            return ResourceDef.prefix(path);
        }
        // Allocate owned slash-prefixed string on heap so slice stays valid after return.
        const alloc = std.heap.page_allocator;
        let buf = unsafe { alloc.alloc(u8, path.len + 1) } catch {
            return ResourceDef.prefix(path);
        };
        buf[0] = '/';
        let i: usize = 0;
        while (i < path.len) {
            buf[i + 1] = path[i];
            i += 1;
        }
        return ResourceDef.prefix(buf[0..path.len + 1]);
    }

    /// Returns the numeric resource ID.
    pub fn id(): u16 {
        return _.id_val;
    }

    /// Set the numeric resource ID.
    pub fn setId(*_, id_in: u16) {
        _.id_val = id_in;
    }

    /// Returns the resource name, if set.
    pub fn name(): ([]const u8)? {
        return _.name_val;
    }

    /// Assign a non-empty name to the resource.
    pub fn setName(*_, name_in: []const u8) {
        if (name_in.len == 0) return;
        _.name_val = name_in;
    }

    /// Returns `true` if this resource performs prefix matching.
    pub fn isPrefix(): bool {
        return _.is_prefix_val;
    }

    /// Returns the first pattern string, or `null` if empty.
    pub fn pattern(): ([]const u8)? {
        return _.patterns_val.first();
    }

    /// Returns an iterator over all pattern strings in this resource definition.
    pub fn patternIter(): PatternIter {
        return _.patterns_val.iter();
    }

    /// Join this resource with `other` (cartesian product of patterns).
    ///
    /// The resulting `ResourceDef` is a prefix resource if `other.isPrefix()` is `true`.
    pub fn join(other: ResourceDef): ResourceDef {
        const alloc = std.heap.page_allocator;
        let joined_items: [32][]const u8 = [""; 32];
        let joined_count: usize = 0;

        let i: usize = 0;
        while (i < _.patterns_val.count) {
            const lhs = _.patterns_val.items[i];
            let j: usize = 0;
            while (j < other.patterns_val.count && joined_count < MAX_PATTERNS) {
                const rhs = other.patterns_val.items[j];
                const total = lhs.len + rhs.len;
                let buf = unsafe { alloc.alloc(u8, total) } catch break;
                let k: usize = 0;
                while (k < lhs.len) {
                    buf[k] = lhs[k];
                    k += 1;
                }
                k = 0;
                while (k < rhs.len) {
                    buf[lhs.len + k] = rhs[k];
                    k += 1;
                }
                joined_items[joined_count] = buf[0..total];
                joined_count += 1;
                j += 1;
            }
            i += 1;
        }

        if (joined_count == 1) {
            return ResourceDef.construct(Patterns.single(joined_items[0]), other.isPrefix());
        }
        return ResourceDef.construct(Patterns.fromSlice(joined_items[0..joined_count]), other.isPrefix());
    }

    /// Returns `true` if `path` matches this resource definition.
    pub fn isMatch(path: []const u8): bool {
        return _.findMatch(path) != null;
    }

    /// Try to match `path` against this resource, returning the byte offset where the match ends.
    pub fn findMatch(path: []const u8): usize? {
        let cap_names: [16][]const u8 = [""; 16];
        let cap_items: [16]PathItem = [PathItem.default(); 16];
        let i: usize = 0;
        while (i < _.compiled_count) {
            const cp = _.compiled[i];
            if (cp.valid) {
                if (cp.is_static) {
                    const res = cp.staticMatch(path, _.is_prefix_val);
                    if (res != null) return res;
                } else {
                    const res = cp.matchFrom(0, path, 0, _.is_prefix_val, *cap_names, *cap_items, 0);
                    if (res != null) return res;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Match `path.unprocessed()`, capture dynamic segments into `path`, and advance `path.skip`.
    pub fn captureMatchInfo(path: *Path): bool {
        let cap_names: [16][]const u8 = [""; 16];
        let cap_items: [16]PathItem = [PathItem.default(); 16];
        const unprocessed = path.unprocessed();

        let i: usize = 0;
        while (i < _.compiled_count) {
            const cp = _.compiled[i];
            if (cp.valid) {
                if (cp.is_static) {
                    if (matched_len := cp.staticMatch(unprocessed, _.is_prefix_val)) {
                        path.skip(matched_len as u16);
                        return true;
                    }
                } else {
                    if (matched_len := cp.matchFrom(0, unprocessed, 0, _.is_prefix_val, *cap_names, *cap_items, 0)) {
                        let k: usize = 0;
                        while (k < cp.dyn_count) {
                            path.add(cap_names[k], cap_items[k]);
                            k += 1;
                        }
                        path.skip(matched_len as u16);
                        return true;
                    }
                }
            }
            i += 1;
        }
        return false;
    }

    /// Match `path.unprocessed()` and execute predicate `check_fn(path)` before committing captures.
    pub fn captureMatchInfoFn(path: *Path, check_fn: fn(Path): bool): bool {
        let cap_names: [16][]const u8 = [""; 16];
        let cap_items: [16]PathItem = [PathItem.default(); 16];
        const unprocessed = path.unprocessed();

        let i: usize = 0;
        while (i < _.compiled_count) {
            const cp = _.compiled[i];
            if (cp.valid) {
                if (cp.is_static) {
                    if (matched_len := cp.staticMatch(unprocessed, _.is_prefix_val)) {
                        if (!check_fn(path.*)) return false;
                        path.skip(matched_len as u16);
                        return true;
                    }
                } else {
                    if (matched_len := cp.matchFrom(0, unprocessed, 0, _.is_prefix_val, *cap_names, *cap_items, 0)) {
                        if (!check_fn(path.*)) return false;
                        let k: usize = 0;
                        while (k < cp.dyn_count) {
                            path.add(cap_names[k], cap_items[k]);
                            k += 1;
                        }
                        path.skip(matched_len as u16);
                        return true;
                    }
                }
            }
            i += 1;
        }
        return false;
    }

    /// Assemble a concrete URL path from positional dynamic segment values into `dst`.
    ///
    /// Returns the number of bytes written, or `null` if there are insufficient values or `dst` is too small.
    pub fn resourcePathFromSlice(dst: []u8, values: []const []const u8): usize? {
        if (_.compiled_count == 0 || !_.compiled[0].valid) return null;
        const cp = _.compiled[0];
        let pos: usize = 0;
        let val_idx: usize = 0;
        let i: usize = 0;
        while (i < cp.seg_count) {
            const seg = cp.segments[i];
            let part: []const u8 = "";
            if (seg.kind == PatternSegmentKind.Const) {
                part = seg.text;
            } else {
                if (val_idx >= values.len) return null;
                part = values[val_idx];
                val_idx += 1;
            }
            if (pos + part.len > dst.len) return null;
            let k: usize = 0;
            while (k < part.len) {
                dst[pos + k] = part[k];
                k += 1;
            }
            pos += part.len;
            i += 1;
        }
        return pos;
    }

    /// Assemble a concrete URL path from named `(key, val)` pairs into `dst`.
    ///
    /// Returns the number of bytes written, or `null` if any segment name is missing or `dst` is too small.
    pub fn resourcePathFromPairs(dst: []u8, pairs: []const ParamPair): usize? {
        if (_.compiled_count == 0 || !_.compiled[0].valid) return null;
        const cp = _.compiled[0];
        let pos: usize = 0;
        let i: usize = 0;
        while (i < cp.seg_count) {
            const seg = cp.segments[i];
            let part: []const u8 = "";
            if (seg.kind == PatternSegmentKind.Const) {
                part = seg.text;
            } else {
                let found = false;
                let j: usize = 0;
                while (j < pairs.len) {
                    if (sliceEq(pairs[j].key, seg.text)) {
                        part = pairs[j].val;
                        found = true;
                        break;
                    }
                    j += 1;
                }
                if (!found) return null;
            }
            if (pos + part.len > dst.len) return null;
            let k: usize = 0;
            while (k < part.len) {
                dst[pos + k] = part[k];
                k += 1;
            }
            pos += part.len;
            i += 1;
        }
        return pos;
    }

    /// Structural equality matching upstream `PartialEq for ResourceDef`.
    pub fn eq(other: ResourceDef): bool {
        return _.patterns_val.eq(other.patterns_val) && _.is_prefix_val == other.is_prefix_val;
    }

    /// Compute hash over this resource's patterns.
    pub fn hash(): u64 {
        return _.patterns_val.hash();
    }
}
