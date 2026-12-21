// Core OpenType/TrueType binary table parsers:
// Directory, head, hhea, maxp, hmtx, vhea, vmtx, OS/2, name, post, loca, cmap, kern, gasp, VORG, COLR, CPAL, SVG.
// Ported from fontkit@3.0.0 src/tables/*.js.

const std = @import("std");
import { DecodeStream, tagToU32, tagEquals, computeTableChecksum } from "./utils.cp";
import { decodeNameString, getLanguageTag } from "./encodings.cp";
import { STANDARD_NAMES } from "./standard_names.cp";

pub struct TableEntry {
    pub tag: [4]u8,
    pub checkSum: u32,
    pub offset: u32,
    pub length: u32,
}

pub struct Directory {
    pub tag: [4]u8,
    pub numTables: u16,
    pub searchRange: u16,
    pub entrySelector: u16,
    pub rangeShift: u16,
    pub tables: []TableEntry,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, buffer: []const u8, baseOffset: usize): !Directory {
        let s = DecodeStream.initAt(buffer, baseOffset);
        const tag = try s.readTag();
        const numTables = try s.readU16();
        const searchRange = try s.readU16();
        const entrySelector = try s.readU16();
        const rangeShift = try s.readU16();

        let tables = try unsafe { allocator.alloc(TableEntry, @as(usize, numTables)) };
        errdefer { unsafe { allocator.free(tables); } }
        let i: usize = 0;
        while (i < @as(usize, numTables)) {
            const tTag = try s.readTag();
            const cs = try s.readU32();
            const off = try s.readU32();
            const len = try s.readU32();
            tables[i] = TableEntry {
                tag: tTag,
                checkSum: cs,
                offset: off,
                length: len,
            };
            i += 1;
        }
        return Directory {
            tag: tag,
            numTables: numTables,
            searchRange: searchRange,
            entrySelector: entrySelector,
            rangeShift: rangeShift,
            tables: tables,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.tables); }
    }

    pub fn findTable(name: []const u8): TableEntry? {
        let i: usize = 0;
        while (i < _.tables.len) {
            if (tagEquals(_.tables[i].tag, name)) return _.tables[i];
            i += 1;
        }
        return null;
    }

    pub fn tableBytes(buffer: []const u8, name: []const u8): ([]const u8)? {
        if (entry := _.findTable(name)) {
            const start = @as(usize, entry.offset);
            const end = start + @as(usize, entry.length);
            if (end <= buffer.len) return buffer[start..end];
        }
        return null;
    }
}

pub struct HeadTable {
    pub version: i32,
    pub revision: i32,
    pub checkSumAdjustment: u32,
    pub magicNumber: u32,
    pub flags: u16,
    pub unitsPerEm: u16,
    pub created: i64,
    pub modified: i64,
    pub xMin: i16,
    pub yMin: i16,
    pub xMax: i16,
    pub yMax: i16,
    pub macStyle: u16,
    pub lowestRecPPEM: u16,
    pub fontDirectionHint: i16,
    pub indexToLocFormat: i16,
    pub glyphDataFormat: i16,

    pub static fn parse(data: []const u8): !HeadTable {
        let s = DecodeStream.init(data);
        return HeadTable {
            version: try s.readI32(),
            revision: try s.readI32(),
            checkSumAdjustment: try s.readU32(),
            magicNumber: try s.readU32(),
            flags: try s.readU16(),
            unitsPerEm: try s.readU16(),
            created: try s.readI64(),
            modified: try s.readI64(),
            xMin: try s.readI16(),
            yMin: try s.readI16(),
            xMax: try s.readI16(),
            yMax: try s.readI16(),
            macStyle: try s.readU16(),
            lowestRecPPEM: try s.readU16(),
            fontDirectionHint: try s.readI16(),
            indexToLocFormat: try s.readI16(),
            glyphDataFormat: try s.readI16(),
        };
    }
}

pub struct HheaTable {
    pub version: i32,
    pub ascent: i16,
    pub descent: i16,
    pub lineGap: i16,
    pub advanceWidthMax: u16,
    pub minLeftSideBearing: i16,
    pub minRightSideBearing: i16,
    pub xMaxExtent: i16,
    pub caretSlopeRise: i16,
    pub caretSlopeRun: i16,
    pub caretOffset: i16,
    pub metricDataFormat: i16,
    pub numberOfMetrics: u16,

