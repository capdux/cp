// Source: npm/classcat@5.0.5 (https://github.com/jorgebucaran/classcat, MIT) | Upstream LOC: 19 -> CP LOC: 22 (115.8%)
const std = @import("std");
pub struct ClassEntry { pub key: []const u8, pub enabled: bool }
pub union(enum) ClassValue { none, str: []const u8, integer: i64, float: f64, array: []const ClassValue, object: []const ClassEntry }
fn append(a: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    if (s.len == 0) return;
    if (out.items.len > 0) try out.append(a, ' ');
    try out.appendSlice(a, s);
}
fn walk(a: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), names: ClassValue): std.mem.Allocator.Error!void {
    switch (names) {
        .none => {},
        .str => |s| try append(a, out, s),
        .integer => |n| { const s = try std.fmt.allocPrint(a, "{d}", .{n}); defer a.free(s); try append(a, out, s); },
        .float => |f| { const s = try std.fmt.allocPrint(a, "{d}", .{f}); defer a.free(s); try append(a, out, s); },
        .array => |xs| { let i: usize = 0; while (i < xs.len) { try walk(a, out, xs[i]); i += 1; } },
        .object => |es| { let i: usize = 0; while (i < es.len) { if (es[i].enabled) try append(a, out, es[i].key); i += 1; } },
    }
}
pub fn cc(a: std.mem.Allocator, names: ClassValue): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty; errdefer out.deinit(a); try walk(a, &out, names); return out.toOwnedSlice(a);
}
