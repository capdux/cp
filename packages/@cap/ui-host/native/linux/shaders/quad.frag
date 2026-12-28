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

layout(location = 0) flat in uint v_inst;
layout(location = 0) out vec4 out_color;

const uint UI_QUAD_RECT       = 0u;
const uint UI_QUAD_VIBRANCY   = 1u;
const uint UI_QUAD_GLASS      = 2u;
const uint UI_QUAD_GLASS_PILL = 3u;
const uint UI_QUAD_GLOW       = 4u;
const uint UI_QUAD_GRADIENT   = 5u;

const uint UI_QUAD_SQUIRCLE   = 1u;
const uint UI_QUAD_FROST      = 16u;

float rbox_sdf(vec2 p, vec2 b, float r, bool squircle) {
    float rr = clamp(r, 0.0, min(b.x, b.y));
    vec2 q = abs(p) - (b - vec2(rr));
    vec2 m = max(q, vec2(0.0));
    float out_d;
    if (squircle && rr > 0.5 && m.x > 0.0 && m.y > 0.0) {
        vec2 n = m / rr;
        vec2 n2 = n * n;
        out_d = pow(n2.x * n2.x + n2.y * n2.y, 0.25) * rr;
    } else {
        out_d = length(m);
    }
    float in_d = min(max(q.x, q.y), 0.0);
    return out_d + in_d - rr;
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
    float d = rbox_sdf(l, h, r, false);
    return clamp(0.5 - d, 0.0, 1.0);
}

vec3 lin_to_srgb(vec3 lin) {
    vec3 c = clamp(lin, 0.0, 1.0);
    vec3 lo = c * 12.92;
    vec3 hi = 1.055 * pow(max(c, vec3(1e-6)), vec3(1.0 / 2.4)) - 0.055;
    return mix(lo, hi, step(vec3(0.0031308), c));
}

void main() {
    GpuQuad q = quads[v_inst];
    vec2 p = gl_FragCoord.xy;

    float c_cov = clip_coverage(p, q.clip_rect, q.clip_radii);
    if (c_cov <= 0.0001) {
        discard;
    }

    vec2 h = q.rect.zw * 0.5;
    vec2 l = p - (q.rect.xy + h);
    float r = (l.x < 0.0) ? ((l.y < 0.0) ? q.radii.x : q.radii.w)
                          : ((l.y < 0.0) ? q.radii.y : q.radii.z);

    uint kind = q.meta.x;
    uint flags = q.meta.y;
    bool squircle = (flags & UI_QUAD_SQUIRCLE) != 0u;
    float dist = rbox_sdf(l, h, r, squircle);
    float cov = clamp(0.5 - dist, 0.0, 1.0) * c_cov;
    if (cov <= 0.0001) {
        discard;
    }

    float border_w = q.extra.x;
    float shad0 = q.extra.y;
    bool is_glass = (kind == UI_QUAD_GLASS || kind == UI_QUAD_GLASS_PILL ||
                     kind == UI_QUAD_VIBRANCY || (flags & UI_QUAD_FROST) != 0u);

    if (kind == UI_QUAD_GRADIENT) {
        float t = (shad0 >= 0.5)
            ? clamp((p.y - q.rect.y) / max(q.rect.w, 1e-4), 0.0, 1.0)
            : clamp((p.x - q.rect.x) / max(q.rect.z, 1e-4), 0.0, 1.0);
        vec4 col = mix(q.fill, q.second_ink, t);
        float a = clamp(col.a, 0.0, 1.0);
        vec3 srgb = (a > 1e-5) ? lin_to_srgb(col.rgb / a) : vec3(0.0);
        out_color = vec4(srgb, a * cov);
        return;
    }

    if (kind == UI_QUAD_GLOW) {
        vec2 n = l / max(h, vec2(1e-4));
        float g = exp(-2.5 * dot(n, n));
        float a = clamp(q.fill.a, 0.0, 1.0);
        vec3 srgb = (a > 1e-5) ? lin_to_srgb(q.fill.rgb / a) : vec3(0.0);
        out_color = vec4(srgb, a * g * cov);
        return;
    }

    if (is_glass) {
        float fa = clamp(q.fill.a, 0.0, 1.0);
        vec3 fill_lin = (fa > 1e-5) ? (q.fill.rgb / fa) : vec3(0.0);
        float sheen = 0.06 * clamp(1.0 - (p.y - q.rect.y) / max(q.rect.w, 1.0), 0.0, 1.0);
        vec3 glass_lin = clamp(fill_lin + vec3(sheen), 0.0, 1.0);
        float out_a = clamp(fa + 0.08, 0.0, 1.0);
        if (border_w > 0.0 && dist > -border_w && q.second_ink.a > 0.0) {
            float rim_a = clamp(q.second_ink.a, 0.0, 1.0);
            vec3 rim_lin = q.second_ink.rgb / max(rim_a, 1e-5);
            glass_lin = mix(glass_lin, rim_lin, rim_a);
            out_a = max(out_a, rim_a);
        }
        out_color = vec4(lin_to_srgb(glass_lin), out_a * cov);
        return;
    }

    if (border_w > 0.0 && dist > -border_w && q.second_ink.a > 0.0) {
        float inner_cov = clamp(-dist - border_w + 0.5, 0.0, 1.0);
        vec4 premul = q.fill * inner_cov + q.second_ink * (1.0 - inner_cov);
        float a = clamp(premul.a, 0.0, 1.0);
        vec3 srgb = (a > 1e-5) ? lin_to_srgb(premul.rgb / a) : vec3(0.0);
        out_color = vec4(srgb, a * cov);
    } else {
        float a = clamp(q.fill.a, 0.0, 1.0);
        vec3 srgb = (a > 1e-5) ? lin_to_srgb(q.fill.rgb / a) : vec3(0.0);
        out_color = vec4(srgb, a * cov);
    }
}
