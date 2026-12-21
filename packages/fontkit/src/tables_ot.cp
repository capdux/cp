// OpenType layout (GDEF, GSUB, GPOS, ScriptList, FeatureList, Coverage, ClassDef)
// and OpenType Font Variations (fvar, avar, gvar, HVAR, ItemVariationStore) tables.
// Ported from fontkit@3.0.0 src/tables/{opentype,GDEF,GSUB,GPOS,fvar,avar,gvar,HVAR,variations}.js.

const std = @import("std");
import { DecodeStream, tagEquals } from "./utils.cp";

pub struct CoverageRange {
    pub start: u16,
    pub end: u16,
    pub startCoverageIndex: u16,
}

/// OpenType Coverage table (format 1 glyph array or format 2 glyph ranges).
pub struct Coverage {
    pub format: u16,
    pub glyphs: []u16,
    pub ranges: []CoverageRange,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8, offset: usize): !Coverage {
        let s = DecodeStream.initAt(data, offset);
        const format = try s.readU16();
        if (format == 1) {
            const count = @as(usize, try s.readU16());
            let glyphs = try unsafe { allocator.alloc(u16, count) };
            errdefer { unsafe { allocator.free(glyphs); } }
            let i: usize = 0;
            while (i < count) {
                glyphs[i] = try s.readU16();
                i += 1;
            }
            return Coverage {
                format: format,
                glyphs: glyphs,
                ranges: try unsafe { allocator.alloc(CoverageRange, 0) },
                allocator: allocator,
            };
        } else if (format == 2) {
            const count = @as(usize, try s.readU16());
            let ranges = try unsafe { allocator.alloc(CoverageRange, count) };
            errdefer { unsafe { allocator.free(ranges); } }
            let i: usize = 0;
            while (i < count) {
                ranges[i] = CoverageRange {
                    start: try s.readU16(),
                    end: try s.readU16(),
                    startCoverageIndex: try s.readU16(),
                };
                i += 1;
            }
            return Coverage {
                format: format,
                glyphs: try unsafe { allocator.alloc(u16, 0) },
                ranges: ranges,
                allocator: allocator,
            };
        }
        return Coverage {
            format: format,
            glyphs: try unsafe { allocator.alloc(u16, 0) },
            ranges: try unsafe { allocator.alloc(CoverageRange, 0) },
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.glyphs); }
        unsafe { _.allocator.free(_.ranges); }
    }

    /// Return coverage index for `gid`, or -1 if not covered.
    pub fn getIndex(gid: u16): i32 {
        if (_.format == 1) {
            let lo: i32 = 0;
            let hi: i32 = @as(i32, @intCast(_.glyphs.len)) - 1;
            while (lo <= hi) {
                const mid = @as(usize, @intCast((lo + hi) >> 1));
                const g = _.glyphs[mid];
                if (g < gid) {
                    lo = @as(i32, @intCast(mid)) + 1;
                } else if (g > gid) {
                    hi = @as(i32, @intCast(mid)) - 1;
                } else {
                    return @as(i32, @intCast(mid));
                }
            }
        } else if (_.format == 2) {
            let lo: i32 = 0;
            let hi: i32 = @as(i32, @intCast(_.ranges.len)) - 1;
            while (lo <= hi) {
                const mid = @as(usize, @intCast((lo + hi) >> 1));
                const r = _.ranges[mid];
                if (gid < r.start) {
                    hi = @as(i32, @intCast(mid)) - 1;
                } else if (gid > r.end) {
                    lo = @as(i32, @intCast(mid)) + 1;
                } else {
                    return @as(i32, r.startCoverageIndex) + @as(i32, gid - r.start);
                }
            }
        }
        return -1;
    }
}

pub struct ClassRange {
    pub start: u16,
    pub end: u16,
    pub classVal: u16,
}

