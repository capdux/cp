// packages/httpmock/src/server_comparison.cp
// String, byte, integer, hostname, regex comparison and edit-distance algorithms,
// plus token-based Myers/LCS diffing for mismatch diagnostics.
// Mirrors crates.io/httpmock@0.9.0 src/server/matchers/comparison.rs & diff_str.
const std = @import("std");
import { HttpMockBytes, HttpMockRegex } from "./common_types.cp";
import { Diff, DiffKind, DiffResult, Tokenizer } from "./common_model.cp";

// ============================================================================
// String Prefix / Suffix / Substring / Equality / Hostname Comparison
// ============================================================================

pub fn stringHasPrefix(
    case_sensitive: bool,
    negated: bool,
    expected: ([]const u8)?,
    actual: ([]const u8)?,
): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const matched = if (case_sensitive)
        std.mem.startsWith(u8, act, exp)
    else
        startsWithIgnoreCase(act, exp);
    return if (negated) !matched else matched;
}

pub fn distanceForPrefix(
    alloc: std.mem.Allocator,
    case_sensitive: bool,
    negated: bool,
    expected: ([]const u8)?,
    actual: ([]const u8)?,
): usize! {
    const exp = expected ?? return 0;
    const act = actual ?? return if (negated) 0 else exp.len;
    if (stringHasPrefix(case_sensitive, negated, exp, act)) return 0;
    if (negated) {
        return exp.len;
    }
    const prefix_window = if (act.len > exp.len) act[0..exp.len] else act;
    return try levenshteinDistance(alloc, case_sensitive, exp, prefix_window);
}

pub fn stringHasSuffix(
    case_sensitive: bool,
    negated: bool,
    expected: ([]const u8)?,
    actual: ([]const u8)?,
): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const matched = if (case_sensitive)
        std.mem.endsWith(u8, act, exp)
    else
        endsWithIgnoreCase(act, exp);
    return if (negated) !matched else matched;
}

pub fn distanceForSuffix(
    alloc: std.mem.Allocator,
    case_sensitive: bool,
    negated: bool,
    expected: ([]const u8)?,
    actual: ([]const u8)?,
): usize! {
    const exp = expected ?? return 0;
    const act = actual ?? return if (negated) 0 else exp.len;
    if (stringHasSuffix(case_sensitive, negated, exp, act)) return 0;
    if (negated) {
        return exp.len;
    }
    const suffix_window = if (act.len > exp.len) act[act.len - exp.len ..] else act;
    return try levenshteinDistance(alloc, case_sensitive, exp, suffix_window);
}

pub fn stringIncludes(
    case_sensitive: bool,
    negated: bool,
    expected: ([]const u8)?,
    actual: ([]const u8)?,
): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const matched = if (exp.len == 0)
        true
    else if (case_sensitive)
        std.mem.indexOf(u8, act, exp) != null
    else
        containsIgnoreCase(act, exp);
    return if (negated) !matched else matched;
}

pub fn distanceForSubstring(
    case_sensitive: bool,
    negated: bool,
    expected: ([]const u8)?,
    actual: ([]const u8)?,
): usize {
    const exp = expected ?? return 0;
    const act = actual ?? return if (negated) 0 else exp.len;
    if (stringIncludes(case_sensitive, negated, exp, act)) return 0;
    if (negated) {
        return exp.len;
    }
    const lcs = longestCommonSubstring(case_sensitive, exp, act);
    if (lcs >= exp.len) return 0;
    return exp.len - lcs;
}

/// Computes the length of the longest common contiguous substring between `s1` and `s2`.
/// Uses O(min(m,n)) space with capping for very large inputs to keep matcher distance fast.
pub fn longestCommonSubstring(case_sensitive: bool, s1: []const u8, s2: []const u8): usize {
    if (s1.len == 0 || s2.len == 0) return 0;
    const a = leadingWindow(s1, 512);
    const b = leadingWindow(s2, 512);

    let prev: [513]usize = [0; 513];
    let curr: [513]usize = [0; 513];
    let best: usize = 0;

    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        curr[0] = 0;
        let j: usize = 0;
        while (j < b.len) : (j += 1) {
            const eq = if (case_sensitive)
                a[i] == b[j]
            else
                std.ascii.toLower(a[i]) == std.ascii.toLower(b[j]);
            if (eq) {
                curr[j + 1] = prev[j] + 1;
                if (curr[j + 1] > best) best = curr[j + 1];
            } else {
                curr[j + 1] = 0;
            }
        }
        let k: usize = 0;
        while (k <= b.len) : (k += 1) {
            prev[k] = curr[k];
        }
    }
    return best;
}

