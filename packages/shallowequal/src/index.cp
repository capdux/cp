// Source: npm/shallowequal@1.1.0 (https://github.com/dashed/shallowequal, MIT) | Upstream LOC: 46 -> CP LOC: 52 (113.0%)
const std = @import("std");

pub type CompareFn = *const fn (std.json.Value, std.json.Value, ([]const u8)?, (*anyopaque)?) -> bool?;

fn strictEqual(a: std.json.Value, b: std.json.Value) -> bool {
    return match (a) {
        .null => b == .null,
        .bool => |va| b == .bool and va == b.bool,
        .integer => |va| match (b) {
            .integer => |vb| va == vb,
            .float => |vb| @as(f64, @floatFromInt(va)) == vb,
            else => false,
        },
        .float => |va| match (b) {
            .float => |vb| va == vb,
            .integer => |vb| va == @as(f64, @floatFromInt(vb)),
            else => false,
        },
        .number_string => |va| b == .number_string and std.mem.eql(u8, va, b.number_string),
        .string => |va| b == .string and std.mem.eql(u8, va, b.string),
        .array => |va| b == .array and va.items.ptr == b.array.items.ptr and va.items.len == b.array.items.len,
        .object => |va| b == .object and va.entries.items.ptr == b.object.entries.items.ptr and va.count() == b.object.count(),
    };
}

pub fn shallowEqual(objA: std.json.Value, objB: std.json.Value, compare: CompareFn?, compareContext: (*anyopaque)?) -> bool {
    if (cmp := compare) {
        if (ret := cmp(objA, objB, null, compareContext)) {
            return ret;
        }
    }
    if (strictEqual(objA, objB)) return true;
    if (objA != .object or objB != .object) return false;
    const mapA = objA.object;
    const mapB = objB.object;
    if (mapA.count() != mapB.count()) return false;
    let it = mapA.iterator();
    while (entry := it.next()) {
        const key = entry.key_ptr.*;
        const valueA = entry.value_ptr.*;
        const valueB = mapB.get(key) orelse return false;
        if (cmp := compare) {
            if (ret := cmp(valueA, valueB, key, compareContext)) {
                if (!ret) return false;
                continue;
            }
        }
        if (!strictEqual(valueA, valueB)) return false;
    }
    return true;
}
