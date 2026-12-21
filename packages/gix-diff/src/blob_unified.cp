// Blob diffing, unified diff rendering, and line statistics (`blob/mod.rs`, `blob/unified_diff/*`).
// Reuses built-in `cap:diff` (`DiffEngine`, `DiffOpKind`, `DiffEdit`).

const std = @import("std");
import { DiffEngine, DiffOpKind, DiffEdit } from "cap:diff";

/// Diff algorithm selection mirroring `gix_diff::blob::Algorithm`.
pub enum Algorithm {
    Histogram,
    Myers,
    MyersMinimal,

    pub static fn defaultValue(): Algorithm {
        return Algorithm.Histogram;
    }
}

/// Number of leading bytes scanned by Git's binary detection heuristic (`buffer_is_binary`).
pub const BINARY_SNIFF_LEN: usize = 8000;

/// Detects whether `data` should be treated as binary using Git's 8000-byte NUL heuristic.
pub fn isBinaryData(data: []const u8): bool {
    const check_len = if (data.len < BINARY_SNIFF_LEN) data.len else BINARY_SNIFF_LEN;
    return std.mem.indexOfScalar(u8, data[0..check_len], 0) != null;
}

/// Newline style used when rendering unified diff headers and lines.
pub enum NewlineMode {
    Lf,
    Crlf,

    pub fn asStr(): []const u8 {
        return switch (_) {
            NewlineMode.Lf => "\n",
            NewlineMode.Crlf => "\r\n",
        };
    }

    pub static fn detect(before: []const u8, after: []const u8): NewlineMode {
        if (std.mem.indexOf(u8, after, "\r\n") != null) return NewlineMode.Crlf;
        if (std.mem.indexOf(u8, before, "\r\n") != null) return NewlineMode.Crlf;
        return NewlineMode.Lf;
    }
}

/// Context lines before and after each unified diff hunk (`unified_diff::ContextSize`).
pub struct ContextSize {
    pub before: u32,
    pub after: u32,

    pub static fn symmetrical(n: u32): ContextSize {
        return ContextSize { before: n, after: n };
    }

    pub static fn defaultValue(): ContextSize {
        return ContextSize.symmetrical(3);
    }

    pub static fn asymmetrical(before: u32, after: u32): ContextSize {
        return ContextSize { before: before, after: after };
    }
}

/// A contiguous change hunk `(before_start..before_end, after_start..after_end)` in 0-based line indices.
pub struct HunkRange {
    pub before_start: u32,
    pub before_end: u32,
    pub after_start: u32,
    pub after_end: u32,
}

/// Header coordinates for a single unified diff hunk (`@@ -a,b +c,d @@`).
pub struct HunkHeader {
    pub before_hunk_start: u32,
    pub before_hunk_len: u32,
    pub after_hunk_start: u32,
    pub after_hunk_len: u32,

    pub static fn fromHunkRange(h: HunkRange): HunkHeader {
        const blen = h.before_end - h.before_start;
        const alen = h.after_end - h.after_start;
        const bstart: u32 = if (blen == 0) h.before_start else h.before_start + 1;
        const astart: u32 = if (alen == 0) h.after_start else h.after_start + 1;
        return HunkHeader {
            before_hunk_start: bstart,
            before_hunk_len: blen,
            after_hunk_start: astart,
            after_hunk_len: alen,
        };
    }

    /// Formats `@@ -before_start,before_len +after_start,after_len @@` into `out`.
    pub fn format(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.appendSlice(alloc, "@@ -");
        let tmp: [64]u8 = undefined;
        if (_.before_hunk_len == 1) {
            const s = std.fmt.bufPrint(&tmp, "{d}", .{_.before_hunk_start}) catch "";
            try out.appendSlice(alloc, s);
        } else {
            const s = std.fmt.bufPrint(&tmp, "{d},{d}", .{ _.before_hunk_start, _.before_hunk_len }) catch "";
            try out.appendSlice(alloc, s);
        }
        try out.appendSlice(alloc, " +");
        if (_.after_hunk_len == 1) {
            const s = std.fmt.bufPrint(&tmp, "{d}", .{_.after_hunk_start}) catch "";
            try out.appendSlice(alloc, s);
        } else {
            const s = std.fmt.bufPrint(&tmp, "{d},{d}", .{ _.after_hunk_start, _.after_hunk_len }) catch "";
            try out.appendSlice(alloc, s);
        }
        try out.appendSlice(alloc, " @@");
    }
}

/// Summary line counts computed from a blob diff (`gix_diff::blob::diff::LineCounts`).
pub struct DiffLineStats {
    pub removals: u32,
    pub insertions: u32,
    pub hunks: u32,
    pub is_binary: bool,

    pub static fn zero(): DiffLineStats {
        return DiffLineStats {
            removals: 0,
            insertions: 0,
            hunks: 0,
            is_binary: false,
        };
    }

    pub fn totalChangedLines(): u32 {
        return _.removals + _.insertions;
    }

    pub fn isEmpty(): bool {
        return _.removals == 0 && _.insertions == 0;
    }
}

