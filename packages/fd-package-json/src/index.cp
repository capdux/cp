// Source: npm/fd-package-json@2.0.0 (https://github.com/es-tooling/fd-package-json, MIT) | Upstream LOC: 102 -> CP LOC: 91 (89.2%)
// Walk up the directory hierarchy to locate and read the nearest package.json reusing cap:fs & cap:path.

const std = @import("std");
import { exists, isDirectory, readFileSync } from "cap:fs";
import { joinPosix } from "cap:path";

/// Return true if `path` exists on disk and is a regular file (not a directory).
pub fn fileExistsSync(path: []const u8): bool {
    if (path.len == 0) return false;
    return exists(path) && !isDirectory(path);
}

/// Async-parity alias for `fileExistsSync`.
pub fn fileExists(path: []const u8): bool {
    return fileExistsSync(path);
}

/// Walk upwards from `cwd` and return the path of the first `package.json` found, or `null`.
pub fn findPackagePathSync(allocator: std.mem.Allocator, cwd: []const u8): !([]u8)? {
    if (cwd.len == 0) return null;
    let cur = cwd;
    let buf: [4096]u8 = undefined;
    while (cur.len > 0) {
        const parts: [2][]const u8 = [cur, "package.json"];
        const candidate = joinPosix(&parts, &buf);
        if (fileExistsSync(candidate)) {
            return try unsafe { allocator.dupe(u8, candidate) };
        }
        const parent = std.fs.path.dirname(cur) orelse break;
        if (std.mem.eql(u8, parent, cur) || parent.len == 0) break;
        cur = parent;
    }
    return null;
}

/// Async-parity alias for `findPackagePathSync`.
pub fn findPackagePath(allocator: std.mem.Allocator, cwd: []const u8): !([]u8)? {
    return findPackagePathSync(allocator, cwd);
}

/// Metadata extracted from a discovered `package.json` file.
pub struct PackageJson {
    pub path: []u8;
    pub raw: []u8;
    pub parsed: std.json.Parsed(std.json.Value);

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.parsed.deinit();
        unsafe { allocator.free(_.raw); }
        unsafe { allocator.free(_.path); }
    }

    /// Look up a top-level string field (e.g., "name", "version", "license").
    pub fn getString(key: []const u8): ([]const u8)? {
        if (_.parsed.value != .object) return null;
        const val = _.parsed.value.object.get(key) orelse return null;
        return switch (val) {
            .string => |s| s,
            else => null,
        };
    }
}

/// Find, read, and parse the nearest `package.json` walking upwards from `cwd`.
/// Returns `null` if not found or if JSON parsing fails (matching upstream behavior).
pub fn findPackageSync(allocator: std.mem.Allocator, cwd: []const u8): !PackageJson? {
    const pkg_path = (try findPackagePathSync(allocator, cwd)) orelse return null;
    errdefer { unsafe { allocator.free(pkg_path); } }

    const content = readFileSync(pkg_path);
    const raw = try unsafe { allocator.dupe(u8, content) };
    errdefer { unsafe { allocator.free(raw); } }

    const parsed = std.json.parseFromSlice(std.json.Value, allocator, raw, .{}) catch {
        unsafe { allocator.free(raw); }
        unsafe { allocator.free(pkg_path); }
        return null;
    };

    return PackageJson{
        path: pkg_path,
        raw: raw,
        parsed: parsed,
    };
}

/// Async-parity alias for `findPackageSync`.
pub fn findPackage(allocator: std.mem.Allocator, cwd: []const u8): !PackageJson? {
    return findPackageSync(allocator, cwd);
}
