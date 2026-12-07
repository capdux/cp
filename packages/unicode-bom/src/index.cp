// Source: crates.io/unicode-bom@2.0.3 (https://gitlab.com/philbooth/unicode-bom, Apache-2.0) | Upstream LOC: 309 -> CP LOC: 312 (101.0%)
//
// Detects and classifies Unicode byte-order marks (BOMs)
// (https://en.wikipedia.org/wiki/Byte_order_mark).
//
// ## Usage
//
// ```cp
// import { Bom } from "unicode-bom";
//
// // Detect the BOM in a byte slice
// const bytes: [4]u8 = [0, 0, 0xfe, 0xff];
// const bom = Bom.fromSlice(&bytes);
// // bom == Bom.Utf32Be, bom.len() == 4
//
// // Detect the BOM in a file on disk
// const file_bom = try Bom.fromPath("fixtures/utf16-le.txt");
// ```

const std = @import("std");
import { exists, readFileSync } from "cap:fs";

/// Empty byte-array literal for `Bom.Null`.
export const BOM_BYTES_NULL: [0]u8 = [];
/// Byte-array literal for `Bom.Bocu1`.
export const BOM_BYTES_BOCU1: [3]u8 = [0xfb, 0xee, 0x28];
/// Byte-array literal for `Bom.Gb18030`.
export const BOM_BYTES_GB18030: [4]u8 = [0x84, 0x31, 0x95, 0x33];
/// Byte-array literal for `Bom.Scsu`.
export const BOM_BYTES_SCSU: [3]u8 = [0x0e, 0xfe, 0xff];
/// Byte-array literal for `Bom.UtfEbcdic`.
export const BOM_BYTES_UTF_EBCDIC: [4]u8 = [0xdd, 0x73, 0x66, 0x73];
/// Byte-array literal for `Bom.Utf1`.
export const BOM_BYTES_UTF1: [3]u8 = [0xf7, 0x64, 0x4c];
/// First three bytes of the UTF-7 BOM (`Bom.Utf7`).
/// The fourth byte must be one of `0x38`, `0x39`, `0x2b`, or `0x2f`.
export const BOM_BYTES_UTF7: [3]u8 = [0x2b, 0x2f, 0x76];
/// Byte-array literal for `Bom.Utf8`.
export const BOM_BYTES_UTF8: [3]u8 = [0xef, 0xbb, 0xbf];
/// Byte-array literal for `Bom.Utf16Be`.
export const BOM_BYTES_UTF16_BE: [2]u8 = [0xfe, 0xff];
/// Byte-array literal for `Bom.Utf16Le`.
export const BOM_BYTES_UTF16_LE: [2]u8 = [0xff, 0xfe];
/// Byte-array literal for `Bom.Utf32Be`.
export const BOM_BYTES_UTF32_BE: [4]u8 = [0, 0, 0xfe, 0xff];
/// Byte-array literal for `Bom.Utf32Le`.
export const BOM_BYTES_UTF32_LE: [4]u8 = [0xff, 0xfe, 0, 0];

