// Validation contexts and structured error reporting (src/util.ts)
const std = @import("std");

import { OwnedBytes } from "cap:col";

export union(enum) PathSegment {
    none: void,
    prop: []const u8,
    index: usize,
}

export struct ErrorDetail {
    path: []u8,
    message: []u8,
    nested: std.ArrayList(ErrorDetail),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.message); }
        for (i of 0.._.nested.items.len) {
            _.nested.items[i].deinit(allocator);
        }
        _.nested.deinit(allocator);
    }
}

/// Validation error containing the root path and formatted multi-line message.
export struct VError {
    path: []u8,
    message: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.message); }
    }
}

/// Fast first-pass validation context that records only whether a failure occurred.
export struct NoopContext {
    _failed: bool,
    pub static fn init(): NoopContext { return NoopContext { _failed: false }; }
    pub fn fail(*_, rel_path: PathSegment, message: ([]const u8)?, delta: i32): bool { * = rel_path; * = message; * = delta; _._failed = true; return false; }
    pub fn failed(): bool { return _._failed; }
    pub fn reset(*_) { _._failed = false; }
    pub fn completeFork(): bool { return !_._failed; }
}

/// Failure record stored inside a DetailContext.
struct FailRecord {
    rel_path: PathSegment,
    message: ([]u8)?,
}

/// Detailed validation context that collects nested property paths, scores, and up to max_forks errors.
export struct DetailContext {
    allocator: std.mem.Allocator,
    _records: std.ArrayList(FailRecord),
    _failed_forks: std.ArrayList(*DetailContext),
    _current_fork: (*DetailContext)?,
    _score: i32,

    pub const max_forks: usize = 3;

    pub static fn init(allocator: std.mem.Allocator): DetailContext {
        return DetailContext {
            allocator: allocator,
            _records: std.ArrayList(FailRecord).empty,
            _failed_forks: std.ArrayList(*DetailContext).empty,
            _current_fork: null,
            _score: 0,
        };
    }

    pub fn deinit(*_) {
        for (rec of _._records.items) {
            if (msg := rec.message) {
                unsafe { _.allocator.free(msg); }
            }
        }
        _._records.deinit(_.allocator);
        for (fk of _._failed_forks.items) {
            fk.deinit();
            unsafe { _.allocator.destroy(fk); }
        }
        _._failed_forks.deinit(_.allocator);
        if (cf := _._current_fork) {
            cf.deinit();
            unsafe { _.allocator.destroy(cf); }
            _._current_fork = null;
        }
    }

    pub fn fail(*_, rel_path: PathSegment, message: ([]const u8)?, delta: i32): bool {
        let msg_dup: ([]u8)? = null;
        if (m := message) msg_dup = unsafe { _.allocator.dupe(u8, m) } catch null;
        _._records.append(_.allocator, FailRecord { rel_path: rel_path, message: msg_dup }) catch {};
        _._score += delta;
        return false;
    }

    pub fn failed(): bool { return _._records.items.len + _._failed_forks.items.len > 0; }
    pub fn score(): i32 { return _._score; }

    pub fn fork(*_): !*DetailContext {
        if (cf := _._current_fork) return cf;
        let child = try unsafe { _.allocator.create(DetailContext) };
        child.* = DetailContext.init(_.allocator);
        _._current_fork = child;
        return child;
    }

    pub fn completeFork(*_): bool {
        if (cf := _._current_fork) {
            if (cf.failed()) {
                _._failed_forks.append(_.allocator, cf) catch {};
                _._current_fork = null;
                if (_._failed_forks.items.len == 1) _._score = cf._score;
            }
        }
        return _._failed_forks.items.len < DetailContext.max_forks;
    }

    /// Merges the best-scoring failed union branch into this context.
    pub fn resolveUnion(*_, resolver: *DetailUnionResolver) {
        let best_idx: usize? = null;
        let best_score: i32 = -2147483648;
        for (i of 0..resolver.contexts.items.len) {
            const c = resolver.contexts.items[i];
            if (best_idx == null || c._score >= best_score) {
                best_idx = i;
                best_score = c._score;
            }
        }
        if (idx := best_idx) {
            let best = resolver.contexts.items[idx];
            if (best._score > 0) {
                for (rec of best._records.items) {
                    let msg_dup: ([]u8)? = null;
                    if (m := rec.message) {
                        msg_dup = unsafe { _.allocator.dupe(u8, m) } catch null;
                    }
                    _._records.append(_.allocator, FailRecord {
                        rel_path: rec.rel_path,
                        message: msg_dup,
                    }) catch {};
                }
                for (fk of best._failed_forks.items) {
                    _._failed_forks.append(_.allocator, fk) catch {};
                }
                best._failed_forks.clearRetainingCapacity();
            }
        }
    }

