// Cytoscape WebGL Renderer Subsystem: Texture Atlas Shelf Packer, SDF Shape Evaluator, and Instance Batch Planner
// Faithfully ported from cytoscape/src/extensions/renderer/canvas/webgl/{atlas, webgl-util, shader-sdf, drawing-elements-webgl, fxaa-upscaler}.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";
import { Point, BoundingBox, EPSILON } from "./math.cp";
import { RgbaColor } from "./colors.cp";
import { NodeShapeKind } from "./rendererNodeShapes.cp";
import { absF64, clampF64 } from "./util.cp";

pub const DEFAULT_ATLAS_SIZE: u32 = 2048;

pub struct AtlasRect {
    pub atlasId: usize = 0,
    pub x: u32 = 0,
    pub y: u32 = 0,
    pub w: u32 = 0,
    pub h: u32 = 0,
    pub u0: f32 = 0.0,
    pub v0: f32 = 0.0,
    pub u1: f32 = 0.0,
    pub v1: f32 = 0.0,
}

pub struct AtlasShelf {
    pub y: u32 = 0,
    pub height: u32 = 0,
    pub cursorX: u32 = 0,
}

/// Single 2D texture atlas page using Next-Fit / Best-Height Shelf packing (matching Cytoscape's webgl/atlas.mjs).
pub struct TextureAtlasPage {
    pub id: usize = 0,
    pub width: u32 = DEFAULT_ATLAS_SIZE,
    pub height: u32 = DEFAULT_ATLAS_SIZE,
    pub padding: u32 = 2,
    pub usedHeight: u32 = 0,
    pub allocatedArea: u64 = 0,
    pub shelves: ManagedVec<AtlasShelf> = ManagedVec<AtlasShelf>.init(std.heap.page_allocator),

    pub static fn init(id: usize, width: u32, height: u32, padding: u32): TextureAtlasPage {
        return TextureAtlasPage{
            id: id,
            width: if (width > 0) width else DEFAULT_ATLAS_SIZE,
            height: if (height > 0) height else DEFAULT_ATLAS_SIZE,
            padding: padding,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.shelves.deinit();
    }

    pub fn reset(*_) {
        _.shelves.clearRetainingCapacity();
        _.usedHeight = 0;
        _.allocatedArea = 0;
    }

    pub fn utilization(): f64 {
        const total = @as(f64, @floatFromInt(@as(u64, _.width) * @as(u64, _.height)));
        if (total <= 0.0) return 0.0;
        return @as(f64, @floatFromInt(_.allocatedArea)) / total;
    }

    /// Try to allocate a rectangle of `(w, h)` pixels inside this atlas page.
    pub fn allocate(*_, allocator: std.mem.Allocator, w: u32, h: u32): !AtlasRect? {
        const pw = w + _.padding;
        const ph = h + _.padding;
        if (pw > _.width || ph > _.height) return null;

        // Best-fit existing shelf whose height >= ph and minimizes vertical waste
        let bestShelf: usize? = null;
        let bestWaste: u32 = std.math.maxInt(u32);
        let i: usize = 0;
        while (i < _.shelves.items.len) {
            const sh = &_.shelves.items[i];
            if (sh.height >= ph && sh.cursorX + pw <= _.width) {
                const waste = sh.height - ph;
                if (waste < bestWaste) {
                    bestWaste = waste;
                    bestShelf = i;
                }
            }
            i += 1;
        }

        if (sIdx := bestShelf) {
            const rx = _.shelves.items[sIdx].cursorX;
            const ry = _.shelves.items[sIdx].y;
            _.shelves.items[sIdx].cursorX += pw;
            _.allocatedArea += @as(u64, pw) * @as(u64, ph);
            return _.makeRect(rx, ry, w, h);
        }

        // Open a new shelf if vertical space remains
        if (_.usedHeight + ph <= _.height) {
            const ry = _.usedHeight;
            if (_.shelves.capacity() == 0 && _.shelves.length() == 0) _.shelves.alloc = allocator;
            try _.shelves.push(AtlasShelf{
                y: ry,
                height: ph,
                cursorX: pw,
            });
            _.usedHeight += ph;
            _.allocatedArea += @as(u64, pw) * @as(u64, ph);
            return _.makeRect(0, ry, w, h);
        }

        return null;
    }

    fn makeRect(x: u32, y: u32, w: u32, h: u32): AtlasRect {
        const wf = @as(f32, @floatFromInt(_.width));
        const hf = @as(f32, @floatFromInt(_.height));
        return AtlasRect{
            atlasId: _.id,
            x: x,
            y: y,
            w: w,
            h: h,
            u0: @as(f32, @floatFromInt(x)) / wf,
            v0: @as(f32, @floatFromInt(y)) / hf,
            u1: @as(f32, @floatFromInt(x + w)) / wf,
            v1: @as(f32, @floatFromInt(y + h)) / hf,
        };
    }
}

/// Multi-page texture atlas manager that spawns new pages on demand.
pub struct TextureAtlasManager {
    pub pages: ManagedVec<TextureAtlasPage> = ManagedVec<TextureAtlasPage>.init(std.heap.page_allocator),
    pub pageSize: u32 = DEFAULT_ATLAS_SIZE,
    pub maxPages: usize = 16,
    pub padding: u32 = 2,

