#version 450

layout(set = 0, binding = 0) uniform sampler2D u_tex;

layout(push_constant) uniform ImagePush {
    vec4 rect;        // x, y, w, h
    vec4 clip_rect;   // cx, cy, cw, ch
    vec4 clip_radii;  // tl, tr, br, bl
    vec4 uv;          // u0, v0, u1, v1
    vec4 tint;        // r, g, b, a
    vec4 viewport_ex; // x = fb_w, y = fb_h, z = is_bgra (0 or 1), w = 0
} pc;

layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 out_color;

float rbox_sdf(vec2 p, vec2 b, float r) {
    float rr = clamp(r, 0.0, min(b.x, b.y));
    vec2 q = abs(p) - (b - vec2(rr));
    vec2 m = max(q, vec2(0.0));
    float in_d = min(max(q.x, q.y), 0.0);
    return length(m) + in_d - rr;
}

float clip_coverage(vec2 p, vec4 crect, vec4 cradii) {
    if (crect.x == 0.0 && crect.y == 0.0 && crect.z == 0.0 && crect.w == 0.0) {
        return 1.0;
    }
    if (crect.z <= 0.0 || crect.w <= 0.0) {
        return 0.0;
    }
    if (p.x < crect.x || p.x >= crect.x + crect.z || p.y < crect.y || p.y >= crect.y + crect.w) {
        return 0.0;
    }
    float max_r = max(max(cradii.x, cradii.y), max(cradii.z, cradii.w));
    if (max_r <= 0.01) {
        return 1.0;
    }
    vec2 h = crect.zw * 0.5;
    vec2 l = p - (crect.xy + h);
    float r = (l.x < 0.0) ? ((l.y < 0.0) ? cradii.x : cradii.w)
                          : ((l.y < 0.0) ? cradii.y : cradii.z);
    float d = rbox_sdf(l, h, r);
    return clamp(0.5 - d, 0.0, 1.0);
}

void main() {
    vec2 p = gl_FragCoord.xy;
    float c_cov = clip_coverage(p, pc.clip_rect, pc.clip_radii);
    if (c_cov <= 0.0001) {
        discard;
    }

    vec4 texel = texture(u_tex, v_uv);
    if (pc.viewport_ex.z > 0.5) {
        texel = texel.bgra;
    }

    vec3 rgb = texel.rgb * pc.tint.rgb;
    float a = texel.a * pc.tint.a * c_cov;
    if (a <= 0.0001) {
        discard;
    }
    out_color = vec4(rgb, a);
}
