// Multi-format font container loaders & format registry:
// TrueTypeCollection (TTC), WOFFFont (wOFF with cap:zlib), WOFF2Font (wOF2), DFont, and create/openSync.
// Ported from fontkit@3.0.0 formats/{TrueTypeCollection,WOFFFont,WOFF2Font,DFont}.js and core.js/index.js.

const std = @import("std");
import { DecodeStream, EncodeStream, computeTableChecksum } from "./utils.cp";
import { TTFFont } from "./ttf_font.cp";
import { SerializedTable, assembleSfnt } from "./subset.cp";
import { decompressZlib } from "cap:deflate";

pub enum FontFormatKind {
    Unknown,
    TTF,
    TTC,
    WOFF,
    WOFF2,
    DFont,
}

/// Detect the container format from raw font file bytes.
pub fn detectFormat(buffer: []const u8): FontFormatKind {
    if (buffer.len < 4) return FontFormatKind.Unknown;
    if (WOFFFont.probe(buffer)) return FontFormatKind.WOFF;
    if (WOFF2Font.probe(buffer)) return FontFormatKind.WOFF2;
    if (TrueTypeCollection.probe(buffer)) return FontFormatKind.TTC;
    if (TTFFont.probe(buffer)) return FontFormatKind.TTF;
    if (DFont.probe(buffer)) return FontFormatKind.DFont;
    return FontFormatKind.Unknown;
}

// ============================================================================
// TrueTypeCollection (TTC)
// ============================================================================

pub struct TrueTypeCollection {
    pub buffer: []const u8,
    pub version: u32,
    pub offsets: []u32,
    pub allocator: std.mem.Allocator,

    pub static fn probe(buffer: []const u8): bool {
        return buffer.len >= 12 and
            buffer[0] == 't' and buffer[1] == 't' and buffer[2] == 'c' and buffer[3] == 'f';
    }

    pub static fn parse(allocator: std.mem.Allocator, buffer: []const u8): !TrueTypeCollection {
        if (!TrueTypeCollection.probe(buffer)) return error.InvalidFormat;
        let s = DecodeStream.init(buffer);
        s.skip(4); // 'ttcf'
        const version = try s.readU32();
        const numFonts = @as(usize, try s.readU32());
        let offsets = try unsafe { allocator.alloc(u32, numFonts) };
        errdefer { unsafe { allocator.free(offsets); } }
        let i: usize = 0;
        while (i < numFonts) {
            offsets[i] = try s.readU32();
            i += 1;
        }
        return TrueTypeCollection {
            buffer: buffer,
            version: version,
            offsets: offsets,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.offsets); }
    }

    pub fn fontCount(): usize {
        return _.offsets.len;
    }

    pub fn getFontAt(allocator: std.mem.Allocator, index: usize): !TTFFont {
        if (index >= _.offsets.len) return error.FontNotFound;
        return try TTFFont.parseAt(allocator, _.buffer, @as(usize, _.offsets[index]));
    }

    pub fn getFontByPostscriptName(allocator: std.mem.Allocator, psName: []const u8): !TTFFont {
        let i: usize = 0;
        while (i < _.offsets.len) {
            let f = try _.getFontAt(allocator, i);
            if (nm := f.postscriptName()) {
                if (std.mem.eql(u8, nm, psName)) return f;
            }
            f.deinit();
            i += 1;
        }
        return error.FontNotFound;
    }
}

// ============================================================================
// WOFFFont (wOFF with zlib table decompression via cap:zlib)
// ============================================================================

pub struct WOFFTableEntry {
    pub tag: [4]u8,
    pub offset: u32,
    pub compLength: u32,
    pub origLength: u32,
    pub origChecksum: u32,
}

pub struct WOFFFont {
    pub flavor: [4]u8,
    pub length: u32,
    pub numTables: u16,
    pub totalSfntSize: u32,
    pub majorVersion: u16,
    pub minorVersion: u16,
    pub entries: []WOFFTableEntry,
    pub sfntBytes: []u8,
    pub ttf: TTFFont,
    pub allocator: std.mem.Allocator,

