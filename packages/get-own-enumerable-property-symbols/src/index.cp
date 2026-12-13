// Source: npm/get-own-enumerable-property-symbols@4.0.0 (https://github.com/mightyiam/get-own-enumerable-property-symbols, ISC) | Upstream LOC: 6 -> CP LOC: 6 (100.0%)
const std = @import("std");
pub struct SymbolProperty { pub id: u64, pub description: []const u8, pub enumerable: bool }
pub fn getOwnEnumerablePropertySymbols(allocator: std.mem.Allocator, props: []const SymbolProperty): ![]SymbolProperty {
    let out: std.ArrayList(SymbolProperty) = .empty; for (p of props) { if (p.enumerable) try out.append(allocator, p); } return try out.toOwnedSlice(allocator);
}
