// Source: crates.io/gzip-header@1.1.0 (https://github.com/oyvindln/gzip-header, MIT/Apache-2.0) | Upstream LOC: 714 -> CP LOC: 727 (101.8%)
//
// A library to decode and encode headers for the gzip format (RFC 1952).
// Also contains a reader abstraction over a CRC-32 checksum hasher.
// Based on the gzip header functionality in flate2, ported 1:1 from crates.io/gzip-header@1.1.0.

const std = @import("std");
import { Crc, CrcReader, SliceReader, ReaderError, crc32Update } from "./crc_reader.cp";

export { Crc, CrcReader, SliceReader, ReaderError, crc32Update } from "./crc_reader.cp";

/// Header flag bit: CRC16 for the gzip header is present.
pub const FHCRC: u8 = 1 << 1;
/// Header flag bit: optional extra field is present.
pub const FEXTRA: u8 = 1 << 2;
/// Header flag bit: original file name (NUL-terminated) is present.
pub const FNAME: u8 = 1 << 3;
/// Header flag bit: file comment (NUL-terminated) is present.
pub const FCOMMENT: u8 = 1 << 4;

/// Errors returned while decoding or encoding gzip headers.
pub err GzError {
    /// Invalid gzip magic bytes or unsupported compression method.
    InvalidHeader,
    /// Corrupt gzip stream whose header CRC16 does not match.
    CorruptChecksum,
    /// Unexpected end of input while reading the header.
    UnexpectedEof,
    /// Filename or comment contained an interior NUL byte.
    InteriorNulByte,
}

/// An enum describing the different OS types described in the gzip format.
/// See RFC 1952 (additionally, `Apple = 19` is defined in zlib).
pub enum FileSystemType {
    /// MS-DOS / old FAT filesystem (0)
    Fat,
    Amiga,
    Vms,
    Unix,
    Vcms,
    AtariTos,
    Hpfs,
    /// Used for Apple platforms. Newer encoders may use 19 instead for modern systems.
    Macintosh,
    Zsystem,
    Cpm,
    /// Used for Windows/NTFS in zlib > 1.2.11, or TOPS-20 in older specs.
    Tops20OrNTFS,
    /// Used for Windows platforms for older zlib versions and other encoders.
    NTFS,
    SmsQdos,
    Riscos,
    /// Newer FAT filesystems (i.e. FAT32).
    Vfat,
    Mvs,
    Beos,
    TandemNsk,
    Theos,
    /// Modern Apple platforms (defined in zlib zutil.h).
    Apple,
    /// Unknown or unset (255).
    Unknown,

    /// Get the raw byte value of this `FileSystemType` variant.
    fn asU8(): u8 {
        switch (_) {
            .Fat => return 0,
            .Amiga => return 1,
            .Vms => return 2,
            .Unix => return 3,
            .Vcms => return 4,
            .AtariTos => return 5,
            .Hpfs => return 6,
            .Macintosh => return 7,
            .Zsystem => return 8,
            .Cpm => return 9,
            .Tops20OrNTFS => return 10,
            .NTFS => return 11,
            .SmsQdos => return 12,
            .Riscos => return 13,
            .Vfat => return 14,
            .Mvs => return 15,
            .Beos => return 16,
            .TandemNsk => return 17,
            .Theos => return 18,
            .Apple => return 19,
            .Unknown => return 255,
        }
    }

    /// Get the corresponding `FileSystemType` value from a raw byte.
    /// Returns `FileSystemType.Unknown` (255) for any value > 19.
    static fn fromU8(value: u8): FileSystemType {
        switch (value) {
            0 => return .Fat,
            1 => return .Amiga,
            2 => return .Vms,
            3 => return .Unix,
            4 => return .Vcms,
            5 => return .AtariTos,
            6 => return .Hpfs,
            7 => return .Macintosh,
            8 => return .Zsystem,
            9 => return .Cpm,
            10 => return .Tops20OrNTFS,
            11 => return .NTFS,
            12 => return .SmsQdos,
            13 => return .Riscos,
            14 => return .Vfat,
            15 => return .Mvs,
            16 => return .Beos,
            17 => return .TandemNsk,
            18 => return .Theos,
            19 => return .Apple,
            else => return .Unknown,
        }
    }

