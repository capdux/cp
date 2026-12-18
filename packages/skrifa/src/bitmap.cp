// Bitmap strikes (`sbix`, `CBLC`/`CBDT`, `EBLC`/`EBDT`).
//
// Ported from `skrifa::bitmap` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    GlyphId,
    GlyphId16,
} from "../../font-types/src/index.cp";
import {
    FontRef,
    Sbix,
    SbixStrike,
    SbixGlyph,
    GraphicType,
    Cblc,
    Cbdt,
    Eblc,
    Ebdt,
    BitmapSize,
    BitmapLocation,
    BitmapData as ReadBitmapData,
    BitmapContentKind,
} from "../../read-fonts/src/index.cp";

// ============================================================================
// BitmapFormat / Origin / Placement
// ============================================================================

/// The bitmap table format backing a `BitmapStrikes` collection.
pub enum BitmapFormat: u8 {
    /// Apple `sbix` table (typically PNG/JPEG/TIFF).
    sbix,
    /// OpenType Color Bitmap (`CBLC` + `CBDT`, typically PNG/BGRA).
    cbdt,
    /// OpenType Embedded Bitmap (`EBLC` + `EBDT`, monochrome/grayscale).
    ebdt,
}

/// Origin convention for bitmap glyph placement offsets.
pub enum Origin: u8 {
    /// Top-left corner of the bitmap (`CBDT` / `EBDT`).
    topLeft,
    /// Bottom-left corner of the bitmap (`sbix`).
    bottomLeft,
}

/// Format of the raw pixel payload inside a `BitmapGlyph`.
pub enum BitmapDataKind: u8 {
    /// PNG-encoded image bytes.
    png,
    /// JPEG-encoded image bytes.
    jpeg,
    /// TIFF-encoded image bytes.
    tiff,
    /// Uncompressed bit-packed or byte-packed raster data (`EBDT`/`CBDT`).
    rawRaster,
    /// Raw unknown / vendor-specific payload.
    other,
}

/// Payload descriptor for a decoded `BitmapGlyph`.
pub struct BitmapData {
    kind: BitmapDataKind,
    bytes: []const u8,
    bitDepth: u8,
    width: u32,
    height: u32,
    isAligned: bool,

    /// Returns the raw payload bytes.
    pub fn data(): []const u8 {
        return _.bytes;
    }

    /// Returns true if the payload is PNG-encoded.
    pub fn isPng(): bool {
        return _.kind == .png;
    }
}

// ============================================================================
// BitmapGlyph
// ============================================================================

/// A single bitmap glyph extracted from a `BitmapStrike`.
pub struct BitmapGlyph {
    dataVal: BitmapData,
    bearingX: f32,
    bearingY: f32,
    innerBearingX: f32,
    innerBearingY: f32,
    ppemX: f32,
    ppemY: f32,
    advance: f32?,
    placementOrigin: Origin,

    /// Returns the bitmap payload data.
    pub fn data(): BitmapData {
        return _.dataVal;
    }

    /// Returns the horizontal bearing (offset from pen origin to left edge).
    pub fn leftSideBearing(): f32 {
        return _.bearingX;
    }

    /// Returns the vertical bearing (offset from baseline to top/bottom edge).
    pub fn topSideBearing(): f32 {
        return _.bearingY;
    }

    /// Returns the `Origin` convention for this bitmap glyph.
    pub fn origin(): Origin {
        return _.placementOrigin;
    }
}

// ============================================================================
// BitmapStrike
// ============================================================================

/// A single strike (fixed PPEM size) within a `BitmapStrikes` collection.
pub struct BitmapStrike {
    formatVal: BitmapFormat,
    indexVal: usize,
    ppemVal: f32,
    ppemXVal: f32,
    ppemYVal: f32,
    bitDepthVal: u8,
    sbixOpt: Sbix?,
    cblcOpt: Cblc?,
    cbdtOpt: Cbdt?,
    eblcOpt: Eblc?,
    ebdtOpt: Ebdt?,

