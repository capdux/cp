// Layout Engine: GlyphInfo, GlyphPosition, GlyphRun, ShapingPlan,
// GSUBProcessor, GPOSProcessor, OTLayoutEngine, and LayoutEngine.
// Ported from fontkit@3.0.0 src/layout/*.js and src/opentype/{ShapingPlan,GSUBProcessor,GPOSProcessor,OTLayoutEngine}.js.

const std = @import("std");
import { DecodeStream, tagEquals } from "./utils.cp";
import { BBox } from "./bbox_path.cp";
import { OTLayoutTable, GDEFTable, Coverage, ClassDef } from "./tables_ot.cp";
import { HmtxTable } from "./tables_core.cp";
import { KernProcessor } from "./cmap_kern.cp";

pub struct GlyphPosition {
    pub xAdvance: i32,
    pub yAdvance: i32,
    pub xOffset: i32,
    pub yOffset: i32,

    pub static fn init(xAdvance: i32, yAdvance: i32, xOffset: i32, yOffset: i32): GlyphPosition {
        return GlyphPosition {
            xAdvance: xAdvance,
            yAdvance: yAdvance,
            xOffset: xOffset,
            yOffset: yOffset,
        };
    }
}

/// Per-glyph shaping state during OpenType GSUB/GPOS layout.
pub struct GlyphInfo {
    pub id: u16,
    pub codePoint: u32,
    pub cluster: u32,
    pub mask: u32,
    pub shaperCategory: u16,
    pub shaperPosition: u16,
    pub syllableIndex: u16,
    pub syllableType: u8,
    pub substituted: bool,
    pub isLigated: bool,
    pub isMultiplied: bool,
    pub ligatureID: u16,
    pub ligatureComponent: u16,
    pub isMark: bool,
    pub isBase: bool,
    pub isLigature: bool,
    pub markAttachmentType: u16,

    pub static fn init(id: u16, codePoint: u32, cluster: u32): GlyphInfo {
        return GlyphInfo {
            id: id,
            codePoint: codePoint,
            cluster: cluster,
            mask: 0xFFFFFFFF,
            shaperCategory: 0,
            shaperPosition: 0,
            syllableIndex: 0,
            syllableType: 0,
            substituted: false,
            isLigated: false,
            isMultiplied: false,
            ligatureID: 0,
            ligatureComponent: 0,
            isMark: false,
            isBase: true,
            isLigature: false,
            markAttachmentType: 0,
        };
    }

    pub fn applyGDEF(*_, gdef: *const GDEFTable) {
        const cls = gdef.getGlyphClass(_.id);
        _.isBase = (cls == 1);
        _.isLigature = (cls == 2);
        _.isMark = (cls == 3);
        _.markAttachmentType = gdef.getMarkAttachClass(_.id);
    }
}

/// Result of laying out a string: shaped glyphs, positions, script, language, and direction.
pub struct GlyphRun {
    pub glyphs: []GlyphInfo,
    pub positions: []GlyphPosition,
    pub script: []const u8,
    pub language: []const u8,
    pub direction: []const u8,
    pub allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.glyphs); }
        unsafe { _.allocator.free(_.positions); }
    }

    pub fn advanceWidth(): i32 {
        let sum: i32 = 0;
        let i: usize = 0;
        while (i < _.positions.len) {
            sum += _.positions[i].xAdvance;
            i += 1;
        }
        return sum;
    }

    pub fn advanceHeight(): i32 {
        let sum: i32 = 0;
        let i: usize = 0;
        while (i < _.positions.len) {
            sum += _.positions[i].yAdvance;
            i += 1;
        }
        return sum;
    }
}