    /// Human-readable description matching upstream `Display`.
    fn displayStr(): []const u8 {
        switch (_) {
            .Fat => return "FAT filesystem (MS-DOS, OS/2, NT/Win32)",
            .Amiga => return "Amiga",
            .Vms => return "VMS or OpenVMS",
            .Unix => return "Unix type system/Linux",
            .Vcms => return "VM/CMS",
            .AtariTos => return "Atari TOS",
            .Hpfs => return "HPFS filesystem (OS/2, NT)",
            .Macintosh => return "Macintosh operating system (Classic Mac OS, OS/X, macOS, iOS etc.)",
            .Zsystem => return "Z-System",
            .Cpm => return "CP/M",
            .Tops20OrNTFS => return "NTFS (New zlib versions) or TOPS-20",
            .NTFS => return "NTFS",
            .SmsQdos => return "SMS/QDOS",
            .Riscos => return "Acorn RISC OS",
            .Vfat => return "VFAT file system (Win95, NT)",
            .Mvs => return "MVS or PRIMOS",
            .Beos => return "BeOS",
            .TandemNsk => return "Tandem/NSK",
            .Theos => return "THEOS",
            .Apple => return "macOS, OS/X, iOS or watchOS",
            .Unknown => return "Unknown or unset",
        }
    }
}

/// Valid values for the extra flag (`XFL`) in the gzip specification.
///
/// For deflate, this is a hint indicating the compression level used by the encoder.
pub enum ExtraFlags {
    Default,
    MaximumCompression,
    FastestCompression,

    /// Get the corresponding `ExtraFlags` value from a raw byte.
    /// Returns `ExtraFlags.Default` (0) for values other than 2 and 4.
    static fn fromU8(value: u8): ExtraFlags {
        switch (value) {
            2 => return .MaximumCompression,
            4 => return .FastestCompression,
            else => return .Default,
        }
    }

    /// Get the raw byte value of this `ExtraFlags` variant.
    fn asU8(): u8 {
        switch (_) {
            .Default => return 0,
            .MaximumCompression => return 2,
            .FastestCompression => return 4,
        }
    }

    /// Human-readable description matching upstream `Display`.
    fn displayStr(): []const u8 {
        switch (_) {
            .Default => return "No extra flags (Default) or unknown.",
            .MaximumCompression => return "Maximum compression algorithm (DEFLATE).",
            .FastestCompression => return "Fastest compression algorithm (DEFLATE)",
        }
    }
}

/// Returns the default `FileSystemType` for the current compilation target OS.
pub fn defaultHostOs(): FileSystemType {
    const builtin = @import("builtin");
    switch (builtin.os.tag) {
        .linux | .freebsd | .dragonfly | .netbsd | .openbsd | .illumos => return .Unix,
        .macos => return .Apple,
        .windows => return .Tops20OrNTFS,
        else => return .Unknown,
    }
}

/// A builder structure to create a new gzip header.
///
/// This structure controls header configuration options such as the filename,
/// comment, extra bytes, mtime, OS, and extra flags.
pub struct GzBuilder {
    extra_bytes: ([]const u8)?;
    filename_bytes: ([]const u8)?;
    comment_bytes: ([]const u8)?;
    mtime_val: u32;
    os_val: FileSystemType?;
    xfl_val: ExtraFlags;

    /// Create a new blank builder with no header fields set by default.
    pub static fn new(): GzBuilder {
        return GzBuilder {
            extra_bytes: null,
            filename_bytes: null,
            comment_bytes: null,
            mtime_val: 0,
            os_val: null,
            xfl_val: ExtraFlags.Default,
        };
    }

    /// Configure the `mtime` field in the gzip header.
    pub fn mtime(*_, mtime_sec: u32): *GzBuilder {
        _.mtime_val = mtime_sec;
        return _;
    }

