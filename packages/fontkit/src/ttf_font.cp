// TTFFont: Core TrueType/OpenType font class tying together SFNT tables,
// cmap/kern, glyph outlines (TTF & CFF), OpenType/AAT layout, shaping, and variations.
// Ported from fontkit@3.0.0 src/TTFFont.js.

const std = @import("std");
import { DecodeStream, utf8ToCodePoints, tagEquals } from "./utils.cp";
import { BBox, Path } from "./bbox_path.cp";
import {
    Directory,
    HeadTable,
    HheaTable,
    MaxpTable,
    HmtxTable,
    VheaTable,
    OS2Table,
    NameTable,
    PostTable,
    LocaTable,
    CmapTable,
    KernTable,
    ColrTable,
    CpalTable,
    GaspTable,
} from "./tables_core.cp";
import { GDEFTable, OTLayoutTable, FvarTable, AvarTable, GvarTable, HvarTable } from "./tables_ot.cp";
import { FeatTable, MorxTable } from "./tables_aat.cp";
import { CFFFont } from "./cff.cp";
import { Glyph, decodeTTFGlyph, ttfPointsToPath, decodeCFFCharString, GlyphVariationProcessor } from "./glyph.cp";
import { CmapProcessor, KernProcessor } from "./cmap_kern.cp";
import { GlyphInfo, GlyphPosition, GlyphRun, ShapingPlan, GSUBProcessor, GPOSProcessor } from "./layout.cp";
import { ShaperKind, scriptForCodePoints, directionForScript, chooseShaper, DefaultShaper } from "./shaper_default.cp";
import { ArabicShaper, HebrewShaper } from "./shaper_arabic_hebrew.cp";
import { HangulShaper, ThaiShaper } from "./shaper_hangul_thai.cp";
import { IndicShaper, MyanmarShaper, UniversalShaper } from "./shaper_indic_myanmar_use.cp";

pub let defaultLanguage: []const u8 = "en";

pub fn setDefaultLanguage(lang: []const u8) {
    defaultLanguage = lang;
}

pub struct TTFFont {
    pub buffer: []const u8,
    pub directory: Directory,
    pub head: HeadTable,
    pub hhea: HheaTable,
    pub maxp: MaxpTable,
    pub hmtx: HmtxTable?,
    pub vhea: VheaTable?,
    pub os2: OS2Table?,
    pub name: NameTable?,
    pub post: PostTable?,
    pub loca: LocaTable?,
    pub cmap: CmapTable?,
    pub kern: KernTable?,
    pub gdef: GDEFTable?,
    pub gsub: OTLayoutTable?,
    pub gpos: OTLayoutTable?,
    pub fvar: FvarTable?,
    pub avar: AvarTable?,
    pub gvar: GvarTable?,
    pub hvar: HvarTable?,
    pub feat: FeatTable?,
    pub morx: MorxTable?,
    pub colr: ColrTable?,
    pub cpal: CpalTable?,
    pub gasp: GaspTable?,
    pub cff: CFFFont?,
    pub glyfBytes: ([]const u8)?,
    pub variationCoords: []f64,
    pub allocator: std.mem.Allocator,

    /// Check if raw bytes begin with a valid SFNT header (TrueType, OpenType/CFF, or Apple `true`).
    pub static fn probe(buffer: []const u8): bool {
        if (buffer.len < 12) return false;
        const t0 = buffer[0];
        const t1 = buffer[1];
        const t2 = buffer[2];
        const t3 = buffer[3];
        if (t0 == 0x00 and t1 == 0x01 and t2 == 0x00 and t3 == 0x00) return true; // TrueType
        if (t0 == 'O' and t1 == 'T' and t2 == 'T' and t3 == 'O') return true;     // OpenType CFF
        if (t0 == 't' and t1 == 'r' and t2 == 'u' and t3 == 'e') return true;     // Apple TrueType
        if (t0 == 't' and t1 == 'y' and t2 == 'p' and t3 == '1') return true;     // Type 1
        return false;
    }

