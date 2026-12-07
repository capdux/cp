// Pathspec Search lifecycle, prefix pruning, and glob/verbatim matching
// 1:1 port of gix-pathspec/src/search/{mod.rs,init.rs,matching.rs}

const std = @import("std");
import {
    MagicSignature,
    SearchMode,
    Case,
    AttrOutcome,
    PathspecError,
} from "./index.cp";
import { Pattern } from "./pattern.cp";
import { fromLiteral } from "./parse.cp";

/// Describe how a pathspec pattern matched.
pub enum MatchKind {
    /// Matched because there were no patterns, or a nil/empty pattern matched everything.
    Always,
    /// The first part of a pathspec matched, like `dir/` matching `dir/a`.
    Prefix,
    /// The whole pathspec matched using a wildcard, like `a/*` matching `a/file`.
    WildcardMatch,
    /// The entire pathspec matched verbatim, e.g. `a/file` matching `a/file`.
    Verbatim,
}

/// Describes a matching pattern within a [`Search`].
pub struct Match {
    /// The matching normalized pathspec pattern.
    pub pattern: *const Pattern,
    /// Sequence number (0-based index) of the matching pathspec.
    pub sequence_number: usize,
    /// How the pattern matched.
    pub kind: MatchKind,

    /// Returns `true` if the matched pathspec was negative (excluded).
    pub fn isExcluded() -> bool {
        return _.pattern.isExcluded();
    }
}

/// Internal compiled entry inside [`Search`].
struct SearchMapping {
    pattern: Pattern,
    first_wildcard: usize?,
    must_be_dir: bool,
    sequence_number: usize,
    attrs_outcome: AttrOutcome?,

    pub fn deinit(*_) {
        _.pattern.deinit();
        if (_.attrs_outcome != null) {
            _.attrs_outcome.?.deinit();
        }
    }
}

/// A list of normalized pathspec patterns for fast repository-relative path matching.
pub struct Search {
    mappings: std.ArrayList(SearchMapping),
    match_all: Pattern,
    pub source: ([]const u8)?,
    all_patterns_are_excluded: bool,
    common_prefix_len: usize,
    allocator: std.mem.Allocator,

    /// Creates a [`Search`] from ready-made `pathspecs`, normalizing each with `prefix` and `root`.
    ///
    /// Takes ownership of cloned copies of the input patterns so callers may freely manage their inputs.
    pub static fn fromSpecs(
        allocator: std.mem.Allocator,
        pathspecs: []const Pattern,
        prefix_opt: ([]const u8)?,
        root: []const u8,
    ) -> PathspecError!Search {
        const prefix = prefix_opt orelse "";
        let mappings: std.ArrayList(SearchMapping) = .empty;
        errdefer {
            for (m of mappings.items) {
                let item = m;
                item.deinit();
            }
            mappings.deinit(allocator);
        }

        let idx: usize = 0;
        while (idx < pathspecs.len) : (idx += 1) {
            const cloned = pathspecs[idx].clone(allocator) catch return PathspecError.OutOfMemory;
            const mapping = try buildMapping(allocator, cloned, prefix, root, idx);
            mappings.append(allocator, mapping) catch {
                let mut_m = mapping;
                mut_m.deinit();
                return PathspecError.OutOfMemory;
            };
        }

        if (mappings.items.len == 0 and prefix.len > 0) {
            const lit = try fromLiteral(allocator, "", MagicSignature.fromBits(MagicSignature.MUST_BE_DIR));
            const mapping = try buildMapping(allocator, lit, prefix, root, 0);
            mappings.append(allocator, mapping) catch {
                let mut_m = mapping;
                mut_m.deinit();
                return PathspecError.OutOfMemory;
            };
        }

        // Stable partition: excluded patterns first so exclusions are authoritative
        let i: usize = 1;
        while (i < mappings.items.len) : (i += 1) {
            const cur = mappings.items[i];
            if (cur.pattern.isExcluded()) {
                let j: usize = i;
                while (j > 0 and !mappings.items[j - 1].pattern.isExcluded()) : (j -= 1) {
                    mappings.items[j] = mappings.items[j - 1];
                }
                mappings.items[j] = cur;
            }
        }

        let all_excl = true;
        for (m of mappings.items) {
            if (!m.pattern.isExcluded()) {
                all_excl = false;
                break;
            }
        }

        const cplen = computeCommonPrefixLen(mappings.items);

        return Search {
            mappings: mappings,
            match_all: Pattern.initNil(allocator),
            source: null,
            all_patterns_are_excluded: all_excl,
            common_prefix_len: cplen,
            allocator: allocator,
        };
    }

