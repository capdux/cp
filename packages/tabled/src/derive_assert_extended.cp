// Extended assertion & verification utilities, rich display formatters,
// and multi-table `GridMatrix` composer.
// Ported from `tabled/src/{assert/mod.rs, derive/display/mod.rs, macros/col.rs, macros/row.rs}`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    AlignmentHorizontal,
    getLineWidth,
    getTextDimension,
    stripAnsiAlloc,
} from "../../papergrid/src/index.cp";
import { Style } from "./style.cp";
import { Table, TableOption } from "./tables.cp";
import { truncateLine, wrapText } from "./util.cp";

// ---- Rich Display Helpers (`tabled::derive::display` extensions) ----

/// Formats a byte count into human-readable units (`B`, `KiB`, `MiB`, `GiB`, `TiB`).
pub fn displayBytes(alloc: std.mem.Allocator, bytes: u64): ![]u8 {
    if (bytes < 1024) {
        return try std.fmt.allocPrint(alloc, "{d} B", .{ bytes });
    }
    const fbytes: f64 = @floatFromInt(bytes);
    if (bytes < 1024 * 1024) {
        return try std.fmt.allocPrint(alloc, "{d:.2} KiB", .{ fbytes / 1024.0 });
    }
    if (bytes < 1024 * 1024 * 1024) {
        return try std.fmt.allocPrint(alloc, "{d:.2} MiB", .{ fbytes / (1024.0 * 1024.0) });
    }
    if (bytes < 1024 * 1024 * 1024 * 1024) {
        return try std.fmt.allocPrint(alloc, "{d:.2} GiB", .{ fbytes / (1024.0 * 1024.0 * 1024.0) });
    }
    return try std.fmt.allocPrint(alloc, "{d:.2} TiB", .{ fbytes / (1024.0 * 1024.0 * 1024.0 * 1024.0) });
}

/// Formats a duration in milliseconds into human-readable form (`ms`, `s`, `m s`, `h m`).
pub fn displayDurationMs(alloc: std.mem.Allocator, ms: u64): ![]u8 {
    if (ms < 1000) {
        return try std.fmt.allocPrint(alloc, "{d}ms", .{ ms });
    }
    const secs = ms / 1000;
    const rem_ms = ms % 1000;
    if (secs < 60) {
        if (rem_ms == 0) return try std.fmt.allocPrint(alloc, "{d}s", .{ secs });
        return try std.fmt.allocPrint(alloc, "{d}.{d:0>3}s", .{ secs, rem_ms });
    }
    const mins = secs / 60;
    const rem_s = secs % 60;
    if (mins < 60) {
        return try std.fmt.allocPrint(alloc, "{d}m {d}s", .{ mins, rem_s });
    }
    const hrs = mins / 60;
    const rem_m = mins % 60;
    return try std.fmt.allocPrint(alloc, "{d}h {d}m", .{ hrs, rem_m });
}

/// Formats a floating-point fraction (e.g. `0.854` -> `"85.4%"`).
pub fn displayPercent(alloc: std.mem.Allocator, ratio: f64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{d:.1}%", .{ ratio * 100.0 });
}

/// Formats a currency value with symbol prefix (e.g. `"$123.45"`).
pub fn displayCurrency(alloc: std.mem.Allocator, symbol: []const u8, amount: f64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "{s}{d:.2}", .{ symbol, amount });
}

/// Formats an unsigned integer in hexadecimal with `0x` prefix.
pub fn displayHex(alloc: std.mem.Allocator, value: u64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "0x{x}", .{ value });
}

/// Formats an unsigned integer in binary with `0b` prefix.
pub fn displayBinary(alloc: std.mem.Allocator, value: u64): ![]u8 {
    return try std.fmt.allocPrint(alloc, "0b{b}", .{ value });
}

/// Formats a list of strings as a bulleted multi-line cell (`• item`).
pub fn displayBullets(alloc: std.mem.Allocator, items: []const []const u8, bullet: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < items.len) {
        defer i += 1;
        if (i > 0) try out.appendByte('\n');
        try out.appendSlice(bullet);
        try out.appendSlice(items[i]);
    }
    return try out.toOwnedSlice();
}

/// Formats a string truncated to `max_w` with `suffix` (e.g. `"..."`).
pub fn displayTruncated(alloc: std.mem.Allocator, text: []const u8, max_w: usize, suffix: []const u8): ![]u8 {
    return try truncateLine(alloc, text, max_w, suffix, null);
}

/// Formats a string wrapped to `max_w` display columns preserving words.
pub fn displayWrapped(alloc: std.mem.Allocator, text: []const u8, max_w: usize): ![]u8 {
    return try wrapText(alloc, text, max_w, true);
}

/// Wraps a string in quotes (`"text"`).
pub fn displayQuoted(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    return try std.fmt.allocPrint(alloc, "\"{s}\"", .{ text });
}

// ---- Table Assertion Suite (`tabled::assert`) ----

/// Detailed assertion helper suite for verifying rendered table outputs.
pub struct TableAssert {
    /// Checks that `rendered` has exact display width `expected_w`.
    pub static fn width(rendered: []const u8, expected_w: usize): !void {
        const dim = getTextDimension(rendered);
        if (dim.max_width != expected_w) return error.TableWidthMismatch;
    }

    /// Checks that `rendered` has exact line height `expected_h`.
    pub static fn height(rendered: []const u8, expected_h: usize): !void {
        const dim = getTextDimension(rendered);
        if (dim.count_lines != expected_h) return error.TableHeightMismatch;
    }

