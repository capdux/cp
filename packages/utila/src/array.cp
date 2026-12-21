// Array utility helpers ported from utila/lib/array.js
const std = @import("std");
import { JsonValue } from "cap:json";
import { valueEquals } from "./common";

pub const CtxPtr = (*anyopaque)?;
pub const OptValue = JsonValue?;
pub const PluckCallback = *const fn (JsonValue, usize, CtxPtr) bool;
pub const InjectCallback = *const fn (OptValue, JsonValue, JsonValue, CtxPtr) bool;

pub fn simpleClone(alloc: std.mem.Allocator, a: []const JsonValue): !std.ArrayList(JsonValue) {
    let out: std.ArrayList(JsonValue) = .empty;
    try out.appendSlice(alloc, a);
    return out;
}

pub fn shallowEqual(a1: []const JsonValue, a2: []const JsonValue): bool {
    if (a1.len != a2.len) return false;
    for (i of 0..a1.len) {
        if (!valueEquals(a1[i], a2[i])) return false;
    }
    return true;
}

pub fn arrayEqual(a1: []const JsonValue, a2: []const JsonValue): bool {
    return shallowEqual(a1, a2);
}

pub fn pluck(list: *std.ArrayList(JsonValue), idx: usize) {
    if (list.items.len == 0 || idx >= list.items.len) return;
    let i = idx + 1;
    while (i < list.items.len) {
        list.items[i - 1] = list.items[i];
        i += 1;
    }
    list.items.len -= 1;
}

pub fn pluckItem(list: *std.ArrayList(JsonValue), item: JsonValue) {
    if (list.items.len == 0) return;
    let removed: usize = 0;
    for (i of 0..list.items.len) {
        if (valueEquals(list.items[i], item)) {
            removed += 1;
            continue;
        }
        if (removed != 0) {
            list.items[i - removed] = list.items[i];
        }
    }
    if (removed > 0) {
        list.items.len -= removed;
    }
}

pub fn pluckOneItem(list: *std.ArrayList(JsonValue), item: JsonValue) {
    if (list.items.len == 0) return;
    let reached = false;
    for (i of 0..list.items.len) {
        if (!reached) {
            if (valueEquals(list.items[i], item)) {
                reached = true;
                continue;
            }
        } else {
            list.items[i - 1] = list.items[i];
        }
    }
    if (reached) {
        list.items.len -= 1;
    }
}

pub fn pluckByCallback(list: *std.ArrayList(JsonValue), cb: *const fn (JsonValue, usize, CtxPtr) bool, ctx: CtxPtr) {
    if (list.items.len == 0) return;
    let removed: usize = 0;
    for (i of 0..list.items.len) {
        if (cb(list.items[i], i, ctx)) {
            removed += 1;
            continue;
        }
        if (removed != 0) {
            list.items[i - removed] = list.items[i];
        }
    }
    if (removed > 0) {
        list.items.len -= removed;
    }
}

pub fn pluckMultiple(alloc: std.mem.Allocator, list: *std.ArrayList(JsonValue), indexes: []const usize): !void {
    if (list.items.len == 0 || indexes.len == 0) return;
    let sorted = try unsafe { alloc.dupe(usize, indexes) };
    defer { unsafe { alloc.free(sorted); } }
    std.mem.sort(usize, sorted, {}, std.sort.asc(usize));
    let removed_so_far: usize = 0;
    for (idx of sorted) {
        if (idx >= removed_so_far) {
            pluck(list, idx - removed_so_far);
            removed_so_far += 1;
        }
    }
}

pub fn injectInIndex(alloc: std.mem.Allocator, list: *std.ArrayList(JsonValue), idx: usize, to_inject: JsonValue): !void {
    if (list.items.len == 0 || idx >= list.items.len) {
        try list.append(alloc, to_inject);
        return;
    }
    try list.insert(alloc, idx, to_inject);
}

pub fn injectByCallback(
    alloc: std.mem.Allocator,
    list: *std.ArrayList(JsonValue),
    to_inject: JsonValue,
    should_inject: *const fn (OptValue, JsonValue, JsonValue, CtxPtr) bool,
    ctx: CtxPtr,
): !void {
    if (list.items.len == 0) {
        try list.append(alloc, to_inject);
        return;
    }
    let val_a: JsonValue? = null;
    let val_b: JsonValue? = null;
    for (i of 0..list.items.len) {
        const cur = list.items[i];
        val_a = val_b;
        val_b = cur;
        if (should_inject(val_a, cur, to_inject, ctx)) {
            try list.insert(alloc, i, to_inject);
            return;
        }
    }
    try list.append(alloc, to_inject);
}
