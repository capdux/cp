// packages/inferno/src/collapse/ghcprof.cp
// Stack collapser for GHC's built-in profiler (`.prof` files),
// mirroring `inferno::collapse::ghcprof`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isSpace } from "cap:ascii";
import {
    LineReader,
    Occurrences,
    trimAscii,
    trimAsciiEnd,
    parseF64,
} from "./common.cp";

const GHC_START_TOKENS: [10][]const u8 = [
    "COST", "CENTRE", "MODULE", "SRC", "no.", "entries", "%time", "%alloc", "%time", "%alloc",
];

/// Which `.prof` column to use as the cost centre of the output stacks.
pub enum GhcSource {
    /// The individual `%time` column (scaled by 10x to per-mille to preserve 1 decimal place).
    PercentTime,
    /// The `ticks` column representing individual runtime ticks.
    Ticks,
    /// The `bytes` column representing individual bytes allocated.
    Bytes,
}

/// `ghcprof` folder configuration options.
pub struct GhcprofOptions {
    pub source: GhcSource = GhcSource.PercentTime,

    pub static fn defaultOptions(): GhcprofOptions {
        return GhcprofOptions {};
    }
}

struct GhcCols {
    cost_centre: usize,
    module: usize,
    source: usize,
}

fn matchesStartLine(line: []const u8): bool {
    let it = std.mem.tokenizeAny(u8, line, " \t\r\n");
    for (expected of GHC_START_TOKENS) {
        const tok = it.next() ?? return false;
        if (!std.mem.eql(u8, tok, expected)) return false;
    }
    return true;
}

fn oneOffEndOfColBefore(line: []const u8, col: []const u8): usize! {
    const col_start = std.mem.indexOf(u8, line, col) ?? return error.InvalidData;
    let i = col_start;
    while (i > 0) {
        i -= 1;
        if (!isSpace(line[i])) {
            return i + 1;
        }
    }
    return error.InvalidData;
}

/// Extract the whitespace-delimited token starting at or after UTF-8 character offset `col_start`.
fn extractColumnToken(line: []const u8, col_start: usize): []const u8 {
    // Advance by `col_start` UTF-8 codepoints.
    let byte_idx: usize = 0;
    let char_count: usize = 0;
    while (byte_idx < line.len && char_count < col_start) {
        const seq_len = std.unicode.utf8ByteSequenceLength(line[byte_idx]) catch 1;
        byte_idx = @min(byte_idx + seq_len, line.len);
        char_count += 1;
    }
    // Skip leading whitespace.
    while (byte_idx < line.len && isSpace(line[byte_idx])) {
        byte_idx += 1;
    }
    const tok_start = byte_idx;
    while (byte_idx < line.len && !isSpace(line[byte_idx])) {
        byte_idx += 1;
    }
    return line[tok_start..byte_idx];
}

/// A stack collapser for the output of GHC's `.prof` files.
pub struct GhcprofFolder {
    pub alloc: std.mem.Allocator,
    pub current_cost: u64,
    pub stack: std.ArrayListUnmanaged([]u8),
    pub opt: GhcprofOptions,

    pub static fn init(alloc: std.mem.Allocator): GhcprofFolder {
        return GhcprofFolder.fromOptions(alloc, GhcprofOptions.defaultOptions());
    }

    pub static fn fromOptions(alloc: std.mem.Allocator, opt: GhcprofOptions): GhcprofFolder {
        return GhcprofFolder {
            alloc: alloc,
            current_cost: 0,
            stack: .empty,
            opt: opt,
        };
    }

    pub fn deinit(*_) {
        for (s of _.stack.items) {
            unsafe { _.alloc.free(s); }
        }
        _.stack.deinit(_.alloc);
    }

    fn clearStack(*_) {
        for (s of _.stack.items) {
            unsafe { _.alloc.free(s); }
        }
        _.stack.clearRetainingCapacity();
    }

    /// Check for the start line of a GHC call graph.
    pub fn isApplicable(input: []const u8): bool? {
        let reader = LineReader.init(input);
        while (line := reader.readLine()) {
            if (matchesStartLine(line)) {
                return true;
            }
        }
        return null;
    }

    fn onLine(*_, line: []const u8, occurrences: *Occurrences, cols: GhcCols)! {
        let indent_chars: usize? = null;
        let i: usize = 0;
        while (i < line.len) : (i += 1) {
            if (line[i] != ' ') {
                indent_chars = i;
                break;
            }
        }
        const depth = indent_chars ?? return;
        const prev_len = _.stack.items.len;

        if (depth < prev_len) {
            while (_.stack.items.len > depth) {
                const popped = _.stack.pop().?;
                unsafe { _.alloc.free(popped); }
            }
        } else if (depth != prev_len) {
            return error.InvalidData;
        }

        const cost_str = trimAscii(extractColumnToken(line, cols.source));
        const cost_val = parseF64(cost_str) ?? return error.InvalidData;
        const func = trimAscii(extractColumnToken(line, cols.cost_centre));
        const module = trimAscii(extractColumnToken(line, cols.module));

        const scaled: f64 = if (_.opt.source == GhcSource.PercentTime)
            cost_val * 10.0
        else
            cost_val;
        _.current_cost = if (scaled < 0.0) 0 else (scaled as u64);

        const frame = try std.fmt.allocPrint(_.alloc, "{s}.{s}", .{ module, func });
        try _.stack.append(_.alloc, frame);

        // Join stack with ';'
        let joined = OwnedBytes.init(_.alloc);
        let idx: usize = 0;
        while (idx < _.stack.items.len) : (idx += 1) {
            if (idx > 0) try joined.appendByte(';');
            try joined.appendSlice(_.stack.items[idx]);
        }
        try occurrences.insertOrAdd(joined.items, _.current_cost);
    }

    /// Collapse GHC `.prof` content into folded stacks appended to `out`.
    pub fn collapse(*_, input: []const u8, out: *std.ArrayListUnmanaged(u8))! {
        let reader = LineReader.init(input);
        let cols_opt: GhcCols? = null;

        // Consume header until the callgraph table header line.
        while (line := reader.readLine()) {
            if (matchesStartLine(line)) {
                const cost_centre: usize = 0;
                const module = std.mem.indexOf(u8, line, "MODULE") ?? 0;
                const source: usize = if (_.opt.source == GhcSource.PercentTime)
                    (std.mem.indexOf(u8, line, "%time") ?? return error.InvalidData)
                else if (_.opt.source == GhcSource.Ticks)
                    try oneOffEndOfColBefore(line, "ticks")
                else
                    try oneOffEndOfColBefore(line, "bytes");

                cols_opt = GhcCols {
                    cost_centre: cost_centre,
                    module: module,
                    source: source,
                };
                break;
            }
        }

        const cols = cols_opt ?? return;

        // Skip one blank/separator line after table header.
        * = reader.readLine();

        let occurrences = Occurrences.init(_.alloc, 1);
        defer occurrences.deinit();

        while (raw_line := reader.readLine()) {
            const line = trimAsciiEnd(raw_line);
            if (line.len == 0) {
                break;
            }
            try _.onLine(line, &occurrences, cols);
        }

        try occurrences.writeAndClear(out);
        _.current_cost = 0;
        _.clearStack();
    }
}
