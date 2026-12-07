// CFB format constants, core enums, error set, sector diagnostics, and OLE2 GUID/CLSID (Uuid16).

const std = @import("std");
import { bytesEq, readU16LE, readU32LE, writeU16LE, writeU32LE } from "cap:bin";
import { hexVal, hexCharUpper, hexCharLower } from "cap:ascii";

// ========================================================================= //
// Core CFB Format Constants (MS-CFB Specification)
// ========================================================================= //

/// Length of the CFB file header, in bytes.
pub const HEADER_LEN: usize = 512;

/// Length of a single directory entry, in bytes.
pub const DIR_ENTRY_LEN: usize = 128;

/// Number of initial DIFAT entries stored directly inside the 512-byte header.
pub const NUM_DIFAT_ENTRIES_IN_HEADER: usize = 109;

/// 8-byte CFB signature magic number (`D0 CF 11 E0 A1 B1 1A E1`).
pub const MAGIC_NUMBER: [8]u8 = [0xd0, 0xcf, 0x11, 0xe0, 0xa1, 0xb1, 0x1a, 0xe1];

/// Standard CFB minor version (`0x003E`).
pub const MINOR_VERSION: u16 = 0x003e;

/// Little-endian byte order mark (`0xFFFE`).
pub const BYTE_ORDER_MARK: u16 = 0xfffe;

/// Bit shift for mini-sector size (`1 << 6 == 64` bytes).
pub const MINI_SECTOR_SHIFT: u16 = 6;

/// Size of a mini-sector in bytes (64 bytes).
pub const MINI_SECTOR_LEN: usize = 64;

/// Maximum byte length of a stream stored in the mini-stream (4096 bytes).
/// Streams strictly smaller than this cutoff are placed in the mini-stream.
pub const MINI_STREAM_CUTOFF: u32 = 4096;

/// Default maximum internal buffer size for `Stream` (1 MiB).
pub const DEFAULT_STREAM_MAX_BUFFER_SIZE: usize = 1024 * 1024;

// Constants for FAT / MiniFAT / DIFAT sector entries:

/// Highest valid regular sector index (`0xFFFFFFFA`).
pub const MAX_REGULAR_SECTOR: u32 = 0xfffffffa;

/// Reserved invalid sector marker (`0xFFFFFFFB`).
pub const INVALID_SECTOR: u32 = 0xfffffffb;

/// Marks a sector containing DIFAT entries (`0xFFFFFFFC`).
pub const DIFAT_SECTOR: u32 = 0xfffffffc;

/// Marks a sector containing FAT entries (`0xFFFFFFFD`).
pub const FAT_SECTOR: u32 = 0xfffffffd;

/// Marks the end of a sector or mini-sector chain (`0xFFFFFFFE`).
pub const END_OF_CHAIN: u32 = 0xfffffffe;

/// Marks an unallocated / free sector (`0xFFFFFFFF`).
pub const FREE_SECTOR: u32 = 0xffffffff;

// Constants for directory entries:

/// Canonical name of the root storage directory entry.
pub const ROOT_DIR_NAME: string = "Root Entry";

/// Maximum number of UTF-16 code units in a directory entry name (excluding NUL).
pub const MAX_NAME_LEN: usize = 31;

/// Raw object type byte: unallocated directory entry.
pub const OBJ_TYPE_UNALLOCATED: u8 = 0;

/// Raw object type byte: storage (directory) object.
pub const OBJ_TYPE_STORAGE: u8 = 1;

/// Raw object type byte: stream (file) object.
pub const OBJ_TYPE_STREAM: u8 = 2;

/// Raw object type byte: root storage object.
pub const OBJ_TYPE_ROOT: u8 = 5;

/// Raw red-black tree node color byte: red.
pub const COLOR_RED: u8 = 0;

/// Raw red-black tree node color byte: black.
pub const COLOR_BLACK: u8 = 1;

/// Stream ID of the root directory entry (always 0).
pub const ROOT_STREAM_ID: u32 = 0;

/// Highest valid regular stream ID (`0xFFFFFFFA`).
pub const MAX_REGULAR_STREAM_ID: u32 = 0xfffffffa;

/// Sentinel stream ID meaning "no sibling / no child" (`0xFFFFFFFF`).
pub const NO_STREAM: u32 = 0xffffffff;

