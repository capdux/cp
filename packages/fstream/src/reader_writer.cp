import {
    EntryType,
    EntryRecord,
    FstreamProps,
    AbstractStream,
    getTypeFromMode,
    ensureParentDirs,
    deleteTreeRecursive
} from "./types.cp";
import { StreamCollector } from "./collect.cp";
import { FileReader, FileWriter } from "./file_stream.cp";
import { DirReader, DirWriter, SortMode } from "./dir_stream.cp";
const std = @import("std");

/// Full filesystem stat snapshot (port of fstream/lib/reader.js & writer.js props).
pub struct StatProps {
    pub entry_type: EntryType,
    pub size: u64 = 0,
    pub mode: u32 = 0,
    pub inode: u64 = 0,
    pub atime_ns: i128 = 0,
    pub mtime_ns: i128 = 0,
    pub ctime_ns: i128 = 0,
}

/// Reads full stat metadata for `path`.
pub fn statFull(path: []const u8): !StatProps {
    let c_buf: [4096]u8 = undefined;
    if (path.len >= c_buf.len) return error.InvalidPath;
    @memcpy(c_buf[0..path.len], path);
    c_buf[path.len] = 0;
    const c_ptr: [*:0]const u8 = unsafe { @ptrCast(&c_buf[0]) };

    let stx: std.os.linux.Statx = undefined;
    if (std.os.linux.statx(std.os.linux.AT.FDCWD, c_ptr, 0, std.os.linux.STATX.BASIC_STATS, &stx) != 0) return error.IoFailed;
    return StatProps {
        entry_type: getTypeFromMode(@intCast(stx.mode)),
        size: @intCast(stx.size),
        mode: @intCast(stx.mode),
        inode: @intCast(stx.ino),
        atime_ns: 0,
        mtime_ns: 0,
        ctime_ns: 0,
    };
}

/// Computes directory permission bits from a file mode by propagating read bits
/// to execute bits (port of fstream/lib/writer.js `dirMode` logic).
pub fn computeDirMode(mode: u32, umask: u32): u32 {
    let m = mode;
    if (m == 0) m = 0o777 & ~umask;
    // Propagate read bits (0444) to execute bits (0111) so directories are traversable
    const exec_bits = (m & 0o444) >> 2;
    return (m | exec_bits) & 0o7777;
}

/// Normalizes a filesystem path by stripping redundant trailing slashes
/// while preserving root `/` (port of fstream/lib/reader.js path normalization).
pub fn normalizeFstreamPath(allocator: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    if (raw_path.len == 0) return try unsafe { allocator.dupe(u8, ".") };
    let end = raw_path.len;
    while (end > 1 && raw_path[end - 1] == '/') {
        end -= 1;
    }
    return try unsafe { allocator.dupe(u8, raw_path[0..end]) };
}

/// Computes the relative path of `child` inside `root` if `child` is nested under `root`.
pub fn relativeToRoot(root: []const u8, child: []const u8): []const u8 {
    if (!std.mem.startsWith(u8, child, root)) return child;
    let rest = child[root.len..];
    while (rest.len > 0 && rest[0] == '/') {
        rest = rest[1..];
    }
    return rest;
}

/// Checks whether a target path needs clobbering given the desired EntryType
/// (port of fstream/lib/writer.js type-conflict check).
pub enum ClobberDecision {
    CreateNew,
    ReuseExisting,
    MustRemoveFirst,
    ConflictDenied,
}

pub fn decideClobber(path: []const u8, desired: EntryType, clobber: bool): ClobberDecision {
    const existing = statFull(path) catch return ClobberDecision.CreateNew;
    if (existing.entry_type == desired) {
        if (desired == EntryType.Directory) return ClobberDecision.ReuseExisting;
        return if (clobber) ClobberDecision.ReuseExisting else ClobberDecision.ConflictDenied;
    }
    return if (clobber) ClobberDecision.MustRemoveFirst else ClobberDecision.ConflictDenied;
}

/// Removes an existing file or directory tree when clobbering a mismatched type
/// (port of fstream/lib/writer.js rimraf clobber path).
pub fn clobberPath(allocator: std.mem.Allocator, path: []const u8): !void {
    try deleteTreeRecursive(allocator, path);
}