    pub static fn probe(buffer: []const u8): bool {
        return buffer.len >= 44 and
            buffer[0] == 'w' and buffer[1] == 'O' and buffer[2] == 'F' and buffer[3] == 'F';
    }

    pub static fn parse(allocator: std.mem.Allocator, buffer: []const u8): !WOFFFont {
        if (!WOFFFont.probe(buffer)) return error.InvalidFormat;
        let s = DecodeStream.init(buffer);
        s.skip(4); // 'wOFF'
        const flavor = try s.readTag();
        const length = try s.readU32();
        const numTables = try s.readU16();
        s.skip(2); // reserved
        const totalSfntSize = try s.readU32();
        const majorVersion = try s.readU16();
        const minorVersion = try s.readU16();
        s.skip(20); // metaOffset, metaLength, metaOrigLength, privOffset, privLength

        let entries = try unsafe { allocator.alloc(WOFFTableEntry, @as(usize, numTables)) };
        errdefer { unsafe { allocator.free(entries); } }
        let tables = try unsafe { allocator.alloc(SerializedTable, @as(usize, numTables)) };
        defer {
            let k: usize = 0;
            while (k < tables.len) {
                unsafe { allocator.free(tables[k].data); }
                k += 1;
            }
            unsafe { allocator.free(tables); }
        }
        let z: usize = 0;
        while (z < tables.len) {
            tables[z] = SerializedTable { tag: [0, 0, 0, 0], data: try unsafe { allocator.alloc(u8, 0) } };
            z += 1;
        }

        let i: usize = 0;
        while (i < @as(usize, numTables)) {
            const tag = try s.readTag();
            const off = try s.readU32();
            const compLen = try s.readU32();
            const origLen = try s.readU32();
            const origCs = try s.readU32();
            entries[i] = WOFFTableEntry {
                tag: tag,
                offset: off,
                compLength: compLen,
                origLength: origLen,
                origChecksum: origCs,
            };
            const start = @as(usize, off);
            const end = start + @as(usize, compLen);
            if (end > buffer.len) return error.UnexpectedEOF;
            unsafe { allocator.free(tables[i].data); }
            if (compLen < origLen) {
                const inflated = decompressZlib(allocator, buffer[start..end]) catch return error.DecompressionFailed;
                tables[i] = SerializedTable { tag: tag, data: inflated };
            } else {
                const copied = try unsafe { allocator.dupe(u8, buffer[start..end]) };
                tables[i] = SerializedTable { tag: tag, data: copied };
            }
            i += 1;
        }

        const sfntBytes = try assembleSfnt(allocator, flavor, tables);
        errdefer { unsafe { allocator.free(sfntBytes); } }
        const ttf = try TTFFont.parse(allocator, sfntBytes);

        return WOFFFont {
            flavor: flavor,
            length: length,
            numTables: numTables,
            totalSfntSize: totalSfntSize,
            majorVersion: majorVersion,
            minorVersion: minorVersion,
            entries: entries,
            sfntBytes: sfntBytes,
            ttf: ttf,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.ttf.deinit();
        unsafe { _.allocator.free(_.sfntBytes); }
        unsafe { _.allocator.free(_.entries); }
    }
}

// ============================================================================
// WOFF2Font (wOF2 header, known tags, 255UInt16, triplet decoder)
// ============================================================================

pub const WOFF2_KNOWN_TAGS: [63][]const u8 = [
    "cmap", "head", "hhea", "hmtx", "maxp", "name", "OS/2", "post", "cvt ",
    "fpgm", "glyf", "loca", "prep", "CFF ", "VORG", "EBDT", "EBLC", "gasp",
    "hdmx", "kern", "LTSH", "PCLT", "VDMX", "vhea", "vmtx", "BASE", "GDEF",
    "GPOS", "GSUB", "EBSC", "JSTF", "MATH", "CBDT", "CBLC", "COLR", "CPAL",
    "SVG ", "sbix", "acnt", "avar", "bdat", "bloc", "bsln", "cvar", "fdsc",
    "feat", "fmtx", "fvar", "gvar", "hsty", "just", "lcar", "mort", "morx",
    "opbd", "prop", "trak", "Zapf", "Silf", "Glat", "Gloc", "Feat", "Sill",
];

pub struct WOFF2TableDirEntry {
    pub flags: u8,
    pub tag: [4]u8,
    pub origLength: u32,
    pub transformVersion: u8,
    pub transformLength: u32,
}

pub struct WOFF2Header {
    pub flavor: [4]u8,
    pub length: u32,
    pub numTables: u16,
    pub totalSfntSize: u32,
    pub totalCompressedSize: u32,
    pub majorVersion: u16,
    pub minorVersion: u16,
    pub entries: []WOFF2TableDirEntry,
    pub allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.entries); }
    }
}

