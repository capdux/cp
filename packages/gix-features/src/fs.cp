// Filesystem traversal & open-options utilities mirroring `crates.io/gix-features@0.50.0/src/fs.rs`.
// Implements portable POSIX directory walking (`WalkDir`, `WalkDirOptions`, `OpenOptionsNoFollow`).

const std = @import("std");

/// Entry type discovered during directory traversal.
pub enum EntryKind {
    File,
    Directory,
    Symlink,
    Other,
}

/// A single entry yielded by `WalkDir`.
pub struct WalkDirEntry {
    pub path: []u8,
    pub depth: usize,
    pub kind: EntryKind,

    pub fn fileName(): []const u8 {
        return std.fs.path.basename(_.path);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) {
            unsafe { alloc.free(_.path); }
            _.path = _.path[0..0];
        }
    }
}

/// Configuration options for `WalkDir` (mirrors `gix_features::fs::walkdir_new` / `walkdir_sorted_new`).
pub struct WalkDirOptions {
    pub follow_links: bool,
    pub max_depth: usize?,
    pub min_depth: usize,
    pub sort_by_name: bool,
    pub skip_hidden: bool,

    pub static fn defaultOptions(): WalkDirOptions {
        return WalkDirOptions {
            follow_links: false,
            max_depth: null,
            min_depth: 0,
            sort_by_name: false,
            skip_hidden: false,
        };
    }

    pub static fn sorted(): WalkDirOptions {
        return WalkDirOptions {
            follow_links: false,
            max_depth: null,
            min_depth: 0,
            sort_by_name: true,
            skip_hidden: false,
        };
    }
}

/// Open options descriptor that refuses to follow symlinks (`O_NOFOLLOW` on POSIX).
pub struct OpenOptionsNoFollow {
    pub read: bool,
    pub write: bool,
    pub create: bool,
    pub truncate: bool,
    pub no_follow: bool,

    pub fn withRead(v: bool): OpenOptionsNoFollow {
        return OpenOptionsNoFollow { read: v, write: _.write, create: _.create, truncate: _.truncate, no_follow: _.no_follow };
    }

    pub fn withWrite(v: bool): OpenOptionsNoFollow {
        return OpenOptionsNoFollow { read: _.read, write: v, create: _.create, truncate: _.truncate, no_follow: _.no_follow };
    }

    pub fn withCreate(v: bool): OpenOptionsNoFollow {
        return OpenOptionsNoFollow { read: _.read, write: _.write, create: v, truncate: _.truncate, no_follow: _.no_follow };
    }
}

/// Return `OpenOptionsNoFollow` configured with `no_follow = true` (mirrors `gix_features::fs::open_options_no_follow`).
pub fn openOptionsNoFollow(): OpenOptionsNoFollow {
    return OpenOptionsNoFollow {
        read: false,
        write: false,
        create: false,
        truncate: false,
        no_follow: true,
    };
}

/// Portable metadata summary returned by `statPath` / `symlinkStatPath`.
pub struct FileMetadata {
    pub kind: EntryKind,
    pub size: u64,
    pub mode: u32,
    pub is_readonly: bool,

    pub fn isFile(): bool { return _.kind == EntryKind.File; }
    pub fn isDir(): bool { return _.kind == EntryKind.Directory; }
    pub fn isSymlink(): bool { return _.kind == EntryKind.Symlink; }
}

/// Query file metadata (`opendir` for directories, `fopen`/`fseek`/`ftell` for files).
pub fn statPath(path: []const u8, follow_links: bool): FileMetadata? {
    * = follow_links;
    if (path.len == 0 or path.len >= 4096) return null;
    let buf: [4096]u8 = undefined;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    let c_path: [*:0]const u8 = undefined;
    unsafe { c_path = @ptrCast(&buf); }
    if (dir := std.c.opendir(c_path)) {
        * = std.c.closedir(dir);
        return FileMetadata { kind: EntryKind.Directory, size: 0, mode: 0o040755, is_readonly: false };
    }
    const fp = std.c.fopen(c_path, "rb") orelse return null;
    defer * = std.c.fclose(fp);
    let total_size: u64 = 0;
    let chunk: [4096]u8 = undefined;
    while (true) {
        const got = std.c.fread(&chunk, 1, chunk.len, fp);
        if (got == 0) break;
        total_size += @as(u64, @intCast(got));
    }
    return FileMetadata {
        kind: EntryKind.File,
        size: total_size,
        mode: 0o100644,
        is_readonly: std.c.access(c_path, 2) != 0,
    };
}

/// Stateful `WalkDir` iterator (mirrors `gix_features::fs::walkdir_new` / `walkdir_sorted_new`).
pub struct WalkDir {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(WalkDirEntry),
    cursor: usize,

