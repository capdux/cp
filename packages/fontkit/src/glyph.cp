// Glyph representations & outline decoders:
// Glyph, TTFGlyph (simple & compound), CFFGlyph (Type 2 charstring interpreter),
// COLRGlyph, SBIXGlyph, and GlyphVariationProcessor.
// Ported from fontkit@3.0.0 src/glyph/{Glyph,TTFGlyph,CFFGlyph,COLRGlyph,SBIXGlyph,GlyphVariationProcessor}.js.

const std = @import("std");
import { DecodeStream } from "./utils.cp";
import { BBox, Point, Path } from "./bbox_path.cp";
import { CFFFont } from "./cff.cp";
import { FvarTable, AvarTable, GvarTable, HvarTable } from "./tables_ot.cp";
import { ColrTable, CpalTable, ColorRGBA } from "./tables_core.cp";

// TrueType simple glyph flags
const ON_CURVE: u8 = 1 << 0;
const X_SHORT_VECTOR: u8 = 1 << 1;
const Y_SHORT_VECTOR: u8 = 1 << 2;
const REPEAT: u8 = 1 << 3;
const SAME_X: u8 = 1 << 4;
const SAME_Y: u8 = 1 << 5;

// TrueType compound glyph flags
const ARG_1_AND_2_ARE_WORDS: u16 = 1 << 0;
const ARGS_ARE_XY_VALUES: u16 = 1 << 1;
const WE_HAVE_A_SCALE: u16 = 1 << 3;
const MORE_COMPONENTS: u16 = 1 << 5;
const WE_HAVE_AN_X_AND_Y_SCALE: u16 = 1 << 6;
const WE_HAVE_A_TWO_BY_TWO: u16 = 1 << 7;

pub struct GlyphMetrics {
    pub advanceWidth: f64,
    pub advanceHeight: f64,
    pub leftBearing: f64,
    pub topBearing: f64,
}

pub struct Glyph {
    pub id: u16,
    pub codePoints: []const u32,
    pub advanceWidth: f64,
    pub leftBearing: f64,
    pub bbox: BBox,
    pub name: []const u8,
    pub isMark: bool,
    pub isLigature: bool,

    pub static fn init(id: u16, advanceWidth: f64, leftBearing: f64, name: []const u8): Glyph {
        const emptyCps: [0]u32 = [];
        return Glyph {
            id: id,
            codePoints: &emptyCps,
            advanceWidth: advanceWidth,
            leftBearing: leftBearing,
            bbox: BBox.empty(),
            name: name,
            isMark: false,
            isLigature: false,
        };
    }
}

/// Decoded TrueType glyph header + contour points.
pub struct TTFGlyphData {
    pub numberOfContours: i16,
    pub xMin: i16,
    pub yMin: i16,
    pub xMax: i16,
    pub yMax: i16,
    pub points: []Point,
    pub allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.points); }
    }

    pub fn bbox(): BBox {
        return BBox.init(
            @as(f64, @floatFromInt(_.xMin)),
            @as(f64, @floatFromInt(_.yMin)),
            @as(f64, @floatFromInt(_.xMax)),
            @as(f64, @floatFromInt(_.yMax)),
        );
    }
}

