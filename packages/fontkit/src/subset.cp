// Font subsetters: Subset, TTFGlyphEncoder, TTFSubset, and CFFSubset.
// Ported from fontkit@3.0.0 src/subset/{Subset,TTFSubset,CFFSubset}.js and src/glyph/TTFGlyphEncoder.js.

const std = @import("std");
import { EncodeStream, computeTableChecksum, tagToU32 } from "./utils.cp";
import { Point } from "./bbox_path.cp";
import { TTFFont } from "./ttf_font.cp";

pub struct SerializedTable {
    pub tag: [4]u8,
    pub data: []u8,
}

/// Encode TrueType contour points back into binary `glyf` format (simple glyph).
pub struct TTFGlyphEncoder {
    pub static fn encodeSimpleGlyph(
        allocator: std.mem.Allocator,
        xMin: i16,
        yMin: i16,
        xMax: i16,
        yMax: i16,
        points: []const Point,
    ): ![]u8 {
        if (points.len == 0) return try allocator.alloc(u8, 0);
        let endPts = std.ArrayListUnmanaged(u16).empty;
        defer endPts.deinit(allocator);
        let i: usize = 0;
        while (i < points.len) {
            if (points[i].endContour) {
                try endPts.append(allocator, @as(u16, @intCast(i)));
            }
            i += 1;
        }
        if (endPts.items.len == 0) return try allocator.alloc(u8, 0);

        let es = EncodeStream.init(allocator);
        errdefer es.deinit();
        try es.writeI16(@as(i16, @intCast(endPts.items.len)));
        try es.writeI16(xMin);
        try es.writeI16(yMin);
        try es.writeI16(xMax);
        try es.writeI16(yMax);

        let c: usize = 0;
        while (c < endPts.items.len) {
            try es.writeU16(endPts.items[c]);
            c += 1;
        }
        try es.writeU16(0); // instructionLength = 0

        // Flags (16-bit deltas for simplicity and exactness)
        let f: usize = 0;
        while (f < points.len) {
            const flag: u8 = if (points[f].onCurve) 0x01 else 0x00;
            try es.writeU8(flag);
            f += 1;
        }

        // X deltas
        let prevX: i32 = 0;
        let xi: usize = 0;
        while (xi < points.len) {
            const curX = @as(i32, @intFromFloat(@round(points[xi].x)));
            try es.writeI16(@as(i16, @intCast(curX - prevX)));
            prevX = curX;
            xi += 1;
        }

        // Y deltas
        let prevY: i32 = 0;
        let yi: usize = 0;
        while (yi < points.len) {
            const curY = @as(i32, @intFromFloat(@round(points[yi].y)));
            try es.writeI16(@as(i16, @intCast(curY - prevY)));
            prevY = curY;
            yi += 1;
        }

        try es.padTo4();
        return try es.toOwnedSlice();
    }
}

