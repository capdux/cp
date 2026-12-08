// packages/inferno/src/collapse/recursive.cp
// Middleware collapser that merges direct recursive frames in folded stack traces,
// mirroring `inferno::collapse::recursive`.

const std = @import("std");
import {
    DEFAULT_NTHREADS,
    DEFAULT_NSTACKS_PER_JOB,
    LineReader,
    Occurrences,
    CowStr,
    rsplitOnceByte,
    parseU64,
} from "./common.cp";

/// Recursive backtrace folder configuration options.
pub struct RecursiveOptions {
    pub nthreads: usize = DEFAULT_NTHREADS,

    pub static fn defaultOptions(): RecursiveOptions {
        return RecursiveOptions {};
    }
}

pub struct RecursiveLineParts {
    pub stack: []const u8,
    pub count: u64,
}

/// A middleware folder that receives and outputs folded stacks, collapsing direct recursive calls.
/// For example: `main;recursive;recursive;helper 1` -> `main;recursive;helper 1`.
pub struct RecursiveFolder {
    pub alloc: std.mem.Allocator,
    pub nstacks_per_job: usize,
    pub opt: RecursiveOptions,

    pub static fn init(alloc: std.mem.Allocator): RecursiveFolder {
        return RecursiveFolder.fromOptions(alloc, RecursiveOptions.defaultOptions());
    }

    pub static fn fromOptions(alloc: std.mem.Allocator, opt_in: RecursiveOptions): RecursiveFolder {
        const opt = RecursiveOptions {
            nthreads: if (opt_in.nthreads == 0) 1 else opt_in.nthreads,
        };
        return RecursiveFolder {
            alloc: alloc,
            nstacks_per_job: DEFAULT_NSTACKS_PER_JOB,
            opt: opt,
        };
    }

    /// Split a folded stack line into `(stack, count)`.
    pub static fn lineParts(line: []const u8): RecursiveLineParts? {
        const sp = rsplitOnceByte(line, ' ') ?? return null;
        const count = parseU64(sp.right) ?? return null;
        return RecursiveLineParts {
            stack: sp.left,
            count: count,
        };
    }

    /// Determine whether a folded stack string contains direct consecutive recursion.
    pub static fn isRecursive(stack: []const u8): bool {
        let last: ([]const u8)? = null;
        let it = std.mem.splitScalar(u8, stack, ';');
        while (current := it.next()) {
            if (prev := last) {
                if (std.mem.eql(u8, prev, current)) {
                    return true;
                }
            }
            last = current;
        }
        return false;
    }

    /// Collapse direct consecutive recursive frames in `stack`.
    /// Zero-copy when no direct recursion is present.
    pub static fn collapseStack(alloc: std.mem.Allocator, stack: []const u8): CowStr! {
        if (!RecursiveFolder.isRecursive(stack)) {
            return CowStr.borrowed(stack);
        }

        let result: std.ArrayListUnmanaged(u8) = .empty;
        errdefer result.deinit(alloc);
        try result.ensureTotalCapacity(alloc, stack.len);

        let last: ([]const u8)? = null;
        let first = true;
        let it = std.mem.splitScalar(u8, stack, ';');
        while (frame := it.next()) {
            const is_dup = if (prev := last) std.mem.eql(u8, prev, frame) else false;
            if (!is_dup) {
                if (!first) {
                    try result.append(alloc, ';');
                }
                first = false;
                try result.appendSlice(alloc, frame);
            }
            last = frame;
        }

        const owned = try result.toOwnedSlice(alloc);
        return CowStr.fromOwned(owned);
    }

    pub fn wouldEndStack(_line: []const u8): bool {
        return true;
    }

    /// Always returns `false` so `guess` never auto-selects the recursive middleware.
    pub fn isApplicable(_input: []const u8): bool? {
        return false;
    }

    /// Collapse direct recursion across all lines of a folded stack input.
    pub fn collapse(*_, input: []const u8, out: *std.ArrayListUnmanaged(u8))! {
        let reader = LineReader.init(input);
        let occurrences = Occurrences.init(_.alloc, _.opt.nthreads);
        defer occurrences.deinit();

        while (line := reader.readLine()) {
            const parts = RecursiveFolder.lineParts(line) ?? return error.InvalidData;
            let collapsed = try RecursiveFolder.collapseStack(_.alloc, parts.stack);
            defer collapsed.deinit(_.alloc);
            try occurrences.insertOrAdd(collapsed.slice, parts.count);
        }

        try occurrences.writeAndClear(out);
    }
}
