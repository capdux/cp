// Source: npm/text-table@0.2.0 (https://github.com/substack/text-table, MIT) | Upstream LOC: 86 -> CP LOC: 99 (115.1%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub type StringLengthFn = *const fn (string): usize;

pub struct Options {
    pub hsep: string = "  ",
    pub align: []const u8 = "",
    pub stringLength: StringLengthFn? = null,
}

pub fn dotindex(c: string): usize {
    if (pos := std.mem.lastIndexOfScalar(u8, c, '.')) return pos + 1;
    return c.len;
}

fn measureLen(s: string, f: StringLengthFn?): usize {
    if (f != null) return f.?(s);
    return s.len;
}

fn getAlign(align_spec: []const u8, ix: usize): u8 {
    return if (ix < align_spec.len) align_spec[ix] else 'l';
}

fn dotPad(c: string, dotsize: usize, f: StringLengthFn?): usize {
    const extra: i64 = if (std.mem.indexOfScalar(u8, c, '.') != null) 1 else 2;
    const sz: i64 = @as(i64, @intCast(dotsize)) + extra - (@as(i64, @intCast(measureLen(c, f))) - @as(i64, @intCast(dotindex(c))));
    return if (sz > 1) @intCast(sz - 1) else 0;
}

pub fn table(allocator: std.mem.Allocator, rows: []const []const string, opts: Options): ![]u8 {
    if (rows.len == 0) return try unsafe { allocator.alloc(u8, 0) };

    let max_cols: usize = 0;
    for (row of rows) {
        if (row.len > max_cols) max_cols = row.len;
    }

    let dotsizes = try unsafe { allocator.alloc(usize, max_cols) };
    defer { unsafe { allocator.free(dotsizes); } }
    @memset(dotsizes, 0);

    for (row of rows) {
        let ix: usize = 0;
        while (ix < row.len) : (ix += 1) {
            const n = dotindex(row[ix]);
            if (n > dotsizes[ix]) dotsizes[ix] = n;
        }
    }

    let sizes = try unsafe { allocator.alloc(usize, max_cols) };
    defer { unsafe { allocator.free(sizes); } }
    @memset(sizes, 0);

    for (row of rows) {
        let ix: usize = 0;
        while (ix < row.len) : (ix += 1) {
            const c = row[ix];
            const dp = if (getAlign(opts.align, ix) == '.') dotPad(c, dotsizes[ix], opts.stringLength) else 0;
            const w = measureLen(c, opts.stringLength) + dp;
            if (w > sizes[ix]) sizes[ix] = w;
        }
    }

    let out = OwnedBytes.init(allocator);
    let line = std.ArrayList(u8).empty;
    defer line.deinit(allocator);

    let r: usize = 0;
    while (r < rows.len) : (r += 1) {
        line.clearRetainingCapacity();
        let ix: usize = 0;
        while (ix < rows[r].len) : (ix += 1) {
            if (ix > 0) try line.appendSlice(allocator, opts.hsep);
            const c = rows[r][ix];
            const al = getAlign(opts.align, ix);
            const dp = if (al == '.') dotPad(c, dotsizes[ix], opts.stringLength) else 0;
            const w = measureLen(c, opts.stringLength) + dp;
            const n: usize = if (sizes[ix] > w) sizes[ix] - w else 0;
            if (al == 'r' || al == '.') {
                try line.appendNTimes(allocator, ' ', n);
                try line.appendSlice(allocator, c);
                try line.appendNTimes(allocator, ' ', dp);
            } else if (al == 'c') {
                try line.appendNTimes(allocator, ' ', (n + 1) / 2);
                try line.appendSlice(allocator, c);
                try line.appendNTimes(allocator, ' ', n / 2);
            } else {
                try line.appendSlice(allocator, c);
                try line.appendNTimes(allocator, ' ', n);
            }
        }
        try out.appendSlice(std.mem.trimEnd(u8, line.items, " \t\r\n\x0b\x0c"));
        if (r + 1 < rows.len) try out.appendByte('\n');
    }
    return try out.toOwnedSlice();
}