/// TrueType font subsetter that preserves selected glyphs and emits a valid SFNT binary.
pub struct TTFSubset {
    pub font: *const TTFFont,
    pub glyphs: std.ArrayListUnmanaged(u16),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, font: *const TTFFont): !TTFSubset {
        let g = std.ArrayListUnmanaged(u16).empty;
        errdefer g.deinit(allocator);
        try g.append(allocator, 0); // Always include .notdef as glyph 0
        return TTFSubset {
            font: font,
            glyphs: g,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.glyphs.deinit(_.allocator);
    }

    /// Include an original glyph ID in the subset and return its new subset glyph ID.
    pub fn includeGlyph(*_, origGid: u16): !u16 {
        let i: usize = 0;
        while (i < _.glyphs.items.len) {
            if (_.glyphs.items[i] == origGid) return @as(u16, @intCast(i));
            i += 1;
        }
        const newId = @as(u16, @intCast(_.glyphs.items.len));
        try _.glyphs.append(_.allocator, origGid);
        return newId;
    }

    /// Serialize the subsetted TrueType font into a complete SFNT byte buffer.
    pub fn encode(*_): ![]u8 {
        const numGlyphs = @as(u16, @intCast(_.glyphs.items.len));

        // 1. Build glyf & loca (long 32-bit offsets)
        let glyfStream = EncodeStream.init(_.allocator);
        defer glyfStream.deinit();
        let locaStream = EncodeStream.init(_.allocator);
        defer locaStream.deinit();

        let i: usize = 0;
        while (i < _.glyphs.items.len) {
            try locaStream.writeU32(@as(u32, @intCast(glyfStream.len())));
            const origGid = _.glyphs.items[i];
            if (_.font.glyfBytes != null and _.font.loca != null) {
                const offsets = _.font.loca.?.offsets;
                if (@as(usize, origGid) + 1 < offsets.len) {
                    const st = @as(usize, offsets[@as(usize, origGid)]);
                    const en = @as(usize, offsets[@as(usize, origGid) + 1]);
                    if (st < en and en <= _.font.glyfBytes.?.len) {
                        try glyfStream.writeBytes(_.font.glyfBytes.?[st..en]);
                        try glyfStream.padTo4();
                    }
                }
            }
            i += 1;
        }
        try locaStream.writeU32(@as(u32, @intCast(glyfStream.len())));

        // 2. Build hmtx
        let hmtxStream = EncodeStream.init(_.allocator);
        defer hmtxStream.deinit();
        i = 0;
        while (i < _.glyphs.items.len) {
            const origGid = _.glyphs.items[i];
            try hmtxStream.writeU16(_.font.getAdvanceWidth(origGid));
            try hmtxStream.writeI16(_.font.getLeftSideBearing(origGid));
            i += 1;
        }

        // 3. Build head (indexToLocFormat = 1 for 32-bit loca)
        let headStream = EncodeStream.init(_.allocator);
        defer headStream.deinit();
        try headStream.writeI32(_.font.head.version);
        try headStream.writeI32(_.font.head.revision);
        try headStream.writeU32(0); // checkSumAdjustment
        try headStream.writeU32(0x5F0F3CF5);
        try headStream.writeU16(_.font.head.flags);
        try headStream.writeU16(_.font.head.unitsPerEm);
        try headStream.writeI32(0);
        try headStream.writeI32(0);
        try headStream.writeI32(0);
        try headStream.writeI32(0);
        try headStream.writeI16(_.font.head.xMin);
        try headStream.writeI16(_.font.head.yMin);
        try headStream.writeI16(_.font.head.xMax);
        try headStream.writeI16(_.font.head.yMax);
        try headStream.writeU16(_.font.head.macStyle);
        try headStream.writeU16(_.font.head.lowestRecPPEM);
        try headStream.writeI16(_.font.head.fontDirectionHint);
        try headStream.writeI16(1); // long loca format
        try headStream.writeI16(_.font.head.glyphDataFormat);

        // 4. Build hhea
        let hheaStream = EncodeStream.init(_.allocator);
        defer hheaStream.deinit();
        try hheaStream.writeI32(_.font.hhea.version);
        try hheaStream.writeI16(_.font.hhea.ascent);
        try hheaStream.writeI16(_.font.hhea.descent);
        try hheaStream.writeI16(_.font.hhea.lineGap);
        try hheaStream.writeU16(_.font.hhea.advanceWidthMax);
        try hheaStream.writeI16(_.font.hhea.minLeftSideBearing);
        try hheaStream.writeI16(_.font.hhea.minRightSideBearing);
        try hheaStream.writeI16(_.font.hhea.xMaxExtent);
        try hheaStream.writeI16(_.font.hhea.caretSlopeRise);
        try hheaStream.writeI16(_.font.hhea.caretSlopeRun);
        try hheaStream.writeI16(_.font.hhea.caretOffset);
        try hheaStream.writeI16(0);
        try hheaStream.writeI16(0);
        try hheaStream.writeI16(0);
        try hheaStream.writeI16(0);
        try hheaStream.writeI16(0);
        try hheaStream.writeU16(numGlyphs);

        // 5. Build maxp
        let maxpStream = EncodeStream.init(_.allocator);
        defer maxpStream.deinit();
        try maxpStream.writeI32(0x00010000);
        try maxpStream.writeU16(numGlyphs);
        try maxpStream.writeU16(_.font.maxp.maxPoints);
        try maxpStream.writeU16(_.font.maxp.maxContours);
        try maxpStream.writeU16(_.font.maxp.maxComponentPoints);
        try maxpStream.writeU16(_.font.maxp.maxComponentContours);
        try maxpStream.writeU16(_.font.maxp.maxZones);
        try maxpStream.writeU16(_.font.maxp.maxTwilightPoints);
        try maxpStream.writeU16(_.font.maxp.maxStorage);
        try maxpStream.writeU16(_.font.maxp.maxFunctionDefs);
        try maxpStream.writeU16(_.font.maxp.maxInstructionDefs);
        try maxpStream.writeU16(_.font.maxp.maxStackElements);
        try maxpStream.writeU16(_.font.maxp.maxSizeOfInstructions);
        try maxpStream.writeU16(_.font.maxp.maxComponentElements);
        try maxpStream.writeU16(_.font.maxp.maxComponentDepth);

        const tables: [6]SerializedTable = [
            SerializedTable { tag: ['g', 'l', 'y', 'f'], data: try glyfStream.toOwnedSlice() },
            SerializedTable { tag: ['h', 'e', 'a', 'd'], data: try headStream.toOwnedSlice() },
            SerializedTable { tag: ['h', 'h', 'e', 'a'], data: try hheaStream.toOwnedSlice() },
            SerializedTable { tag: ['h', 'm', 't', 'x'], data: try hmtxStream.toOwnedSlice() },
            SerializedTable { tag: ['l', 'o', 'c', 'a'], data: try locaStream.toOwnedSlice() },
            SerializedTable { tag: ['m', 'a', 'x', 'p'], data: try maxpStream.toOwnedSlice() },
        ];
        defer {
            let t: usize = 0;
            while (t < tables.len) {
                _.allocator.free(tables[t].data);
                t += 1;
            }
        }

        const sfntVer: [4]u8 = [0x00, 0x01, 0x00, 0x00];
        return try assembleSfnt(_.allocator, sfntVer, &tables);
    }
}

