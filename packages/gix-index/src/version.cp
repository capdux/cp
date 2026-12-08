// Core version, error, timestamp, range, and binary utilities for gix-index (crates.io/gix-index@0.59.0)
const std = @import("std");
import {
    bytesEq,
    findByteInBytes,
    readU16BE,
    readU32BE,
    readU64BE,
    writeU16BE,
    writeU32BE,
    writeU64BE,
} from "cap:bin";
import { Ordering } from "gix-hash";

/// The 4-byte magic signature at the start of every Git index file (`DIRC`).
pub const DIRC_SIGNATURE: [4]u8 = [ 'D', 'I', 'R', 'C' ];

/// Size of the fixed Git index file header in bytes: 4 (signature) + 4 (version) + 4 (entry count).
pub const HEADER_SIZE: usize = 12;

/// All known versions of a Git index file (`V2`, `V3`, `V4`).
pub enum Version {
    /// Supports entries and various extensions.
    V2,
    /// Adds support for additional extended flags per entry.
    V3,
    /// Supports prefix-compressed (deltified) entry paths.
    V4,

    /// Convert this version to its wire `u32` representation (2, 3, or 4).
    pub fn toU32(): u32 {
        return switch (_) {
            Version.V2 => 2,
            Version.V3 => 3,
            Version.V4 => 4,
        };
    }

    /// Decode a `Version` from its wire `u32` value, or return `null` if unsupported.
    pub static fn fromU32(raw: u32): Version? {
        if (raw == 2) return Version.V2;
        if (raw == 3) return Version.V3;
        if (raw == 4) return Version.V4;
        return null;
    }

    /// Returns `true` if this version supports extended entry flags (`V3` and `V4`).
    pub fn supportsExtendedFlags(): bool {
        return _ == Version.V3 || _ == Version.V4;
    }

    /// Returns `true` if this version uses delta-compressed entry paths (`V4`).
    pub fn usesDeltaPaths(): bool {
        return _ == Version.V4;
    }

    /// Compare two index versions.
    pub fn cmp(other: Version): Ordering {
        const a = _.toU32();
        const b = other.toU32();
        if (a < b) return Ordering.Less;
        if (a > b) return Ordering.Greater;
        return Ordering.Equal;
    }

    /// Return a short human-readable label for this version.
    pub fn asStr(): []const u8 {
        return switch (_) {
            Version.V2 => "V2",
            Version.V3 => "V3",
            Version.V4 => "V4",
        };
    }
}

/// Error categories for `gix-index` decoding, encoding, verification, and file I/O.
pub enum IndexErrorKind {
    None,
    CorruptHeader,
    UnsupportedVersion,
    CorruptEntry,
    CorruptExtension,
    UnsupportedMandatoryExtension,
    InvalidTrailer,
    ChecksumMismatch,
    EntryOrderViolation,
    TreeVerificationFailed,
    HashKindMismatch,
    InvalidPath,
    AllocationLimitExceeded,
    OutOfMemory,
    IoError,
    NotFound,
    IndexTooLarge,
}

/// Structured error returned by `gix-index` operations.
pub struct IndexError {
    pub kind: IndexErrorKind = IndexErrorKind.None,
    pub detail: []const u8 = "",

    pub static fn ok(): IndexError {
        return IndexError{ kind: IndexErrorKind.None, detail: "" };
    }

    pub static fn fail(kind: IndexErrorKind, detail: []const u8): IndexError {
        return IndexError{ kind: kind, detail: detail };
    }

    pub fn isOk(): bool {
        return _.kind == IndexErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != IndexErrorKind.None;
    }
}

/// Portable file timestamp mirroring `filetime::FileTime`.
pub struct FileTime {
    /// Seconds relative to the Unix epoch (may be negative for pre-1970 dates).
    pub secs: i64 = 0,
    /// Nanoseconds within the second (`0..=999_999_999`).
    pub nsecs: u32 = 0,

    /// Return the Unix epoch timestamp (`0s, 0ns`).
    pub static fn zero(): FileTime {
        return FileTime{ secs: 0, nsecs: 0 };
    }

    /// Construct a `FileTime` from Unix seconds and zero nanoseconds.
    pub static fn fromUnixSecs(secs: i64): FileTime {
        return FileTime{ secs: secs, nsecs: 0 };
    }

    /// Construct a `FileTime` from Unix seconds and nanoseconds.
    pub static fn fromUnixSecsNanos(secs: i64, nsecs: u32): FileTime {
        return FileTime{ secs: secs, nsecs: nsecs };
    }

    /// Return the current wall-clock time as a `FileTime`.
    pub static fn now(): FileTime {
        let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
        zig {
            _ = std.os.linux.clock_gettime(.REALTIME, &ts);
        }
        if (ts.sec >= 0 && ts.nsec >= 0) {
            return FileTime{ secs: @as(i64, @intCast(ts.sec)), nsecs: @as(u32, @intCast(ts.nsec)) };
        }
        return FileTime.zero();
    }

