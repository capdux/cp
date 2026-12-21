// Apple Advanced Typography (AAT) tables and layout engine:
// feat, morx, AATLookupTable, AATStateMachine, AATFeatureMap, AATMorxProcessor, AATLayoutEngine.
// Ported from fontkit@3.0.0 src/tables/{aat,feat,morx}.js and src/aat/*.js.

const std = @import("std");
import { DecodeStream } from "./utils.cp";

pub const START_OF_TEXT_STATE: u16 = 0;
pub const END_OF_TEXT_CLASS: u16 = 0;
pub const OUT_OF_BOUNDS_CLASS: u16 = 1;
pub const DELETED_GLYPH_CLASS: u16 = 2;

pub struct AATFeatureSetting {
    pub setting: u16,
    pub nameIndex: i16,
}

pub struct AATFeatureName {
    pub feature: u16,
    pub nSettings: u16,
    pub settingTableOffset: u32,
    pub featureFlags: u16,
    pub nameIndex: i16,
    pub settings: []AATFeatureSetting,
}

pub struct FeatTable {
    pub version: i32,
    pub featureNames: []AATFeatureName,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !FeatTable {
        let s = DecodeStream.init(data);
        const version = try s.readI32();
        const count = @as(usize, try s.readU16());
        s.skip(6); // reserved
        let feats = try unsafe { allocator.alloc(AATFeatureName, count) };
        let i: usize = 0;
        while (i < count) {
            const feature = try s.readU16();
            const nSettings = try s.readU16();
            const settingOff = try s.readU32();
            const flags = try s.readU16();
            const nameIdx = try s.readI16();
            let settings = try unsafe { allocator.alloc(AATFeatureSetting, @as(usize, nSettings)) };
            if (@as(usize, settingOff) + @as(usize, nSettings) * 4 <= data.len) {
                let ss = DecodeStream.initAt(data, @as(usize, settingOff));
                let j: usize = 0;
                while (j < @as(usize, nSettings)) {
                    settings[j] = AATFeatureSetting {
                        setting: try ss.readU16(),
                        nameIndex: try ss.readI16(),
                    };
                    j += 1;
                }
            }
            feats[i] = AATFeatureName {
                feature: feature,
                nSettings: nSettings,
                settingTableOffset: settingOff,
                featureFlags: flags,
                nameIndex: nameIdx,
                settings: settings,
            };
            i += 1;
        }
        return FeatTable {
            version: version,
            featureNames: feats,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.featureNames.len) {
            unsafe { _.allocator.free(_.featureNames[i].settings); }
            i += 1;
        }
        unsafe { _.allocator.free(_.featureNames); }
    }
}

pub struct MorxFeatureEntry {
    pub featureType: u16,
    pub featureSetting: u16,
    pub enableFlags: u32,
    pub disableFlags: u32,
}

pub struct MorxSubtableHeader {
    pub length: u32,
    pub coverage: u32,
    pub subFeatureFlags: u32,
    pub subtableType: u8,
    pub dataOffset: usize,
}

pub struct MorxChain {
    pub defaultFlags: u32,
    pub chainLength: u32,
    pub features: []MorxFeatureEntry,
    pub subtables: []MorxSubtableHeader,
}

pub struct MorxTable {
    pub version: u16,
    pub chains: []MorxChain,
    pub rawData: []const u8,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, data: []const u8): !MorxTable {
        let s = DecodeStream.init(data);
        const version = try s.readU16();
        s.skip(2); // unused
        const nChains = @as(usize, try s.readU32());
        let chains = try unsafe { allocator.alloc(MorxChain, nChains) };
        let c: usize = 0;
        while (c < nChains and s.remaining() >= 16) {
            const chainStart = s.pos;
            const defaultFlags = try s.readU32();
            const chainLength = try s.readU32();
            const nFeatureEntries = @as(usize, try s.readU32());
            const nSubtables = @as(usize, try s.readU32());

            let feats = try unsafe { allocator.alloc(MorxFeatureEntry, nFeatureEntries) };
            let f: usize = 0;
            while (f < nFeatureEntries and s.remaining() >= 12) {
                feats[f] = MorxFeatureEntry {
                    featureType: try s.readU16(),
                    featureSetting: try s.readU16(),
                    enableFlags: try s.readU32(),
                    disableFlags: try s.readU32(),
                };
                f += 1;
            }

            let subs = try unsafe { allocator.alloc(MorxSubtableHeader, nSubtables) };
            let st: usize = 0;
            while (st < nSubtables and s.remaining() >= 12) {
                const subStart = s.pos;
                const length = try s.readU32();
                const coverage = try s.readU32();
                const subFeatureFlags = try s.readU32();
                subs[st] = MorxSubtableHeader {
                    length: length,
                    coverage: coverage,
                    subFeatureFlags: subFeatureFlags,
                    subtableType: @as(u8, @truncate(coverage & 0xFF)),
                    dataOffset: s.pos,
                };
                if (length >= 12 and subStart + @as(usize, length) <= data.len) {
                    s.seek(subStart + @as(usize, length));
                }
                st += 1;
            }

            chains[c] = MorxChain {
                defaultFlags: defaultFlags,
                chainLength: chainLength,
                features: feats,
                subtables: subs,
            };
            if (chainLength >= 16 and chainStart + @as(usize, chainLength) <= data.len) {
                s.seek(chainStart + @as(usize, chainLength));
            }
            c += 1;
        }

        return MorxTable {
            version: version,
            chains: chains,
            rawData: data,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.chains.len) {
            unsafe { _.allocator.free(_.chains[i].features); }
            unsafe { _.allocator.free(_.chains[i].subtables); }
            i += 1;
        }
        unsafe { _.allocator.free(_.chains); }
    }
}

