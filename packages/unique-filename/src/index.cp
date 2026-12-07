// Source: npm/unique-filename@6.0.0 (https://github.com/npm/unique-filename, ISC) | Upstream LOC: 7 -> CP LOC: 52 (742.9%)

const std = @import("std");
import { uniqueSlugBuf } from "unique-slug";

/// Generate a unique filename under `filepath` with optional `prefix` and deterministic `uniq` seed.
/// Mirrors `uniqueFilename(filepath, prefix, uniq)` from `unique-filename@6.0.0`.
///
/// Examples:
/// - `uniqueFilename(alloc, "/tmp", null, null)` -> `"/tmp/<8-hex>"`
/// - `uniqueFilename(alloc, "/tmp", "my-test", "/etc/passwd")` -> `"/tmp/my-test-<8-hex>"`
pub fn uniqueFilename(
    allocator: std.mem.Allocator,
    filepath: []const u8,
    prefix: ([]const u8)?,
    uniq: ([]const u8)?,
): ![]u8 {
    const slug = uniqueSlugBuf(uniq);
    const filename = if (prefix != null && prefix.?.len > 0)
        try std.fmt.allocPrint(allocator, "{s}-{s}", .{ prefix.?, &slug })
    else
        try allocator.dupe(u8, &slug);
    defer allocator.free(filename);

    const parts: [2][]const u8 = [filepath, filename];
    return std.fs.path.join(allocator, &parts);
}

/// Convenience wrapper without prefix or deterministic seed.
pub fn uniqueTempFile(allocator: std.mem.Allocator, filepath: []const u8): ![]u8 {
    return uniqueFilename(allocator, filepath, null, null);
}
