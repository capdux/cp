// Source: npm/unique-filename@6.0.0 (https://github.com/npm/unique-filename, ISC) | Upstream LOC: 7 -> CP LOC: 8 (114.3%)
const std = @import("std");
import { uniqueSlugBuf } from "../../unique-slug/src/index.cp";
pub fn uniqueFilename(allocator: std.mem.Allocator, filepath: []const u8, prefix: ([]const u8)?, uniq: ([]const u8)?): ![]u8 {
    const slug = uniqueSlugBuf(uniq);
    const sep = if (prefix != null && prefix.?.len > 0) "-" else "";
    return std.fmt.allocPrint(allocator, "{s}/{s}{s}{s}", .{ std.mem.trimRight(u8, filepath, "/"), prefix ?? "", sep, &slug });
}
