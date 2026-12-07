// Source: npm/dlv@1.1.3 (https://github.com/developit/dlv, MIT) | Upstream LOC: 7 -> CP LOC: 8 (114.3%)
const std = @import("std");
fn step(cur: std.json.Value?, seg: string): std.json.Value? {
    if (cur == null) return null;
    return switch (cur.?) { std.json.Value.object => |m| m.get(seg), std.json.Value.array => |a| if (i := std.fmt.parseInt(usize, seg, 10) catch null) (if (i < a.items.len) a.items[i] else null) else null, else => null };
}
pub fn dlv(obj: std.json.Value?, key: string, def: std.json.Value?): std.json.Value? { let cur = obj; let it = std.mem.splitScalar(u8, key, '.'); while (seg := it.next()) { cur = step(cur, seg); } return cur ?? def; }
pub fn dlvPath(obj: std.json.Value?, path: []const string, def: std.json.Value?): std.json.Value? { let cur = obj; for (seg of path) { cur = step(cur, seg); } return cur ?? def; }
