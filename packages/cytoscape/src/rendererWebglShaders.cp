// Cytoscape WebGL Shader Sources, Render Pass Planner, Hit-Pick ID Encoding, and FXAA Upscaler Config
// Ported from cytoscape/src/extensions/renderer/canvas/webgl/{shader-sdf, fxaa-upscaler, drawing-redraw-webgl}.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";
import { RgbaColor } from "./colors.cp";

pub enum RenderPassKind {
    Background,
    Underlay,
    Edges,
    Nodes,
    Labels,
    Overlay,
    FxaaPostProcess,
}

pub struct FxaaConfig {
    pub enabled: bool = true,
    pub edgeThresholdMin: f32 = 0.0312,
    pub edgeThresholdMax: f32 = 0.125,
    pub subpixelQuality: f32 = 0.75,
    pub pixelRatio: f32 = 1.0,
}

pub struct WebGlRenderPass {
    pub kind: RenderPassKind,
    pub instanceCount: usize = 0,
    pub enabled: bool = true,
    pub blendPremultiplied: bool = true,
}

pub struct WebGlPassPlanner {
    pub passes: ManagedVec<WebGlRenderPass> = ManagedVec<WebGlRenderPass>.init(std.heap.page_allocator),
    pub fxaa: FxaaConfig = FxaaConfig{},

    pub static fn init(): WebGlPassPlanner {
        return WebGlPassPlanner{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.passes.deinit();
    }

    pub fn planStandardFrame(*_, allocator: std.mem.Allocator, nodeCount: usize, edgeCount: usize, labelCount: usize): !void {
        _.passes.clearRetainingCapacity();
        if (_.passes.capacity() == 0 && _.passes.length() == 0) _.passes.alloc = allocator;
        try _.passes.push(WebGlRenderPass{ kind: RenderPassKind.Background, instanceCount: 1 });
        if (edgeCount > 0) {
            try _.passes.push(WebGlRenderPass{ kind: RenderPassKind.Edges, instanceCount: edgeCount });
        }
        if (nodeCount > 0) {
            try _.passes.push(WebGlRenderPass{ kind: RenderPassKind.Nodes, instanceCount: nodeCount });
        }
        if (labelCount > 0) {
            try _.passes.push(WebGlRenderPass{ kind: RenderPassKind.Labels, instanceCount: labelCount });
        }
        if (_.fxaa.enabled) {
            try _.passes.push(WebGlRenderPass{ kind: RenderPassKind.FxaaPostProcess, instanceCount: 1 });
        }
    }

    pub fn totalPasses(): usize {
        return _.passes.items.len;
    }
}

/// Encode an element index (1-based; 0 = background) into a 24-bit RGB hit-pick color for GPU picking.
pub fn encodePickIdColor(elemIdx: usize): RgbaColor {
    const id: u32 = @as(u32, @truncate(elemIdx + 1));
    return RgbaColor{
        r: @as(u8, @truncate(id & 0xFF)),
        g: @as(u8, @truncate((id >> 8) & 0xFF)),
        b: @as(u8, @truncate((id >> 16) & 0xFF)),
        a: 1.0,
    };
}

/// Decode a 24-bit RGB hit-pick color back to an element index (or null for background 0).
pub fn decodePickIdColor(c: RgbaColor): usize? {
    const id: u32 = @as(u32, c.r) | (@as(u32, c.g) << 8) | (@as(u32, c.b) << 16);
    if (id == 0) return null;
    return @as(usize, id - 1);
}

pub const SDF_NODE_VERTEX_SHADER: []const u8 =
    "#version 300 es\n" ++
    "precision highp float;\n" ++
    "layout(location = 0) in vec2 a_quadPos;\n" ++
    "layout(location = 1) in vec4 a_bounds;\n" ++
    "layout(location = 2) in vec4 a_color;\n" ++
    "layout(location = 3) in vec4 a_borderColor;\n" ++
    "layout(location = 4) in float a_borderWidth;\n" ++
    "uniform mat3 u_projMatrix;\n" ++
    "out vec2 v_local;\n" ++
    "out vec4 v_color;\n" ++
    "out vec4 v_borderColor;\n" ++
    "out float v_borderWidth;\n" ++
    "void main() {\n" ++
    "  vec2 world = a_bounds.xy + a_quadPos * a_bounds.zw * 0.5;\n" ++
    "  vec3 clip = u_projMatrix * vec3(world, 1.0);\n" ++
    "  gl_Position = vec4(clip.xy, 0.0, 1.0);\n" ++
    "  v_local = a_quadPos;\n" ++
    "  v_color = a_color;\n" ++
    "  v_borderColor = a_borderColor;\n" ++
    "  v_borderWidth = a_borderWidth;\n" ++
    "}\n";

pub const SDF_NODE_FRAGMENT_SHADER: []const u8 =
    "#version 300 es\n" ++
    "precision highp float;\n" ++
    "in vec2 v_local;\n" ++
    "in vec4 v_color;\n" ++
    "in vec4 v_borderColor;\n" ++
    "in float v_borderWidth;\n" ++
    "out vec4 outColor;\n" ++
    "void main() {\n" ++
    "  float d = length(v_local) - 1.0;\n" ++
    "  float aa = fwidth(d);\n" ++
    "  float fillAlpha = 1.0 - smoothstep(-aa, aa, d);\n" ++
    "  if (fillAlpha <= 0.001) discard;\n" ++
    "  outColor = vec4(v_color.rgb, v_color.a * fillAlpha);\n" ++
    "}\n";
