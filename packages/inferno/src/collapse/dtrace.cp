// packages/inferno/src/collapse/dtrace.cp
// Stack collapser for DTrace `ustack()` / `stack()` output,
// mirroring `inferno::collapse::dtrace`.

const std = @import("std");
import { isSpace, isDigit } from "cap:ascii";
import {
    DEFAULT_NTHREADS,
    DEFAULT_NSTACKS_PER_JOB,
    LineReader,
    Occurrences,
    CowStr,
    trimAscii,
    trimAsciiEnd,
    splitOnceByte,
    rsplitOnceByte,
    parseU64,
    fixPartiallyDemangledRustSymbol,
    replaceAllOwned,
} from "./common.cp";

/// `dtrace` folder configuration options.
pub struct DtraceOptions {
    /// Include function offset (except leafs). Default is `false`.
    pub includeoffset: bool = false,
    /// The number of threads to use.
    pub nthreads: usize = DEFAULT_NTHREADS,

    pub static fn defaultOptions(): DtraceOptions {
        return DtraceOptions {};
    }
}

struct RemoveOffsetResult {
    has_inlines: bool,
    could_be_cpp: bool,
    has_semicolon: bool,
    frame: []const u8,
}

enum WouldEndState {
    StartOfLine,
    MiddleOfLine,
    EndOfLine,
}

/// A stack collapser for the output of dtrace `ustack()` / `stack()`.
pub struct DtraceFolder {
    pub alloc: std.mem.Allocator,
    pub cache_inlines: std.ArrayListUnmanaged([]u8),
    pub nstacks_per_job: usize,
    pub stack: std.ArrayListUnmanaged([]u8),
    pub stack_str_size: usize,
    pub opt: DtraceOptions,

    pub static fn init(alloc: std.mem.Allocator): DtraceFolder {
        return DtraceFolder.fromOptions(alloc, DtraceOptions.defaultOptions());
    }

    pub static fn fromOptions(alloc: std.mem.Allocator, opt_in: DtraceOptions): DtraceFolder {
        const opt = DtraceOptions {
            includeoffset: opt_in.includeoffset,
            nthreads: if (opt_in.nthreads == 0) 1 else opt_in.nthreads,
        };
        return DtraceFolder {
            alloc: alloc,
            cache_inlines: .empty,
            nstacks_per_job: DEFAULT_NSTACKS_PER_JOB,
            stack: .empty,
            stack_str_size: 0,
            opt: opt,
        };
    }

    pub fn deinit(*_) {
        for (s of _.cache_inlines.items) {
            _.alloc.free(s);
        }
        _.cache_inlines.deinit(_.alloc);
        for (s of _.stack.items) {
            _.alloc.free(s);
        }
        _.stack.deinit(_.alloc);
    }

    /// Approximates Perl regex `s/(::.*)[(<].*/$1/` from FlameGraph's `stackcollapse.pl`.
    pub static fn uncpp(probe: []const u8): []const u8 {
        if (scope := std.mem.indexOf(u8, probe, "::")) {
            const after = probe[scope + 2 ..];
            let open_pos: usize? = null;
            let i: usize = after.len;
            while (i > 0) {
                i -= 1;
                if (after[i] == '(' || after[i] == '<') {
                    open_pos = i;
                    break;
                }
            }
            if (open := open_pos) {
                return probe[0 .. scope + 2 + open];
            }
        }
        return probe;
    }

    static fn removeOffset(line: []const u8): RemoveOffsetResult {
        let has_inlines = false;
        let could_be_cpp = false;
        let has_semicolon = false;
        let last_offset = line.len;
        let i: usize = 0;
        while (i < line.len) : (i += 1) {
            const b = line[i];
            if (b == '>' && i > 0 && line[i - 1] == '-') {
                has_inlines = true;
            } else if (b == ':' && i > 0 && line[i - 1] == ':') {
                could_be_cpp = true;
            } else if (b == ';') {
                has_semicolon = true;
            } else if (b == '+') {
                last_offset = i;
            }
        }
        return RemoveOffsetResult {
            has_inlines: has_inlines,
            could_be_cpp: could_be_cpp,
            has_semicolon: has_semicolon,
            frame: line[0..last_offset],
        };
    }