pub fn stringEquals(
    case_sensitive: bool,
    negated: bool,
    expected: ([]const u8)?,
    actual: ([]const u8)?,
): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const matched = if (case_sensitive)
        std.mem.eql(u8, exp, act)
    else
        std.ascii.eqlIgnoreCase(exp, act);
    return if (negated) !matched else matched;
}

/// Hostname comparison (case-insensitive, strips optional trailing dot per DNS conventions).
pub fn hostnameEquals(
    negated: bool,
    expected: ([]const u8)?,
    actual: ([]const u8)?,
): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const e_norm = stripTrailingDot(exp);
    const a_norm = stripTrailingDot(act);
    const matched = std.ascii.eqlIgnoreCase(e_norm, a_norm);
    return if (negated) !matched else matched;
}

fn stripTrailingDot(h: []const u8): []const u8 {
    if (h.len > 0 && h[h.len - 1] == '.') return h[0 .. h.len - 1];
    return h;
}

/// Levenshtein edit distance between optional strings (mirrors `string_distance`).
pub fn stringDistance(
    alloc: std.mem.Allocator,
    case_sensitive: bool,
    expected: ([]const u8)?,
    actual: ([]const u8)?,
): usize! {
    const exp = expected ?? "";
    const act = actual ?? "";
    return try levenshteinDistance(alloc, case_sensitive, exp, act);
}

/// Windowed Levenshtein edit distance (caps at 512 bytes for O(1) worst-case latency).
pub fn levenshteinDistance(
    alloc: std.mem.Allocator,
    case_sensitive: bool,
    s1: []const u8,
    s2: []const u8,
): usize! {
    const a = leadingWindow(s1, 512);
    const b = leadingWindow(s2, 512);
    const m = a.len;
    const n = b.len;
    const tail_diff: usize = if (s1.len > m || s2.len > n)
        absDiff(s1.len - m, s2.len - n)
    else
        0;

    if (m == 0) return n + tail_diff;
    if (n == 0) return m + tail_diff;

    let prev = try alloc.alloc(usize, n + 1);
    defer alloc.free(prev);
    let curr = try alloc.alloc(usize, n + 1);
    defer alloc.free(curr);

    let j: usize = 0;
    while (j <= n) : (j += 1) prev[j] = j;

    let i: usize = 0;
    while (i < m) : (i += 1) {
        curr[0] = i + 1;
        let k: usize = 0;
        while (k < n) : (k += 1) {
            const same = if (case_sensitive)
                a[i] == b[k]
            else
                std.ascii.toLower(a[i]) == std.ascii.toLower(b[k]);
            const cost: usize = if (same) 0 else 1;
            const del = prev[k + 1] + 1;
            const ins = curr[k] + 1;
            const sub = prev[k] + cost;
            curr[k + 1] = min3(del, ins, sub);
        }
        @memcpy(prev, curr);
    }

    return prev[n] + tail_diff;
}

pub fn leadingWindow(text: []const u8, max_bytes: usize): []const u8 {
    if (text.len <= max_bytes) return text;
    return text[0..max_bytes];
}

// ============================================================================
// Integer & Byte-Slice Comparisons & Distances
// ============================================================================

pub fn u16Equals(negated: bool, expected: u16?, actual: u16?): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const matched = exp == act;
    return if (negated) !matched else matched;
}

pub fn u16Distance(expected: u16?, actual: u16?): usize {
    const exp = expected ?? return 0;
    const act = actual ?? return 1;
    return if (exp == act) 0 else 1;
}

pub fn bytesEquals(
    negated: bool,
    expected: (*const HttpMockBytes)?,
    actual: (*const HttpMockBytes)?,
): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const matched = std.mem.eql(u8, exp.asSlice(), act.asSlice());
    return if (negated) !matched else matched;
}

pub fn bytesIncludes(
    negated: bool,
    expected: (*const HttpMockBytes)?,
    actual: (*const HttpMockBytes)?,
): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const matched = act.contains(exp.asSlice());
    return if (negated) !matched else matched;
}