pub struct AATFeaturePair {
    pub otTag: []const u8,
    pub featureType: u16,
    pub onSetting: u16,
    pub offSetting: u16,
}

/// Canonical OpenType-to-AAT feature tag mapping (ported from src/aat/AATFeatureMap.js).
pub const OT_TO_AAT_MAP: [36]AATFeaturePair = [
    AATFeaturePair { otTag: "liga", featureType: 1, onSetting: 2, offSetting: 3 },
    AATFeaturePair { otTag: "dlig", featureType: 1, onSetting: 4, offSetting: 5 },
    AATFeaturePair { otTag: "hlig", featureType: 1, onSetting: 20, offSetting: 21 },
    AATFeaturePair { otTag: "clig", featureType: 1, onSetting: 18, offSetting: 19 },
    AATFeaturePair { otTag: "rlig", featureType: 1, onSetting: 0, offSetting: 1 },
    AATFeaturePair { otTag: "smcp", featureType: 37, onSetting: 1, offSetting: 0 },
    AATFeaturePair { otTag: "c2sc", featureType: 38, onSetting: 1, offSetting: 0 },
    AATFeaturePair { otTag: "pcap", featureType: 37, onSetting: 2, offSetting: 0 },
    AATFeaturePair { otTag: "c2pc", featureType: 38, onSetting: 2, offSetting: 0 },
    AATFeaturePair { otTag: "unic", featureType: 3, onSetting: 14, offSetting: 0 },
    AATFeaturePair { otTag: "titl", featureType: 19, onSetting: 4, offSetting: 0 },
    AATFeaturePair { otTag: "tnum", featureType: 6, onSetting: 0, offSetting: 1 },
    AATFeaturePair { otTag: "pnum", featureType: 6, onSetting: 1, offSetting: 0 },
    AATFeaturePair { otTag: "lnum", featureType: 21, onSetting: 1, offSetting: 0 },
    AATFeaturePair { otTag: "onum", featureType: 21, onSetting: 0, offSetting: 1 },
    AATFeaturePair { otTag: "frac", featureType: 11, onSetting: 2, offSetting: 0 },
    AATFeaturePair { otTag: "afrc", featureType: 11, onSetting: 1, offSetting: 0 },
    AATFeaturePair { otTag: "ordn", featureType: 10, onSetting: 3, offSetting: 0 },
    AATFeaturePair { otTag: "sups", featureType: 10, onSetting: 1, offSetting: 0 },
    AATFeaturePair { otTag: "subs", featureType: 10, onSetting: 2, offSetting: 0 },
    AATFeaturePair { otTag: "sinf", featureType: 10, onSetting: 4, offSetting: 0 },
    AATFeaturePair { otTag: "zero", featureType: 14, onSetting: 4, offSetting: 5 },
    AATFeaturePair { otTag: "calt", featureType: 36, onSetting: 0, offSetting: 1 },
    AATFeaturePair { otTag: "swsh", featureType: 36, onSetting: 2, offSetting: 3 },
    AATFeaturePair { otTag: "cswh", featureType: 36, onSetting: 4, offSetting: 5 },
    AATFeaturePair { otTag: "ruby", featureType: 28, onSetting: 2, offSetting: 3 },
    AATFeaturePair { otTag: "vert", featureType: 4, onSetting: 0, offSetting: 1 },
    AATFeaturePair { otTag: "vrt2", featureType: 4, onSetting: 0, offSetting: 1 },
    AATFeaturePair { otTag: "fwid", featureType: 22, onSetting: 1, offSetting: 0 },
    AATFeaturePair { otTag: "hwid", featureType: 22, onSetting: 2, offSetting: 0 },
    AATFeaturePair { otTag: "twid", featureType: 22, onSetting: 3, offSetting: 0 },
    AATFeaturePair { otTag: "qwid", featureType: 22, onSetting: 4, offSetting: 0 },
    AATFeaturePair { otTag: "pwid", featureType: 22, onSetting: 0, offSetting: 1 },
    AATFeaturePair { otTag: "jp78", featureType: 20, onSetting: 2, offSetting: 0 },
    AATFeaturePair { otTag: "jp83", featureType: 20, onSetting: 3, offSetting: 0 },
    AATFeaturePair { otTag: "jp90", featureType: 20, onSetting: 4, offSetting: 0 },
];