    /// Fix partially demangled Rust symbols in DTrace frames (`module`func+offset`).
    fn fixRustSymbol(frame: []const u8): CowStr! {
        if (parts := splitOnceByte(frame, '`')) {
            const pname = parts.left;
            const func = parts.right;
            if (_.opt.includeoffset) {
                if (oparts := rsplitOnceByte(func, '+')) {
                    const fpart = oparts.left;
                    const offset = oparts.right;
                    let fixed = try fixPartiallyDemangledRustSymbol(_.alloc, trimAsciiEnd(fpart));
                    if (fixed.owned) {
                        defer fixed.deinit(_.alloc);
                        const joined = try std.fmt.allocPrint(_.alloc, "{s}`{s}+{s}", .{ pname, fixed.slice, offset });
                        return CowStr.fromOwned(joined);
                    }
                    return CowStr.borrowed(frame);
                }
            }
            let fixed = try fixPartiallyDemangledRustSymbol(_.alloc, trimAsciiEnd(func));
            if (fixed.owned) {
                defer fixed.deinit(_.alloc);
                const joined = try std.fmt.allocPrint(_.alloc, "{s}`{s}", .{ pname, fixed.slice });
                return CowStr.fromOwned(joined);
            }
        }
        return CowStr.borrowed(frame);
    }

    /// Fast byte-level check for whether a line is a stack count terminator.
    pub fn wouldEndStack(line: []const u8): bool {
        let state = WouldEndState.StartOfLine;
        for (b of line) {
            if (state == WouldEndState.StartOfLine) {
                if (isSpace(b)) {
                    continue;
                } else if (isDigit(b)) {
                    state = WouldEndState.MiddleOfLine;
                } else {
                    return false;
                }
            } else if (state == WouldEndState.MiddleOfLine) {
                if (isDigit(b)) {
                    continue;
                } else if (isSpace(b)) {
                    state = WouldEndState.EndOfLine;
                } else {
                    return false;
                }
            } else {
                if (isSpace(b)) {
                    continue;
                } else {
                    return false;
                }
            }
        }
        return state == WouldEndState.EndOfLine;
    }

    /// Check whether `input` looks like DTrace stack output.
    pub fn isApplicable(input: []const u8): bool? {
        let found_empty_line = false;
        let found_stack_line = false;
        let reader = LineReader.init(input);
        while (raw_line := reader.readLine()) {
            const line = trimAscii(raw_line);
            if (line.len == 0) {
                found_empty_line = true;
            } else if (found_empty_line) {
                if (parseU64(line) != null) {
                    return found_stack_line;
                } else if (std.mem.indexOfScalar(u8, line, '`') != null) {
                    found_stack_line = true;
                } else if (std.mem.startsWith(u8, line, "0x") && line.len > 2) {
                    if ((std.fmt.parseInt(u64, line[2..], 16) catch null) != null) {
                        found_stack_line = true;
                    } else {
                        return false;
                    }
                } else {
                    return false;
                }
            }
        }
        return null;
    }