/// Decode a TrueType glyph (simple or compound) from `glyf` + `loca` offsets into contour points.
pub fn decodeTTFGlyph(
    allocator: std.mem.Allocator,
    glyfData: []const u8,
    locaOffsets: []const u32,
    gid: u16,
    depth: u8,
): !TTFGlyphData {
    if (depth > 8 or @as(usize, gid) + 1 >= locaOffsets.len) {
        return TTFGlyphData {
            numberOfContours: 0,
            xMin: 0,
            yMin: 0,
            xMax: 0,
            yMax: 0,
            points: try unsafe { allocator.alloc(Point, 0) },
            allocator: allocator,
        };
    }
    const start = @as(usize, locaOffsets[@as(usize, gid)]);
    const end = @as(usize, locaOffsets[@as(usize, gid) + 1]);
    if (start >= end or end > glyfData.len or end - start < 10) {
        return TTFGlyphData {
            numberOfContours: 0,
            xMin: 0,
            yMin: 0,
            xMax: 0,
            yMax: 0,
            points: try unsafe { allocator.alloc(Point, 0) },
            allocator: allocator,
        };
    }

    let s = DecodeStream.init(glyfData[start..end]);
    const numContours = try s.readI16();
    const xMin = try s.readI16();
    const yMin = try s.readI16();
    const xMax = try s.readI16();
    const yMax = try s.readI16();

    if (numContours >= 0) {
        const nC = @as(usize, @intCast(numContours));
        if (nC == 0) {
            return TTFGlyphData {
                numberOfContours: 0,
                xMin: xMin,
                yMin: yMin,
                xMax: xMax,
                yMax: yMax,
                points: try unsafe { allocator.alloc(Point, 0) },
                allocator: allocator,
            };
        }
        let endPts = try unsafe { allocator.alloc(u16, nC) };
        defer { unsafe { allocator.free(endPts); } }
        let i: usize = 0;
        while (i < nC) {
            endPts[i] = try s.readU16();
            i += 1;
        }
        const nPoints = @as(usize, endPts[nC - 1]) + 1;
        const instrLen = @as(usize, try s.readU16());
        s.skip(instrLen);

        let flags = try unsafe { allocator.alloc(u8, nPoints) };
        defer { unsafe { allocator.free(flags); } }
        let fi: usize = 0;
        while (fi < nPoints) {
            const flag = try s.readU8();
            flags[fi] = flag;
            fi += 1;
            if ((flag & REPEAT) != 0 and fi < nPoints) {
                const rep = @as(usize, try s.readU8());
                let r: usize = 0;
                while (r < rep and fi < nPoints) {
                    flags[fi] = flag;
                    fi += 1;
                    r += 1;
                }
            }
        }

        let xs = try unsafe { allocator.alloc(i32, nPoints) };
        defer { unsafe { allocator.free(xs); } }
        let curX: i32 = 0;
        let xi: usize = 0;
        while (xi < nPoints) {
            const fl = flags[xi];
            if ((fl & X_SHORT_VECTOR) != 0) {
                const dx = @as(i32, try s.readU8());
                curX += if ((fl & SAME_X) != 0) dx else -dx;
            } else if ((fl & SAME_X) == 0) {
                curX += @as(i32, try s.readI16());
            }
            xs[xi] = curX;
            xi += 1;
        }

        let ys = try unsafe { allocator.alloc(i32, nPoints) };
        defer { unsafe { allocator.free(ys); } }
        let curY: i32 = 0;
        let yi: usize = 0;
        while (yi < nPoints) {
            const fl = flags[yi];
            if ((fl & Y_SHORT_VECTOR) != 0) {
                const dy = @as(i32, try s.readU8());
                curY += if ((fl & SAME_Y) != 0) dy else -dy;
            } else if ((fl & SAME_Y) == 0) {
                curY += @as(i32, try s.readI16());
            }
            ys[yi] = curY;
            yi += 1;
        }

        let points = try unsafe { allocator.alloc(Point, nPoints) };
        let pi: usize = 0;
        let contourIdx: usize = 0;
        while (pi < nPoints) {
            let isEnd = false;
            if (contourIdx < nC and pi == @as(usize, endPts[contourIdx])) {
                isEnd = true;
                contourIdx += 1;
            }
            points[pi] = Point.init(
                (flags[pi] & ON_CURVE) != 0,
                isEnd,
                @as(f64, @floatFromInt(xs[pi])),
                @as(f64, @floatFromInt(ys[pi])),
            );
            pi += 1;
        }
        return TTFGlyphData {
            numberOfContours: numContours,
            xMin: xMin,
            yMin: yMin,
            xMax: xMax,
            yMax: yMax,
            points: points,
            allocator: allocator,
        };
    }

    // Compound glyph (numberOfContours < 0)
    let allPoints = std.ArrayListUnmanaged(Point).empty;
    errdefer allPoints.deinit(allocator);
    let more = true;
    while (more and s.remaining() >= 4) {
        const flags = try s.readU16();
        const compGid = try s.readU16();
        let dx: f64 = 0.0;
        let dy: f64 = 0.0;
        if ((flags & ARG_1_AND_2_ARE_WORDS) != 0) {
            if ((flags & ARGS_ARE_XY_VALUES) != 0) {
                dx = @as(f64, @floatFromInt(try s.readI16()));
                dy = @as(f64, @floatFromInt(try s.readI16()));
            } else {
                * = try s.readU16();
                * = try s.readU16();
            }
        } else {
            if ((flags & ARGS_ARE_XY_VALUES) != 0) {
                dx = @as(f64, @floatFromInt(try s.readI8()));
                dy = @as(f64, @floatFromInt(try s.readI8()));
            } else {
                * = try s.readU8();
                * = try s.readU8();
            }
        }
        let m0: f64 = 1.0;
        let m1: f64 = 0.0;
        let m2: f64 = 0.0;
        let m3: f64 = 1.0;
        if ((flags & WE_HAVE_A_SCALE) != 0) {
            m0 = try s.readF2Dot14();
            m3 = m0;
        } else if ((flags & WE_HAVE_AN_X_AND_Y_SCALE) != 0) {
            m0 = try s.readF2Dot14();
            m3 = try s.readF2Dot14();
        } else if ((flags & WE_HAVE_A_TWO_BY_TWO) != 0) {
            m0 = try s.readF2Dot14();
            m1 = try s.readF2Dot14();
            m2 = try s.readF2Dot14();
            m3 = try s.readF2Dot14();
        }

        let sub = try decodeTTFGlyph(allocator, glyfData, locaOffsets, compGid, depth + 1);
        defer sub.deinit();
        let k: usize = 0;
        while (k < sub.points.len) {
            const pt = sub.points[k];
            const tx = m0 * pt.x + m2 * pt.y + dx;
            const ty = m1 * pt.x + m3 * pt.y + dy;
            try allPoints.append(allocator, Point.init(pt.onCurve, pt.endContour, tx, ty));
            k += 1;
        }
        more = (flags & MORE_COMPONENTS) != 0;
    }

    return TTFGlyphData {
        numberOfContours: numContours,
        xMin: xMin,
        yMin: yMin,
        xMax: xMax,
        yMax: yMax,
        points: try allPoints.toOwnedSlice(allocator),
        allocator: allocator,
    };
}