/// OpenType shaping plan containing ordered feature tags and direction.
pub struct ShapingPlan {
    pub script: []const u8,
    pub direction: []const u8,
    pub globalFeatures: std.ArrayListUnmanaged([]const u8),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, script: []const u8, direction: []const u8): ShapingPlan {
        return ShapingPlan {
            script: script,
            direction: direction,
            globalFeatures: std.ArrayListUnmanaged([]const u8).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.globalFeatures.deinit(_.allocator);
    }

    pub fn addFeature(*_, tag: []const u8): !void {
        let i: usize = 0;
        while (i < _.globalFeatures.items.len) {
            if (std.mem.eql(u8, _.globalFeatures.items[i], tag)) return;
            i += 1;
        }
        try _.globalFeatures.append(_.allocator, tag);
    }

    pub fn addFeatures(*_, tags: []const []const u8): !void {
        let i: usize = 0;
        while (i < tags.len) {
            try _.addFeature(tags[i]);
            i += 1;
        }
    }

    pub fn hasFeature(tag: []const u8): bool {
        let i: usize = 0;
        while (i < _.globalFeatures.items.len) {
            if (std.mem.eql(u8, _.globalFeatures.items[i], tag)) return true;
            i += 1;
        }
        return false;
    }
}

/// GSUB lookup processor supporting Single (1), Multiple (2), Alternate (3), and Ligature (4) substitutions.
pub struct GSUBProcessor {
    pub table: *const OTLayoutTable,
    pub gdef: (*const GDEFTable)?,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, table: *const OTLayoutTable, gdef: (*const GDEFTable)?): GSUBProcessor {
        return GSUBProcessor {
            table: table,
            gdef: gdef,
            allocator: allocator,
        };
    }

    /// Apply all enabled features in `plan` to `glyphs` in-place.
    pub fn applyFeatures(*_, glyphs: *std.ArrayListUnmanaged(GlyphInfo), plan: *const ShapingPlan): !void {
        let fIdx: usize = 0;
        while (fIdx < _.table.features.len) {
            const feat = _.table.features[fIdx];
            const tagSlice: []const u8 = feat.tag[0..4];
            if (plan.hasFeature(tagSlice)) {
                let lIdx: usize = 0;
                while (lIdx < feat.lookupListIndices.len) {
                    const lookupId = @as(usize, feat.lookupListIndices[lIdx]);
                    if (lookupId < _.table.lookups.len) {
                        try _.applyLookup(glyphs, lookupId);
                    }
                    lIdx += 1;
                }
            }
            fIdx += 1;
        }
    }

    pub fn applyLookup(*_, glyphs: *std.ArrayListUnmanaged(GlyphInfo), lookupIndex: usize): !void {
        const lookup = _.table.lookups[lookupIndex];
        let i: usize = 0;
        while (i < glyphs.items.len) {
            let applied = false;
            let sIdx: usize = 0;
            while (sIdx < lookup.subtableOffsets.len) {
                const subOff = lookup.subtableOffsets[sIdx];
                if (lookup.lookupType == 1) {
                    if (try _.applySingleSubst(glyphs, i, subOff)) {
                        applied = true;
                        break;
                    }
                } else if (lookup.lookupType == 2) {
                    if (try _.applyMultipleSubst(glyphs, i, subOff)) {
                        applied = true;
                        break;
                    }
                } else if (lookup.lookupType == 3) {
                    if (try _.applyAlternateSubst(glyphs, i, subOff)) {
                        applied = true;
                        break;
                    }
                } else if (lookup.lookupType == 4) {
                    if (try _.applyLigatureSubst(glyphs, i, subOff)) {
                        applied = true;
                        break;
                    }
                }
                sIdx += 1;
            }
            * = applied;
            i += 1;
        }
    }

    fn applySingleSubst(*_, glyphs: *std.ArrayListUnmanaged(GlyphInfo), pos: usize, subOff: usize): !bool {
        if (subOff + 6 > _.table.rawData.len) return false;
        let s = DecodeStream.initAt(_.table.rawData, subOff);
        const format = try s.readU16();
        const covOff = subOff + @as(usize, try s.readU16());
        let cov = try Coverage.parse(_.allocator, _.table.rawData, covOff);
        defer cov.deinit();
        const covIdx = cov.getIndex(glyphs.items[pos].id);
        if (covIdx < 0) return false;

        if (format == 1) {
            const delta = try s.readI16();
            const newGid = @as(i32, glyphs.items[pos].id) + @as(i32, delta);
            glyphs.items[pos].id = @as(u16, @intCast(newGid & 0xFFFF));
            glyphs.items[pos].substituted = true;
            return true;
        } else if (format == 2) {
            const count = @as(usize, try s.readU16());
            const idx = @as(usize, @intCast(covIdx));
            if (idx < count) {
                s.skip(idx * 2);
                glyphs.items[pos].id = try s.readU16();
                glyphs.items[pos].substituted = true;
                return true;
            }
        }
        return false;
    }

    fn applyMultipleSubst(*_, glyphs: *std.ArrayListUnmanaged(GlyphInfo), pos: usize, subOff: usize): !bool {
        if (subOff + 6 > _.table.rawData.len) return false;
        let s = DecodeStream.initAt(_.table.rawData, subOff);
        const format = try s.readU16();
        if (format != 1) return false;
        const covOff = subOff + @as(usize, try s.readU16());
        let cov = try Coverage.parse(_.allocator, _.table.rawData, covOff);
        defer cov.deinit();
        const covIdx = cov.getIndex(glyphs.items[pos].id);
        if (covIdx < 0) return false;
        const seqCount = @as(usize, try s.readU16());
        const idx = @as(usize, @intCast(covIdx));
        if (idx >= seqCount) return false;
        s.skip(idx * 2);
        const seqOff = subOff + @as(usize, try s.readU16());
        if (seqOff + 2 > _.table.rawData.len) return false;
        let ss = DecodeStream.initAt(_.table.rawData, seqOff);
        const gCount = @as(usize, try ss.readU16());
        if (gCount == 0) return false;

        const orig = glyphs.items[pos];
        glyphs.items[pos].id = try ss.readU16();
        glyphs.items[pos].substituted = true;
        glyphs.items[pos].isMultiplied = true;
        let k: usize = 1;
        while (k < gCount) {
            let extra = orig;
            extra.id = try ss.readU16();
            extra.substituted = true;
            extra.isMultiplied = true;
            try glyphs.insert(_.allocator, pos + k, extra);
            k += 1;
        }
        return true;
    }

    fn applyAlternateSubst(*_, glyphs: *std.ArrayListUnmanaged(GlyphInfo), pos: usize, subOff: usize): !bool {
        if (subOff + 6 > _.table.rawData.len) return false;
        let s = DecodeStream.initAt(_.table.rawData, subOff);
        const format = try s.readU16();
        if (format != 1) return false;
        const covOff = subOff + @as(usize, try s.readU16());
        let cov = try Coverage.parse(_.allocator, _.table.rawData, covOff);
        defer cov.deinit();
        const covIdx = cov.getIndex(glyphs.items[pos].id);
        if (covIdx < 0) return false;
        const altSetCount = @as(usize, try s.readU16());
        const idx = @as(usize, @intCast(covIdx));
        if (idx >= altSetCount) return false;
        s.skip(idx * 2);
        const altSetOff = subOff + @as(usize, try s.readU16());
        if (altSetOff + 4 > _.table.rawData.len) return false;
        let altStream = DecodeStream.initAt(_.table.rawData, altSetOff);
        const gCount = try altStream.readU16();
        if (gCount == 0) return false;
        glyphs.items[pos].id = try altStream.readU16();
        glyphs.items[pos].substituted = true;
        return true;
    }

    fn applyLigatureSubst(*_, glyphs: *std.ArrayListUnmanaged(GlyphInfo), pos: usize, subOff: usize): !bool {
        if (subOff + 6 > _.table.rawData.len) return false;
        let s = DecodeStream.initAt(_.table.rawData, subOff);
        const format = try s.readU16();
        if (format != 1) return false;
        const covOff = subOff + @as(usize, try s.readU16());
        let cov = try Coverage.parse(_.allocator, _.table.rawData, covOff);
        defer cov.deinit();
        const covIdx = cov.getIndex(glyphs.items[pos].id);
        if (covIdx < 0) return false;
        const ligSetCount = @as(usize, try s.readU16());
        const idx = @as(usize, @intCast(covIdx));
        if (idx >= ligSetCount) return false;
        s.skip(idx * 2);
        const ligSetOff = subOff + @as(usize, try s.readU16());
        if (ligSetOff + 2 > _.table.rawData.len) return false;
        let ls = DecodeStream.initAt(_.table.rawData, ligSetOff);
        const ligCount = @as(usize, try ls.readU16());
        let l: usize = 0;
        while (l < ligCount) {
            const ligOff = ligSetOff + @as(usize, try ls.readU16());
            if (ligOff + 4 <= _.table.rawData.len) {
                let lgs = DecodeStream.initAt(_.table.rawData, ligOff);
                const ligGlyph = try lgs.readU16();
                const compCount = @as(usize, try lgs.readU16());
                if (compCount >= 1 and pos + compCount <= glyphs.items.len) {
                    let matched = true;
                    let c: usize = 1;
                    while (c < compCount) {
                        const expected = try lgs.readU16();
                        if (glyphs.items[pos + c].id != expected) {
                            matched = false;
                            break;
                        }
                        c += 1;
                    }
                    if (matched) {
                        glyphs.items[pos].id = ligGlyph;
                        glyphs.items[pos].substituted = true;
                        glyphs.items[pos].isLigated = true;
                        let r: usize = 1;
                        while (r < compCount) {
                            * = glyphs.orderedRemove(pos + 1);
                            r += 1;
                        }
                        return true;
                    }
                }
            }
            l += 1;
        }
        return false;
    }
}

