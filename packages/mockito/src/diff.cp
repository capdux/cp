// packages/mockito/src/diff.cp
// Human-readable line-level diff formatter for mock mismatch diagnostics.
const std = @import("std");

pub const DiffTag = enum {
    equal,
    delete,
    insert,
};

pub struct DiffLine {
    pub tag: DiffTag,
    pub text: []const u8,
}

/// Normalize CRLF (`\r\n`) to LF (`\n`) into a newly allocated buffer.
pub fn normalizeLineEndings(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r' and i + 1 < input.len and input[i + 1] == '\n') {
            out.append(alloc, '\n')?;
            i += 2;
        } else {
            out.append(alloc, input[i])?;
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

fn splitLines(alloc: std.mem.Allocator, text: []const u8): ![][]const u8 {
    let lines: std.ArrayList([]const u8) = .empty;
    errdefer lines.deinit(alloc);
    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '\n') {
            lines.append(alloc, text[start .. i + 1])?;
            start = i + 1;
        }
        i += 1;
    }
    if (start < text.len) {
        lines.append(alloc, text[start..])?;
    }
    return lines.toOwnedSlice(alloc);
}

/// Compute a line-level diff sequence using an LCS dynamic programming table.
pub fn computeLineDiff(
    alloc: std.mem.Allocator,
    expected_lines: []const []const u8,
    actual_lines: []const []const u8,
): ![]DiffLine {
    const m = expected_lines.len;
    const n = actual_lines.len;
    const cols = n + 1;
    let dp = alloc.alloc(usize, (m + 1) * cols)?;
    defer alloc.free(dp);
    @memset(dp, 0);

    let i: usize = m;
    while (i > 0) {
        i -= 1;
        let j: usize = n;
        while (j > 0) {
            j -= 1;
            if (std.mem.eql(u8, expected_lines[i], actual_lines[j])) {
                dp[i * cols + j] = dp[(i + 1) * cols + (j + 1)] + 1;
            } else {
                const down = dp[(i + 1) * cols + j];
                const right = dp[i * cols + (j + 1)];
                dp[i * cols + j] = if (down >= right) down else right;
            }
        }
    }

    let ops: std.ArrayList(DiffLine) = .empty;
    errdefer ops.deinit(alloc);
    let ei: usize = 0;
    let ai: usize = 0;
    while (ei < m and ai < n) {
        if (std.mem.eql(u8, expected_lines[ei], actual_lines[ai])) {
            ops.append(alloc, DiffLine{ .tag = .equal, .text = expected_lines[ei] })?;
            ei += 1;
            ai += 1;
        } else if (dp[(ei + 1) * cols + ai] >= dp[ei * cols + (ai + 1)]) {
            ops.append(alloc, DiffLine{ .tag = .delete, .text = expected_lines[ei] })?;
            ei += 1;
        } else {
            ops.append(alloc, DiffLine{ .tag = .insert, .text = actual_lines[ai] })?;
            ai += 1;
        }
    }
    while (ei < m) {
        ops.append(alloc, DiffLine{ .tag = .delete, .text = expected_lines[ei] })?;
        ei += 1;
    }
    while (ai < n) {
        ops.append(alloc, DiffLine{ .tag = .insert, .text = actual_lines[ai] })?;
        ai += 1;
    }
    return ops.toOwnedSlice(alloc);
}

/// Compare `expected` and `actual` HTTP request strings, returning a plain diff.
pub fn compare(alloc: std.mem.Allocator, expected: []const u8, actual: []const u8): ![]u8 {
    return compareWithOptions(alloc, expected, actual, false);
}

/// Compare `expected` and `actual` HTTP request strings with optional ANSI color codes.
pub fn compareWithOptions(
    alloc: std.mem.Allocator,
    expected: []const u8,
    actual: []const u8,
    colored: bool,
): ![]u8 {
    const clean_expected = normalizeLineEndings(alloc, expected)?;
    defer alloc.free(clean_expected);
    const clean_actual = normalizeLineEndings(alloc, actual)?;
    defer alloc.free(clean_actual);

    const exp_lines = splitLines(alloc, clean_expected)?;
    defer alloc.free(exp_lines);
    const act_lines = splitLines(alloc, clean_actual)?;
    defer alloc.free(act_lines);

    const ops = computeLineDiff(alloc, exp_lines, act_lines)?;
    defer alloc.free(ops);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    for (op of ops) {
        switch (op.tag) {
            .equal => {
                out.appendSlice(alloc, "  ")?;
                out.appendSlice(alloc, op.text)?;
            },
            .delete => {
                if (colored) out.appendSlice(alloc, "\x1b[31m")?;
                out.appendSlice(alloc, "- ")?;
                out.appendSlice(alloc, op.text)?;
                if (colored) out.appendSlice(alloc, "\x1b[0m")?;
            },
            .insert => {
                if (colored) out.appendSlice(alloc, "\x1b[32m")?;
                out.appendSlice(alloc, "+ ")?;
                out.appendSlice(alloc, op.text)?;
                if (colored) out.appendSlice(alloc, "\x1b[0m")?;
            },
        }
    }
    out.append(alloc, '\n')?;
    return out.toOwnedSlice(alloc);
}