/// OpenType ClassDef table (format 1 array or format 2 ranges).
pub struct ClassDef {
    pub format: u16,
    pub startGlyph: u16,
    pub classValues: []u16,
    pub ranges: []ClassRange,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8, offset: usize): !ClassDef {
        let s = DecodeStream.initAt(data, offset);
        const format = try s.readU16();
        if (format == 1) {
            const startGlyph = try s.readU16();
            const count = @as(usize, try s.readU16());
            let vals = try unsafe { allocator.alloc(u16, count) };
            errdefer { unsafe { allocator.free(vals); } }
            let i: usize = 0;
            while (i < count) {
                vals[i] = try s.readU16();
                i += 1;
            }
            return ClassDef {
                format: format,
                startGlyph: startGlyph,
                classValues: vals,
                ranges: try unsafe { allocator.alloc(ClassRange, 0) },
                allocator: allocator,
            };
        } else if (format == 2) {
            const count = @as(usize, try s.readU16());
            let ranges = try unsafe { allocator.alloc(ClassRange, count) };
            errdefer { unsafe { allocator.free(ranges); } }
            let i: usize = 0;
            while (i < count) {
                ranges[i] = ClassRange {
                    start: try s.readU16(),
                    end: try s.readU16(),
                    classVal: try s.readU16(),
                };
                i += 1;
            }
            return ClassDef {
                format: format,
                startGlyph: 0,
                classValues: try unsafe { allocator.alloc(u16, 0) },
                ranges: ranges,
                allocator: allocator,
            };
        }
        return ClassDef {
            format: format,
            startGlyph: 0,
            classValues: try unsafe { allocator.alloc(u16, 0) },
            ranges: try unsafe { allocator.alloc(ClassRange, 0) },
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.classValues); }
        unsafe { _.allocator.free(_.ranges); }
    }

    pub fn getClass(gid: u16): u16 {
        if (_.format == 1) {
            if (gid >= _.startGlyph) {
                const idx = @as(usize, gid - _.startGlyph);
                if (idx < _.classValues.len) return _.classValues[idx];
            }
            return 0;
        }
        if (_.format == 2) {
            let lo: i32 = 0;
            let hi: i32 = @as(i32, @intCast(_.ranges.len)) - 1;
            while (lo <= hi) {
                const mid = @as(usize, @intCast((lo + hi) >> 1));
                const r = _.ranges[mid];
                if (gid < r.start) {
                    hi = @as(i32, @intCast(mid)) - 1;
                } else if (gid > r.end) {
                    lo = @as(i32, @intCast(mid)) + 1;
                } else {
                    return r.classVal;
                }
            }
        }
        return 0;
    }
}

pub struct GDEFTable {
    pub majorVersion: u16,
    pub minorVersion: u16,
    pub glyphClassDef: ClassDef?,
    pub markAttachClassDef: ClassDef?,
    pub rawData: []const u8,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !GDEFTable {
        let s = DecodeStream.init(data);
        const major = try s.readU16();
        const minor = try s.readU16();
        const glyphClassOff = try s.readU16();
        * = try s.readU16(); // attachListOffset
        * = try s.readU16(); // ligCaretListOffset
        const markAttachOff = try s.readU16();

        let gcd: ClassDef? = null;
        if (glyphClassOff != 0 and @as(usize, glyphClassOff) < data.len) {
            gcd = try ClassDef.parse(allocator, data, @as(usize, glyphClassOff));
        }
        let macd: ClassDef? = null;
        if (markAttachOff != 0 and @as(usize, markAttachOff) < data.len) {
            macd = try ClassDef.parse(allocator, data, @as(usize, markAttachOff));
        }
        return GDEFTable {
            majorVersion: major,
            minorVersion: minor,
            glyphClassDef: gcd,
            markAttachClassDef: macd,
            rawData: data,
        };
    }

    pub fn deinit(*_) {
        if (_.glyphClassDef != null) _.glyphClassDef.?.deinit();
        if (_.markAttachClassDef != null) _.markAttachClassDef.?.deinit();
    }