    pub static fn init(pageSize: u32, maxPages: usize): TextureAtlasManager {
        return TextureAtlasManager{
            pageSize: if (pageSize >= 64) pageSize else DEFAULT_ATLAS_SIZE,
            maxPages: if (maxPages > 0) maxPages else 16,
            padding: 2,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.pages.items.len) {
            _.pages.items[i].deinit(allocator);
            i += 1;
        }
        _.pages.deinit();
    }

    pub fn allocate(*_, allocator: std.mem.Allocator, w: u32, h: u32): !AtlasRect? {
        let i: usize = 0;
        while (i < _.pages.items.len) {
            if (rect := try _.pages.items[i].allocate(allocator, w, h)) {
                return rect;
            }
            i += 1;
        }
        if (_.pages.items.len >= _.maxPages) return null;
        if (_.pages.capacity() == 0 && _.pages.length() == 0) _.pages.alloc = allocator;
        const newId = _.pages.items.len;
        try _.pages.push(TextureAtlasPage.init(newId, _.pageSize, _.pageSize, _.padding));
        return try _.pages.items[newId].allocate(allocator, w, h);
    }

    pub fn pageCount(): usize {
        return _.pages.items.len;
    }

    pub fn averageUtilization(): f64 {
        if (_.pages.items.len == 0) return 0.0;
        let sum: f64 = 0.0;
        for (p of _.pages.items) {
            sum += p.utilization();
        }
        return sum / @as(f64, @floatFromInt(_.pages.items.len));
    }
}

// ---------------------------------------------------------------------------
// Signed Distance Field (SDF) Evaluators for GPU/CPU Anti-Aliased Node Shapes
// ---------------------------------------------------------------------------

/// Signed distance to circle centered at origin with radius `r` (< 0 inside, > 0 outside).
pub fn sdfCircle(px: f64, py: f64, r: f64): f64 {
    return @sqrt(px * px + py * py) - r;
}

/// Signed distance to axis-aligned box centered at origin with half-extents `(bx, by)`.
pub fn sdfBox(px: f64, py: f64, bx: f64, by: f64): f64 {
    const qx = absF64(px) - bx;
    const qy = absF64(py) - by;
    const outX = @max(qx, 0.0);
    const outY = @max(qy, 0.0);
    const outside = @sqrt(outX * outX + outY * outY);
    const inside = @min(@max(qx, qy), 0.0);
    return outside + inside;
}

/// Signed distance to rounded box centered at origin with half-extents `(bx, by)` and corner radius `r`.
pub fn sdfRoundBox(px: f64, py: f64, bx: f64, by: f64, r: f64): f64 {
    const cr = clampF64(r, 0.0, @min(bx, by));
    return sdfBox(px, py, bx - cr, by - cr) - cr;
}

/// Signed distance to diamond (L1 rhombus) with half-extents `(bx, by)`.
pub fn sdfDiamond(px: f64, py: f64, bx: f64, by: f64): f64 {
    const ax = absF64(px);
    const ay = absF64(py);
    const k = @max(bx, EPSILON);
    const l = @max(by, EPSILON);
    return (ax / k + ay / l - 1.0) * @min(k, l) * 0.7071067811865475;
}

/// Signed distance to regular hexagon centered at origin with circumradius `r`.
pub fn sdfHexagon(px: f64, py: f64, r: f64): f64 {
    const kx: f64 = -0.866025404;
    const ky: f64 = 0.5;
    const kz: f64 = 0.577350269;
    let qx = absF64(px);
    let qy = absF64(py);
    const dotK = 2.0 * @min(kx * qx + ky * qy, 0.0);
    qx -= dotK * kx;
    qy -= dotK * ky;
    const clampedX = clampF64(qx, -kz * r, kz * r);
    const dx = qx - clampedX;
    const dy = qy - r;
    const d = @sqrt(dx * dx + dy * dy);
    return if (dy < 0.0) -d else d;
}

/// Evaluate SDF for any Cytoscape `NodeShapeKind` at local coordinates `(px, py)` with `(w, h, cornerRadius)`.
pub fn evalNodeShapeSdf(kind: NodeShapeKind, px: f64, py: f64, w: f64, h: f64, cornerRadius: f64): f64 {
    const hw = @max(w * 0.5, EPSILON);
    const hh = @max(h * 0.5, EPSILON);
    switch (kind) {
        NodeShapeKind.Ellipse => {
            // Normalize into unit circle space and scale back
            const nx = px / hw;
            const ny = py / hh;
            return (@sqrt(nx * nx + ny * ny) - 1.0) * @min(hw, hh);
        },
        NodeShapeKind.Rectangle => return sdfBox(px, py, hw, hh),
        NodeShapeKind.RoundRectangle, NodeShapeKind.BottomRoundRectangle => {
            const r = if (cornerRadius >= 0.0) cornerRadius else @min(w / 4.0, h / 4.0, 8.0);
            return sdfRoundBox(px, py, hw, hh, r);
        },
        NodeShapeKind.Diamond, NodeShapeKind.RoundDiamond => return sdfDiamond(px, py, hw, hh),
        NodeShapeKind.Hexagon, NodeShapeKind.RoundHexagon => return sdfHexagon(px, py, @min(hw, hh)),
        else => return sdfBox(px, py, hw, hh),
    }
}

/// Smooth anti-aliased alpha coverage from SDF distance `d` and pixel feather width `aaWidth`.
pub fn sdfAlphaCoverage(d: f64, aaWidth: f64): f64 {
    const w = @max(aaWidth, 1e-4);
    const t = clampF64((0.5 * w - d) / w, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t); // smoothstep
}

// ---------------------------------------------------------------------------
// WebGL Instanced Render Batch Structures
// ---------------------------------------------------------------------------

pub struct WebGlNodeInstance {
    pub x: f32 = 0.0,
    pub y: f32 = 0.0,
    pub w: f32 = 30.0,
    pub h: f32 = 30.0,
    pub color: [4]f32 = .{ 0.6, 0.6, 0.6, 1.0 },
    pub borderColor: [4]f32 = .{ 0.0, 0.0, 0.0, 1.0 },
    pub borderWidth: f32 = 0.0,
    pub shapeCode: u32 = 0,
    pub atlasRect: AtlasRect = AtlasRect{},
}

pub struct WebGlEdgeInstance {
    pub x1: f32 = 0.0,
    pub y1: f32 = 0.0,
    pub cx: f32 = 0.0,
    pub cy: f32 = 0.0,
    pub x2: f32 = 0.0,
    pub y2: f32 = 0.0,
    pub width: f32 = 3.0,
    pub color: [4]f32 = .{ 0.6, 0.6, 0.6, 1.0 },
    pub isCurved: bool = false,
}

pub struct WebGlRenderBatch {
    pub nodes: ManagedVec<WebGlNodeInstance> = ManagedVec<WebGlNodeInstance>.init(std.heap.page_allocator),
    pub edges: ManagedVec<WebGlEdgeInstance> = ManagedVec<WebGlEdgeInstance>.init(std.heap.page_allocator),
    pub projMatrix: [9]f32 = .{ 1, 0, 0, 0, 1, 0, 0, 0, 1 },
    pub drawCalls: usize = 0,