/// Convert TrueType contour points into a quadratic Bezier `Path`.
pub fn ttfPointsToPath(allocator: std.mem.Allocator, points: []const Point): !Path {
    let path = Path.init(allocator);
    errdefer path.deinit();

    let contourStart: usize = 0;
    let i: usize = 0;
    while (i < points.len) {
        if (points[i].endContour) {
            const contour = points[contourStart..(i + 1)];
            if (contour.len > 0) {
                try buildContourPath(&path, contour);
            }
            contourStart = i + 1;
        }
        i += 1;
    }
    return path;
}

fn buildContourPath(path: *Path, contour: []const Point): !void {
    const n = contour.len;
    if (n == 0) return;

    let firstPt = contour[0];
    let startIdx: usize = 1;
    if (!firstPt.onCurve) {
        const lastPt = contour[n - 1];
        if (lastPt.onCurve) {
            firstPt = lastPt;
            startIdx = 0;
        } else {
            firstPt = Point.init(true, false, (lastPt.x + firstPt.x) * 0.5, (lastPt.y + firstPt.y) * 0.5);
            startIdx = 0;
        }
    }
    try path.moveTo(firstPt.x, firstPt.y);

    let prevOff: Point? = null;
    let idx = startIdx;
    let visited: usize = 0;
    const total = if (startIdx == 0) n else n - 1;
    while (visited < total) {
        const cur = contour[idx % n];
        if (cur.onCurve) {
            if (cp := prevOff) {
                try path.quadraticCurveTo(cp.x, cp.y, cur.x, cur.y);
                prevOff = null;
            } else {
                try path.lineTo(cur.x, cur.y);
            }
        } else {
            if (cp := prevOff) {
                const midX = (cp.x + cur.x) * 0.5;
                const midY = (cp.y + cur.y) * 0.5;
                try path.quadraticCurveTo(cp.x, cp.y, midX, midY);
            }
            prevOff = cur;
        }
        idx += 1;
        visited += 1;
    }

    if (cp := prevOff) {
        try path.quadraticCurveTo(cp.x, cp.y, firstPt.x, firstPt.y);
    }
    try path.closePath();
}

