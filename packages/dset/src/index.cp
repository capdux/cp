// Source: npm/dset@3.1.4 (https://github.com/lukeed/dset, MIT) | Upstream LOC: 35 -> CP LOC: 42 (120.0%)
const std = @import("std");
fn isUnsafeKey(k: []const u8): bool { return std.mem.eql(u8, k, "__proto__") || std.mem.eql(u8, k, "constructor") || std.mem.eql(u8, k, "prototype"); }
fn parseIndex(k: []const u8): usize? {
    if (k.len == 0) return null;
    for (c of k) { if (c < '0' || c > '9') return null; }
    return std.fmt.parseInt(usize, k, 10) catch null;
}
pub fn dsetParts(alloc: std.mem.Allocator, obj: *std.json.Value, keys: []const []const u8, val: std.json.Value): !void {
    if (keys.len == 0) return;
    let cur: *std.json.Value = obj;
    let i: usize = 0;
    while (i + 1 < keys.len) : (i += 1) {
        const k = keys[i];
        if (isUnsafeKey(k)) return;
        const next_is_idx = parseIndex(keys[i + 1]) != null;
        if (cur.* != .object) cur.* = std.json.Value { .object = std.json.ObjectMap.init(alloc) };
        const gop = try cur.object.getOrPut(k);
        if (!gop.found_existing || (gop.value_ptr.* != .object && gop.value_ptr.* != .array)) {
            gop.value_ptr.* = if (next_is_idx) std.json.Value { .array = std.json.Array.init(alloc) } else std.json.Value { .object = std.json.ObjectMap.init(alloc) };
        }
        cur = gop.value_ptr;
    }
    const last = keys[keys.len - 1];
    if (isUnsafeKey(last)) return;
    if (cur.* == .array) {
        if (idx := parseIndex(last)) {
            while (cur.array.items.len <= idx) try cur.array.append(.null);
            cur.array.items[idx] = val;
            return;
        }
    }
    if (cur.* != .object) cur.* = std.json.Value { .object = std.json.ObjectMap.init(alloc) };
    try cur.object.put(last, val);
}
pub fn dset(alloc: std.mem.Allocator, obj: *std.json.Value, path: []const u8, val: std.json.Value): !void {
    let parts: std.ArrayListUnmanaged([]const u8) = .empty;
    defer parts.deinit(alloc);
    let it = std.mem.splitScalar(u8, path, '.');
    while (seg := it.next()) try parts.append(alloc, seg);
    try dsetParts(alloc, obj, parts.items, val);
}