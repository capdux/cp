// packages/inferno/src/collapse/perf.cp
// Stack collapser for Linux `perf script` output,
// mirroring `inferno::collapse::perf`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isDigit, isHexDigit, isSpace } from "cap:ascii";
import {
    DEFAULT_NTHREADS,
    DEFAULT_NSTACKS_PER_JOB,
    LineReader,
    Occurrences,
    trimAscii,
    trimAsciiStart,
    trimAsciiEnd,
    splitOnceByte,
    rsplitOnceByte,
    parseU64,
    fixPartiallyDemangledRustSymbol,
    replaceAllOwned,
} from "./common.cp";
import { isKernel } from "./matcher.cp";

const TIDY_GENERIC: bool = true;
const TIDY_JAVA: bool = true;

enum StackFilter {
    Keep,
    Skip,
    SkipRemaining,
}

/// `perf` folder configuration options.
pub struct PerfOptions {
    /// Annotate JIT functions with a `_[j]` suffix. Default is `false`.
    pub annotate_jit: bool = false,
    /// Annotate kernel functions with a `_[k]` suffix. Default is `false`.
    pub annotate_kernel: bool = false,
    /// Only consider samples of the given event type. If `null`, locks to the first event type seen.
    pub event_filter: ([]const u8)? = null,
    /// Include raw addresses (e.g. `0xbfff0836`) where symbols can't be found.
    pub include_addrs: bool = false,
    /// Include PID in the root frame.
    pub include_pid: bool = false,
    /// Include TID and PID in the root frame (implies `include_pid`).
    pub include_tid: bool = false,
    /// Number of threads to use.
    pub nthreads: usize = DEFAULT_NTHREADS,
    /// If a stack frame equals any of these strings, omit all remaining frames for that event.
    pub skip_after: []const []const u8 = &.{},

    pub static fn defaultOptions(): PerfOptions {
        return PerfOptions {};
    }
}

pub struct EventLineParts {
    pub comm: []const u8,
    pub pid: []const u8,
    pub tid: []const u8,
    pub end_idx: usize,
}

pub struct StackLineParts {
    pub pc: []const u8,
    pub rawfunc: []const u8,
    pub module: []const u8,
}

/// Massage `[unknown]` function names using the module basename and optional PC address.
pub fn withModuleFallback(
    alloc: std.mem.Allocator,
    module: []const u8,
    func: []const u8,
    pc: []const u8,
    include_addrs: bool,
): ([]u8)! {
    if (!std.mem.eql(u8, func, "[unknown]")) {
        return unsafe { alloc.dupe(u8, func) };
    }

    let mod_name: []const u8 = "";
    if (std.mem.eql(u8, module, "[unknown]")) {
        if (!include_addrs) {
            return unsafe { alloc.dupe(u8, func) };
        }
        mod_name = "unknown";
    } else {
        let start: usize = 0;
        if (slash := std.mem.lastIndexOfScalar(u8, module, '/')) {
            start = slash + 1;
        }
        mod_name = module[start..];
    }

    if (include_addrs) {
        return std.fmt.allocPrint(alloc, "[{s} <{s}>]", .{ mod_name, pc });
    }
    return std.fmt.allocPrint(alloc, "[{s}]", .{mod_name});
}

/// Generic cleanup for function names: replaces `;` with `:` and strips top-level parameter lists
/// while preserving Go method receivers `.(*Client)` and C++ `(anonymous namespace)`.
pub fn tidyGeneric(alloc: std.mem.Allocator, func_in: []const u8): ([]u8)! {
    const replaced = try replaceAllOwned(alloc, func_in, ";", ":");
    errdefer { unsafe { alloc.free(replaced); } }

    let bracket_depth: i32 = 0;
    let last_dot_index: usize? = null;
    let length_without_parameters: usize = replaced.len;

    let idx: usize = 0;
    while (idx < replaced.len) : (idx += 1) {
        const c = replaced[idx];
        if (c == '<' || c == '{' || c == '[') {
            bracket_depth += 1;
        } else if (c == '>' || c == '}' || c == ']' || c == ')') {
            bracket_depth -= 1;
        } else if (c == '(') {
            if (bracket_depth == 0) {
                let is_go_function = false;
                if (dot := last_dot_index) {
                    is_go_function = (dot == idx);
                }
                const is_anonymous_namespace = std.mem.startsWith(u8, replaced[idx..], "(anonymous namespace)");
                if (!is_go_function && !is_anonymous_namespace) {
                    length_without_parameters = idx;
                    break;
                }
            }
            bracket_depth += 1;
        } else if (c == '.') {
            last_dot_index = idx + 1;
        }
    }

    if (length_without_parameters == replaced.len) {
        return replaced;
    }
    const truncated = try unsafe { alloc.dupe(u8, replaced[0..length_without_parameters]) };
    unsafe { alloc.free(replaced); }
    return truncated;
}

