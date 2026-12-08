// CmapProcessor (formats 0, 4, 6, 10, 12, 13, 14 UVS) and KernProcessor.
// Ported from fontkit@3.0.0 src/CmapProcessor.js and src/layout/KernProcessor.js.

const std = @import("std");
import { DecodeStream } from "./utils.cp";
import { CmapTable, CmapSubtableHeader, KernTable } from "./tables_core.cp";

pub struct CmapProcessor {
    pub cmap: *const CmapTable,
    pub selectedSubtable: CmapSubtableHeader?,
    pub uvsSubtable: CmapSubtableHeader?,

    pub static fn init(cmap: *const CmapTable): CmapProcessor {
        let best: CmapSubtableHeader? = null;
        let uvs: CmapSubtableHeader? = null;

        // Prefer Unicode full repertoire (format 12), then BMP (format 4), then Mac/other
        let i: usize = 0;
        while (i < cmap.subtables.len) {
            const sub = cmap.subtables[i];
            if (sub.platformID == 0 and sub.encodingID == 5 and sub.format == 14) {
                uvs = sub;
            }
            if ((sub.platformID == 3 and sub.encodingID == 10) or (sub.platformID == 0 and sub.encodingID == 4)) {
                if (sub.format == 12 or sub.format == 13) {
                    best = sub;
                }
            }
            i += 1;
        }
        if (best == null) {
            i = 0;
            while (i < cmap.subtables.len) {
                const sub = cmap.subtables[i];
                if ((sub.platformID == 3 and sub.encodingID == 1) or
                    (sub.platformID == 0 and sub.encodingID == 3) or
                    (sub.platformID == 3 and sub.encodingID == 0))
                {
                    best = sub;
                    break;
                }
                i += 1;
            }
        }
        if (best == null and cmap.subtables.len > 0) {
            best = cmap.subtables[0];
        }

        return CmapProcessor {
            cmap: cmap,
            selectedSubtable: best,
            uvsSubtable: uvs,
        };
    }

    /// Look up the glyph ID for a Unicode code point. Returns 0 (.notdef) if unmapped.
    pub fn lookup(codePoint: u32, variationSelector: u32): u16 {
        if (variationSelector != 0) {
            if (uvs := _.uvsSubtable) {
                if (gid := _.lookupFormat14(@as(usize, uvs.offset), codePoint, variationSelector)) {
                    return gid;
                }
            }
        }
        const sub = _.selectedSubtable orelse return 0;
        const off = @as(usize, sub.offset);
        if (sub.format == 0) return _.lookupFormat0(off, codePoint);
        if (sub.format == 4) return _.lookupFormat4(off, codePoint);
        if (sub.format == 6) return _.lookupFormat6(off, codePoint);
        if (sub.format == 10) return _.lookupFormat10(off, codePoint);
        if (sub.format == 12) return _.lookupFormat12(off, codePoint, false);
        if (sub.format == 13) return _.lookupFormat12(off, codePoint, true);
        return 0;
    }

    fn lookupFormat0(offset: usize, codePoint: u32): u16 {
        if (codePoint >= 256) return 0;
        const idx = offset + 6 + @as(usize, codePoint);
        if (idx >= _.cmap.rawData.len) return 0;
        return @as(u16, _.cmap.rawData[idx]);
    }

