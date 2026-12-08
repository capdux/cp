const std = @import("std");
import { exists, isDir, mkdir, readFileSync, writeFileSync, readdir } from "cap:fs";
import { crc32 as deflateCrc32 } from "cap:deflate";
import { startsWith, endsWith, strEq } from "cap:ascii";

// ============================================================================
// ZIP Format Constants (matching adm-zip/util/constants.js)
// ============================================================================

// Local file header
pub const LOCHDR: usize = 30;
pub const LOCSIG: u32 = 0x04034b50;
pub const LOCVER: usize = 4;
pub const LOCFLG: usize = 6;
pub const LOCHOW: usize = 8;
pub const LOCTIM: usize = 10;
pub const LOCCRC: usize = 14;
pub const LOCSIZ: usize = 18;
pub const LOCLEN: usize = 22;
pub const LOCNAM: usize = 26;
pub const LOCEXT: usize = 28;

// Extra local signature (Data Descriptor)
pub const EXTSIG: u32 = 0x08074b50;
pub const EXTHDR: usize = 16;
pub const EXTCRC: usize = 4;
pub const EXTSIZ: usize = 8;
pub const EXTLEN: usize = 12;

// Central directory file header
pub const CENHDR: usize = 46;
pub const CENSIG: u32 = 0x02014b50;
pub const CENVEM: usize = 4;
pub const CENVER: usize = 6;
pub const CENFLG: usize = 8;
pub const CENHOW: usize = 10;
pub const CENTIM: usize = 12;
pub const CENCRC: usize = 16;
pub const CENSIZ: usize = 20;
pub const CENLEN: usize = 24;
pub const CENNAM: usize = 28;
pub const CENEXT: usize = 30;
pub const CENCOM: usize = 32;
pub const CENDSK: usize = 34;
pub const CENATT: usize = 36;
pub const CENATX: usize = 38;
pub const CENOFF: usize = 42;

// End of central directory record
pub const ENDHDR: usize = 22;
pub const ENDSIG: u32 = 0x06054b50;
pub const ENDSUB: usize = 8;
pub const ENDTOT: usize = 10;
pub const ENDSIZ: usize = 12;
pub const ENDOFF: usize = 16;
pub const ENDCOM: usize = 20;

// ZIP64 constants
pub const END64HDR: usize = 20;
pub const END64SIG: u32 = 0x07064b50;
pub const END64START: usize = 4;
pub const END64OFF: usize = 8;
pub const END64NUMDISKS: usize = 16;
pub const ZIP64SIG: u32 = 0x06064b50;
pub const ZIP64HDR: usize = 56;
pub const ZIP64LEAD: usize = 12;
pub const ZIP64SIZE: usize = 4;
pub const ZIP64VEM: usize = 12;
pub const ZIP64VER: usize = 14;
pub const ZIP64DSK: usize = 16;
pub const ZIP64DSKDIR: usize = 20;
pub const ZIP64SUB: usize = 24;
pub const ZIP64TOT: usize = 32;
pub const ZIP64SIZB: usize = 40;
pub const ZIP64OFF: usize = 48;
pub const ZIP64EXTRA: u16 = 0x0001;
pub const UNICODE_PATH_EXTRA: u16 = 0x7075;
pub const EXTENDED_TIMESTAMP_EXTRA: u16 = 0x5455;

// Compression methods
pub const STORED: u16 = 0;
pub const SHRUNK: u16 = 1;
pub const REDUCED1: u16 = 2;
pub const REDUCED2: u16 = 3;
pub const REDUCED3: u16 = 4;
pub const REDUCED4: u16 = 5;
pub const IMPLODED: u16 = 6;
pub const DEFLATED: u16 = 8;
pub const ENHANCED_DEFLATED: u16 = 9;
pub const PKWARE_IMPLODED: u16 = 10;
pub const BZIP2: u16 = 12;
pub const LZMA: u16 = 14;
pub const IBM_TERSE: u16 = 18;
pub const IBM_LZ77: u16 = 19;
pub const AES_ENCRYPT: u16 = 99;

