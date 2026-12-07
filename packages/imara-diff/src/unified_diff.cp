// Unified diff formatter and builder (`@@ -a,b +c,d @@`)
// ported from imara-diff (src/unified_diff.rs).

const std = @import("std");
import { Token, Interner, InternedInput } from "./intern.cp";
import { Hunk, HunkIter } from "./util.cp";

/// Configuration for unified diff rendering.
pub struct UnifiedDiffConfig {
    pub context_len: u32 = 3,

    pub static fn default(): UnifiedDiffConfig {
        return UnifiedDiffConfig { context_len: 3 };
    }

    pub static fn withContext(context_len: u32): UnifiedDiffConfig {
        return UnifiedDiffConfig { context_len: context_len };
    }

    pub fn setContextLen(*_, len: u32) {
        _.context_len = len;
    }
}

/// Line-oriented unified diff printer backed by an `Interner`.
pub struct BasicLineDiffPrinter {
    interner: *const Interner,

    pub static fn init(interner: *const Interner): BasicLineDiffPrinter {
        return BasicLineDiffPrinter { interner: interner };
    }

    pub fn displayHeader(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        start_before: u32,
        start_after: u32,
        len_before: u32,
        len_after: u32,
    ): !void {
        * = _;
        let hdr_buf: [64]u8 = undefined;
        const hdr = try std.fmt.bufPrint(
            &hdr_buf,
            "@@ -{d},{d} +{d},{d} @@\n",
            .{ start_before + 1, len_before, start_after + 1, len_after },
        );
        try out.appendSlice(alloc, hdr);
    }

    pub fn displayContextToken(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        token: Token,
    ): !void {
        const line = _.interner.resolve(token);
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, line);
        if (!endsWithNewline(line)) {
            try out.append(alloc, '\n');
        }
    }

    pub fn displayHunk(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        before: []const Token,
        after: []const Token,
    ): !void {
        if (before.len > 0) {
            for (i of 0..before.len) {
                const line = _.interner.resolve(before[i]);
                try out.append(alloc, '-');
                try out.appendSlice(alloc, line);
            }
            const last_line = _.interner.resolve(before[before.len - 1]);
            if (!endsWithNewline(last_line)) {
                try out.append(alloc, '\n');
            }
        }
        if (after.len > 0) {
            for (i of 0..after.len) {
                const line = _.interner.resolve(after[i]);
                try out.append(alloc, '+');
                try out.appendSlice(alloc, line);
            }
            const last_line = _.interner.resolve(after[after.len - 1]);
            if (!endsWithNewline(last_line)) {
                try out.append(alloc, '\n');
            }
        }
    }
}

fn endsWithNewline(line: []const u8): bool {
    return line.len > 0 and line[line.len - 1] == '\n';
}

/// Builder that formats hunks from a diff into standard unified diff output
/// (`git diff` / `diff -u` format).
pub struct UnifiedDiffBuilder {
    printer: BasicLineDiffPrinter,
    config: UnifiedDiffConfig,
    before: []const Token,
    after: []const Token,
    removed: []const bool,
    added: []const bool,

    pub static fn init(
        input: *const InternedInput,
        removed: []const bool,
        added: []const bool,
        config: UnifiedDiffConfig,
    ): UnifiedDiffBuilder {
        return UnifiedDiffBuilder {
            printer: BasicLineDiffPrinter.init(&input.interner),
            config: config,
            before: input.beforeSlice(),
            after: input.afterSlice(),
            removed: removed,
            added: added,
        };
    }

    /// Render the full unified diff into an owned byte slice allocated with `alloc`.
    pub fn build(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.writeTo(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    /// Append the unified diff output into `out`.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        let pos: u32 = 0;
        let before_context_len: u32 = 0;
        let after_context_len: u32 = 0;

        let peek_iter = HunkIter.init(_.removed, _.added);
        const first_hunk = peek_iter.next() orelse return;
        let before_context_start = saturatingSub(first_hunk.before.start, _.config.context_len);
        let after_context_start = saturatingSub(first_hunk.after.start, _.config.context_len);

        let buffer: std.ArrayList(u8) = .empty;
        defer buffer.deinit(alloc);

        let it = HunkIter.init(_.removed, _.added);
        while (hunk := it.next()) {
            if (hunk.before.start > pos and (hunk.before.start - pos) > 2 * _.config.context_len) {
                if (buffer.items.len > 0) {
                    const before_len_u32: u32 = @intCast(_.before.len);
                    const end = @min(pos + _.config.context_len, before_len_u32);
                    try _.printer.displayHeader(
                        alloc,
                        out,
                        before_context_start,
                        after_context_start,
                        before_context_len + end - pos,
                        after_context_len + end - pos,
                    );
                    try out.appendSlice(alloc, buffer.items);
                    for (idx of @as(usize, pos)..@as(usize, end)) {
                        try _.printer.displayContextToken(alloc, out, _.before[idx]);
                    }
                    buffer.clearRetainingCapacity();
                }
                pos = saturatingSub(hunk.before.start, _.config.context_len);
                before_context_start = pos;
                after_context_start = saturatingSub(hunk.after.start, _.config.context_len);
                before_context_len = 0;
                after_context_len = 0;
            }

            for (idx of @as(usize, pos)..@as(usize, hunk.before.start)) {
                try _.printer.displayContextToken(alloc, &buffer, _.before[idx]);
            }
            const ctx_len = hunk.before.start - pos;
            before_context_len += hunk.before.len() + ctx_len;
            after_context_len += hunk.after.len() + ctx_len;

            try _.printer.displayHunk(
                alloc,
                &buffer,
                _.before[@as(usize, hunk.before.start)..@as(usize, hunk.before.end)],
                _.after[@as(usize, hunk.after.start)..@as(usize, hunk.after.end)],
            );
            pos = hunk.before.end;
        }

        if (buffer.items.len > 0) {
            const before_len_u32: u32 = @intCast(_.before.len);
            const end = @min(pos + _.config.context_len, before_len_u32);
            try _.printer.displayHeader(
                alloc,
                out,
                before_context_start,
                after_context_start,
                before_context_len + end - pos,
                after_context_len + end - pos,
            );
            try out.appendSlice(alloc, buffer.items);
            for (idx of @as(usize, pos)..@as(usize, end)) {
                try _.printer.displayContextToken(alloc, out, _.before[idx]);
            }
            buffer.clearRetainingCapacity();
        }
    }
}

fn saturatingSub(a: u32, b: u32): u32 {
    if (a >= b) {
        return a - b;
    }
    return 0;
}