    /// Return the whole Unix seconds component.
    pub fn unixSeconds(): i64 {
        return _.secs;
    }

    /// Return the sub-second nanoseconds component.
    pub fn nanoseconds(): u32 {
        return _.nsecs;
    }

    /// Equality comparison against another `FileTime`.
    pub fn eql(other: FileTime): bool {
        return _.secs == other.secs && _.nsecs == other.nsecs;
    }

    /// Ordering comparison against another `FileTime`.
    pub fn cmp(other: FileTime): Ordering {
        if (_.secs < other.secs) return Ordering.Less;
        if (_.secs > other.secs) return Ordering.Greater;
        if (_.nsecs < other.nsecs) return Ordering.Less;
        if (_.nsecs > other.nsecs) return Ordering.Greater;
        return Ordering.Equal;
    }
}

/// Half-open byte range `[start, end)` into a contiguous path backing buffer.
pub struct ByteRange {
    pub start: usize = 0,
    pub end: usize = 0,

    pub static fn empty(): ByteRange {
        return ByteRange{ start: 0, end: 0 };
    }

    pub static fn new(start: usize, end: usize): ByteRange {
        return ByteRange{ start: start, end: end };
    }

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn slice(backing: []const u8): []const u8 {
        if (_.start > backing.len || _.end > backing.len || _.end < _.start) {
            return backing[0..0];
        }
        return backing[_.start.._.end];
    }

    pub fn eql(other: ByteRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// Result of decoding a Git offset-style LEB128 varint.
pub struct DecodedVarInt {
    pub value: u64,
    pub rest: []const u8,
}

/// Decode a Git offset-style big-endian varint (as used in V4 index delta paths and UNTR).
pub fn decodeVarInt(data: []const u8): DecodedVarInt? {
    if (data.len == 0) return null;
    let i: usize = 0;
    let c: u8 = data[0];
    let val: u64 = @as(u64, c & 0x7f);
    i = 1;
    while ((c & 0x80) != 0) {
        if (i >= data.len) return null;
        if (val == std.math.maxInt(u64)) return null;
        val += 1;
        if ((val & (@as(u64, 0x7f) << 57)) != 0) return null;
        c = data[i];
        i += 1;
        val = (val << 7) | @as(u64, c & 0x7f);
    }
    return DecodedVarInt{ value: val, rest: data[i..] };
}

/// Encode `value` in Git's offset-style varint format and append to `out`.
pub fn encodeVarInt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), value_in: u64): !void {
    let buf: [10]u8 = @splat(0);
    let pos: usize = buf.len - 1;
    let value: u64 = value_in;
    buf[pos] = @as(u8, @intCast(value & 0x7f));
    while (value > 0x7f) {
        value = (value >> 7) - 1;
        pos -= 1;
        buf[pos] = 0x80 | @as(u8, @intCast(value & 0x7f));
    }
    try out.appendSlice(alloc, buf[pos..]);
}

/// Result of reading a big-endian `u16` from a byte slice.
pub struct ReadU16Result {
    pub value: u16,
    pub rest: []const u8,
}

/// Read a big-endian `u16` from the front of `data`.
pub fn readBeU16(data: []const u8): ReadU16Result? {
    const v = readU16BE(data, 0) ?? return null;
    return ReadU16Result{ value: v, rest: data[2..] };
}

/// Result of reading a big-endian `u32` from a byte slice.
pub struct ReadU32Result {
    pub value: u32,
    pub rest: []const u8,
}

/// Read a big-endian `u32` from the front of `data`.
pub fn readBeU32(data: []const u8): ReadU32Result? {
    const v = readU32BE(data, 0) ?? return null;
    return ReadU32Result{ value: v, rest: data[4..] };
}

/// Result of reading a big-endian `u64` from a byte slice.
pub struct ReadU64Result {
    pub value: u64,
    pub rest: []const u8,
}

/// Read a big-endian `u64` from the front of `data`.
pub fn readBeU64(data: []const u8): ReadU64Result? {
    const v = readU64BE(data, 0) ?? return null;
    return ReadU64Result{ value: v, rest: data[8..] };
}

/// Decode a big-endian `u32` from a slice of at least 4 bytes.
pub fn fromBeU32(data: []const u8): u32 {
    return readU32BE(data, 0) ?? 0;
}

/// Append a big-endian `u16` to `out`.
pub fn appendBeU16(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u16): !void {
    let buf: [2]u8 = @splat(0);
    * = writeU16BE(&buf, 0, v);
    try out.appendSlice(alloc, &buf);
}

/// Append a big-endian `u32` to `out`.
pub fn appendBeU32(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u32): !void {
    let buf: [4]u8 = @splat(0);
    * = writeU32BE(&buf, 0, v);
    try out.appendSlice(alloc, &buf);
}