    pub static fn parse(data: []const u8): !HheaTable {
        let s = DecodeStream.init(data);
        const version = try s.readI32();
        const ascent = try s.readI16();
        const descent = try s.readI16();
        const lineGap = try s.readI16();
        const advanceWidthMax = try s.readU16();
        const minLeftSideBearing = try s.readI16();
        const minRightSideBearing = try s.readI16();
        const xMaxExtent = try s.readI16();
        const caretSlopeRise = try s.readI16();
        const caretSlopeRun = try s.readI16();
        const caretOffset = try s.readI16();
        s.skip(8); // 4 reserved i16
        const metricDataFormat = try s.readI16();
        const numberOfMetrics = try s.readU16();
        return HheaTable {
            version: version,
            ascent: ascent,
            descent: descent,
            lineGap: lineGap,
            advanceWidthMax: advanceWidthMax,
            minLeftSideBearing: minLeftSideBearing,
            minRightSideBearing: minRightSideBearing,
            xMaxExtent: xMaxExtent,
            caretSlopeRise: caretSlopeRise,
            caretSlopeRun: caretSlopeRun,
            caretOffset: caretOffset,
            metricDataFormat: metricDataFormat,
            numberOfMetrics: numberOfMetrics,
        };
    }
}

pub struct MaxpTable {
    pub version: i32,
    pub numGlyphs: u16,
    pub maxPoints: u16,
    pub maxContours: u16,
    pub maxComponentPoints: u16,
    pub maxComponentContours: u16,
    pub maxZones: u16,
    pub maxTwilightPoints: u16,
    pub maxStorage: u16,
    pub maxFunctionDefs: u16,
    pub maxInstructionDefs: u16,
    pub maxStackElements: u16,
    pub maxSizeOfInstructions: u16,
    pub maxComponentElements: u16,
    pub maxComponentDepth: u16,

    pub static fn parse(data: []const u8): !MaxpTable {
        let s = DecodeStream.init(data);
        const version = try s.readI32();
        const numGlyphs = try s.readU16();
        let t = MaxpTable {
            version: version,
            numGlyphs: numGlyphs,
            maxPoints: 0,
            maxContours: 0,
            maxComponentPoints: 0,
            maxComponentContours: 0,
            maxZones: 0,
            maxTwilightPoints: 0,
            maxStorage: 0,
            maxFunctionDefs: 0,
            maxInstructionDefs: 0,
            maxStackElements: 0,
            maxSizeOfInstructions: 0,
            maxComponentElements: 0,
            maxComponentDepth: 0,
        };
        if (version >= 0x00010000 and s.remaining() >= 26) {
            t.maxPoints = try s.readU16();
            t.maxContours = try s.readU16();
            t.maxComponentPoints = try s.readU16();
            t.maxComponentContours = try s.readU16();
            t.maxZones = try s.readU16();
            t.maxTwilightPoints = try s.readU16();
            t.maxStorage = try s.readU16();
            t.maxFunctionDefs = try s.readU16();
            t.maxInstructionDefs = try s.readU16();
            t.maxStackElements = try s.readU16();
            t.maxSizeOfInstructions = try s.readU16();
            t.maxComponentElements = try s.readU16();
            t.maxComponentDepth = try s.readU16();
        }
        return t;
    }
}

pub struct HmtxEntry {
    pub advance: u16,
    pub bearing: i16,
}

