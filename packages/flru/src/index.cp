// Source: npm/flru@1.0.2 (https://github.com/lukeed/flru, MIT) | Upstream LOC: 43 -> CP LOC: 47 (109.3%)
const std = @import("std");

pub fn Flru(comptime V: type): type {
    return struct {
        const Self = @This();
        alloc: std.mem.Allocator,
        limit: usize,
        num: usize,
        curr: std.StringHashMap(V),
        prev: std.StringHashMap(V),

        pub fn init(alloc: std.mem.Allocator, max: usize): Self {
            return .{ .alloc = alloc, .limit = if (max > 0) max else 1, .num = 0, .curr = std.StringHashMap(V).init(alloc), .prev = std.StringHashMap(V).init(alloc) };
        }
        pub fn deinit(*_) { _.curr.deinit(); _.prev.deinit(); }
        pub fn clear(*_) {
            _.num = 0;
            _.curr.clearRetainingCapacity();
            _.prev.clearRetainingCapacity();
        }
        pub fn has(key: []const u8): bool {
            return _.curr.contains(key) || _.prev.contains(key);
        }
        pub fn get(*_, key: []const u8): V? {
            if (val := _.curr.get(key)) return val;
            if (val := _.prev.get(key)) {
                _.keep(key, val) catch return val;
                return val;
            }
            return null;
        }
        pub fn set(*_, key: []const u8, value: V): !void {
            if (_.curr.contains(key)) { try _.curr.put(key, value); } else { try _.keep(key, value); }
        }
        fn keep(*_, key: []const u8, value: V): !void {
            _.num += 1;
            if (_.num > _.limit) {
                _.prev.deinit();
                _.prev = _.curr;
                _.curr = std.StringHashMap(V).init(_.alloc);
                _.num = 1;
            }
            try _.curr.put(key, value);
        }
    };
}
