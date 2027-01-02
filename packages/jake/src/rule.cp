import { JakeError } from "./logger.cp";
import { TaskActionFn } from "./task.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub fn stringEndWith(s: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, s, suffix);
}

pub fn stringReplaceSuffix(allocator: std.mem.Allocator, s: []const u8, old_suffix: []const u8, new_suffix: []const u8): ![]u8 {
    if (!stringEndWith(s, old_suffix)) return try unsafe { allocator.dupe(u8, s) };
    const stem = s[0 .. s.len - old_suffix.len];
    return try std.fmt.allocPrint(allocator, "{s}{s}", .{ stem, new_suffix });
}

pub struct Rule {
    pub pattern: []u8 = "",
    pub source_pattern: []u8 = "",
    pub ns_path: []u8 = "",
    pub prereqs: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub action: TaskActionFn? = null,
    pub description: []u8 = "",

    pub static fn init(
        allocator: std.mem.Allocator,
        pattern: []const u8,
        source_pattern: []const u8,
        ns_path: []const u8,
        prereqs: []const []const u8,
        action: TaskActionFn?,
        description: []const u8,
    ): !Rule {
        const pdup = try unsafe { allocator.dupe(u8, pattern) };
        errdefer { unsafe { allocator.free(pdup); } }
        const sdup = try unsafe { allocator.dupe(u8, source_pattern) };
        errdefer { unsafe { allocator.free(sdup); } }
        const nsdup = if (ns_path.len > 0) try unsafe { allocator.dupe(u8, ns_path) } else try unsafe { allocator.alloc(u8, 0) };
        errdefer if (nsdup.len > 0) unsafe { allocator.free(nsdup); }
        const ddup = if (description.len > 0) try unsafe { allocator.dupe(u8, description) } else try unsafe { allocator.alloc(u8, 0) };
        errdefer if (ddup.len > 0) unsafe { allocator.free(ddup); }
        let plist = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (p of plist.items) unsafe { allocator.free(p); }
            plist.deinit();
        }
        for (p of prereqs) {
            try plist.push(try unsafe { allocator.dupe(u8, p) });
        }
        return Rule{
            pattern: pdup,
            source_pattern: sdup,
            ns_path: nsdup,
            prereqs: plist,
            action: action,
            description: ddup,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.pattern.len > 0) unsafe { allocator.free(_.pattern); }
        if (_.source_pattern.len > 0) unsafe { allocator.free(_.source_pattern); }
        if (_.ns_path.len > 0) unsafe { allocator.free(_.ns_path); }
        if (_.description.len > 0) unsafe { allocator.free(_.description); }
        for (p of _.prereqs.items) unsafe { allocator.free(p); }
        _.prereqs.deinit();
    }

    /// Check if `target_name` matches this rule's pattern (suffix `.o` or wildcard `%.o`).
    pub fn matches(target_name: []const u8): bool {
        if (_.pattern.len == 0) return false;
        if (_.pattern[0] == '%' && _.pattern.len > 1) {
            return stringEndWith(target_name, _.pattern[1..]);
        }
        return stringEndWith(target_name, _.pattern);
    }

    /// Derive the source filename for `target_name` (e.g. `foo.o` with `.o` -> `.c` yields `foo.c`).
    pub fn getSource(allocator: std.mem.Allocator, target_name: []const u8): ![]u8 {
        const pat_suf = if (_.pattern.len > 0 && _.pattern[0] == '%') _.pattern[1..] else _.pattern;
        const src_suf = if (_.source_pattern.len > 0 && _.source_pattern[0] == '%') _.source_pattern[1..] else _.source_pattern;
        return try stringReplaceSuffix(allocator, target_name, pat_suf, src_suf);
    }
}
