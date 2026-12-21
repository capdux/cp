// Source: npm/set-value@4.1.0 (https://github.com/jonschlinkert/set-value, MIT) | Upstream LOC: 169 -> CP LOC: 201 (118.9%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq, findByte, trim } from "cap:ascii";

pub const SetValueError = error{ UnsafeKey, OutOfMemory };
pub const PathSegment = union(enum) { key: string, index: usize };
pub type SplitFn = *const fn (allocator: std.mem.Allocator, input: string) SetValueError![]PathSegment;

pub struct Options {
    separator: u8 = '.';
    preservePaths: bool = true;
    merge: bool = false;
    split: SplitFn? = null;
}

pub fn isUnsafeKey(key: string): bool {
    return strEq(key, "__proto__") || strEq(key, "constructor") || strEq(key, "prototype");
}

pub fn validateKey(key: string): SetValueError!void {
    if (isUnsafeKey(key)) return SetValueError.UnsafeKey;
}

pub fn freeSegments(allocator: std.mem.Allocator, segments: []const PathSegment) {
    for (seg of segments) {
        if (seg == .key) unsafe { allocator.free(seg.key); }
    }
    unsafe { allocator.free(segments); }
}

fn pushPart(allocator: std.mem.Allocator, parts: *std.ArrayList(PathSegment), raw: string): SetValueError!void {
    const trimmed = trim(raw);
    if (trimmed.len > 0) {
        const parsed: usize? = std.fmt.parseInt(usize, trimmed, 10) catch null;
        if (idx := parsed) {
            try parts.append(allocator, PathSegment{ .index = idx });
            return;
        }
    }
    try parts.append(allocator, PathSegment{ .key = try unsafe { allocator.dupe(u8, raw) } });
}

pub fn splitString(allocator: std.mem.Allocator, input: string, options: Options): SetValueError![]PathSegment {
    const sep = options.separator;
    const preserve = if (sep == '/') false else options.preservePaths;
    if (preserve && findByte(input, '/', 0) != null) {
        let one = try unsafe { allocator.alloc(PathSegment, 1) };
        one[0] = PathSegment{ .key = try unsafe { allocator.dupe(u8, input) } };
        return one;
    }
    let parts = std.ArrayList(PathSegment).empty;
    errdefer {
        for (p of parts.items) { if (p == .key) unsafe { allocator.free(p.key); } }
        parts.deinit(allocator);
    }
    let part = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch == '\\' && i + 1 < input.len) {
            i += 1;
            try part.appendByte(input[i]);
            i += 1;
            continue;
        }
        if (ch == sep) {
            try pushPart(allocator, &parts, part.items);
            part.clearRetainingCapacity();
            i += 1;
            continue;
        }
        try part.appendByte(ch);
        i += 1;
    }
    if (part.items.len > 0) try pushPart(allocator, &parts, part.items);
    return parts.toOwnedSlice(allocator);
}

pub fn split(allocator: std.mem.Allocator, input: string, options: Options): SetValueError![]PathSegment {
    if (custom := options.split) return custom(allocator, input);
    return splitString(allocator, input, options);
}

pub struct SplitCache {
    allocator: std.mem.Allocator;
    entries: std.StringHashMap([]PathSegment);

    pub static fn init(allocator: std.mem.Allocator): SplitCache {
        return SplitCache{ allocator: allocator, entries: std.StringHashMap([]PathSegment).init(allocator) };
    }
    pub fn deinit(*_) {
        _.clear();
        _.entries.deinit();
    }
    pub fn clear(*_) {
        let it = _.entries.iterator();
        while (entry := it.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            freeSegments(_.allocator, entry.value_ptr.*);
        }
        _.entries.clearRetainingCapacity();
    }
    pub fn getOrSplit(*_, input: string, options: Options): SetValueError![]const PathSegment {
        let memo_key = try std.fmt.allocPrint(_.allocator, "{s};sep={c};preserve={};merge={}", .{
            input, options.separator, options.preservePaths, options.merge,
        });
        if (existing := _.entries.get(memo_key)) {
            unsafe { _.allocator.free(memo_key); }
            return existing;
        }
        const segs = try split(_.allocator, input, options);
        errdefer freeSegments(_.allocator, segs);
        try _.entries.put(memo_key, segs);
        return segs;
    }
}