    /// Releases all memory owned by this [`Search`].
    pub fn deinit(*_) {
        for (m of _.mappings.items) {
            let item = m;
            item.deinit();
        }
        _.mappings.deinit(_.allocator);
        _.match_all.deinit();
    }

    /// Returns the number of patterns in this search.
    pub fn patternCount() -> usize {
        return _.mappings.items.len;
    }

    /// Returns the pattern at `index`.
    pub fn patternAt(*_, index: usize) -> *const Pattern {
        return &_.mappings.items[index].pattern;
    }

    /// Returns the common case-sensitive byte prefix shared by all non-excluded patterns.
    pub fn commonPrefix() -> []const u8 {
        for (m of _.mappings.items) {
            if (!m.pattern.isExcluded()) {
                return m.pattern.path()[0.._.common_prefix_len];
            }
        }
        return "";
    }

    /// Returns the guaranteed-to-be-directory prefix shared across non-excluded pathspecs.
    pub fn prefixDirectory() -> []const u8 {
        for (m of _.mappings.items) {
            if (!m.pattern.isExcluded()) {
                return m.pattern.prefixDirectory();
            }
        }
        return "";
    }

    /// Returns the longest possible common directory shared across all non-excluded pathspecs.
    pub fn longestCommonDirectory() -> ([]const u8)? {
        for (m of _.mappings.items) {
            if (!m.pattern.isExcluded()) {
                const cp = m.pattern.path()[0.._.common_prefix_len];
                if (m.pattern.signature.contains(MagicSignature.MUST_BE_DIR)) {
                    return cp;
                }
                const last_slash = std.mem.lastIndexOfScalar(u8, cp, '/') orelse return null;
                return cp[0..last_slash];
            }
        }
        return null;
    }

    /// Returns the first [`Match`] for `relative_path`, or `null` if none matched.
    ///
    /// Pass `attr_cb = null` when no attribute lookup callback is needed.
    pub fn patternMatchingRelativePath(
        *_,
        relative_path: []const u8,
        is_dir_opt: bool?,
        attr_cb: anytype,
    ) -> Match? {
        if (relative_path.len == 0) {
            return Match {
                pattern: &_.match_all,
                sequence_number: 0,
                kind: MatchKind.Always,
            };
        }

        const cprefix = _.commonPrefix();
        if (relative_path.len < _.common_prefix_len or
            !std.mem.eql(u8, relative_path[0.._.common_prefix_len], cprefix))
        {
            return null;
        }

        const is_dir = is_dir_opt orelse false;
        const patterns_len = _.mappings.items.len;

        let idx: usize = 0;
        while (idx < patterns_len) : (idx += 1) {
            let mapping = &_.mappings.items[idx];
            const ignore_case = mapping.pattern.signature.contains(MagicSignature.ICASE);
            const prefix = mapping.pattern.prefixDirectory();
            if (ignore_case and prefix.len > 0) {
                const boundary_ok = if (prefix.len < relative_path.len)
                    relative_path[prefix.len] == '/'
                else
                    is_dir;
                if (!boundary_ok or
                    relative_path.len < prefix.len or
                    !std.mem.eql(u8, relative_path[0..prefix.len], prefix))
                {
                    continue;
                }
            }

            const case_mode = if (ignore_case) Case.Fold else Case.Sensitive;
            let is_match = mapping.pattern.alwaysMatches();
            let how = MatchKind.Always;

            if (!is_match) {
                if (mapping.first_wildcard == null or mapping.pattern.search_mode == SearchMode.Literal) {
                    is_match = matchVerbatim(mapping, relative_path, is_dir, case_mode, &how);
                } else {
                    const no_slash_literal = mapping.pattern.search_mode == SearchMode.PathAwareGlob;
                    const wild_ok = matchGlobPath(
                        mapping.pattern.path(),
                        relative_path,
                        is_dir,
                        mapping.must_be_dir,
                        case_mode,
                        no_slash_literal,
                    );
                    if (wild_ok) {
                        how = if (mapping.first_wildcard == null) MatchKind.Verbatim else MatchKind.WildcardMatch;
                        is_match = true;
                    } else {
                        is_match = matchVerbatim(mapping, relative_path, is_dir, case_mode, &how);
                    }
                }
            }

            if (!is_match) {
                continue;
            }

            if (mapping.pattern.attributes.items.len > 0) {
                if (comptime @TypeOf(attr_cb) == @TypeOf(null)) {
                    continue;
                } else {
                    if (mapping.attrs_outcome != null) {
                        mapping.attrs_outcome.?.clear();
                        const has_attrs = attr_cb(relative_path, Case.Sensitive, is_dir, &mapping.attrs_outcome.?);
                        if (!has_attrs) {
                            continue;
                        }
                        if (!attrsMatchAll(mapping.attrs_outcome.?.assignments.items, mapping.pattern.attributes.items)) {
                            continue;
                        }
                    } else {
                        continue;
                    }
                }
            }

            return Match {
                pattern: &mapping.pattern,
                sequence_number: mapping.sequence_number,
                kind: how,
            };
        }

        if (_.all_patterns_are_excluded) {
            return Match {
                pattern: &_.match_all,
                sequence_number: patterns_len,
                kind: MatchKind.Always,
            };
        }
        return null;
    }