/// Interpret a CFF Type 2 CharString into a cubic Bezier `Path`.
pub fn decodeCFFCharString(allocator: std.mem.Allocator, cff: *const CFFFont, gid: usize): !Path {
    let path = Path.init(allocator);
    errdefer path.deinit();
    const cs = cff.getCharString(gid) orelse return path;

    let stack: [64]f64 = undefined;
    let sp: usize = 0;
    let x: f64 = 0.0;
    let y: f64 = 0.0;
    let open = false;
    let nStems: usize = 0;
    let hasWidth = false;

    let s = DecodeStream.init(cs);
    while (s.remaining() > 0) {
        const b0 = try s.readU8();
        if (b0 >= 32 and b0 <= 246) {
            if (sp < 64) {
                stack[sp] = @as(f64, @floatFromInt(@as(i32, b0) - 139));
                sp += 1;
            }
        } else if (b0 >= 247 and b0 <= 250) {
            const b1 = try s.readU8();
            if (sp < 64) {
                stack[sp] = @as(f64, @floatFromInt((@as(i32, b0) - 247) * 256 + @as(i32, b1) + 108));
                sp += 1;
            }
        } else if (b0 >= 251 and b0 <= 254) {
            const b1 = try s.readU8();
            if (sp < 64) {
                stack[sp] = @as(f64, @floatFromInt(-(@as(i32, b0) - 251) * 256 - @as(i32, b1) - 108));
                sp += 1;
            }
        } else if (b0 == 28) {
            const v = try s.readI16();
            if (sp < 64) {
                stack[sp] = @as(f64, @floatFromInt(v));
                sp += 1;
            }
        } else if (b0 == 255) {
            const v = try s.readI32();
            if (sp < 64) {
                stack[sp] = @as(f64, @floatFromInt(v)) / 65536.0;
                sp += 1;
            }
        } else {
            // Operator
            if (b0 == 1 or b0 == 3 or b0 == 18 or b0 == 23) {
                // hstem / vstem / hstemhm / vstemhm
                nStems += sp >> 1;
                hasWidth = true;
                sp = 0;
            } else if (b0 == 19 or b0 == 20) {
                // hintmask / cntrmask
                nStems += sp >> 1;
                hasWidth = true;
                sp = 0;
                s.skip((nStems + 7) >> 3);
            } else if (b0 == 4) {
                // vmoveto
                if (open) try path.closePath();
                const start = if (!hasWidth and sp > 1) @as(usize, 1) else @as(usize, 0);
                hasWidth = true;
                if (sp > start) y += stack[start];
                try path.moveTo(x, y);
                open = true;
                sp = 0;
            } else if (b0 == 22) {
                // hmoveto
                if (open) try path.closePath();
                const start = if (!hasWidth and sp > 1) @as(usize, 1) else @as(usize, 0);
                hasWidth = true;
                if (sp > start) x += stack[start];
                try path.moveTo(x, y);
                open = true;
                sp = 0;
            } else if (b0 == 21) {
                // rmoveto
                if (open) try path.closePath();
                const start = if (!hasWidth and sp > 2) @as(usize, 1) else @as(usize, 0);
                hasWidth = true;
                if (sp >= start + 2) {
                    x += stack[start];
                    y += stack[start + 1];
                }
                try path.moveTo(x, y);
                open = true;
                sp = 0;
            } else if (b0 == 5) {
                // rlineto
                let k: usize = 0;
                while (k + 1 < sp) {
                    x += stack[k];
                    y += stack[k + 1];
                    try path.lineTo(x, y);
                    k += 2;
                }
                sp = 0;
            } else if (b0 == 6 or b0 == 7) {
                // hlineto / vlineto
                let horiz = (b0 == 6);
                let k: usize = 0;
                while (k < sp) {
                    if (horiz) {
                        x += stack[k];
                    } else {
                        y += stack[k];
                    }
                    try path.lineTo(x, y);
                    horiz = !horiz;
                    k += 1;
                }
                sp = 0;
            } else if (b0 == 8) {
                // rrcurveto
                let k: usize = 0;
                while (k + 5 < sp) {
                    const c1x = x + stack[k];
                    const c1y = y + stack[k + 1];
                    const c2x = c1x + stack[k + 2];
                    const c2y = c1y + stack[k + 3];
                    x = c2x + stack[k + 4];
                    y = c2y + stack[k + 5];
                    try path.bezierCurveTo(c1x, c1y, c2x, c2y, x, y);
                    k += 6;
                }
                sp = 0;
            } else if (b0 == 14) {
                // endchar
                if (open) try path.closePath();
                break;
            } else if (b0 == 12) {
                // 2-byte escape operator
                if (s.remaining() > 0) * = try s.readU8();
                sp = 0;
            } else {
                sp = 0;
            }
        }
    }
    return path;
}