/// Applies file permissions to a written target path
/// (port of fstream/lib/writer.js `_finish` / `setProps`).
pub fn applyProps(path: []const u8, mode: u32?): !void {
    if (m := mode) {
        let c_buf: [4096]u8 = undefined;
        if (path.len >= c_buf.len) return error.InvalidPath;
        @memcpy(c_buf[0..path.len], path);
        c_buf[path.len] = 0;
        const c_ptr: [*:0]const u8 = unsafe { @ptrCast(&c_buf[0]) };
        if (std.c.chmod(c_ptr, @intCast(m & 0o7777)) != 0) return error.IoFailed;
    }
}

/// Tracks visited directory inodes to detect symlink cycles during recursive traversal
/// (port of fstream/lib/reader.js `follow` cycle guard).
pub struct CycleGuard {
    allocator: std.mem.Allocator,
    seen_inodes: std.AutoHashMapUnmanaged(u64, u8) = std.AutoHashMapUnmanaged(u64, u8).empty,

    pub static fn init(allocator: std.mem.Allocator): CycleGuard {
        return CycleGuard { allocator: allocator };
    }

    pub fn deinit(*_) {
        _.seen_inodes.deinit(_.allocator);
    }

    /// Marks `inode` as visited. Returns false if already visited (cycle detected).
    pub fn visit(*_, inode: u64): !bool {
        if (_.seen_inodes.contains(inode)) return false;
        try _.seen_inodes.put(_.allocator, inode, 1);
        return true;
    }

    pub fn hasVisited(inode: u64): bool {
        return _.seen_inodes.contains(inode);
    }

    pub fn count(): usize {
        return _.seen_inodes.count();
    }

    pub fn reset(*_) {
        _.seen_inodes.clearRetainingCapacity();
    }
}

/// Configurable entry filter predicate supporting dotfile skipping, depth bounds,
/// extension allowlists, and entry type filtering (port of fstream/lib/reader.js filter).
pub struct FilterRules {
    pub skip_dotfiles: bool = false,
    pub max_depth: usize? = null,
    pub only_type: EntryType? = null,
    pub required_suffix: ([]const u8)? = null,
    pub excluded_name: ([]const u8)? = null,

    pub fn matches(rec: *const EntryRecord): bool {
        if (max_d := _.max_depth) {
            if (rec.depth > max_d) return false;
        }
        if (req_t := _.only_type) {
            if (rec.entry_type != req_t) return false;
        }
        const base = std.fs.path.basename(rec.rel_path);
        if (_.skip_dotfiles && base.len > 0 && base[0] == '.') {
            return false;
        }
        if (excl := _.excluded_name) {
            if (std.mem.eql(u8, base, excl)) return false;
        }
        if (suf := _.required_suffix) {
            if (rec.entry_type == EntryType.File && !std.mem.endsWith(u8, base, suf)) {
                return false;
            }
        }
        return true;
    }
}

/// High-level Reader -> Collector -> Writer pipeline controller with backpressure
/// state and transfer accounting (port of fstream/lib/reader.js + writer.js pipe).
pub struct StreamPipeline {
    allocator: std.mem.Allocator,
    pub base: AbstractStream,
    pub rules: FilterRules = FilterRules {},
    pub sort_mode: SortMode = SortMode.AlphaAsc,
    pub clobber: bool = true,
    pub files_transferred: usize = 0,
    pub dirs_transferred: usize = 0,
    pub links_transferred: usize = 0,
    pub bytes_transferred: u64 = 0,

    pub static fn init(allocator: std.mem.Allocator, src_path: []const u8): StreamPipeline {
        return StreamPipeline {
            allocator: allocator,
            base: AbstractStream.init(src_path, EntryType.Directory, "StreamPipeline"),
        };
    }

    pub fn collectFromDir(*_, src_dir: []const u8, collector: *StreamCollector): !usize {
        if (_.base.aborted) return error.Aborted;
        let dr = DirReader.init(_.allocator, FstreamProps {
            path: src_dir,
            entry_type: EntryType.Directory,
            max_depth: _.rules.max_depth,
        });
        defer dr.deinit();
        dr.setSort(_.sort_mode);
        * = try dr.load(true);

        let accepted: usize = 0;
        while (rec := dr.next()) {
            if (!_.rules.matches(rec)) continue;
            try collector.pushEntry(rec);
            accepted += 1;
        }
        collector.markEnd();
        _.base.markReady();
        return accepted;
    }