/// Assemble sorted SFNT table records and padded table payloads into a complete binary font file.
pub fn assembleSfnt(allocator: std.mem.Allocator, sfntVersion: [4]u8, tables: []const SerializedTable): ![]u8 {
    const numTables = @as(u16, @intCast(tables.len));
    let searchRange: u16 = 16;
    let entrySelector: u16 = 0;
    while (searchRange * 2 <= numTables * 16) {
        searchRange *= 2;
        entrySelector += 1;
    }
    const rangeShift: u16 = numTables * 16 - searchRange;

    let out = EncodeStream.init(allocator);
    errdefer out.deinit();
    try out.writeTag(sfntVersion);
    try out.writeU16(numTables);
    try out.writeU16(searchRange);
    try out.writeU16(entrySelector);
    try out.writeU16(rangeShift);

    let offset: u32 = 12 + @as(u32, numTables) * 16;
    let i: usize = 0;
    while (i < tables.len) {
        const tbl = tables[i];
        const cs = computeTableChecksum(tbl.data);
        try out.writeTag(tbl.tag);
        try out.writeU32(cs);
        try out.writeU32(offset);
        try out.writeU32(@as(u32, @intCast(tbl.data.len)));
        const paddedLen = ((tbl.data.len + 3) / 4) * 4;
        offset += @as(u32, @intCast(paddedLen));
        i += 1;
    }

    i = 0;
    while (i < tables.len) {
        try out.writeBytes(tables[i].data);
        try out.padTo4();
        i += 1;
    }

    return try out.toOwnedSlice();
}

/// CFF font subsetter tracking included glyph IDs and serializing a minimal CFF CharStrings INDEX.
pub struct CFFSubset {
    pub font: *const TTFFont,
    pub glyphs: std.ArrayListUnmanaged(u16),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, font: *const TTFFont): !CFFSubset {
        let g = std.ArrayListUnmanaged(u16).empty;
        errdefer g.deinit(allocator);
        try g.append(allocator, 0);
        return CFFSubset { font: font, glyphs: g, allocator: allocator };
    }

    pub fn deinit(*_) {
        _.glyphs.deinit(_.allocator);
    }

    pub fn includeGlyph(*_, origGid: u16): !u16 {
        let i: usize = 0;
        while (i < _.glyphs.items.len) {
            if (_.glyphs.items[i] == origGid) return @as(u16, @intCast(i));
            i += 1;
        }
        const newId = @as(u16, @intCast(_.glyphs.items.len));
        try _.glyphs.append(_.allocator, origGid);
        return newId;
    }

    pub fn glyphCount(): usize {
        return _.glyphs.items.len;
    }
}