    /// Returns `true` if a possibly partial `relative_path` (such as a parent directory)
    /// could match this pathspec.
    pub fn canMatchRelativePath(relative_path: []const u8, is_dir_opt: bool?) -> bool {
        if (_.mappings.items.len == 0 or relative_path.len == 0) {
            return true;
        }
        const cplen = @min(_.common_prefix_len, relative_path.len);
        if (!std.mem.eql(u8, relative_path[0..cplen], _.commonPrefix()[0..cplen])) {
            return false;
        }

        for (m of _.mappings.items) {
            const pat = &m.pattern;
            if (fw := m.first_wildcard) {
                if (fw == 0 and !pat.isExcluded()) {
                    return true;
                }
            }
            const max_usable = m.first_wildcard orelse pat.path().len;
            const common_len = @min(max_usable, relative_path.len);
            const ignore_case = pat.signature.contains(MagicSignature.ICASE);
            let is_match = pat.alwaysMatches();

            if (!is_match and common_len != 0) {
                const pat_slice = pat.path()[0..common_len];
                const rel_slice = relative_path[0..common_len];
                is_match = if (ignore_case)
                    std.ascii.eqlIgnoreCase(pat_slice, rel_slice)
                else
                    std.mem.eql(u8, pat_slice, rel_slice);

                if (is_match) {
                    if (common_len < max_usable) {
                        is_match = common_len < pat.path().len and pat.path()[common_len] == '/';
                    } else if (relative_path.len > max_usable and m.first_wildcard == null) {
                        is_match = common_len < relative_path.len and relative_path[common_len] == '/';
                    }
                    if (is_dir := is_dir_opt) {
                        if (pat.signature.contains(MagicSignature.MUST_BE_DIR)) {
                            if (is_dir) {
                                is_match = common_len >= pat.path().len or pat.path()[common_len] == '/';
                            } else {
                                is_match = common_len < relative_path.len and relative_path[common_len] == '/';
                            }
                        }
                    }
                }
            }

            if (is_match and (!pat.isExcluded() or pat.alwaysMatches())) {
                return !pat.isExcluded();
            }
        }

        return _.all_patterns_are_excluded;
    }

    /// Returns `true` if `relative_path` matches the prefix of this pathspec.
    pub fn directoryMatchesPrefix(relative_path: []const u8, leading: bool) -> bool {
        if (_.mappings.items.len == 0 or relative_path.len == 0) {
            return true;
        }
        const cplen = @min(_.common_prefix_len, relative_path.len);
        if (!std.mem.eql(u8, relative_path[0..cplen], _.commonPrefix()[0..cplen])) {
            return false;
        }

        for (m of _.mappings.items) {
            const pat = &m.pattern;
            if (m.first_wildcard != null and pat.isExcluded()) {
                return true;
            }
            let rightmost_idx: usize = pat.path().len;
            if (fw := m.first_wildcard) {
                rightmost_idx = std.mem.lastIndexOfScalar(u8, pat.path()[0..fw], '/') orelse fw;
            }
            const ignore_case = pat.signature.contains(MagicSignature.ICASE);
            let is_match = pat.alwaysMatches();
            if (!is_match) {
                const plen = relative_path.len;
                if (leading and rightmost_idx > plen) {
                    if (slash_before := std.mem.lastIndexOfScalar(u8, pat.path()[0..plen], '/')) {
                        rightmost_idx = slash_before;
                    } else if (slash_after := std.mem.indexOfScalar(u8, pat.path()[plen..], '/')) {
                        rightmost_idx = plen + slash_after;
                    }
                }
                if (rightmost_idx <= relative_path.len) {
                    const rel_sub = relative_path[0..rightmost_idx];
                    const pat_sub = pat.path()[0..rightmost_idx];
                    is_match = if (ignore_case)
                        std.ascii.eqlIgnoreCase(pat_sub, rel_sub)
                    else
                        std.mem.eql(u8, pat_sub, rel_sub);
                }
            }
            if (is_match and (!pat.isExcluded() or pat.alwaysMatches())) {
                return !pat.isExcluded();
            }
        }

        return _.all_patterns_are_excluded;
    }
}

