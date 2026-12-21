// Source: npm/proto-list@1.2.4 (https://github.com/isaacs/proto-list, ISC) | Upstream LOC: 88 -> CP LOC: 105 (119.3%)
const std = @import("std");

pub type Layer = std.StringHashMapUnmanaged(string);
pub fn emptyLayer(): Layer { return .empty; }

fn collectKeys(allocator: std.mem.Allocator, layer: Layer, seen: *std.StringHashMapUnmanaged(void), out: *std.ArrayList([]const u8)): !void {
    let it = layer.keyIterator();
    while (k := it.next()) {
        if (!seen.contains(k.*)) {
            try seen.put(allocator, k.*, {});
            try out.append(allocator, k.*);
        }
    }
}

/// Ordered list of key-value layers with prototype-chain fallback lookup (`list[0] -> ... -> root`).
pub struct ProtoList {
    pub allocator: std.mem.Allocator,
    pub list: std.ArrayList(Layer),
    pub root: Layer?,

    pub static fn init(allocator: std.mem.Allocator): ProtoList {
        return ProtoList { allocator: allocator, list: .empty, root: null };
    }

    pub fn deinit(*_) {
        for (i of 0.._.list.items.len) _.list.items[i].deinit(_.allocator);
        _.list.deinit(_.allocator);
        if (_.root != null) _.root.?.deinit(_.allocator);
    }

    pub fn length(): usize { return _.list.items.len; }
    pub fn store(*_): (*Layer)? { return if (_.list.items.len > 0) &_.list.items[0] else null; }
    pub fn pop(*_): Layer? { return _.list.pop(); }

    pub fn setRoot(*_, layer: Layer?) {
        if (_.root != null) _.root.?.deinit(_.allocator);
        _.root = layer;
    }

    pub fn push(*_, obj: Layer): !usize {
        try _.list.append(_.allocator, obj);
        return _.list.items.len;
    }

    pub fn unshift(*_, obj: Layer): !usize {
        try _.list.insert(_.allocator, 0, obj);
        return _.list.items.len;
    }

    pub fn shift(*_): Layer? {
        return if (_.list.items.len == 0) null else _.list.orderedRemove(0);
    }

    pub fn get(key: string): string? {
        for (i of 0.._.list.items.len) {
            if (v := _.list.items[i].get(key)) return v;
        }
        return if (r := _.root) r.get(key) else null;
    }

    pub fn set(*_, key: string, val: string, save: bool): !void {
        if (_.list.items.len == 0) * = try _.push(emptyLayer());
        if (save && _.list.items[0].contains(key)) * = try _.push(emptyLayer());
        try _.list.items[0].put(_.allocator, key, val);
    }

    pub fn keys(allocator: std.mem.Allocator): ![][]const u8 {
        let seen: std.StringHashMapUnmanaged(void) = .empty;
        defer seen.deinit(allocator);
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        for (i of 0.._.list.items.len) try collectKeys(allocator, _.list.items[i], &seen, &out);
        if (r := _.root) try collectKeys(allocator, r, &seen, &out);
        return out.toOwnedSlice(allocator);
    }

    pub fn snapshot(allocator: std.mem.Allocator): !Layer {
        let out: Layer = .empty;
        errdefer out.deinit(allocator);
        const ks = try _.keys(allocator);
        defer { unsafe { allocator.free(ks); } }
        for (i of 0..ks.len) {
            if (v := _.get(ks[i])) try out.put(allocator, ks[i], v);
        }
        return out;
    }

    pub fn slice(start: usize, end: usize): []const Layer {
        const s = @min(start, _.list.items.len);
        const e = @min(end, _.list.items.len);
        return if (s >= e) _.list.items[0..0] else _.list.items[s..e];
    }

    pub fn splice(*_, allocator: std.mem.Allocator, start: usize, delete_count: usize, items: []const Layer): ![]Layer {
        const s = @min(start, _.list.items.len);
        const del = @min(delete_count, _.list.items.len - s);
        let removed: std.ArrayList(Layer) = .empty;
        errdefer removed.deinit(allocator);
        for (k of 0..del) { * = k; try removed.append(allocator, _.list.orderedRemove(s)); }
        for (i of 0..items.len) try _.list.insert(_.allocator, s + i, items[i]);
        return removed.toOwnedSlice(allocator);
    }
}