    /// Checks that every line in `rendered` has the exact same display width.
    pub static fn uniformWidth(rendered: []const u8): !void {
        let it = std.mem.splitScalar(u8, rendered, '\n');
        let first_w: usize? = null;
        while (ln := it.next()) {
            const w = getLineWidth(ln);
            if (fw := first_w) {
                if (w != fw) return error.TableNonUniformWidth;
            } else {
                first_w = w;
            }
        }
    }

    /// Checks that `rendered` contains `needle`.
    pub static fn contains(rendered: []const u8, needle: []const u8): !void {
        if (std.mem.indexOf(u8, rendered, needle) == null) {
            return error.TableMissingSubstring;
        }
    }

    /// Checks that `rendered` does NOT contain `needle`.
    pub static fn notContains(rendered: []const u8, needle: []const u8): !void {
        if (std.mem.indexOf(u8, rendered, needle) != null) {
            return error.TableUnexpectedSubstring;
        }
    }

    /// Compares `actual` and `expected` after stripping all ANSI escape sequences.
    pub static fn strippedEq(alloc: std.mem.Allocator, actual: []const u8, expected: []const u8): !void {
        const sa = try stripAnsiAlloc(alloc, actual);
        defer { unsafe { alloc.free(sa); } }
        const se = try stripAnsiAlloc(alloc, expected);
        defer { unsafe { alloc.free(se); } }
        if (!std.mem.eql(u8, sa, se)) {
            return error.TableStrippedMismatch;
        }
    }

    /// Checks that `table` has shape `(rows, cols)`.
    pub static fn shape(table: *const Table, rows: usize, cols: usize): !void {
        if (table.countRows() != rows || table.countColumns() != cols) {
            return error.TableShapeMismatch;
        }
    }
}

/// Composes multiple already-rendered table strings side-by-side or stacked vertically
/// with configurable gap spacing (mirroring nested `row![]` / `col![]` layouts).
pub struct GridComposer {
    /// Places `blocks` side-by-side with `gap` spaces between them, padding shorter blocks to match max height.
    pub static fn horizontal(alloc: std.mem.Allocator, blocks: []const []const u8, gap: usize): ![]u8 {
        if (blocks.len == 0) return try unsafe { alloc.dupe(u8, "") };

        let widths = try unsafe { alloc.alloc(usize, blocks.len) };
        defer { unsafe { alloc.free(widths); } }
        let heights = try unsafe { alloc.alloc(usize, blocks.len) };
        defer { unsafe { alloc.free(heights); } }

        let max_h: usize = 0;
        let i: usize = 0;
        while (i < blocks.len) {
            defer i += 1;
            const dim = getTextDimension(blocks[i]);
            widths[i] = dim.max_width;
            heights[i] = dim.count_lines;
            if (dim.count_lines > max_h) max_h = dim.count_lines;
        }

        let out = OwnedBytes.init(alloc);

        let line_idx: usize = 0;
        while (line_idx < max_h) {
            defer line_idx += 1;
            if (line_idx > 0) try out.appendByte('\n');

            i = 0;
            while (i < blocks.len) {
                defer i += 1;
                if (i > 0) try repeatCharBuf(&out, ' ', gap);

                const ln = nthLine(blocks[i], line_idx) ?? "";
                try out.appendSlice(ln);
                const lw = getLineWidth(ln);
                if (widths[i] > lw) {
                    try repeatCharBuf(&out, ' ', widths[i] - lw);
                }
            }
        }

        return try out.toOwnedSlice();
    }

    /// Stacks `blocks` vertically with `gap` blank lines between them, optionally aligning horizontally.
    pub static fn vertical(
        alloc: std.mem.Allocator,
        blocks: []const []const u8,
        gap: usize,
        align_h: AlignmentHorizontal,
    ): ![]u8 {
        if (blocks.len == 0) return try unsafe { alloc.dupe(u8, "") };

        let max_w: usize = 0;
        for (b of blocks) {
            const dim = getTextDimension(b);
            if (dim.max_width > max_w) max_w = dim.max_width;
        }

        let out = OwnedBytes.init(alloc);

        let bi: usize = 0;
        while (bi < blocks.len) {
            defer bi += 1;
            if (bi > 0) {
                try out.appendByte('\n');
                let g: usize = 0;
                while (g < gap) {
                    defer g += 1;
                    try out.appendByte('\n');
                }
            }

            let it = std.mem.splitScalar(u8, blocks[bi], '\n');
            let first = true;
            while (ln := it.next()) {
                if (!first) try out.appendByte('\n');
                first = false;
                const lw = getLineWidth(ln);
                const rem = if (max_w > lw) max_w - lw else 0;
                const left_pad: usize = switch (align_h) {
                    .Left => 0,
                    .Right => rem,
                    .Center => rem / 2,
                };
                try repeatCharBuf(&out, ' ', left_pad);
                try out.appendSlice(ln);
            }
        }

        return try out.toOwnedSlice();
    }
}

fn repeatCharBuf(out: *OwnedBytes, c: u21, n: usize): !void {
    if (n == 0) return;
    if (c < 0x80) {
        let k: usize = 0;
        while (k < n) {
            defer k += 1;
            try out.appendByte(@intCast(c));
        }
        return;
    }
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(c, &buf) catch {
        let k: usize = 0;
        while (k < n) {
            defer k += 1;
            try out.appendSlice("\xef\xbf\xbd");
        }
        return;
    };
    let k: usize = 0;
    while (k < n) {
        defer k += 1;
        try out.appendSlice(buf[0..len]);
    }
}

fn nthLine(text: []const u8, target: usize): ([]const u8)? {
    let it = std.mem.splitScalar(u8, text, '\n');
    let idx: usize = 0;
    while (ln := it.next()) {
        if (idx == target) return ln;
        idx += 1;
    }
    return null;
}