    /// Builds a tree of ErrorDetail objects starting from `root_path`.
    pub fn getErrorDetails(allocator: std.mem.Allocator, root_path: []const u8): !std.ArrayList(ErrorDetail) {
        let details = std.ArrayList(ErrorDetail).empty;
        errdefer {
            for (i of 0..details.items.len) {
                details.items[i].deinit(allocator);
            }
            details.deinit(allocator);
        }

        let cur_path = std.ArrayList(u8).empty;
        defer cur_path.deinit(allocator);
        try cur_path.appendSlice(allocator, root_path);

        let chain = std.ArrayList(ErrorDetail).empty;
        errdefer {
            for (i of 0..chain.items.len) {
                chain.items[i].deinit(allocator);
            }
            chain.deinit(allocator);
        }

        let i = _._records.items.len;
        while (i > 0) {
            i -= 1;
            const rec = _._records.items[i];
            switch (rec.rel_path) {
                .none => {},
                .prop => |p| {
                    if (p.len > 0) {
                        try cur_path.append(allocator, '.');
                        try cur_path.appendSlice(allocator, p);
                    }
                },
                .index => |idx| {
                    let buf: [32]u8 = undefined;
                    const idx_str = std.fmt.bufPrint(&buf, "[{d}]", .{idx}) catch "[?]";
                    try cur_path.appendSlice(allocator, idx_str);
                },
            }
            if (msg := rec.message) {
                if (msg.len > 0) {
                    try chain.append(allocator, ErrorDetail {
                        path: try unsafe { allocator.dupe(u8, cur_path.items) },
                        message: try unsafe { allocator.dupe(u8, msg) },
                        nested: std.ArrayList(ErrorDetail).empty,
                    });
                }
            }
        }

        let fork_errors = std.ArrayList(ErrorDetail).empty;
        errdefer {
            for (j of 0..fork_errors.items.len) {
                fork_errors.items[j].deinit(allocator);
            }
            fork_errors.deinit(allocator);
        }
        for (fk of _._failed_forks.items) {
            let sub = try fk.getErrorDetails(allocator, cur_path.items);
            defer sub.deinit(allocator);
            for (item of sub.items) {
                try fork_errors.append(allocator, item);
            }
        }

        if (chain.items.len > 0) {
            // Attach fork_errors to the deepest chain element, then fold chain bottom-up.
            let deepest = chain.items.len - 1;
            for (fe of fork_errors.items) {
                try chain.items[deepest].nested.append(allocator, fe);
            }
            fork_errors.deinit(allocator);

            while (chain.items.len > 1) {
                const child = chain.pop().?;
                try chain.items[chain.items.len - 1].nested.append(allocator, child);
            }
            try details.append(allocator, chain.pop().?);
            chain.deinit(allocator);
        } else {
            chain.deinit(allocator);
            for (fe of fork_errors.items) {
                try details.append(allocator, fe);
            }
            fork_errors.deinit(allocator);
        }

        return details;
    }

    /// Formats all collected error details into a VError.
    pub fn getError(allocator: std.mem.Allocator, root_path: []const u8): !VError {
        let details = try _.getErrorDetails(allocator, root_path);
        defer {
            for (i of 0..details.items.len) {
                details.items[i].deinit(allocator);
            }
            details.deinit(allocator);
        }

        let lines = std.ArrayList([]u8).empty;
        defer {
            for (ln of lines.items) {
                unsafe { allocator.free(ln); }
            }
            lines.deinit(allocator);
        }

        for (i of 0..details.items.len) {
            try collectErrorLines(allocator, &details.items[i], &lines);
        }

        let full = OwnedBytes.init(allocator);
        for (i of 0..lines.items.len) {
            if (i > 0) {
                try full.appendByte('\n');
            }
            try full.appendSlice(lines.items[i]);
        }

        return VError {
            path: try unsafe { allocator.dupe(u8, root_path) },
            message: try full.toOwnedSlice(),
        };
    }
}

export struct DetailUnionResolver {
    allocator: std.mem.Allocator,
    contexts: std.ArrayList(*DetailContext),

    pub static fn init(allocator: std.mem.Allocator): DetailUnionResolver {
        return DetailUnionResolver {
            allocator: allocator,
            contexts: std.ArrayList(*DetailContext).empty,
        };
    }

    pub fn deinit(*_) {
        for (c of _.contexts.items) {
            c.deinit();
            unsafe { _.allocator.destroy(c); }
        }
        _.contexts.deinit(_.allocator);
    }

    pub fn createContext(*_): !*DetailContext {
        let ctx = try unsafe { _.allocator.create(DetailContext) };
        ctx.* = DetailContext.init(_.allocator);
        try _.contexts.append(_.allocator, ctx);
        return ctx;
    }
}

/// Formats an ErrorDetail tree into indented message lines matching ts-interface-checker.
pub fn collectErrorLines(allocator: std.mem.Allocator, err: *const ErrorDetail, out: *std.ArrayList([]u8)): !void {
    let root_msg = try std.fmt.allocPrint(allocator, "{s} {s}", .{ err.path, err.message });
    errdefer { unsafe { allocator.free(root_msg); } }

    if (err.nested.items.len == 0) {
        try out.append(allocator, root_msg);
        return;
    }

    let nested_lines = std.ArrayList([]u8).empty;
    defer {
        for (ln of nested_lines.items) {
            unsafe { allocator.free(ln); }
        }
        nested_lines.deinit(allocator);
    }
    for (i of 0..err.nested.items.len) {
        try collectErrorLines(allocator, &err.nested.items[i], &nested_lines);
    }

    if (err.nested.items.len == 1 && nested_lines.items.len > 0) {
        const combined = try std.fmt.allocPrint(allocator, "{s}; {s}", .{ root_msg, nested_lines.items[0] });
        unsafe { allocator.free(root_msg); }
        try out.append(allocator, combined);
        for (j of 1..nested_lines.items.len) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, nested_lines.items[j]) });
        }
    } else {
        try out.append(allocator, root_msg);
        for (ln of nested_lines.items) {
            const indented = try std.fmt.allocPrint(allocator, "    {s}", .{ln});
            try out.append(allocator, indented);
        }
    }
}

/// Unified validation context dispatching to either fast NoopContext or full DetailContext.
export union(enum) CheckContext {
    noop: *NoopContext,
    detail: *DetailContext,

    pub fn fail(*_, rel_path: PathSegment, message: ([]const u8)?, score: i32): bool {
        return switch (_.*) {
            .noop => |n| n.fail(rel_path, message, score),
            .detail => |d| d.fail(rel_path, message, score),
        };
    }

    pub fn failed(): bool {
        return switch (_) {
            .noop => |n| n.failed(),
            .detail => |d| d.failed(),
        };
    }
}