/// Strip leading `L` from Java class paths such as `Lorg/mozilla/javascript/ContextFactory;`.
pub fn tidyJava(alloc: std.mem.Allocator, func_in: []const u8): ([]u8)! {
    if (func_in.len > 0 && func_in[0] == 'L' && std.mem.indexOfScalar(u8, func_in, '/') != null) {
        return unsafe { alloc.dupe(u8, func_in[1..]) };
    }
    return unsafe { alloc.dupe(u8, func_in) };
}

/// A stack collapser for the output of `perf script`.
pub struct PerfFolder {
    pub alloc: std.mem.Allocator,
    pub cache_line: std.ArrayListUnmanaged([]u8),
    pub event_filter_owned: ([]u8)?,
    pub in_event: bool,
    pub nstacks_per_job: usize,
    pub pname: std.ArrayListUnmanaged(u8),
    pub stack_filter: StackFilter,
    pub stack: std.ArrayListUnmanaged([]u8),
    pub period: u64?,
    pub opt: PerfOptions,

    pub static fn init(alloc: std.mem.Allocator): PerfFolder {
        return PerfFolder.fromOptions(alloc, PerfOptions.defaultOptions());
    }

    pub static fn fromOptions(alloc: std.mem.Allocator, opt_in: PerfOptions): PerfFolder {
        const opt = PerfOptions {
            annotate_jit: opt_in.annotate_jit,
            annotate_kernel: opt_in.annotate_kernel,
            event_filter: opt_in.event_filter,
            include_addrs: opt_in.include_addrs,
            include_pid: opt_in.include_pid || opt_in.include_tid,
            include_tid: opt_in.include_tid,
            nthreads: if (opt_in.nthreads == 0) 1 else opt_in.nthreads,
            skip_after: opt_in.skip_after,
        };
        return PerfFolder {
            alloc: alloc,
            cache_line: .empty,
            event_filter_owned: null,
            in_event: false,
            nstacks_per_job: DEFAULT_NSTACKS_PER_JOB,
            pname: .empty,
            stack_filter: StackFilter.Keep,
            stack: .empty,
            period: null,
            opt: opt,
        };
    }

