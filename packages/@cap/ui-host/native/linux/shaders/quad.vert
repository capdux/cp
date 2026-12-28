#version 450

struct GpuQuad {
    vec4  rect;        // x, y, w, h (scaled framebuffer pixels)
    vec4  clip_rect;   // cx, cy, cw, ch (all 0 = no clip)
    vec4  clip_radii;  // tl, tr, br, bl clip radii
    vec4  radii;       // tl, tr, br, bl quad corner radii
    vec4  fill;        // linear premultiplied RGBA
    vec4  second_ink;  // linear premultiplied RGBA (border or gradient end)
    vec4  extra;       // border_w, shad0, 0, 0
    uvec4 meta;        // kind, flags, 0, 0
};

layout(std430, set = 0, binding = 0) readonly buffer QuadBuffer {
    GpuQuad quads[];
};

layout(push_constant) uniform QuadPush {
    vec4 viewport; // xy = (fb_w, fb_h)
} pc;

layout(location = 0) flat out uint v_inst;

const vec2 kCorners[6] = vec2[6](
    vec2(0.0, 0.0),
    vec2(1.0, 0.0),
    vec2(1.0, 1.0),
    vec2(0.0, 0.0),
    vec2(1.0, 1.0),
    vec2(0.0, 1.0)
);

void main() {
    GpuQuad q = quads[gl_InstanceIndex];
    vec2 corner = kCorners[gl_VertexIndex];
    // Expand by 1px margin for smooth anti-aliased SDF edge coverage
    vec2 px = (q.rect.xy - vec2(1.0)) + corner * (q.rect.zw + vec2(2.0));
    vec2 ndc = (px / max(pc.viewport.xy, vec2(1.0))) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);
    v_inst = uint(gl_InstanceIndex);
}