fn buildMapping(
    allocator: std.mem.Allocator,
    pattern_in: Pattern,
    prefix: []const u8,
    root: []const u8,
    sequence_number: usize,
) -> PathspecError!SearchMapping {
    let pat = Pattern {
        raw_path: pattern_in.raw_path,
        signature: pattern_in.signature,
        search_mode: pattern_in.search_mode,
        attributes: pattern_in.attributes,
        nil: pattern_in.nil,
        prefix_len: pattern_in.prefix_len,
        allocator: allocator,
    };
    errdefer pat.deinit();
    try pat.normalize(prefix, root);

    const fw = if (pat.search_mode == SearchMode.Literal)
        null
    else
        firstWildcardPos(pat.path());

    const outcome: AttrOutcome? = if (pat.attributes.items.len > 0)
        AttrOutcome.init(allocator)
    else
        null;

    return SearchMapping {
        pattern: pat,
        first_wildcard: fw,
        must_be_dir: pat.signature.contains(MagicSignature.MUST_BE_DIR),
        sequence_number: sequence_number,
        attrs_outcome: outcome,
    };
}

fn computeCommonPrefixLen(mappings: []const SearchMapping) -> usize {
    let count: usize = 0;
    let min_len: usize = std.math.maxInt(usize);
    for (m of mappings) {
        if (!m.pattern.isExcluded()) {
            count += 1;
            const cand = if (m.pattern.signature.contains(MagicSignature.ICASE))
                m.pattern.prefix_len
            else
                (m.first_wildcard orelse m.pattern.path().len);
            if (cand < min_len) {
                min_len = cand;
            }
        }
    }
    if (count == 0 or min_len == 0) {
        return 0;
    }
    if (count < 2) {
        return min_len;
    }

    let max_len = min_len;
    let base: ([]const u8)? = null;
    for (m of mappings) {
        if (m.pattern.isExcluded()) {
            continue;
        }
        const cur = m.pattern.path();
        if (b := base) {
            let i: usize = 0;
            while (i < max_len) : (i += 1) {
                if (b[i] != cur[i]) {
                    max_len = i;
                    break;
                }
            }
        } else {
            base = cur;
        }
    }
    return max_len;
}

fn matchVerbatim(
    mapping: *const SearchMapping,
    relative_path: []const u8,
    is_dir: bool,
    case_mode: Case,
    how: *MatchKind,
) -> bool {
    const pattern_path = mapping.pattern.path();
    const pattern_len = pattern_path.len;
    let ends_with_slash = false;
    let match_allowed = false;
    if (pattern_len < relative_path.len) {
        ends_with_slash = relative_path[pattern_len] == '/';
        match_allowed = ends_with_slash;
        how.* = MatchKind.Prefix;
    } else {
        match_allowed = relative_path.len == pattern_len;
        how.* = MatchKind.Verbatim;
    }

    const dir_ok = !mapping.must_be_dir or ends_with_slash or is_dir;
    if (match_allowed and dir_ok) {
        const dir_or_file = relative_path[0..pattern_len];
        return switch (case_mode) {
            .Sensitive => std.mem.eql(u8, pattern_path, dir_or_file),
            .Fold => std.ascii.eqlIgnoreCase(pattern_path, dir_or_file),
        };
    }
    return false;
}

fn matchGlobPath(
    pattern: []const u8,
    relative_path: []const u8,
    is_dir: bool,
    must_be_dir: bool,
    case_mode: Case,
    no_slash_literal: bool,
) -> bool {
    if (must_be_dir and !is_dir) {
        // Check if pattern matches a parent directory prefix of relative_path
        let pos: usize = 0;
        while (pos < relative_path.len) : (pos += 1) {
            if (relative_path[pos] == '/') {
                if (wildmatch(pattern, relative_path[0..pos], case_mode, no_slash_literal)) {
                    return true;
                }
            }
        }
        return false;
    }
    return wildmatch(pattern, relative_path, case_mode, no_slash_literal);
}

