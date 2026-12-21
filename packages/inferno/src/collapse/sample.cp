// packages/inferno/src/collapse/sample.cp
// Stack collapser for macOS `sample` profiler output,
// mirroring `inferno::collapse::sample`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    LineReader,
    Occurrences,
    trimAsciiStart,
    trimAsciiEnd,
    splitOnceByte,
    rsplitOnce,
    parseU64,
    fixPartiallyDemangledRustSymbol,
} from "./common.cp";

const SAMPLE_IGNORE_SYMBOLS: [10][]const u8 = [
    "__psynch_cvwait",
    "__select",
    "__semwait_signal",
    "__ulock_wait",
    "__wait4",
    "__workq_kernreturn",
    "kevent",
    "mach_msg_trap",
    "read",
    "semaphore_wait_trap",
];

const SAMPLE_START_LINE: []const u8 = "Call graph:";
const SAMPLE_END_LINE: []const u8 = "Total number in stack";

/// `sample` folder configuration options.
pub struct SampleOptions {
    /// Don't include modules with function names. Default is `false`.
    pub no_modules: bool = false,

    pub static fn defaultOptions(): SampleOptions {
        return SampleOptions {};
    }
}

struct SampleLineParts {
    samples: []const u8,
    func: []const u8,
    module: []const u8,
}

/// A stack collapser for the output of `sample` on macOS.
pub struct SampleFolder {
    pub alloc: std.mem.Allocator,
    pub current_samples: u64,
    pub stack: std.ArrayListUnmanaged([]u8),
    pub opt: SampleOptions,

    pub static fn init(alloc: std.mem.Allocator): SampleFolder {
        return SampleFolder.fromOptions(alloc, SampleOptions.defaultOptions());
    }

    pub static fn fromOptions(alloc: std.mem.Allocator, opt: SampleOptions): SampleFolder {
        return SampleFolder {
            alloc: alloc,
            current_samples: 0,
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

    static fn isIndentChar(c: u8): bool {
        return c == ' ' || c == '+' || c == '|' || c == ':' || c == '!';
    }

    fn lineParts(line: []const u8): SampleLineParts? {
        const trimmed = trimAsciiStart(line);
        const sp = splitOnceByte(trimmed, ' ') ?? return null;
        const time = trimAsciiEnd(sp.left);
        const rest = sp.right;

        let func = rest;
        if (open := std.mem.indexOfScalar(u8, rest, '(')) {
            func = rest[0..open];
        }
        func = trimAsciiEnd(func);

        let module: []const u8 = "";
        if (!_.opt.no_modules) {
            if (in_split := rsplitOnce(rest, "(in ")) {
                const mod_part = in_split.right;
                if (close := std.mem.indexOfScalar(u8, mod_part, ')')) {
                    module = mod_part[0..close];
                }
                if (std.mem.endsWith(u8, module, ".dylib")) {
                    module = module[0 .. module.len - 6];
                }
            }
        }

        return SampleLineParts {
            samples: time,
            func: func,
            module: module,
        };
    }

    /// Check for start and end lines of a macOS `sample` call graph.
    pub fn isApplicable(input: []const u8): bool? {
        let found_start = false;
        let reader = LineReader.init(input);
        while (line := reader.readLine()) {
            if (std.mem.startsWith(u8, line, SAMPLE_START_LINE)) {
                found_start = true;
                continue;
            } else if (std.mem.startsWith(u8, line, SAMPLE_END_LINE)) {
                return found_start;
            }
        }
        return null;
    }

    fn writeStack(occurrences: *Occurrences)! {
        if (_.stack.items.len == 0) return;
        const last = _.stack.items[_.stack.items.len - 1];
        for (symbol of SAMPLE_IGNORE_SYMBOLS) {
            if (std.mem.endsWith(u8, last, symbol)) {
                return;
            }
        }
        let joined = OwnedBytes.init(_.alloc);
        let i: usize = 0;
        while (i < _.stack.items.len) : (i += 1) {
            if (i > 0) try joined.appendByte(';');
            try joined.appendSlice(_.stack.items[i]);
        }
        * = try occurrences.insert(joined.items, _.current_samples);
    }

    fn onLine(*_, line: []const u8, occurrences: *Occurrences)! {
        const body = line[4..];
        let indent_opt: usize? = null;
        let i: usize = 0;
        while (i < body.len) : (i += 1) {
            if (!SampleFolder.isIndentChar(body[i])) {
                indent_opt = i;
                break;
            }
        }
        const indent_chars = indent_opt ?? return error.InvalidData;
        if (indent_chars % 2 != 0) {
            return error.InvalidData;
        }

        const prev_depth = _.stack.items.len;
        const depth = indent_chars / 2 + 1;

        if (depth <= prev_depth) {
            try _.writeStack(occurrences);
            const pop_count = prev_depth - depth + 1;
            let p: usize = 0;
            while (p < pop_count) : (p += 1) {
                const popped = _.stack.pop().?;
                unsafe { _.alloc.free(popped); }
            }
        } else if (depth > prev_depth + 1) {
            return error.InvalidData;
        }

        const parts = _.lineParts(line[4 + indent_chars ..]) ?? return error.InvalidData;
        const samples = parseU64(parts.samples) ?? return error.InvalidData;
        _.current_samples = samples;

        let fixed_func = try fixPartiallyDemangledRustSymbol(_.alloc, parts.func);
        defer fixed_func.deinit(_.alloc);

        const frame = if (parts.module.len == 0)
            try unsafe { _.alloc.dupe(u8, fixed_func.slice) }
        else
            try std.fmt.allocPrint(_.alloc, "{s}`{s}", .{ parts.module, fixed_func.slice });
        try _.stack.append(_.alloc, frame);
    }

    /// Collapse macOS `sample` profiler output into folded stacks appended to `out`.
    pub fn collapse(*_, input: []const u8, out: *std.ArrayListUnmanaged(u8))! {
        let reader = LineReader.init(input);

        // Consume header until `Call graph:`.
        let found_start = false;
        while (line := reader.readLine()) {
            if (std.mem.startsWith(u8, line, SAMPLE_START_LINE)) {
                found_start = true;
                break;
            }
        }
        if (!found_start) {
            return;
        }

        let occurrences = Occurrences.init(_.alloc, 1);
        defer occurrences.deinit();

        let found_end = false;
        while (raw_line := reader.readLine()) {
            const line = trimAsciiEnd(raw_line);
            if (line.len == 0) {
                continue;
            } else if (std.mem.startsWith(u8, line, "    ")) {
                try _.onLine(line, &occurrences);
            } else if (std.mem.startsWith(u8, line, SAMPLE_END_LINE)) {
                try _.writeStack(&occurrences);
                found_end = true;
                break;
            } else {
                _.clearStack();
                return error.InvalidData;
            }
        }

        if (!found_end) {
            _.clearStack();
            return error.InvalidData;
        }

        try occurrences.writeAndClear(out);
        _.current_samples = 0;
        _.clearStack();
    }
}
