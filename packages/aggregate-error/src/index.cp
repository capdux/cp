// Source: npm/aggregate-error@5.1.0 (https://github.com/sindresorhus/aggregate-error, MIT) | Upstream LOC: 47 -> CP LOC: 54 (114.9%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { indentString } from "indent-string";
import { cleanStack } from "clean-stack";

pub struct ErrorItem { pub name: []const u8 = "Error", pub message: []const u8 = "", pub stack: []const u8 = "" }

pub fn cleanInternalStack(alloc: std.mem.Allocator, stack: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let it = std.mem.splitScalar(u8, stack, '\n');
    let first = true;
    while (line := it.next()) {
        const trimmed = std.mem.trimStart(u8, line, " \t");
        if (std.mem.startsWith(u8, trimmed, "at ") && std.mem.indexOf(u8, trimmed, "aggregate-error/index.js:") != null) continue;
        if (!first) try out.appendByte('\n');
        try out.appendSlice(line);
        first = false;
    }
    return try out.toOwnedSlice();
}

pub struct AggregateError {
    pub name: []const u8 = "AggregateError",
    pub message: []u8,
    pub items: []ErrorItem,
    pub alloc: std.mem.Allocator,
    pub static fn init(alloc: std.mem.Allocator, input: []const ErrorItem): !AggregateError {
        let joined = OwnedBytes.init(alloc);
        let scratch: [4096]u8 = undefined;
        for (i of 0..input.len) {
            if (i > 0) try joined.appendByte('\n');
            if (input[i].stack.len > 0) {
                const n = cleanStack(input[i].stack, scratch[0..]);
                const f = try cleanInternalStack(alloc, scratch[0..n]);
                defer { unsafe { alloc.free(f); } }
                try joined.appendSlice(f);
            } else {
                try joined.appendSlice(input[i].name);
                if (input[i].message.len > 0) { try joined.appendSlice(": "); try joined.appendSlice(input[i].message); }
            }
        }
        const ind_buf = try unsafe { alloc.alloc(u8, joined.items.len * 5 + 64) };
        defer { unsafe { alloc.free(ind_buf); } }
        const ind_len = indentString(joined.items, 4, ind_buf);
        let msg = try unsafe { alloc.alloc(u8, 1 + ind_len) };
        msg[0] = '\n';
        @memcpy(msg[1..], ind_buf[0..ind_len]);
        return AggregateError { message: msg, items: try unsafe { alloc.dupe(ErrorItem, input) }, alloc: alloc };
    }
    pub fn errors(): []const ErrorItem { return _.items; }
    pub fn deinit(*_) { unsafe { _.alloc.free(_.message); } unsafe { _.alloc.free(_.items); } }
}
