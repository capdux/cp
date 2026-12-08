// Rendered output diffing, unified diff formatting, and whitespace-normalized
// HTML/text snapshot comparison utilities for MiniJinja template testing.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { isSpace } from "cap:ascii";

/// Operation kind in a line-by-line diff.
pub enum LineDiffOp {
    Equal,
    Delete,
    Insert,
}

/// A single diff line entry.
pub struct DiffLine {
    op: LineDiffOp = LineDiffOp.Equal,
    text: []const u8 = "",
    old_line: usize = 0,
    new_line: usize = 0,
}

/// Result of diffing two multi-line rendered template outputs.
pub struct RenderedDiff {
    lines: std.ArrayListUnmanaged(DiffLine) = .empty,
    equal_count: usize = 0,
    added_count: usize = 0,
    removed_count: usize = 0,

    pub static fn init(): RenderedDiff {
        return RenderedDiff{};
    }

    pub fn isIdentical(): bool {
        return _.added_count == 0 && _.removed_count == 0;
    }

    /// Formats the diff as a unified-diff style string (` `, `-`, `+` prefixes).
    pub fn formatUnifiedAlloc(alloc: std.mem.Allocator, old_label: []const u8, new_label: []const u8): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, "--- ")?;
        out.appendSlice(alloc, old_label)?;
        out.appendSlice(alloc, "\n+++ ")?;
        out.appendSlice(alloc, new_label)?;
        out.append(alloc, '\n')?;

        let i: usize = 0;
        while (i < _.lines.items.len) : (i += 1) {
            const dl = _.lines.items[i];
            const prefix: u8 = switch (dl.op) {
                .Equal => ' ',
                .Delete => '-',
                .Insert => '+',
            };
            out.append(alloc, prefix)?;
            out.appendSlice(alloc, dl.text)?;
            out.append(alloc, '\n')?;
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.lines.deinit(alloc);
    }
}

/// Splits `s` into line slices (stripping `\r` before `\n`).
pub fn splitLinesBorrowed(alloc: std.mem.Allocator, s: []const u8): std.ArrayListUnmanaged([]const u8)! {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(alloc);
    if (s.len == 0) return out;

    let pos: usize = 0;
    while (pos <= s.len) {
        let end = pos;
        while (end < s.len && s[end] != '\n') : (end += 1) {}
        let content_end = end;
        if (content_end > pos && s[content_end - 1] == '\r') content_end -= 1;
        out.append(alloc, s[pos..content_end])?;
        if (end >= s.len) break;
        pos = end + 1;
    }
    return out;
}

/// Computes an LCS-based line-by-line diff between `expected` and `actual`.
pub fn diffRenderedOutputs(
    alloc: std.mem.Allocator,
    expected: []const u8,
    actual: []const u8,
): RenderedDiff! {
    let a = splitLinesBorrowed(alloc, expected)?;
    defer a.deinit(alloc);
    let b = splitLinesBorrowed(alloc, actual)?;
    defer b.deinit(alloc);

    const m = a.items.len;
    const n = b.items.len;
    const cols = n + 1;

    // DP table of LCS lengths
    let dp = alloc.alloc(usize, (m + 1) * cols)?;
    defer alloc.free(dp);
    @memset(dp, 0);

    let i = m;
    while (i > 0) {
        i -= 1;
        let j = n;
        while (j > 0) {
            j -= 1;
            if (bytesEq(a.items[i], b.items[j])) {
                dp[i * cols + j] = dp[(i + 1) * cols + (j + 1)] + 1;
            } else {
                const down = dp[(i + 1) * cols + j];
                const right = dp[i * cols + (j + 1)];
                dp[i * cols + j] = if (down >= right) down else right;
            }
        }
    }

    let diff = RenderedDiff.init();
    errdefer diff.deinit(alloc);

    let ai: usize = 0;
    let bi: usize = 0;
    while (ai < m && bi < n) {
        if (bytesEq(a.items[ai], b.items[bi])) {
            diff.lines.append(alloc, DiffLine{
                op: LineDiffOp.Equal,
                text: a.items[ai],
                old_line: ai + 1,
                new_line: bi + 1,
            })?;
            diff.equal_count += 1;
            ai += 1;
            bi += 1;
        } else if (dp[(ai + 1) * cols + bi] >= dp[ai * cols + (bi + 1)]) {
            diff.lines.append(alloc, DiffLine{
                op: LineDiffOp.Delete,
                text: a.items[ai],
                old_line: ai + 1,
                new_line: 0,
            })?;
            diff.removed_count += 1;
            ai += 1;
        } else {
            diff.lines.append(alloc, DiffLine{
                op: LineDiffOp.Insert,
                text: b.items[bi],
                old_line: 0,
                new_line: bi + 1,
            })?;
            diff.added_count += 1;
            bi += 1;
        }
    }
    while (ai < m) : (ai += 1) {
        diff.lines.append(alloc, DiffLine{
            op: LineDiffOp.Delete,
            text: a.items[ai],
            old_line: ai + 1,
            new_line: 0,
        })?;
        diff.removed_count += 1;
    }
    while (bi < n) : (bi += 1) {
        diff.lines.append(alloc, DiffLine{
            op: LineDiffOp.Insert,
            text: b.items[bi],
            old_line: 0,
            new_line: bi + 1,
        })?;
        diff.added_count += 1;
    }

    return diff;
}

/// Collapses runs of whitespace and trims whitespace between HTML tags (`>   <` -> `><`)
/// for whitespace-insensitive HTML template snapshot assertions.
pub fn normalizeHtmlWhitespaceAlloc(alloc: std.mem.Allocator, html: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let in_ws = false;
    let i: usize = 0;
    while (i < html.len) : (i += 1) {
        const b = html[i];
        if (isSpace(b)) {
            in_ws = true;
            continue;
        }
        if (in_ws) {
            if (out.items.len > 0 && out.items[out.items.len - 1] != '>' && b != '<') {
                out.append(alloc, ' ')?;
            }
            in_ws = false;
        }
        out.append(alloc, b)?;
    }
    return out.toOwnedSlice(alloc);
}

/// Compares two rendered HTML strings ignoring insignificant whitespace differences.
pub fn htmlEquiv(alloc: std.mem.Allocator, a: []const u8, b: []const u8): bool! {
    const na = normalizeHtmlWhitespaceAlloc(alloc, a)?;
    defer alloc.free(na);
    const nb = normalizeHtmlWhitespaceAlloc(alloc, b)?;
    defer alloc.free(nb);
    return bytesEq(na, nb);
}