    pub static fn parse(allocator: std.mem.Allocator, buffer: []const u8): !TTFFont {
        return try TTFFont.parseAt(allocator, buffer, 0);
    }

    pub static fn parseAt(allocator: std.mem.Allocator, buffer: []const u8, offset: usize): !TTFFont {
        if (offset + 12 > buffer.len) return error.InvalidFormat;
        let dir = try Directory.parse(allocator, buffer, offset);
        errdefer dir.deinit();

        const headBytes = dir.tableBytes(buffer, "head") orelse return error.InvalidTable;
        const head = try HeadTable.parse(headBytes);

        const hheaBytes = dir.tableBytes(buffer, "hhea") orelse return error.InvalidTable;
        const hhea = try HheaTable.parse(hheaBytes);

        const maxpBytes = dir.tableBytes(buffer, "maxp") orelse return error.InvalidTable;
        const maxp = try MaxpTable.parse(maxpBytes);

        let hmtx: HmtxTable? = null;
        if (b := dir.tableBytes(buffer, "hmtx")) {
            hmtx = try HmtxTable.parse(allocator, b, hhea.numberOfMetrics, maxp.numGlyphs);
        }
        let vhea: VheaTable? = null;
        if (b := dir.tableBytes(buffer, "vhea")) {
            vhea = VheaTable.parse(b) catch null;
        }
        let os2: OS2Table? = null;
        if (b := dir.tableBytes(buffer, "OS/2")) {
            os2 = OS2Table.parse(b) catch null;
        }
        let nameTbl: NameTable? = null;
        if (b := dir.tableBytes(buffer, "name")) {
            nameTbl = NameTable.parse(allocator, b) catch null;
        }
        let postTbl: PostTable? = null;
        if (b := dir.tableBytes(buffer, "post")) {
            postTbl = PostTable.parse(allocator, b) catch null;
        }
        let locaTbl: LocaTable? = null;
        if (b := dir.tableBytes(buffer, "loca")) {
            locaTbl = LocaTable.parse(allocator, b, head.indexToLocFormat, maxp.numGlyphs) catch null;
        }
        let cmapTbl: CmapTable? = null;
        if (b := dir.tableBytes(buffer, "cmap")) {
            cmapTbl = CmapTable.parse(allocator, b) catch null;
        }
        let kernTbl: KernTable? = null;
        if (b := dir.tableBytes(buffer, "kern")) {
            kernTbl = KernTable.parse(allocator, b) catch null;
        }
        let gdefTbl: GDEFTable? = null;
        if (b := dir.tableBytes(buffer, "GDEF")) {
            gdefTbl = GDEFTable.parse(allocator, b) catch null;
        }
        let gsubTbl: OTLayoutTable? = null;
        if (b := dir.tableBytes(buffer, "GSUB")) {
            gsubTbl = OTLayoutTable.parse(allocator, b) catch null;
        }
        let gposTbl: OTLayoutTable? = null;
        if (b := dir.tableBytes(buffer, "GPOS")) {
            gposTbl = OTLayoutTable.parse(allocator, b) catch null;
        }
        let fvarTbl: FvarTable? = null;
        if (b := dir.tableBytes(buffer, "fvar")) {
            fvarTbl = FvarTable.parse(allocator, b) catch null;
        }
        let avarTbl: AvarTable? = null;
        if (b := dir.tableBytes(buffer, "avar")) {
            avarTbl = AvarTable.parse(allocator, b) catch null;
        }
        let gvarTbl: GvarTable? = null;
        if (b := dir.tableBytes(buffer, "gvar")) {
            gvarTbl = GvarTable.parse(allocator, b) catch null;
        }
        let hvarTbl: HvarTable? = null;
        if (b := dir.tableBytes(buffer, "HVAR")) {
            hvarTbl = HvarTable.parse(b) catch null;
        }
        let featTbl: FeatTable? = null;
        if (b := dir.tableBytes(buffer, "feat")) {
            featTbl = FeatTable.parse(allocator, b) catch null;
        }
        let morxTbl: MorxTable? = null;
        if (b := dir.tableBytes(buffer, "morx")) {
            morxTbl = MorxTable.parse(allocator, b) catch null;
        }
        let colrTbl: ColrTable? = null;
        if (b := dir.tableBytes(buffer, "COLR")) {
            colrTbl = ColrTable.parse(allocator, b) catch null;
        }
        let cpalTbl: CpalTable? = null;
        if (b := dir.tableBytes(buffer, "CPAL")) {
            cpalTbl = CpalTable.parse(allocator, b) catch null;
        }
        let gaspTbl: GaspTable? = null;
        if (b := dir.tableBytes(buffer, "gasp")) {
            gaspTbl = GaspTable.parse(allocator, b) catch null;
        }
        let cffTbl: CFFFont? = null;
        if (b := dir.tableBytes(buffer, "CFF ")) {
            cffTbl = CFFFont.parse(allocator, b) catch null;
        } else if (b2 := dir.tableBytes(buffer, "CFF2")) {
            cffTbl = CFFFont.parse(allocator, b2) catch null;
        }

        const glyfBytes = dir.tableBytes(buffer, "glyf");

        return TTFFont {
            buffer: buffer,
            directory: dir,
            head: head,
            hhea: hhea,
            maxp: maxp,
            hmtx: hmtx,
            vhea: vhea,
            os2: os2,
            name: nameTbl,
            post: postTbl,
            loca: locaTbl,
            cmap: cmapTbl,
            kern: kernTbl,
            gdef: gdefTbl,
            gsub: gsubTbl,
            gpos: gposTbl,
            fvar: fvarTbl,
            avar: avarTbl,
            gvar: gvarTbl,
            hvar: hvarTbl,
            feat: featTbl,
            morx: morxTbl,
            colr: colrTbl,
            cpal: cpalTbl,
            gasp: gaspTbl,
            cff: cffTbl,
            glyfBytes: glyfBytes,
            variationCoords: try unsafe { allocator.alloc(f64, 0) },
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.directory.deinit();
        if (_.hmtx != null) _.hmtx.?.deinit();
        if (_.name != null) _.name.?.deinit();
        if (_.post != null) _.post.?.deinit();
        if (_.loca != null) _.loca.?.deinit();
        if (_.cmap != null) _.cmap.?.deinit();
        if (_.kern != null) _.kern.?.deinit();
        if (_.gdef != null) _.gdef.?.deinit();
        if (_.gsub != null) _.gsub.?.deinit();
        if (_.gpos != null) _.gpos.?.deinit();
        if (_.fvar != null) _.fvar.?.deinit();
        if (_.avar != null) _.avar.?.deinit();
        if (_.gvar != null) _.gvar.?.deinit();
        if (_.feat != null) _.feat.?.deinit();
        if (_.morx != null) _.morx.?.deinit();
        if (_.colr != null) _.colr.?.deinit();
        if (_.cpal != null) _.cpal.?.deinit();
        if (_.gasp != null) _.gasp.?.deinit();
        if (_.cff != null) _.cff.?.deinit();
        unsafe { _.allocator.free(_.variationCoords); }
    }

    // ---- Metadata properties ----

    pub fn getName(nameID: u16): ([]const u8)? {
        if (n := _.name) return n.getName(nameID, defaultLanguage);
        return null;
    }

    pub fn copyright(): ([]const u8)? { return _.getName(0); }
    pub fn familyName(): ([]const u8)? { return _.getName(1); }
    pub fn subfamilyName(): ([]const u8)? { return _.getName(2); }
    pub fn fullName(): ([]const u8)? { return _.getName(4); }
    pub fn version(): ([]const u8)? { return _.getName(5); }
    pub fn postscriptName(): ([]const u8)? { return _.getName(6); }

    pub fn unitsPerEm(): u16 { return _.head.unitsPerEm; }
    pub fn ascent(): i16 { return _.hhea.ascent; }
    pub fn descent(): i16 { return _.hhea.descent; }
    pub fn lineGap(): i16 { return _.hhea.lineGap; }
    pub fn numGlyphs(): u16 { return _.maxp.numGlyphs; }

    pub fn bbox(): BBox {
        return BBox.init(
            @as(f64, @floatFromInt(_.head.xMin)),
            @as(f64, @floatFromInt(_.head.yMin)),
            @as(f64, @floatFromInt(_.head.xMax)),
            @as(f64, @floatFromInt(_.head.yMax)),
        );
    }

    pub fn italicAngle(): f64 {
        if (p := _.post) return p.italicAngle;
        return 0.0;
    }

    pub fn xHeight(): i16 {
        if (o := _.os2) return o.xHeight;
        return 0;
    }

    pub fn capHeight(): i16 {
        if (o := _.os2) return o.capHeight;
        return 0;
    }

    // ---- Character & Glyph access ----

    pub fn glyphIdForCodePoint(codePoint: u32): u16 {
        if (_.cmap != null) {
            const proc = CmapProcessor.init(&_.cmap.?);
            return proc.lookup(codePoint, 0);
        }
        return 0;
    }

    pub fn hasGlyphForCodePoint(codePoint: u32): bool {
        return _.glyphIdForCodePoint(codePoint) != 0;
    }

    pub fn characterSet(allocator: std.mem.Allocator): ![]u32 {
        if (_.cmap != null) {
            const proc = CmapProcessor.init(&_.cmap.?);
            return try proc.getCharacterSet(allocator);
        }
        return try unsafe { allocator.alloc(u32, 0) };
    }

    pub fn getAdvanceWidth(gid: u16): u16 {
        if (h := _.hmtx) return h.getAdvanceWidth(gid);
        return 0;
    }

    pub fn getLeftSideBearing(gid: u16): i16 {
        if (h := _.hmtx) return h.getLeftSideBearing(gid);
        return 0;
    }

    pub fn getGlyphName(gid: u16): []const u8 {
        if (p := _.post) {
            if (nm := p.getGlyphName(gid)) return nm;
        }
        if (c := _.cff) {
            if (nm := c.getCharsetName(@as(usize, gid))) return nm;
        }
        return ".notdef";
    }

    pub fn getGlyph(gid: u16): Glyph {
        let g = Glyph.init(
            gid,
            @as(f64, @floatFromInt(_.getAdvanceWidth(gid))),
            @as(f64, @floatFromInt(_.getLeftSideBearing(gid))),
            _.getGlyphName(gid),
        );
        if (gd := _.gdef) {
            const cls = gd.getGlyphClass(gid);
            g.isLigature = (cls == 2);
            g.isMark = (cls == 3);
        }
        return g;
    }

    /// Extract vector outline `Path` for glyph `gid` (supports both TrueType `glyf` and OpenType `CFF`).
    pub fn getGlyphPath(allocator: std.mem.Allocator, gid: u16): !Path {
        if (_.glyfBytes != null and _.loca != null) {
            let decoded = try decodeTTFGlyph(allocator, _.glyfBytes.?, _.loca.?.offsets, gid, 0);
            defer decoded.deinit();
            return try ttfPointsToPath(allocator, decoded.points);
        }
        if (_.cff != null) {
            return try decodeCFFCharString(allocator, &_.cff.?, @as(usize, gid));
        }
        return Path.init(allocator);
    }

    // ---- Layout & Shaping ----

    /// Full text layout pipeline: UTF-8 -> code points -> script detection -> shaper -> GSUB -> GPOS / kern.
    pub fn layout(allocator: std.mem.Allocator, text: []const u8, userFeatures: []const []const u8): !GlyphRun {
        const cps = try utf8ToCodePoints(allocator, text);
        defer { unsafe { allocator.free(cps); } }

        const script = scriptForCodePoints(cps);
        const dir = directionForScript(script);
        const shaperKind = chooseShaper(script);

        let plan = ShapingPlan.init(allocator, script, dir);
        defer plan.deinit();
        switch (shaperKind) {
            ShaperKind.Arabic => try ArabicShaper.planFeatures(&plan),
            ShaperKind.Hebrew => try HebrewShaper.planFeatures(&plan),
            ShaperKind.Hangul => try HangulShaper.planFeatures(&plan),
            ShaperKind.Thai => try ThaiShaper.planFeatures(&plan),
            ShaperKind.Myanmar => try MyanmarShaper.planFeatures(&plan),
            ShaperKind.Indic => try IndicShaper.planFeatures(&plan),
            ShaperKind.Universal => try UniversalShaper.planFeatures(&plan),
            ShaperKind.Default => try DefaultShaper.planFeatures(&plan),
        }
        try plan.addFeatures(userFeatures);

        let glyphs = std.ArrayListUnmanaged(GlyphInfo).empty;
        errdefer glyphs.deinit(allocator);
        let i: usize = 0;
        while (i < cps.len) {
            const gid = _.glyphIdForCodePoint(cps[i]);
            let info = GlyphInfo.init(gid, cps[i], @as(u32, @intCast(i)));
            if (_.gdef != null) {
                info.applyGDEF(&_.gdef.?);
            }
            try glyphs.append(allocator, info);
            i += 1;
        }

        // Script-specific pre-shaping
        switch (shaperKind) {
            ShaperKind.Arabic => ArabicShaper.assignJoiningForms(glyphs.items),
            ShaperKind.Hebrew => HebrewShaper.reorderMarks(glyphs.items),
            ShaperKind.Hangul => HangulShaper.reorderToneMarks(glyphs.items),
            ShaperKind.Thai => try ThaiShaper.preprocess(allocator, &glyphs),
            ShaperKind.Myanmar => try MyanmarShaper.setupSyllables(allocator, glyphs.items),
            ShaperKind.Indic => IndicShaper.setupSyllables(allocator, glyphs.items) catch {},
            ShaperKind.Universal => {},
            ShaperKind.Default => {},
        }

        // Apply GSUB substitutions
        if (_.gsub != null) {
            const gdefPtr: (*const GDEFTable)? = if (_.gdef != null) &_.gdef.? else null;
            let gsubProc = GSUBProcessor.init(allocator, &_.gsub.?, gdefPtr);
            try gsubProc.applyFeatures(&glyphs, &plan);
        }

        // Initialize glyph positions from hmtx
        let positions = try unsafe { allocator.alloc(GlyphPosition, glyphs.items.len) };
        errdefer { unsafe { allocator.free(positions); } }
        let p: usize = 0;
        while (p < glyphs.items.len) {
            const adv = @as(i32, _.getAdvanceWidth(glyphs.items[p].id));
            positions[p] = GlyphPosition.init(adv, 0, 0, 0);
            p += 1;
        }

        // Apply GPOS positioning or fallback to legacy kern table
        if (_.gpos != null) {
            let gposProc = GPOSProcessor.init(allocator, &_.gpos.?);
            try gposProc.applyFeatures(glyphs.items, positions, &plan);
        } else if (_.kern != null) {
            const kp = KernProcessor.init(&_.kern.?);
            let k: usize = 0;
            while (k + 1 < glyphs.items.len) {
                const delta = kp.getKerning(glyphs.items[k].id, glyphs.items[k + 1].id);
                positions[k].xAdvance += delta;
                k += 1;
            }
        }

        return GlyphRun {
            glyphs: try glyphs.toOwnedSlice(allocator),
            positions: positions,
            script: script,
            language: defaultLanguage,
            direction: dir,
            allocator: allocator,
        };
    }

    /// Normalize user variation axis coordinates via fvar + avar.
    pub fn normalizeVariationCoords(allocator: std.mem.Allocator, userCoords: []const f64): !GlyphVariationProcessor {
        if (_.fvar == null) return error.InvalidVariation;
        const avarPtr: (*const AvarTable)? = if (_.avar != null) &_.avar.? else null;
        return try GlyphVariationProcessor.init(allocator, &_.fvar.?, avarPtr, userCoords);
    }
}