/// Compare a slice tail with `expected` starting at `from_idx` requiring at least `min_len` bytes.
/// Port of the upstream `compare_tail!($slice, $len, $bytes, $from)` macro arm.
export fn compareTailWithLen(slice: []const u8, min_len: usize, expected: []const u8, from_idx: usize): bool {
    if (slice.len < min_len) {
        return false;
    }
    if (from_idx + expected.len > slice.len) {
        return false;
    }
    let i: usize = 0;
    while (i < expected.len) {
        if (slice[from_idx + i] != expected[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Compare a slice tail with `expected` starting at `from_idx`.
/// Port of the upstream `compare_tail!($slice, $bytes, $from)` macro arm.
export fn compareTailFrom(slice: []const u8, expected: []const u8, from_idx: usize): bool {
    return compareTailWithLen(slice, expected.len + from_idx, expected, from_idx);
}

/// Compare a slice tail with `expected` starting at index 1.
/// Port of the upstream `compare_tail!($slice, $bytes)` macro arm.
export fn compareTail(slice: []const u8, expected: []const u8): bool {
    return compareTailFrom(slice, expected, 1);
}

/// Unicode byte-order mark (BOM) abstraction.
export enum Bom {
    /// Indicates no BOM was detected.
    Null,

    /// Indicates [BOCU-1](https://www.unicode.org/notes/tn6/) BOM was detected.
    Bocu1,

    /// Indicates [GB 18030](https://en.wikipedia.org/wiki/GB_18030) BOM was detected.
    Gb18030,

    /// Indicates [SCSU](https://www.unicode.org/reports/tr6/) BOM was detected.
    Scsu,

    /// Indicates [UTF-EBCDIC](https://www.unicode.org/reports/tr16/) BOM was detected.
    UtfEbcdic,

    /// Indicates [UTF-1](https://en.wikipedia.org/wiki/UTF-1) BOM was detected.
    Utf1,

    /// Indicates [UTF-7](https://tools.ietf.org/html/rfc2152) BOM was detected.
    Utf7,

    /// Indicates [UTF-8](https://tools.ietf.org/html/rfc3629) BOM was detected.
    Utf8,

    /// Indicates [UTF-16](https://tools.ietf.org/html/rfc2781) (big-endian) BOM was detected.
    Utf16Be,

    /// Indicates [UTF-16](https://tools.ietf.org/html/rfc2781) (little-endian) BOM was detected.
    Utf16Le,

    /// Indicates [UTF-32](https://www.unicode.org/reports/tr19/) (big-endian) BOM was detected.
    Utf32Be,

    /// Indicates [UTF-32](https://www.unicode.org/reports/tr19/) (little-endian) BOM was detected.
    Utf32Le,

    /// Returns the size in bytes of the BOM.
    pub fn len(): usize {
        return switch (_) {
            Bom.Null => 0,
            Bom.Bocu1 => 3,
            Bom.Gb18030 => 4,
            Bom.Scsu => 3,
            Bom.UtfEbcdic => 4,
            Bom.Utf1 => 3,
            Bom.Utf7 => 4,
            Bom.Utf8 => 3,
            Bom.Utf16Be => 2,
            Bom.Utf16Le => 2,
            Bom.Utf32Be => 4,
            Bom.Utf32Le => 4,
        };
    }

    /// Returns a human-readable string representation of the BOM type (`AsRef<str>`).
    pub fn asStr(): []const u8 {
        return switch (_) {
            Bom.Null => "[not set]",
            Bom.Bocu1 => "BOCU-1",
            Bom.Gb18030 => "GB 18030",
            Bom.Scsu => "SCSU",
            Bom.UtfEbcdic => "UTF-EBCDIC",
            Bom.Utf1 => "UTF-1",
            Bom.Utf7 => "UTF-7",
            Bom.Utf8 => "UTF-8",
            Bom.Utf16Be => "UTF-16 (big-endian)",
            Bom.Utf16Le => "UTF-16 (little-endian)",
            Bom.Utf32Be => "UTF-32 (big-endian)",
            Bom.Utf32Le => "UTF-32 (little-endian)",
        };
    }

    /// Returns the BOM byte-array literal (`AsRef<[u8]>`).
    ///
    /// Note that for UTF-7, only the first three bytes of the BOM are returned.
    /// That's because the last two bits of the fourth byte belong to the following
    /// character, so it's impossible to return the fourth byte without further context.
    /// Possible values for the missing fourth byte are `0x38`, `0x39`, `0x2b`, and `0x2f`.
    pub fn asBytes(): []const u8 {
        return switch (_) {
            Bom.Null => &BOM_BYTES_NULL,
            Bom.Bocu1 => &BOM_BYTES_BOCU1,
            Bom.Gb18030 => &BOM_BYTES_GB18030,
            Bom.Scsu => &BOM_BYTES_SCSU,
            Bom.UtfEbcdic => &BOM_BYTES_UTF_EBCDIC,
            Bom.Utf1 => &BOM_BYTES_UTF1,
            Bom.Utf7 => &BOM_BYTES_UTF7,
            Bom.Utf8 => &BOM_BYTES_UTF8,
            Bom.Utf16Be => &BOM_BYTES_UTF16_BE,
            Bom.Utf16Le => &BOM_BYTES_UTF16_LE,
            Bom.Utf32Be => &BOM_BYTES_UTF32_BE,
            Bom.Utf32Le => &BOM_BYTES_UTF32_LE,
        };
    }

    /// Formats the BOM type as a display string (`Display`).
    pub fn display(): []const u8 {
        return _.asStr();
    }

    /// Returns true if two `Bom` values are equal (`PartialEq` / `Eq`).
    pub fn eql(other: Bom): bool {
        return _ == other;
    }

    /// Returns the default/empty BOM type, `Bom.Null` (`Default`).
    pub static fn defaultVal(): Bom {
        return Bom.Null;
    }

    /// Detect the BOM type from a byte slice (`From<&[u8]>`).
    pub static fn fromSlice(slice: []const u8): Bom {
        if (slice.len >= 2) {
            const first = slice[0];
            if (first == 0) {
                const tail: [3]u8 = [0, 0xfe, 0xff];
                if (compareTail(slice, &tail)) {
                    return Bom.Utf32Be;
                }
            } else if (first == 0x0e) {
                const tail: [2]u8 = [0xfe, 0xff];
                if (compareTail(slice, &tail)) {
                    return Bom.Scsu;
                }
            } else if (first == 0x2b) {
                const tail: [2]u8 = [0x2f, 0x76];
                if (compareTailWithLen(slice, 4, &tail, 1)
                    && (slice[3] == 0x38
                        || slice[3] == 0x39
                        || slice[3] == 0x2b
                        || slice[3] == 0x2f))
                {
                    return Bom.Utf7;
                }
            } else if (first == 0x84) {
                const tail: [3]u8 = [0x31, 0x95, 0x33];
                if (compareTail(slice, &tail)) {
                    return Bom.Gb18030;
                }
            } else if (first == 0xdd) {
                const tail: [3]u8 = [0x73, 0x66, 0x73];
                if (compareTail(slice, &tail)) {
                    return Bom.UtfEbcdic;
                }
            } else if (first == 0xef) {
                const tail: [2]u8 = [0xbb, 0xbf];
                if (compareTail(slice, &tail)) {
                    return Bom.Utf8;
                }
            } else if (first == 0xf7) {
                const tail: [2]u8 = [0x64, 0x4c];
                if (compareTail(slice, &tail)) {
                    return Bom.Utf1;
                }
            } else if (first == 0xfb) {
                const tail: [2]u8 = [0xee, 0x28];
                if (compareTail(slice, &tail)) {
                    return Bom.Bocu1;
                }
            } else if (first == 0xfe) {
                if (slice[1] == 0xff) {
                    return Bom.Utf16Be;
                }
            } else if (first == 0xff) {
                if (slice[1] == 0xfe) {
                    const zeros: [2]u8 = [0, 0];
                    if (compareTailFrom(slice, &zeros, 2)) {
                        return Bom.Utf32Le;
                    }
                    return Bom.Utf16Le;
                }
            }
        }

        return Bom.Null;
    }

    /// Detect the BOM type from up to 4 bytes read from a file/buffer,
    /// mirroring `From<&mut File>` where short buffers (2 or 3 bytes) are handled
    /// and I/O errors are swallowed returning `Bom.Null`.
    pub static fn fromFileBytes(bytes: []const u8): Bom {
        if (bytes.len >= 4) {
            return Bom.fromSlice(bytes[0..4]);
        }
        if (bytes.len == 3) {
            return Bom.fromSlice(bytes[0..3]);
        }
        if (bytes.len == 2) {
            return Bom.fromSlice(bytes[0..2]);
        }
        return Bom.Null;
    }

    /// Parse the BOM type from the file located at `path` (`FromStr` for `Bom`).
    /// Returns `error.FileNotFound` if `path` does not exist.
    pub static fn fromPath(path: []const u8): Bom! {
        if (!exists(path)) {
            return error.FileNotFound;
        }
        const content = readFileSync(path);
        return Bom.fromFileBytes(content);
    }

    /// Strip this BOM's prefix bytes from `slice` if present.
    pub fn stripPrefix(slice: []const u8): []const u8 {
        const bom_len = _.len();
        if (bom_len == 0 || slice.len < bom_len) {
            return slice;
        }
        if (Bom.fromSlice(slice) == _) {
            return slice[bom_len..];
        }
        return slice;
    }
}

/// Convenience function: detect the `Bom` from a byte slice.
export fn detectBom(slice: []const u8): Bom {
    return Bom.fromSlice(slice);
}

/// Convenience function: detect the `Bom` from a file path on disk.
export fn detectBomFromPath(path: []const u8): Bom! {
    return Bom.fromPath(path);
}

/// Convenience function: detect and strip any leading BOM from a byte slice.
export fn stripBom(slice: []const u8): []const u8 {
    const bom = Bom.fromSlice(slice);
    return bom.stripPrefix(slice);
}
