// packages/memfs/src/constants.cp
// POSIX filesystem constants, open flags, file type bitmasks, permission bits, and encoding definitions
// Migrated from @jsonjoy.com/fs-node-utils/lib/constants.js & consts/*

const std = @import("std");

pub const VERSION: string = "4.80.1";
pub const SEP: u8 = '/';
pub const SEP_STR: string = "/";
pub const MAX_SYMLINK_HOPS: usize = 40;
pub const DEFAULT_FILE_MODE: u32 = 0o666;
pub const DEFAULT_DIR_MODE: u32 = 0o777;
pub const DEFAULT_UMASK: u32 = 0o022;
pub const DEFAULT_BLOCK_SIZE: u64 = 4096;
pub const DEFAULT_MAX_FILES: usize = 10000;
pub const DEFAULT_FD_START: i32 = 1000;
pub const RAMFS_MAGIC: u64 = 0x858458f6;
pub const DEFAULT_TOTAL_BLOCKS: u64 = 1000000;
pub const DEFAULT_MAX_INODES: u64 = 1000000;
pub const DEFAULT_EPOCH_MS: i64 = 1700000000000;

// File Access Modes (access / accessSync)
pub const F_OK: u32 = 0;
pub const X_OK: u32 = 1;
pub const W_OK: u32 = 2;
pub const R_OK: u32 = 4;

// File Open Flags (open / openSync)
pub const O_RDONLY: u32 = 0;
pub const O_WRONLY: u32 = 1;
pub const O_RDWR: u32 = 2;
pub const O_ACCMODE: u32 = 3;
pub const O_CREAT: u32 = 64;
pub const O_EXCL: u32 = 128;
pub const O_NOCTTY: u32 = 256;
pub const O_TRUNC: u32 = 512;
pub const O_APPEND: u32 = 1024;
pub const O_NONBLOCK: u32 = 2048;
pub const O_DIRECT: u32 = 16384;
pub const O_DIRECTORY: u32 = 65536;
pub const O_NOFOLLOW: u32 = 131072;
pub const O_NOATIME: u32 = 262144;
pub const O_SYNC: u32 = 1052672;
pub const O_SYMLINK: u32 = 2097152;

// File Type Bitmasks (st_mode & S_IFMT)
pub const S_IFMT: u32 = 61440;   // 0o170000
pub const S_IFIFO: u32 = 4096;   // 0o010000
pub const S_IFCHR: u32 = 8192;   // 0o020000
pub const S_IFDIR: u32 = 16384;  // 0o040000
pub const S_IFBLK: u32 = 24576;  // 0o060000
pub const S_IFREG: u32 = 32768;  // 0o100000
pub const S_IFLNK: u32 = 40960;  // 0o120000
pub const S_IFSOCK: u32 = 49152; // 0o140000

// File Permission Bitmasks
pub const S_IRWXU: u32 = 448; // 0o700
pub const S_IRUSR: u32 = 256; // 0o400
pub const S_IWUSR: u32 = 128; // 0o200
pub const S_IXUSR: u32 = 64;  // 0o100

pub const S_IRWXG: u32 = 56;  // 0o070
pub const S_IRGRP: u32 = 32;  // 0o040
pub const S_IWGRP: u32 = 16;  // 0o020
pub const S_IXGRP: u32 = 8;   // 0o010

pub const S_IRWXO: u32 = 7;   // 0o007
pub const S_IROTH: u32 = 4;   // 0o004
pub const S_IWOTH: u32 = 2;   // 0o002
pub const S_IXOTH: u32 = 1;   // 0o001

pub const S_ISUID: u32 = 2048; // 0o4000
pub const S_ISGID: u32 = 1024; // 0o2000
pub const S_ISVTX: u32 = 512;  // 0o1000
pub const S_PERM_MASK: u32 = 0o7777;

// Symlink Type Flags (libuv)
pub const UV_FS_SYMLINK_DIR: u32 = 1;
pub const UV_FS_SYMLINK_JUNCTION: u32 = 2;

// Copy File Mode Flags
pub const UV_FS_COPYFILE_EXCL: u32 = 1;
pub const UV_FS_COPYFILE_FICLONE: u32 = 2;
pub const UV_FS_COPYFILE_FICLONE_FORCE: u32 = 4;
pub const COPYFILE_EXCL: u32 = 1;
pub const COPYFILE_FICLONE: u32 = 2;
pub const COPYFILE_FICLONE_FORCE: u32 = 4;

