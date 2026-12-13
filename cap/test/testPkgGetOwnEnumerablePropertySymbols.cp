// Unit tests for packages/get-own-enumerable-property-symbols (npm/get-own-enumerable-property-symbols@4.0.0)
const std = @import("std");
import { SymbolProperty, getOwnEnumerablePropertySymbols } from "../../packages/get-own-enumerable-property-symbols/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    let props: [3]SymbolProperty = std.mem.zeroes([3]SymbolProperty);
    props[0] = SymbolProperty{ id: 1, description: "a", enumerable: true };
    props[1] = SymbolProperty{ id: 2, description: "b", enumerable: false };
    props[2] = SymbolProperty{ id: 3, description: "c", enumerable: true };
    const out = try getOwnEnumerablePropertySymbols(allocator, &props);
    defer allocator.free(out);
    try std.testing.expectEqual(@as(usize, 2), out.len);
    try std.testing.expectEqual(@as(u64, 1), out[0].id);
    try std.testing.expectEqual(@as(u64, 3), out[1].id);
    std.debug.print("testPkgGetOwnEnumerablePropertySymbols: PASS\n", .{});
}