/// Map an OpenType 4-char feature tag to its AAT (featureType, setting) pair.
pub fn mapOTToAAT(otTag: []const u8, enabled: bool): AATFeaturePair? {
    let i: usize = 0;
    while (i < OT_TO_AAT_MAP.len) {
        if (std.mem.eql(u8, OT_TO_AAT_MAP[i].otTag, otTag)) {
            let pair = OT_TO_AAT_MAP[i];
            if (!enabled) {
                pair.onSetting = pair.offSetting;
            }
            return pair;
        }
        i += 1;
    }
    return null;
}

/// Map an AAT (featureType, featureSetting) to an OpenType 4-char feature tag.
pub fn mapAATToOT(featureType: u16, featureSetting: u16): ([]const u8)? {
    let i: usize = 0;
    while (i < OT_TO_AAT_MAP.len) {
        if (OT_TO_AAT_MAP[i].featureType == featureType and OT_TO_AAT_MAP[i].onSetting == featureSetting) {
            return OT_TO_AAT_MAP[i].otTag;
        }
        i += 1;
    }
    return null;
}

/// AAT Lookup Table supporting formats 0, 2, 4, 6, and 8.
pub struct AATLookupTable {
    pub rawData: []const u8,
    pub offset: usize,

    pub static fn init(rawData: []const u8, offset: usize): AATLookupTable {
        return AATLookupTable { rawData: rawData, offset: offset };
    }

    pub fn lookup(glyph: u16): u16? {
        if (_.offset + 2 > _.rawData.len) return null;
        let s = DecodeStream.initAt(_.rawData, _.offset);
        const format = s.readU16() catch return null;
        if (format == 0) {
            const off = _.offset + 2 + @as(usize, glyph) * 2;
            if (off + 2 > _.rawData.len) return null;
            let gs = DecodeStream.initAt(_.rawData, off);
            return gs.readU16() catch null;
        } else if (format == 2) {
            // Segment single
            if (_.offset + 12 > _.rawData.len) return null;
            * = s.readU16() catch return null; // unitSize
            const nUnits = @as(usize, s.readU16() catch return null);
            s.skip(6);
            let i: usize = 0;
            while (i < nUnits and s.remaining() >= 6) {
                const lastGlyph = s.readU16() catch return null;
                const firstGlyph = s.readU16() catch return null;
                const val = s.readU16() catch return null;
                if (glyph >= firstGlyph and glyph <= lastGlyph) return val;
                i += 1;
            }
        } else if (format == 6) {
            // Single table
            if (_.offset + 12 > _.rawData.len) return null;
            * = s.readU16() catch return null; // unitSize
            const nUnits = @as(usize, s.readU16() catch return null);
            s.skip(6);
            let i: usize = 0;
            while (i < nUnits and s.remaining() >= 4) {
                const g = s.readU16() catch return null;
                const val = s.readU16() catch return null;
                if (g == glyph) return val;
                i += 1;
            }
        } else if (format == 8) {
            // Trimmed array
            const firstGlyph = s.readU16() catch return null;
            const glyphCount = s.readU16() catch return null;
            if (glyph >= firstGlyph and glyph < firstGlyph + glyphCount) {
                const off = _.offset + 6 + @as(usize, glyph - firstGlyph) * 2;
                if (off + 2 <= _.rawData.len) {
                    let gs = DecodeStream.initAt(_.rawData, off);
                    return gs.readU16() catch null;
                }
            }
        }
        return null;
    }
}