fn ensureArraySlot(allocator: std.mem.Allocator, arr: *std.json.Array, idx: usize): SetValueError!*std.json.Value {
    while (arr.items.len <= idx) try arr.append(std.json.Value.null);
    return &arr.items[idx];
}

fn mergeObjects(allocator: std.mem.Allocator, dst: *std.json.ObjectMap, src: std.json.ObjectMap): SetValueError!void {
    let it = src.iterator();
    while (entry := it.next()) {
        try validateKey(entry.key_ptr.*);
        try dst.put(allocator, try unsafe { allocator.dupe(u8, entry.key_ptr.*) }, entry.value_ptr.*);
    }
}

fn assignProp(allocator: std.mem.Allocator, container: *std.json.Value, seg: PathSegment, value: std.json.Value?, options: Options): SetValueError!void {
    switch (seg) {
        .key => |k| {
            try validateKey(k);
            if (container.* != .object) return;
            if (value == null) { * = container.object.orderedRemove(k); return; }
            const v = value.?;
            if (options.merge && v == .object) {
                if (existing := container.object.getPtr(k)) {
                    if (existing.* == .object) { try mergeObjects(allocator, &existing.object, v.object); return; }
                }
            }
            try container.object.put(allocator, try unsafe { allocator.dupe(u8, k) }, v);
        },
        .index => |idx| {
            if (container.* == .array) {
                let slot = try ensureArraySlot(allocator, &container.array, idx);
                if (value == null) { slot.* = std.json.Value.null; return; }
                const v = value.?;
                if (options.merge && slot.* == .object && v == .object) try mergeObjects(allocator, &slot.object, v.object)
                else slot.* = v;
            } else if (container.* == .object) {
                const k = try std.fmt.allocPrint(allocator, "{d}", .{idx});
                if (value == null) { * = container.object.orderedRemove(k); unsafe { allocator.free(k); } return; }
                try container.object.put(allocator, k, value.?);
            }
        },
    }
}

fn stepInto(allocator: std.mem.Allocator, container: *std.json.Value, seg: PathSegment, next: PathSegment): SetValueError!*std.json.Value {
    let slot: *std.json.Value = undefined;
    switch (seg) {
        .key => |k| {
            try validateKey(k);
            const gop = try container.object.getOrPut(allocator, try unsafe { allocator.dupe(u8, k) });
            if (!gop.found_existing) gop.value_ptr.* = std.json.Value.null;
            slot = gop.value_ptr;
        },
        .index => |idx| {
            if (container.* == .array) {
                slot = try ensureArraySlot(allocator, &container.array, idx);
            } else {
                const k = try std.fmt.allocPrint(allocator, "{d}", .{idx});
                const gop = try container.object.getOrPut(allocator, k);
                if (!gop.found_existing) gop.value_ptr.* = std.json.Value.null;
                slot = gop.value_ptr;
            }
        },
    }
    if (next == .index && slot.* != .array) slot.* = std.json.Value{ .array = std.json.Array.init(allocator) };
    else if (next == .key && slot.* != .object) slot.* = std.json.Value{ .object = std.json.ObjectMap.empty };
    return slot;
}

pub fn setValueKeys(allocator: std.mem.Allocator, target: *std.json.Value, keys: []const PathSegment, value: std.json.Value?, options: Options): SetValueError!void {
    if (keys.len == 0 || (target.* != .object && target.* != .array)) return;
    let cur = target;
    for (i of 0..keys.len) {
        if (i + 1 == keys.len) { try assignProp(allocator, cur, keys[i], value, options); break; }
        cur = try stepInto(allocator, cur, keys[i], keys[i + 1]);
    }
}

pub fn setValue(allocator: std.mem.Allocator, target: *std.json.Value, path: string, value: std.json.Value?, options: Options): SetValueError!void {
    if (path.len == 0 || (target.* != .object && target.* != .array)) return;
    const keys = try split(allocator, path, options);
    defer freeSegments(allocator, keys);
    try setValueKeys(allocator, target, keys, value, options);
}