pub fn bytesHasPrefix(
    negated: bool,
    expected: (*const HttpMockBytes)?,
    actual: (*const HttpMockBytes)?,
): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const matched = std.mem.startsWith(u8, act.asSlice(), exp.asSlice());
    return if (negated) !matched else matched;
}

pub fn bytesHasSuffix(
    negated: bool,
    expected: (*const HttpMockBytes)?,
    actual: (*const HttpMockBytes)?,
): bool {
    const exp = expected ?? return true;
    const act = actual ?? return negated;
    const matched = std.mem.endsWith(u8, act.asSlice(), exp.asSlice());
    return if (negated) !matched else matched;
}

pub fn bytesDistance(
    alloc: std.mem.Allocator,
    expected: []const u8,
    actual: []const u8,
): usize! {
    return try levenshteinDistance(alloc, true, expected, actual);
}

pub fn bytesAffixDistance(
    alloc: std.mem.Allocator,
    is_prefix: bool,
    negated: bool,
    expected: []const u8,
    actual: []const u8,
): usize! {
    const matched = if (is_prefix)
        std.mem.startsWith(u8, actual, expected)
    else
        std.mem.endsWith(u8, actual, expected);
    if (negated) {
        return if (!matched) 0 else expected.len;
    }
    if (matched) return 0;
    const win = if (actual.len > expected.len)
        (if (is_prefix) actual[0..expected.len] else actual[actual.len - expected.len ..])
    else
        actual;
    return try levenshteinDistance(alloc, true, expected, win);
}

// ============================================================================
// Regex Matching & Distance
// ============================================================================

pub fn regexUnmatchedLength(text: []const u8, re: *const HttpMockRegex): usize {
    return re.unmatchedLength(text);
}

pub fn stringMatchesRegex(
    negated: bool,
    expected: (*const HttpMockRegex)?,
    actual: ([]const u8)?,
): bool {
    const re = expected ?? return true;
    const act = actual ?? return negated;
    const matched = re.isMatch(act);
    return if (negated) !matched else matched;
}

pub fn regexStringDistance(
    expected: (*const HttpMockRegex)?,
    actual: ([]const u8)?,
): usize {
    const re = expected ?? return 0;
    const act = actual ?? return 1;
    if (re.isMatch(act)) return 0;
    const unmatched = re.unmatchedLength(act);
    return if (unmatched == 0) 1 else unmatched;
}

// ============================================================================
// Tokenized LCS Diff Engine (mirrors server/matchers/generic.rs::diff_str)
// ============================================================================

