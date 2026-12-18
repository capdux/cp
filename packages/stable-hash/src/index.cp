// Source: npm/stable-hash@0.0.6 (https://github.com/shuding/stable-hash, MIT) | Upstream LOC: 35 -> CP LOC: 40 (114.3%)
const std = @import("std");

fn keyLt(_: void, a: []const u8, b: []const u8) -> bool { return std.mem.order(u8, a, b) == std.math.Order.lt; }

fn writeHash(a: std.mem.Allocator, out: *std.ArrayList(u8), val: std.json.Value) -> !void {
    switch (val) {
        std.json.Value.null => try out.appendSlice(a, "null"),
        std.json.Value.bool => |b| try out.appendSlice(a, if (b) "true" else "false"),
        std.json.Value.integer => |n| {
            let tmp: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&tmp, "{d}", .{n}) catch unreachable;
            try out.appendSlice(a, s);
        },
        std.json.Value.float => |f| {
            if (std.math.isNan(f)) { try out.appendSlice(a, "NaN"); }
            else if (std.math.isPositiveInf(f)) { try out.appendSlice(a, "Infinity"); }
            else if (std.math.isNegativeInf(f)) { try out.appendSlice(a, "-Infinity"); }
            else {
                let tmp: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&tmp, "{d}", .{if (f == 0.0) 0.0 else f}) catch unreachable;
                try out.appendSlice(a, s);
            }
        },
        std.json.Value.number_string => |s| try out.appendSlice(a, s),
        std.json.Value.string => |s| { const enc = try std.json.Stringify.valueAlloc(a, s, .{}); defer a.free(enc); try out.appendSlice(a, enc); },
        std.json.Value.array => |arr| {
            try out.append(a, '@');
            for (item of arr.items) { try writeHash(a, out, item); try out.append(a, ','); }
        },
        std.json.Value.object => |obj| {
            const keys = try a.dupe([]const u8, obj.keys());
            defer a.free(keys);
            std.mem.sort([]const u8, keys, {}, keyLt);
            try out.append(a, '#');
            let i = keys.len;
            while (i > 0) {
                i -= 1;
                try out.appendSlice(a, keys[i]); try out.append(a, ':');
                const v = obj.get(keys[i]).?;
                try writeHash(a, out, v);
                if (v != .array and v != .object) try out.append(a, ',');
            }
        },
    }
}

pub fn stableHash(a: std.mem.Allocator, val: std.json.Value) -> ![]u8 {
    let out = std.ArrayList(u8).empty; errdefer out.deinit(a); try writeHash(a, &out, val); return try out.toOwnedSlice(a);
}