// ========================================================================= //
// Error Set
// ========================================================================= //

/// Comprehensive error set for CFB parsing, validation, and mutation.
pub err CfbError {
    InvalidMagic,
    InvalidByteOrderMark,
    UnsupportedVersion,
    InvalidSectorShift,
    InvalidMiniSectorShift,
    InvalidNumDirSectors,
    InvalidMiniStreamCutoff,
    InvalidDifatEntry,
    InvalidFatEntry,
    InvalidMiniFatEntry,
    MalformedHeader,
    MalformedFat,
    MalformedMiniFat,
    MalformedDirectory,
    MalformedDirEntry,
    InvalidPath,
    InvalidName,
    NameTooLong,
    InvalidUtf16,
    NotFound,
    AlreadyExists,
    NotAStorage,
    NotAStream,
    StorageNotEmpty,
    CannotRemoveRoot,
    SharedStream,
    SeekOutOfBounds,
    UnexpectedEof,
    SectorOutOfBounds,
    DuplicateSector,
    LoopInChain,
    FileTooSmall,
    FileTooLarge,
    InvalidUuid,
    OutOfMemory,
}

// ========================================================================= //
// Ordering
// ========================================================================= //

/// Three-way comparison result.
pub enum Ordering {
    Less,
    Equal,
    Greater,

    pub fn isLess(): bool {
        return _ == .Less;
    }

    pub fn isEqual(): bool {
        return _ == .Equal;
    }

    pub fn isGreater(): bool {
        return _ == .Greater;
    }

    pub fn reverse(): Ordering {
        return switch (_) {
            .Less => .Greater,
            .Equal => .Equal,
            .Greater => .Less,
        };
    }
}

// ========================================================================= //
// SeekFrom
// ========================================================================= //

/// Enumeration of possible methods to seek within a stream or sector chain.
pub union(enum) SeekFrom {
    /// Sets the offset to the provided number of bytes from the start.
    Start: u64,
    /// Sets the offset to the size of this object plus the specified number of bytes.
    End: i64,
    /// Sets the offset to the current position plus the specified number of bytes.
    Current: i64,
}

// ========================================================================= //
// Color
// ========================================================================= //

/// The "color" of a directory entry (used for maintaining a red-black tree).
pub enum Color {
    Red,
    Black,

    /// Encodes this color to its MS-CFB single-byte representation.
    pub fn asByte(): u8 {
        return switch (_) {
            .Red => COLOR_RED,
            .Black => COLOR_BLACK,
        };
    }

    /// Decodes a color from its MS-CFB single-byte representation.
    pub static fn fromByte(byte: u8): Color? {
        if (byte == COLOR_RED) return .Red;
        if (byte == COLOR_BLACK) return .Black;
        return null;
    }

    /// Returns true if this color is red.
    pub fn isRed(): bool {
        return _ == .Red;
    }

    /// Returns true if this color is black.
    pub fn isBlack(): bool {
        return _ == .Black;
    }

    /// Returns the opposite red-black tree color.
    pub fn opposite(): Color {
        return switch (_) {
            .Red => .Black,
            .Black => .Red,
        };
    }
}

// ========================================================================= //
// ObjType
// ========================================================================= //

/// The type of a directory entry in a compound file.
pub enum ObjType {
    Unallocated,
    Storage,
    Stream,
    Root,

    /// Encodes this object type to its MS-CFB single-byte representation.
    pub fn asByte(): u8 {
        return switch (_) {
            .Unallocated => OBJ_TYPE_UNALLOCATED,
            .Storage => OBJ_TYPE_STORAGE,
            .Stream => OBJ_TYPE_STREAM,
            .Root => OBJ_TYPE_ROOT,
        };
    }

    /// Decodes an object type from its MS-CFB single-byte representation.
    pub static fn fromByte(byte: u8): ObjType? {
        if (byte == OBJ_TYPE_UNALLOCATED) return .Unallocated;
        if (byte == OBJ_TYPE_STORAGE) return .Storage;
        if (byte == OBJ_TYPE_STREAM) return .Stream;
        if (byte == OBJ_TYPE_ROOT) return .Root;
        return null;
    }

    /// Returns true if this object type represents a stream.
    pub fn isStream(): bool {
        return _ == .Stream;
    }

    /// Returns true if this object type represents a storage (including root).
    pub fn isStorage(): bool {
        return _ == .Storage || _ == .Root;
    }