// General purpose bit flags
pub const FLG_ENC: u16 = 1 << 0;
pub const FLG_COMP1: u16 = 1 << 1;
pub const FLG_COMP2: u16 = 1 << 2;
pub const FLG_DESC: u16 = 1 << 3;
pub const FLG_ENH: u16 = 1 << 4;
pub const FLG_STR: u16 = 1 << 5;
pub const FLG_LNG: u16 = 1 << 11;
pub const FLG_EFS: u16 = 1 << 11;
pub const FLG_MSK: u16 = 1 << 13;

// Extra field IDs & file attributes
pub const EF_ID: usize = 0;
pub const EF_SIZE: usize = 2;
pub const ID_ZIP64: u16 = 0x0001;
pub const ID_AVINFO: u16 = 0x0007;
pub const ID_PFS: u16 = 0x0008;
pub const ID_OS2: u16 = 0x0009;
pub const ID_NTFS: u16 = 0x000a;
pub const ID_OPENVMS: u16 = 0x000c;
pub const ID_UNIX: u16 = 0x000d;
pub const ID_FORK: u16 = 0x000e;
pub const ID_PATCH: u16 = 0x000f;
pub const ID_X509_PKCS7: u16 = 0x0014;
pub const ID_X509_CERTID_F: u16 = 0x0015;
pub const ID_X509_CERTID_C: u16 = 0x0016;
pub const ID_STRONGENC: u16 = 0x0017;
pub const ID_RECORD_MGT: u16 = 0x0018;
pub const ID_X509_PKCS7_RL: u16 = 0x0019;
pub const ID_IBM1: u16 = 0x0065;
pub const ID_IBM2: u16 = 0x0066;
pub const ID_POSZIP: u16 = 0x4690;

pub const EF_ZIP64_OR_32: u32 = 0xffffffff;
pub const EF_ZIP64_OR_16: u16 = 0xffff;
pub const EF_ZIP64_SUNCOMP: usize = 0;
pub const EF_ZIP64_SCOMP: usize = 8;
pub const EF_ZIP64_RHO: usize = 16;
pub const EF_ZIP64_DSN: usize = 24;

// Unix / DOS external file attributes
pub const UNIX_MODE_MASK: u32 = 0o170000;
pub const UNIX_DIR_MODE: u32 = 0o040000;
pub const UNIX_FILE_MODE: u32 = 0o100000;
pub const UNIX_SYMLINK_MODE: u32 = 0o120000;
pub const DOS_DIR_ATTR: u32 = 0x10;
pub const DOS_ARCHIVE_ATTR: u32 = 0x20;
pub const DEFAULT_FILE_PERM: u16 = 0o644;
pub const DEFAULT_DIR_PERM: u16 = 0o755;

// ============================================================================
// Errors (matching adm-zip/util/errors.js)
// ============================================================================

pub err AdmZipError {
    InvalidFormat,
    InvalidEndHeader,
    InvalidCentralHeader,
    InvalidLocalHeader,
    InvalidEntryName,
    EntryNotFound,
    UnsupportedMethod,
    WrongPassword,
    CrcMismatch,
    DecompressionFailed,
    CompressionFailed,
    PathTraversal,
    FileNotFound,
    IoError,
    EmptyBuffer,
    BufferTooShort,
    OutOfMemory,
}

pub fn errorDescription(e: AdmZipError): []const u8 {
    return switch (e) {
        AdmZipError.InvalidFormat => "Invalid or unsupported zip format. No END header found",
        AdmZipError.InvalidEndHeader => "Invalid END header (bad signature or size)",
        AdmZipError.InvalidCentralHeader => "Invalid CEN header (bad signature)",
        AdmZipError.InvalidLocalHeader => "Invalid LOC header (bad signature)",
        AdmZipError.InvalidEntryName => "Entry name is empty or invalid",
        AdmZipError.EntryNotFound => "Specified entry was not found in archive",
        AdmZipError.UnsupportedMethod => "Unsupported compression method",
        AdmZipError.WrongPassword => "ADM-ZIP: Wrong password for encrypted entry",
        AdmZipError.CrcMismatch => "ADM-ZIP: CRC32 checksum verification failed",
        AdmZipError.DecompressionFailed => "ADM-ZIP: Failed to inflate compressed entry data",
        AdmZipError.CompressionFailed => "ADM-ZIP: Failed to deflate entry data",
        AdmZipError.PathTraversal => "ADM-ZIP: Entry path escapes target extraction directory",
        AdmZipError.FileNotFound => "ADM-ZIP: File or folder does not exist",
        AdmZipError.IoError => "ADM-ZIP: Filesystem I/O error",
        AdmZipError.EmptyBuffer => "ADM-ZIP: Cannot load empty buffer",
        AdmZipError.BufferTooShort => "ADM-ZIP: Buffer shorter than expected header",
        AdmZipError.OutOfMemory => "ADM-ZIP: Out of memory",
    };
}

