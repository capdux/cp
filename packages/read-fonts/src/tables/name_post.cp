// OpenType naming (`name`) and PostScript (`post`) tables.
//
// Ported from `read_fonts::tables::{name, post}` (crates.io/read-fonts@0.47.0).

const std = @import("std");
import {
    FontData,
    Cursor,
    ReadError,
    U16Array,
    I16Array,
    U32Array,
    GlyphId16Array,
    Offset16Array,
    Offset32Array,
    checkedMulUsize,
    checkedAddUsize,
} from "../font_data.cp";
import {
    Tag,
    Fixed,
    F2Dot14,
    FWord,
    UfWord,
    GlyphId,
    GlyphId16,
    NameId,
    Offset16,
    Offset32,
    Version16Dot16,
    MajorMinor,
    LongDateTime,
    readBeU16,
    readBeI16,
    readBeU32,
    readBeI32,
} from "../../../font-types/src/index.cp";

// ============================================================================
// Platform & Encoding Definitions (`name` & `cmap`)
// ============================================================================

/// Unicode Replacement Character (`U+FFFD`).
pub const UNICODE_REPLACEMENT_CHAR: u32 = 0xFFFD;

/// OpenType platform identifier (`platformID`).
pub enum PlatformId {
    /// Platform 0: Unicode.
    Unicode,
    /// Platform 1: Macintosh (Script Manager code).
    Macintosh,
    /// Platform 2: ISO (deprecated).
    Iso,
    /// Platform 3: Windows.
    Windows,
    /// Platform 4: Custom.
    Custom,
    /// Unrecognized platform ID.
    Unknown,
}

pub fn platformIdFromU16(raw: u16): PlatformId {
    if (raw == 0) return PlatformId.Unicode;
    if (raw == 1) return PlatformId.Macintosh;
    if (raw == 2) return PlatformId.Iso;
    if (raw == 3) return PlatformId.Windows;
    if (raw == 4) return PlatformId.Custom;
    return PlatformId.Unknown;
}

pub fn platformIdToU16(pid: PlatformId): u16 {
    return switch (pid) {
        .Unicode => 0,
        .Macintosh => 1,
        .Iso => 2,
        .Windows => 3,
        .Custom => 4,
        .Unknown => 0xFFFF,
    };
}

/// Character encoding used to decode a `NameRecord` string.
pub enum NameEncoding {
    /// Big-endian UTF-16 (Unicode platform or Windows encoding 0, 1, 10).
    Utf16Be,
    /// Classic Macintosh Roman single-byte encoding (Macintosh encoding 0).
    MacRoman,
    /// Unsupported or unknown encoding.
    Unknown,
}

/// Determine the `NameEncoding` from OpenType `(platformId, encodingId)`.
pub fn nameEncodingFromIds(platformId: u16, encodingId: u16): NameEncoding {
    if (platformId == 0) {
        return NameEncoding.Utf16Be;
    }
    if (platformId == 1 && encodingId == 0) {
        return NameEncoding.MacRoman;
    }
    if (platformId == 3 && (encodingId == 0 || encodingId == 1 || encodingId == 10)) {
        return NameEncoding.Utf16Be;
    }
    return NameEncoding.Unknown;
}

// ============================================================================
// MacRoman Codec (`MacRomanDecoder`)
// ============================================================================

/// Lookup table mapping Mac OS Roman bytes `128..=255` to Unicode scalar values.
pub const MAC_ROMAN_DECODE_TABLE: [128]u16 = [
    196, 197, 199, 201, 209, 214, 220, 225, 224, 226, 228, 227, 229, 231, 233, 232,
    234, 235, 237, 236, 238, 239, 241, 243, 242, 244, 246, 245, 250, 249, 251, 252,
    8224, 176, 162, 163, 167, 8226, 182, 223, 174, 169, 8482, 180, 168, 8800, 198, 216,
    8734, 177, 8804, 8805, 165, 181, 8706, 8721, 8719, 960, 8747, 170, 186, 937, 230, 248,
    191, 161, 172, 8730, 402, 8776, 8710, 171, 187, 8230, 160, 192, 195, 213, 338, 339,
    8211, 8212, 8220, 8221, 8216, 8217, 247, 9674, 255, 376, 8260, 8364, 8249, 8250, 64257, 64258,
    8225, 183, 8218, 8222, 8240, 194, 202, 193, 203, 200, 205, 206, 207, 204, 211, 212,
    63743, 210, 218, 219, 217, 305, 710, 732, 175, 728, 729, 730, 184, 733, 731, 711,
];

/// Sorted `(unicodeScalar, macRomanByte)` entry for reverse MacRoman lookup.
pub struct MacRomanEncodeEntry {
    pub unicode: u16;
    pub macByte: u8;
}