    pub fn flushCollectorToDir(*_, collector: *StreamCollector, dst_dir: []const u8): !usize {
        if (_.base.aborted) return error.Aborted;
        let dw = DirWriter.init(_.allocator, FstreamProps {
            path: dst_dir,
            entry_type: EntryType.Directory,
            clobber: _.clobber,
        });
        defer dw.deinit();
        try dw.open();

        let written: usize = 0;
        while (entry := collector.popEntry()) {
            let owned = entry;
            defer owned.deinit(_.allocator);
            switch (owned.entry_type) {
                EntryType.Directory => {
                    try dw.addDir(owned.rel_path);
                    _.dirs_transferred += 1;
                    written += 1;
                },
                EntryType.File => {
                    let fr = FileReader.init(_.allocator, FstreamProps {
                        path: owned.path,
                        entry_type: EntryType.File,
                    });
                    defer fr.deinit();
                    const data = try fr.readAll(_.allocator);
                    defer { unsafe { _.allocator.free(data); } }

                    const full_dst = try std.fs.path.join(_.allocator, &.{ dst_dir, owned.rel_path });
                    defer { unsafe { _.allocator.free(full_dst); } }
                    try ensureParentDirs(full_dst);

                    let fw = FileWriter.init(FstreamProps {
                        path: full_dst,
                        entry_type: EntryType.File,
                        clobber: _.clobber,
                    });
                    defer fw.deinit();
                    try fw.end(data);
                    _.files_transferred += 1;
                    _.bytes_transferred += fw.bytes_written;
                    written += 1;
                },
                EntryType.SymbolicLink => {
                    if (lp := owned.linkpath) {
                        try dw.addSymlink(owned.rel_path, lp);
                        _.links_transferred += 1;
                        written += 1;
                    }
                },
                else => {},
            }
        }
        dw.end();
        _.base.markEnded();
        _.base.markClosed();
        return written;
    }

    pub fn runDirCopy(*_, src_dir: []const u8, dst_dir: []const u8): !usize {
        let col = StreamCollector.init(_.allocator, src_dir, EntryType.Directory);
        defer col.deinit();
        * = try _.collectFromDir(src_dir, &col);
        return try _.flushCollectorToDir(&col, dst_dir);
    }
}

/// Summary statistics for a scanned directory tree.
pub struct TreeSummary {
    pub total_entries: usize = 0,
    pub files: usize = 0,
    pub directories: usize = 0,
    pub symlinks: usize = 0,
    pub other: usize = 0,
    pub total_bytes: u64 = 0,
    pub max_depth_seen: usize = 0,
}

/// Scans `dir_path` recursively with optional `rules` and returns aggregate counts & sizes.
pub fn summarizeTree(allocator: std.mem.Allocator, dir_path: []const u8, rules: FilterRules?): !TreeSummary {
    let dr = DirReader.init(allocator, FstreamProps {
        path: dir_path,
        entry_type: EntryType.Directory,
    });
    defer dr.deinit();
    * = try dr.load(true);

    let summary = TreeSummary {};
    while (rec := dr.next()) {
        if (r := rules) {
            if (!r.matches(rec)) continue;
        }
        summary.total_entries += 1;
        if (rec.depth > summary.max_depth_seen) summary.max_depth_seen = rec.depth;
        switch (rec.entry_type) {
            EntryType.File => {
                summary.files += 1;
                summary.total_bytes += rec.size;
            },
            EntryType.Directory => {
                summary.directories += 1;
            },
            EntryType.SymbolicLink, EntryType.Link => {
                summary.symlinks += 1;
            },
            else => {
                summary.other += 1;
            },
        }
    }
    return summary;
}

/// Returns true if two paths refer to the same underlying inode on disk.
pub fn isSameInode(path_a: []const u8, path_b: []const u8): bool {
    const a = statFull(path_a) catch return false;
    const b = statFull(path_b) catch return false;
    return a.inode != 0 && a.inode == b.inode;
}