    /// 1 = Base, 2 = Ligature, 3 = Mark, 4 = Component
    pub fn getGlyphClass(gid: u16): u16 {
        if (gcd := _.glyphClassDef) return gcd.getClass(gid);
        return 0;
    }

    pub fn getMarkAttachClass(gid: u16): u16 {
        if (macd := _.markAttachClassDef) return macd.getClass(gid);
        return 0;
    }
}

pub struct LangSysRecord {
    pub tag: [4]u8,
    pub reqFeatureIndex: u16,
    pub featureIndices: []u16,
}

pub struct ScriptRecord {
    pub tag: [4]u8,
    pub defaultLangSys: LangSysRecord?,
    pub langSysRecords: []LangSysRecord,
}

pub struct FeatureRecord {
    pub tag: [4]u8,
    pub lookupListIndices: []u16,
}

pub struct LookupHeader {
    pub lookupType: u16,
    pub flags: u16,
    pub subtableOffsets: []usize,
    pub markFilteringSet: u16,
}

/// Shared OpenType Layout Table representation for both GSUB and GPOS.
pub struct OTLayoutTable {
    pub majorVersion: u16,
    pub minorVersion: u16,
    pub scripts: []ScriptRecord,
    pub features: []FeatureRecord,
    pub lookups: []LookupHeader,
    pub rawData: []const u8,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !OTLayoutTable {
        let s = DecodeStream.init(data);
        const major = try s.readU16();
        const minor = try s.readU16();
        const scriptListOff = @as(usize, try s.readU16());
        const featureListOff = @as(usize, try s.readU16());
        const lookupListOff = @as(usize, try s.readU16());

        const scripts = try parseScriptList(allocator, data, scriptListOff);
        const features = try parseFeatureList(allocator, data, featureListOff);
        const lookups = try parseLookupList(allocator, data, lookupListOff);

        return OTLayoutTable {
            majorVersion: major,
            minorVersion: minor,
            scripts: scripts,
            features: features,
            lookups: lookups,
            rawData: data,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.scripts.len) {
            if (dl := _.scripts[i].defaultLangSys) unsafe { _.allocator.free(dl.featureIndices); }
            let j: usize = 0;
            while (j < _.scripts[i].langSysRecords.len) {
                unsafe { _.allocator.free(_.scripts[i].langSysRecords[j].featureIndices); }
                j += 1;
            }
            unsafe { _.allocator.free(_.scripts[i].langSysRecords); }
            i += 1;
        }
        unsafe { _.allocator.free(_.scripts); }

        let f: usize = 0;
        while (f < _.features.len) {
            unsafe { _.allocator.free(_.features[f].lookupListIndices); }
            f += 1;
        }
        unsafe { _.allocator.free(_.features); }

        let l: usize = 0;
        while (l < _.lookups.len) {
            unsafe { _.allocator.free(_.lookups[l].subtableOffsets); }
            l += 1;
        }
        unsafe { _.allocator.free(_.lookups); }
    }

    pub fn findScript(tag: []const u8): ScriptRecord? {
        let i: usize = 0;
        while (i < _.scripts.len) {
            if (tagEquals(_.scripts[i].tag, tag)) return _.scripts[i];
            i += 1;
        }
        return null;
    }
}

fn parseLangSys(allocator: std.mem.Allocator, data: []const u8, offset: usize, tag: [4]u8): !LangSysRecord {
    let s = DecodeStream.initAt(data, offset);
    * = try s.readU16(); // lookupOrder (reserved)
    const reqFeat = try s.readU16();
    const count = @as(usize, try s.readU16());
    let indices = try unsafe { allocator.alloc(u16, count) };
    let i: usize = 0;
    while (i < count) {
        indices[i] = try s.readU16();
        i += 1;
    }
    return LangSysRecord {
        tag: tag,
        reqFeatureIndex: reqFeat,
        featureIndices: indices,
    };
}

