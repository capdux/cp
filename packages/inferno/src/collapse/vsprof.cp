// packages/inferno/src/collapse/vsprof.cp
// Stack collapser for Visual Studio built-in profiler CSV reports,
// mirroring `inferno::collapse::vsprof`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isDigit } from "cap:ascii";
import {
    LineReader,
    Occurrences,
    trimAscii,
    trimAsciiEnd,
    stripPrefix,
    splitOnceByte,
} from "./common.cp";

const VSPROF_START_LINE: []const u8 = "Level,Function Name,Number of Calls,Elapsed Inclusive Time %,Elapsed Exclusive Time %,Avg Elapsed Inclusive Time,Avg Elapsed Exclusive Time,Module Name,";
const UTF8_BOM: []const u8 = "\xef\xbb\xbf";

pub struct VsprofStackEntry {
    pub func: []u8,
    pub calls: u64,
}

pub struct ParsedNumber {
    pub value: u64,
    pub remainder: []const u8,
}

/// Checks if `line` matches the Visual Studio profiler CSV header (ignoring optional UTF-8 BOM).
pub fn lineMatchesStartLine(line: []const u8): bool {
    let s = trimAscii(line);
    while (std.mem.startsWith(u8, s, UTF8_BOM)) {
        s = s[UTF8_BOM.len..];
    }
    return std.mem.startsWith(u8, s, VSPROF_START_LINE);
}

/// Parses an integer from the start of a Visual Studio CSV field, supporting optional
/// leading comma and quoted thousands-separated numbers (e.g. `"2,893,824"`).
pub fn getNextNumber(line_in: []const u8): ParsedNumber! {
    const line = stripPrefix(line_in, ",") ?? line_in;

    let remove_leading_comma = false;
    let num: []const u8 = "";
    let remainder: []const u8 = "";

    if (after_quote := stripPrefix(line, "\"")) {
        remove_leading_comma = true;
        const sp = splitOnceByte(after_quote, '"') ?? return error.InvalidData;
        num = sp.left;
        remainder = sp.right;
    } else if (sp := splitOnceByte(line, ',')) {
        num = sp.left;
        remainder = sp.right;
    } else {
        num = line;
        remainder = "";
    }

    if (num.len == 0) {
        return error.InvalidData;
    }

    let initial = true;
    let current_group_count: usize = 0;
    let n: u64 = 0;
    let separator: u8? = null;

    for (c of num) {
        if (isDigit(c)) {
            if (current_group_count > 2) {
                return error.InvalidData;
            }
            n = n * 10 + ((c - '0') as u64);
            current_group_count += 1;
            continue;
        }
        if (c == ',' || c == '.' || c == ' ') {
            if (!initial && current_group_count < 3) {
                return error.InvalidData;
            }
            if (sep := separator) {
                if (sep != c) {
                    return error.InvalidData;
                }
            } else {
                separator = c;
            }
            initial = false;
            current_group_count = 0;
            continue;
        }
        return error.InvalidData;
    }

    if (remove_leading_comma) {
        remainder = stripPrefix(remainder, ",") ?? remainder;
    }

    return ParsedNumber {
        value: n,
        remainder: remainder,
    };
}

/// A stack collapser for the output of the Visual Studio built-in profiler.
pub struct VsprofFolder {
    pub alloc: std.mem.Allocator,
    pub stack: std.ArrayListUnmanaged(VsprofStackEntry),

    pub static fn init(alloc: std.mem.Allocator): VsprofFolder {
        return VsprofFolder {
            alloc: alloc,
            stack: .empty,
        };
    }

    pub fn deinit(*_) {
        for (e of _.stack.items) {
            unsafe { _.alloc.free(e.func); }
        }
        _.stack.deinit(_.alloc);
    }

    fn clearStack(*_) {
        for (e of _.stack.items) {
            unsafe { _.alloc.free(e.func); }
        }
        _.stack.clearRetainingCapacity();
    }

