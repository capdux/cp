// async-fs/src/metadata.cp — FileType, Permissions, Metadata, and AsyncFsError
const std = @import("std");
import { Stat, FileKind, kindFromMode } from "cap:sys";

pub const AsyncFsError = error {
    NotFound,
    PermissionDenied,
    AlreadyExists,
    InvalidInput,
    InvalidUtf8,
    IsADirectory,
    NotADirectory,
    DirectoryNotEmpty,
    UnexpectedEof,
    ClosedFile,
    PathTooLong,
    SymlinkLoop,
    IoError,
    OutOfMemory,
};

/// Representation of a file's type (`std::fs::FileType` + `FileTypeExt`).
pub struct FileType {
    mode_bits: u32,
    kind: FileKind,

    pub static fn fromMode(mode_val: u32): FileType {
        return FileType {
            mode_bits: mode_val & 0o170000,
            kind: kindFromMode(mode_val),
        };
    }

    pub static fn fromDType(d_type: u8): FileType {
        const mode_bits: u32 = switch (d_type) {
            4 => 0o040000,  // DT_DIR
            8 => 0o100000,  // DT_REG
            10 => 0o120000, // DT_LNK
            6 => 0o060000,  // DT_BLK
            2 => 0o020000,  // DT_CHR
            1 => 0o010000,  // DT_FIFO
            12 => 0o140000, // DT_SOCK
            else => 0,
        };
        return FileType.fromMode(mode_bits);
    }

    pub fn isDir(): bool { return _.kind == FileKind.directory; }
    pub fn isFile(): bool { return _.kind == FileKind.file; }
    pub fn isSymlink(): bool { return _.kind == FileKind.sym_link; }
    pub fn isBlockDevice(): bool { return _.kind == FileKind.block_device; }
    pub fn isCharDevice(): bool { return _.kind == FileKind.character_device; }
    pub fn isFifo(): bool { return _.kind == FileKind.named_pipe; }
    pub fn isSocket(): bool { return _.kind == FileKind.unix_domain_socket; }

    pub fn eql(other: FileType): bool {
        return _.kind == other.kind;
    }
}

/// Representation of a file's permissions (`std::fs::Permissions` + `PermissionsExt`).
pub struct Permissions {
    perm_mode: u32,

    pub static fn fromMode(m: u32): Permissions {
        return Permissions { perm_mode: m & 0o7777 };
    }

    pub fn mode(): u32 {
        return _.perm_mode;
    }

    pub fn setMode(*_, m: u32) {
        _.perm_mode = m & 0o7777;
    }

    pub fn readonly(): bool {
        return (_.perm_mode & 0o222) == 0;
    }

    pub fn setReadonly(*_, ro: bool) {
        if (ro) {
            _.perm_mode &= ~@as(u32, 0o222);
        } else {
            _.perm_mode |= 0o200;
        }
    }

    pub fn eql(other: Permissions): bool {
        return _.perm_mode == other.perm_mode;
    }
}

/// File metadata mirroring `std::fs::Metadata` + Unix `MetadataExt`.
pub struct Metadata {
    raw: Stat,

    pub static fn fromStat(st: Stat): Metadata {
        return Metadata { raw: st };
    }

    pub fn fileType(): FileType {
        return FileType.fromMode(_.raw.mode);
    }

    pub fn isDir(): bool {
        return _.fileType().isDir();
    }

    pub fn isFile(): bool {
        return _.fileType().isFile();
    }

    pub fn isSymlink(): bool {
        return _.fileType().isSymlink();
    }

    pub fn len(): u64 {
        return _.raw.size;
    }

    pub fn permissions(): Permissions {
        return Permissions.fromMode(_.raw.mode);
    }

    pub fn modifiedSec(): i64 { return _.raw.mtime; }
    pub fn accessedSec(): i64 { return _.raw.atime; }
    pub fn changedSec(): i64 { return _.raw.ctime; }

    // Unix MetadataExt accessors
    pub fn dev(): u64 { return _.raw.dev; }
    pub fn ino(): u64 { return _.raw.ino; }
    pub fn mode(): u32 { return _.raw.mode; }
    pub fn nlink(): u32 { return _.raw.nlink; }
    pub fn uid(): u32 { return _.raw.uid; }
    pub fn gid(): u32 { return _.raw.gid; }
    pub fn rdev(): u64 { return _.raw.rdev; }
    pub fn size(): u64 { return _.raw.size; }
    pub fn blksize(): u32 { return _.raw.blksize; }
    pub fn blocks(): u64 { return _.raw.blocks; }
}