/// Color layer for a COLR glyph.
pub struct ColorLayer {
    pub gid: u16,
    pub color: ColorRGBA,
}

/// Resolve COLR/CPAL layers for a glyph ID.
pub fn resolveColrLayers(allocator: std.mem.Allocator, colr: *const ColrTable, cpal: *const CpalTable, gid: u16): ![]ColorLayer {
    let i: usize = 0;
    while (i < colr.baseGlyphRecords.len) {
        const rec = colr.baseGlyphRecords[i];
        if (rec.gid == gid) {
            const count = @as(usize, rec.numLayers);
            let layers = try unsafe { allocator.alloc(ColorLayer, count) };
            let j: usize = 0;
            while (j < count) {
                const lIdx = @as(usize, rec.firstLayerIndex) + j;
                if (lIdx < colr.layerRecords.len) {
                    const lr = colr.layerRecords[lIdx];
                    const col = if (@as(usize, lr.paletteIndex) < cpal.colorRecords.len)
                        cpal.colorRecords[@as(usize, lr.paletteIndex)]
                    else
                        ColorRGBA { blue: 0, green: 0, red: 0, alpha: 255 };
                    layers[j] = ColorLayer { gid: lr.gid, color: col };
                }
                j += 1;
            }
            return layers;
        }
        i += 1;
    }
    return try unsafe { allocator.alloc(ColorLayer, 0) };
}

/// Font variation processor handling coordinate normalization, avar mapping, and gvar delta scaling.
pub struct GlyphVariationProcessor {
    pub normalizedCoords: []f64,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, fvar: *const FvarTable, avar: (*const AvarTable)?, userCoords: []const f64): !GlyphVariationProcessor {
        const axisCount = fvar.axes.len;
        let norm = try unsafe { allocator.alloc(f64, axisCount) };
        let i: usize = 0;
        while (i < axisCount) {
            const axis = fvar.axes[i];
            const v = if (i < userCoords.len) userCoords[i] else axis.defaultValue;
            let n: f64 = 0.0;
            if (v < axis.defaultValue) {
                const denom = axis.defaultValue - axis.minValue;
                n = if (denom > 0.0) (v - axis.defaultValue) / denom else 0.0;
            } else if (v > axis.defaultValue) {
                const denom = axis.maxValue - axis.defaultValue;
                n = if (denom > 0.0) (v - axis.defaultValue) / denom else 0.0;
            }
            if (n < -1.0) n = -1.0;
            if (n > 1.0) n = 1.0;
            if (av := avar) {
                n = av.mapCoordinate(i, n);
            }
            norm[i] = n;
            i += 1;
        }
        return GlyphVariationProcessor {
            normalizedCoords: norm,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.normalizedCoords); }
    }

    /// Compute the scalar weight for a variation tuple region given peak, start, and end coordinates.
    pub fn tupleFactor(peak: []const f64, start: []const f64, end: []const f64): f64 {
        let scalar: f64 = 1.0;
        let i: usize = 0;
        while (i < _.normalizedCoords.len and i < peak.len) {
            const p = peak[i];
            if (p != 0.0) {
                const c = _.normalizedCoords[i];
                if (c == 0.0) return 0.0;
                if (start.len > i and end.len > i) {
                    const st = start[i];
                    const en = end[i];
                    if (c < st or c > en) return 0.0;
                    if (c < p) {
                        scalar *= (c - st) / (p - st);
                    } else if (c > p) {
                        scalar *= (en - c) / (en - p);
                    }
                } else {
                    if ((p > 0.0 and c < 0.0) or (p < 0.0 and c > 0.0)) return 0.0;
                    if (@abs(c) > @abs(p)) return 0.0;
                    scalar *= c / p;
                }
            }
            i += 1;
        }
        return scalar;
    }
}
