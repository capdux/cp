// CFB 512-byte file header parsing/serialization and Windows FILETIME Timestamp.

const std = @import("std");
import {
    bytesEq,
    readU16LE,
    readU32LE,
    readU64LE,
    writeU16LE,
    writeU32LE,
    writeU64LE,
} from "cap:bin";
import {
    HEADER_LEN,
    NUM_DIFAT_ENTRIES_IN_HEADER,
    MAGIC_NUMBER,
    MINOR_VERSION,
    BYTE_ORDER_MARK,
    MINI_SECTOR_SHIFT,
    MINI_STREAM_CUTOFF,
    MAX_REGULAR_SECTOR,
    END_OF_CHAIN,
    FREE_SECTOR,
    CfbError,
    Ordering,
    Version,
    Validation,
} from "./consts.cp";

// ========================================================================= //
// Timestamp (Windows FILETIME: 100ns ticks since January 1, 1601 UTC)
// ========================================================================= //

/// The CFB timestamp value for the Unix epoch (January 1, 1970 00:00:00 UTC).
/// 11,644,473,600 seconds * 10,000,000 ticks/second.
pub const UNIX_EPOCH_TIMESTAMP: u64 = 116444736000000000;

/// Number of 100-nanosecond ticks in one second.
pub const TICKS_PER_SECOND: u64 = 10000000;

/// Split representation of a Unix timestamp (seconds + subsecond nanoseconds).
pub struct UnixTime {
    secs: i64,
    subsec_nanos: u32,
}

/// A CFB file timestamp, represented as the number of 100-nanosecond intervals
/// since January 1, 1601 UTC (Windows FILETIME format).
pub struct Timestamp {
    ticks: u64,

    /// Returns a timestamp representing the CFB file epoch of January 1, 1601 UTC.
    /// This is the canonical value for an uninitialized or stream timestamp.
    pub static fn zero(): Timestamp {
        return Timestamp{ ticks: 0 };
    }

    /// Constructs a `Timestamp` directly from raw 100ns FILETIME ticks.
    pub static fn fromTicks(ticks: u64): Timestamp {
        return Timestamp{ ticks: ticks };
    }

    /// Returns the raw 64-bit FILETIME tick count.
    pub fn value(): u64 {
        return _.ticks;
    }

    /// Returns true if this timestamp is zero (uninitialized).
    pub fn isZero(): bool {
        return _.ticks == 0;
    }

    /// Returns true if two timestamps have identical tick values.
    pub fn eql(other: Timestamp): bool {
        return _.ticks == other.ticks;
    }

    /// Compares two timestamps chronologically.
    pub fn cmp(other: Timestamp): Ordering {
        if (_.ticks < other.ticks) return .Less;
        if (_.ticks > other.ticks) return .Greater;
        return .Equal;
    }

    /// Returns a timestamp representing the current system time (UTC).
    pub static fn now(): Timestamp {
        let ts: std.c.timespec = undefined;
        if (std.c.clock_gettime(.REALTIME, &ts) == 0) {
            return Timestamp.fromUnixTime(@intCast(ts.sec), @intCast(ts.nsec));
        }
        return Timestamp.zero();
    }

    /// Constructs a `Timestamp` from signed Unix seconds since 1970-01-01 UTC.
    pub static fn fromUnixSecs(secs: i64): Timestamp {
        return Timestamp.fromUnixTime(secs, 0);
    }

    /// Constructs a `Timestamp` from signed Unix seconds and subsecond nanoseconds (`0..999_999_999`).
    pub static fn fromUnixTime(secs: i64, subsec_nanos: u32): Timestamp {
        if (secs >= 0) {
            const delta = durationToTimestampDelta(secs as u64, subsec_nanos);
            return Timestamp{ ticks: saturatingAddU64(UNIX_EPOCH_TIMESTAMP, delta) };
        }
        // Handle negative Unix timestamp (before 1970-01-01) with positive subsec_nanos.
        if (subsec_nanos == 0) {
            const abs_secs: u64 = if (secs == std.math.minInt(i64))
                (std.math.maxInt(i64) as u64) + 1
            else
                (-secs) as u64;
            const delta = durationToTimestampDelta(abs_secs, 0);
            return Timestamp{ ticks: saturatingSubU64(UNIX_EPOCH_TIMESTAMP, delta) };
        }
        // secs < 0 and subsec_nanos > 0: total offset before epoch is (|secs| - 1) s + (1e9 - subsec_nanos) ns
        const abs_secs_minus_one: u64 = ((-secs) - 1) as u64;
        const inv_nanos: u32 = 1000000000 - (subsec_nanos % 1000000000);
        const delta = durationToTimestampDelta(abs_secs_minus_one, inv_nanos);
        return Timestamp{ ticks: saturatingSubU64(UNIX_EPOCH_TIMESTAMP, delta) };
    }