/// Compute token-level diff (`Line`, `Word`, or `Character`) between `base` (expected) and `edit` (actual).
pub fn diffStr(
    alloc: std.mem.Allocator,
    base: []const u8,
    edit: []const u8,
    tokenizer: Tokenizer,
): DiffResult! {
    let base_toks = try tokenize(alloc, base, tokenizer);
    defer base_toks.deinit(alloc);
    let edit_toks = try tokenize(alloc, edit, tokenizer);
    defer edit_toks.deinit(alloc);

    const m = base_toks.items.len;
    const n = edit_toks.items.len;

    // Cap DP table for very large inputs by falling back to whole-block diff
    if (m * n > 40000) {
        let res = DiffResult {
            differences: .empty,
            distance: if (std.mem.eql(u8, base, edit)) 0.0 else 1.0,
            tokenizer: tokenizer,
        };
        errdefer res.deinit(alloc);
        if (std.mem.eql(u8, base, edit)) {
            try res.differences.append(alloc, try Diff.init(alloc, DiffKind.Same, base));
        } else {
            if (base.len > 0) try res.differences.append(alloc, try Diff.init(alloc, DiffKind.Rem, base));
            if (edit.len > 0) try res.differences.append(alloc, try Diff.init(alloc, DiffKind.Add, edit));
        }
        return res;
    }

    // Standard LCS DP table
    const stride = n + 1;
    let dp = try alloc.alloc(usize, (m + 1) * stride);
    defer alloc.free(dp);
    @memset(dp, 0);

    let i: usize = m;
    while (i > 0) {
        i -= 1;
        let j: usize = n;
        while (j > 0) {
            j -= 1;
            if (std.mem.eql(u8, base_toks.items[i], edit_toks.items[j])) {
                dp[i * stride + j] = dp[(i + 1) * stride + (j + 1)] + 1;
            } else {
                const down = dp[(i + 1) * stride + j];
                const right = dp[i * stride + (j + 1)];
                dp[i * stride + j] = if (down >= right) down else right;
            }
        }
    }

    // Backtrack to emit raw diff operations
    let raw_diffs: std.ArrayListUnmanaged(Diff) = .empty;
    defer {
        for (*d of raw_diffs.items) d.deinit(alloc);
        raw_diffs.deinit(alloc);
    }

    let bi: usize = 0;
    let ei: usize = 0;
    let changes: usize = 0;
    while (bi < m && ei < n) {
        if (std.mem.eql(u8, base_toks.items[bi], edit_toks.items[ei])) {
            try raw_diffs.append(alloc, try Diff.init(alloc, DiffKind.Same, base_toks.items[bi]));
            bi += 1;
            ei += 1;
        } else if (dp[(bi + 1) * stride + ei] >= dp[bi * stride + (ei + 1)]) {
            try raw_diffs.append(alloc, try Diff.init(alloc, DiffKind.Rem, base_toks.items[bi]));
            bi += 1;
            changes += 1;
        } else {
            try raw_diffs.append(alloc, try Diff.init(alloc, DiffKind.Add, edit_toks.items[ei]));
            ei += 1;
            changes += 1;
        }
    }
    while (bi < m) : (bi += 1) {
        try raw_diffs.append(alloc, try Diff.init(alloc, DiffKind.Rem, base_toks.items[bi]));
        changes += 1;
    }
    while (ei < n) : (ei += 1) {
        try raw_diffs.append(alloc, try Diff.init(alloc, DiffKind.Add, edit_toks.items[ei]));
        changes += 1;
    }

    // Merge consecutive runs of the same DiffKind
    const sep = tokenizer.separator();
    let merged: std.ArrayListUnmanaged(Diff) = .empty;
    errdefer {
        for (*d of merged.items) d.deinit(alloc);
        merged.deinit(alloc);
    }

    let idx: usize = 0;
    while (idx < raw_diffs.items.len) {
        const kind = raw_diffs.items[idx].kind;
        let run: std.ArrayListUnmanaged(u8) = .empty;
        errdefer run.deinit(alloc);
        let first = true;
        while (idx < raw_diffs.items.len && raw_diffs.items[idx].kind == kind) : (idx += 1) {
            if (!first && sep.len > 0) try run.appendSlice(alloc, sep);
            first = false;
            try run.appendSlice(alloc, raw_diffs.items[idx].text);
        }
        try merged.append(alloc, Diff { kind: kind, text: try run.toOwnedSlice(alloc) });
    }

    const total = m + n;
    const dist: f32 = if (total == 0)
        0.0
    else
        @as(f32, @floatFromInt(changes)) / @as(f32, @floatFromInt(total));

    return DiffResult {
        differences: merged,
        distance: dist,
        tokenizer: tokenizer,
    };
}

fn tokenize(
    alloc: std.mem.Allocator,
    text: []const u8,
    tokenizer: Tokenizer,
): std.ArrayListUnmanaged([]const u8)! {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(alloc);
    if (text.len == 0) return out;

    switch (tokenizer) {
        Tokenizer.Line => {
            let start: usize = 0;
            while (start <= text.len) {
                const nl = std.mem.indexOfScalarPos(u8, text, start, '\n') ?? text.len;
                try out.append(alloc, text[start..nl]);
                if (nl >= text.len) break;
                start = nl + 1;
            }
        },
        Tokenizer.Word => {
            let start: usize = 0;
            while (start <= text.len) {
                const sp = std.mem.indexOfScalarPos(u8, text, start, ' ') ?? text.len;
                try out.append(alloc, text[start..sp]);
                if (sp >= text.len) break;
                start = sp + 1;
            }
        },
        Tokenizer.Character => {
            let i: usize = 0;
            while (i < text.len) : (i += 1) {
                try out.append(alloc, text[i .. i + 1]);
            }
        },
    }
    return out;
}

// ============================================================================
// Private ASCII helpers
// ============================================================================

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return std.ascii.eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

fn endsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    return std.ascii.eqlIgnoreCase(haystack[haystack.len - suffix.len ..], suffix);
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn min3(a: usize, b: usize, c: usize): usize {
    const ab = if (a < b) a else b;
    return if (ab < c) ab else c;
}

fn absDiff(a: usize, b: usize): usize {
    return if (a >= b) a - b else b - a;
}
