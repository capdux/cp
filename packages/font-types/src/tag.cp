// OpenType 4-byte Tag type and SFNT header constants.
//
// Ported 1:1 from `font_types::tag` and `font_types::lib` (crates.io/font-types@0.12.7).

const std = @import("std");
import { readBeU32, writeBeU32 } from "./raw.cp";

/// Error set returned by `Tag.newChecked` and `Tag.validate`.
pub err InvalidTagError {
    /// The tag was not between 1 and 4 bytes in length.
    InvalidLength,
    /// The tag contained an invalid byte outside printable ASCII (`0x20..=0x7E`) or began with space.
    InvalidByte,
    /// The tag contained a non-space character after the first space.
    ByteAfterSpace,
}

/// Discriminant for detailed `InvalidTag` diagnostics.
pub enum InvalidTagKind {
    InvalidLength,
    InvalidByte,
    ByteAfterSpace,
}

/// Detailed diagnostic describing why a `Tag` is invalid.
pub struct InvalidTag {
    pub kind: InvalidTagKind;
    pub pos: usize;
    pub byte: u8;
    pub len: usize;

    pub static fn invalidLength(len: usize): InvalidTag {
        return InvalidTag { kind: InvalidTagKind.InvalidLength, pos: 0, byte: 0, len: len };
    }

    pub static fn invalidByte(pos: usize, byte: u8): InvalidTag {
        return InvalidTag { kind: InvalidTagKind.InvalidByte, pos: pos, byte: byte, len: 0 };
    }

    pub static fn byteAfterSpace(pos: usize): InvalidTag {
        return InvalidTag { kind: InvalidTagKind.ByteAfterSpace, pos: pos, byte: 0, len: 0 };
    }

    pub fn eql(other: InvalidTag): bool {
        return _.kind == other.kind && _.pos == other.pos && _.byte == other.byte && _.len == other.len;
    }
}

/// An OpenType 4-byte tag.
///
/// Per the OpenType spec, a valid tag is a 4-byte array where each byte is in
/// the printable ASCII range (`0x20..=0x7E`), does not start with a space, and
/// has no non-space characters after the first space.
pub struct Tag {
    pub raw: [4]u8;
    pub const RAW_BYTE_LEN: usize = 4;

    /// Placeholder default tag (`"    "`, four spaces).
    pub static fn defaultTag(): Tag {
        return Tag { raw: [' ', ' ', ' ', ' '] };
    }

    /// Construct a `Tag` from 4 raw bytes without validation.
    pub static fn new(src: [4]u8): Tag {
        return Tag { raw: src };
    }

    /// Construct a `Tag` from a 4-byte slice without validation, or `null` if `src.len != 4`.
    pub static fn read(src: []const u8): Tag? {
        if (src.len != 4) return null;
        return Tag { raw: [src[0], src[1], src[2], src[3]] };
    }

    /// Attempt to create a `Tag` from 1..=4 printable ASCII bytes, right-padding with spaces.
    pub static fn newChecked(src: []const u8): Tag! {
        if (src.len == 0 || src.len > 4) {
            return InvalidTagError.InvalidLength;
        }
        let buf: [4]u8 = [0x20, 0x20, 0x20, 0x20];
        let i: usize = 0;
        let seenSpace: bool = false;
        while (i < src.len) {
            const b = src[i];
            if (b == 0x20 && i == 0) {
                return InvalidTagError.InvalidByte;
            }
            if (b <= 0x1F || b >= 0x7F) {
                return InvalidTagError.InvalidByte;
            }
            if (b >= 0x21 && b <= 0x7E && seenSpace) {
                return InvalidTagError.InvalidByte;
            }
            if (b == 0x20) {
                seenSpace = true;
            }
            buf[i] = b;
            i += 1;
        }
        return Tag { raw: buf };
    }

    /// Alias for `Tag.newChecked` matching Rust's `FromStr`.
    pub static fn fromStr(src: []const u8): Tag! {
        return Tag.newChecked(src);
    }

    /// Construct a `Tag` from a big-endian `u32` without validation.
    pub static fn fromU32(src: u32): Tag {
        return Tag { raw: writeBeU32(src) };
    }

    /// Convert this `Tag` to its big-endian `u32` representation.
    pub fn toU32(): u32 {
        return readBeU32(_.raw);
    }

    /// Create a `Tag` from raw big-endian bytes without validation.
    pub static fn fromBeBytes(bytes: [4]u8): Tag {
        return Tag { raw: bytes };
    }

    /// Return the big-endian 4-byte representation of this tag.
    pub fn toBeBytes(): [4]u8 {
        return _.raw;
    }

    /// Return the raw byte array representing this tag.
    pub fn intoBytes(): [4]u8 {
        return _.raw;
    }

    /// Validate that this tag conforms to the OpenType specification.
    pub fn validate(): bool! {
        if (_.eql(Tag.defaultTag())) {
            return InvalidTagError.InvalidLength;
        }
        let seenSpace: bool = false;
        let i: usize = 0;
        while (i < 4) {
            const b = _.raw[i];
            if (b == 0x20 && i == 0) {
                return InvalidTagError.InvalidByte;
            } else if (b == 0x20) {
                seenSpace = true;
            } else if (b <= 0x1F || b >= 0x7F) {
                return InvalidTagError.InvalidByte;
            } else if (b >= 0x21 && b <= 0x7E && seenSpace) {
                return InvalidTagError.ByteAfterSpace;
            }
            i += 1;
        }
        return true;
    }

    /// Compare two `Tag` values for exact equality.
    pub fn eql(other: Tag): bool {
        return _.raw[0] == other.raw[0] &&
            _.raw[1] == other.raw[1] &&
            _.raw[2] == other.raw[2] &&
            _.raw[3] == other.raw[3];
    }

    /// Compare this `Tag` against a 4-byte string slice.
    pub fn eqlStr(other: []const u8): bool {
        if (other.len != 4) return false;
        return _.raw[0] == other[0] &&
            _.raw[1] == other[1] &&
            _.raw[2] == other[2] &&
            _.raw[3] == other[3];
    }

    /// Lexicographic ordering comparison (`-1`, `0`, `1`).
    pub fn cmp(other: Tag): i8 {
        const a = _.toU32();
        const b = other.toU32();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }
}

/// The header tag for a TrueType/OpenType font collection file (`"ttcf"`).
pub const TTC_HEADER_TAG: Tag = Tag { raw: ['t', 't', 'c', 'f'] };

/// The SFNT version for fonts containing TrueType outlines (`0x00010000`).
pub const TT_SFNT_VERSION: u32 = 0x00010000;

/// The SFNT version for legacy Apple fonts containing TrueType outlines (`"true"`).
pub const TRUE_SFNT_VERSION: u32 = 0x74727565;

/// The SFNT version for fonts containing CFF outlines (`"OTTO"`).
pub const CFF_SFNT_VERSION: u32 = 0x4F54544F;