    /// Configure the `extra` field in the gzip header.
    pub fn extra(*_, data: []const u8): *GzBuilder {
        _.extra_bytes = data;
        return _;
    }

    /// Configure the `filename` field in the gzip header.
    /// Returns `GzError.InteriorNulByte` if `name` contains a 0 byte.
    pub fn filename(*_, name: []const u8): (*GzBuilder)! {
        for (b of name) {
            if (b == 0) {
                return GzError.InteriorNulByte;
            }
        }
        _.filename_bytes = name;
        return _;
    }

    /// Configure the `comment` field in the gzip header.
    /// Returns `GzError.InteriorNulByte` if `text` contains a 0 byte.
    pub fn comment(*_, text: []const u8): (*GzBuilder)! {
        for (b of text) {
            if (b == 0) {
                return GzError.InteriorNulByte;
            }
        }
        _.comment_bytes = text;
        return _;
    }

    /// Configure the `os` field in the gzip header.
    /// Defaults to the host OS if not set explicitly.
    pub fn os(*_, fs_type: FileSystemType): *GzBuilder {
        _.os_val = fs_type;
        return _;
    }

    /// Configure the `xfl` field in the gzip header.
    /// The default is `ExtraFlags.Default`.
    pub fn xfl(*_, flags: ExtraFlags): *GzBuilder {
        _.xfl_val = flags;
        return _;
    }

    /// Transforms this builder into a raw gzip header byte slice, setting `XFL` to `lvl`.
    pub fn intoHeaderXfl(*_, alloc: std.mem.Allocator, lvl: ExtraFlags): []u8! {
        _.xfl_val = lvl;
        return try _.intoHeader(alloc);
    }

    /// Transforms this builder into a raw gzip header byte slice without header CRC16.
    pub fn intoHeader(alloc: std.mem.Allocator): []u8! {
        return try _.intoHeaderInner(alloc, false);
    }

    /// Transforms this builder into a raw gzip header byte slice with header CRC16 (`FHCRC`).
    pub fn intoHeaderWithChecksum(alloc: std.mem.Allocator): []u8! {
        return try _.intoHeaderInner(alloc, true);
    }

    /// Internal header encoder supporting optional `FHCRC` 16-bit header checksum.
    pub fn intoHeaderInner(alloc: std.mem.Allocator, use_crc: bool): []u8! {
        const resolved_os = _.os_val ?? defaultHostOs();
        let flg: u8 = 0;
        if (use_crc) {
            flg |= FHCRC;
        }
        let header = std.ArrayList(u8).empty;
        errdefer header.deinit(alloc);
        try header.appendNTimes(alloc, 0, 10);

        if (v := _.extra_bytes) {
            flg |= FEXTRA;
            try header.append(alloc, @as(u8, @truncate(v.len)));
            try header.append(alloc, @as(u8, @truncate(v.len >> 8)));
            try header.appendSlice(alloc, v);
        }

        if (fname := _.filename_bytes) {
            flg |= FNAME;
            try header.appendSlice(alloc, fname);
            try header.append(alloc, 0);
        }

        if (cmt := _.comment_bytes) {
            flg |= FCOMMENT;
            try header.appendSlice(alloc, cmt);
            try header.append(alloc, 0);
        }

        header.items[0] = 0x1F;
        header.items[1] = 0x8B;
        header.items[2] = 8;
        header.items[3] = flg;
        header.items[4] = @as(u8, @truncate(_.mtime_val));
        header.items[5] = @as(u8, @truncate(_.mtime_val >> 8));
        header.items[6] = @as(u8, @truncate(_.mtime_val >> 16));
        header.items[7] = @as(u8, @truncate(_.mtime_val >> 24));
        header.items[8] = _.xfl_val.asU8();
        header.items[9] = resolved_os.asU8();

        if (use_crc) {
            let crc = Crc.new();
            crc.update(header.items);
            const checksum: u16 = @as(u16, @truncate(crc.sum()));
            try header.append(alloc, @as(u8, @truncate(checksum)));
            try header.append(alloc, @as(u8, @truncate(checksum >> 8)));
        }

        return try header.toOwnedSlice(alloc);
    }
}

