// async-fs/src/unix.cp — Unix-specific filesystem extensions mirroring async_fs::unix
const std = @import("std");
import {
    symlink as sysSymlink,
    chown as sysChown,
    fchown as sysFchown,
    flock as sysFlock,
    FD,
} from "cap:sys";
import { FileType, Metadata, Permissions } from "./metadata.cp";
import { OpenOptions } from "./open_options.cp";
import { File } from "./file.cp";
import { DirBuilder, DirEntry } from "./dir.cp";

pub const LOCK_SH: i32 = 1;
pub const LOCK_EX: i32 = 2;
pub const LOCK_NB: i32 = 4;
pub const LOCK_UN: i32 = 8;

/// Create a Unix symbolic link `dst` pointing to `src` (`async_fs::unix::symlink`).
pub fn symlink(src: []const u8, dst: []const u8): !void {
    return sysSymlink(src, dst);
}

/// Change file owner and group by path (`chown`).
pub fn chown(path: []const u8, uid: u32, gid: u32): !void {
    return sysChown(path, uid, gid);
}

/// Change file owner and group on an open `File` (`fchown`).
pub fn fchown(file: File, uid: u32, gid: u32): !void {
    return sysFchown(FD { raw: file.asRawFd() }, uid, gid);
}

/// Acquire a shared advisory lock (`LOCK_SH`) on `file`.
pub fn lockShared(file: File): !void {
    return sysFlock(FD { raw: file.asRawFd() }, LOCK_SH);
}

/// Acquire an exclusive advisory lock (`LOCK_EX`) on `file`.
pub fn lockExclusive(file: File): !void {
    return sysFlock(FD { raw: file.asRawFd() }, LOCK_EX);
}

/// Non-blocking exclusive advisory lock (`LOCK_EX | LOCK_NB`) on `file`.
pub fn tryLockExclusive(file: File): !void {
    return sysFlock(FD { raw: file.asRawFd() }, LOCK_EX | LOCK_NB);
}

/// Release any advisory lock (`LOCK_UN`) held on `file`.
pub fn unlockFile(file: File): !void {
    return sysFlock(FD { raw: file.asRawFd() }, LOCK_UN);
}

/// Unix extension helpers for `DirBuilder` (`async_fs::unix::DirBuilderExt`).
pub struct DirBuilderExt {
    pub static fn setMode(b: *DirBuilder, m: u32): *DirBuilder {
        return b.mode(m);
    }

    pub static fn getMode(b: DirBuilder): u32 {
        return b.creationMode();
    }
}

/// Unix extension helpers for `DirEntry` (`async_fs::unix::DirEntryExt`).
pub struct DirEntryExt {
    pub static fn ino(entry: DirEntry): u64 {
        return entry.ino_val;
    }
}

/// Unix extension helpers for `OpenOptions` (`async_fs::unix::OpenOptionsExt`).
pub struct OpenOptionsExt {
    pub static fn mode(opts: *OpenOptions, m: u32): *OpenOptions {
        return opts.mode(m);
    }

    pub static fn customFlags(opts: *OpenOptions, flags: i32): *OpenOptions {
        return opts.customFlags(flags);
    }
}

/// Unix extension helpers for `Permissions` (`std::os::unix::fs::PermissionsExt`).
pub struct PermissionsExt {
    pub static fn fromMode(m: u32): Permissions {
        return Permissions.fromMode(m);
    }

    pub static fn mode(p: Permissions): u32 {
        return p.mode();
    }

    pub static fn setMode(p: *Permissions, m: u32) {
        p.setMode(m);
    }
}

/// Unix extension helpers for `FileType` (`std::os::unix::fs::FileTypeExt`).
pub struct FileTypeExt {
    pub static fn isBlockDevice(ft: FileType): bool { return ft.isBlockDevice(); }
    pub static fn isCharDevice(ft: FileType): bool { return ft.isCharDevice(); }
    pub static fn isFifo(ft: FileType): bool { return ft.isFifo(); }
    pub static fn isSocket(ft: FileType): bool { return ft.isSocket(); }
}

/// Unix extension helpers for `Metadata` (`std::os::unix::fs::MetadataExt`).
pub struct MetadataExt {
    pub static fn dev(m: Metadata): u64 { return m.dev(); }
    pub static fn ino(m: Metadata): u64 { return m.ino(); }
    pub static fn mode(m: Metadata): u32 { return m.mode(); }
    pub static fn nlink(m: Metadata): u32 { return m.nlink(); }
    pub static fn uid(m: Metadata): u32 { return m.uid(); }
    pub static fn gid(m: Metadata): u32 { return m.gid(); }
    pub static fn rdev(m: Metadata): u64 { return m.rdev(); }
    pub static fn size(m: Metadata): u64 { return m.size(); }
    pub static fn blksize(m: Metadata): u32 { return m.blksize(); }
    pub static fn blocks(m: Metadata): u64 { return m.blocks(); }
}
