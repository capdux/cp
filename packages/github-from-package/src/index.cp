// Source: npm/github-from-package@0.0.0 (https://github.com/substack/github-from-package, MIT) | Upstream LOC: 17 -> CP LOC: 20 (117.6%)
const std = @import("std");
export fn matchGithubUrl(alloc: std.mem.Allocator, s: []const u8): !([]u8)? {
    let pos: usize = 0;
    while (i := std.mem.indexOfPos(u8, s, pos, "github")) {
        pos = i + 1;
        if (i + 11 >= s.len || (i > 0 && (std.ascii.isAlphanumeric(s[i - 1]) || s[i - 1] == '_'))) continue;
        if (s[i + 6] == '\n' || s[i + 6] == '\r' || !std.mem.eql(u8, s[(i + 7)..(i + 10)], "com") || (s[i + 10] != ':' && s[i + 10] != '/')) continue;
        const o1 = std.mem.indexOfAnyPos(u8, s, i + 11, "/\"") ?? s.len;
        if (o1 <= i + 11 || o1 >= s.len || s[o1] != '/') continue;
        const r1 = std.mem.indexOfAnyPos(u8, s, o1 + 1, "/\"") ?? s.len;
        if (r1 <= o1 + 1) continue;
        const r = if (std.mem.endsWith(u8, s[(o1 + 1)..r1], ".git")) s[(o1 + 1)..(r1 - 4)] else s[(o1 + 1)..r1];
        return try std.fmt.allocPrint(alloc, "https://github.com/{s}/{s}", .{ s[(i + 11)..o1], r });
    }
    return null;
}
export fn githubFromPackage(alloc: std.mem.Allocator, pkg_json: []const u8): !([]u8)? {
    if (k := std.mem.indexOf(u8, pkg_json, "\"repository\"")) { if (m := try matchGithubUrl(alloc, pkg_json[k..])) return m; }
    return try matchGithubUrl(alloc, pkg_json); }