    /// Constructs a `Timestamp` from signed Unix nanoseconds since 1970-01-01 UTC.
    pub static fn fromUnixNanos(nanos: i128): Timestamp {
        if (nanos >= 0) {
            const u_nanos: u128 = nanos as u128;
            const ticks_128: u128 = u_nanos / 100;
            if (ticks_128 > (std.math.maxInt(u64) as u128)) {
                return Timestamp{ ticks: std.math.maxInt(u64) };
            }
            return Timestamp{ ticks: saturatingAddU64(UNIX_EPOCH_TIMESTAMP, ticks_128 as u64) };
        }
        const abs_nanos: u128 = (-nanos) as u128;
        const ticks_128: u128 = abs_nanos / 100;
        if (ticks_128 >= (UNIX_EPOCH_TIMESTAMP as u128)) {
            return Timestamp{ ticks: 0 };
        }
        return Timestamp{ ticks: UNIX_EPOCH_TIMESTAMP - (ticks_128 as u64) };
    }

    /// Converts this `Timestamp` into signed Unix seconds (truncated toward negative infinity).
    pub fn toUnixSecs(): i64 {
        return _.toUnixTime().secs;
    }

    /// Converts this `Timestamp` into `UnixTime` (`secs` + `subsec_nanos`).
    pub fn toUnixTime(): UnixTime {
        if (_.ticks >= UNIX_EPOCH_TIMESTAMP) {
            const delta = _.ticks - UNIX_EPOCH_TIMESTAMP;
            const secs = delta / TICKS_PER_SECOND;
            const rem = delta % TICKS_PER_SECOND;
            return UnixTime{
                secs: secs as i64,
                subsec_nanos: (rem as u32) * 100,
            };
        }
        const delta = UNIX_EPOCH_TIMESTAMP - _.ticks;
        const whole_secs = delta / TICKS_PER_SECOND;
        const rem = delta % TICKS_PER_SECOND;
        if (rem == 0) {
            return UnixTime{
                secs: -(whole_secs as i64),
                subsec_nanos: 0,
            };
        }
        return UnixTime{
            secs: -((whole_secs + 1) as i64),
            subsec_nanos: ((TICKS_PER_SECOND - rem) as u32) * 100,
        };
    }

    /// Converts this `Timestamp` into signed Unix nanoseconds since 1970-01-01 UTC.
    pub fn toUnixNanos(): i128 {
        const diff: i128 = (_.ticks as i128) - (UNIX_EPOCH_TIMESTAMP as i128);
        return diff * 100;
    }

    /// Reads an 8-byte little-endian FILETIME timestamp from `src` at `offset`.
    pub static fn readFrom(src: []const u8, offset: usize): !Timestamp {
        const raw = readU64LE(src, offset) ?? return CfbError.UnexpectedEof;
        return Timestamp{ ticks: raw };
    }

    /// Writes this timestamp as an 8-byte little-endian FILETIME into `dst` at `offset`.
    pub fn writeTo(dst: []u8, offset: usize): !void {
        if (!writeU64LE(dst, offset, _.ticks)) {
            return CfbError.UnexpectedEof;
        }
    }
}

/// Converts a non-negative duration (`secs`, `subsec_nanos`) into saturating 100ns ticks.
pub fn durationToTimestampDelta(secs: u64, subsec_nanos: u32): u64 {
    const max_u64: u64 = std.math.maxInt(u64);
    const max_secs: u64 = max_u64 / TICKS_PER_SECOND;
    const sec_ticks: u64 = if (secs > max_secs) max_u64 else secs * TICKS_PER_SECOND;
    const sub_ticks: u64 = (subsec_nanos / 100) as u64;
    return saturatingAddU64(sec_ticks, sub_ticks);
}

/// Converts a 100ns tick delta into `(secs, subsec_nanos)`.
pub fn timestampDeltaToUnixTime(delta: u64): UnixTime {
    return UnixTime{
        secs: (delta / TICKS_PER_SECOND) as i64,
        subsec_nanos: ((delta % TICKS_PER_SECOND) as u32) * 100,
    };
}

fn saturatingAddU64(a: u64, b: u64): u64 {
    const max_u64: u64 = std.math.maxInt(u64);
    if (a > max_u64 - b) return max_u64;
    return a + b;
}

fn saturatingSubU64(a: u64, b: u64): u64 {
    if (a < b) return 0;
    return a - b;
}