    pub static fn new(alloc: std.mem.Allocator, root: []const u8): !WalkDir {
        const list = try walkDirCollect(alloc, root, WalkDirOptions.defaultOptions());
        return WalkDir { alloc: alloc, entries: list, cursor: 0 };
    }

    pub static fn sortedNew(alloc: std.mem.Allocator, root: []const u8): !WalkDir {
        const list = try walkDirCollect(alloc, root, WalkDirOptions.sorted());
        return WalkDir { alloc: alloc, entries: list, cursor: 0 };
    }

    pub static fn withOptions(alloc: std.mem.Allocator, root: []const u8, opts: WalkDirOptions): !WalkDir {
        const list = try walkDirCollect(alloc, root, opts);
        return WalkDir { alloc: alloc, entries: list, cursor: 0 };
    }

    pub fn next(*_): (*const WalkDirEntry)? {
        if (_.cursor >= _.entries.items.len) return null;
        const idx = _.cursor;
        _.cursor += 1;
        return &_.entries.items[idx];
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_) {
        freeWalkDirEntries(_.alloc, &_.entries);
    }
}

/// Portable directory tree collector using POSIX `opendir` / `readdir` / `lstat`.
pub fn walkDirCollect(
    alloc: std.mem.Allocator,
    root: []const u8,
    opts: WalkDirOptions,
): !std.ArrayList(WalkDirEntry) {
    let results = std.ArrayList(WalkDirEntry).empty;
    errdefer {
        for (e of results.items) {
            let mut_e = e;
            mut_e.deinit(alloc);
        }
        results.deinit(alloc);
    }

    try walkDirRec(alloc, root, 0, opts, &results);
    return results;
}

/// Free all entries returned by `walkDirCollect`.
pub fn freeWalkDirEntries(alloc: std.mem.Allocator, entries: *std.ArrayList(WalkDirEntry)) {
    for (e of entries.items) {
        let mut_e = e;
        mut_e.deinit(alloc);
    }
    entries.deinit(alloc);
}

fn classifyPathKind(path: []const u8, follow_links: bool): EntryKind? {
    const meta = statPath(path, follow_links) orelse return null;
    return meta.kind;
}

fn walkDirRec(
    alloc: std.mem.Allocator,
    path: []const u8,
    depth: usize,
    opts: WalkDirOptions,
    out: *std.ArrayList(WalkDirEntry),
): !void {
    const kind = classifyPathKind(path, opts.follow_links) orelse return;
    if (depth >= opts.min_depth) {
        try out.append(alloc, WalkDirEntry {
            path: try unsafe { alloc.dupe(u8, path) },
            depth: depth,
            kind: kind,
        });
    }
    if (kind != EntryKind.Directory) return;
    if (max_d := opts.max_depth) {
        if (depth >= max_d) return;
    }

    if (path.len >= 4096) return;
    let cpath: [4096]u8 = undefined;
    @memcpy(cpath[0..path.len], path);
    cpath[path.len] = 0;

    let dir_opt: (*std.c.DIR)? = null;
    unsafe {
        dir_opt = std.c.opendir(@ptrCast(&cpath));
    }
    const dir = dir_opt orelse return;
    defer * = std.c.closedir(dir);

    let names = std.ArrayList([]u8).empty;
    defer {
        for (nm of names.items) unsafe { alloc.free(nm); }
        names.deinit(alloc);
    }

    while (true) {
        const ent_opt = std.c.readdir(dir);
        const ent = ent_opt orelse break;
        let name_slice: []const u8 = "";
        unsafe {
            name_slice = std.mem.span(@as([*:0]const u8, @ptrCast(&ent.name)));
        }
        if (std.mem.eql(u8, name_slice, ".") or std.mem.eql(u8, name_slice, "..")) continue;
        if (opts.skip_hidden and name_slice.len > 0 and name_slice[0] == '.') continue;
        try names.append(alloc, try unsafe { alloc.dupe(u8, name_slice) });
    }

    if (opts.sort_by_name and names.items.len > 1) {
        // Simple deterministic insertion sort on directory entry names
        let i: usize = 1;
        while (i < names.items.len) {
            const key = names.items[i];
            let j: usize = i;
            while (j > 0 and std.mem.order(u8, names.items[j - 1], key) == .gt) {
                names.items[j] = names.items[j - 1];
                j -= 1;
            }
            names.items[j] = key;
            i += 1;
        }
    }

    for (nm of names.items) {
        const child = try std.fs.path.join(alloc, &.{ path, nm });
        defer { unsafe { alloc.free(child); } }
        try walkDirRec(alloc, child, depth + 1, opts, out);
    }
}