    fn lookupFormat4(offset: usize, codePoint: u32): u16 {
        if (codePoint > 0xFFFF or offset + 14 > _.cmap.rawData.len) return 0;
        const cp16 = @as(u16, @intCast(codePoint));
        let s = DecodeStream.initAt(_.cmap.rawData, offset + 6);
        const segCountX2 = @as(usize, s.readU16() catch return 0);
        const segCount = segCountX2 >> 1;
        const endCodesOff = offset + 14;
        const startCodesOff = endCodesOff + segCountX2 + 2;
        const idDeltaOff = startCodesOff + segCountX2;
        const idRangeOff = idDeltaOff + segCountX2;
        if (idRangeOff + segCountX2 > _.cmap.rawData.len) return 0;

        let lo: i32 = 0;
        let hi: i32 = @as(i32, @intCast(segCount)) - 1;
        while (lo <= hi) {
            const mid = @as(usize, @intCast((lo + hi) >> 1));
            let es = DecodeStream.initAt(_.cmap.rawData, endCodesOff + mid * 2);
            const endCode = es.readU16() catch return 0;
            let ss = DecodeStream.initAt(_.cmap.rawData, startCodesOff + mid * 2);
            const startCode = ss.readU16() catch return 0;
            if (cp16 > endCode) {
                lo = @as(i32, @intCast(mid)) + 1;
            } else if (cp16 < startCode) {
                hi = @as(i32, @intCast(mid)) - 1;
            } else {
                let ds = DecodeStream.initAt(_.cmap.rawData, idDeltaOff + mid * 2);
                const idDelta = ds.readI16() catch return 0;
                const rangeEntryPos = idRangeOff + mid * 2;
                let rs = DecodeStream.initAt(_.cmap.rawData, rangeEntryPos);
                const rangeOffset = rs.readU16() catch return 0;
                if (rangeOffset == 0) {
                    const sum = @as(i32, cp16) + @as(i32, idDelta);
                    return @as(u16, @intCast(sum & 0xFFFF));
                }
                const glyphAddr = rangeEntryPos + @as(usize, rangeOffset) + @as(usize, cp16 - startCode) * 2;
                if (glyphAddr + 2 > _.cmap.rawData.len) return 0;
                let gs = DecodeStream.initAt(_.cmap.rawData, glyphAddr);
                const gid = gs.readU16() catch return 0;
                if (gid == 0) return 0;
                const sum = @as(i32, gid) + @as(i32, idDelta);
                return @as(u16, @intCast(sum & 0xFFFF));
            }
        }
        return 0;
    }

    fn lookupFormat6(offset: usize, codePoint: u32): u16 {
        if (offset + 10 > _.cmap.rawData.len) return 0;
        let s = DecodeStream.initAt(_.cmap.rawData, offset + 6);
        const firstCode = @as(u32, s.readU16() catch return 0);
        const entryCount = @as(u32, s.readU16() catch return 0);
        if (codePoint < firstCode or codePoint >= firstCode + entryCount) return 0;
        const pos = offset + 10 + @as(usize, codePoint - firstCode) * 2;
        if (pos + 2 > _.cmap.rawData.len) return 0;
        let gs = DecodeStream.initAt(_.cmap.rawData, pos);
        return gs.readU16() catch 0;
    }

    fn lookupFormat10(offset: usize, codePoint: u32): u16 {
        if (offset + 20 > _.cmap.rawData.len) return 0;
        let s = DecodeStream.initAt(_.cmap.rawData, offset + 12);
        const startCharCode = s.readU32() catch return 0;
        const numChars = s.readU32() catch return 0;
        if (codePoint < startCharCode or codePoint >= startCharCode + numChars) return 0;
        const pos = offset + 20 + @as(usize, codePoint - startCharCode) * 2;
        if (pos + 2 > _.cmap.rawData.len) return 0;
        let gs = DecodeStream.initAt(_.cmap.rawData, pos);
        return gs.readU16() catch 0;
    }

    fn lookupFormat12(offset: usize, codePoint: u32, isFormat13: bool): u16 {
        if (offset + 16 > _.cmap.rawData.len) return 0;
        let s = DecodeStream.initAt(_.cmap.rawData, offset + 12);
        const nGroups = @as(usize, s.readU32() catch return 0);
        const groupsOff = offset + 16;
        if (groupsOff + nGroups * 12 > _.cmap.rawData.len) return 0;

        let lo: i32 = 0;
        let hi: i32 = @as(i32, @intCast(nGroups)) - 1;
        while (lo <= hi) {
            const mid = @as(usize, @intCast((lo + hi) >> 1));
            let gs = DecodeStream.initAt(_.cmap.rawData, groupsOff + mid * 12);
            const startChar = gs.readU32() catch return 0;
            const endChar = gs.readU32() catch return 0;
            const startGlyph = gs.readU32() catch return 0;
            if (codePoint < startChar) {
                hi = @as(i32, @intCast(mid)) - 1;
            } else if (codePoint > endChar) {
                lo = @as(i32, @intCast(mid)) + 1;
            } else {
                if (isFormat13) return @as(u16, @truncate(startGlyph));
                return @as(u16, @truncate(startGlyph + (codePoint - startChar)));
            }
        }
        return 0;
    }

