// Source: npm/stable-hash-x@0.2.0 (https://github.com/un-ts/stable-hash-x, MIT) | Upstream LOC: 43 -> CP LOC: 45 (104.7%)
const std = @import("std");
import { JSON, JsonValue, JsonField } from "cap:json";

fn fieldKeyDesc(_: void, a: JsonField, b: JsonField): bool {
    return std.mem.order(u8, a.key, b.key) == .gt;
}

fn writeHash(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: JsonValue): !void {
    switch (val.tag) {
        .Array => {
            try out.append(alloc, '@');
            for (item of val.arr_val) {
                try writeHash(alloc, out, item);
                try out.append(alloc, ',');
            }
        },
        .Object => {
            try out.append(alloc, '#');
            let fields = try unsafe { alloc.dupe(JsonField, val.obj_val) };
            defer { unsafe { alloc.free(fields); } }
            std.mem.sort(JsonField, fields, {}, fieldKeyDesc);
            for (field of fields) {
                try out.appendSlice(alloc, field.key);
                try out.append(alloc, ':');
                try writeHash(alloc, out, field.value);
                if (field.value.tag != .Array and field.value.tag != .Object) {
                    try out.append(alloc, ',');
                }
            }
        },
        else => {
            const prim = try JSON.stringifyValue(alloc, val);
            defer { unsafe { alloc.free(prim); } }
            try out.appendSlice(alloc, prim);
        },
    }
}

pub fn stableHash(alloc: std.mem.Allocator, val: JsonValue): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeHash(alloc, &out, val);
    return out.toOwnedSlice(alloc);
}
pub fn hash(alloc: std.mem.Allocator, val: JsonValue): ![]u8 { return stableHash(alloc, val); }
pub fn stableHashJson(alloc: std.mem.Allocator, src: []const u8): ![]u8 { const val = try JSON.parse(alloc, src); defer val.deinit(alloc); return stableHash(alloc, val); }
