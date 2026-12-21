// asn1.js/src/reporter.cp — Path-tracking error reporter for ASN.1 encoding and decoding
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct ReporterError {
    pub path: []u8,
    pub message: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.message); }
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        if (_.path.len > 0) {
            return try std.fmt.allocPrint(allocator, "{s} at: {s}", .{ _.message, _.path });
        }
        return try unsafe { allocator.dupe(u8, _.message) };
    }
}

pub struct Reporter {
    allocator: std.mem.Allocator,
    path_stack: std.ArrayList([]const u8),
    errors: std.ArrayList(ReporterError),
    pub partial: bool,

    pub static fn init(allocator: std.mem.Allocator, partial: bool): Reporter {
        return Reporter{
            allocator: allocator,
            path_stack: std.ArrayList([]const u8).empty,
            errors: std.ArrayList(ReporterError).empty,
            partial: partial,
        };
    }

    pub fn deinit(*_) {
        _.path_stack.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.errors.items.len) {
            _.errors.items[i].deinit(_.allocator);
            i += 1;
        }
        _.errors.deinit(_.allocator);
    }

    pub fn enterKey(*_, key: []const u8): !usize {
        const prev_len = _.path_stack.items.len;
        try _.path_stack.append(_.allocator, key);
        return prev_len;
    }

    pub fn leaveKey(*_, prev_len: usize) {
        if (prev_len <= _.path_stack.items.len) {
            _.path_stack.shrinkRetainingCapacity(prev_len);
        }
    }

    pub fn formatPath(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.path_stack.items.len) {
            if (i > 0) { try out.appendByte('.'); }
            try out.appendSlice(_.path_stack.items[i]);
            i += 1;
        }
        return try out.toOwnedSlice();
    }

    pub fn recordError(*_, msg: []const u8): !void {
        const p = try _.formatPath(_.allocator);
        errdefer { unsafe { _.allocator.free(p); } }
        const m = try unsafe { _.allocator.dupe(u8, msg) };
        errdefer { unsafe { _.allocator.free(m); } }
        try _.errors.append(_.allocator, ReporterError{ path: p, message: m });
    }

    pub fn hasErrors(): bool {
        return _.errors.items.len > 0;
    }

    pub fn errorCount(): usize {
        return _.errors.items.len;
    }

    pub fn getError(index: usize): ReporterError? {
        if (index >= _.errors.items.len) { return null; }
        return _.errors.items[index];
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.errors.items.len) {
            _.errors.items[i].deinit(_.allocator);
            i += 1;
        }
        _.errors.clearRetainingCapacity();
        _.path_stack.clearRetainingCapacity();
    }
}