pub struct HmtxTable {
    pub metrics: []HmtxEntry,
    pub bearings: []i16,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8, numberOfMetrics: u16, numGlyphs: u16): !HmtxTable {
        let s = DecodeStream.init(data);
        const mCount = @as(usize, numberOfMetrics);
        let metrics = try unsafe { allocator.alloc(HmtxEntry, mCount) };
        errdefer { unsafe { allocator.free(metrics); } }
        let i: usize = 0;
        while (i < mCount) {
            const adv = try s.readU16();
            const lsb = try s.readI16();
            metrics[i] = HmtxEntry { advance: adv, bearing: lsb };
            i += 1;
        }
        const remGlyphs = if (numGlyphs > numberOfMetrics) @as(usize, numGlyphs - numberOfMetrics) else 0;
        let bearings = try unsafe { allocator.alloc(i16, remGlyphs) };
        errdefer { unsafe { allocator.free(bearings); } }
        let j: usize = 0;
        while (j < remGlyphs) {
            bearings[j] = if (s.remaining() >= 2) try s.readI16() else 0;
            j += 1;
        }
        return HmtxTable {
            metrics: metrics,
            bearings: bearings,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.metrics); }
        unsafe { _.allocator.free(_.bearings); }
    }

    pub fn getAdvanceWidth(glyphId: u16): u16 {
        if (_.metrics.len == 0) return 0;
        const gid = @as(usize, glyphId);
        if (gid < _.metrics.len) return _.metrics[gid].advance;
        return _.metrics[_.metrics.len - 1].advance;
    }

    pub fn getLeftSideBearing(glyphId: u16): i16 {
        const gid = @as(usize, glyphId);
        if (gid < _.metrics.len) return _.metrics[gid].bearing;
        const bIdx = gid - _.metrics.len;
        if (bIdx < _.bearings.len) return _.bearings[bIdx];
        return 0;
    }
}

pub struct VheaTable {
    pub version: i32,
    pub ascent: i16,
    pub descent: i16,
    pub lineGap: i16,
    pub advanceHeightMax: i16,
    pub minTopSideBearing: i16,
    pub minBottomSideBearing: i16,
    pub yMaxExtent: i16,
    pub caretSlopeRise: i16,
    pub caretSlopeRun: i16,
    pub caretOffset: i16,
    pub metricDataFormat: i16,
    pub numberOfMetrics: u16,

    pub static fn parse(data: []const u8): !VheaTable {
        let s = DecodeStream.init(data);
        const version = try s.readI32();
        const ascent = try s.readI16();
        const descent = try s.readI16();
        const lineGap = try s.readI16();
        const advanceHeightMax = try s.readI16();
        const minTopSideBearing = try s.readI16();
        const minBottomSideBearing = try s.readI16();
        const yMaxExtent = try s.readI16();
        const caretSlopeRise = try s.readI16();
        const caretSlopeRun = try s.readI16();
        const caretOffset = try s.readI16();
        s.skip(8);
        const metricDataFormat = try s.readI16();
        const numberOfMetrics = try s.readU16();
        return VheaTable {
            version: version,
            ascent: ascent,
            descent: descent,
            lineGap: lineGap,
            advanceHeightMax: advanceHeightMax,
            minTopSideBearing: minTopSideBearing,
            minBottomSideBearing: minBottomSideBearing,
            yMaxExtent: yMaxExtent,
            caretSlopeRise: caretSlopeRise,
            caretSlopeRun: caretSlopeRun,
            caretOffset: caretOffset,
            metricDataFormat: metricDataFormat,
            numberOfMetrics: numberOfMetrics,
        };
    }
}

pub struct OS2Table {
    pub version: u16,
    pub xAvgCharWidth: i16,
    pub usWeightClass: u16,
    pub usWidthClass: u16,
    pub fsType: u16,
    pub ySubscriptXSize: i16,
    pub ySubscriptYSize: i16,
    pub ySubscriptXOffset: i16,
    pub ySubscriptYOffset: i16,
    pub ySuperscriptXSize: i16,
    pub ySuperscriptYSize: i16,
    pub ySuperscriptXOffset: i16,
    pub ySuperscriptYOffset: i16,
    pub yStrikeoutSize: i16,
    pub yStrikeoutPosition: i16,
    pub sFamilyClass: i16,
    pub panose: [10]u8,
    pub ulCharRange: [4]u32,
    pub vendorID: [4]u8,
    pub fsSelection: u16,
    pub fsFirstCharIndex: u16,
    pub fsLastCharIndex: u16,
    pub typoAscender: i16,
    pub typoDescender: i16,
    pub typoLineGap: i16,
    pub winAscent: u16,
    pub winDescent: u16,
    pub xHeight: i16,
    pub capHeight: i16,
    pub defaultChar: u16,
    pub breakChar: u16,
    pub maxContent: u16,