/// Sorted lookup table for encoding Unicode scalars (`>= 128`) back to Mac OS Roman bytes.
pub const MAC_ROMAN_ENCODE_TABLE: [128]MacRomanEncodeEntry = [
    MacRomanEncodeEntry { unicode: 160, macByte: 202 },
    MacRomanEncodeEntry { unicode: 161, macByte: 193 },
    MacRomanEncodeEntry { unicode: 162, macByte: 162 },
    MacRomanEncodeEntry { unicode: 163, macByte: 163 },
    MacRomanEncodeEntry { unicode: 165, macByte: 180 },
    MacRomanEncodeEntry { unicode: 167, macByte: 164 },
    MacRomanEncodeEntry { unicode: 168, macByte: 172 },
    MacRomanEncodeEntry { unicode: 169, macByte: 169 },
    MacRomanEncodeEntry { unicode: 170, macByte: 187 },
    MacRomanEncodeEntry { unicode: 171, macByte: 199 },
    MacRomanEncodeEntry { unicode: 172, macByte: 194 },
    MacRomanEncodeEntry { unicode: 174, macByte: 168 },
    MacRomanEncodeEntry { unicode: 175, macByte: 248 },
    MacRomanEncodeEntry { unicode: 176, macByte: 161 },
    MacRomanEncodeEntry { unicode: 177, macByte: 177 },
    MacRomanEncodeEntry { unicode: 180, macByte: 171 },
    MacRomanEncodeEntry { unicode: 181, macByte: 181 },
    MacRomanEncodeEntry { unicode: 182, macByte: 166 },
    MacRomanEncodeEntry { unicode: 183, macByte: 225 },
    MacRomanEncodeEntry { unicode: 184, macByte: 252 },
    MacRomanEncodeEntry { unicode: 186, macByte: 188 },
    MacRomanEncodeEntry { unicode: 187, macByte: 200 },
    MacRomanEncodeEntry { unicode: 191, macByte: 192 },
    MacRomanEncodeEntry { unicode: 192, macByte: 203 },
    MacRomanEncodeEntry { unicode: 193, macByte: 231 },
    MacRomanEncodeEntry { unicode: 194, macByte: 229 },
    MacRomanEncodeEntry { unicode: 195, macByte: 204 },
    MacRomanEncodeEntry { unicode: 196, macByte: 128 },
    MacRomanEncodeEntry { unicode: 197, macByte: 129 },
    MacRomanEncodeEntry { unicode: 198, macByte: 174 },
    MacRomanEncodeEntry { unicode: 199, macByte: 130 },
    MacRomanEncodeEntry { unicode: 200, macByte: 233 },
    MacRomanEncodeEntry { unicode: 201, macByte: 131 },
    MacRomanEncodeEntry { unicode: 202, macByte: 230 },
    MacRomanEncodeEntry { unicode: 203, macByte: 232 },
    MacRomanEncodeEntry { unicode: 204, macByte: 237 },
    MacRomanEncodeEntry { unicode: 205, macByte: 234 },
    MacRomanEncodeEntry { unicode: 206, macByte: 235 },
    MacRomanEncodeEntry { unicode: 207, macByte: 236 },
    MacRomanEncodeEntry { unicode: 209, macByte: 132 },
    MacRomanEncodeEntry { unicode: 210, macByte: 241 },
    MacRomanEncodeEntry { unicode: 211, macByte: 238 },
    MacRomanEncodeEntry { unicode: 212, macByte: 239 },
    MacRomanEncodeEntry { unicode: 213, macByte: 205 },
    MacRomanEncodeEntry { unicode: 214, macByte: 133 },
    MacRomanEncodeEntry { unicode: 216, macByte: 175 },
    MacRomanEncodeEntry { unicode: 217, macByte: 244 },
    MacRomanEncodeEntry { unicode: 218, macByte: 242 },
    MacRomanEncodeEntry { unicode: 219, macByte: 243 },
    MacRomanEncodeEntry { unicode: 220, macByte: 134 },
    MacRomanEncodeEntry { unicode: 223, macByte: 167 },
    MacRomanEncodeEntry { unicode: 224, macByte: 136 },
    MacRomanEncodeEntry { unicode: 225, macByte: 135 },
    MacRomanEncodeEntry { unicode: 226, macByte: 137 },
    MacRomanEncodeEntry { unicode: 227, macByte: 139 },
    MacRomanEncodeEntry { unicode: 228, macByte: 138 },
    MacRomanEncodeEntry { unicode: 229, macByte: 140 },
    MacRomanEncodeEntry { unicode: 230, macByte: 190 },
    MacRomanEncodeEntry { unicode: 231, macByte: 141 },
    MacRomanEncodeEntry { unicode: 232, macByte: 143 },
    MacRomanEncodeEntry { unicode: 233, macByte: 142 },
    MacRomanEncodeEntry { unicode: 234, macByte: 144 },
    MacRomanEncodeEntry { unicode: 235, macByte: 145 },
    MacRomanEncodeEntry { unicode: 236, macByte: 147 },
    MacRomanEncodeEntry { unicode: 237, macByte: 146 },
    MacRomanEncodeEntry { unicode: 238, macByte: 148 },
    MacRomanEncodeEntry { unicode: 239, macByte: 149 },
    MacRomanEncodeEntry { unicode: 241, macByte: 150 },
    MacRomanEncodeEntry { unicode: 242, macByte: 152 },
    MacRomanEncodeEntry { unicode: 243, macByte: 151 },
    MacRomanEncodeEntry { unicode: 244, macByte: 153 },
    MacRomanEncodeEntry { unicode: 245, macByte: 155 },
    MacRomanEncodeEntry { unicode: 246, macByte: 154 },
    MacRomanEncodeEntry { unicode: 247, macByte: 214 },
    MacRomanEncodeEntry { unicode: 248, macByte: 191 },
    MacRomanEncodeEntry { unicode: 249, macByte: 157 },
    MacRomanEncodeEntry { unicode: 250, macByte: 156 },
    MacRomanEncodeEntry { unicode: 251, macByte: 158 },
    MacRomanEncodeEntry { unicode: 252, macByte: 159 },
    MacRomanEncodeEntry { unicode: 255, macByte: 216 },
    MacRomanEncodeEntry { unicode: 305, macByte: 245 },
    MacRomanEncodeEntry { unicode: 338, macByte: 206 },
    MacRomanEncodeEntry { unicode: 339, macByte: 207 },
    MacRomanEncodeEntry { unicode: 376, macByte: 217 },
    MacRomanEncodeEntry { unicode: 402, macByte: 196 },
    MacRomanEncodeEntry { unicode: 710, macByte: 246 },
    MacRomanEncodeEntry { unicode: 711, macByte: 255 },
    MacRomanEncodeEntry { unicode: 728, macByte: 249 },
    MacRomanEncodeEntry { unicode: 729, macByte: 250 },
    MacRomanEncodeEntry { unicode: 730, macByte: 251 },
    MacRomanEncodeEntry { unicode: 731, macByte: 254 },
    MacRomanEncodeEntry { unicode: 732, macByte: 247 },
    MacRomanEncodeEntry { unicode: 733, macByte: 253 },
    MacRomanEncodeEntry { unicode: 937, macByte: 189 },
    MacRomanEncodeEntry { unicode: 960, macByte: 185 },
    MacRomanEncodeEntry { unicode: 8211, macByte: 208 },
    MacRomanEncodeEntry { unicode: 8212, macByte: 209 },
    MacRomanEncodeEntry { unicode: 8216, macByte: 212 },
    MacRomanEncodeEntry { unicode: 8217, macByte: 213 },
    MacRomanEncodeEntry { unicode: 8218, macByte: 226 },
    MacRomanEncodeEntry { unicode: 8220, macByte: 210 },
    MacRomanEncodeEntry { unicode: 8221, macByte: 211 },
    MacRomanEncodeEntry { unicode: 8222, macByte: 227 },
    MacRomanEncodeEntry { unicode: 8224, macByte: 160 },
    MacRomanEncodeEntry { unicode: 8225, macByte: 224 },
    MacRomanEncodeEntry { unicode: 8226, macByte: 165 },
    MacRomanEncodeEntry { unicode: 8230, macByte: 201 },
    MacRomanEncodeEntry { unicode: 8240, macByte: 228 },
    MacRomanEncodeEntry { unicode: 8249, macByte: 220 },
    MacRomanEncodeEntry { unicode: 8250, macByte: 221 },
    MacRomanEncodeEntry { unicode: 8260, macByte: 218 },
    MacRomanEncodeEntry { unicode: 8364, macByte: 219 },
    MacRomanEncodeEntry { unicode: 8482, macByte: 170 },
    MacRomanEncodeEntry { unicode: 8706, macByte: 182 },
    MacRomanEncodeEntry { unicode: 8710, macByte: 198 },
    MacRomanEncodeEntry { unicode: 8719, macByte: 184 },
    MacRomanEncodeEntry { unicode: 8721, macByte: 183 },
    MacRomanEncodeEntry { unicode: 8730, macByte: 195 },
    MacRomanEncodeEntry { unicode: 8734, macByte: 176 },
    MacRomanEncodeEntry { unicode: 8747, macByte: 186 },
    MacRomanEncodeEntry { unicode: 8776, macByte: 197 },
    MacRomanEncodeEntry { unicode: 8800, macByte: 173 },
    MacRomanEncodeEntry { unicode: 8804, macByte: 178 },
    MacRomanEncodeEntry { unicode: 8805, macByte: 179 },
    MacRomanEncodeEntry { unicode: 9674, macByte: 215 },
    MacRomanEncodeEntry { unicode: 63743, macByte: 240 },
    MacRomanEncodeEntry { unicode: 64257, macByte: 222 },
    MacRomanEncodeEntry { unicode: 64258, macByte: 223 },
];

