// packages/inferno/src/differential.cp
// Differential folded stack generator for red/blue flame graphs,
// mirroring `inferno::differential`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isDigit, isHexDigit } from "cap:ascii";
import {
    LineReader,
    trimAsciiEnd,
    parseUsize,
    readFileBytes,
} from "./collapse/common.cp";

pub const DIFF_READER_CAPACITY: usize = 128 * 1024;

pub struct DiffCounts {
    pub first: usize = 0,
    pub second: usize = 0,
}

/// Configure differential folded stack generation.
pub struct DifferentialOptions {
    /// Normalize the first profile count to match the second. Default is `false`.
    pub normalize: bool = false,
    /// Strip hex addresses like `"0x45ef2173"` and replace with `"0x..."`. Default is `false`.
    pub strip_hex: bool = false,

    pub static fn defaultOptions(): DifferentialOptions {
        return DifferentialOptions {};
    }
}

/// Replace all hex address substrings like `"0x45ef2173"` with `"0x..."`.
pub fn stripHexAddress(alloc: std.mem.Allocator, stack_in: []const u8): ([]u8)! {
    let stripped = OwnedBytes.init(alloc);
    try stripped.reserve(stack_in.len);

    let stack = stack_in;
    while (idx := std.mem.indexOf(u8, stack, "0x")) {
        try stripped.appendSlice(stack[0 .. idx + 2]);
        let ndigits: usize = 0;
        const after = stack[idx + 2 ..];
        while (ndigits < after.len && isHexDigit(after[ndigits])) {
            ndigits += 1;
        }
        if (ndigits > 0) {
            try stripped.appendSlice("...");
        }
        stack = stack[idx + 2 + ndigits ..];
    }
    try stripped.appendSlice(stack);
    return stripped.toOwnedSlice();
}

struct ParsedDiffLine {
    stack: []u8,
    count: usize,
}

fn parseDiffLine(
    alloc: std.mem.Allocator,
    line: []const u8,
    strip_hex: bool,
): (ParsedDiffLine?)! {
    const samples_i = std.mem.lastIndexOfScalar(u8, line, ' ') ?? return null;
    let samples = trimAsciiEnd(line[samples_i + 1 ..]);
    if (samples.len == 0) return null;

    if (dot_i := std.mem.indexOfScalar(u8, samples, '.')) {
        let i: usize = 0;
        while (i < samples.len) : (i += 1) {
            if (i != dot_i && !isDigit(samples[i])) {
                return null;
            }
        }
        samples = samples[0..dot_i];
    }

    const nsamples = parseUsize(samples) ?? return null;
    const raw_stack = trimAsciiEnd(line[0..samples_i]);
    const stack_owned = if (strip_hex)
        try stripHexAddress(alloc, raw_stack)
    else
        try unsafe { alloc.dupe(u8, raw_stack) };

    return ParsedDiffLine {
        stack: stack_owned,
        count: nsamples,
    };
}

fn parseStackCounts(
    alloc: std.mem.Allocator,
    opt: DifferentialOptions,
    stack_counts: *std.StringHashMapUnmanaged(DiffCounts),
    input: []const u8,
    is_first: bool,
): usize! {
    let total: usize = 0;
    let reader = LineReader.init(input);

    while (raw_line := reader.readLine()) {
        const parsed = (try parseDiffLine(alloc, raw_line, opt.strip_hex)) ?? continue;
        if (ptr := stack_counts.getPtr(parsed.stack)) {
            unsafe { alloc.free(parsed.stack); }
            if (is_first) {
                ptr.first += parsed.count;
            } else {
                ptr.second += parsed.count;
            }
        } else {
            let entry = DiffCounts {};
            if (is_first) {
                entry.first = parsed.count;
            } else {
                entry.second = parsed.count;
            }
            try stack_counts.put(alloc, parsed.stack, entry);
        }
        total += parsed.count;
    }

    return total;
}

struct DiffSortItem {
    stack: []const u8,
    first: usize,
    second: usize,
}

fn compareDiffItems(_ctx: void, a: DiffSortItem, b: DiffSortItem): bool {
    return std.mem.order(u8, a.stack, b.stack) == .lt;
}

/// Produce differential folded stacks from two folded profile inputs (`before` and `after`),
/// appending `"<stack> <count1> <count2>\n"` lines to `out`.
pub fn diffFromSlices(
    alloc: std.mem.Allocator,
    opt: DifferentialOptions,
    before: []const u8,
    after: []const u8,
    out: *std.ArrayListUnmanaged(u8),
)! {
    let stack_counts: std.StringHashMapUnmanaged(DiffCounts) = .empty;
    defer {
        let kit = stack_counts.keyIterator();
        while (k := kit.next()) {
            unsafe { alloc.free(k.*); }
        }
        stack_counts.deinit(alloc);
    }

    const total1 = try parseStackCounts(alloc, opt, &stack_counts, before, true);
    const total2 = try parseStackCounts(alloc, opt, &stack_counts, after, false);

    if (opt.normalize && total1 != total2 && total1 > 0) {
        let vit = stack_counts.valueIterator();
        while (counts := vit.next()) {
            const scaled: f64 = (@as(f64, @floatFromInt(counts.first)) * @as(f64, @floatFromInt(total2))) / @as(f64, @floatFromInt(total1));
            counts.first = @intFromFloat(scaled);
        }
    }

    // Emit deterministically sorted output for clean reproducibility.
    let items: std.ArrayListUnmanaged(DiffSortItem) = .empty;
    defer items.deinit(alloc);
    try items.ensureTotalCapacity(alloc, stack_counts.count());

    let it = stack_counts.iterator();
    while (entry := it.next()) {
        items.appendAssumeCapacity(DiffSortItem {
            stack: entry.key_ptr.*,
            first: entry.value_ptr.first,
            second: entry.value_ptr.second,
        });
    }
    std.mem.sort(DiffSortItem, items.items, {}, compareDiffItems);

    let num_buf: [64]u8 = undefined;
    for (item of items.items) {
        try out.appendSlice(alloc, item.stack);
        const suffix = std.fmt.bufPrint(&num_buf, " {d} {d}\n", .{ item.first, item.second }) catch unreachable;
        try out.appendSlice(alloc, suffix);
    }
}

/// Produce differential folded stacks from two file paths on disk.
pub fn diffFromFiles(
    alloc: std.mem.Allocator,
    opt: DifferentialOptions,
    file_before: []const u8,
    file_after: []const u8,
    out: *std.ArrayListUnmanaged(u8),
)! {
    const data1 = try readFileBytes(alloc, file_before, 256 * 1024 * 1024);
    defer { unsafe { alloc.free(data1); } }
    const data2 = try readFileBytes(alloc, file_after, 256 * 1024 * 1024);
    defer { unsafe { alloc.free(data2); } }
    try diffFromSlices(alloc, opt, data1, data2, out);
}