    pub static fn parse(data: []const u8): !OS2Table {
        let s = DecodeStream.init(data);
        let t: OS2Table = std.mem.zeroes(OS2Table);
        t.version = try s.readU16();
        t.xAvgCharWidth = try s.readI16();
        t.usWeightClass = try s.readU16();
        t.usWidthClass = try s.readU16();
        t.fsType = try s.readU16();
        t.ySubscriptXSize = try s.readI16();
        t.ySubscriptYSize = try s.readI16();
        t.ySubscriptXOffset = try s.readI16();
        t.ySubscriptYOffset = try s.readI16();
        t.ySuperscriptXSize = try s.readI16();
        t.ySuperscriptYSize = try s.readI16();
        t.ySuperscriptXOffset = try s.readI16();
        t.ySuperscriptYOffset = try s.readI16();
        t.yStrikeoutSize = try s.readI16();
        t.yStrikeoutPosition = try s.readI16();
        t.sFamilyClass = try s.readI16();
        let p: usize = 0;
        while (p < 10) {
            t.panose[p] = try s.readU8();
            p += 1;
        }
        let c: usize = 0;
        while (c < 4) {
            t.ulCharRange[c] = try s.readU32();
            c += 1;
        }
        t.vendorID = try s.readTag();
        t.fsSelection = try s.readU16();
        t.fsFirstCharIndex = try s.readU16();
        t.fsLastCharIndex = try s.readU16();
        if (s.remaining() >= 10) {
            t.typoAscender = try s.readI16();
            t.typoDescender = try s.readI16();
            t.typoLineGap = try s.readI16();
            t.winAscent = try s.readU16();
            t.winDescent = try s.readU16();
        }
        if (t.version >= 1 and s.remaining() >= 8) {
            s.skip(8); // codePageRange
        }
        if (t.version >= 2 and s.remaining() >= 10) {
            t.xHeight = try s.readI16();
            t.capHeight = try s.readI16();
            t.defaultChar = try s.readU16();
            t.breakChar = try s.readU16();
            t.maxContent = try s.readU16();
        }
        return t;
    }
}

pub struct NameRecord {
    pub platformID: u16,
    pub encodingID: u16,
    pub languageID: u16,
    pub nameID: u16,
    pub text: []u8,
    pub language: []const u8,
}

pub struct NameTable {
    pub format: u16,
    pub records: []NameRecord,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !NameTable {
        let s = DecodeStream.init(data);
        const format = try s.readU16();
        const count = try s.readU16();
        const stringOffset = try s.readU16();

        let list = std.ArrayListUnmanaged(NameRecord).empty;
        errdefer {
            let k: usize = 0;
            while (k < list.items.len) {
                unsafe { allocator.free(list.items[k].text); }
                k += 1;
            }
            list.deinit(allocator);
        }

        let i: usize = 0;
        while (i < @as(usize, count)) {
            const platformID = try s.readU16();
            const encodingID = try s.readU16();
            const languageID = try s.readU16();
            const nameID = try s.readU16();
            const length = try s.readU16();
            const offset = try s.readU16();
            const absStart = @as(usize, stringOffset) + @as(usize, offset);
            const absEnd = absStart + @as(usize, length);
            if (absEnd <= data.len) {
                const decoded = try decodeNameString(allocator, platformID, encodingID, languageID, data[absStart..absEnd]);
                try list.append(allocator, NameRecord {
                    platformID: platformID,
                    encodingID: encodingID,
                    languageID: languageID,
                    nameID: nameID,
                    text: decoded,
                    language: getLanguageTag(platformID, languageID),
                });
            }
            i += 1;
        }
        return NameTable {
            format: format,
            records: try list.toOwnedSlice(allocator),
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.records.len) {
            unsafe { _.allocator.free(_.records[i].text); }
            i += 1;
        }
        unsafe { _.allocator.free(_.records); }
    }

    /// Retrieve name string by nameID and preferred language (fallback to "en" or first match).
    pub fn getName(nameID: u16, preferredLang: []const u8): ([]const u8)? {
        let fallbackEn: ([]const u8)? = null;
        let fallbackAny: ([]const u8)? = null;
        let i: usize = 0;
        while (i < _.records.len) {
            const rec = _.records[i];
            if (rec.nameID == nameID) {
                if (std.mem.eql(u8, rec.language, preferredLang)) {
                    return rec.text;
                }
                if (fallbackEn == null and std.mem.eql(u8, rec.language, "en")) {
                    fallbackEn = rec.text;
                }
                if (fallbackAny == null) {
                    fallbackAny = rec.text;
                }
            }
            i += 1;
        }
        if (en := fallbackEn) return en;
        return fallbackAny;
    }
}

