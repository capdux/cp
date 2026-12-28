#version 450

layout(push_constant) uniform ImagePush {
    vec4 rect;        // x, y, w, h (scaled framebuffer pixels)
    vec4 clip_rect;   // cx, cy, cw, ch
    vec4 clip_radii;  // tl, tr, br, bl clip radii
    vec4 uv;          // u0, v0, u1, v1
    vec4 tint;        // r, g, b, a
    vec4 viewport_ex; // x = fb_w, y = fb_h, z = is_bgra (0 or 1), w = 0
} pc;

layout(location = 0) out vec2 v_uv;

const vec2 kCorners[6] = vec2[6](
    vec2(0.0, 0.0),
    vec2(1.0, 0.0),
    vec2(1.0, 1.0),
    vec2(0.0, 0.0),
    vec2(1.0, 1.0),
    vec2(0.0, 1.0)
);

void main() {
    vec2 corner = kCorners[gl_VertexIndex];
    vec2 px = pc.rect.xy + corner * pc.rect.zw;
    vec2 ndc = (px / max(pc.viewport_ex.xy, vec2(1.0))) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);
    v_uv = mix(pc.uv.xy, pc.uv.zw, corner);
}
