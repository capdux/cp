// packages/memfs/src/node.cp
// Virtual inode (Node) representing file content, permissions, timestamps, symlink targets, and link counts
// Migrated from @jsonjoy.com/fs-core/lib/Node.js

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
    S_IRUSR,
    S_IWUSR,
    S_IXUSR,
    S_IRGRP,
    S_IWGRP,
    S_IXGRP,
    S_IROTH,
    S_IWOTH,
    S_IXOTH,
    F_OK,
    R_OK,
    W_OK,
    X_OK,
    DEFAULT_FILE_MODE,
    Encoding,
} from "./constants.cp";
import { FsError } from "./errors.cp";
import { encodeBytes } from "./path_util.cp";

/// Virtual inode (i-node / v-node) in the in-memory POSIX filesystem
pub struct Node {
    pub ino: u64,
    pub mode: u32,
    pub uid: u32,
    pub gid: u32,
    pub rdev: u32,
    pub nlink: u32,
    pub atime_ms: i64,
    pub mtime_ms: i64,
    pub ctime_ms: i64,
    pub btime_ms: i64,
    pub buf: std.ArrayListUnmanaged(u8),
    pub symlink_target: ([]u8)?,
    pub is_deleted: bool,
    pub change_seq: u64,

    /// Create a new Node with given inode number, POSIX mode, uid, gid, and creation timestamp
    pub static fn init(ino: u64, mode: u32, uid: u32, gid: u32, now_ms: i64): Node {
        let final_mode = mode;
        if ((final_mode & S_IFMT) == 0) {
            final_mode = S_IFREG | (final_mode & (~S_IFMT));
        }
        return Node{
            .ino = ino,
            .mode = final_mode,
            .uid = uid,
            .gid = gid,
            .rdev = 0,
            .nlink = 1,
            .atime_ms = now_ms,
            .mtime_ms = now_ms,
            .ctime_ms = now_ms,
            .btime_ms = now_ms,
            .buf = std.ArrayListUnmanaged(u8).empty,
            .symlink_target = null,
            .is_deleted = false,
            .change_seq = 0,
        };
    }

    /// Create a regular file node with default mode 0o666
    pub static fn initFile(ino: u64, mode_perm: u32, uid: u32, gid: u32, now_ms: i64): Node {
        const perm = if (mode_perm == 0) DEFAULT_FILE_MODE else (mode_perm & (~S_IFMT));
        return Node.init(ino, S_IFREG | perm, uid, gid, now_ms);
    }

    /// Create a directory node
    pub static fn initDirectory(ino: u64, mode_perm: u32, uid: u32, gid: u32, now_ms: i64): Node {
        const perm = if (mode_perm == 0) 0o777 else (mode_perm & (~S_IFMT));
        return Node.init(ino, S_IFDIR | perm, uid, gid, now_ms);
    }

    /// Create a symbolic link node
    pub static fn initSymlink(
        alloc: std.mem.Allocator,
        ino: u64,
        target: []const u8,
        uid: u32,
        gid: u32,
        now_ms: i64,
    ): Node! {
        let node = Node.init(ino, S_IFLNK | 0o777, uid, gid, now_ms);
        node.symlink_target = try unsafe { alloc.dupe(u8, target) };
        return node;
    }