pub struct PostTable {
    pub version: i32,
    pub italicAngle: f64,
    pub underlinePosition: i16,
    pub underlineThickness: i16,
    pub isFixedPitch: u32,
    pub minMemType42: u32,
    pub maxMemType42: u32,
    pub minMemType1: u32,
    pub maxMemType1: u32,
    pub glyphNameIndex: []u16,
    pub names: [][]u8,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !PostTable {
        let s = DecodeStream.init(data);
        const version = try s.readI32();
        const italicAngle = try s.readFixed1616();
        const underlinePosition = try s.readI16();
        const underlineThickness = try s.readI16();
        const isFixedPitch = try s.readU32();
        const minMemType42 = try s.readU32();
        const maxMemType42 = try s.readU32();
        const minMemType1 = try s.readU32();
        const maxMemType1 = try s.readU32();

        let glyphNameIndex = try unsafe { allocator.alloc(u16, 0) };
        let names = try unsafe { allocator.alloc([]u8, 0) };

        if (version == 0x00020000 and s.remaining() >= 2) {
            unsafe { allocator.free(glyphNameIndex); }
            const numGlyphs = try s.readU16();
            glyphNameIndex = try unsafe { allocator.alloc(u16, @as(usize, numGlyphs)) };
            let i: usize = 0;
            while (i < @as(usize, numGlyphs)) {
                glyphNameIndex[i] = if (s.remaining() >= 2) try s.readU16() else 0;
                i += 1;
            }
            let nameList = std.ArrayListUnmanaged([]u8).empty;
            while (s.remaining() >= 1) {
                const nLen = try s.readU8();
                if (s.remaining() < @as(usize, nLen)) break;
                const raw = try s.readBytes(@as(usize, nLen));
                const dup = try unsafe { allocator.dupe(u8, raw) };
                try nameList.append(allocator, dup);
            }
            unsafe { allocator.free(names); }
            names = try nameList.toOwnedSlice(allocator);
        }

        return PostTable {
            version: version,
            italicAngle: italicAngle,
            underlinePosition: underlinePosition,
            underlineThickness: underlineThickness,
            isFixedPitch: isFixedPitch,
            minMemType42: minMemType42,
            maxMemType42: maxMemType42,
            minMemType1: minMemType1,
            maxMemType1: maxMemType1,
            glyphNameIndex: glyphNameIndex,
            names: names,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.glyphNameIndex); }
        let i: usize = 0;
        while (i < _.names.len) {
            unsafe { _.allocator.free(_.names[i]); }
            i += 1;
        }
        unsafe { _.allocator.free(_.names); }
    }

    pub fn getGlyphName(glyphId: u16): ([]const u8)? {
        if (_.version == 0x00010000) {
            if (@as(usize, glyphId) < STANDARD_NAMES.len) return STANDARD_NAMES[@as(usize, glyphId)];
            return null;
        }
        if (_.version == 0x00020000) {
            const gid = @as(usize, glyphId);
            if (gid >= _.glyphNameIndex.len) return null;
            const idx = @as(usize, _.glyphNameIndex[gid]);
            if (idx < STANDARD_NAMES.len) return STANDARD_NAMES[idx];
            const extraIdx = idx - STANDARD_NAMES.len;
            if (extraIdx < _.names.len) return _.names[extraIdx];
        }
        return null;
    }
}

pub struct LocaTable {
    pub offsets: []u32,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8, indexToLocFormat: i16, numGlyphs: u16): !LocaTable {
        let s = DecodeStream.init(data);
        const count = @as(usize, numGlyphs) + 1;
        let offsets = try unsafe { allocator.alloc(u32, count) };
        errdefer { unsafe { allocator.free(offsets); } }
        let i: usize = 0;
        while (i < count) {
            if (indexToLocFormat == 0) {
                const v = if (s.remaining() >= 2) try s.readU16() else 0;
                offsets[i] = @as(u32, v) * 2;
            } else {
                offsets[i] = if (s.remaining() >= 4) try s.readU32() else 0;
            }
            i += 1;
        }
        return LocaTable { offsets: offsets, allocator: allocator };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.offsets); }
    }
}