/// A structure representing the raw header of a gzip stream.
///
/// The header can contain metadata about the file that was compressed, if present.
pub struct GzHeader {
    alloc: std.mem.Allocator;
    extra_buf: ([]u8)?;
    filename_buf: ([]u8)?;
    comment_buf: ([]u8)?;
    mtime_val: u32;
    os_val: u8;
    xfl_val: u8;

    /// Releases any heap-allocated fields owned by this header.
    pub fn deinit(*_) {
        if (b := _.extra_buf) {
            unsafe { _.alloc.free(b); }
            _.extra_buf = null;
        }
        if (b := _.filename_buf) {
            unsafe { _.alloc.free(b); }
            _.filename_buf = null;
        }
        if (b := _.comment_buf) {
            unsafe { _.alloc.free(b); }
            _.comment_buf = null;
        }
    }

    /// Returns the `filename` field of this gzip header, if present.
    pub fn filename(): ([]const u8)? {
        if (b := _.filename_buf) {
            return b;
        }
        return null;
    }

    /// Returns the `extra` field of this gzip header, if present.
    pub fn extra(): ([]const u8)? {
        if (b := _.extra_buf) {
            return b;
        }
        return null;
    }

    /// Returns the `comment` field of this gzip stream's header, if present.
    pub fn comment(): ([]const u8)? {
        if (b := _.comment_buf) {
            return b;
        }
        return null;
    }

    /// Returns the `mtime` field of this gzip header (Unix timestamp in seconds, 0 = unset).
    pub fn mtime(): u32 {
        return _.mtime_val;
    }

    /// Returns the `mtime` field as seconds since Unix epoch if non-zero, or `null` if unset.
    pub fn mtimeAsDatetime(): u64? {
        if (_.mtime_val == 0) {
            return null;
        }
        return @as(u64, _.mtime_val);
    }

    /// Returns the `os` field of this gzip stream's header.
    pub fn os(): u8 {
        return _.os_val;
    }

    /// Returns the `xfl` field of this gzip stream's header.
    pub fn xfl(): u8 {
        return _.xfl_val;
    }

    /// Checks structural equality between two `GzHeader` instances.
    pub fn eql(other: GzHeader): bool {
        if (_.mtime_val != other.mtime_val || _.os_val != other.os_val || _.xfl_val != other.xfl_val) {
            return false;
        }
        if (!optSliceEql(_.filename(), other.filename())) {
            return false;
        }
        if (!optSliceEql(_.comment(), other.comment())) {
            return false;
        }
        return optSliceEql(_.extra(), other.extra());
    }

    /// Formats the contents of the header matching upstream `Display`.
    pub fn toDisplayString(alloc: std.mem.Allocator): []u8! {
        const fname = _.filename() ?? "(Not set)";
        const cmt = _.comment() ?? "(Not set)";
        const os_str = FileSystemType.fromU8(_.os_val).displayStr();
        const xfl_str = ExtraFlags.Default.displayStr();
        if (ex := _.extra()) {
            return try std.fmt.allocPrint(
                alloc,
                "Filename: {s}\nComment: {s}\nExtra: {any}\nmtime: {d}\nos: {s}\nxfl: {s}",
                .{ fname, cmt, ex, _.mtime_val, os_str, xfl_str },
            );
        }
        return try std.fmt.allocPrint(
            alloc,
            "Filename: {s}\nComment: {s}\nExtra: None\nmtime: {d}\nos: {s}\nxfl: {s}",
            .{ fname, cmt, _.mtime_val, os_str, xfl_str },
        );
    }
}

fn optSliceEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (sa := a) {
        if (sb := b) {
            return std.mem.eql(u8, sa, sb);
        }
        return false;
    }
    return b == null;
}

/// Try to read a little-endian `u16` from the provided reader.
pub fn readLeU16(r: auto): u16! {
    let b: [2]u8 = [0, 0];
    try r.readExact(b[0..2]);
    return @as(u16, b[0]) | (@as(u16, b[1]) << 8);
}