fn attrsMatchAll(
    actual_list: []const @import("./index.cp").AttrAssignment,
    expected_list: []const @import("./index.cp").AttrAssignment,
) -> bool {
    for (exp of expected_list) {
        let found = false;
        for (act of actual_list) {
            if (act.eql(exp)) {
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

/// Returns the byte index of the first unescaped glob metacharacter (`*`, `?`, `[`), or `null`.
pub fn firstWildcardPos(pattern: []const u8) -> usize? {
    let i: usize = 0;
    while (i < pattern.len) : (i += 1) {
        const b = pattern[i];
        if (b == '\\') {
            i += 1;
            continue;
        }
        if (b == '*' or b == '?' or b == '[') {
            return i;
        }
    }
    return null;
}

fn byteEq(a: u8, b: u8, case_mode: Case) -> bool {
    return switch (case_mode) {
        .Sensitive => a == b,
        .Fold => std.ascii.toLower(a) == std.ascii.toLower(b),
    };
}

/// Git-compatible wildmatch supporting `*`, `**`, `?`, `[...]` character classes, and `\` escapes.
pub fn wildmatch(
    pattern: []const u8,
    text: []const u8,
    case_mode: Case,
    no_slash_literal: bool,
) -> bool {
    return wildmatchAt(pattern, 0, text, 0, case_mode, no_slash_literal);
}

fn wildmatchAt(
    pat: []const u8,
    p_start: usize,
    txt: []const u8,
    t_start: usize,
    case_mode: Case,
    no_slash_literal: bool,
) -> bool {
    let p = p_start;
    let t = t_start;
    while (p < pat.len) {
        const pc = pat[p];
        if (pc == '*') {
            // Check for `**`
            const is_double = (p + 1 < pat.len and pat[p + 1] == '*');
            if (is_double) {
                while (p < pat.len and pat[p] == '*') : (p += 1) {}
                // `**/` can match zero directories
                if (p < pat.len and pat[p] == '/') {
                    if (wildmatchAt(pat, p + 1, txt, t, case_mode, no_slash_literal)) {
                        return true;
                    }
                }
                let k = t;
                while (k <= txt.len) : (k += 1) {
                    if (wildmatchAt(pat, p, txt, k, case_mode, no_slash_literal)) {
                        return true;
                    }
                }
                return false;
            }
            // Single `*`
            p += 1;
            let k = t;
            while (k <= txt.len) : (k += 1) {
                if (wildmatchAt(pat, p, txt, k, case_mode, no_slash_literal)) {
                    return true;
                }
                if (k < txt.len and no_slash_literal and txt[k] == '/') {
                    break;
                }
            }
            return false;
        }
        if (t >= txt.len) {
            return false;
        }
        if (pc == '?') {
            if (no_slash_literal and txt[t] == '/') {
                return false;
            }
            p += 1;
            t += 1;
        } else if (pc == '[') {
            const cls = matchCharClass(pat, p + 1, txt[t], case_mode);
            if (!cls.matched) {
                return false;
            }
            if (no_slash_literal and txt[t] == '/') {
                return false;
            }
            p = cls.next_p;
            t += 1;
        } else if (pc == '\\') {
            p += 1;
            if (p >= pat.len) {
                return false;
            }
            if (!byteEq(pat[p], txt[t], case_mode)) {
                return false;
            }
            p += 1;
            t += 1;
        } else {
            if (!byteEq(pc, txt[t], case_mode)) {
                return false;
            }
            p += 1;
            t += 1;
        }
    }
    return t == txt.len;
}

struct CharClassResult {
    matched: bool,
    next_p: usize,
}

fn matchCharClass(pat: []const u8, start: usize, ch: u8, case_mode: Case) -> CharClassResult {
    let i = start;
    if (i >= pat.len) {
        return CharClassResult { matched: false, next_p: i };
    }
    let negated = false;
    if (pat[i] == '!' or pat[i] == '^') {
        negated = true;
        i += 1;
    }
    let hit = false;
    let first = true;
    while (i < pat.len) : (i += 1) {
        if (!first and pat[i] == ']') {
            return CharClassResult {
                matched: if (negated) !hit else hit,
                next_p: i + 1,
            };
        }
        first = false;
        let lo = pat[i];
        if (lo == '\\' and i + 1 < pat.len) {
            i += 1;
            lo = pat[i];
        }
        if (i + 2 < pat.len and pat[i + 1] == '-' and pat[i + 2] != ']') {
            const hi = pat[i + 2];
            const c_cmp = if (case_mode == Case.Fold) std.ascii.toLower(ch) else ch;
            const lo_cmp = if (case_mode == Case.Fold) std.ascii.toLower(lo) else lo;
            const hi_cmp = if (case_mode == Case.Fold) std.ascii.toLower(hi) else hi;
            if (c_cmp >= lo_cmp and c_cmp <= hi_cmp) {
                hit = true;
            }
            i += 2;
        } else if (byteEq(lo, ch, case_mode)) {
            hit = true;
        }
    }
    return CharClassResult { matched: false, next_p: start };
}