    /// Returns the bitmap format backing this strike.
    pub fn format(): BitmapFormat {
        return _.formatVal;
    }

    /// Returns the nominal PPEM size of this strike.
    pub fn ppem(): f32 {
        return _.ppemVal;
    }

    /// Returns the horizontal PPEM of this strike.
    pub fn ppemX(): f32 {
        return _.ppemXVal;
    }

    /// Returns the vertical PPEM of this strike.
    pub fn ppemY(): f32 {
        return _.ppemYVal;
    }

    /// Returns the bit depth (e.g. 1, 2, 4, 8, 32).
    pub fn bitDepth(): u8 {
        return _.bitDepthVal;
    }

    /// Retrieves the `BitmapGlyph` for `gid` in this strike, or `null` if absent.
    pub fn get(gid: GlyphId): BitmapGlyph? {
        const gid16 = gid.tryToGlyphId16() catch null orelse return null;
        return switch (_.formatVal) {
            .sbix => _.getSbix(gid16),
            .cbdt => _.getCbdt(gid16),
            .ebdt => _.getEbdt(gid16),
        };
    }

    fn getSbix(gid16: GlyphId16): BitmapGlyph? {
        const sbix = _.sbixOpt orelse return null;
        const strike = sbix.strike(_.indexVal) catch return null;
        const gOpt = strike.glyphData(gid16) catch return null;
        const g = gOpt orelse return null;
        const payload = g.payloadBytes();
        const dataKind: BitmapDataKind = switch (g.graphicType) {
            .Png => .png,
            .Jpg => .jpeg,
            .Tiff => .tiff,
            else => .other,
        };
        let w: u32 = 0;
        let h: u32 = 0;
        // Parse PNG IHDR width/height if present (8-byte sig + 4 len + 4 "IHDR" + 4 w + 4 h)
        if (dataKind == .png and payload.len >= 24) {
            w = std.mem.readInt(u32, payload[16..20], .big);
            h = std.mem.readInt(u32, payload[20..24], .big);
        }
        return BitmapGlyph {
            .dataVal = BitmapData {
                .kind = dataKind,
                .bytes = payload,
                .bitDepth = 32,
                .width = w,
                .height = h,
                .isAligned = true,
            },
            .bearingX = @as(f32, @floatFromInt(g.originOffsetX)),
            .bearingY = @as(f32, @floatFromInt(g.originOffsetY)),
            .innerBearingX = 0.0,
            .innerBearingY = 0.0,
            .ppemX = _.ppemXVal,
            .ppemY = _.ppemYVal,
            .advance = null,
            .placementOrigin = .bottomLeft,
        };
    }

    fn getCbdt(gid16: GlyphId16): BitmapGlyph? {
        const cblc = _.cblcOpt orelse return null;
        const cbdt = _.cbdtOpt orelse return null;
        const locOpt = cblc.location(_.indexVal, gid16) catch return null;
        const loc = locOpt orelse return null;
        const bd = cbdt.dataForLocation(loc) catch return null;
        return _.buildSbitGlyph(bd, true);
    }

    fn getEbdt(gid16: GlyphId16): BitmapGlyph? {
        const eblc = _.eblcOpt orelse return null;
        const ebdt = _.ebdtOpt orelse return null;
        const locOpt = eblc.location(_.indexVal, gid16) catch return null;
        const loc = locOpt orelse return null;
        const bd = ebdt.dataForLocation(loc) catch return null;
        return _.buildSbitGlyph(bd, false);
    }