/// GPOS lookup processor supporting SinglePos (1) and PairPos (2) adjustments.
pub struct GPOSProcessor {
    pub table: *const OTLayoutTable,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, table: *const OTLayoutTable): GPOSProcessor {
        return GPOSProcessor { table: table, allocator: allocator };
    }

    pub fn applyFeatures(*_, glyphs: []const GlyphInfo, positions: []GlyphPosition, plan: *const ShapingPlan): !void {
        let fIdx: usize = 0;
        while (fIdx < _.table.features.len) {
            const feat = _.table.features[fIdx];
            const tagSlice: []const u8 = feat.tag[0..4];
            if (plan.hasFeature(tagSlice)) {
                let lIdx: usize = 0;
                while (lIdx < feat.lookupListIndices.len) {
                    const lookupId = @as(usize, feat.lookupListIndices[lIdx]);
                    if (lookupId < _.table.lookups.len) {
                        try _.applyLookup(glyphs, positions, lookupId);
                    }
                    lIdx += 1;
                }
            }
            fIdx += 1;
        }
    }

    pub fn applyLookup(*_, glyphs: []const GlyphInfo, positions: []GlyphPosition, lookupIndex: usize): !void {
        const lookup = _.table.lookups[lookupIndex];
        let i: usize = 0;
        while (i < glyphs.len) {
            let sIdx: usize = 0;
            while (sIdx < lookup.subtableOffsets.len) {
                const subOff = lookup.subtableOffsets[sIdx];
                if (lookup.lookupType == 1) {
                    if (try _.applySinglePos(glyphs, positions, i, subOff)) break;
                } else if (lookup.lookupType == 2 and i + 1 < glyphs.len) {
                    if (try _.applyPairPos(glyphs, positions, i, subOff)) break;
                }
                sIdx += 1;
            }
            i += 1;
        }
    }

    fn applyValueRecord(s: *DecodeStream, valueFormat: u16, pos: *GlyphPosition): !void {
        if ((valueFormat & 0x0001) != 0) pos.xOffset += @as(i32, try s.readI16());
        if ((valueFormat & 0x0002) != 0) pos.yOffset += @as(i32, try s.readI16());
        if ((valueFormat & 0x0004) != 0) pos.xAdvance += @as(i32, try s.readI16());
        if ((valueFormat & 0x0008) != 0) pos.yAdvance += @as(i32, try s.readI16());
        if ((valueFormat & 0x0010) != 0) * = try s.readU16();
        if ((valueFormat & 0x0020) != 0) * = try s.readU16();
        if ((valueFormat & 0x0040) != 0) * = try s.readU16();
        if ((valueFormat & 0x0080) != 0) * = try s.readU16();
    }

    fn valueRecordSize(valueFormat: u16): usize {
        let count: usize = 0;
        let bit: u4 = 0;
        while (bit < 8) {
            if ((valueFormat & (@as(u16, 1) << bit)) != 0) count += 2;
            bit += 1;
        }
        return count;
    }

    fn applySinglePos(*_, glyphs: []const GlyphInfo, positions: []GlyphPosition, idx: usize, subOff: usize): !bool {
        if (subOff + 6 > _.table.rawData.len) return false;
        let s = DecodeStream.initAt(_.table.rawData, subOff);
        const format = try s.readU16();
        const covOff = subOff + @as(usize, try s.readU16());
        const valueFormat = try s.readU16();
        let cov = try Coverage.parse(_.allocator, _.table.rawData, covOff);
        defer cov.deinit();
        const covIdx = cov.getIndex(glyphs[idx].id);
        if (covIdx < 0) return false;

        if (format == 1) {
            try applyValueRecord(&s, valueFormat, &positions[idx]);
            return true;
        } else if (format == 2) {
            const count = @as(usize, try s.readU16());
            const ci = @as(usize, @intCast(covIdx));
            if (ci < count) {
                s.skip(ci * valueRecordSize(valueFormat));
                try applyValueRecord(&s, valueFormat, &positions[idx]);
                return true;
            }
        }
        return false;
    }

    fn applyPairPos(*_, glyphs: []const GlyphInfo, positions: []GlyphPosition, idx: usize, subOff: usize): !bool {
        if (subOff + 10 > _.table.rawData.len) return false;
        let s = DecodeStream.initAt(_.table.rawData, subOff);
        const format = try s.readU16();
        const covOff = subOff + @as(usize, try s.readU16());
        const vf1 = try s.readU16();
        const vf2 = try s.readU16();
        let cov = try Coverage.parse(_.allocator, _.table.rawData, covOff);
        defer cov.deinit();
        const covIdx = cov.getIndex(glyphs[idx].id);
        if (covIdx < 0) return false;

        if (format == 1) {
            const pairSetCount = @as(usize, try s.readU16());
            const ci = @as(usize, @intCast(covIdx));
            if (ci >= pairSetCount) return false;
            s.skip(ci * 2);
            const psOff = subOff + @as(usize, try s.readU16());
            if (psOff + 2 > _.table.rawData.len) return false;
            let ps = DecodeStream.initAt(_.table.rawData, psOff);
            const pairCount = @as(usize, try ps.readU16());
            const vSize = valueRecordSize(vf1) + valueRecordSize(vf2);
            let p: usize = 0;
            while (p < pairCount) {
                const secondGlyph = try ps.readU16();
                if (secondGlyph == glyphs[idx + 1].id) {
                    try applyValueRecord(&ps, vf1, &positions[idx]);
                    try applyValueRecord(&ps, vf2, &positions[idx + 1]);
                    return true;
                }
                ps.skip(vSize);
                p += 1;
            }
        } else if (format == 2) {
            const classDef1Off = subOff + @as(usize, try s.readU16());
            const classDef2Off = subOff + @as(usize, try s.readU16());
            const class1Count = @as(usize, try s.readU16());
            const class2Count = @as(usize, try s.readU16());
            let cd1 = try ClassDef.parse(_.allocator, _.table.rawData, classDef1Off);
            defer cd1.deinit();
            let cd2 = try ClassDef.parse(_.allocator, _.table.rawData, classDef2Off);
            defer cd2.deinit();
            const c1 = @as(usize, cd1.getClass(glyphs[idx].id));
            const c2 = @as(usize, cd2.getClass(glyphs[idx + 1].id));
            if (c1 < class1Count and c2 < class2Count) {
                const entrySize = valueRecordSize(vf1) + valueRecordSize(vf2);
                s.skip((c1 * class2Count + c2) * entrySize);
                try applyValueRecord(&s, vf1, &positions[idx]);
                try applyValueRecord(&s, vf2, &positions[idx + 1]);
                return true;
            }
        }
        return false;
    }
}