    /// Returns true if this object type is the root storage.
    pub fn isRoot(): bool {
        return _ == .Root;
    }

    /// Returns true if this directory entry is allocated.
    pub fn isAllocated(): bool {
        return _ != .Unallocated;
    }
}

// ========================================================================= //
// Version
// ========================================================================= //

/// The CFB format version to use.
pub enum Version {
    /// Version 3, which uses 512-byte sectors and 32-bit stream lengths.
    V3,
    /// Version 4, which uses 4096-byte sectors and 64-bit stream lengths.
    V4,

    /// Returns the version enum for the given major version number, or `null`.
    pub static fn fromNumber(num: u16): Version? {
        if (num == 3) return .V3;
        if (num == 4) return .V4;
        return null;
    }

    /// Returns the numeric major version (3 or 4).
    pub fn number(): u16 {
        return switch (_) {
            .V3 => 3,
            .V4 => 4,
        };
    }

    /// Returns the sector shift used in this version (9 for V3, 12 for V4).
    pub fn sectorShift(): u16 {
        return switch (_) {
            .V3 => 9,
            .V4 => 12,
        };
    }

    /// Returns the length of sectors used in this version (512 for V3, 4096 for V4).
    pub fn sectorLen(): usize {
        return switch (_) {
            .V3 => 512,
            .V4 => 4096,
        };
    }

    /// Returns the bitmask used for reading stream lengths in this version.
    pub fn streamLenMask(): u64 {
        return switch (_) {
            .V3 => 0xffffffff,
            .V4 => 0xffffffffffffffff,
        };
    }

    /// Returns the number of 128-byte directory entries per sector.
    pub fn dirEntriesPerSector(): usize {
        return _.sectorLen() / DIR_ENTRY_LEN;
    }

    /// Returns the number of 32-bit FAT / MiniFAT entries per sector.
    pub fn fatEntriesPerSector(): usize {
        return _.sectorLen() / 4;
    }

    /// Returns the number of FAT sector pointers per DIFAT sector (last u32 is next DIFAT link).
    pub fn difatEntriesPerSector(): usize {
        return (_.sectorLen() - 4) / 4;
    }

    /// Returns the number of 64-byte mini-sectors that fit inside one regular sector.
    pub fn miniSectorsPerSector(): usize {
        return _.sectorLen() / MINI_SECTOR_LEN;
    }
}

// ========================================================================= //
// Validation
// ========================================================================= //

/// A parsing validation strategy.
pub enum Validation {
    /// As much as possible, spec violations will be ignored or repaired when parsing.
    Permissive,
    /// Any violation of the MS-CFB spec will be treated as an error when parsing.
    Strict,

    /// Returns true for `Strict` validation, false otherwise.
    pub fn isStrict(): bool {
        return _ == .Strict;
    }

    /// Returns true for `Permissive` validation, false otherwise.
    pub fn isPermissive(): bool {
        return _ == .Permissive;
    }
}

// ========================================================================= //
// Sector Run-Length Diagnostic Helper (ported from consts::prettify)
// ========================================================================= //

/// Inclusive range of consecutive sector IDs.
pub struct SectorRange {
    start: u32,
    end: u32,
}

/// Compact run-length representation of a FAT / DIFAT sector entry sequence.
pub union(enum) SectorSpan {
    Free: usize,
    End: u8,
    Fat: usize,
    Difat: usize,
    Range: SectorRange,

    /// Wraps a single raw FAT/DIFAT u32 value into a `SectorSpan`.
    pub static fn fromRaw(val: u32): SectorSpan {
        if (val == END_OF_CHAIN) return SectorSpan{ .End = 0 };
        if (val == FREE_SECTOR) return SectorSpan{ .Free = 1 };
        if (val == DIFAT_SECTOR) return SectorSpan{ .Difat = 1 };
        if (val == FAT_SECTOR) return SectorSpan{ .Fat = 1 };
        return SectorSpan{ .Range = SectorRange{ start: val, end: val } };
    }
}