    fn buildSbitGlyph(bd: ReadBitmapData, isColor: bool): BitmapGlyph {
        const payload = bd.bytes();
        const isPng = isColor and payload.len >= 8 and
            payload[0] == 0x89 and payload[1] == 'P' and payload[2] == 'N' and payload[3] == 'G';
        let bx: f32 = 0.0;
        let by: f32 = 0.0;
        let advOpt: f32? = null;
        if (m := bd.smallMetrics) {
            bx = @as(f32, @floatFromInt(m.bearingX));
            by = @as(f32, @floatFromInt(m.bearingY));
            advOpt = @as(f32, @floatFromInt(m.advance));
        } else if (bm := bd.bigMetrics) {
            bx = @as(f32, @floatFromInt(bm.horiBearingX));
            by = @as(f32, @floatFromInt(bm.horiBearingY));
            advOpt = @as(f32, @floatFromInt(bm.horiAdvance));
        }
        return BitmapGlyph {
            .dataVal = BitmapData {
                .kind = if (isPng) .png else .rawRaster,
                .bytes = payload,
                .bitDepth = _.bitDepthVal,
                .width = @as(u32, bd.width()),
                .height = @as(u32, bd.height()),
                .isAligned = true,
            },
            .bearingX = bx,
            .bearingY = by,
            .innerBearingX = 0.0,
            .innerBearingY = 0.0,
            .ppemX = _.ppemXVal,
            .ppemY = _.ppemYVal,
            .advance = advOpt,
            .placementOrigin = .topLeft,
        };
    }
}

// ============================================================================
// BitmapStrikes
// ============================================================================

/// Collection of bitmap strikes in a font (`sbix`, `CBLC`/`CBDT`, or `EBLC`/`EBDT`).
pub struct BitmapStrikes {
    formatOpt: BitmapFormat?,
    sbixOpt: Sbix?,
    cblcOpt: Cblc?,
    cbdtOpt: Cbdt?,
    eblcOpt: Eblc?,
    ebdtOpt: Ebdt?,
    strikeCountVal: usize,

    /// Creates a `BitmapStrikes` collection for `font`, preferring `sbix`, then
    /// `CBLC`/`CBDT`, then `EBLC`/`EBDT` (matching `skrifa::bitmap::BitmapStrikes::new`).
    pub static fn new(font: FontRef): BitmapStrikes {
        if (s := BitmapStrikes.withFormat(font, .sbix)) {
            if (!s.isEmpty()) return s;
        }
        if (s := BitmapStrikes.withFormat(font, .cbdt)) {
            if (!s.isEmpty()) return s;
        }
        if (s := BitmapStrikes.withFormat(font, .ebdt)) {
            if (!s.isEmpty()) return s;
        }
        return BitmapStrikes {
            .formatOpt = null,
            .sbixOpt = null,
            .cblcOpt = null,
            .cbdtOpt = null,
            .eblcOpt = null,
            .ebdtOpt = null,
            .strikeCountVal = 0,
        };
    }

    /// Creates a `BitmapStrikes` collection for a specific `BitmapFormat`.
    pub static fn withFormat(font: FontRef, fmt: BitmapFormat): BitmapStrikes? {
        switch (fmt) {
            .sbix => {
                const sbix = font.sbix() catch return null;
                return BitmapStrikes {
                    .formatOpt = .sbix,
                    .sbixOpt = sbix,
                    .cblcOpt = null,
                    .cbdtOpt = null,
                    .eblcOpt = null,
                    .ebdtOpt = null,
                    .strikeCountVal = sbix.strikeCount(),
                };
            },
            .cbdt => {
                const cblc = font.cblc() catch return null;
                const cbdt = font.cbdt() catch return null;
                return BitmapStrikes {
                    .formatOpt = .cbdt,
                    .sbixOpt = null,
                    .cblcOpt = cblc,
                    .cbdtOpt = cbdt,
                    .eblcOpt = null,
                    .ebdtOpt = null,
                    .strikeCountVal = cblc.sizeCount(),
                };
            },
            .ebdt => {
                const eblc = font.eblc() catch return null;
                const ebdt = font.ebdt() catch return null;
                return BitmapStrikes {
                    .formatOpt = .ebdt,
                    .sbixOpt = null,
                    .cblcOpt = null,
                    .cbdtOpt = null,
                    .eblcOpt = eblc,
                    .ebdtOpt = ebdt,
                    .strikeCountVal = eblc.sizeCount(),
                };
            },
        }
    }

