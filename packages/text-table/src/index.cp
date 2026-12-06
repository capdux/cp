// Source: npm/text-table@0.2.0 (https://github.com/substack/text-table, MIT) | Upstream LOC: 86 -> CP LOC: 238 (276.7%)

const std = @import("std");

/// Custom string-width callback (e.g., to strip ANSI escape sequences before measuring).
pub type StringLengthFn = *const fn (string): usize;

/// Formatting options for `table()`, mirroring `opts` in npm `text-table@0.2.0`.
pub struct Options {
    /// Horizontal separator inserted between columns (default: `"  "`).
    pub hsep: string = "  ",
    /// Per-column alignment specifiers: `'l'` (left, default), `'r'` (right), `'c'` (center), `'.'` (decimal dot).
    pub align: []const u8 = "",
    /// Optional custom string length measurement function (defaults to byte length `s.len`).
    pub stringLength: StringLengthFn? = null,
}

/// Default string length callback returning the byte length of `s`.
pub fn defaultStringLength(s: string): usize {
    return s.len;
}

/// Return the 1-based index immediately after the last `.` in `c`, or `c.len` if no `.` exists.
/// Mirrors `dotindex(c)` (`var m = /\.[^.]*$/.exec(c); return m ? m.index + 1 : c.length;`).
pub fn dotindex(c: string): usize {
    let i = c.len;
    while (i > 0) {
        i -= 1;
        if (c[i] == '.') {
            return i + 1;
        }
    }
    return c.len;
}

fn containsDot(c: string): bool {
    let i: usize = 0;
    while (i < c.len) : (i += 1) {
        if (c[i] == '.') {
            return true;
        }
    }
    return false;
}

fn measureLen(s: string, custom_fn: StringLengthFn?): usize {
    if (custom_fn != null) {
        const f = custom_fn.?;
        return f(s);
    }
    return s.len;
}

fn getAlign(align_spec: []const u8, ix: usize): u8 {
    if (ix < align_spec.len) {
        return align_spec[ix];
    }
    return 'l';
}

fn isAsciiSpace(ch: u8): bool {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == 0x0b || ch == 0x0c;
}

fn appendSpaces(buf: *std.ArrayList(u8), allocator: std.mem.Allocator, count: usize): ! {
    let i: usize = 0;
    while (i < count) : (i += 1) {
        try buf.append(allocator, ' ');
    }
}

