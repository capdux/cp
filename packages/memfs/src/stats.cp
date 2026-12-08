// packages/memfs/src/stats.cp
// POSIX file statistics (Stats) and filesystem statistics (StatFs)
// Migrated from @jsonjoy.com/fs-node/lib/Stats.js & StatFs.js

const std = @import("std");
import {
    S_IFMT,
    S_IFREG,
    S_IFDIR,
    S_IFLNK,
    S_IFCHR,
    S_IFBLK,
    S_IFIFO,
    S_IFSOCK,
    DEFAULT_BLOCK_SIZE,
    RAMFS_MAGIC,
    DEFAULT_TOTAL_BLOCKS,
    DEFAULT_MAX_INODES,
} from "./constants.cp";
import { Node } from "./node.cp";

/// Snapshot of file/directory metadata matching Node.js `fs.Stats` / `fs.BigIntStats`.
/// Values are copied from the Node at stat-time so subsequent Node mutations do not alter this snapshot.
pub struct Stats {
    pub dev: u64 = 0,
    pub mode: u32 = 0,
    pub nlink: u32 = 0,
    pub uid: u32 = 0,
    pub gid: u32 = 0,
    pub rdev: u32 = 0,
    pub blksize: u64 = DEFAULT_BLOCK_SIZE,
    pub ino: u64 = 0,
    pub size: u64 = 0,
    pub blocks: u64 = 1,
    pub atime_ms: i64 = 0,
    pub mtime_ms: i64 = 0,
    pub ctime_ms: i64 = 0,
    pub birthtime_ms: i64 = 0,
    pub atime_ns: i128 = 0,
    pub mtime_ns: i128 = 0,
    pub ctime_ns: i128 = 0,
    pub birthtime_ns: i128 = 0,
    pub is_bigint: bool = false,

    /// Build a Stats snapshot from a virtual inode `Node`
    pub static fn build(node: &Node, bigint: bool): Stats {
        const size_u64: u64 = node.getSize();
        const block_count: u64 = if (size_u64 == 0) 1 else ((size_u64 + 511) / 512);
        const atime_ns: i128 = @as(i128, node.atime_ms) * 1000000;
        const mtime_ns: i128 = @as(i128, node.mtime_ms) * 1000000;
        const ctime_ns: i128 = @as(i128, node.ctime_ms) * 1000000;
        const btime_ns: i128 = @as(i128, node.btime_ms) * 1000000;

        return Stats{
            .dev = 0,
            .mode = node.mode,
            .nlink = node.nlink,
            .uid = node.uid,
            .gid = node.gid,
            .rdev = node.rdev,
            .blksize = DEFAULT_BLOCK_SIZE,
            .ino = node.ino,
            .size = size_u64,
            .blocks = block_count,
            .atime_ms = node.atime_ms,
            .mtime_ms = node.mtime_ms,
            .ctime_ms = node.ctime_ms,
            .birthtime_ms = node.btime_ms,
            .atime_ns = atime_ns,
            .mtime_ns = mtime_ns,
            .ctime_ns = ctime_ns,
            .birthtime_ns = btime_ns,
            .is_bigint = bigint,
        };
    }

    /// Build a zeroed Stats struct (used for missing files in StatWatcher)
    pub static fn zero(): Stats {
        return Stats{
            .dev = 0,
            .mode = 0,
            .nlink = 0,
            .uid = 0,
            .gid = 0,
            .rdev = 0,
            .blksize = DEFAULT_BLOCK_SIZE,
            .ino = 0,
            .size = 0,
            .blocks = 0,
            .atime_ms = 0,
            .mtime_ms = 0,
            .ctime_ms = 0,
            .birthtime_ms = 0,
            .atime_ns = 0,
            .mtime_ns = 0,
            .ctime_ns = 0,
            .birthtime_ns = 0,
            .is_bigint = false,
        };
    }

    fn checkModeProperty(prop: u32): bool {
        return (_.mode & S_IFMT) == prop;
    }

    pub fn isDirectory(): bool {
        return _.checkModeProperty(S_IFDIR);
    }

