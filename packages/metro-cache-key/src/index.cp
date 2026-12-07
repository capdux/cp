// Source: npm/metro-cache-key@0.88.1 (https://github.com/react/metro, MIT) | Upstream LOC: 20 -> CP LOC: 19 (95.0%)
// Compute MD5 cache key across a list of files separated by NUL bytes reusing cap:fs and cap:crypto.

const std = @import("std");
import { readFileSync } from "cap:fs";
import { md5 } from "cap:crypto";

/// Compute the hex MD5 cache key over `files`, prepending `\x00` before each file's content.
pub fn getCacheKey(allocator: std.mem.Allocator, files: []const []const u8): ![]u8 {
    let combined = std.ArrayList(u8).empty;
    defer combined.deinit(allocator);
    for (file of files) {
        try combined.append(allocator, 0);
        const content = readFileSync(file);
        try combined.appendSlice(allocator, content);
    }
    const hex = md5(combined.items);
    return allocator.dupe(u8, hex);
}