    pub fn deinit(*_) {
        for (s of _.cache_line.items) {
            unsafe { _.alloc.free(s); }
        }
        _.cache_line.deinit(_.alloc);
        if (ef := _.event_filter_owned) {
            unsafe { _.alloc.free(ef); }
        }
        _.pname.deinit(_.alloc);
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

    /// Parse a `perf script` event header line into `(comm, pid, tid, end_idx)`.
    pub static fn eventLineParts(line: []const u8): EventLineParts? {
        let word_start: usize = 0;
        let all_digits = false;
        let last_was_space = false;
        let contains_slash_at: usize? = null;

        let idx: usize = 0;
        while (idx < line.len) : (idx += 1) {
            const c = line[idx];
            if (c == ' ') {
                if (all_digits && !last_was_space) {
                    let pid: []const u8 = "?";
                    let tid: []const u8 = line[word_start..idx];
                    if (slash := contains_slash_at) {
                        pid = line[word_start..slash];
                        tid = line[slash + 1 .. idx];
                    }
                    const comm = if (word_start > 0) trimAscii(line[0 .. word_start - 1]) else "";
                    return EventLineParts {
                        comm: comm,
                        pid: pid,
                        tid: tid,
                        end_idx: idx + 1,
                    };
                }
                word_start = idx + 1;
                all_digits = true;
            } else if (c == '/') {
                if (all_digits) {
                    contains_slash_at = idx;
                }
            } else if (isDigit(c)) {
                // still all digits if we were all digits
            } else {
                all_digits = false;
                contains_slash_at = null;
            }
            last_was_space = (c == ' ');
        }
        return null;
    }

    /// Parse a `perf script` stack frame line into `(pc, rawfunc, module)`.
    pub static fn stackLineParts(line: []const u8): StackLineParts? {
        const trimmed = trimAsciiStart(line);
        const sp1 = splitOnceByte(trimmed, ' ') ?? return null;
        const pc = trimAsciiEnd(sp1.left);
        const sp2 = rsplitOnceByte(sp1.right, ' ') ?? return null;
        let module = sp2.right;

        if (module.len < 2 || module[0] != '(' || module[module.len - 1] != ')') {
            return null;
        }
        module = module[1 .. module.len - 1];

        const raw_trimmed = trimAscii(sp2.left);
        const rawfunc: []const u8 = if (raw_trimmed.len == 0) " " else raw_trimmed;

        return StackLineParts {
            pc: pc,
            rawfunc: rawfunc,
            module: module,
        };
    }

    pub fn wouldEndStack(line: []const u8): bool {
        for (b of line) {
            if (!isSpace(b)) return false;
        }
        return true;
    }

    /// Check whether `input` looks like `perf script` output.
    pub fn isApplicable(input: []const u8): bool? {
        let last_line_was_event_line = false;
        let reader = LineReader.init(input);
        while (raw_line := reader.readLine()) {
            const line = trimAscii(raw_line);
            if (std.mem.startsWith(u8, line, "#")) {
                continue;
            }
            if (line.len == 0) {
                last_line_was_event_line = false;
                continue;
            }
            if (last_line_was_event_line) {
                return PerfFolder.stackLineParts(line) != null;
            } else {
                if (PerfFolder.eventLineParts(line) == null) {
                    return false;
                }
                last_line_was_event_line = true;
            }
        }
        return null;
    }

    fn currentEventFilter(): ([]const u8)? {
        if (ef := _.event_filter_owned) return ef;
        return _.opt.event_filter;
    }

    fn onEventLine(*_, line: []const u8)! {
        _.in_event = true;

        const parts_opt = PerfFolder.eventLineParts(line);
        if (parts_opt == null) {
            _.in_event = false;
            return;
        }
        const parts = parts_opt.?;

        // Split `line[parts.end_idx..]` by `:` up to 3 parts; skip part 0 (timestamp/cpu).
        const rest = line[parts.end_idx..];
        let period_and_event: ([]const u8)? = null;
        let post_event_opt: ([]const u8)? = null;

        if (first_colon := std.mem.indexOfScalar(u8, rest, ':')) {
            const after_first = rest[first_colon + 1 ..];
            if (second_colon := std.mem.indexOfScalar(u8, after_first, ':')) {
                period_and_event = after_first[0..second_colon];
                post_event_opt = after_first[second_colon + 1 ..];
            } else {
                period_and_event = after_first;
            }
        }

        if (pe := period_and_event) {
            let event_name: []const u8 = pe;
            if (sp := rsplitOnceByte(pe, ' ')) {
                event_name = sp.right;
                const before_event = trimAscii(sp.left);
                if (sp2 := rsplitOnceByte(before_event, ' ')) {
                    _.period = parseU64(sp2.right);
                } else {
                    _.period = parseU64(before_event);
                }
            } else {
                _.period = null;
            }

            if (ef := _.currentEventFilter()) {
                if (!std.mem.eql(u8, event_name, ef)) {
                    _.stack_filter = StackFilter.Skip;
                    return;
                }
            } else {
                _.event_filter_owned = try unsafe { _.alloc.dupe(u8, event_name) };
            }
        }

        // Check for single-line combined event + stack frame.
        let single_stack: ([]const u8)? = null;
        if (post_event := post_event_opt) {
            let start: usize = 0;
            let i: usize = 0;
            while (i < post_event.len) : (i += 1) {
                if (post_event[i] == ':' || post_event[i] == ' ') {
                    start = i + 1;
                    break;
                }
            }
            const trimmed_post = trimAscii(post_event[start..]);
            if (trimmed_post.len > 0) {
                single_stack = trimmed_post;
            }
        }

        // Build pname with spaces replaced by `_`, plus optional `-pid` or `-pid/tid`.
        _.pname.clearRetainingCapacity();
        for (c of parts.comm) {
            try _.pname.append(_.alloc, if (c == ' ') '_' else c);
        }
        if (_.opt.include_tid) {
            try _.pname.append(_.alloc, '-');
            try _.pname.appendSlice(_.alloc, parts.pid);
            try _.pname.append(_.alloc, '/');
            try _.pname.appendSlice(_.alloc, parts.tid);
        } else if (_.opt.include_pid) {
            try _.pname.append(_.alloc, '-');
            try _.pname.appendSlice(_.alloc, parts.pid);
        }

        if (stack_line := single_stack) {
            try _.onStackLine(stack_line);
            _.in_event = false;
        }
    }

    fn onStackLine(*_, line: []const u8)! {
        if (_.stack_filter == StackFilter.Skip || _.stack_filter == StackFilter.SkipRemaining) {
            return;
        }

        const parts = PerfFolder.stackLineParts(line) ?? return;
        let rawfunc = parts.rawfunc;

        // Strip trailing `+0x...` symbol offset if all hex digits.
        if (offset := std.mem.lastIndexOf(u8, rawfunc, "+0x")) {
            const hex_part = rawfunc[offset + 3 ..];
            let all_hex = true;
            for (c of hex_part) {
                if (!isHexDigit(c)) {
                    all_hex = false;
                    break;
                }
            }
            if (all_hex) {
                rawfunc = rawfunc[0..offset];
            }
        }

        // Skip process name lines starting with `(`.
        if (rawfunc.len > 0 && rawfunc[0] == '(') {
            return;
        }

        let fixed_raw = try fixPartiallyDemangledRustSymbol(_.alloc, rawfunc);
        defer fixed_raw.deinit(_.alloc);

        // Split on `->` for Java inlining.
        let it = std.mem.splitSequence(u8, fixed_raw.slice, "->");
        while (func_part := it.next()) {
            let func = try withModuleFallback(_.alloc, parts.module, func_part, parts.pc, _.opt.include_addrs);
            if (TIDY_GENERIC) {
                const tidied = try tidyGeneric(_.alloc, func);
                unsafe { _.alloc.free(func); }
                func = tidied;
            }
            if (TIDY_JAVA && std.mem.startsWith(u8, _.pname.items, "java")) {
                const tidied_j = try tidyJava(_.alloc, func);
                unsafe { _.alloc.free(func); }
                func = tidied_j;
            }

            // Annotations: `_[i]` (inline), `_[k]` (kernel), `_[j]` (JIT).
            if (_.cache_line.items.len > 0) {
                if (std.mem.indexOf(u8, func, "_[i]") == null) {
                    const ann = try std.fmt.allocPrint(_.alloc, "{s}_[i]", .{func});
                    unsafe { _.alloc.free(func); }
                    func = ann;
                }
            } else if (_.opt.annotate_kernel && isKernel(parts.module)) {
                const ann = try std.fmt.allocPrint(_.alloc, "{s}_[k]", .{func});
                unsafe { _.alloc.free(func); }
                func = ann;
            } else if (_.opt.annotate_jit
                && ((std.mem.startsWith(u8, parts.module, "/tmp/perf-") && std.mem.endsWith(u8, parts.module, ".map"))
                    || (std.mem.indexOf(u8, parts.module, "/jitted-") != null && std.mem.endsWith(u8, parts.module, ".so")))
                && std.mem.indexOf(u8, func, "_[j]") == null)
            {
                const ann = try std.fmt.allocPrint(_.alloc, "{s}_[j]", .{func});
                unsafe { _.alloc.free(func); }
                func = ann;
            }

            try _.cache_line.append(_.alloc, func);
        }

        while (_.cache_line.items.len > 0) {
            const f = _.cache_line.pop().?;
            try _.stack.append(_.alloc, f);
        }

        // Check `skip_after` filter.
        for (skip_name of _.opt.skip_after) {
            if (std.mem.eql(u8, fixed_raw.slice, skip_name)) {
                _.stack_filter = StackFilter.SkipRemaining;
                break;
            }
        }
    }

    fn afterEvent(*_, occurrences: *Occurrences)! {
        if (_.stack.items.len > 0) {
            let stack_str = OwnedBytes.init(_.alloc);

            if (_.stack_filter != StackFilter.SkipRemaining) {
                try stack_str.appendSlice(_.pname.items);
                try stack_str.appendByte(';');
            }

            // Emit frames in reverse (root-first) matching Rust's VecDeque::push_front + drain(..).
            let idx = _.stack.items.len;
            while (idx > 0) {
                idx -= 1;
                try stack_str.appendSlice(_.stack.items[idx]);
                if (idx > 0) {
                    try stack_str.appendByte(';');
                }
            }

            const weight: u64 = _.period ?? 1;
            try occurrences.insertOrAdd(stack_str.items, weight);
        }

        _.in_event = false;
        _.stack_filter = StackFilter.Keep;
        _.clearStack();
        _.period = null;
    }

    /// Collapse Linux `perf script` output into folded stacks appended to `out`.
    pub fn collapse(*_, input: []const u8, out: *std.ArrayListUnmanaged(u8))! {
        let reader = LineReader.init(input);
        let occurrences = Occurrences.init(_.alloc, _.opt.nthreads);
        defer occurrences.deinit();

        while (raw_line := reader.readLine()) {
            if (std.mem.startsWith(u8, raw_line, "#")) {
                continue;
            }
            const line = trimAsciiEnd(raw_line);
            if (line.len == 0) {
                try _.afterEvent(&occurrences);
            } else if (_.in_event) {
                try _.onStackLine(line);
            } else {
                try _.onEventLine(line);
                if (_.stack.items.len > 0) {
                    try _.afterEvent(&occurrences);
                }
            }
        }

        if (_.stack.items.len > 0) {
            try _.afterEvent(&occurrences);
        }

        try occurrences.writeAndClear(out);
    }
}
