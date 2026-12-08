import { eqIgnoreCase } from "cap:ascii";
import { DomNode, KvEntry } from "./dom.cp";
const std = @import("std");

pub fn camelize(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let cap_next = false;
    for (c in input) {
        if (c == '-') {
            cap_next = true;
        } else if (cap_next) {
            try out.append(allocator, std.ascii.toUpper(c));
            cap_next = false;
        } else {
            try out.append(allocator, c);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn camelizeStyleName(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let s = input;
    if (std.mem.startsWith(u8, s, "-ms-")) {
        // Strip leading '-' so -ms-transform -> msTransform
        s = s[1..];
    }
    return try camelize(allocator, s);
}

pub fn hyphenate(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    for (c in input) {
        if (std.ascii.isUpper(c)) {
            try out.append(allocator, '-');
            try out.append(allocator, std.ascii.toLower(c));
        } else {
            try out.append(allocator, c);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn hyphenateStyleName(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const raw = try hyphenate(allocator, input);
    if (std.mem.startsWith(u8, raw, "ms-")) {
        const prefixed = try std.fmt.allocPrint(allocator, "-{s}", .{raw});
        allocator.free(raw);
        return prefixed;
    }
    return raw;
}

pub fn isTransform(prop: []const u8): bool {
    const transforms: [21][]const u8 = [
        "translate", "translateY", "translateX", "translateZ", "translate3d",
        "rotate", "rotateY", "rotateX", "rotateZ", "rotate3d",
        "scale", "scaleY", "scaleX", "scaleZ", "scale3d",
        "skew", "skewY", "skewX", "matrix", "matrix3d", "perspective",
    ];
    for (t in transforms) {
        if (std.mem.eql(u8, prop, t)) return true;
    }
    return false;
}

pub fn getStyle(node: *const DomNode, prop: []const u8): []const u8 {
    for (s in node.styles.items) {
        if (eqIgnoreCase(s.key, prop)) return s.value;
    }
    return "";
}

pub fn setStyle(node: *DomNode, prop: []const u8, value: []const u8): !void {
    let i: usize = 0;
    while (i < node.styles.items.len) {
        if (eqIgnoreCase(node.styles.items[i].key, prop)) {
            if (value.len == 0) {
                const removed = node.styles.orderedRemove(i);
                node.allocator.free(removed.key);
                node.allocator.free(removed.value);
                return;
            }
            node.allocator.free(node.styles.items[i].value);
            node.styles.items[i].value = try node.allocator.dupe(u8, value);
            return;
        }
        i += 1;
    }
    if (value.len == 0) return;
    try node.styles.append(node.allocator, KvEntry{
        .key = try node.allocator.dupe(u8, prop),
        .value = try node.allocator.dupe(u8, value),
    });
}

pub fn getComputedStyle(node: *const DomNode, prop: []const u8): []const u8 {
    return getStyle(node, prop);
}

pub fn parsePx(val: []const u8): f64 {
    if (val.len == 0) return 0.0;
    let end: usize = 0;
    while (end < val.len) {
        const c = val[end];
        if ((c >= '0' and c <= '9') or c == '.' or c == '-' or c == '+') {
            end += 1;
        } else {
            break;
        }
    }
    if (end == 0) return 0.0;
    return std.fmt.parseFloat(f64, val[0..end]) catch 0.0;
}