// ============================================================================
// Little-Endian Binary Helpers
// ============================================================================

pub fn readU16LE(buf: []const u8, offset: usize): u16 {
    if (offset + 2 > buf.len) return 0;
    return (@as(u16, buf[offset])) | (@as(u16, buf[offset + 1]) << 8);
}

pub fn readU32LE(buf: []const u8, offset: usize): u32 {
    if (offset + 4 > buf.len) return 0;
    return (@as(u32, buf[offset])) |
        (@as(u32, buf[offset + 1]) << 8) |
        (@as(u32, buf[offset + 2]) << 16) |
        (@as(u32, buf[offset + 3]) << 24);
}

pub fn readU64LE(buf: []const u8, offset: usize): u64 {
    if (offset + 8 > buf.len) return 0;
    const lo: u64 = readU32LE(buf, offset);
    const hi: u64 = readU32LE(buf, offset + 4);
    return lo | (hi << 32);
}

pub fn writeU16LE(buf: []u8, offset: usize, val: u16) {
    if (offset + 2 > buf.len) return;
    buf[offset] = @truncate(val & 0xff);
    buf[offset + 1] = @truncate((val >> 8) & 0xff);
}

pub fn writeU32LE(buf: []u8, offset: usize, val: u32) {
    if (offset + 4 > buf.len) return;
    buf[offset] = @truncate(val & 0xff);
    buf[offset + 1] = @truncate((val >> 8) & 0xff);
    buf[offset + 2] = @truncate((val >> 16) & 0xff);
    buf[offset + 3] = @truncate((val >> 24) & 0xff);
}

pub fn writeU64LE(buf: []u8, offset: usize, val: u64) {
    writeU32LE(buf, offset, @truncate(val & 0xffffffff));
    writeU32LE(buf, offset + 4, @truncate((val >> 32) & 0xffffffff));
}

// ============================================================================
// DOS Date / Time Conversion
// ============================================================================

pub struct DosDateTime {
    pub year: u16 = 1980,
    pub month: u8 = 1,
    pub day: u8 = 1,
    pub hour: u8 = 0,
    pub minute: u8 = 0,
    pub second: u8 = 0,
}

pub fn decodeDosTime(raw: u32): DosDateTime {
    const time_part: u16 = @truncate(raw & 0xffff);
    const date_part: u16 = @truncate((raw >> 16) & 0xffff);
    const sec: u8 = @truncate((time_part & 0x1f) * 2);
    const min: u8 = @truncate((time_part >> 5) & 0x3f);
    const hr: u8 = @truncate((time_part >> 11) & 0x1f);
    const day: u8 = @truncate(date_part & 0x1f);
    const mon: u8 = @truncate((date_part >> 5) & 0x0f);
    const yr: u16 = @as(u16, @truncate((date_part >> 9) & 0x7f)) + 1980;
    return DosDateTime{
        year: yr,
        month: if (mon == 0) 1 else mon,
        day: if (day == 0) 1 else day,
        hour: hr,
        minute: min,
        second: sec,
    };
}

pub fn encodeDosTime(dt: DosDateTime): u32 {
    const y: u32 = if (dt.year >= 1980) @as(u32, dt.year - 1980) else 0;
    const m: u32 = if (dt.month >= 1 && dt.month <= 12) dt.month else 1;
    const d: u32 = if (dt.day >= 1 && dt.day <= 31) dt.day else 1;
    const h: u32 = if (dt.hour <= 23) dt.hour else 0;
    const min: u32 = if (dt.minute <= 59) dt.minute else 0;
    const s: u32 = if (dt.second <= 59) (dt.second / 2) else 0;
    const date_part: u32 = ((y & 0x7f) << 9) | ((m & 0x0f) << 5) | (d & 0x1f);
    const time_part: u32 = ((h & 0x1f) << 11) | ((min & 0x3f) << 5) | (s & 0x1f);
    return (date_part << 16) | time_part;
}

