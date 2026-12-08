// packages/unenv/src/fs_net_path.cp
// Node.js `fs` constants & classes, `net` (isIP/isIPv4/isIPv6/Socket/Server),
// and `path` (POSIX join/resolve/normalize/dirname/basename/extname/parse/format).

const std = @import("std");

pub const FsConstants = struct {
    pub const F_OK: u32 = 0;
    pub const R_OK: u32 = 4;
    pub const W_OK: u32 = 2;
    pub const X_OK: u32 = 1;
    pub const O_RDONLY: u32 = 0;
    pub const O_WRONLY: u32 = 1;
    pub const O_RDWR: u32 = 2;
    pub const O_CREAT: u32 = 64;
    pub const O_EXCL: u32 = 128;
    pub const O_TRUNC: u32 = 512;
    pub const O_APPEND: u32 = 1024;
    pub const S_IFMT: u32 = 0o170000;
    pub const S_IFREG: u32 = 0o100000;
    pub const S_IFDIR: u32 = 0o040000;
    pub const S_IFLNK: u32 = 0o120000;
    pub const COPYFILE_EXCL: u32 = 1;
    pub const COPYFILE_FICLONE: u32 = 2;
    pub const COPYFILE_FICLONE_FORCE: u32 = 4;
};

pub const FsStats = struct {
    dev: u64 = 0,
    ino: u64 = 0,
    mode: u32 = FsConstants.S_IFREG | 0o644,
    nlink: u32 = 1,
    uid: u32 = 0,
    gid: u32 = 0,
    size: u64 = 0,
    atimeMs: i64 = 0,
    mtimeMs: i64 = 0,
    ctimeMs: i64 = 0,
    birthtimeMs: i64 = 0,

    pub fn isFile(): bool {
        return (_.mode & FsConstants.S_IFMT) == FsConstants.S_IFREG;
    }

    pub fn isDirectory(): bool {
        return (_.mode & FsConstants.S_IFMT) == FsConstants.S_IFDIR;
    }

    pub fn isSymbolicLink(): bool {
        return (_.mode & FsConstants.S_IFMT) == FsConstants.S_IFLNK;
    }
};

pub const FsDirent = struct {
    name: []const u8,
    kind: enum(u8) { file, dir, symlink, other } = .file,

    pub fn isFile(): bool {
        return _.kind == .file;
    }

    pub fn isDirectory(): bool {
        return _.kind == .dir;
    }

    pub fn isSymbolicLink(): bool {
        return _.kind == .symlink;
    }
};

// --- net (runtime/node/net) ---

pub fn isIPv4(input: []const u8): bool {
    if (input.len < 7 or input.len > 15) return false;
    let parts: usize = 0;
    let it = std.mem.splitScalar(u8, input, '.');
    while (seg := it.next()) {
        if (seg.len == 0 or seg.len > 3) return false;
        if (seg.len > 1 and seg[0] == '0') return false;
        let val: u16 = 0;
        for (c of seg) {
            if (c < '0' or c > '9') return false;
            val = val * 10 + u16(c - '0');
        }
        if (val > 255) return false;
        parts += 1;
    }
    return parts == 4;
}