    pub fn isFile(): bool {
        return _.checkModeProperty(S_IFREG);
    }

    pub fn isBlockDevice(): bool {
        return _.checkModeProperty(S_IFBLK);
    }

    pub fn isCharacterDevice(): bool {
        return _.checkModeProperty(S_IFCHR);
    }

    pub fn isSymbolicLink(): bool {
        return _.checkModeProperty(S_IFLNK);
    }

    pub fn isFIFO(): bool {
        return _.checkModeProperty(S_IFIFO);
    }

    pub fn isSocket(): bool {
        return _.checkModeProperty(S_IFSOCK);
    }

    /// Return permission bits (mode & ~S_IFMT)
    pub fn permissions(): u32 {
        return _.mode & (~S_IFMT);
    }

    /// Compare two Stats snapshots for metadata equality
    pub fn equals(other: &Stats): bool {
        return _.ino == other.ino &&
            _.mode == other.mode &&
            _.nlink == other.nlink &&
            _.uid == other.uid &&
            _.gid == other.gid &&
            _.size == other.size &&
            _.mtime_ms == other.mtime_ms &&
            _.ctime_ms == other.ctime_ms;
    }

    /// Check if this Stats differs in size, mtime, ctime, mode, nlink, or ino from `other`
    pub fn hasChanged(other: &Stats): bool {
        return !_.equals(other);
    }

    /// Format a compact summary string of this Stats entry
    pub fn formatSummary(alloc: std.mem.Allocator): ([]u8)! {
        const kind = if (_.isDirectory())
            "dir"
        else if (_.isFile())
            "file"
        else if (_.isSymbolicLink())
            "symlink"
        else if (_.isFIFO())
            "fifo"
        else if (_.isSocket())
            "socket"
        else
            "other";
        return std.fmt.allocPrint(
            alloc,
            "Stats(kind={s}, ino={d}, mode=0o{o}, nlink={d}, size={d})",
            .{ kind, _.ino, _.permissions(), _.nlink, _.size },
        );
    }
}

/// Filesystem-level statistics matching Node.js `fs.StatFs`
pub struct StatFs {
    /// Filesystem type magic (ramfs: 0x858458f6)
    pub fs_type: u64 = RAMFS_MAGIC,
    /// Optimal transfer block size (4096)
    pub bsize: u64 = DEFAULT_BLOCK_SIZE,
    /// Total data blocks in filesystem
    pub blocks: u64 = DEFAULT_TOTAL_BLOCKS,
    /// Free blocks in filesystem
    pub bfree: u64 = DEFAULT_TOTAL_BLOCKS,
    /// Free blocks available to unprivileged user
    pub bavail: u64 = DEFAULT_TOTAL_BLOCKS,
    /// Total file nodes (inodes) in filesystem
    pub files: u64 = DEFAULT_MAX_INODES,
    /// Free file nodes in filesystem
    pub ffree: u64 = DEFAULT_MAX_INODES,
    pub is_bigint: bool = false,

    /// Build a StatFs snapshot given the active inode count
    pub static fn build(total_inodes: usize, bigint: bool): StatFs {
        const inodes_u64: u64 = total_inodes;
        const used_blocks: u64 = if (inodes_u64 * 2 < DEFAULT_TOTAL_BLOCKS)
            inodes_u64 * 2
        else
            DEFAULT_TOTAL_BLOCKS;
        const free_blocks = DEFAULT_TOTAL_BLOCKS - used_blocks;
        const free_files = if (inodes_u64 < DEFAULT_MAX_INODES)
            DEFAULT_MAX_INODES - inodes_u64
        else
            0;
        return StatFs{
            .fs_type = RAMFS_MAGIC,
            .bsize = DEFAULT_BLOCK_SIZE,
            .blocks = DEFAULT_TOTAL_BLOCKS,
            .bfree = free_blocks,
            .bavail = free_blocks,
            .files = DEFAULT_MAX_INODES,
            .ffree = free_files,
            .is_bigint = bigint,
        };
    }
}