    /// Check whether the first line matches the Visual Studio profiler CSV header.
    pub fn isApplicable(input: []const u8): bool? {
        let reader = LineReader.init(input);
        const first_line = reader.readLine() ?? "";
        return lineMatchesStartLine(first_line);
    }

    fn writeStack(occurrences: *Occurrences)! {
        if (_.stack.items.len == 0) return;
        const nsamples = _.stack.items[_.stack.items.len - 1].calls;
        if (nsamples == 0) return;

        let joined = OwnedBytes.init(_.alloc);
        let i: usize = 0;
        while (i < _.stack.items.len) : (i += 1) {
            if (i > 0) try joined.appendByte(';');
            try joined.appendSlice(_.stack.items[i].func);
        }
        * = try occurrences.insert(joined.items, nsamples);
    }

    fn onLine(*_, line: []const u8, occurrences: *Occurrences)! {
        const depth_parsed = try getNextNumber(line);
        const depth = depth_parsed.value;
        const remainder = depth_parsed.remainder;

        if (remainder.len == 0) {
            return error.InvalidData;
        }

        const after_quote = stripPrefix(remainder, "\"") ?? return error.InvalidData;
        const fn_split = splitOnceByte(after_quote, '"') ?? return error.InvalidData;
        const function_name = fn_split.left;
        const calls_parsed = try getNextNumber(fn_split.right);
        const number_of_calls = calls_parsed.value;

        const prev_depth: u64 = _.stack.items.len as u64;

        if (prev_depth < depth) {
            if (prev_depth + 1 != depth) {
                return error.InvalidData;
            }
            const owned = try unsafe { _.alloc.dupe(u8, function_name) };
            try _.stack.append(_.alloc, VsprofStackEntry {
                func: owned,
                calls: number_of_calls,
            });
        } else if (prev_depth == depth) {
            try _.writeStack(occurrences);
            const popped = _.stack.pop().?;
            unsafe { _.alloc.free(popped.func); }
            const owned = try unsafe { _.alloc.dupe(u8, function_name) };
            try _.stack.append(_.alloc, VsprofStackEntry {
                func: owned,
                calls: number_of_calls,
            });
        } else {
            let prev_number_of_calls: u64 = 0;
            const steps: usize = (prev_depth - depth + 1) as usize;
            let step: usize = 0;
            while (step < steps) : (step += 1) {
                if (_.stack.items.len == 0) break;
                const top_calls = _.stack.items[_.stack.items.len - 1].calls;
                if (prev_number_of_calls != top_calls) {
                    try _.writeStack(occurrences);
                }
                const popped = _.stack.pop().?;
                prev_number_of_calls = popped.calls;
                unsafe { _.alloc.free(popped.func); }

                if (_.stack.items.len == 0) {
                    break;
                }
                const last_idx = _.stack.items.len - 1;
                if (prev_number_of_calls < _.stack.items[last_idx].calls) {
                    _.stack.items[last_idx].calls -= prev_number_of_calls;
                }
            }

            const owned = try unsafe { _.alloc.dupe(u8, function_name) };
            try _.stack.append(_.alloc, VsprofStackEntry {
                func: owned,
                calls: number_of_calls,
            });
        }
    }

    /// Collapse Visual Studio profiler CSV report into folded stacks appended to `out`.
    pub fn collapse(*_, input: []const u8, out: *std.ArrayListUnmanaged(u8))! {
        let reader = LineReader.init(input);
        const header = reader.readLine() ?? return;
        if (!lineMatchesStartLine(header)) {
            return error.InvalidData;
        }

        let occurrences = Occurrences.init(_.alloc, 1);
        defer occurrences.deinit();

        while (raw_line := reader.readLine()) {
            const line = trimAsciiEnd(raw_line);
            if (line.len == 0) continue;
            try _.onLine(line, &occurrences);
        }

        try _.writeStack(&occurrences);
        try occurrences.writeAndClear(out);
        _.clearStack();
    }
}