pub fn isIPv6(input: []const u8): bool {
    if (input.len < 2 or input.len > 45) return false;
    if (std.mem.indexOfScalar(u8, input, ':') == null) return false;
    let double_colon_count: usize = 0;
    let i: usize = 0;
    while (i + 1 < input.len) {
        if (input[i] == ':' and input[i + 1] == ':') {
            double_colon_count += 1;
            if (double_colon_count > 1) return false;
            if (i + 2 < input.len and input[i + 2] == ':') return false;
        }
        i += 1;
    }
    let groups: usize = 0;
    let it = std.mem.splitScalar(u8, input, ':');
    while (seg := it.next()) {
        if (seg.len == 0) continue;
        if (seg.len > 4) return false;
        for (c of seg) {
            const is_hex = (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F');
            if (!is_hex) return false;
        }
        groups += 1;
    }
    if (double_colon_count == 1) return groups <= 7;
    return groups == 8;
}

pub fn isIP(input: []const u8): u8 {
    if (isIPv4(input)) return 4;
    if (isIPv6(input)) return 6;
    return 0;
}

pub struct NetSocket {
    alloc: std.mem.Allocator,
    remoteAddress: ([]u8)? = null,
    remotePort: u16 = 0,
    localAddress: []const u8 = "127.0.0.1",
    localPort: u16 = 0,
    connecting: bool = false,
    destroyed: bool = false,
    bytesRead: u64 = 0,
    bytesWritten: u64 = 0,
    timeout_ms: u64 = 0,
    keep_alive: bool = false,
    no_delay: bool = false,

    pub static fn init(alloc: std.mem.Allocator): NetSocket {
        return .{ alloc: alloc };
    }

    pub fn deinit(*_) {
        if (ra := _.remoteAddress) _.alloc.free(ra);
    }

    pub fn connect(*_, port: u16, host: []const u8): !void {
        if (old := _.remoteAddress) _.alloc.free(old);
        _.remoteAddress = try _.alloc.dupe(u8, host);
        _.remotePort = port;
        _.connecting = true;
    }

    pub fn setTimeout(*_, ms: u64): *NetSocket {
        _.timeout_ms = ms;
        return _;
    }

    pub fn setNoDelay(*_, enable: bool): *NetSocket {
        _.no_delay = enable;
        return _;
    }

    pub fn setKeepAlive(*_, enable: bool): *NetSocket {
        _.keep_alive = enable;
        return _;
    }

    pub fn destroy(*_) {
        _.destroyed = true;
        _.connecting = false;
    }
}

// --- path (runtime/node/path) ---

pub const PATH_SEP: []const u8 = "/";
pub const PATH_DELIMITER: []const u8 = ":";

pub fn pathIsAbsolute(p: []const u8): bool {
    return p.len > 0 and p[0] == '/';
}

pub fn pathNormalize(alloc: std.mem.Allocator, p: []const u8): ![]u8 {
    if (p.len == 0) return try alloc.dupe(u8, ".");
    const is_abs = p[0] == '/';
    const trailing_slash = p.len > 1 and p[p.len - 1] == '/';

    let segs: std.ArrayList([]const u8) = .empty;
    defer segs.deinit(alloc);

    let it = std.mem.splitScalar(u8, p, '/');
    while (seg := it.next()) {
        if (seg.len == 0 or std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            if (segs.items.len > 0 and !std.mem.eql(u8, segs.items[segs.items.len - 1], "..")) {
                * = segs.pop();
            } else if (!is_abs) {
                try segs.append(alloc, "..");
            }
        } else {
            try segs.append(alloc, seg);
        }
    }

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    if (is_abs) try out.append(alloc, '/');
    let idx: usize = 0;
    for (s of segs.items) {
        if (idx > 0) try out.append(alloc, '/');
        try out.appendSlice(alloc, s);
        idx += 1;
    }
    if (out.items.len == 0) return try alloc.dupe(u8, ".");
    if (trailing_slash and out.items[out.items.len - 1] != '/') {
        try out.append(alloc, '/');
    }
    return try out.toOwnedSlice(alloc);
}

pub fn pathJoin(alloc: std.mem.Allocator, parts: []const []const u8): ![]u8 {
    let joined: std.ArrayList(u8) = .empty;
    defer joined.deinit(alloc);
    for (p of parts) {
        if (p.len == 0) continue;
        if (joined.items.len > 0) try joined.append(alloc, '/');
        try joined.appendSlice(alloc, p);
    }
    if (joined.items.len == 0) return try alloc.dupe(u8, ".");
    return try pathNormalize(alloc, joined.items);
}

pub fn pathDirname(p: []const u8): []const u8 {
    if (p.len == 0) return ".";
    let end = p.len;
    while (end > 1 and p[end - 1] == '/') end -= 1;
    if (slash := std.mem.lastIndexOfScalar(u8, p[0..end], '/')) {
        if (slash == 0) return "/";
        return p[0..slash];
    }
    return ".";
}

pub fn pathBasename(p: []const u8, ext: ([]const u8)?): []const u8 {
    if (p.len == 0) return "";
    let end = p.len;
    while (end > 1 and p[end - 1] == '/') end -= 1;
    const trimmed = p[0..end];
    const base = if (slash := std.mem.lastIndexOfScalar(u8, trimmed, '/')) trimmed[slash + 1 ..] else trimmed;
    if (e := ext) {
        if (e.len > 0 and base.len >= e.len and std.mem.endsWith(u8, base, e)) {
            return base[0 .. base.len - e.len];
        }
    }
    return base;
}

pub fn pathExtname(p: []const u8): []const u8 {
    const base = pathBasename(p, null);
    if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) {
        if (dot > 0) return base[dot..];
    }
    return "";
}

pub const ParsedPath = struct {
    root: []const u8,
    dir: []const u8,
    base: []const u8,
    ext: []const u8,
    name: []const u8,
};

pub fn pathParse(p: []const u8): ParsedPath {
    const root: []const u8 = if (pathIsAbsolute(p)) "/" else "";
    const dir = pathDirname(p);
    const base = pathBasename(p, null);
    const ext = pathExtname(p);
    const name = if (ext.len > 0 and base.len >= ext.len) base[0 .. base.len - ext.len] else base;
    return .{ root: root, dir: dir, base: base, ext: ext, name: name };
}