// Precomputed Node.js open flag combinations
pub const FLAG_R: u32 = O_RDONLY;
pub const FLAG_R_PLUS: u32 = O_RDWR;
pub const FLAG_RS: u32 = O_RDONLY | O_SYNC;
pub const FLAG_RS_PLUS: u32 = O_RDWR | O_SYNC;
pub const FLAG_W: u32 = O_WRONLY | O_CREAT | O_TRUNC;
pub const FLAG_WX: u32 = O_WRONLY | O_CREAT | O_TRUNC | O_EXCL;
pub const FLAG_W_PLUS: u32 = O_RDWR | O_CREAT | O_TRUNC;
pub const FLAG_WX_PLUS: u32 = O_RDWR | O_CREAT | O_TRUNC | O_EXCL;
pub const FLAG_A: u32 = O_WRONLY | O_APPEND | O_CREAT;
pub const FLAG_AX: u32 = O_WRONLY | O_APPEND | O_CREAT | O_EXCL;
pub const FLAG_A_PLUS: u32 = O_RDWR | O_APPEND | O_CREAT;
pub const FLAG_AX_PLUS: u32 = O_RDWR | O_APPEND | O_CREAT | O_EXCL;

/// Bundled POSIX constants struct mirroring `fs.constants`
pub struct FsConstants {
    pub f_ok: u32 = F_OK,
    pub r_ok: u32 = R_OK,
    pub w_ok: u32 = W_OK,
    pub x_ok: u32 = X_OK,
    pub o_rdonly: u32 = O_RDONLY,
    pub o_wronly: u32 = O_WRONLY,
    pub o_rdwr: u32 = O_RDWR,
    pub o_creat: u32 = O_CREAT,
    pub o_excl: u32 = O_EXCL,
    pub o_noctty: u32 = O_NOCTTY,
    pub o_trunc: u32 = O_TRUNC,
    pub o_append: u32 = O_APPEND,
    pub o_directory: u32 = O_DIRECTORY,
    pub o_noatime: u32 = O_NOATIME,
    pub o_nofollow: u32 = O_NOFOLLOW,
    pub o_sync: u32 = O_SYNC,
    pub o_symlink: u32 = O_SYMLINK,
    pub o_direct: u32 = O_DIRECT,
    pub o_nonblock: u32 = O_NONBLOCK,
    pub s_ifmt: u32 = S_IFMT,
    pub s_ifreg: u32 = S_IFREG,
    pub s_ifdir: u32 = S_IFDIR,
    pub s_ifchr: u32 = S_IFCHR,
    pub s_ifblk: u32 = S_IFBLK,
    pub s_ififo: u32 = S_IFIFO,
    pub s_iflnk: u32 = S_IFLNK,
    pub s_ifsock: u32 = S_IFSOCK,
    pub s_irwxu: u32 = S_IRWXU,
    pub s_irusr: u32 = S_IRUSR,
    pub s_iwusr: u32 = S_IWUSR,
    pub s_ixusr: u32 = S_IXUSR,
    pub s_irwxg: u32 = S_IRWXG,
    pub s_irgrp: u32 = S_IRGRP,
    pub s_iwgrp: u32 = S_IWGRP,
    pub s_ixgrp: u32 = S_IXGRP,
    pub s_irwxo: u32 = S_IRWXO,
    pub s_iroth: u32 = S_IROTH,
    pub s_iwoth: u32 = S_IWOTH,
    pub s_ixoth: u32 = S_IXOTH,
    pub copyfile_excl: u32 = COPYFILE_EXCL,
    pub copyfile_ficlone: u32 = COPYFILE_FICLONE,
    pub copyfile_ficlone_force: u32 = COPYFILE_FICLONE_FORCE,
    pub uv_fs_symlink_dir: u32 = UV_FS_SYMLINK_DIR,
    pub uv_fs_symlink_junction: u32 = UV_FS_SYMLINK_JUNCTION,
}

pub const constants: FsConstants = .{};

/// Supported text / binary encodings mirroring Node.js BufferEncoding
pub enum Encoding {
    Utf8,
    Ascii,
    Latin1,
    Hex,
    Base64,
    Base64Url,
    Utf16le,
    Buffer,

    pub fn fromString(raw: []const u8): Encoding? {
        if (std.mem.eql(u8, raw, "utf8") || std.mem.eql(u8, raw, "utf-8") ||
            std.mem.eql(u8, raw, "UTF8") || std.mem.eql(u8, raw, "UTF-8"))
        {
            return Encoding.Utf8;
        }
        if (std.mem.eql(u8, raw, "ascii") || std.mem.eql(u8, raw, "ASCII")) {
            return Encoding.Ascii;
        }
        if (std.mem.eql(u8, raw, "latin1") || std.mem.eql(u8, raw, "binary") ||
            std.mem.eql(u8, raw, "LATIN1") || std.mem.eql(u8, raw, "BINARY"))
        {
            return Encoding.Latin1;
        }
        if (std.mem.eql(u8, raw, "hex") || std.mem.eql(u8, raw, "HEX")) {
            return Encoding.Hex;
        }
        if (std.mem.eql(u8, raw, "base64") || std.mem.eql(u8, raw, "BASE64")) {
            return Encoding.Base64;
        }
        if (std.mem.eql(u8, raw, "base64url") || std.mem.eql(u8, raw, "BASE64URL")) {
            return Encoding.Base64Url;
        }
        if (std.mem.eql(u8, raw, "utf16le") || std.mem.eql(u8, raw, "ucs2") ||
            std.mem.eql(u8, raw, "ucs-2") || std.mem.eql(u8, raw, "utf-16le"))
        {
            return Encoding.Utf16le;
        }
        if (std.mem.eql(u8, raw, "buffer")) {
            return Encoding.Buffer;
        }
        return null;
    }