fn parseScriptList(allocator: std.mem.Allocator, data: []const u8, offset: usize): ![]ScriptRecord {
    if (offset == 0 or offset + 2 > data.len) return try unsafe { allocator.alloc(ScriptRecord, 0) };
    let s = DecodeStream.initAt(data, offset);
    const count = @as(usize, try s.readU16());
    let scripts = try unsafe { allocator.alloc(ScriptRecord, count) };
    let i: usize = 0;
    while (i < count) {
        const tag = try s.readTag();
        const relOff = @as(usize, try s.readU16());
        const absOff = offset + relOff;
        let defLang: LangSysRecord? = null;
        let langList = try unsafe { allocator.alloc(LangSysRecord, 0) };
        if (absOff + 4 <= data.len) {
            let ss = DecodeStream.initAt(data, absOff);
            const defOff = @as(usize, try ss.readU16());
            const langCount = @as(usize, try ss.readU16());
            if (defOff != 0 and absOff + defOff < data.len) {
                defLang = try parseLangSys(allocator, data, absOff + defOff, ['d', 'f', 'l', 't']);
            }
            if (langCount > 0) {
                unsafe { allocator.free(langList); }
                langList = try unsafe { allocator.alloc(LangSysRecord, langCount) };
                let j: usize = 0;
                while (j < langCount) {
                    const lTag = try ss.readTag();
                    const lOff = @as(usize, try ss.readU16());
                    langList[j] = try parseLangSys(allocator, data, absOff + lOff, lTag);
                    j += 1;
                }
            }
        }
        scripts[i] = ScriptRecord {
            tag: tag,
            defaultLangSys: defLang,
            langSysRecords: langList,
        };
        i += 1;
    }
    return scripts;
}

fn parseFeatureList(allocator: std.mem.Allocator, data: []const u8, offset: usize): ![]FeatureRecord {
    if (offset == 0 or offset + 2 > data.len) return try unsafe { allocator.alloc(FeatureRecord, 0) };
    let s = DecodeStream.initAt(data, offset);
    const count = @as(usize, try s.readU16());
    let feats = try unsafe { allocator.alloc(FeatureRecord, count) };
    let i: usize = 0;
    while (i < count) {
        const tag = try s.readTag();
        const relOff = @as(usize, try s.readU16());
        const absOff = offset + relOff;
        let indices = try unsafe { allocator.alloc(u16, 0) };
        if (absOff + 4 <= data.len) {
            let fs = DecodeStream.initAt(data, absOff);
            * = try fs.readU16(); // featureParamsOffset
            const lCount = @as(usize, try fs.readU16());
            unsafe { allocator.free(indices); }
            indices = try unsafe { allocator.alloc(u16, lCount) };
            let j: usize = 0;
            while (j < lCount) {
                indices[j] = try fs.readU16();
                j += 1;
            }
        }
        feats[i] = FeatureRecord {
            tag: tag,
            lookupListIndices: indices,
        };
        i += 1;
    }
    return feats;
}

fn parseLookupList(allocator: std.mem.Allocator, data: []const u8, offset: usize): ![]LookupHeader {
    if (offset == 0 or offset + 2 > data.len) return try unsafe { allocator.alloc(LookupHeader, 0) };
    let s = DecodeStream.initAt(data, offset);
    const count = @as(usize, try s.readU16());
    let lookups = try unsafe { allocator.alloc(LookupHeader, count) };
    let i: usize = 0;
    while (i < count) {
        const relOff = @as(usize, try s.readU16());
        const absOff = offset + relOff;
        let subOffs = try unsafe { allocator.alloc(usize, 0) };
        let lType: u16 = 0;
        let lFlags: u16 = 0;
        let markFilter: u16 = 0;
        if (absOff + 6 <= data.len) {
            let ls = DecodeStream.initAt(data, absOff);
            lType = try ls.readU16();
            lFlags = try ls.readU16();
            const subCount = @as(usize, try ls.readU16());
            unsafe { allocator.free(subOffs); }
            subOffs = try unsafe { allocator.alloc(usize, subCount) };
            let j: usize = 0;
            while (j < subCount) {
                subOffs[j] = absOff + @as(usize, try ls.readU16());
                j += 1;
            }
            if ((lFlags & 0x0010) != 0 and ls.remaining() >= 2) {
                markFilter = try ls.readU16();
            }
        }
        lookups[i] = LookupHeader {
            lookupType: lType,
            flags: lFlags,
            subtableOffsets: subOffs,
            markFilteringSet: markFilter,
        };
        i += 1;
    }
    return lookups;
}

