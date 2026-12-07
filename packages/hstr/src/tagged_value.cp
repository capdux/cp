// 64-bit tagged pointer / inline SSO storage for hstr.
const std = @import("std");

pub const DYNAMIC_TAG: u8 = 0b00;
pub const INLINE_TAG: u8 = 0b01;
pub const TAG_MASK: u8 = 0b11;
pub const LEN_OFFSET: u3 = 4;
pub const LEN_MASK: u8 = 0xf0;
pub const MAX_INLINE_LEN: usize = 7;

/// A 64-bit tagged value that stores either:
/// - A heap pointer aligned to >= 4 bytes (low 2 bits == DYNAMIC_TAG == 0b00), or
/// - An inline small string of 0..7 bytes (byte 0 = INLINE_TAG | (len << 4), bytes 1..1+len = payload).
pub struct TaggedValue {
    pub raw: u64,

    /// Create a tagged value wrapping a non-null aligned pointer.
    pub static fn newPtr(ptr: usize): TaggedValue {
        std.debug.assert(ptr != 0);
        std.debug.assert((ptr & @as(usize, TAG_MASK)) == DYNAMIC_TAG);
        return TaggedValue { raw: @intCast(ptr) };
    }

    /// Create a tagged value with the given tag byte in byte 0 and zeroed payload bytes.
    pub static fn newTag(tag_byte: u8): TaggedValue {
        return TaggedValue { raw: @as(u64, tag_byte) };
    }

    /// Create an inline SSO tagged value from 0..=7 bytes.
    /// Returns null if `bytes.len > MAX_INLINE_LEN`.
    pub static fn newInline(bytes: []const u8): TaggedValue? {
        if (bytes.len > MAX_INLINE_LEN) {
            return null;
        }
        let buf: [8]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
        const len_u8: u8 = @intCast(bytes.len);
        buf[0] = INLINE_TAG | (len_u8 << LEN_OFFSET);
        for (i of 0..bytes.len) {
            buf[1 + i] = bytes[i];
        }
        const word: u64 = std.mem.readInt(u64, &buf, .little);
        return TaggedValue { raw: word };
    }

    /// Create an empty inline tagged value ("").
    pub static fn emptyInline(): TaggedValue {
        return TaggedValue { raw: @as(u64, INLINE_TAG) };
    }

    /// Returns the raw tag byte (byte 0 in little-endian layout).
    pub fn rawTagByte(): u8 {
        return @truncate(_.raw & 0xff);
    }

    /// Returns the 2-bit tag discriminator.
    pub fn tag(): u8 {
        return _.rawTagByte() & TAG_MASK;
    }

    /// True when this value stores a dynamic heap entry pointer.
    pub fn isDynamic(): bool {
        return _.tag() == DYNAMIC_TAG;
    }

    /// True when this value stores an inline SSO string.
    pub fn isInline(): bool {
        return _.tag() == INLINE_TAG;
    }

    /// Returns the length of an inline SSO payload (0..7).
    pub fn inlineLen(): usize {
        std.debug.assert(_.isInline());
        return @intCast((_.rawTagByte() & LEN_MASK) >> LEN_OFFSET);
    }

    /// Copies the 8 underlying bytes in little-endian order.
    pub fn toBytes(): [8]u8 {
        let buf: [8]u8 = undefined;
        std.mem.writeInt(u64, &buf, _.raw, .little);
        return buf;
    }

    /// Reads byte `idx` (0..6) of an inline payload.
    pub fn inlineByteAt(idx: usize): u8 {
        std.debug.assert(_.isInline() && idx < MAX_INLINE_LEN);
        const shift: u6 = @intCast((idx + 1) * 8);
        return @truncate((_.raw >> shift) & 0xff);
    }

    /// Copies the inline payload into `dst` and returns the written slice.
    pub fn copyInlineTo(dst: *[7]u8): []const u8 {
        const n = _.inlineLen();
        const buf = _.toBytes();
        for (i of 0..n) {
            dst[i] = buf[1 + i];
        }
        return dst[0..n];
    }

    /// Compares an inline payload directly against a byte slice without allocation.
    pub fn inlineEqlBytes(bytes: []const u8): bool {
        if (!_.isInline()) return false;
        const n = _.inlineLen();
        if (n != bytes.len) return false;
        const buf = _.toBytes();
        for (i of 0..n) {
            if (buf[1 + i] != bytes[i]) return false;
        }
        return true;
    }

    /// Returns the raw pointer address for a dynamic tagged value.
    pub fn getPtrAddr(): usize {
        std.debug.assert(_.isDynamic());
        return @intCast(_.raw);
    }

    /// O(1) raw 64-bit equality check.
    pub fn eqlBits(other: TaggedValue): bool {
        return _.raw == other.raw;
    }

    /// Hash of the raw 64-bit representation.
    pub fn hashBits(): u64 {
        let x = _.raw;
        x ^= x >> 33;
        x *%= 0xff51afd7ed558ccd;
        x ^= x >> 33;
        x *%= 0xc4ceb9fe1a85ec53;
        x ^= x >> 33;
        return x;
    }

    /// Compare inline bytes lexicographically against `other` inline value.
    pub fn inlineCmp(other: TaggedValue): std.math.Order {
        const n1 = _.inlineLen();
        const n2 = other.inlineLen();
        const b1 = _.toBytes();
        const b2 = other.toBytes();
        return std.mem.order(u8, b1[1 .. 1 + n1], b2[1 .. 1 + n2]);
    }
}

/// Checks whether a byte slice fits in the inline SSO representation.
pub fn canInline(bytes: []const u8): bool {
    return bytes.len <= MAX_INLINE_LEN;
}