    pub static fn init(): WebGlRenderBatch {
        return WebGlRenderBatch{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.nodes.deinit();
        _.edges.deinit();
    }

    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.edges.clearRetainingCapacity();
        _.drawCalls = 0;
    }

    /// Build column-major 3x3 orthographic clip-space projection matrix for viewport `(width, height, zoom, pan)`.
    pub fn setViewportTransform(*_, width: f64, height: f64, zoom: f64, pan: Point) {
        const sx = @as(f32, (2.0 * zoom) / @max(width, 1.0));
        const sy = @as(f32, (-2.0 * zoom) / @max(height, 1.0));
        const tx = @as(f32, (2.0 * pan.x) / @max(width, 1.0) - 1.0);
        const ty = @as(f32, 1.0 - (2.0 * pan.y) / @max(height, 1.0));
        _.projMatrix = .{
            sx,  0.0, 0.0,
            0.0, sy,  0.0,
            tx,  ty,  1.0,
        };
    }

    pub fn pushNode(*_, allocator: std.mem.Allocator, inst: WebGlNodeInstance): !void {
        if (_.nodes.capacity() == 0 && _.nodes.length() == 0) _.nodes.alloc = allocator;
        try _.nodes.push(inst);
    }

    pub fn pushEdge(*_, allocator: std.mem.Allocator, inst: WebGlEdgeInstance): !void {
        if (_.edges.capacity() == 0 && _.edges.length() == 0) _.edges.alloc = allocator;
        try _.edges.push(inst);
    }

    /// Convert RgbaColor to normalized float4 [0..1] for GPU uniforms/attributes.
    pub static fn colorToFloat4(c: RgbaColor): [4]f32 {
        return .{
            @as(f32, @floatFromInt(c.r)) / 255.0,
            @as(f32, @floatFromInt(c.g)) / 255.0,
            @as(f32, @floatFromInt(c.b)) / 255.0,
            @as(f32, c.a),
        };
    }
}