// ========================================================================= //
// Header (512-byte MS-CFB File Header)
// ========================================================================= //

/// Parsed representation of the 512-byte MS-CFB compound file header.
pub struct Header {
    version: Version,
    num_dir_sectors: u32,
    num_fat_sectors: u32,
    first_dir_sector: u32,
    first_minifat_sector: u32,
    num_minifat_sectors: u32,
    first_difat_sector: u32,
    num_difat_sectors: u32,
    initial_difat_entries: [NUM_DIFAT_ENTRIES_IN_HEADER]u32,

    /// Creates a valid default header for a newly initialized empty compound file
    /// of the specified `version` (with FAT at sector 0 and directory at sector 1).
    pub static fn initDefault(version: Version): Header {
        let difat: [NUM_DIFAT_ENTRIES_IN_HEADER]u32 = [FREE_SECTOR; NUM_DIFAT_ENTRIES_IN_HEADER];
        difat[0] = 0;
        return Header{
            version: version,
            num_dir_sectors: if (version == .V3) 0 else 1,
            num_fat_sectors: 1,
            first_dir_sector: 1,
            first_minifat_sector: END_OF_CHAIN,
            num_minifat_sectors: 0,
            first_difat_sector: END_OF_CHAIN,
            num_difat_sectors: 0,
            initial_difat_entries: difat,
        };
    }

    /// Checks whether `buf` begins with the 8-byte CFB magic signature.
    pub static fn hasValidMagic(buf: []const u8): bool {
        if (buf.len < 8) return false;
        return bytesEq(buf[0..8], &MAGIC_NUMBER);
    }

    /// Parses and validates a 512-byte CFB header from `src`.
    pub static fn readFrom(src: []const u8, validation: Validation): !Header {
        if (src.len < HEADER_LEN) {
            return CfbError.FileTooSmall;
        }
        // Bytes 0..8: Header Signature
        if (!bytesEq(src[0..8], &MAGIC_NUMBER)) {
            return CfbError.InvalidMagic;
        }
        // Bytes 8..24: Header CLSID (reserved, 16 bytes)
        // Bytes 24..26: Minor Version (ignored for compatibility)
        const version_number = readU16LE(src, 26) ?? return CfbError.UnexpectedEof;
        const byte_order_mark = readU16LE(src, 28) ?? return CfbError.UnexpectedEof;

        if (byte_order_mark != BYTE_ORDER_MARK) {
            return CfbError.InvalidByteOrderMark;
        }

        const version = Version.fromNumber(version_number) ?? return CfbError.UnsupportedVersion;

        const sector_shift = readU16LE(src, 30) ?? return CfbError.UnexpectedEof;
        if (sector_shift != version.sectorShift()) {
            return CfbError.InvalidSectorShift;
        }

        const mini_sector_shift = readU16LE(src, 32) ?? return CfbError.UnexpectedEof;
        if (mini_sector_shift != MINI_SECTOR_SHIFT) {
            return CfbError.InvalidMiniSectorShift;
        }

        // Bytes 34..40: Reserved (6 bytes)
        // Bytes 40..44: Number of Directory Sectors (must be 0 for V3)
        let num_dir_sectors = readU32LE(src, 40) ?? return CfbError.UnexpectedEof;
        if (version == .V3 && num_dir_sectors != 0) {
            if (validation.isStrict()) {
                return CfbError.InvalidNumDirSectors;
            }
            num_dir_sectors = 0;
        }

        const num_fat_sectors = readU32LE(src, 44) ?? return CfbError.UnexpectedEof;
        const first_dir_sector = readU32LE(src, 48) ?? return CfbError.UnexpectedEof;
        // Bytes 52..56: Transaction Signature Number (unused)
        const mini_stream_cutoff = readU32LE(src, 56) ?? return CfbError.UnexpectedEof;
        if (mini_stream_cutoff != MINI_STREAM_CUTOFF) {
            return CfbError.InvalidMiniStreamCutoff;
        }

        const first_minifat_sector = readU32LE(src, 60) ?? return CfbError.UnexpectedEof;
        const num_minifat_sectors = readU32LE(src, 64) ?? return CfbError.UnexpectedEof;
        let first_difat_sector = readU32LE(src, 68) ?? return CfbError.UnexpectedEof;
        const num_difat_sectors = readU32LE(src, 72) ?? return CfbError.UnexpectedEof;

        // Some CFB implementations use FREE_SECTOR to indicate END_OF_CHAIN.
        if (first_difat_sector == FREE_SECTOR) {
            first_difat_sector = END_OF_CHAIN;
        }

        // Bytes 76..512: Initial DIFAT array (109 entries * 4 bytes = 436 bytes)
        let initial_difat: [NUM_DIFAT_ENTRIES_IN_HEADER]u32 = [FREE_SECTOR; NUM_DIFAT_ENTRIES_IN_HEADER];
        let i: usize = 0;
        while (i < NUM_DIFAT_ENTRIES_IN_HEADER) : (i += 1) {
            const next = readU32LE(src, 76 + i * 4) ?? return CfbError.UnexpectedEof;
            if (next == FREE_SECTOR) {
                break;
            }
            if (next > MAX_REGULAR_SECTOR) {
                return CfbError.InvalidDifatEntry;
            }
            initial_difat[i] = next;
        }

        return Header{
            version: version,
            num_dir_sectors: num_dir_sectors,
            num_fat_sectors: num_fat_sectors,
            first_dir_sector: first_dir_sector,
            first_minifat_sector: first_minifat_sector,
            num_minifat_sectors: num_minifat_sectors,
            first_difat_sector: first_difat_sector,
            num_difat_sectors: num_difat_sectors,
            initial_difat_entries: initial_difat,
        };
    }