/// Compresses a slice of raw sector IDs into run-length encoded `SectorSpan` items.
pub fn prettifySectors(alloc: std.mem.Allocator, sectors: []const u32): !std.ArrayList(SectorSpan) {
    let out: std.ArrayList(SectorSpan) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < sectors.len) : (i += 1) {
        const s = sectors[i];
        if (s == END_OF_CHAIN) {
            try out.append(alloc, SectorSpan{ .End = 0 });
        } else if (s == FREE_SECTOR) {
            if (out.items.len > 0) {
                switch (out.items[out.items.len - 1]) {
                    .Free => |n| {
                        out.items[out.items.len - 1] = SectorSpan{ .Free = n + 1 };
                        continue;
                    },
                    else => {},
                }
            }
            try out.append(alloc, SectorSpan{ .Free = 1 });
        } else if (s == DIFAT_SECTOR) {
            if (out.items.len > 0) {
                switch (out.items[out.items.len - 1]) {
                    .Difat => |n| {
                        out.items[out.items.len - 1] = SectorSpan{ .Difat = n + 1 };
                        continue;
                    },
                    else => {},
                }
            }
            try out.append(alloc, SectorSpan{ .Difat = 1 });
        } else if (s == FAT_SECTOR) {
            if (out.items.len > 0) {
                switch (out.items[out.items.len - 1]) {
                    .Fat => |n| {
                        out.items[out.items.len - 1] = SectorSpan{ .Fat = n + 1 };
                        continue;
                    },
                    else => {},
                }
            }
            try out.append(alloc, SectorSpan{ .Fat = 1 });
        } else {
            if (out.items.len > 0) {
                switch (out.items[out.items.len - 1]) {
                    .Range => |r| {
                        if (r.end + 1 == s) {
                            out.items[out.items.len - 1] = SectorSpan{
                                .Range = SectorRange{ start: r.start, end: s },
                            };
                            continue;
                        }
                    },
                    else => {},
                }
            }
            try out.append(alloc, SectorSpan{ .Range = SectorRange{ start: s, end: s } });
        }
    }
    return out;
}

// ========================================================================= //
// Uuid16 (128-bit CLSID / GUID with OLE2 mixed-endian binary serialization)
// ========================================================================= //

/// Fields of a 128-bit UUID/CLSID in standard RFC 4122 / COM GUID layout.
pub struct UuidFields {
    d1: u32,
    d2: u16,
    d3: u16,
    d4: [8]u8,
}

/// A 16-byte UUID / COM CLSID stored in canonical RFC 4122 big-endian byte order.
/// When serialized to/from a CFB directory entry (`readClsid` / `writeClsid`),
/// `d1`, `d2`, and `d3` are encoded in little-endian per the MS-CFB specification.
pub struct Uuid16 {
    bytes: [16]u8,

    /// Returns the all-zero nil UUID (`00000000-0000-0000-0000-000000000000`).
    pub static fn nil(): Uuid16 {
        return Uuid16{ bytes: [0; 16] };
    }

    /// Constructs a `Uuid16` from 16 canonical big-endian bytes.
    pub static fn fromBytes(b: [16]u8): Uuid16 {
        return Uuid16{ bytes: b };
    }