    fn lookupFormat14(offset: usize, codePoint: u32, variationSelector: u32): u16? {
        if (offset + 10 > _.cmap.rawData.len) return null;
        let s = DecodeStream.initAt(_.cmap.rawData, offset + 6);
        const numVarRecords = @as(usize, s.readU32() catch return null);
        let i: usize = 0;
        while (i < numVarRecords and s.remaining() >= 11) {
            const varSel = s.readU24() catch return null;
            * = s.readU32() catch return null; // defaultUVSOffset
            const nonDefaultOff = s.readU32() catch return null;
            if (varSel == variationSelector and nonDefaultOff != 0) {
                const absOff = offset + @as(usize, nonDefaultOff);
                if (absOff + 4 <= _.cmap.rawData.len) {
                    let ns = DecodeStream.initAt(_.cmap.rawData, absOff);
                    const numMappings = @as(usize, ns.readU32() catch return null);
                    let j: usize = 0;
                    while (j < numMappings and ns.remaining() >= 5) {
                        const uv = ns.readU24() catch return null;
                        const gid = ns.readU16() catch return null;
                        if (uv == codePoint) return gid;
                        j += 1;
                    }
                }
                return null;
            }
            i += 1;
        }
        return null;
    }

    /// Collect all supported Unicode code points from the selected cmap subtable.
    pub fn getCharacterSet(allocator: std.mem.Allocator): ![]u32 {
        let out = std.ArrayListUnmanaged(u32).empty;
        errdefer out.deinit(allocator);
        const sub = _.selectedSubtable orelse return try out.toOwnedSlice(allocator);
        const off = @as(usize, sub.offset);
        if (sub.format == 0) {
            let c: u32 = 0;
            while (c < 256) {
                if (_.lookupFormat0(off, c) != 0) try out.append(allocator, c);
                c += 1;
            }
        } else if (sub.format == 4 and off + 14 <= _.cmap.rawData.len) {
            let s = DecodeStream.initAt(_.cmap.rawData, off + 6);
            const segCountX2 = @as(usize, try s.readU16());
            const segCount = segCountX2 >> 1;
            const endCodesOff = off + 14;
            const startCodesOff = endCodesOff + segCountX2 + 2;
            let i: usize = 0;
            while (i < segCount) {
                let es = DecodeStream.initAt(_.cmap.rawData, endCodesOff + i * 2);
                const endCode = try es.readU16();
                let ss = DecodeStream.initAt(_.cmap.rawData, startCodesOff + i * 2);
                const startCode = try ss.readU16();
                if (startCode == 0xFFFF and endCode == 0xFFFF) break;
                let cp: u32 = @as(u32, startCode);
                while (cp <= @as(u32, endCode)) {
                    try out.append(allocator, cp);
                    cp += 1;
                }
                i += 1;
            }
        } else if ((sub.format == 12 or sub.format == 13) and off + 16 <= _.cmap.rawData.len) {
            let s = DecodeStream.initAt(_.cmap.rawData, off + 12);
            const nGroups = @as(usize, try s.readU32());
            let i: usize = 0;
            while (i < nGroups and s.remaining() >= 12) {
                const startChar = try s.readU32();
                const endChar = try s.readU32();
                * = try s.readU32();
                let cp = startChar;
                while (cp <= endChar) {
                    try out.append(allocator, cp);
                    cp += 1;
                }
                i += 1;
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

/// Legacy `kern` table processor (supports format 0 binary search across subtables).
pub struct KernProcessor {
    pub kern: *const KernTable,

    pub static fn init(kern: *const KernTable): KernProcessor {
        return KernProcessor { kern: kern };
    }

    pub fn getKerning(left: u16, right: u16): i32 {
        let total: i32 = 0;
        let i: usize = 0;
        while (i < _.kern.subtables.len) {
            const sub = _.kern.subtables[i];
            if (!sub.horizontal or sub.crossStream) {
                i += 1;
                continue;
            }
            if (sub.format == 0 and sub.pairs.len > 0) {
                const key: u32 = (@as(u32, left) << 16) | @as(u32, right);
                let lo: i32 = 0;
                let hi: i32 = @as(i32, @intCast(sub.pairs.len)) - 1;
                while (lo <= hi) {
                    const mid = @as(usize, @intCast((lo + hi) >> 1));
                    const p = sub.pairs[mid];
                    const pKey: u32 = (@as(u32, p.left) << 16) | @as(u32, p.right);
                    if (key < pKey) {
                        hi = @as(i32, @intCast(mid)) - 1;
                    } else if (key > pKey) {
                        lo = @as(i32, @intCast(mid)) + 1;
                    } else {
                        if (sub.override) {
                            total = @as(i32, p.value);
                        } else {
                            total += @as(i32, p.value);
                        }
                        break;
                    }
                }
            }
            i += 1;
        }
        return total;
    }
}