/// Decoder and encoder for Macintosh Roman (`platformID=1, encodingID=0`) strings.
pub struct MacRomanDecoder {
    pub data: []const u8;
    pub pos: usize;

    pub const START_REMAP: u8 = 128;

    pub static fn new(bytes: []const u8): MacRomanDecoder {
        return MacRomanDecoder { data: bytes, pos: 0 };
    }

    /// Decode a single Mac OS Roman byte into a Unicode scalar value (`u32`).
    pub static fn decodeByte(raw: u8): u32 {
        if (raw < MacRomanDecoder.START_REMAP) {
            return @as(u32, raw);
        }
        const idx = @as(usize, raw - MacRomanDecoder.START_REMAP);
        return @as(u32, MAC_ROMAN_DECODE_TABLE[idx]);
    }

    /// Encode a Unicode scalar value into a Mac OS Roman byte, if representable.
    pub static fn encodeCodepoint(cp: u32): u8? {
        if (cp < 128) {
            return @as(u8, @intCast(cp));
        }
        if (cp > 0xFFFF) return null;
        const target = @as(u16, @intCast(cp));
        let lo: usize = 0;
        let hi: usize = MAC_ROMAN_ENCODE_TABLE.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const entry = MAC_ROMAN_ENCODE_TABLE[mid];
            if (entry.unicode == target) {
                return entry.macByte;
            } else if (entry.unicode < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Advance and return the next decoded Unicode scalar value.
    pub fn next(*_): u32? {
        if (_.pos >= _.data.len) return null;
        const b = _.data[_.pos];
        _.pos += 1;
        return MacRomanDecoder.decodeByte(b);
    }
}

// ============================================================================
// UTF-16BE Decoder (`Utf16BeIter`)
// ============================================================================

/// Iterator decoding big-endian UTF-16 byte slices into Unicode scalar values (`u32`).
///
/// Unpaired high or low surrogates yield `U+FFFD` (`UNICODE_REPLACEMENT_CHAR`).
/// When a high surrogate is followed by a non-low code unit, the cursor rewinds so
/// the following code unit is decoded intact on the next step.
pub struct Utf16BeIter {
    pub data: []const u8;
    pub pos: usize;

    pub static fn new(bytes: []const u8): Utf16BeIter {
        return Utf16BeIter { data: bytes, pos: 0 };
    }

    fn bumpU16(*_): u16? {
        if (_.pos + 2 > _.data.len) return null;
        const val = readBeU16([_.data[_.pos], _.data[_.pos + 1]]);
        _.pos += 2;
        return val;
    }

    pub fn next(*_): u32? {
        const c1raw = _.bumpU16() orelse return null;
        const c1 = @as(u32, c1raw);
        if (c1 >= 0xD800 && c1 < 0xDC00) {
            if (c2raw := _.bumpU16()) {
                if (c2raw >= 0xDC00 && c2raw <= 0xDFFF) {
                    const hi = (c1 & 0x3FF) << 10;
                    const lo = @as(u32, c2raw) & 0x3FF;
                    return hi + lo + 0x10000;
                }
                // Unpaired high surrogate: rewind so c2raw is decoded on next call.
                _.pos -= 2;
                return UNICODE_REPLACEMENT_CHAR;
            }
            return UNICODE_REPLACEMENT_CHAR;
        }
        if (c1 >= 0xDC00 && c1 <= 0xDFFF) {
            return UNICODE_REPLACEMENT_CHAR;
        }
        return c1;
    }
}

// ============================================================================
// `NameString` & Character Iterator
// ============================================================================

/// Zero-copy view over an encoded string entry in the `name` table.
pub struct NameString {
    pub bytes: []const u8;
    pub encoding: NameEncoding;

    pub static fn new(bytes: []const u8, encoding: NameEncoding): NameString {
        return NameString { bytes: bytes, encoding: encoding };
    }

    pub fn rawBytes(): []const u8 {
        return _.bytes;
    }

    pub fn isSupportedEncoding(): bool {
        return switch (_.encoding) {
            .Utf16Be, .MacRoman => true,
            .Unknown => false,
        };
    }

    /// Return an iterator over decoded Unicode scalar values (`u32`).
    pub fn chars(): NameCharIter {
        return NameCharIter {
            utf16: Utf16BeIter.new(_.bytes),
            mac: MacRomanDecoder.new(_.bytes),
            encoding: _.encoding,
        };
    }

    /// Count the number of decoded Unicode scalar values in this string.
    pub fn charCount(): usize {
        let it = _.chars();
        let count: usize = 0;
        while (it.next() != null) {
            count += 1;
        }
        return count;
    }

    /// Compare this decoded `NameString` against an ASCII/UTF-8 byte slice for equality.
    pub fn eqlAscii(expected: []const u8): bool {
        let it = _.chars();
        let i: usize = 0;
        while (cp := it.next()) {
            if (i >= expected.len) return false;
            if (cp != @as(u32, expected[i])) return false;
            i += 1;
        }
        return i == expected.len;
    }

    /// Decode this `NameString` into a newly allocated UTF-8 byte slice.
    pub fn toUtf8(allocator: std.mem.Allocator): ([]u8)! {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let it = _.chars();
        let encBuf: [4]u8 = [0, 0, 0, 0];
        while (cp := it.next()) {
            const scalar: u21 = if (cp <= 0x10FFFF) @as(u21, @intCast(cp)) else @as(u21, 0xFFFD);
            const n = std.unicode.utf8Encode(scalar, encBuf[0..4]) catch 0;
            if (n > 0) {
                try out.appendSlice(allocator, encBuf[0..n]);
            }
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Iterator over decoded Unicode scalar values (`u32`) of a `NameString`.
pub struct NameCharIter {
    pub utf16: Utf16BeIter;
    pub mac: MacRomanDecoder;
    pub encoding: NameEncoding;

    pub fn next(*_): u32? {
        return switch (_.encoding) {
            .Utf16Be => _.utf16.next(),
            .MacRoman => _.mac.next(),
            .Unknown => null,
        };
    }
}

// ============================================================================
// `name` — Naming Table
// ============================================================================

/// A 12-byte name record inside the OpenType `name` table.
pub struct NameRecord {
    pub platformIdRaw: u16;
    pub encodingId: u16;
    pub languageId: u16;
    pub nameId: NameId;
    pub length: u16;
    pub stringOffset: Offset16;

    pub const RAW_BYTE_LEN: usize = 12;

    /// Typed `PlatformId` enum.
    pub fn platformId(): PlatformId {
        return platformIdFromU16(_.platformIdRaw);
    }

    /// Resolved `NameEncoding` for this record.
    pub fn encoding(): NameEncoding {
        return nameEncodingFromIds(_.platformIdRaw, _.encodingId);
    }

    /// Returns `true` if this record is encoded in Unicode UTF-16BE.
    pub fn isUnicode(): bool {
        return _.platformIdRaw == 0 || (_.platformIdRaw == 3 && (_.encodingId == 0 || _.encodingId == 1 || _.encodingId == 10));
    }

    /// Returns `true` if this record uses a format 1 language tag (`languageId >= 0x8000`).
    pub fn usesLangTag(): bool {
        return _.languageId >= 0x8000;
    }

    /// Index into `Name.langTagRecords` when `usesLangTag()` is `true`.
    pub fn langTagIndex(): usize? {
        if (!_.usesLangTag()) return null;
        return @as(usize, _.languageId - 0x8000);
    }

    /// Resolve this record's string from `Name.stringData()`.
    pub fn string(strData: FontData): NameString! {
        const start = _.stringOffset.toUsize();
        const byteLen = @as(usize, _.length);
        const raw = try strData.readBytes(start, byteLen);
        return NameString.new(raw, _.encoding());
    }
}

/// A 4-byte language-tag record in a version 1 `name` table.
pub struct LangTagRecord {
    /// Language-tag string length (in bytes).
    pub length: u16;
    /// Language-tag string offset from start of storage area (in bytes).
    pub langTagOffset: Offset16;

    pub const RAW_BYTE_LEN: usize = 4;

    /// Resolve the BCP-47 language tag string (always UTF-16BE) from `Name.stringData()`.
    pub fn langTag(strData: FontData): NameString! {
        const start = _.langTagOffset.toUsize();
        const byteLen = @as(usize, _.length);
        const raw = try strData.readBytes(start, byteLen);
        return NameString.new(raw, NameEncoding.Utf16Be);
    }
}

/// The OpenType [`name`](https://learn.microsoft.com/en-us/typography/opentype/spec/name) table.
///
/// Supports both Format 0 and Format 1 (with BCP-47 `LangTagRecord` entries).
pub struct Name {
    pub data: FontData;
    pub ver: u16;
    pub recCount: u16;
    pub strOffset: u16;
    pub tagCount: u16;
    pub tagArrayOffset: usize;

    pub const HEADER_BYTE_LEN: usize = 6;

    pub static fn read(data: FontData): Name! {
        if (data.len() < Name.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readU16(0);
        if (ver != 0 && ver != 1) {
            return ReadError.InvalidVersion;
        }
        const recCount = try data.readU16(2);
        const strOffset = try data.readU16(4);
        const recsBytes = try checkedMulUsize(@as(usize, recCount), NameRecord.RAW_BYTE_LEN);
        const recsEnd = try checkedAddUsize(Name.HEADER_BYTE_LEN, recsBytes);
        if (data.len() < recsEnd) {
            return ReadError.OutOfBounds;
        }
        let tagCount: u16 = 0;
        let tagArrayOff: usize = recsEnd;
        if (ver == 1) {
            if (data.len() < recsEnd + 2) {
                return ReadError.OutOfBounds;
            }
            tagCount = try data.readU16(recsEnd);
            tagArrayOff = recsEnd + 2;
            const tagsBytes = try checkedMulUsize(@as(usize, tagCount), LangTagRecord.RAW_BYTE_LEN);
            const tagsEnd = try checkedAddUsize(tagArrayOff, tagsBytes);
            if (data.len() < tagsEnd) {
                return ReadError.OutOfBounds;
            }
        }
        return Name {
            data: data,
            ver: ver,
            recCount: recCount,
            strOffset: strOffset,
            tagCount: tagCount,
            tagArrayOffset: tagArrayOff,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Table format (`0` or `1`).
    pub fn format(): u16 {
        return _.ver;
    }

    /// Number of `NameRecord` entries.
    pub fn count(): u16 {
        return _.recCount;
    }

    /// Offset to start of string storage (from start of `name` table).
    pub fn storageOffset(): u16 {
        return _.strOffset;
    }

    /// The `FontData` slice containing the encoded string storage area.
    pub fn stringData(): FontData {
        return _.data.splitOff(@as(usize, _.strOffset)) orelse FontData.EMPTY;
    }

    /// Read the `NameRecord` at `index`.
    pub fn nameRecord(index: usize): NameRecord? {
        if (index >= @as(usize, _.recCount)) return null;
        const off = Name.HEADER_BYTE_LEN + index * NameRecord.RAW_BYTE_LEN;
        const pid = _.data.readU16(off) catch return null;
        const eid = _.data.readU16(off + 2) catch return null;
        const lid = _.data.readU16(off + 4) catch return null;
        const nid = _.data.readNameId(off + 6) catch return null;
        const len = _.data.readU16(off + 8) catch return null;
        const soff = _.data.readOffset16(off + 10) catch return null;
        return NameRecord {
            platformIdRaw: pid,
            encodingId: eid,
            languageId: lid,
            nameId: nid,
            length: len,
            stringOffset: soff,
        };
    }

    /// Number of `LangTagRecord` entries (always 0 for Format 0).
    pub fn langTagCount(): u16 {
        return _.tagCount;
    }

    /// Read the `LangTagRecord` at `index` (Format 1 only).
    pub fn langTagRecord(index: usize): LangTagRecord? {
        if (_.ver != 1 || index >= @as(usize, _.tagCount)) return null;
        const off = _.tagArrayOffset + index * LangTagRecord.RAW_BYTE_LEN;
        const len = _.data.readU16(off) catch return null;
        const soff = _.data.readOffset16(off + 2) catch return null;
        return LangTagRecord {
            length: len,
            langTagOffset: soff,
        };
    }

    /// Find the first `NameRecord` matching `targetId` with a supported encoding,
    /// preferring Unicode (Windows / Unicode platform) over MacRoman.
    pub fn findBestRecord(targetId: NameId): NameRecord? {
        let fallback: NameRecord? = null;
        let i: usize = 0;
        const n = @as(usize, _.recCount);
        while (i < n) {
            if (rec := _.nameRecord(i)) {
                if (rec.nameId.eql(targetId)) {
                    if (rec.isUnicode()) {
                        return rec;
                    }
                    if (fallback == null) {
                        const enc = rec.encoding();
                        if (enc == NameEncoding.MacRoman) {
                            fallback = rec;
                        }
                    }
                }
            }
            i += 1;
        }
        return fallback;
    }

    /// Resolve the best string for `targetId`, or `null` if not found or unreadable.
    pub fn getString(targetId: NameId): NameString? {
        const rec = _.findBestRecord(targetId) orelse return null;
        return rec.string(_.stringData()) catch return null;
    }

    pub fn iter(): NameRecordIter {
        return NameRecordIter { table: _, index: 0 };
    }
}

/// Iterator over all `NameRecord` entries in a `Name` table.
pub struct NameRecordIter {
    pub table: Name;
    pub index: usize;

    pub fn next(*_): NameRecord? {
        const rec = _.table.nameRecord(_.index) orelse return null;
        _.index += 1;
        return rec;
    }
}

// ============================================================================
// `post` — PostScript Table & Standard 258 Macintosh Glyph Names
// ============================================================================

/// The 258 standard Macintosh TrueType glyph names defined by the OpenType `post` spec.
pub const MACINTOSH_GLYPH_NAMES: [258][]const u8 = [
    ".notdef", ".null", "nonmarkingreturn", "space", "exclam", "quotedbl", "numbersign", "dollar",
    "percent", "ampersand", "quotesingle", "parenleft", "parenright", "asterisk", "plus", "comma",
    "hyphen", "period", "slash", "zero", "one", "two", "three", "four", "five", "six", "seven",
    "eight", "nine", "colon", "semicolon", "less", "equal", "greater", "question", "at", "A", "B",
    "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U",
    "V", "W", "X", "Y", "Z", "bracketleft", "backslash", "bracketright", "asciicircum",
    "underscore", "grave", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n",
    "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z", "braceleft", "bar", "braceright",
    "asciitilde", "Adieresis", "Aring", "Ccedilla", "Eacute", "Ntilde", "Odieresis", "Udieresis",
    "aacute", "agrave", "acircumflex", "adieresis", "atilde", "aring", "ccedilla", "eacute",
    "egrave", "ecircumflex", "edieresis", "iacute", "igrave", "icircumflex", "idieresis", "ntilde",
    "oacute", "ograve", "ocircumflex", "odieresis", "otilde", "uacute", "ugrave", "ucircumflex",
    "udieresis", "dagger", "degree", "cent", "sterling", "section", "bullet", "paragraph",
    "germandbls", "registered", "copyright", "trademark", "acute", "dieresis", "notequal", "AE",
    "Oslash", "infinity", "plusminus", "lessequal", "greaterequal", "yen", "mu", "partialdiff",
    "summation", "product", "pi", "integral", "ordfeminine", "ordmasculine", "Omega", "ae",
    "oslash", "questiondown", "exclamdown", "logicalnot", "radical", "florin", "approxequal",
    "Delta", "guillemotleft", "guillemotright", "ellipsis", "nonbreakingspace", "Agrave", "Atilde",
    "Otilde", "OE", "oe", "endash", "emdash", "quotedblleft", "quotedblright", "quoteleft",
    "quoteright", "divide", "lozenge", "ydieresis", "Ydieresis", "fraction", "currency",
    "guilsinglleft", "guilsinglright", "fi", "fl", "daggerdbl", "periodcentered", "quotesinglbase",
    "quotedblbase", "perthousand", "Acircumflex", "Ecircumflex", "Aacute", "Edieresis", "Egrave",
    "Iacute", "Icircumflex", "Idieresis", "Igrave", "Oacute", "Ocircumflex", "apple", "Ograve",
    "Uacute", "Ucircumflex", "Ugrave", "dotlessi", "circumflex", "tilde", "macron", "breve",
    "dotaccent", "ring", "cedilla", "hungarumlaut", "ogonek", "caron", "Lslash", "lslash",
    "Scaron", "scaron", "Zcaron", "zcaron", "brokenbar", "Eth", "eth", "Yacute", "yacute", "Thorn",
    "thorn", "minus", "multiply", "onesuperior", "twosuperior", "threesuperior", "onehalf",
    "onequarter", "threequarters", "franc", "Gbreve", "gbreve", "Idotaccent", "Scedilla",
    "scedilla", "Cacute", "cacute", "Ccaron", "ccaron", "dcroat",
];

/// Classified version of an OpenType `post` table.
pub enum PostVersion {
    /// Version 1.0 (`0x00010000`): exactly the 258 standard Mac glyph names.
    Version10,
    /// Version 2.0 (`0x00020000`): custom glyph name index + Pascal string table.
    Version20,
    /// Version 2.5 (`0x00025000`): deprecated Apple offset table.
    Version25,
    /// Version 3.0 (`0x00030000`): no PostScript glyph names stored.
    Version30,
    /// Version 4.0 (`0x00040000`): legacy Apple CID-keyed table.
    Version40,
    /// Unrecognized version.
    Unknown,
}

pub fn postVersionFromFixed(ver: Version16Dot16): PostVersion {
    if (ver.raw == 0x00010000) return PostVersion.Version10;
    if (ver.raw == 0x00020000) return PostVersion.Version20;
    if (ver.raw == 0x00025000) return PostVersion.Version25;
    if (ver.raw == 0x00030000) return PostVersion.Version30;
    if (ver.raw == 0x00040000) return PostVersion.Version40;
    return PostVersion.Unknown;
}

/// Iterator over Pascal-style length-prefixed ASCII strings in a `post` v2.0 string data section.
pub struct PostStringIter {
    pub data: []const u8;
    pub pos: usize;

    pub static fn new(bytes: []const u8): PostStringIter {
        return PostStringIter { data: bytes, pos: 0 };
    }

    /// Advance and return the next Pascal string slice, or `null` at EOF / truncation.
    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.data.len) return null;
        const strLen = @as(usize, _.data[_.pos]);
        const start = _.pos + 1;
        if (strLen > _.data.len - start) {
            _.pos = _.data.len;
            return null;
        }
        const slice = _.data[start..(start + strLen)];
        _.pos = start + strLen;
        return slice;
    }

    /// Read the `targetIndex`-th Pascal string via linear scan from the start.
    pub static fn getAt(bytes: []const u8, targetIndex: usize): ([]const u8)? {
        let it = PostStringIter.new(bytes);
        let idx: usize = 0;
        while (s := it.next()) {
            if (idx == targetIndex) return s;
            idx += 1;
        }
        return null;
    }
}

/// A `(glyphId, name)` entry yielded by `PostGlyphNamesIter`.
pub struct PostGlyphNameEntry {
    pub glyphId: GlyphId;
    pub name: []const u8;
}

const POST_NUM_CHECKPOINTS: usize = 16;
const POST_UNSET_CHECKPOINT: u32 = 0xFFFFFFFF;

fn postCheckpointSlot(index: usize, stride: usize): usize? {
    if (stride == 0) return null;
    if (index % stride != 0) return null;
    const slot = index / stride;
    if (slot < 1 || slot > POST_NUM_CHECKPOINTS) return null;
    return slot - 1;
}

fn postReadPascalLenAt(bytes: []const u8, offset: usize): usize? {
    if (offset >= bytes.len) return null;
    const strLen = @as(usize, bytes[offset]);
    const total = strLen + 1;
    if (total > bytes.len - offset) return null;
    return total;
}

fn postReadPascalAt(bytes: []const u8, offset: usize): ([]const u8)? {
    if (offset >= bytes.len) return null;
    const strLen = @as(usize, bytes[offset]);
    const start = offset + 1;
    if (strLen > bytes.len - start) return null;
    return bytes[start..(start + strLen)];
}

/// The OpenType [`post`](https://learn.microsoft.com/en-us/typography/opentype/spec/post) table.
pub struct Post {
    pub data: FontData;
    pub rawVer: Version16Dot16;

    pub const HEADER_BYTE_LEN: usize = 32;
    pub const VERSION_OFFSET: usize = 0;
    pub const ITALIC_ANGLE_OFFSET: usize = 4;
    pub const UNDERLINE_POSITION_OFFSET: usize = 8;
    pub const UNDERLINE_THICKNESS_OFFSET: usize = 10;
    pub const IS_FIXED_PITCH_OFFSET: usize = 12;
    pub const MIN_MEM_TYPE42_OFFSET: usize = 16;
    pub const MAX_MEM_TYPE42_OFFSET: usize = 20;
    pub const MIN_MEM_TYPE1_OFFSET: usize = 24;
    pub const MAX_MEM_TYPE1_OFFSET: usize = 28;
    pub const V2_NUM_GLYPHS_OFFSET: usize = 32;
    pub const V2_GLYPH_NAME_INDEX_OFFSET: usize = 34;

    pub static fn read(data: FontData): Post! {
        if (data.len() < Post.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = Version16Dot16.fromBits(try data.readU32(Post.VERSION_OFFSET));
        return Post {
            data: data,
            rawVer: ver,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Raw `Version16Dot16` table version.
    pub fn version(): Version16Dot16 {
        return _.rawVer;
    }

    /// Classified `PostVersion` enum.
    pub fn postVersion(): PostVersion {
        return postVersionFromFixed(_.rawVer);
    }

    /// Italic angle in counter-clockwise degrees from the vertical (`Fixed` 16.16).
    pub fn italicAngle(): Fixed {
        return _.data.readFixed(Post.ITALIC_ANGLE_OFFSET) catch return Fixed.ZERO;
    }

    /// Suggested distance of the top of the underline from the baseline (`FWord`).
    pub fn underlinePosition(): FWord {
        return _.data.readFWord(Post.UNDERLINE_POSITION_OFFSET) catch return FWord.new(0);
    }

    /// Suggested values for the underline thickness (`FWord`).
    pub fn underlineThickness(): FWord {
        return _.data.readFWord(Post.UNDERLINE_THICKNESS_OFFSET) catch return FWord.new(0);
    }

    /// Set to 0 if the font is proportionally spaced, non-zero if monospaced.
    pub fn isFixedPitch(): u32 {
        return _.data.readU32(Post.IS_FIXED_PITCH_OFFSET) catch return 0;
    }

    /// Returns `true` if `isFixedPitch != 0`.
    pub fn isMonospace(): bool {
        return _.isFixedPitch() != 0;
    }

    pub fn minMemType42(): u32 {
        return _.data.readU32(Post.MIN_MEM_TYPE42_OFFSET) catch return 0;
    }

    pub fn maxMemType42(): u32 {
        return _.data.readU32(Post.MAX_MEM_TYPE42_OFFSET) catch return 0;
    }

    pub fn minMemType1(): u32 {
        return _.data.readU32(Post.MIN_MEM_TYPE1_OFFSET) catch return 0;
    }

    pub fn maxMemType1(): u32 {
        return _.data.readU32(Post.MAX_MEM_TYPE1_OFFSET) catch return 0;
    }

    /// Number of glyphs (Version 2.0 only; `null` for other versions or truncated tables).
    pub fn numGlyphs(): u16? {
        if (!_.rawVer.eql(Version16Dot16.VERSION_2_0)) return null;
        return _.data.readU16(Post.V2_NUM_GLYPHS_OFFSET) catch return null;
    }

    /// Array of glyph name indices (Version 2.0 only).
    pub fn glyphNameIndex(): U16Array? {
        const ng = _.numGlyphs() orelse return null;
        return U16Array.new(_.data, Post.V2_GLYPH_NAME_INDEX_OFFSET, @as(usize, ng)) catch return null;
    }

    /// Byte slice of the Version 2.0 Pascal string data section.
    pub fn stringDataBytes(): ([]const u8)? {
        const ng = _.numGlyphs() orelse return null;
        const strStart = Post.V2_GLYPH_NAME_INDEX_OFFSET + @as(usize, ng) * 2;
        if (strStart > _.data.len()) return null;
        return _.data.bytes[strStart.._.data.len()];
    }

    /// Iterator over the custom Pascal strings stored in a Version 2.0 `post` table.
    pub fn stringIter(): PostStringIter {
        if (bytes := _.stringDataBytes()) {
            return PostStringIter.new(bytes);
        }
        return PostStringIter.new("");
    }

    /// Number of glyph names covered by this table.
    pub fn numNames(): usize {
        if (_.rawVer.eql(Version16Dot16.VERSION_1_0)) {
            return MACINTOSH_GLYPH_NAMES.len;
        }
        if (_.rawVer.eql(Version16Dot16.VERSION_2_0)) {
            const ng = _.numGlyphs() orelse return 0;
            return @as(usize, ng);
        }
        return 0;
    }

    /// Return the PostScript glyph name for a 32-bit `GlyphId`, or `null` if unavailable.
    pub fn glyphName(gid: GlyphId): ([]const u8)? {
        const raw = gid.toU32();
        if (raw > 0xFFFF) return null;
        return _.glyphName16(GlyphId16.new(@as(u16, @intCast(raw))));
    }

    /// Return the PostScript glyph name for a 16-bit `GlyphId16`, or `null` if unavailable.
    pub fn glyphName16(gid: GlyphId16): ([]const u8)? {
        const idx = gid.toUsize();
        if (_.rawVer.eql(Version16Dot16.VERSION_1_0)) {
            if (idx >= MACINTOSH_GLYPH_NAMES.len) return null;
            return MACINTOSH_GLYPH_NAMES[idx];
        }
        if (_.rawVer.eql(Version16Dot16.VERSION_2_0)) {
            const nameIdxArr = _.glyphNameIndex() orelse return null;
            const nameIdx = @as(usize, nameIdxArr.get(idx) orelse return null);
            if (nameIdx < MACINTOSH_GLYPH_NAMES.len) {
                return MACINTOSH_GLYPH_NAMES[nameIdx];
            }
            const customIdx = nameIdx - MACINTOSH_GLYPH_NAMES.len;
            const strBytes = _.stringDataBytes() orelse return null;
            return PostStringIter.getAt(strBytes, customIdx);
        }
        return null;
    }

    /// Return a checkpoint-accelerated iterator over all `(GlyphId, name)` pairs.
    pub fn glyphNames(): PostGlyphNamesIter {
        const total = _.numNames();
        const isV1 = _.rawVer.eql(Version16Dot16.VERSION_1_0);
        const isV2 = _.rawVer.eql(Version16Dot16.VERSION_2_0);
        const denom = POST_NUM_CHECKPOINTS + 1;
        let stride = (total + denom - 1) / denom;
        if (stride == 0) stride = 1;
        return PostGlyphNamesIter {
            post: _,
            numNames: total,
            curIdx: 0,
            mode: if (isV1) 1 else if (isV2) 2 else 0,
            checkpointStride: stride,
            checkpoints: [
                POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT,
                POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT,
                POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT,
                POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT, POST_UNSET_CHECKPOINT,
            ],
            hasLastActual: false,
            lastActualIdx: 0,
            lastOffset: 0,
            stringsEnd: 0xFFFFFFFF,
        };
    }
}

/// Checkpoint-accelerated iterator over `(GlyphId, name)` pairs in a `Post` table.
pub struct PostGlyphNamesIter {
    pub post: Post;
    pub numNames: usize;
    pub curIdx: usize;
    /// 0 = none, 1 = v1.0, 2 = v2.0.
    pub mode: u8;
    pub checkpointStride: usize;
    pub checkpoints: [POST_NUM_CHECKPOINTS]u32;
    pub hasLastActual: bool;
    pub lastActualIdx: usize;
    pub lastOffset: usize;
    pub stringsEnd: usize;

    pub fn next(*_): PostGlyphNameEntry? {
        if (_.mode == 0) return null;
        while (_.curIdx < _.numNames) {
            const idx = _.curIdx;
            _.curIdx += 1;
            const gid = GlyphId.new(@as(u32, @intCast(idx)));
            if (_.mode == 1) {
                if (idx < MACINTOSH_GLYPH_NAMES.len) {
                    return PostGlyphNameEntry {
                        glyphId: gid,
                        name: MACINTOSH_GLYPH_NAMES[idx],
                    };
                }
                return null;
            }
            if (resolved := _.resolveV2(idx)) {
                return PostGlyphNameEntry {
                    glyphId: gid,
                    name: resolved,
                };
            }
        }
        return null;
    }

    fn resolveV2(*_, glyphIdx: usize): ([]const u8)? {
        const nameIdxArr = _.post.glyphNameIndex() orelse return null;
        const rawIdx = @as(usize, nameIdxArr.get(glyphIdx) orelse return null);
        if (rawIdx < MACINTOSH_GLYPH_NAMES.len) {
            return MACINTOSH_GLYPH_NAMES[rawIdx];
        }
        const actualIdx = rawIdx - MACINTOSH_GLYPH_NAMES.len;
        if (actualIdx >= _.stringsEnd) {
            return null;
        }
        const strBytes = _.post.stringDataBytes() orelse return null;
        const stride = _.checkpointStride;
        let targetSlot = actualIdx / stride;
        if (targetSlot > POST_NUM_CHECKPOINTS) {
            targetSlot = POST_NUM_CHECKPOINTS;
        }
        let slot = targetSlot;
        while (slot > 0 && _.checkpoints[slot - 1] == POST_UNSET_CHECKPOINT) {
            slot -= 1;
        }
        let scanIdx: usize = 0;
        let offset: usize = 0;
        if (slot > 0) {
            scanIdx = slot * stride;
            offset = @as(usize, _.checkpoints[slot - 1]);
        }
        if (_.hasLastActual && _.lastActualIdx <= actualIdx && _.lastActualIdx > scanIdx) {
            scanIdx = _.lastActualIdx;
            offset = _.lastOffset;
        }
        while (scanIdx < actualIdx) {
            const stepLen = postReadPascalLenAt(strBytes, offset) orelse {
                _.stringsEnd = scanIdx;
                return null;
            };
            offset += stepLen;
            scanIdx += 1;
            if (cpSlot := postCheckpointSlot(scanIdx, stride)) {
                if (offset <= 0xFFFFFFFE) {
                    _.checkpoints[cpSlot] = @as(u32, @intCast(offset));
                }
            }
        }
        if (cpSlot := postCheckpointSlot(actualIdx, stride)) {
            if (offset <= 0xFFFFFFFE) {
                _.checkpoints[cpSlot] = @as(u32, @intCast(offset));
            }
        }
        _.hasLastActual = true;
        _.lastActualIdx = actualIdx;
        _.lastOffset = offset;
        return postReadPascalAt(strBytes, offset);
    }
}