    pub fn toName(): string {
        return switch (_) {
            .Utf8 => "utf8",
            .Ascii => "ascii",
            .Latin1 => "latin1",
            .Hex => "hex",
            .Base64 => "base64",
            .Base64Url => "base64url",
            .Utf16le => "utf16le",
            .Buffer => "buffer",
        };
    }
}

/// Convert Node.js string open flag ("r", "r+", "w", "wx", "a", "a+", etc.) to POSIX bitmask.
/// Returns null if the flag string is not recognized.
pub fn flagsToNumber(flag: []const u8): u32? {
    if (std.mem.eql(u8, flag, "r")) return FLAG_R;
    if (std.mem.eql(u8, flag, "r+")) return FLAG_R_PLUS;
    if (std.mem.eql(u8, flag, "rs") || std.mem.eql(u8, flag, "sr")) return FLAG_RS;
    if (std.mem.eql(u8, flag, "rs+") || std.mem.eql(u8, flag, "sr+")) return FLAG_RS_PLUS;
    if (std.mem.eql(u8, flag, "w")) return FLAG_W;
    if (std.mem.eql(u8, flag, "wx") || std.mem.eql(u8, flag, "xw")) return FLAG_WX;
    if (std.mem.eql(u8, flag, "w+")) return FLAG_W_PLUS;
    if (std.mem.eql(u8, flag, "wx+") || std.mem.eql(u8, flag, "xw+")) return FLAG_WX_PLUS;
    if (std.mem.eql(u8, flag, "a")) return FLAG_A;
    if (std.mem.eql(u8, flag, "ax") || std.mem.eql(u8, flag, "xa")) return FLAG_AX;
    if (std.mem.eql(u8, flag, "a+")) return FLAG_A_PLUS;
    if (std.mem.eql(u8, flag, "ax+") || std.mem.eql(u8, flag, "xa+")) return FLAG_AX_PLUS;
    if (std.mem.eql(u8, flag, "as") || std.mem.eql(u8, flag, "sa")) return FLAG_A | O_SYNC;
    if (std.mem.eql(u8, flag, "as+") || std.mem.eql(u8, flag, "sa+")) return FLAG_A_PLUS | O_SYNC;
    return null;
}

/// Check if an open flags bitmask allows reading
pub fn flagsCanRead(flags: u32): bool {
    const acc = flags & O_ACCMODE;
    return acc == O_RDONLY || acc == O_RDWR;
}

/// Check if an open flags bitmask allows writing
pub fn flagsCanWrite(flags: u32): bool {
    const acc = flags & O_ACCMODE;
    return acc == O_WRONLY || acc == O_RDWR;
}

/// Check if an open flags bitmask creates missing files
pub fn flagsHasCreate(flags: u32): bool {
    return (flags & O_CREAT) != 0;
}

/// Check if an open flags bitmask enforces exclusive creation
pub fn flagsHasExcl(flags: u32): bool {
    return (flags & O_EXCL) != 0;
}

/// Check if an open flags bitmask truncates existing files
pub fn flagsHasTrunc(flags: u32): bool {
    return (flags & O_TRUNC) != 0;
}

/// Check if an open flags bitmask appends writes
pub fn flagsHasAppend(flags: u32): bool {
    return (flags & O_APPEND) != 0;
}

/// Check if an open flags bitmask requires a directory
pub fn flagsHasDirectory(flags: u32): bool {
    return (flags & O_DIRECTORY) != 0;
}

/// Check if an open flags bitmask prevents following final symlink
pub fn flagsHasNoFollow(flags: u32): bool {
    return (flags & O_NOFOLLOW) != 0;
}

/// File type helper predicates on raw POSIX mode
pub fn modeFileType(mode: u32): u32 {
    return mode & S_IFMT;
}

pub fn modePermissions(mode: u32): u32 {
    return mode & (~S_IFMT);
}

pub fn modeIsReg(mode: u32): bool {
    return (mode & S_IFMT) == S_IFREG;
}

pub fn modeIsDir(mode: u32): bool {
    return (mode & S_IFMT) == S_IFDIR;
}

pub fn modeIsLnk(mode: u32): bool {
    return (mode & S_IFMT) == S_IFLNK;
}

pub fn modeIsChr(mode: u32): bool {
    return (mode & S_IFMT) == S_IFCHR;
}

pub fn modeIsBlk(mode: u32): bool {
    return (mode & S_IFMT) == S_IFBLK;
}

pub fn modeIsFifo(mode: u32): bool {
    return (mode & S_IFMT) == S_IFIFO;
}

pub fn modeIsSock(mode: u32): bool {
    return (mode & S_IFMT) == S_IFSOCK;
}