pub struct CmapSubtableHeader {
    pub platformID: u16,
    pub encodingID: u16,
    pub offset: u32,
    pub format: u16,
}

pub struct CmapTable {
    pub version: u16,
    pub numSubtables: u16,
    pub subtables: []CmapSubtableHeader,
    pub rawData: []const u8,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !CmapTable {
        let s = DecodeStream.init(data);
        const version = try s.readU16();
        const numSubtables = try s.readU16();
        let subs = try unsafe { allocator.alloc(CmapSubtableHeader, @as(usize, numSubtables)) };
        errdefer { unsafe { allocator.free(subs); } }
        let i: usize = 0;
        while (i < @as(usize, numSubtables)) {
            const pid = try s.readU16();
            const eid = try s.readU16();
            const off = try s.readU32();
            let fmt: u16 = 0;
            if (@as(usize, off) + 2 <= data.len) {
                let sub = DecodeStream.initAt(data, @as(usize, off));
                fmt = try sub.readU16();
            }
            subs[i] = CmapSubtableHeader {
                platformID: pid,
                encodingID: eid,
                offset: off,
                format: fmt,
            };
            i += 1;
        }
        return CmapTable {
            version: version,
            numSubtables: numSubtables,
            subtables: subs,
            rawData: data,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.subtables); }
    }
}

pub struct KernPair {
    pub left: u16,
    pub right: u16,
    pub value: i16,
}

pub struct KernSubtableData {
    pub format: u8,
    pub horizontal: bool,
    pub crossStream: bool,
    pub override: bool,
    pub pairs: []KernPair,
}

pub struct KernTable {
    pub version: u16,
    pub subtables: []KernSubtableData,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !KernTable {
        let s = DecodeStream.init(data);
        const version = try s.readU16();
        let nTables: usize = 0;
        let isApple = false;
        if (version == 0) {
            nTables = @as(usize, try s.readU16());
        } else if (version == 1) {
            s.skip(2); // minor version
            nTables = @as(usize, try s.readU32());
            isApple = true;
        }

        let subs = std.ArrayListUnmanaged(KernSubtableData).empty;
        errdefer {
            let k: usize = 0;
            while (k < subs.items.len) {
                unsafe { allocator.free(subs.items[k].pairs); }
                k += 1;
            }
            subs.deinit(allocator);
        }

        let tIdx: usize = 0;
        while (tIdx < nTables and s.remaining() >= 6) {
            const subStart = s.pos;
            let length: usize = 0;
            let format: u8 = 0;
            let horizontal = true;
            let crossStream = false;
            let override = false;

            if (!isApple) {
                * = try s.readU16(); // subtable version
                length = @as(usize, try s.readU16());
                const coverage = try s.readU16();
                format = @as(u8, @truncate(coverage >> 8));
                horizontal = (coverage & 0x0001) != 0;
                crossStream = (coverage & 0x0004) != 0;
                override = (coverage & 0x0008) != 0;
            } else {
                length = @as(usize, try s.readU32());
                const coverage = try s.readU16();
                * = try s.readU16(); // tupleIndex
                format = @as(u8, @truncate(coverage & 0x00FF));
                horizontal = (coverage & 0x8000) == 0;
                crossStream = (coverage & 0x4000) != 0;
            }

            if (format == 0 and s.remaining() >= 8) {
                const nPairs = @as(usize, try s.readU16());
                s.skip(6); // searchRange, entrySelector, rangeShift
                let pairs = try unsafe { allocator.alloc(KernPair, nPairs) };
                let p: usize = 0;
                while (p < nPairs and s.remaining() >= 6) {
                    const left = try s.readU16();
                    const right = try s.readU16();
                    const val = try s.readI16();
                    pairs[p] = KernPair { left: left, right: right, value: val };
                    p += 1;
                }
                try subs.append(allocator, KernSubtableData {
                    format: format,
                    horizontal: horizontal,
                    crossStream: crossStream,
                    override: override,
                    pairs: pairs,
                });
            }

            if (length > 0 and subStart + length <= data.len) {
                s.seek(subStart + length);
            } else {
                break;
            }
            tIdx += 1;
        }

        return KernTable {
            version: version,
            subtables: try subs.toOwnedSlice(allocator),
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.subtables.len) {
            unsafe { _.allocator.free(_.subtables[i].pairs); }
            i += 1;
        }
        unsafe { _.allocator.free(_.subtables); }
    }
}

