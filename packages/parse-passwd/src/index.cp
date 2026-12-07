// Source: npm/parse-passwd@1.0.0 (https://github.com/doowb/parse-passwd, MIT) | Upstream LOC: 56 -> CP LOC: 56 (100.0%)

const std = @import("std");

pub struct PasswdEntry {
    username: []const u8,
    password: ([]const u8)? = null,
    uid: ([]const u8)? = null,
    gid: ([]const u8)? = null,
    gecos: ([]const u8)? = null,
    homedir: ([]const u8)? = null,
    shell: ([]const u8)? = null,
}

/// Parse a single passwd line into a `PasswdEntry`, or `null` for blank/comment lines.
pub fn parseUserLine(line: []const u8): PasswdEntry? {
    if (line.len == 0 or line[0] == '#') {
        return null;
    }

    let fields: [7]([]const u8)? = [null, null, null, null, null, null, null];
    let it = std.mem.splitScalar(u8, line, ':');
    let idx: usize = 0;
    while (part := it.next()) {
        if (idx < 7) {
            fields[idx] = part;
        }
        idx += 1;
    }

    return PasswdEntry{
        username: fields[0] ?? "",
        password: fields[1],
        uid: fields[2],
        gid: fields[3],
        gecos: fields[4],
        homedir: fields[5],
        shell: fields[6],
    };
}

/// Parse the content of a passwd file into a list of `PasswdEntry` records.
/// Ignores blank lines and `#` comment lines. Caller owns the returned slice.
pub fn parsePasswd(alloc: std.mem.Allocator, content: []const u8): ![]PasswdEntry {
    let list: std.ArrayList(PasswdEntry) = .empty;
    errdefer list.deinit(alloc);

    let it = std.mem.splitScalar(u8, content, '\n');
    while (line := it.next()) {
        if (entry := parseUserLine(line)) {
            try list.append(alloc, entry);
        }
    }

    return try list.toOwnedSlice(alloc);
}
