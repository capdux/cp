// metro-cache/src/stableHash.cp — Deterministic canonical JSON + MD5 hashing
const std = @import("std");
import { md5Raw } from "cap:crypto";

const HEX_CHARS = "0123456789abcdef";

pub fn bytesToHex(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, bytes.len * 2) };
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        out[i * 2] = HEX_CHARS[(b >> 4) & 0x0f];
        out[i * 2 + 1] = HEX_CHARS[b & 0x0f];
        i += 1;
    }
    return out;
}

pub fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn hexToBytes(allocator: std.mem.Allocator, hex: []const u8): ![]u8 {
    if ((hex.len % 2) != 0) return error.InvalidHex;
    let out = try unsafe { allocator.alloc(u8, hex.len / 2) };
    errdefer { unsafe { allocator.free(out); } }
    let i: usize = 0;
    while (i < out.len) {
        const hi = hexNibble(hex[i * 2]) orelse return error.InvalidHex;
        const lo = hexNibble(hex[i * 2 + 1]) orelse return error.InvalidHex;
        out[i] = (hi << 4) | lo;
        i += 1;
    }
    return out;
}

fn lessThanStrings(_: void, a: []const u8, b: []const u8): bool {
    return std.mem.order(u8, a, b) == .lt;
}

fn writeJsonString(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (ch of s) {
        if (ch == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (ch == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else if (ch < 0x20) {
            let esc: [6]u8 = undefined;
            const es = try std.fmt.bufPrint(&esc, "\\u{x:0>4}", .{ch});
            try out.appendSlice(allocator, es);
        } else {
            try out.append(allocator, ch);
        }
    }
    try out.append(allocator, '"');
}

fn writeCanonicalValue(allocator: std.mem.Allocator, out: *std.ArrayList(u8), val: std.json.Value): !void {
    switch (val) {
        .null => try out.appendSlice(allocator, "null"),
        .bool => |b| try out.appendSlice(allocator, if (b) "true" else "false"),
        .integer => |n| {
            let buf: [32]u8 = undefined;
            const s = try std.fmt.bufPrint(&buf, "{d}", .{n});
            try out.appendSlice(allocator, s);
        },
        .float => |f| {
            let buf: [64]u8 = undefined;
            const s = try std.fmt.bufPrint(&buf, "{d}", .{f});
            try out.appendSlice(allocator, s);
        },
        .number_string => |ns| try out.appendSlice(allocator, ns),
        .string => |s| try writeJsonString(allocator, out, s),
        .array => |arr| {
            try out.append(allocator, '[');
            let idx: usize = 0;
            while (idx < arr.items.len) {
                if (idx > 0) try out.append(allocator, ',');
                try writeCanonicalValue(allocator, out, arr.items[idx]);
                idx += 1;
            }
            try out.append(allocator, ']');
        },
        .object => |obj| {
            try out.append(allocator, '{');
            let keys: std.ArrayList([]const u8) = .empty;
            defer keys.deinit(allocator);
            let it = obj.iterator();
            while (entry := it.next()) {
                try keys.append(allocator, entry.key_ptr.*);
            }
            std.mem.sort([]const u8, keys.items, {}, lessThanStrings);
            let idx: usize = 0;
            while (idx < keys.items.len) {
                if (idx > 0) try out.append(allocator, ',');
                const k = keys.items[idx];
                try writeJsonString(allocator, out, k);
                try out.append(allocator, ':');
                try writeCanonicalValue(allocator, out, obj.get(k).?);
                idx += 1;
            }
            try out.append(allocator, '}');
        },
    }
}

pub fn canonicalizeJson(allocator: std.mem.Allocator, json_text: []const u8): ![]u8 {
    let parsed = try std.json.parseFromSlice(std.json.Value, allocator, json_text, .{});
    defer parsed.deinit();
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try writeCanonicalValue(allocator, &out, parsed.value);
    return try out.toOwnedSlice(allocator);
}

pub fn stableHash(allocator: std.mem.Allocator, json_text: []const u8): ![16]u8 {
    const canon = try canonicalizeJson(allocator, json_text);
    defer { unsafe { allocator.free(canon); } }
    let digest: [16]u8 = undefined;
    md5Raw(&digest, canon);
    return digest;
}

pub fn stableHashHex(allocator: std.mem.Allocator, json_text: []const u8): ![]u8 {
    const digest = try stableHash(allocator, json_text);
    return try bytesToHex(allocator, &digest);
}

pub fn stableHashRaw(data: []const u8): [16]u8 {
    let digest: [16]u8 = undefined;
    md5Raw(&digest, data);
    return digest;
}