pub struct ColorRGBA {
    pub blue: u8,
    pub green: u8,
    pub red: u8,
    pub alpha: u8,
}

pub struct CpalTable {
    pub version: u16,
    pub numPaletteEntries: u16,
    pub colorRecords: []ColorRGBA,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !CpalTable {
        let s = DecodeStream.init(data);
        const version = try s.readU16();
        const numPaletteEntries = try s.readU16();
        * = try s.readU16(); // numPalettes
        const numColorRecords = try s.readU16();
        const firstColorRecordOffset = try s.readU32();
        let colors = try unsafe { allocator.alloc(ColorRGBA, @as(usize, numColorRecords)) };
        errdefer { unsafe { allocator.free(colors); } }
        s.seek(@as(usize, firstColorRecordOffset));
        let i: usize = 0;
        while (i < @as(usize, numColorRecords)) {
            const b = try s.readU8();
            const g = try s.readU8();
            const r = try s.readU8();
            const a = try s.readU8();
            colors[i] = ColorRGBA { blue: b, green: g, red: r, alpha: a };
            i += 1;
        }
        return CpalTable {
            version: version,
            numPaletteEntries: numPaletteEntries,
            colorRecords: colors,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.colorRecords); }
    }
}

pub struct BaseGlyphRecord {
    pub gid: u16,
    pub firstLayerIndex: u16,
    pub numLayers: u16,
}

pub struct LayerRecord {
    pub gid: u16,
    pub paletteIndex: u16,
}

pub struct ColrTable {
    pub version: u16,
    pub baseGlyphRecords: []BaseGlyphRecord,
    pub layerRecords: []LayerRecord,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !ColrTable {
        let s = DecodeStream.init(data);
        const version = try s.readU16();
        const numBase = try s.readU16();
        const baseOff = try s.readU32();
        const layerOff = try s.readU32();
        const numLayers = try s.readU16();

        let baseRecs = try unsafe { allocator.alloc(BaseGlyphRecord, @as(usize, numBase)) };
        errdefer { unsafe { allocator.free(baseRecs); } }
        s.seek(@as(usize, baseOff));
        let i: usize = 0;
        while (i < @as(usize, numBase)) {
            baseRecs[i] = BaseGlyphRecord {
                gid: try s.readU16(),
                firstLayerIndex: try s.readU16(),
                numLayers: try s.readU16(),
            };
            i += 1;
        }

        let layerRecs = try unsafe { allocator.alloc(LayerRecord, @as(usize, numLayers)) };
        errdefer { unsafe { allocator.free(layerRecs); } }
        s.seek(@as(usize, layerOff));
        let j: usize = 0;
        while (j < @as(usize, numLayers)) {
            layerRecs[j] = LayerRecord {
                gid: try s.readU16(),
                paletteIndex: try s.readU16(),
            };
            j += 1;
        }

        return ColrTable {
            version: version,
            baseGlyphRecords: baseRecs,
            layerRecords: layerRecs,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.baseGlyphRecords); }
        unsafe { _.allocator.free(_.layerRecords); }
    }
}

pub struct GaspRange {
    pub rangeMaxPPEM: u16,
    pub rangeGaspBehavior: u16,
}

pub struct GaspTable {
    pub version: u16,
    pub ranges: []GaspRange,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !GaspTable {
        let s = DecodeStream.init(data);
        const version = try s.readU16();
        const numRanges = try s.readU16();
        let ranges = try unsafe { allocator.alloc(GaspRange, @as(usize, numRanges)) };
        errdefer { unsafe { allocator.free(ranges); } }
        let i: usize = 0;
        while (i < @as(usize, numRanges)) {
            ranges[i] = GaspRange {
                rangeMaxPPEM: try s.readU16(),
                rangeGaspBehavior: try s.readU16(),
            };
            i += 1;
        }
        return GaspTable { version: version, ranges: ranges, allocator: allocator };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.ranges); }
    }
}