    /// Returns the underlying `BitmapFormat`, or `null` if no bitmap tables exist.
    pub fn format(): BitmapFormat? {
        return _.formatOpt;
    }

    /// Returns the number of bitmap strikes.
    pub fn len(): usize {
        return _.strikeCountVal;
    }

    /// Returns true if there are no bitmap strikes.
    pub fn isEmpty(): bool {
        return _.strikeCountVal == 0;
    }

    /// Returns the strike at `index`, or `null` if out of bounds.
    pub fn get(index: usize): BitmapStrike? {
        if (index >= _.strikeCountVal) return null;
        const fmt = _.formatOpt orelse return null;
        switch (fmt) {
            .sbix => {
                const sbix = _.sbixOpt orelse return null;
                const s = sbix.strike(index) catch return null;
                const p = @as(f32, @floatFromInt(s.ppem));
                return BitmapStrike {
                    .formatVal = .sbix,
                    .indexVal = index,
                    .ppemVal = p,
                    .ppemXVal = p,
                    .ppemYVal = p,
                    .bitDepthVal = 32,
                    .sbixOpt = sbix,
                    .cblcOpt = null,
                    .cbdtOpt = null,
                    .eblcOpt = null,
                    .ebdtOpt = null,
                };
            },
            .cbdt => {
                const cblc = _.cblcOpt orelse return null;
                const bs = cblc.bitmapSize(index) orelse return null;
                const px = @as(f32, @floatFromInt(bs.ppemX));
                const py = @as(f32, @floatFromInt(bs.ppemY));
                return BitmapStrike {
                    .formatVal = .cbdt,
                    .indexVal = index,
                    .ppemVal = py,
                    .ppemXVal = px,
                    .ppemYVal = py,
                    .bitDepthVal = bs.bitDepth,
                    .sbixOpt = null,
                    .cblcOpt = cblc,
                    .cbdtOpt = _.cbdtOpt,
                    .eblcOpt = null,
                    .ebdtOpt = null,
                };
            },
            .ebdt => {
                const eblc = _.eblcOpt orelse return null;
                const bs = eblc.bitmapSize(index) orelse return null;
                const px = @as(f32, @floatFromInt(bs.ppemX));
                const py = @as(f32, @floatFromInt(bs.ppemY));
                return BitmapStrike {
                    .formatVal = .ebdt,
                    .indexVal = index,
                    .ppemVal = py,
                    .ppemXVal = px,
                    .ppemYVal = py,
                    .bitDepthVal = bs.bitDepth,
                    .sbixOpt = null,
                    .cblcOpt = null,
                    .cbdtOpt = null,
                    .eblcOpt = eblc,
                    .ebdtOpt = _.ebdtOpt,
                };
            },
        }
    }

    /// Selects the best strike matching `targetPpem`, preferring the smallest
    /// strike with `ppem >= targetPpem`, or the largest strike if all are smaller.
    pub fn strikeForPpem(targetPpem: f32): BitmapStrike? {
        if (_.strikeCountVal == 0) return null;
        let bestGe: BitmapStrike? = null;
        let bestLt: BitmapStrike? = null;
        let i: usize = 0;
        while (i < _.strikeCountVal) : (i += 1) {
            const s = _.get(i) orelse continue;
            if (s.ppem() >= targetPpem) {
                if (cur := bestGe) {
                    if (s.ppem() < cur.ppem()) bestGe = s;
                } else {
                    bestGe = s;
                }
            } else {
                if (cur := bestLt) {
                    if (s.ppem() > cur.ppem()) bestLt = s;
                } else {
                    bestLt = s;
                }
            }
        }
        return bestGe orelse bestLt;
    }

    /// Looks up the best bitmap glyph for `(gid, targetPpem)`.
    pub fn glyphForSize(gid: GlyphId, targetPpem: f32): BitmapGlyph? {
        const strike = _.strikeForPpem(targetPpem) orelse return null;
        return strike.get(gid);
    }
}