/// Append a big-endian `u64` to `out`.
pub fn appendBeU64(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u64): !void {
    let buf: [8]u8 = @splat(0);
    * = writeU64BE(&buf, 0, v);
    try out.appendSlice(alloc, &buf);
}

/// Result of splitting a byte slice at a delimiter byte (excluding the delimiter).
pub struct ByteSplit {
    pub head: []const u8,
    pub tail: []const u8,
}

/// Split `data` at the first occurrence of `delim`, returning `(before, after_delim)`.
/// Mirrors `gix_index::util::split_at_byte_exclusive` (requires `data.len >= 1` and a delimiter byte).
pub fn splitAtByteExclusive(data: []const u8, delim: u8): ByteSplit? {
    if (data.len == 0) return null;
    const pos = findByteInBytes(data, delim, 0) ?? return null;
    return ByteSplit{
        head: data[0..pos],
        tail: data[pos + 1..],
    };
}

/// Parse an ASCII signed base-10 integer into `i32` (used for TREE entry counts, where `-1` means invalid).
pub fn parseSignedI32(s: []const u8): i32? {
    if (s.len == 0) return null;
    let neg: bool = false;
    let idx: usize = 0;
    if (s[0] == '-') {
        neg = true;
        idx = 1;
        if (idx >= s.len) return null;
    }
    let acc: i64 = 0;
    while (idx < s.len) {
        const ch = s[idx];
        if (ch < '0' || ch > '9') return null;
        acc = acc * 10 + @as(i64, ch - '0');
        if (acc > 2147483648) return null;
        idx += 1;
    }
    if (neg) {
        const v = -acc;
        if (v < -2147483648) return null;
        return @as(i32, @intCast(v));
    }
    if (acc > 2147483647) return null;
    return @as(i32, @intCast(acc));
}

/// Parse an ASCII unsigned base-10 integer into `usize`.
pub fn parseUnsignedUsize(s: []const u8): usize? {
    if (s.len == 0) return null;
    let acc: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch < '0' || ch > '9') return null;
        const mul = @mulWithOverflow(acc, 10);
        if (mul[1] != 0) return null;
        const add = @addWithOverflow(mul[0], @as(usize, ch - '0'));
        if (add[1] != 0) return null;
        acc = add[0];
        i += 1;
    }
    return acc;
}

/// Parse an ASCII octal integer into `u32` (used for REUC stage modes).
pub fn parseOctalU32(s: []const u8): u32? {
    if (s.len == 0) return null;
    let acc: u32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch < '0' || ch > '7') return null;
        const mul = @mulWithOverflow(acc, 8);
        if (mul[1] != 0) return null;
        const add = @addWithOverflow(mul[0], @as(u32, ch - '0'));
        if (add[1] != 0) return null;
        acc = add[0];
        i += 1;
    }
    return acc;
}

/// Format an unsigned `usize` in decimal ASCII and append to `out`.
pub fn appendDecimalUsize(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v_in: usize): !void {
    let buf: [24]u8 = @splat(0);
    let pos: usize = buf.len;
    let v: usize = v_in;
    if (v == 0) {
        try out.append(alloc, '0');
        return;
    }
    while (v > 0) {
        pos -= 1;
        buf[pos] = @as(u8, @intCast('0' + (v % 10)));
        v /= 10;
    }
    try out.appendSlice(alloc, buf[pos..]);
}

/// Format a signed `i32` in decimal ASCII and append to `out`.
pub fn appendDecimalI32(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: i32): !void {
    if (v < 0) {
        try out.append(alloc, '-');
        const mag: u64 = @as(u64, @intCast(-@as(i64, v)));
        try appendDecimalUsize(alloc, out, @as(usize, @intCast(mag)));
    } else {
        try appendDecimalUsize(alloc, out, @as(usize, @intCast(v)));
    }
}

/// Format a `u32` in octal ASCII and append to `out`.
pub fn appendOctalU32(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v_in: u32): !void {
    let buf: [16]u8 = @splat(0);
    let pos: usize = buf.len;
    let v: u32 = v_in;
    if (v == 0) {
        try out.append(alloc, '0');
        return;
    }
    while (v > 0) {
        pos -= 1;
        buf[pos] = @as(u8, @intCast('0' + (v % 8)));
        v /= 8;
    }
    try out.appendSlice(alloc, buf[pos..]);
}

/// Case-insensitive ASCII byte slice equality.
pub fn eqlIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        i += 1;
    }
    return true;
}

/// Find the last occurrence of `needle` in `haystack`.
pub fn rfindByte(haystack: []const u8, needle: u8): usize? {
    let i: usize = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) return i;
    }
    return null;
}

/// Check if two byte slices are equal using `cap:bin`'s SIMD-friendly `bytesEq`.
pub fn sliceEql(a: []const u8, b: []const u8): bool {
    return bytesEq(a, b);
}

/// Return an empty mutable byte slice `[]u8`.
pub fn emptyMutBytes(): []u8 {
    let empty: [0]u8 = [];
    return empty[0..0];
}