/// Options controlling blob line diffing and unified diff formatting.
pub struct UnifiedDiffOptions {
    pub algorithm: Algorithm,
    pub context: ContextSize,
    pub newline: NewlineMode?,
    pub include_file_headers: bool,
    pub old_path: ([]const u8)?,
    pub new_path: ([]const u8)?,

    pub static fn defaultValue(): UnifiedDiffOptions {
        return UnifiedDiffOptions {
            algorithm: Algorithm.Histogram,
            context: ContextSize.defaultValue(),
            newline: null,
            include_file_headers: false,
            old_path: null,
            new_path: null,
        };
    }

    pub fn withHeaders(old_p: []const u8, new_p: []const u8): UnifiedDiffOptions {
        return UnifiedDiffOptions {
            algorithm: _.algorithm,
            context: _.context,
            newline: _.newline,
            include_file_headers: true,
            old_path: old_p,
            new_path: new_p,
        };
    }
}

/// Computes `DiffEdit`s using `cap:diff`'s `DiffEngine.diffLines` and converts them to `HunkRange`s.
pub fn computeHunkRanges(
    alloc: std.mem.Allocator,
    before: []const u8,
    after: []const u8,
): !std.ArrayList(HunkRange) {
    let hunks = std.ArrayList(HunkRange).empty;
    errdefer hunks.deinit(alloc);

    const edits = DiffEngine.diffLines(alloc, before, after) catch return error.DiffEngineFailed;
    defer { unsafe { alloc.free(edits); } }

    let b_idx: u32 = 0;
    let a_idx: u32 = 0;
    let in_hunk = false;
    let cur = HunkRange { before_start: 0, before_end: 0, after_start: 0, after_end: 0 };

    for (ed of edits) {
        switch (ed.kind) {
            DiffOpKind.Equal => {
                if (in_hunk) {
                    try hunks.append(alloc, cur);
                    in_hunk = false;
                }
                b_idx += 1;
                a_idx += 1;
            },
            DiffOpKind.Delete => {
                if (!in_hunk) {
                    in_hunk = true;
                    cur = HunkRange {
                        before_start: b_idx,
                        before_end: b_idx,
                        after_start: a_idx,
                        after_end: a_idx,
                    };
                }
                b_idx += 1;
                cur.before_end = b_idx;
            },
            DiffOpKind.Insert => {
                if (!in_hunk) {
                    in_hunk = true;
                    cur = HunkRange {
                        before_start: b_idx,
                        before_end: b_idx,
                        after_start: a_idx,
                        after_end: a_idx,
                    };
                }
                a_idx += 1;
                cur.after_end = a_idx;
            },
        }
    }
    if (in_hunk) {
        try hunks.append(alloc, cur);
    }
    return hunks;
}

/// Computes `DiffLineStats` between `before` and `after` using `cap:diff`.
pub fn computeBlobLineStats(
    alloc: std.mem.Allocator,
    before: []const u8,
    after: []const u8,
    _algorithm: Algorithm,
): !DiffLineStats {
    if (isBinaryData(before) || isBinaryData(after)) {
        return DiffLineStats {
            removals: 0,
            insertions: 0,
            hunks: 0,
            is_binary: true,
        };
    }
    if (std.mem.eql(u8, before, after)) {
        return DiffLineStats.zero();
    }

    let hunks = try computeHunkRanges(alloc, before, after);
    defer hunks.deinit(alloc);

    let stats = DiffLineStats.zero();
    for (h of hunks.items) {
        stats.hunks += 1;
        stats.removals += h.before_end - h.before_start;
        stats.insertions += h.after_end - h.after_start;
    }
    return stats;
}

/// Computes a unified diff string between `before` and `after`.
pub fn computeUnifiedDiff(
    alloc: std.mem.Allocator,
    before: []const u8,
    after: []const u8,
    opts: UnifiedDiffOptions,
): ![]u8 {
    return renderUnifiedDiffDetailed(alloc, before, after, opts);
}

/// Splits `content` into raw line slices (retaining trailing `\n` on each line).
pub fn splitLinesPreserveNewline(alloc: std.mem.Allocator, content: []const u8): !std.ArrayList([]const u8) {
    let lines = std.ArrayList([]const u8).empty;
    errdefer lines.deinit(alloc);
    if (content.len == 0) return lines;

    let start: usize = 0;
    let i: usize = 0;
    while (i < content.len) {
        if (content[i] == '\n') {
            try lines.append(alloc, content[start .. i + 1]);
            start = i + 1;
        }
        i += 1;
    }
    if (start < content.len) {
        try lines.append(alloc, content[start..]);
    }
    return lines;
}