pub fn defaultDosTimestamp(): u32 {
    return encodeDosTime(DosDateTime{ year: 2024, month: 1, day: 1, hour: 0, minute: 0, second: 0 });
}

// ============================================================================
// FileAttr (matching adm-zip/util/fattr.js)
// ============================================================================

pub struct FileAttr {
    pub directory: bool = false,
    pub readonly: bool = false,
    pub hidden: bool = false,
    pub executable: bool = false,
    pub symlink: bool = false,
    pub permissions: u16 = DEFAULT_FILE_PERM,
    pub external_attr: u32 = 0,

    pub static fn fromExternalAttr(attr: u32, is_directory: bool): FileAttr {
        const unix_mode = (attr >> 16) & 0xffff;
        const dos_attr = attr & 0xff;
        const is_dir = is_directory || ((unix_mode & 0o170000) == 0o040000) || ((dos_attr & DOS_DIR_ATTR) != 0);
        const is_sym = (unix_mode & 0o170000) == 0o120000;
        const perms: u16 = if ((unix_mode & 0o777) != 0) @truncate(unix_mode & 0o777) else (if (is_dir) DEFAULT_DIR_PERM else DEFAULT_FILE_PERM);
        return FileAttr{
            directory: is_dir,
            readonly: (dos_attr & 0x01) != 0,
            hidden: (dos_attr & 0x02) != 0,
            executable: (perms & 0o111) != 0,
            symlink: is_sym,
            permissions: perms,
            external_attr: attr,
        };
    }

    pub static fn forFile(perms: u16): FileAttr {
        const p: u16 = if (perms == 0) DEFAULT_FILE_PERM else (perms & 0o777);
        const ext: u32 = ((UNIX_FILE_MODE | @as(u32, p)) << 16) | DOS_ARCHIVE_ATTR;
        return FileAttr{
            directory: false,
            executable: (p & 0o111) != 0,
            permissions: p,
            external_attr: ext,
        };
    }

    pub static fn forDirectory(perms: u16): FileAttr {
        const p: u16 = if (perms == 0) DEFAULT_DIR_PERM else (perms & 0o777);
        const ext: u32 = ((UNIX_DIR_MODE | @as(u32, p)) << 16) | DOS_DIR_ATTR;
        return FileAttr{
            directory: true,
            executable: true,
            permissions: p,
            external_attr: ext,
        };
    }

    pub fn isFile(): bool {
        return !_.directory && !_.symlink;
    }

    pub fn isDirectory(): bool {
        return _.directory;
    }

    pub fn isSymlink(): bool {
        return _.symlink;
    }
}

// ============================================================================
// CRC32, Path Canonicalization & Zip Slip Sanitization
// ============================================================================

pub fn crc32(data: []const u8): u32 {
    return deflateCrc32(data);
}