/// Try to read a gzip header from the provided reader.
///
/// Returns a `GzHeader` with the fields filled out if successful, or `GzError.InvalidHeader` /
/// `GzError.CorruptChecksum` / `GzError.UnexpectedEof` on failure.
pub fn readGzHeader(alloc: std.mem.Allocator, r: auto): GzHeader! {
    let crc_reader = CrcReader(@TypeOf(r.*)).new(r.*);
    defer r.* = crc_reader.intoInner();

    let header: [10]u8 = [0; 10];
    crc_reader.readExact(header[0..10]) catch return GzError.UnexpectedEof;

    // `ID1` and `ID2` are fixed values to identify a gzip file.
    const id1 = header[0];
    const id2 = header[1];
    if (id1 != 0x1F || id2 != 0x8B) {
        return GzError.InvalidHeader;
    }
    // `CM` describes the compression method. Currently only method 8 (DEFLATE) is specified.
    const cm = header[2];
    if (cm != 8) {
        return GzError.InvalidHeader;
    }

    const flg = header[3];
    const mtime_val = @as(u32, header[4])
        | (@as(u32, header[5]) << 8)
        | (@as(u32, header[6]) << 16)
        | (@as(u32, header[7]) << 24);
    const xfl_val = header[8];
    const os_val = header[9];

    let extra_buf: ([]u8)? = null;
    errdefer {
        if (b := extra_buf) {
            unsafe { alloc.free(b); }
        }
    }
    if ((flg & FEXTRA) != 0) {
        const xlen = readLeU16(*crc_reader) catch return GzError.UnexpectedEof;
        const buf = try unsafe { alloc.alloc(u8, @as(usize, xlen)) };
        crc_reader.readExact(buf) catch {
            unsafe { alloc.free(buf); }
            return GzError.UnexpectedEof;
        };
        extra_buf = buf;
    }

    let filename_buf: ([]u8)? = null;
    errdefer {
        if (b := filename_buf) {
            unsafe { alloc.free(b); }
        }
    }
    if ((flg & FNAME) != 0) {
        let list = std.ArrayList(u8).empty;
        errdefer list.deinit(alloc);
        while (true) {
            const byte = crc_reader.readByte() catch return GzError.UnexpectedEof;
            if (byte == 0) {
                break;
            }
            try list.append(alloc, byte);
        }
        filename_buf = try list.toOwnedSlice(alloc);
    }

    let comment_buf: ([]u8)? = null;
    errdefer {
        if (b := comment_buf) {
            unsafe { alloc.free(b); }
        }
    }
    if ((flg & FCOMMENT) != 0) {
        let list = std.ArrayList(u8).empty;
        errdefer list.deinit(alloc);
        while (true) {
            const byte = crc_reader.readByte() catch return GzError.UnexpectedEof;
            if (byte == 0) {
                break;
            }
            try list.append(alloc, byte);
        }
        comment_buf = try list.toOwnedSlice(alloc);
    }

    // If `FHCRC` is set, validate the 2-byte CRC16 checksum of the header bytes.
    if ((flg & FHCRC) != 0) {
        const calced_crc: u16 = @as(u16, @truncate(crc_reader.crc().sum()));
        const stored_crc = readLeU16(*crc_reader) catch return GzError.UnexpectedEof;
        if (calced_crc != stored_crc) {
            return GzError.CorruptChecksum;
        }
    }

    return GzHeader {
        alloc: alloc,
        extra_buf: extra_buf,
        filename_buf: filename_buf,
        comment_buf: comment_buf,
        mtime_val: mtime_val,
        os_val: os_val,
        xfl_val: xfl_val,
    };
}

/// Convenience helper to read a gzip header directly from a byte slice.
pub fn readGzHeaderFromSlice(alloc: std.mem.Allocator, data: []const u8): GzHeader! {
    let reader = SliceReader.new(data);
    return try readGzHeader(alloc, *reader);
}
