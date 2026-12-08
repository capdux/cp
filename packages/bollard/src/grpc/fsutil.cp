// BuildKit fsutil FileMode bitflags (Go `io/fs.FileMode` wire representation) and xattr filtering.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/fsutil.rs`.

const std = @import("std");

/// Returns true if an extended attribute name is transferable over BuildKit FileSync.
/// Only `user.*` xattrs are portable across hosts/containers.
pub fn isTransferableXattr(name: []const u8): bool {
    return std.mem.startsWith(u8, name, "user.");
}

/// Go `io/fs.FileMode` bitflags used in BuildKit `fsutil.types.Stat.mode`.
pub struct FileMode {
    pub bits: u32 = 0,

    pub const DIR: u32 = 1 << (32 - 1);         // d: is a directory
    pub const APPEND: u32 = 1 << (32 - 2);      // a: append-only
    pub const EXCLUSIVE: u32 = 1 << (32 - 3);   // l: exclusive use
    pub const TEMPORARY: u32 = 1 << (32 - 4);   // T: temporary file; Plan 9 only
    pub const SYMLINK: u32 = 1 << (32 - 5);     // L: symbolic link
    pub const DEVICE: u32 = 1 << (32 - 6);      // D: device file
    pub const NAMED_PIPE: u32 = 1 << (32 - 7);  // p: named pipe (FIFO)
    pub const SOCKET: u32 = 1 << (32 - 8);      // S: Unix domain socket
    pub const SETUID: u32 = 1 << (32 - 9);      // u: setuid
    pub const SETGID: u32 = 1 << (32 - 10);     // g: setgid
    pub const CHAR_DEVICE: u32 = 1 << (32 - 11);// c: Unix character device
    pub const STICKY: u32 = 1 << (32 - 12);     // t: sticky
    pub const IRREGULAR: u32 = 1 << (32 - 13);  // ?: non-regular file

    pub const TYPE_MASK: u32 = FileMode.DIR |
        FileMode.SYMLINK |
        FileMode.NAMED_PIPE |
        FileMode.SOCKET |
        FileMode.DEVICE |
        FileMode.CHAR_DEVICE |
        FileMode.IRREGULAR;

    pub const PERM_MASK: u32 = 0o777;

    pub static fn fromBits(bits: u32): FileMode {
        return FileMode { bits: bits };
    }

    /// Convert a POSIX `st_mode` value (`S_IFMT` + permission/special bits) into Go `io/fs.FileMode`.
    pub static fn fromPosixMode(posix_mode: u32): FileMode {
        let out: u32 = posix_mode & 0o777;
        const ftype = posix_mode & 0o170000;
        if (ftype == 0o040000) {
            out |= FileMode.DIR;
        } else if (ftype == 0o120000) {
            out |= FileMode.SYMLINK;
        } else if (ftype == 0o010000) {
            out |= FileMode.NAMED_PIPE;
        } else if (ftype == 0o140000) {
            out |= FileMode.SOCKET;
        } else if (ftype == 0o060000) {
            out |= FileMode.DEVICE;
        } else if (ftype == 0o020000) {
            out |= FileMode.DEVICE | FileMode.CHAR_DEVICE;
        }
        if ((posix_mode & 0o4000) != 0) out |= FileMode.SETUID;
        if ((posix_mode & 0o2000) != 0) out |= FileMode.SETGID;
        if ((posix_mode & 0o1000) != 0) out |= FileMode.STICKY;
        return FileMode { bits: out };
    }

    /// Convert this Go `io/fs.FileMode` back into a POSIX `st_mode` bitmask.
    pub fn toPosixMode(): u32 {
        let out: u32 = _.bits & 0o777;
        if (_.isDir()) {
            out |= 0o040000;
        } else if (_.isSymlink()) {
            out |= 0o120000;
        } else if ((_.bits & FileMode.NAMED_PIPE) != 0) {
            out |= 0o010000;
        } else if ((_.bits & FileMode.SOCKET) != 0) {
            out |= 0o140000;
        } else if ((_.bits & FileMode.CHAR_DEVICE) != 0) {
            out |= 0o020000;
        } else if ((_.bits & FileMode.DEVICE) != 0) {
            out |= 0o060000;
        } else {
            out |= 0o100000; // S_IFREG
        }
        if ((_.bits & FileMode.SETUID) != 0) out |= 0o4000;
        if ((_.bits & FileMode.SETGID) != 0) out |= 0o2000;
        if ((_.bits & FileMode.STICKY) != 0) out |= 0o1000;
        return out;
    }

    pub fn isDir(): bool {
        return (_.bits & FileMode.DIR) != 0;
    }

    pub fn isSymlink(): bool {
        return (_.bits & FileMode.SYMLINK) != 0;
    }

    pub fn isRegular(): bool {
        return (_.bits & FileMode.TYPE_MASK) == 0;
    }

    pub fn perm(): u32 {
        return _.bits & FileMode.PERM_MASK;
    }

    pub fn contains(flag: u32): bool {
        return (_.bits & flag) == flag;
    }

    pub fn withFlag(flag: u32): FileMode {
        return FileMode { bits: _.bits | flag };
    }
}