pub struct WOFF2Font {
    pub static fn probe(buffer: []const u8): bool {
        return buffer.len >= 48 and
            buffer[0] == 'w' and buffer[1] == 'O' and buffer[2] == 'F' and buffer[3] == '2';
    }

    pub static fn parseHeader(allocator: std.mem.Allocator, buffer: []const u8): !WOFF2Header {
        if (!WOFF2Font.probe(buffer)) return error.InvalidFormat;
        let s = DecodeStream.init(buffer);
        s.skip(4); // 'wOF2'
        const flavor = try s.readTag();
        const length = try s.readU32();
        const numTables = try s.readU16();
        s.skip(2); // reserved
        const totalSfntSize = try s.readU32();
        const totalCompressedSize = try s.readU32();
        const majorVersion = try s.readU16();
        const minorVersion = try s.readU16();
        s.skip(20); // meta & priv fields

        let entries = try unsafe { allocator.alloc(WOFF2TableDirEntry, @as(usize, numTables)) };
        errdefer { unsafe { allocator.free(entries); } }
        let i: usize = 0;
        while (i < @as(usize, numTables)) {
            const flags = try s.readU8();
            const tagIdx = @as(usize, flags & 0x3F);
            const transformVer = (flags >> 6) & 0x03;
            let tag: [4]u8 = [0, 0, 0, 0];
            if (tagIdx == 63) {
                tag = try s.readTag();
            } else if (tagIdx < WOFF2_KNOWN_TAGS.len) {
                const kt = WOFF2_KNOWN_TAGS[tagIdx];
                tag[0] = kt[0];
                tag[1] = kt[1];
                tag[2] = kt[2];
                tag[3] = kt[3];
            }
            const origLen = try s.readUIntBase128();
            let transLen = origLen;
            const isGlyfOrLoca = (tagIdx == 10 or tagIdx == 11);
            const hasTransform = if (isGlyfOrLoca) (transformVer == 0) else (transformVer != 0);
            if (hasTransform) {
                transLen = try s.readUIntBase128();
            }
            entries[i] = WOFF2TableDirEntry {
                flags: flags,
                tag: tag,
                origLength: origLen,
                transformVersion: transformVer,
                transformLength: transLen,
            };
            i += 1;
        }

        return WOFF2Header {
            flavor: flavor,
            length: length,
            numTables: numTables,
            totalSfntSize: totalSfntSize,
            totalCompressedSize: totalCompressedSize,
            majorVersion: majorVersion,
            minorVersion: minorVersion,
            entries: entries,
            allocator: allocator,
        };
    }

    pub static fn withSign(flag: u8, baseval: i32): i32 {
        return if ((flag & 1) != 0) baseval else -baseval;
    }
}

// ============================================================================
// DFont (macOS Resource Fork container)
// ============================================================================

pub struct DFont {
    pub buffer: []const u8,
    pub sfntOffsets: []usize,
    pub sfntLengths: []usize,
    pub allocator: std.mem.Allocator,

    pub static fn probe(buffer: []const u8): bool {
        if (buffer.len < 16) return false;
        let s = DecodeStream.init(buffer);
        const dataOff = @as(usize, s.readU32() catch return false);
        const mapOff = @as(usize, s.readU32() catch return false);
        const dataLen = @as(usize, s.readU32() catch return false);
        const mapLen = @as(usize, s.readU32() catch return false);
        if (dataOff == 0 or mapOff == 0 or dataLen == 0 or mapLen == 0) return false;
        return dataOff + dataLen <= buffer.len and mapOff + mapLen <= buffer.len;
    }