    fn onStackLine(*_, line: []const u8)! {
        const res = if (_.opt.includeoffset)
            RemoveOffsetResult {
                has_inlines: true,
                could_be_cpp: true,
                has_semicolon: true,
                frame: line,
            }
        else
            DtraceFolder.removeOffset(line);

        let frame_slice = res.frame;
        if (res.could_be_cpp) {
            frame_slice = DtraceFolder.uncpp(frame_slice);
        }

        let frame_cow = if (frame_slice.len == 0)
            CowStr.borrowed("-")
        else
            try _.fixRustSymbol(frame_slice);
        defer frame_cow.deinit(_.alloc);

        if (res.has_inlines) {
            let inline_flag = false;
            let it = std.mem.splitSequence(u8, frame_cow.slice, "->");
            while (raw_func := it.next()) {
                const stripped = std.mem.trimStart(u8, raw_func, "L");
                let buf: std.ArrayListUnmanaged(u8) = .empty;
                errdefer buf.deinit(_.alloc);
                if (res.has_semicolon) {
                    for (c of stripped) {
                        try buf.append(_.alloc, if (c == ';') ':' else c);
                    }
                } else {
                    try buf.appendSlice(_.alloc, stripped);
                }
                if (inline_flag) {
                    try buf.appendSlice(_.alloc, "_[i]");
                }
                inline_flag = true;
                _.stack_str_size += buf.items.len + 1;
                const owned = try buf.toOwnedSlice(_.alloc);
                try _.cache_inlines.append(_.alloc, owned);
            }
            while (_.cache_inlines.items.len > 0) {
                const f = _.cache_inlines.pop().?;
                try _.stack.append(_.alloc, f);
            }
        } else if (res.has_semicolon) {
            const owned = try replaceAllOwned(_.alloc, frame_cow.slice, ";", ":");
            _.stack_str_size += owned.len + 1;
            try _.stack.append(_.alloc, owned);
        } else {
            const owned = try _.alloc.dupe(u8, frame_cow.slice);
            _.stack_str_size += owned.len + 1;
            try _.stack.append(_.alloc, owned);
        }
    }

    fn onStackEnd(*_, count: u64, occurrences: *Occurrences)! {
        if (_.stack.items.len == 0) {
            _.stack_str_size = 0;
            return;
        }
        let stack_str: std.ArrayListUnmanaged(u8) = .empty;
        defer stack_str.deinit(_.alloc);
        try stack_str.ensureTotalCapacity(_.alloc, _.stack_str_size);

        // Note: DTrace frames are pushed leaf-first; we iterate in reverse (root-first)
        // matching Rust's VecDeque::push_front + drain(..).
        let first = true;
        let idx = _.stack.items.len;
        while (idx > 0) {
            idx -= 1;
            if (first) {
                first = false;
            } else {
                try stack_str.append(_.alloc, ';');
            }
            const entry = _.stack.items[idx];
            // Trim leaf offset (idx == 0 is the leaf frame) if includeoffset was enabled.
            if (_.opt.includeoffset && idx == 0) {
                try stack_str.appendSlice(_.alloc, DtraceFolder.removeOffset(entry).frame);
            } else {
                try stack_str.appendSlice(_.alloc, entry);
            }
        }

        try occurrences.insertOrAdd(stack_str.items, count);

        for (s of _.stack.items) {
            _.alloc.free(s);
        }
        _.stack.clearRetainingCapacity();
        _.stack_str_size = 0;
    }

    /// Collapse DTrace stack input into folded stack output appended to `out`.
    pub fn collapse(*_, input: []const u8, out: *std.ArrayListUnmanaged(u8))! {
        let reader = LineReader.init(input);
        let occurrences = Occurrences.init(_.alloc, _.opt.nthreads);
        defer occurrences.deinit();

        // Pre-process: consume header lines up to the first blank line.
        let saw_blank = false;
        while (raw_line := reader.readLine()) {
            if (trimAscii(raw_line).len == 0) {
                saw_blank = true;
                break;
            }
        }
        if (!saw_blank) {
            return;
        }

        // Process body lines.
        while (raw_line := reader.readLine()) {
            const line = trimAscii(raw_line);
            if (line.len == 0) {
                continue;
            } else if (count := parseU64(line)) {
                try _.onStackEnd(count, &occurrences);
            } else {
                try _.onStackLine(line);
            }
        }

        if (_.stack.items.len != 0 || _.stack_str_size != 0) {
            for (s of _.stack.items) {
                _.alloc.free(s);
            }
            _.stack.clearRetainingCapacity();
            _.stack_str_size = 0;
            return error.InvalidData;
        }

        try occurrences.writeAndClear(out);
    }
}