// ============================================================================
// OpenType Font Variations: fvar, avar, gvar, HVAR
// ============================================================================

pub struct VariationAxis {
    pub axisTag: [4]u8,
    pub minValue: f64,
    pub defaultValue: f64,
    pub maxValue: f64,
    pub flags: u16,
    pub nameID: u16,
}

pub struct VariationInstance {
    pub nameID: u16,
    pub flags: u16,
    pub coord: []f64,
    pub postscriptNameID: u16,
}

pub struct FvarTable {
    pub majorVersion: u16,
    pub minorVersion: u16,
    pub axes: []VariationAxis,
    pub instances: []VariationInstance,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !FvarTable {
        let s = DecodeStream.init(data);
        const major = try s.readU16();
        const minor = try s.readU16();
        const axesArrayOff = @as(usize, try s.readU16());
        s.skip(2); // reserved
        const axisCount = @as(usize, try s.readU16());
        const axisSize = @as(usize, try s.readU16());
        const instanceCount = @as(usize, try s.readU16());
        const instanceSize = @as(usize, try s.readU16());

        let axes = try unsafe { allocator.alloc(VariationAxis, axisCount) };
        errdefer { unsafe { allocator.free(axes); } }
        s.seek(axesArrayOff);
        let i: usize = 0;
        while (i < axisCount) {
            const startPos = s.pos;
            axes[i] = VariationAxis {
                axisTag: try s.readTag(),
                minValue: try s.readFixed1616(),
                defaultValue: try s.readFixed1616(),
                maxValue: try s.readFixed1616(),
                flags: try s.readU16(),
                nameID: try s.readU16(),
            };
            if (axisSize > 20) s.seek(startPos + axisSize);
            i += 1;
        }

        let instances = try unsafe { allocator.alloc(VariationInstance, instanceCount) };
        let j: usize = 0;
        while (j < instanceCount) {
            const startPos = s.pos;
            const nameID = try s.readU16();
            const flags = try s.readU16();
            let coords = try unsafe { allocator.alloc(f64, axisCount) };
            let k: usize = 0;
            while (k < axisCount) {
                coords[k] = try s.readFixed1616();
                k += 1;
            }
            let psNameID: u16 = 0;
            if (instanceSize >= 4 + axisCount * 4 + 2 and s.remaining() >= 2) {
                psNameID = try s.readU16();
            }
            instances[j] = VariationInstance {
                nameID: nameID,
                flags: flags,
                coord: coords,
                postscriptNameID: psNameID,
            };
            if (startPos + instanceSize <= data.len) s.seek(startPos + instanceSize);
            j += 1;
        }

        return FvarTable {
            majorVersion: major,
            minorVersion: minor,
            axes: axes,
            instances: instances,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.axes); }
        let i: usize = 0;
        while (i < _.instances.len) {
            unsafe { _.allocator.free(_.instances[i].coord); }
            i += 1;
        }
        unsafe { _.allocator.free(_.instances); }
    }
}

pub struct AxisValueMap {
    pub fromCoordinate: f64,
    pub toCoordinate: f64,
}

pub struct SegmentMap {
    pub maps: []AxisValueMap,
}

