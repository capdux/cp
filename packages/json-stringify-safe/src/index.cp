// Source: npm/json-stringify-safe@5.0.1 (https://github.com/isaacs/json-stringify-safe, ISC) | Upstream LOC: 27 -> CP LOC: 32 (118.5%)
const std = @import("std");
pub const CycleFn = *const fn (std.mem.Allocator, *const anyopaque, []const u8, *const anyopaque) std.mem.Allocator.Error![]u8;

pub struct Serializer {
    pub stack: std.ArrayList(*const anyopaque) = .empty,
    pub keys: std.ArrayList([]const u8) = .empty,
    pub cycle_replacer: CycleFn? = null,
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.stack.deinit(alloc); _.keys.deinit(alloc); }
    pub fn next(*_, alloc: std.mem.Allocator, owner: *const anyopaque, key: []const u8, val: *const anyopaque): (([]u8)?)! {
        if (_.stack.items.len > 0) {
            if (pos := std.mem.indexOfScalar(*const anyopaque, _.stack.items, owner)) {
                _.stack.shrinkRetainingCapacity(pos + 1);
                _.keys.shrinkRetainingCapacity(pos);
            } else try _.stack.append(alloc, owner);
            try _.keys.append(alloc, key);
            if (idx := std.mem.indexOfScalar(*const anyopaque, _.stack.items, val)) {
                if (cb := _.cycle_replacer) return try cb(alloc, owner, key, val);
                if (idx == 0) return try unsafe { alloc.dupe(u8, "[Circular ~]") };
                const path = try std.mem.join(alloc, ".", _.keys.items[0..idx]);
                defer { unsafe { alloc.free(path); } }
                return try std.fmt.allocPrint(alloc, "[Circular ~.{s}]", .{path});
            }
        } else try _.stack.append(alloc, val);
        return null;
    }
}

pub fn getSerialize(cycle_replacer: CycleFn?): Serializer { return Serializer{ .cycle_replacer = cycle_replacer }; }
pub fn stringify(alloc: std.mem.Allocator, val: std.json.Value, ws: @FieldType(std.json.Stringify.Options, "whitespace")): ([]u8)! {
    return std.json.Stringify.valueAlloc(alloc, val, .{ .whitespace = ws });
}