    /// Free heap memory owned by this node
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
        if (target := _.symlink_target) {
            unsafe { alloc.free(target); }
            _.symlink_target = null;
        }
    }

    // --- File type predicates ---

    pub fn isFile(): bool {
        return (_.mode & S_IFMT) == S_IFREG;
    }

    pub fn isDirectory(): bool {
        return (_.mode & S_IFMT) == S_IFDIR;
    }

    pub fn isSymlink(): bool {
        return (_.mode & S_IFMT) == S_IFLNK;
    }

    pub fn isCharacterDevice(): bool {
        return (_.mode & S_IFMT) == S_IFCHR;
    }

    pub fn isBlockDevice(): bool {
        return (_.mode & S_IFMT) == S_IFBLK;
    }

    pub fn isFIFO(): bool {
        return (_.mode & S_IFMT) == S_IFIFO;
    }

    pub fn isSocket(): bool {
        return (_.mode & S_IFMT) == S_IFSOCK;
    }

    // --- Permissions & ownership ---

    pub fn getPerm(): u32 {
        return _.mode & (~S_IFMT);
    }

    pub fn setPerm(*_, perm: u32, now_ms: i64) {
        _.mode = (_.mode & S_IFMT) | (perm & (~S_IFMT));
        _.ctime_ms = now_ms;
        _.change_seq += 1;
    }

    pub fn chmod(*_, perm: u32, now_ms: i64) {
        _.setPerm(perm, now_ms);
    }

    pub fn chown(*_, uid: u32, gid: u32, now_ms: i64) {
        _.uid = uid;
        _.gid = gid;
        _.ctime_ms = now_ms;
        _.change_seq += 1;
    }

    pub fn setTimes(*_, atime_ms: i64, mtime_ms: i64, now_ms: i64) {
        _.atime_ms = atime_ms;
        _.mtime_ms = mtime_ms;
        _.ctime_ms = now_ms;
        _.change_seq += 1;
    }

    pub fn touchAtime(*_, now_ms: i64) {
        _.atime_ms = now_ms;
    }

    pub fn touchMtime(*_, now_ms: i64) {
        _.mtime_ms = now_ms;
        _.ctime_ms = now_ms;
        _.change_seq += 1;
    }

    pub fn touchCtime(*_, now_ms: i64) {
        _.ctime_ms = now_ms;
        _.change_seq += 1;
    }

    pub fn incNlink(*_, now_ms: i64) {
        _.nlink += 1;
        _.ctime_ms = now_ms;
    }

    pub fn decNlink(*_, now_ms: i64) {
        if (_.nlink > 0) {
            _.nlink -= 1;
        }
        _.ctime_ms = now_ms;
    }

    // --- Permission checks (POSIX uid/gid/other) ---

    pub fn canRead(uid: u32, gid: u32): bool {
        if (uid == 0) return true;
        if (uid == _.uid) return (_.mode & S_IRUSR) != 0;
        if (gid == _.gid) return (_.mode & S_IRGRP) != 0;
        return (_.mode & S_IROTH) != 0;
    }

    pub fn canWrite(uid: u32, gid: u32): bool {
        if (uid == 0) return true;
        if (uid == _.uid) return (_.mode & S_IWUSR) != 0;
        if (gid == _.gid) return (_.mode & S_IWGRP) != 0;
        return (_.mode & S_IWOTH) != 0;
    }

    pub fn canExecute(uid: u32, gid: u32): bool {
        if (uid == 0) return true;
        if (uid == _.uid) return (_.mode & S_IXUSR) != 0;
        if (gid == _.gid) return (_.mode & S_IXGRP) != 0;
        return (_.mode & S_IXOTH) != 0;
    }

    /// Check POSIX access mode (F_OK | R_OK | W_OK | X_OK)
    pub fn checkAccess(access_mode: u32, uid: u32, gid: u32): bool {
        if (access_mode == F_OK) return true;
        if ((access_mode & R_OK) != 0 && !_.canRead(uid, gid)) return false;
        if ((access_mode & W_OK) != 0 && !_.canWrite(uid, gid)) return false;
        if ((access_mode & X_OK) != 0 && !_.canExecute(uid, gid)) return false;
        return true;
    }

    // --- Symlink helpers ---

    pub fn makeSymlink(*_, alloc: std.mem.Allocator, target: []const u8, now_ms: i64): void! {
        if (old := _.symlink_target) {
            unsafe { alloc.free(old); }
        }
        _.symlink_target = try unsafe { alloc.dupe(u8, target) };
        _.mode = S_IFLNK | 0o777;
        _.ctime_ms = now_ms;
        _.mtime_ms = now_ms;
        _.change_seq += 1;
    }

    pub fn getSymlink(): ([]const u8)? {
        if (target := _.symlink_target) {
            return target;
        }
        return null;
    }

    // --- Size & content I/O ---

    /// Logical byte size (for symlinks, returns target length; for regular files, buffer length)
    pub fn getSize(): usize {
        if (_.isSymlink()) {
            if (target := _.symlink_target) {
                return target.len;
            }
            return 0;
        }
        return _.buf.items.len;
    }

    /// Return a copy of the file's content bytes
    pub fn getBuffer(*_, alloc: std.mem.Allocator, now_ms: i64): ([]u8)! {
        _.atime_ms = now_ms;
        return unsafe { alloc.dupe(u8, _.buf.items) };
    }

    /// Return a read-only view of the file's content without copying
    pub fn viewBytes(): []const u8 {
        return _.buf.items;
    }

    /// Return file content encoded with the requested Encoding
    pub fn getString(*_, alloc: std.mem.Allocator, enc: Encoding, now_ms: i64): ([]u8)! {
        _.atime_ms = now_ms;
        return encodeBytes(alloc, _.buf.items, enc);
    }

    /// Replace entire file content with a copy of `data`
    pub fn setBytes(*_, alloc: std.mem.Allocator, data: []const u8, now_ms: i64): void! {
        _.buf.clearRetainingCapacity();
        if (data.len > 0) {
            try _.buf.appendSlice(alloc, data);
        }
        _.mtime_ms = now_ms;
        _.ctime_ms = now_ms;
        _.change_seq += 1;
    }

    /// Replace entire file content with a UTF-8 string
    pub fn setString(*_, alloc: std.mem.Allocator, text: []const u8, now_ms: i64): void! {
        try _.setBytes(alloc, text, now_ms);
    }

    /// Write `data` starting at `pos` (zero-filling any sparse gap between current size and `pos`).
    /// Returns the number of bytes written.
    pub fn write(
        *_,
        alloc: std.mem.Allocator,
        data: []const u8,
        pos: usize,
        now_ms: i64,
    ): usize! {
        if (data.len == 0) {
            _.mtime_ms = now_ms;
            _.ctime_ms = now_ms;
            return 0;
        }
        const end_pos = pos + data.len;
        if (end_pos > _.buf.items.len) {
            const old_len = _.buf.items.len;
            try _.buf.resize(alloc, end_pos);
            if (pos > old_len) {
                let zi: usize = old_len;
                while (zi < pos) : (zi += 1) {
                    _.buf.items[zi] = 0;
                }
            }
        }
        let wi: usize = 0;
        while (wi < data.len) : (wi += 1) {
            _.buf.items[pos + wi] = data[wi];
        }
        _.mtime_ms = now_ms;
        _.ctime_ms = now_ms;
        _.change_seq += 1;
        return data.len;
    }

    /// Append `data` to the end of the file
    pub fn append(*_, alloc: std.mem.Allocator, data: []const u8, now_ms: i64): usize! {
        const pos = _.buf.items.len;
        return _.write(alloc, data, pos, now_ms);
    }

    /// Read up to `out.len` bytes starting at `pos` into `out`.
    /// Returns the actual number of bytes read.
    pub fn read(*_, out: []u8, pos: usize, now_ms: i64): usize {
        _.atime_ms = now_ms;
        if (pos >= _.buf.items.len || out.len == 0) {
            return 0;
        }
        const avail = _.buf.items.len - pos;
        const n = if (out.len < avail) out.len else avail;
        let ri: usize = 0;
        while (ri < n) : (ri += 1) {
            out[ri] = _.buf.items[pos + ri];
        }
        return n;
    }

    /// Truncate or zero-extend the file to `new_len` bytes
    pub fn truncate(*_, alloc: std.mem.Allocator, new_len: usize, now_ms: i64): void! {
        if (new_len == 0) {
            _.buf.clearRetainingCapacity();
        } else if (new_len < _.buf.items.len) {
            _.buf.shrinkRetainingCapacity(new_len);
        } else if (new_len > _.buf.items.len) {
            const old_len = _.buf.items.len;
            try _.buf.resize(alloc, new_len);
            let ti: usize = old_len;
            while (ti < new_len) : (ti += 1) {
                _.buf.items[ti] = 0;
            }
        }
        _.mtime_ms = now_ms;
        _.ctime_ms = now_ms;
        _.change_seq += 1;
    }

    /// Copy content and metadata from another Node (used by cpSync / copyFileSync)
    pub fn copyFrom(*_, alloc: std.mem.Allocator, src: &Node, preserve_times: bool, now_ms: i64): void! {
        _.buf.clearRetainingCapacity();
        if (src.buf.items.len > 0) {
            try _.buf.appendSlice(alloc, src.buf.items);
        }
        _.mode = src.mode;
        _.uid = src.uid;
        _.gid = src.gid;
        if (preserve_times) {
            _.atime_ms = src.atime_ms;
            _.mtime_ms = src.mtime_ms;
            _.ctime_ms = now_ms;
        } else {
            _.mtime_ms = now_ms;
            _.ctime_ms = now_ms;
        }
        _.change_seq += 1;
    }
}
