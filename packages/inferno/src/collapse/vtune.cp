// packages/inferno/src/collapse/vtune.cp
// Stack collapser for Intel VTune CSV call graphs (`amplxe-cl`),
// mirroring `inferno::collapse::vtune`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    LineReader,
    Occurrences,
    trimAsciiEnd,
    stripPrefix,
    splitOnce,
    splitOnceByte,
    parseF64,
} from "./common.cp";

const VTUNE_HEADER: []const u8 = "Function Stack,CPU Time:Self,Module";

/// `vtune` folder configuration options.
pub struct VtuneOptions {
    /// Don't include modules with function names. Default is `false`.
    pub no_modules: bool = false,

    pub static fn defaultOptions(): VtuneOptions {
        return VtuneOptions {};
    }
}

struct VtuneLineParts {
    func: []const u8,
    time: []const u8,
    module: []const u8,
}

/// A stack collapser for CSV call graphs created with the VTune `amplxe-cl` tool.
pub struct VtuneFolder {
    pub alloc: std.mem.Allocator,
    pub stack: std.ArrayListUnmanaged([]u8),
    pub opt: VtuneOptions,

    pub static fn init(alloc: std.mem.Allocator): VtuneFolder {
        return VtuneFolder.fromOptions(alloc, VtuneOptions.defaultOptions());
    }

    pub static fn fromOptions(alloc: std.mem.Allocator, opt: VtuneOptions): VtuneFolder {
        return VtuneFolder {
            alloc: alloc,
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

    /// Check for VTune CSV header.
    pub fn isApplicable(input: []const u8): bool? {
        let reader = LineReader.init(input);
        while (line := reader.readLine()) {
            if (std.mem.startsWith(u8, line, VTUNE_HEADER)) {
                return true;
            }
        }
        return null;
    }

    fn lineParts(line: []const u8): VtuneLineParts? {
        const first_split = if (unquoted := stripPrefix(line, "\""))
            (splitOnce(unquoted, "\",") ?? return null)
        else
            (splitOnceByte(line, ',') ?? return null);

        const func = first_split.left;
        const rest = first_split.right;

        const second_split = splitOnceByte(rest, ',') ?? return null;
        const time = second_split.left;
        const module: []const u8 = if (_.opt.no_modules) "" else second_split.right;

        return VtuneLineParts {
            func: func,
            time: time,
            module: module,
        };
    }

    fn writeStack(occurrences: *Occurrences, time_ms: u64)! {
        let joined = OwnedBytes.init(_.alloc);
        let i: usize = 0;
        while (i < _.stack.items.len) : (i += 1) {
            if (i > 0) try joined.appendByte(';');
            try joined.appendSlice(_.stack.items[i]);
        }
        * = try occurrences.insert(joined.items, time_ms);
    }

    fn onLine(*_, line: []const u8, occurrences: *Occurrences)! {
        let spaces_opt: usize? = null;
        let i: usize = 0;
        while (i < line.len) : (i += 1) {
            if (line[i] != ' ') {
                spaces_opt = i;
                break;
            }
        }
        const spaces = spaces_opt ?? return;
        const prev_depth = _.stack.items.len;
        const depth = spaces + 1;

        if (depth <= prev_depth) {
            const pop_count = prev_depth - depth + 1;
            let p: usize = 0;
            while (p < pop_count) : (p += 1) {
                const popped = _.stack.pop().?;
                unsafe { _.alloc.free(popped); }
            }
        } else if (depth > prev_depth + 1) {
            return error.InvalidData;
        }

        const parts = _.lineParts(line[spaces..]) ?? return error.InvalidData;
        const time_sec = parseF64(parts.time) ?? return error.InvalidData;
        const rounded = @round(time_sec * 1000.0);
        const time_ms: u64 = if (rounded < 0.0) 0 else @as(u64, @intFromFloat(rounded));

        const frame = if (parts.module.len == 0)
            try unsafe { _.alloc.dupe(u8, parts.func) }
        else
            try std.fmt.allocPrint(_.alloc, "{s}`{s}", .{ parts.module, parts.func });
        try _.stack.append(_.alloc, frame);

        if (time_ms > 0) {
            try _.writeStack(occurrences, time_ms);
        }
    }

    /// Collapse VTune CSV call graph into folded stacks appended to `out`.
    pub fn collapse(*_, input: []const u8, out: *std.ArrayListUnmanaged(u8))! {
        let reader = LineReader.init(input);

        let found_header = false;
        while (line := reader.readLine()) {
            if (std.mem.startsWith(u8, line, VTUNE_HEADER)) {
                found_header = true;
                break;
            }
        }
        if (!found_header) {
            return;
        }

        let occurrences = Occurrences.init(_.alloc, 1);
        defer occurrences.deinit();

        while (raw_line := reader.readLine()) {
            const line = trimAsciiEnd(raw_line);
            if (line.len == 0) {
                continue;
            }
            try _.onLine(line, &occurrences);
        }

        try occurrences.writeAndClear(out);
        _.clearStack();
    }
}