pub fn canonicalPath(allocator: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    let parts: std.ArrayList([]const u8) = .empty;
    defer parts.deinit(allocator);
    let i: usize = 0;
    while (i < raw_path.len) {
        while (i < raw_path.len && (raw_path[i] == '/' || raw_path[i] == '\\')) i += 1;
        if (i >= raw_path.len) break;
        let end = i;
        while (end < raw_path.len && raw_path[end] != '/' && raw_path[end] != '\\') end += 1;
        const seg = raw_path[i..end];
        if (strEq(seg, ".")) {
            // skip
        } else if (strEq(seg, "..")) {
            if (parts.items.len > 0) * = parts.pop();
        } else if (seg.len > 0) {
            try parts.append(allocator, seg);
        }
        i = end;
    }
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (idx of 0..parts.items.len) {
        if (idx > 0) try out.append(allocator, '/');
        try out.appendSlice(allocator, parts.items[idx]);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn sanitizePath(allocator: std.mem.Allocator, prefix: []const u8, entry_name: []const u8): ![]u8 {
    if (std.mem.indexOfScalar(u8, entry_name, 0) != null) return AdmZipError.PathTraversal;
    const clean = try canonicalPath(allocator, entry_name);
    defer allocator.free(clean);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let p = prefix;
    while (p.len > 1 && (p[p.len - 1] == '/' || p[p.len - 1] == '\\')) {
        p = p[0 .. p.len - 1];
    }
    try out.appendSlice(allocator, p);
    if (clean.len > 0) {
        if (p.len > 0 && p[p.len - 1] != '/') try out.append(allocator, '/');
        try out.appendSlice(allocator, clean);
    }
    const result = try out.toOwnedSlice(allocator);
    if (p.len > 0 && !startsWith(result, p)) {
        allocator.free(result);
        return AdmZipError.PathTraversal;
    }
    return result;
}

pub fn normalizeEntryName(allocator: std.mem.Allocator, raw: []const u8, force_dir: bool): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let start: usize = 0;
    while (start < raw.len && (raw[start] == '/' || raw[start] == '\\')) start += 1;
    let prev_slash = false;
    let i: usize = start;
    while (i < raw.len) {
        const c = if (raw[i] == '\\') '/' else raw[i];
        if (c == '/') {
            if (!prev_slash) try out.append(allocator, '/');
            prev_slash = true;
        } else {
            try out.append(allocator, c);
            prev_slash = false;
        }
        i += 1;
    }
    if (force_dir && out.items.len > 0 && out.items[out.items.len - 1] != '/') {
        try out.append(allocator, '/');
    }
    return try out.toOwnedSlice(allocator);
}

pub fn ensureParentDirs(allocator: std.mem.Allocator, file_path: []const u8): !void {
    if (slash := std.mem.lastIndexOfScalar(u8, file_path, '/')) {
        if (slash > 0) {
            try makeDirRecursive(allocator, file_path[0..slash]);
        }
    }
}

pub fn makeDirRecursive(allocator: std.mem.Allocator, dir_path: []const u8): !void {
    if (dir_path.len == 0) return;
    if (exists(dir_path)) return;
    let cur: std.ArrayList(u8) = .empty;
    defer cur.deinit(allocator);
    let i: usize = 0;
    if (dir_path[0] == '/') {
        try cur.append(allocator, '/');
        i = 1;
    }
    while (i < dir_path.len) {
        let end = i;
        while (end < dir_path.len && dir_path[end] != '/') end += 1;
        if (end > i) {
            if (cur.items.len > 0 && cur.items[cur.items.len - 1] != '/') {
                try cur.append(allocator, '/');
            }
            try cur.appendSlice(allocator, dir_path[i..end]);
            if (!exists(cur.items)) {
                mkdir(cur.items);
            }
        }
        i = end + 1;
    }
}

pub fn writeFileTo(allocator: std.mem.Allocator, path: []const u8, content: []const u8, overwrite: bool): !bool {
    if (!overwrite && exists(path)) return false;
    try ensureParentDirs(allocator, path);
    writeFileSync(path, content);
    return true;
}

pub fn collectLocalFiles(allocator: std.mem.Allocator, dir_path: []const u8, out: *std.ArrayList([]u8)): !void {
    const entries = readdir(allocator, dir_path);
    defer {
        for (e of entries) allocator.free(e);
        allocator.free(entries);
    }
    for (name of entries) {
        if (strEq(name, ".") || strEq(name, "..")) continue;
        let full: std.ArrayList(u8) = .empty;
        errdefer full.deinit(allocator);
        try full.appendSlice(allocator, dir_path);
        if (dir_path.len > 0 && dir_path[dir_path.len - 1] != '/') try full.append(allocator, '/');
        try full.appendSlice(allocator, name);
        const owned = try full.toOwnedSlice(allocator);
        if (isDir(owned)) {
            defer allocator.free(owned);
            try collectLocalFiles(allocator, owned, out);
        } else {
            try out.append(allocator, owned);
        }
    }
}

pub fn hasTrailingSlash(s: []const u8): bool {
    return endsWith(s, "/") || endsWith(s, "\\");
}

pub fn readLocalFile(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    if (!exists(path)) return AdmZipError.FileNotFound;
    const raw = readFileSync(path);
    return try allocator.dupe(u8, raw);
}