    /// Serializes this header into the first 512 bytes of `dst`.
    pub fn writeTo(dst: []u8): !void {
        if (dst.len < HEADER_LEN) {
            return CfbError.UnexpectedEof;
        }
        // Zero out all 512 bytes first (covers all reserved fields and transaction sig).
        let i: usize = 0;
        while (i < HEADER_LEN) : (i += 1) {
            dst[i] = 0;
        }
        // Bytes 0..8: Magic signature
        i = 0;
        while (i < 8) : (i += 1) {
            dst[i] = MAGIC_NUMBER[i];
        }
        // Bytes 8..24: Reserved (already zero)
        * = writeU16LE(dst, 24, MINOR_VERSION);
        * = writeU16LE(dst, 26, _.version.number());
        * = writeU16LE(dst, 28, BYTE_ORDER_MARK);
        * = writeU16LE(dst, 30, _.version.sectorShift());
        * = writeU16LE(dst, 32, MINI_SECTOR_SHIFT);
        // Bytes 34..40: Reserved (already zero)
        * = writeU32LE(dst, 40, _.num_dir_sectors);
        * = writeU32LE(dst, 44, _.num_fat_sectors);
        * = writeU32LE(dst, 48, _.first_dir_sector);
        // Bytes 52..56: Transaction signature (0)
        * = writeU32LE(dst, 56, MINI_STREAM_CUTOFF);
        * = writeU32LE(dst, 60, _.first_minifat_sector);
        * = writeU32LE(dst, 64, _.num_minifat_sectors);
        * = writeU32LE(dst, 68, _.first_difat_sector);
        * = writeU32LE(dst, 72, _.num_difat_sectors);
        i = 0;
        while (i < NUM_DIFAT_ENTRIES_IN_HEADER) : (i += 1) {
            * = writeU32LE(dst, 76 + i * 4, _.initial_difat_entries[i]);
        }
    }

    /// Serializes this header into a newly allocated 512-byte buffer.
    pub fn toBytes(alloc: std.mem.Allocator): ![]u8 {
        const buf = try unsafe { alloc.alloc(u8, HEADER_LEN) };
        errdefer { unsafe { alloc.free(buf); } }
        try _.writeTo(buf);
        return buf;
    }

    /// Counts how many non-free initial DIFAT entries are present in the header.
    pub fn initialDifatCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < NUM_DIFAT_ENTRIES_IN_HEADER) : (i += 1) {
            if (_.initial_difat_entries[i] == FREE_SECTOR) break;
            count += 1;
        }
        return count;
    }

    /// Compares two headers for structural equality.
    pub fn eql(other: Header): bool {
        if (_.version != other.version) return false;
        if (_.num_dir_sectors != other.num_dir_sectors) return false;
        if (_.num_fat_sectors != other.num_fat_sectors) return false;
        if (_.first_dir_sector != other.first_dir_sector) return false;
        if (_.first_minifat_sector != other.first_minifat_sector) return false;
        if (_.num_minifat_sectors != other.num_minifat_sectors) return false;
        if (_.first_difat_sector != other.first_difat_sector) return false;
        if (_.num_difat_sectors != other.num_difat_sectors) return false;
        let i: usize = 0;
        while (i < NUM_DIFAT_ENTRIES_IN_HEADER) : (i += 1) {
            if (_.initial_difat_entries[i] != other.initial_difat_entries[i]) return false;
        }
        return true;
    }
}