/// Renders a hunk-by-hunk unified diff with asymmetric context support and
/// explicit `\ No newline at end of file` markers.
pub fn renderUnifiedDiffDetailed(
    alloc: std.mem.Allocator,
    before: []const u8,
    after: []const u8,
    opts: UnifiedDiffOptions,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    const nl = if (n := opts.newline) n.asStr() else NewlineMode.detect(before, after).asStr();

    if (std.mem.eql(u8, before, after)) {
        return out.toOwnedSlice(alloc);
    }
    if (isBinaryData(before) || isBinaryData(after)) {
        const op = opts.old_path orelse "a/file";
        const np = opts.new_path orelse "b/file";
        try out.appendSlice(alloc, "Binary files ");
        try out.appendSlice(alloc, op);
        try out.appendSlice(alloc, " and ");
        try out.appendSlice(alloc, np);
        try out.appendSlice(alloc, " differ");
        try out.appendSlice(alloc, nl);
        return out.toOwnedSlice(alloc);
    }

    if (opts.include_file_headers) {
        try out.appendSlice(alloc, "--- ");
        try out.appendSlice(alloc, opts.old_path orelse "a");
        try out.appendSlice(alloc, nl);
        try out.appendSlice(alloc, "+++ ");
        try out.appendSlice(alloc, opts.new_path orelse "b");
        try out.appendSlice(alloc, nl);
    }

    let before_lines = try splitLinesPreserveNewline(alloc, before);
    defer before_lines.deinit(alloc);
    let after_lines = try splitLinesPreserveNewline(alloc, after);
    defer after_lines.deinit(alloc);

    let hunks = try computeHunkRanges(alloc, before, after);
    defer hunks.deinit(alloc);
    if (hunks.items.len == 0) {
        return out.toOwnedSlice(alloc);
    }

    // Group hunks whose context windows overlap.
    const ctx_before = opts.context.before;
    const ctx_after = opts.context.after;
    let hi: usize = 0;
    while (hi < hunks.items.len) {
        let group_end = hi;
        while (group_end + 1 < hunks.items.len) {
            const cur = hunks.items[group_end];
            const nxt = hunks.items[group_end + 1];
            const gap_before = nxt.before_start - cur.before_end;
            if (gap_before <= ctx_before + ctx_after) {
                group_end += 1;
            } else {
                break;
            }
        }

        const first_h = hunks.items[hi];
        const last_h = hunks.items[group_end];
        const b_start: u32 = if (first_h.before_start > ctx_before) first_h.before_start - ctx_before else 0;
        const a_start: u32 = if (first_h.after_start > ctx_before) first_h.after_start - ctx_before else 0;
        const b_limit = @as(u32, @intCast(before_lines.items.len));
        const a_limit = @as(u32, @intCast(after_lines.items.len));
        const b_end: u32 = if (last_h.before_end + ctx_after < b_limit) last_h.before_end + ctx_after else b_limit;
        const a_end: u32 = if (last_h.after_end + ctx_after < a_limit) last_h.after_end + ctx_after else a_limit;

        const hdr = HunkHeader {
            before_hunk_start: if (b_end == b_start) b_start else b_start + 1,
            before_hunk_len: b_end - b_start,
            after_hunk_start: if (a_end == a_start) a_start else a_start + 1,
            after_hunk_len: a_end - a_start,
        };
        try hdr.format(alloc, &out);
        try out.appendSlice(alloc, nl);

        let cur_b = b_start;
        let cur_a = a_start;
        let g = hi;
        while (g <= group_end) {
            const h = hunks.items[g];
            // Leading context
            while (cur_b < h.before_start) {
                const line = before_lines.items[cur_b];
                try out.append(alloc, ' ');
                try out.appendSlice(alloc, line);
                if (line.len == 0 || line[line.len - 1] != '\n') {
                    try out.appendSlice(alloc, nl);
                    try out.appendSlice(alloc, "\\ No newline at end of file");
                    try out.appendSlice(alloc, nl);
                }
                cur_b += 1;
                cur_a += 1;
            }
            // Removed lines
            while (cur_b < h.before_end) {
                const line = before_lines.items[cur_b];
                try out.append(alloc, '-');
                try out.appendSlice(alloc, line);
                if (line.len == 0 || line[line.len - 1] != '\n') {
                    try out.appendSlice(alloc, nl);
                    try out.appendSlice(alloc, "\\ No newline at end of file");
                    try out.appendSlice(alloc, nl);
                }
                cur_b += 1;
            }
            // Added lines
            while (cur_a < h.after_end) {
                const line = after_lines.items[cur_a];
                try out.append(alloc, '+');
                try out.appendSlice(alloc, line);
                if (line.len == 0 || line[line.len - 1] != '\n') {
                    try out.appendSlice(alloc, nl);
                    try out.appendSlice(alloc, "\\ No newline at end of file");
                    try out.appendSlice(alloc, nl);
                }
                cur_a += 1;
            }
            g += 1;
        }
        // Trailing context
        while (cur_b < b_end) {
            const line = before_lines.items[cur_b];
            try out.append(alloc, ' ');
            try out.appendSlice(alloc, line);
            if (line.len == 0 || line[line.len - 1] != '\n') {
                try out.appendSlice(alloc, nl);
                try out.appendSlice(alloc, "\\ No newline at end of file");
                try out.appendSlice(alloc, nl);
            }
            cur_b += 1;
        }

        hi = group_end + 1;
    }

    return out.toOwnedSlice(alloc);
}
