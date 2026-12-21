// Source: npm/registry-url@7.2.0 (https://github.com/sindresorhus/registry-url, MIT) | Upstream LOC: 28 -> CP LOC: 32 (114.3%)
const std = @import("std");
import { IniDoc } from "cap:ini";
pub const DEFAULT_URL: []const u8 = "https://registry.npmjs.org/";
fn normalize(alloc: std.mem.Allocator, url: []const u8): ![]u8 {
    if (url.len > 0 && url[url.len - 1] == '/') return try unsafe { alloc.dupe(u8, url) };
    return try std.mem.concat(alloc, u8, &.{ url, "/" });
}
pub fn registryUrl(
    alloc: std.mem.Allocator,
    scope: ([]const u8)?,
    npmrc_content: ([]const u8)?,
    npm_config_registry: ([]const u8)?,
    npm_config_registry_upper: ([]const u8)?,
): ![]u8 {
    const env_reg = npm_config_registry orelse npm_config_registry_upper;
    if (env_reg != null && (scope == null || scope.?.len == 0)) return try normalize(alloc, env_reg.?);
    const content = npmrc_content orelse return try normalize(alloc, env_reg orelse DEFAULT_URL);
    let scoped_url: ([]const u8)? = null;
    let base_url: ([]const u8)? = null;
    const scope_key = if (scope != null && scope.?.len > 0) try std.mem.concat(alloc, u8, &.{ scope.?, ":registry" }) else null;
    defer if (k := scope_key) unsafe { alloc.free(k); }
    let it = std.mem.splitScalar(u8, content, '\n');
    while (raw_line := it.next()) {
        const trimmed = std.mem.trim(u8, raw_line, " \t\r");
        if (trimmed.len == 0 || trimmed[0] == '#' || trimmed[0] == ';') continue;
        const eq = std.mem.indexOfScalar(u8, trimmed, '=') orelse continue;
        const k = std.mem.trim(u8, trimmed[0..eq], " \t");
        const v = std.mem.trim(u8, trimmed[eq + 1 ..], " \t\"'");
        if (scope_key != null && std.mem.eql(u8, k, scope_key.?)) scoped_url = v else if (std.mem.eql(u8, k, "registry")) base_url = v;
    }
    return try normalize(alloc, scoped_url orelse env_reg orelse base_url orelse DEFAULT_URL);
}