pub struct AvarTable {
    pub majorVersion: u16,
    pub minorVersion: u16,
    pub segments: []SegmentMap,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !AvarTable {
        let s = DecodeStream.init(data);
        const major = try s.readU16();
        const minor = try s.readU16();
        s.skip(2); // reserved
        const axisCount = @as(usize, try s.readU16());
        let segments = try unsafe { allocator.alloc(SegmentMap, axisCount) };
        let i: usize = 0;
        while (i < axisCount) {
            const pairCount = @as(usize, try s.readU16());
            let maps = try unsafe { allocator.alloc(AxisValueMap, pairCount) };
            let j: usize = 0;
            while (j < pairCount) {
                maps[j] = AxisValueMap {
                    fromCoordinate: try s.readF2Dot14(),
                    toCoordinate: try s.readF2Dot14(),
                };
                j += 1;
            }
            segments[i] = SegmentMap { maps: maps };
            i += 1;
        }
        return AvarTable {
            majorVersion: major,
            minorVersion: minor,
            segments: segments,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.segments.len) {
            unsafe { _.allocator.free(_.segments[i].maps); }
            i += 1;
        }
        unsafe { _.allocator.free(_.segments); }
    }

    /// Piecewise-linear mapping of a normalized coordinate through axis `axisIdx`.
    pub fn mapCoordinate(axisIdx: usize, value: f64): f64 {
        if (axisIdx >= _.segments.len) return value;
        const maps = _.segments[axisIdx].maps;
        if (maps.len == 0) return value;
        let i: usize = 0;
        while (i < maps.len) {
            if (value < maps[i].fromCoordinate) {
                if (i == 0) return maps[0].toCoordinate;
                const prev = maps[i - 1];
                const curr = maps[i];
                const denom = curr.fromCoordinate - prev.fromCoordinate;
                if (@abs(denom) < 1e-12) return prev.toCoordinate;
                return prev.toCoordinate +
                    ((value - prev.fromCoordinate) * (curr.toCoordinate - prev.toCoordinate)) / denom;
            }
            i += 1;
        }
        return maps[maps.len - 1].toCoordinate;
    }
}

pub struct GvarTable {
    pub version: u32,
    pub axisCount: u16,
    pub globalCoordCount: u16,
    pub globalCoordsOffset: u32,
    pub glyphCount: u16,
    pub flags: u16,
    pub offsetToData: u32,
    pub offsets: []u32,
    pub rawData: []const u8,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !GvarTable {
        let s = DecodeStream.init(data);
        const version = try s.readU32();
        const axisCount = try s.readU16();
        const globalCoordCount = try s.readU16();
        const globalCoordsOffset = try s.readU32();
        const glyphCount = try s.readU16();
        const flags = try s.readU16();
        const offsetToData = try s.readU32();

        const count = @as(usize, glyphCount) + 1;
        let offsets = try unsafe { allocator.alloc(u32, count) };
        let i: usize = 0;
        while (i < count) {
            if ((flags & 1) == 0) {
                offsets[i] = @as(u32, try s.readU16()) * 2;
            } else {
                offsets[i] = try s.readU32();
            }
            i += 1;
        }
        return GvarTable {
            version: version,
            axisCount: axisCount,
            globalCoordCount: globalCoordCount,
            globalCoordsOffset: globalCoordsOffset,
            glyphCount: glyphCount,
            flags: flags,
            offsetToData: offsetToData,
            offsets: offsets,
            rawData: data,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.offsets); }
    }
}

pub struct HvarTable {
    pub majorVersion: u16,
    pub minorVersion: u16,
    pub itemVariationStoreOffset: u32,
    pub advanceWidthMappingOffset: u32,
    pub lsbMappingOffset: u32,
    pub rsbMappingOffset: u32,
    pub rawData: []const u8,

    pub static fn parse(data: []const u8): !HvarTable {
        let s = DecodeStream.init(data);
        return HvarTable {
            majorVersion: try s.readU16(),
            minorVersion: try s.readU16(),
            itemVariationStoreOffset: try s.readU32(),
            advanceWidthMappingOffset: try s.readU32(),
            lsbMappingOffset: try s.readU32(),
            rsbMappingOffset: try s.readU32(),
            rawData: data,
        };
    }
}
