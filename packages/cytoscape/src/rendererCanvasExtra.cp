// Cytoscape Headless Software Rasterizer (RGBA Pixel Buffer, Anti-Aliased Lines, SDF Shapes, and PPM Export)
// Enables 100% pure-CP headless image rendering (`cy.png()` / raw RGBA framebuffer) without external GPU/DOM dependencies
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Point, BoundingBox, modelToRenderedPosition } from "./math.cp";
import { RgbaColor, blendOver } from "./colors.cp";
import { parseNodeShapeKind } from "./rendererNodeShapes.cp";
import { evalNodeShapeSdf, sdfAlphaCoverage } from "./rendererWebglAtlas.cp";
import { computeEdgeGeometry, CurveStyleKind } from "./rendererCoordMath.cp";
import { sampleQuadraticEdge } from "./rendererDrawingEdges.cp";
import { clampF64, absF64 } from "./util.cp";

pub struct RgbaCanvas {
    pub width: u32,
    pub height: u32,
    pub pixels: []u8, // RGBA8888, length = width * height * 4

    pub static fn init(allocator: std.mem.Allocator, width: u32, height: u32, bg: RgbaColor): !RgbaCanvas {
        const w = @max(width, @as(u32, 1));
        const h = @max(height, @as(u32, 1));
        let pixels = try unsafe { allocator.alloc(u8, @as(usize, w) * @as(usize, h) * 4) };
        let canvas = RgbaCanvas{ width: w, height: h, pixels: pixels };
        canvas.clear(bg);
        return canvas;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.pixels); }
    }

    pub fn clear(*_, bg: RgbaColor) {
        const aByte: u8 = @as(u8, @intFromFloat(@round(clampF64(bg.a, 0.0, 1.0) * 255.0)));
        let i: usize = 0;
        while (i < _.pixels.len) {
            _.pixels[i] = bg.r;
            _.pixels[i + 1] = bg.g;
            _.pixels[i + 2] = bg.b;
            _.pixels[i + 3] = aByte;
            i += 4;
        }
    }

    pub fn getPixel(x: i32, y: i32): RgbaColor {
        if (x < 0 || y < 0 || x >= @as(i32, @intCast(_.width)) || y >= @as(i32, @intCast(_.height))) {
            return RgbaColor{ r: 0, g: 0, b: 0, a: 0.0 };
        }
        const off: usize = (@as(usize, @intCast(y)) * @as(usize, _.width) + @as(usize, @intCast(x))) * 4;
        return RgbaColor{
            r: _.pixels[off],
            g: _.pixels[off + 1],
            b: _.pixels[off + 2],
            a: @as(f64, @floatFromInt(_.pixels[off + 3])) / 255.0,
        };
    }

    pub fn blendPixel(*_, x: i32, y: i32, fg: RgbaColor) {
        if (x < 0 || y < 0 || x >= @as(i32, @intCast(_.width)) || y >= @as(i32, @intCast(_.height))) return;
        if (fg.a <= 0.001) return;
        const off: usize = (@as(usize, @intCast(y)) * @as(usize, _.width) + @as(usize, @intCast(x))) * 4;
        const bg = RgbaColor{
            r: _.pixels[off],
            g: _.pixels[off + 1],
            b: _.pixels[off + 2],
            a: @as(f64, @floatFromInt(_.pixels[off + 3])) / 255.0,
        };
        const out = blendOver(fg, bg);
        _.pixels[off] = out.r;
        _.pixels[off + 1] = out.g;
        _.pixels[off + 2] = out.b;
        _.pixels[off + 3] = @as(u8, @intFromFloat(@round(clampF64(out.a, 0.0, 1.0) * 255.0)));
    }

    /// Rasterize an anti-aliased line segment of `lineWidth` using distance-to-segment coverage.
    pub fn drawLine(*_, p0: Point, p1: Point, lineWidth: f64, color: RgbaColor) {
        const halfW = @max(lineWidth * 0.5, 0.5);
        const pad = halfW + 1.5;
        const minX = @max(@as(i32, @intFromFloat(@floor(@min(p0.x, p1.x) - pad))), @as(i32, 0));
        const maxX = @min(@as(i32, @intFromFloat(@ceil(@max(p0.x, p1.x) + pad))), @as(i32, @intCast(_.width)) - 1);
        const minY = @max(@as(i32, @intFromFloat(@floor(@min(p0.y, p1.y) - pad))), @as(i32, 0));
        const maxY = @min(@as(i32, @intFromFloat(@ceil(@max(p0.y, p1.y) + pad))), @as(i32, @intCast(_.height)) - 1);

        const dx = p1.x - p0.x;
        const dy = p1.y - p0.y;
        const lenSq = dx * dx + dy * dy;

        let py = minY;
        while (py <= maxY) {
            let px = minX;
            while (px <= maxX) {
                const fx = @as(f64, @floatFromInt(px)) + 0.5;
                const fy = @as(f64, @floatFromInt(py)) + 0.5;
                const t = if (lenSq > 1e-9) clampF64(((fx - p0.x) * dx + (fy - p0.y) * dy) / lenSq, 0.0, 1.0) else 0.0;
                const cx = p0.x + t * dx;
                const cy = p0.y + t * dy;
                const d = @sqrt((fx - cx) * (fx - cx) + (fy - cy) * (fy - cy)) - halfW;
                const cov = sdfAlphaCoverage(d, 1.2);
                if (cov > 0.001) {
                    _.blendPixel(px, py, RgbaColor{ r: color.r, g: color.g, b: color.b, a: color.a * cov });
                }
                px += 1;
            }
            py += 1;
        }
    }

    /// Rasterize an anti-aliased Cytoscape node shape with optional border using SDF coverage.
    pub fn drawSdfNode(
        *_,
        shapeName: []const u8,
        cx: f64,
        cy: f64,
        w: f64,
        h: f64,
        cornerRadius: f64,
        fillColor: RgbaColor,
        borderWidth: f64,
        borderColor: RgbaColor,
    ) {
        const kind = parseNodeShapeKind(shapeName);
        const pad = borderWidth * 0.5 + 2.0;
        const minX = @max(@as(i32, @intFromFloat(@floor(cx - w * 0.5 - pad))), @as(i32, 0));
        const maxX = @min(@as(i32, @intFromFloat(@ceil(cx + w * 0.5 + pad))), @as(i32, @intCast(_.width)) - 1);
        const minY = @max(@as(i32, @intFromFloat(@floor(cy - h * 0.5 - pad))), @as(i32, 0));
        const maxY = @min(@as(i32, @intFromFloat(@ceil(cy + h * 0.5 + pad))), @as(i32, @intCast(_.height)) - 1);

        let py = minY;
        while (py <= maxY) {
            let px = minX;
            while (px <= maxX) {
                const lx = (@as(f64, @floatFromInt(px)) + 0.5) - cx;
                const ly = (@as(f64, @floatFromInt(py)) + 0.5) - cy;
                const d = evalNodeShapeSdf(kind, lx, ly, w, h, cornerRadius);
                const fillCov = sdfAlphaCoverage(d, 1.2);
                if (fillCov > 0.001) {
                    _.blendPixel(px, py, RgbaColor{ r: fillColor.r, g: fillColor.g, b: fillColor.b, a: fillColor.a * fillCov });
                }
                if (borderWidth > 0.0) {
                    const bd = absF64(d) - borderWidth * 0.5;
                    const borderCov = sdfAlphaCoverage(bd, 1.2);
                    if (borderCov > 0.001) {
                        _.blendPixel(px, py, RgbaColor{ r: borderColor.r, g: borderColor.g, b: borderColor.b, a: borderColor.a * borderCov });
                    }
                }
                px += 1;
            }
            py += 1;
        }
    }

    /// Encode framebuffer as binary PPM (P6) image bytes for lightweight headless snapshot export.
    pub fn toPpm(allocator: std.mem.Allocator): ![]u8 {
        const header = try std.fmt.allocPrint(allocator, "P6\n{d} {d}\n255\n", .{ _.width, _.height });
        defer { unsafe { allocator.free(header); } }
        const rgbLen = @as(usize, _.width) * @as(usize, _.height) * 3;
        let out = try unsafe { allocator.alloc(u8, header.len + rgbLen) };
        @memcpy(out[0..header.len], header);
        let srcOff: usize = 0;
        let dstOff: usize = header.len;
        while (srcOff < _.pixels.len) {
            out[dstOff] = _.pixels[srcOff];
            out[dstOff + 1] = _.pixels[srcOff + 1];
            out[dstOff + 2] = _.pixels[srcOff + 2];
            srcOff += 4;
            dstOff += 3;
        }
        return out;
    }
}