    /// Constructs a `Uuid16` from RFC 4122 / COM GUID fields (`d1`, `d2`, `d3`, `d4`).
    pub static fn fromFields(d1: u32, d2: u16, d3: u16, d4: [8]u8): Uuid16 {
        let out: [16]u8 = [0; 16];
        out[0] = ((d1 >> 24) & 0xff) as u8;
        out[1] = ((d1 >> 16) & 0xff) as u8;
        out[2] = ((d1 >> 8) & 0xff) as u8;
        out[3] = (d1 & 0xff) as u8;
        out[4] = ((d2 >> 8) & 0xff) as u8;
        out[5] = (d2 & 0xff) as u8;
        out[6] = ((d3 >> 8) & 0xff) as u8;
        out[7] = (d3 & 0xff) as u8;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            out[8 + i] = d4[i];
        }
        return Uuid16{ bytes: out };
    }

    /// Extracts the RFC 4122 / COM GUID fields (`d1`, `d2`, `d3`, `d4`).
    pub fn asFields(): UuidFields {
        const d1: u32 = ((_.bytes[0] as u32) << 24)
            | ((_.bytes[1] as u32) << 16)
            | ((_.bytes[2] as u32) << 8)
            | (_.bytes[3] as u32);
        const d2: u16 = ((_.bytes[4] as u16) << 8) | (_.bytes[5] as u16);
        const d3: u16 = ((_.bytes[6] as u16) << 8) | (_.bytes[7] as u16);
        let d4: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            d4[i] = _.bytes[8 + i];
        }
        return UuidFields{ d1: d1, d2: d2, d3: d3, d4: d4 };
    }

    /// Returns true if all 16 bytes are zero.
    pub fn isNil(): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.bytes[i] != 0) return false;
        }
        return true;
    }

    /// Returns true if two UUIDs are byte-identical.
    pub fn eql(other: Uuid16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.bytes[i] != other.bytes[i]) return false;
        }
        return true;
    }

    /// Reads a 16-byte COM/OLE2 mixed-endian CLSID from `src` at `offset`.
    pub static fn readClsid(src: []const u8, offset: usize): !Uuid16 {
        if (offset + 16 > src.len) return CfbError.UnexpectedEof;
        const d1 = readU32LE(src, offset) ?? return CfbError.UnexpectedEof;
        const d2 = readU16LE(src, offset + 4) ?? return CfbError.UnexpectedEof;
        const d3 = readU16LE(src, offset + 6) ?? return CfbError.UnexpectedEof;
        let d4: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            d4[i] = src[offset + 8 + i];
        }
        return Uuid16.fromFields(d1, d2, d3, d4);
    }

    /// Writes this UUID in COM/OLE2 mixed-endian CLSID format into `dst` at `offset`.
    pub fn writeClsid(dst: []u8, offset: usize): !void {
        if (offset + 16 > dst.len) return CfbError.UnexpectedEof;
        const f = _.asFields();
        * = writeU32LE(dst, offset, f.d1);
        * = writeU16LE(dst, offset + 4, f.d2);
        * = writeU16LE(dst, offset + 6, f.d3);
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            dst[offset + 8 + i] = f.d4[i];
        }
    }

    /// Parses a hyphenated (`xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`) or
    /// 32-hex-digit UUID string (with optional surrounding `{...}` braces).
    pub static fn parse(s: string): !Uuid16 {
        let slice = s;
        if (slice.len >= 2 && slice[0] == '{' && slice[slice.len - 1] == '}') {
            slice = slice[1 .. slice.len - 1];
        }
        let hex_buf: [32]u8 = [0; 32];
        let hex_len: usize = 0;
        if (slice.len == 36) {
            if (slice[8] != '-' || slice[13] != '-' || slice[18] != '-' || slice[23] != '-') {
                return CfbError.InvalidUuid;
            }
            let i: usize = 0;
            while (i < 36) : (i += 1) {
                if (i == 8 || i == 13 || i == 18 || i == 23) continue;
                hex_buf[hex_len] = slice[i];
                hex_len += 1;
            }
        } else if (slice.len == 32) {
            let i: usize = 0;
            while (i < 32) : (i += 1) {
                hex_buf[i] = slice[i];
            }
            hex_len = 32;
        } else {
            return CfbError.InvalidUuid;
        }
        if (hex_len != 32) return CfbError.InvalidUuid;
        let out: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            const hi = hexVal(hex_buf[i * 2]) ?? return CfbError.InvalidUuid;
            const lo = hexVal(hex_buf[i * 2 + 1]) ?? return CfbError.InvalidUuid;
            out[i] = (hi << 4) | lo;
        }
        return Uuid16{ bytes: out };
    }

    /// Formats this UUID as lowercase `xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`.
    pub fn formatLower(): [36]u8 {
        let out: [36]u8 = [0; 36];
        let pos: usize = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (i == 4 || i == 6 || i == 8 || i == 10) {
                out[pos] = '-';
                pos += 1;
            }
            out[pos] = hexCharLower((_.bytes[i] >> 4) & 0x0f);
            out[pos + 1] = hexCharLower(_.bytes[i] & 0x0f);
            pos += 2;
        }
        return out;
    }

    /// Formats this UUID as uppercase `XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX`.
    pub fn formatUpper(): [36]u8 {
        let out: [36]u8 = [0; 36];
        let pos: usize = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (i == 4 || i == 6 || i == 8 || i == 10) {
                out[pos] = '-';
                pos += 1;
            }
            out[pos] = hexCharUpper((_.bytes[i] >> 4) & 0x0f);
            out[pos + 1] = hexCharUpper(_.bytes[i] & 0x0f);
            pos += 2;
        }
        return out;
    }
}