/// Format an array of rows (each row is a slice of cell strings) into a borderless
/// aligned ASCII text table.
///
/// Supports:
/// - `'l'` left alignment (default)
/// - `'r'` right alignment
/// - `'c'` center alignment (`ceil(n/2)` left padding, `floor(n/2)` right padding)
/// - `'.'` decimal-point alignment (aligns on the last `.` in each cell)
/// - Custom `hsep` column separator and `stringLength` width function (e.g. ANSI-aware).
/// - Trailing whitespace is trimmed from each output line.
///
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn table(allocator: std.mem.Allocator, rows: []const []const string, opts: Options): ![]u8 {
    if (rows.len == 0) {
        return try allocator.alloc(u8, 0);
    }

    // Determine maximum column count across all rows
    let max_cols: usize = 0;
    let r: usize = 0;
    while (r < rows.len) : (r += 1) {
        if (rows[r].len > max_cols) {
            max_cols = rows[r].len;
        }
    }

    // 1. Compute `dotsizes` per column: max `dotindex(c)` in each column
    let dotsizes = try allocator.alloc(usize, max_cols);
    defer allocator.free(dotsizes);
    let col: usize = 0;
    while (col < max_cols) : (col += 1) {
        dotsizes[col] = 0;
    }

    r = 0;
    while (r < rows.len) : (r += 1) {
        let ix: usize = 0;
        while (ix < rows[r].len) : (ix += 1) {
            const n = dotindex(rows[r][ix]);
            if (n > dotsizes[ix]) {
                dotsizes[ix] = n;
            }
        }
    }

    // 2. Pre-pad dot-aligned cells with trailing spaces so their decimal points line up
    let total_cells: usize = 0;
    r = 0;
    while (r < rows.len) : (r += 1) {
        total_cells += rows[r].len;
    }

    let padded = try allocator.alloc([]const u8, total_cells);
    defer allocator.free(padded);
    let owned_flags = try allocator.alloc(bool, total_cells);
    defer allocator.free(owned_flags);

    let cell_idx: usize = 0;
    while (cell_idx < total_cells) : (cell_idx += 1) {
        owned_flags[cell_idx] = false;
    }
    defer {
        let k: usize = 0;
        while (k < total_cells) : (k += 1) {
            if (owned_flags[k]) {
                allocator.free(padded[k]);
            }
        }
    }

    let sizes = try allocator.alloc(usize, max_cols);
    defer allocator.free(sizes);
    col = 0;
    while (col < max_cols) : (col += 1) {
        sizes[col] = 0;
    }

    cell_idx = 0;
    r = 0;
    while (r < rows.len) : (r += 1) {
        let ix: usize = 0;
        while (ix < rows[r].len) : (ix += 1) {
            const c = rows[r][ix];
            const al = getAlign(opts.align, ix);
            if (al == '.') {
                const index = dotindex(c);
                const c_len = measureLen(c, opts.stringLength);
                const extra: i64 = if (containsDot(c)) 1 else 2;
                const size_i64: i64 = @as(i64, @intCast(dotsizes[ix])) + extra - (@as(i64, @intCast(c_len)) - @as(i64, @intCast(index)));
                const pad_spaces: usize = if (size_i64 > 1) @intCast(size_i64 - 1) else 0;
                if (pad_spaces > 0) {
                    let buf = try allocator.alloc(u8, c.len + pad_spaces);
                    let k: usize = 0;
                    while (k < c.len) : (k += 1) {
                        buf[k] = c[k];
                    }
                    while (k < c.len + pad_spaces) : (k += 1) {
                        buf[k] = ' ';
                    }
                    padded[cell_idx] = buf;
                    owned_flags[cell_idx] = true;
                } else {
                    padded[cell_idx] = c;
                }
            } else {
                padded[cell_idx] = c;
            }

            // 3. Track maximum visual width `sizes[ix]` per column
            const w = measureLen(padded[cell_idx], opts.stringLength);
            if (w > sizes[ix]) {
                sizes[ix] = w;
            }
            cell_idx += 1;
        }
    }

    // 4. Render aligned rows joined by `hsep`, trim trailing whitespace per line, join with `\n`
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let line = std.ArrayList(u8).empty;
    defer line.deinit(allocator);

    cell_idx = 0;
    r = 0;
    while (r < rows.len) : (r += 1) {
        line.clearRetainingCapacity();
        let ix: usize = 0;
        while (ix < rows[r].len) : (ix += 1) {
            if (ix > 0) {
                try line.appendSlice(allocator, opts.hsep);
            }
            const c = padded[cell_idx];
            const w = measureLen(c, opts.stringLength);
            const n: usize = if (sizes[ix] > w) sizes[ix] - w else 0;
            const al = getAlign(opts.align, ix);

            if (al == 'r' || al == '.') {
                try appendSpaces(&line, allocator, n);
                try line.appendSlice(allocator, c);
            } else if (al == 'c') {
                const left_pad = (n + 1) / 2;
                const right_pad = n / 2;
                try appendSpaces(&line, allocator, left_pad);
                try line.appendSlice(allocator, c);
                try appendSpaces(&line, allocator, right_pad);
            } else {
                try line.appendSlice(allocator, c);
                try appendSpaces(&line, allocator, n);
            }
            cell_idx += 1;
        }

        // Trim trailing whitespace on this line (`.replace(/\s+$/, '')`)
        let trimmed_len = line.items.len;
        while (trimmed_len > 0 && isAsciiSpace(line.items[trimmed_len - 1])) {
            trimmed_len -= 1;
        }
        try out.appendSlice(allocator, line.items[0..trimmed_len]);
        if (r + 1 < rows.len) {
            try out.append(allocator, '\n');
        }
    }

    return try out.toOwnedSlice(allocator);
}