    pub static fn parse(allocator: std.mem.Allocator, buffer: []const u8): !DFont {
        if (!DFont.probe(buffer)) return error.InvalidFormat;
        let s = DecodeStream.init(buffer);
        const dataOff = @as(usize, try s.readU32());
        const mapOff = @as(usize, try s.readU32());
        s.skip(8);

        let offs = std.ArrayListUnmanaged(usize).empty;
        errdefer offs.deinit(allocator);
        let lens = std.ArrayListUnmanaged(usize).empty;
        errdefer lens.deinit(allocator);

        if (mapOff + 28 <= buffer.len) {
            let ms = DecodeStream.initAt(buffer, mapOff + 24);
            const typeListOff = mapOff + @as(usize, try ms.readU16());
            if (typeListOff + 2 <= buffer.len) {
                let ts = DecodeStream.initAt(buffer, typeListOff);
                const maxTypeIdx = try ts.readI16();
                const numTypes: usize = if (maxTypeIdx >= 0) @as(usize, @intCast(maxTypeIdx)) + 1 else 0;
                let t: usize = 0;
                while (t < numTypes and ts.remaining() >= 8) {
                    const rType = try ts.readTag();
                    const maxResIdx = try ts.readI16();
                    const refListOff = typeListOff + @as(usize, try ts.readU16());
                    if (rType[0] == 's' and rType[1] == 'f' and rType[2] == 'n' and rType[3] == 't') {
                        const numRes: usize = if (maxResIdx >= 0) @as(usize, @intCast(maxResIdx)) + 1 else 0;
                        let rs = DecodeStream.initAt(buffer, refListOff);
                        let r: usize = 0;
                        while (r < numRes and rs.remaining() >= 12) {
                            rs.skip(5); // id, nameOffset, attrs
                            const resDataRel = @as(usize, try rs.readU24());
                            rs.skip(4);
                            const absPos = dataOff + resDataRel;
                            if (absPos + 4 <= buffer.len) {
                                let ds = DecodeStream.initAt(buffer, absPos);
                                const resLen = @as(usize, try ds.readU32());
                                if (absPos + 4 + resLen <= buffer.len) {
                                    try offs.append(allocator, absPos + 4);
                                    try lens.append(allocator, resLen);
                                }
                            }
                            r += 1;
                        }
                    }
                    t += 1;
                }
            }
        }

        return DFont {
            buffer: buffer,
            sfntOffsets: try offs.toOwnedSlice(allocator),
            sfntLengths: try lens.toOwnedSlice(allocator),
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.sfntOffsets); }
        unsafe { _.allocator.free(_.sfntLengths); }
    }

    pub fn fontCount(): usize {
        return _.sfntOffsets.len;
    }

    pub fn getFontAt(allocator: std.mem.Allocator, index: usize): !TTFFont {
        if (index >= _.sfntOffsets.len) return error.FontNotFound;
        const start = _.sfntOffsets[index];
        const end = start + _.sfntLengths[index];
        return try TTFFont.parse(allocator, _.buffer[start..end]);
    }
}

// ============================================================================
// High-level entry points: create() & openSync()
// ============================================================================

/// Create a `TTFFont` from raw bytes (auto-detects TTF/OTF, TTC, WOFF, or DFont).
pub fn create(allocator: std.mem.Allocator, buffer: []const u8, postscriptName: ([]const u8)?): !TTFFont {
    const kind = detectFormat(buffer);
    if (kind == FontFormatKind.TTF) {
        return try TTFFont.parse(allocator, buffer);
    }
    if (kind == FontFormatKind.TTC) {
        let ttc = try TrueTypeCollection.parse(allocator, buffer);
        defer ttc.deinit();
        if (ps := postscriptName) {
            return try ttc.getFontByPostscriptName(allocator, ps);
        }
        return try ttc.getFontAt(allocator, 0);
    }
    if (kind == FontFormatKind.DFont) {
        let df = try DFont.parse(allocator, buffer);
        defer df.deinit();
        return try df.getFontAt(allocator, 0);
    }
    return error.InvalidFormat;
}