/// Rasterize an entire Cytoscape graph into an `RgbaCanvas` framebuffer headlessly.
pub fn rasterizeGraph(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    width: u32,
    height: u32,
    zoom: f64,
    pan: Point,
    bg: RgbaColor,
): !RgbaCanvas {
    let canvas = try RgbaCanvas.init(allocator, width, height, bg);
    errdefer canvas.deinit(allocator);

    let all = try Collection.allActive(allocator, store);
    defer all.deinit(allocator);
    let sorted = try all.zsort(allocator, store);
    defer sorted.deinit(allocator);

    for (idx of sorted.ids.items) {
        const elem = &store.elements.items[idx];
        if (!elem.isVisible()) continue;

        if (elem.isNode()) {
            const rp = modelToRenderedPosition(elem.position, zoom, pan);
            let fc = elem.style.backgroundColor;
            fc.a *= elem.style.opacity * elem.style.backgroundOpacity;
            let bc = elem.style.borderColor;
            bc.a *= elem.style.opacity * elem.style.borderOpacity;
            canvas.drawSdfNode(
                elem.style.shape,
                rp.x, rp.y,
                elem.width * zoom, elem.height * zoom,
                if (elem.style.cornerRadius >= 0.0) elem.style.cornerRadius * zoom else -1.0,
                fc,
                elem.style.borderWidth * zoom,
                bc,
            );
        } else {
            let geom = try computeEdgeGeometry(allocator, store, idx, 0, 1);
            defer geom.deinit(allocator);
            let lc = elem.style.lineColor;
            lc.a *= elem.style.opacity * elem.style.lineOpacity;
            const lw = @max(elem.style.lineWidth * zoom, 1.0);

            if ((geom.curveKind == CurveStyleKind.Bezier || geom.curveKind == CurveStyleKind.UnbundledBezier) && geom.controlPoints.items.len >= 1) {
                const samples = try sampleQuadraticEdge(allocator, geom.startPoint, geom.controlPoints.items[0], geom.endPoint, 12);
                defer { unsafe { allocator.free(samples); } }
                let si: usize = 0;
                while (si + 1 < samples.len) {
                    const a = modelToRenderedPosition(samples[si], zoom, pan);
                    const b = modelToRenderedPosition(samples[si + 1], zoom, pan);
                    canvas.drawLine(a, b, lw, lc);
                    si += 1;
                }
            } else {
                let prev = modelToRenderedPosition(geom.startPoint, zoom, pan);
                for (cp of geom.controlPoints.items) {
                    const cur = modelToRenderedPosition(cp, zoom, pan);
                    canvas.drawLine(prev, cur, lw, lc);
                    prev = cur;
                }
                const endPt = modelToRenderedPosition(geom.endPoint, zoom, pan);
                canvas.drawLine(prev, endPt, lw, lc);
            }
        }
    }
    return canvas;
}
