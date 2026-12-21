// Path segment utilities (1:1 port of lib/util/path.js)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub fn joinPath(alloc: std.mem.Allocator, path_array: []const []const u8): ![]const u8 {
    if (path_array.len == 0) {
        return "";
    }
    let out = OwnedBytes.init(alloc);
    for (i of 0..path_array.len) {
        if (i > 0) {
            try out.appendByte('/');
        }
        try out.appendSlice(path_array[i]);
    }
    try out.appendByte('/');
    return out.toOwnedSlice();
}

pub fn resolveDotSegments(
    alloc: std.mem.Allocator,
    path_array: []const []const u8,
): ![]const []const u8 {
    let path_absolute: std.ArrayList([]const u8) = .empty;
    for (i of 0..path_array.len) {
        const dir = path_array[i];
        if (!std.mem.eql(u8, dir, "..")) {
            if (!std.mem.eql(u8, dir, ".")) {
                try path_absolute.append(alloc, dir);
            }
        } else {
            if (path_absolute.items.len > 0) {
                * = path_absolute.pop();
            }
        }
    }
    return path_absolute.toOwnedSlice(alloc);
}

pub fn splitPath(alloc: std.mem.Allocator, path: []const u8): ![]const []const u8 {
    if (std.mem.eql(u8, path, "/")) {
        return &.{};
    }
    let cleaned: std.ArrayList([]const u8) = .empty;
    let it = std.mem.splitScalar(u8, path, '/');
    while (dir := it.next()) {
        if (dir.len > 0) {
            try cleaned.append(alloc, dir);
        }
    }
    return cleaned.toOwnedSlice(alloc);
}

pub fn concatPaths(
    alloc: std.mem.Allocator,
    first: []const []const u8,
    second: []const []const u8,
): ![]const []const u8 {
    let out = try unsafe { alloc.alloc([]const u8, first.len + second.len) };
    for (i of 0..first.len) {
        out[i] = first[i];
    }
    for (j of 0..second.len) {
        out[first.len + j] = second[j];
    }
    return out;
}

pub fn prependSlash(alloc: std.mem.Allocator, joined: []const u8): ![]const u8 {
    let out = try unsafe { alloc.alloc(u8, joined.len + 1) };
    out[0] = '/';
    @memcpy(out[1..], joined);
    return out;
}
