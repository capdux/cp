// Origin: Ported from _ref/blood/pkg/ui/abi.blood and _ref/blood/pkg/ui/gpu/abi.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Core geometry/identity, sRGB linear Color (reusing `cap:color`), Theme tokens, Glass/Corner/Image
// ABI descriptors, `@c struct` GPU frame instance records, C/Metal header emission, and `FrameBuffers`.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { srgbToLinear, linearToSrgb } from "cap:color";
import { ClipRect, ClipIndex, NO_CLIP, MAX_CLIPS, CLIP_INDEX_SLOTS, sameF32x4Bits, sameClipBits, clipHash } from "./clipIndex.cp";

export { ClipRect, ClipIndex, NO_CLIP, MAX_CLIPS, CLIP_INDEX_SLOTS, sameF32x4Bits, sameClipBits, clipHash };

// --- Core Geometry, Sanitizers & Hierarchical Identity ---

pub const NO_NODE: u32 = 4294967295;
pub const MAX_LAYOUT_F32: f32 = 1.0e30;
pub const PAINT_HALF_MAX: f32 = 65504.0;

@inline pub fn isFiniteF32(v: f32): bool { return !std.math.isNan(v) && !std.math.isInf(v); }
@inline pub fn clamp01(x: f32): f32 { return if (!(x > 0.0)) 0.0 else if (x >= 1.0) 1.0 else x; }
@inline pub fn nonnegF32(v: f32): f32 { return if (!isFiniteF32(v) || !(v > 0.0)) 0.0 else if (v > MAX_LAYOUT_F32) MAX_LAYOUT_F32 else v; }
@inline pub fn minF32(a: f32, b: f32): f32 { return if (a < b) a else b; }
@inline pub fn maxF32(a: f32, b: f32): f32 { return if (a > b) a else b; }
@inline pub fn absF32(v: f32): f32 { return if (v < 0.0) -v else v; }

pub enum Axis { Row, Col }

pub struct Id {
    bits: u64 = 0,

    static fn root(): Id { return Id{ bits: 14695981039346656037 }; }
    static fn none(): Id { return Id{ bits: 0 }; }
    fn isNone(): bool { return _.bits == 0; }
    fn eql(other: Id): bool { return _.bits == other.bits; }
    fn child(name: string): Id { return stepKey(_, avalanche(1, hashBytesSlice(name))); }
    fn childBytes(name: []const u8): Id { return stepKey(_, avalanche(1, hashBytesSlice(name))); }
    fn index(at: u64): Id { return stepKey(_, avalanche(2, at)); }
}

pub const NO_KEY: Id = Id{ bits: 0 };
pub const ROOT_KEY: Id = Id{ bits: 14695981039346656037 };

fn splitmixMix(z_in: u64): u64 {
    let z = (z_in ^ (z_in >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

fn avalanche(tag: u64, h: u64): u64 {
    const gamma: u64 = 0x9e3779b97f4a7c15;
    return splitmixMix((h ^ (tag *% gamma)) +% gamma);
}

fn stepKey(parent: Id, local_hash: u64): Id {
    const bits: u64 = std.math.rotl(u64, parent.bits, 13) ^ local_hash;
    return Id{ bits: if (bits == 0) 1 else bits };
}

fn loadU64Le(b: []const u8, off: usize): u64 {
    return (b[off] as u64) | ((b[off + 1] as u64) << 8) | ((b[off + 2] as u64) << 16)
        | ((b[off + 3] as u64) << 24) | ((b[off + 4] as u64) << 32) | ((b[off + 5] as u64) << 40)
        | ((b[off + 6] as u64) << 48) | ((b[off + 7] as u64) << 56);
}

fn loadU32Le(b: []const u8, off: usize): u32 {
    return (b[off] as u32) | ((b[off + 1] as u32) << 8) | ((b[off + 2] as u32) << 16) | ((b[off + 3] as u32) << 24);
}

fn wyFold(a: u64, b: u64, n: u64): u64 {
    const x: u64 = a ^ 0xa076_1d64_78bd_642f;
    const y: u64 = (b ^ n) ^ 0xa076_1d64_78bd_642f;
    const wide: u128 = (x as u128) * (y as u128);
    return ((wide >> 64) as u64) ^ (wide as u64);
}

pub fn hashBytesSlice(b: []const u8): u64 {
    const n: usize = b.len;
    const n64: u64 = n as u64;
    if (n >= 8) {
        if (n <= 16) return wyFold(loadU64Le(b, 0), loadU64Le(b, n - 8), n64);
        let h: u64 = wyFold(loadU64Le(b, 0), loadU64Le(b, 8), n64);
        let at: usize = 16;
        while (at <= n - 8) : (at += 8) { h = wyFold(h ^ loadU64Le(b, at), at as u64, n64); }
        if (at < n) h = wyFold(h ^ loadU64Le(b, n - 8), at as u64, n64);
        return h;
    } else if (n >= 4) {
        const k0: u32 = loadU32Le(b, 0);
        const hi: u64 = loadU32Le(b, n - 4) as u64;
        return (hi << 32) ^ ((k0 as u64) +% hi +% n64);
    } else if (n == 0) {
        return 0;
    }
    return (b[0] as u64) | ((b[n >> 1] as u64) << 8) | ((b[n - 1] as u64) << 16) | (n64 << 24);
}

pub fn key(name: string): Id { return ROOT_KEY.child(name); }
@inline pub fn utf8IsLead(b: u8): bool { return (b & 0xC0) != 0x80; }

pub struct RectPair { first: Rect, rest: Rect }

pub struct Rect {
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = 0.0,
    h: f32 = 0.0,

    static fn init(x: f32, y: f32, w: f32, h: f32): Rect { return Rect{ x: x, y: y, w: w, h: h }; }
    static fn zero(): Rect { return Rect{ x: 0.0, y: 0.0, w: 0.0, h: 0.0 }; }
    fn eql(other: Rect): bool { return _.x == other.x && _.y == other.y && _.w == other.w && _.h == other.h; }
    fn right(): f32 { return _.x + _.w; }
    fn bottom(): f32 { return _.y + _.h; }
    fn offset(dx: f32, dy: f32): Rect { return Rect{ x: _.x + dx, y: _.y + dy, w: _.w, h: _.h }; }
    fn inset(pad: f32): Rect { return _.insetXy(pad, pad); }
    fn withW(w: f32): Rect { return Rect{ x: _.x, y: _.y, w: nonnegF32(w), h: _.h }; }
    fn withH(h: f32): Rect { return Rect{ x: _.x, y: _.y, w: _.w, h: nonnegF32(h) }; }

    fn contains(px: f32, py: f32): bool {
        if (!finiteRect(_) || !isFiniteF32(px) || !isFiniteF32(py) || !(_.w > 0.0 && _.h > 0.0)) return false;
        return px >= _.x && (px as f64) < (_.x as f64) + (_.w as f64)
            && py >= _.y && (py as f64) < (_.y as f64) + (_.h as f64);
    }

    fn insetXy(px: f32, py: f32): Rect {
        const ix: f32 = if (isFiniteF32(px)) px else 0.0;
        const iy: f32 = if (isFiniteF32(py)) py else 0.0;
        const nx: f32 = _.x + ix;
        const ny: f32 = _.y + iy;
        return Rect{
            x: if (isFiniteF32(nx)) nx else 0.0,
            y: if (isFiniteF32(ny)) ny else 0.0,
            w: nonnegF32(nonnegF32(_.w) - 2.0 * ix),
            h: nonnegF32(nonnegF32(_.h) - 2.0 * iy),
        };
    }

    fn splitLeft(want_w: f32, gap: f32): RectPair {
        const span = nonnegF32(_.w);
        const head = minF32(nonnegF32(want_w), span);
        const used = minF32(head + nonnegF32(gap), span);
        return RectPair{ first: Rect{ x: _.x, y: _.y, w: head, h: _.h }, rest: Rect{ x: _.x + used, y: _.y, w: span - used, h: _.h } };
    }

    fn splitTop(want_h: f32, gap: f32): RectPair {
        const span = nonnegF32(_.h);
        const head = minF32(nonnegF32(want_h), span);
        const used = minF32(head + nonnegF32(gap), span);
        return RectPair{ first: Rect{ x: _.x, y: _.y, w: _.w, h: head }, rest: Rect{ x: _.x, y: _.y + used, w: _.w, h: span - used } };
    }
}

@inline pub fn emptyClip(): Rect { return Rect{ x: -1.0, y: -1.0, w: 0.0, h: 0.0 }; }
@inline pub fn isNoClip(r: Rect): bool { return r.x == 0.0 && r.y == 0.0 && r.w == 0.0 && r.h == 0.0; }
@inline pub fn finiteRect(r: Rect): bool { return isFiniteF32(r.x) && isFiniteF32(r.y) && isFiniteF32(r.w) && isFiniteF32(r.h); }

pub fn sameRectBits(a: Rect, b: Rect): bool {
    return sameF32x4Bits([a.x, a.y, a.w, a.h], [b.x, b.y, b.w, b.h]);
}

pub fn clipTo(clip: Rect, area: Rect): Rect {
    const a = if (isNoClip(clip)) area else clip;
    if (!finiteRect(a) || !finiteRect(area) || !(a.w > 0.0 && a.h > 0.0 && area.w > 0.0 && area.h > 0.0)) return emptyClip();
    const x0 = maxF32(a.x, area.x);
    const y0 = maxF32(a.y, area.y);
    const a_r = (a.x as f64) + (a.w as f64);
    const area_r = (area.x as f64) + (area.w as f64);
    const a_b = (a.y as f64) + (a.h as f64);
    const area_b = (area.y as f64) + (area.h as f64);
    const w: f32 = @floatCast((if (a_r < area_r) a_r else area_r) - (x0 as f64));
    const h: f32 = @floatCast((if (a_b < area_b) a_b else area_b) - (y0 as f64));
    return if (isFiniteF32(w) && isFiniteF32(h) && w > 0.0 && h > 0.0) Rect{ x: x0, y: y0, w: w, h: h } else emptyClip();
}

pub fn snappedEdge(v: f32): i64 {
    if (std.math.isNan(v)) return 0;
    const d: f64 = if (v < 0.0) (v as f64) - 0.5 else (v as f64) + 0.5;
    if (d <= -9.223372036854774e18) return -9223372036854774784;
    if (d >= 9.223372036854774e18) return 9223372036854774784;
    return d as i64;
}

// --- Linear sRGB Color (reusing `cap:color`) & Theme ---

@inline pub fn linearToSrgbU8(v: f32): u8 { return linearToSrgb(clamp01(v) as f64); }
@inline pub fn srgbU8ToLinearF32(c: u8): f32 {
    if (c == 0) return 0.0;
    if (c == 255) return 1.0;
    return @floatCast(srgbToLinear(c));
}
@inline pub fn rgbBytes(rgb: u32): [3]u8 { return [((rgb >> 16) & 255) as u8, ((rgb >> 8) & 255) as u8, (rgb & 255) as u8]; }

fn blendSrgbChannel(bg_lin: f32, fg_lin: f32, t: f32): u8 {
    const mixed: f32 = (linearToSrgbU8(bg_lin) as f32) * (1.0 - t) + (linearToSrgbU8(fg_lin) as f32) * t;
    if (mixed <= 0.0) return 0;
    if (mixed >= 255.0) return 255;
    return (mixed + 0.5) as u8;
}

pub struct Color {
    r: f32 = 0.0,
    g: f32 = 0.0,
    b: f32 = 0.0,
    a: f32 = 0.0,

    static fn clear(): Color { return Color{}; }
    static fn srgb(r: u8, g: u8, b: u8, a: f32): Color {
        return Color{ r: srgbU8ToLinearF32(r), g: srgbU8ToLinearF32(g), b: srgbU8ToLinearF32(b), a: a };
    }
    static fn fromRgb(rgb: u32, a: f32): Color {
        const bytes = rgbBytes(rgb);
        return Color.srgb(bytes[0], bytes[1], bytes[2], a);
    }
    fn eql(other: Color): bool { return _.r == other.r && _.g == other.g && _.b == other.b && _.a == other.a; }
    fn withAlpha(a: f32): Color { return Color{ r: _.r, g: _.g, b: _.b, a: a }; }
    fn scaleAlpha(factor: f32): Color {
        const f = clamp01(factor);
        return Color{ r: _.r, g: _.g, b: _.b, a: if (f == 0.0) 0.0 else _.a * f };
    }

    fn hashBits(): u64 {
        const br: u32 = @bitCast(_.r);
        const bg: u32 = @bitCast(_.g);
        const bb: u32 = @bitCast(_.b);
        const ba: u32 = @bitCast(_.a);
        let h: u64 = (0x9E37_79B9_7F4A_7C15 ^ (br as u64)) *% 0xBF58_476D_1CE4_E5B9;
        h = (h ^ (bg as u64)) *% 0x94D0_49BB_1331_11EB;
        h = (h ^ (bb as u64)) *% 0xBF58_476D_1CE4_E5B9;
        h = (h ^ (ba as u64)) *% 0x94D0_49BB_1331_11EB;
        return h ^ (h >> 31);
    }

    static fn overSrgb(bg: Color, fg: Color, alpha: f32): Color {
        const t = clamp01(alpha);
        return Color{
            r: srgbU8ToLinearF32(blendSrgbChannel(bg.r, fg.r, t)),
            g: srgbU8ToLinearF32(blendSrgbChannel(bg.g, fg.g, t)),
            b: srgbU8ToLinearF32(blendSrgbChannel(bg.b, fg.b, t)),
            a: bg.a,
        };
    }

    static fn mixSrgb(a: Color, b: Color, t: f32): Color {
        const u = clamp01(t);
        const rgb = Color.overSrgb(a, b, u);
        const alpha: f32 = if (u == 0.0) a.a else if (u == 1.0) b.a else a.a * (1.0 - u) + b.a * u;
        return Color{ r: rgb.r, g: rgb.g, b: rgb.b, a: alpha };
    }
}

pub enum ThemeKind { Dark, Light }

pub struct Theme {
    bg: Color,
    surface: Color,
    border: Color,
    text: Color,
    muted: Color,
    subtle: Color,
    accent: Color,

    static fn dark(): Theme {
        return Theme{
            bg: Color.fromRgb(0x111113, 1.0), surface: Color.fromRgb(0x18181b, 1.0),
            border: Color.fromRgb(0x27272a, 1.0), text: Color.fromRgb(0xf4f4f5, 1.0),
            muted: Color.fromRgb(0xa1a1aa, 1.0), subtle: Color.fromRgb(0x71717a, 1.0),
            accent: Color.fromRgb(0xdc2626, 1.0),
        };
    }

    static fn light(): Theme {
        return Theme{
            bg: Color.fromRgb(0xffffff, 1.0), surface: Color.fromRgb(0xf4f4f5, 1.0),
            border: Color.fromRgb(0xe4e4e7, 1.0), text: Color.fromRgb(0x18181b, 1.0),
            muted: Color.fromRgb(0x52525b, 1.0), subtle: Color.fromRgb(0x71717a, 1.0),
            accent: Color.fromRgb(0xdc2626, 1.0),
        };
    }

    static fn forKind(kind: ThemeKind): Theme {
        return if (kind == ThemeKind.Dark) Theme.dark() else Theme.light();
    }
}

// --- Surface, Corner, Glass, Gradient & External Texture ABI ---

pub enum Glass { Flat, Surface, Pill }
pub enum CornerShape { Sharp, Rounded, Squircle, Capsule, Circle }
pub enum TextAlign { Left, Center, Right }
pub enum TextTrim { None, Cap }

pub struct Gradient {
    start_color: Color,
    end_color: Color,
    vertical: bool = false,
    rim_alpha: f32 = 0.0,

    fn eql(other: Gradient): bool {
        return _.start_color.eql(other.start_color) && _.end_color.eql(other.end_color)
            && _.vertical == other.vertical && _.rim_alpha == other.rim_alpha;
    }
}

pub struct GlassRim {
    width: f32 = 0.5,
    glow_spread: f32 = 4.0,
    glow: f32 = 0.0,
    prism: f32 = 0.0,
    sheen: f32 = 0.6,
    corner: f32 = 0.5,
    wash: f32 = 0.0,

    static fn defaultRim(): GlassRim { return GlassRim{}; }
    fn eql(other: GlassRim): bool {
        return _.width == other.width && _.glow_spread == other.glow_spread && _.glow == other.glow
            && _.prism == other.prism && _.sheen == other.sheen && _.corner == other.corner && _.wash == other.wash;
    }
}

pub enum GlassStyle: u32 { Regular = 0, Clear = 1 }
pub enum GlassAppearance: u32 { Dark = 0, Light = 1 }

/// Native window glass backdrop (`blood_ui_set_glass`): 28 bytes, align 4.
pub @c struct GlassKnobs {
    glass_opacity: f32,
    frost_opacity: f32,
    tint_alpha: f32,
    corner_radius: f32,
    tint_rgb: u32,
    style: u32,
    appearance: u32,

    static fn off(): GlassKnobs {
        return GlassKnobs{
            glass_opacity: 0.0, frost_opacity: 0.0, tint_alpha: 0.0, corner_radius: 0.0,
            tint_rgb: 0, style: GlassStyle.Regular as u32, appearance: GlassAppearance.Dark as u32,
        };
    }

    static fn glass(style: GlassStyle, radius: f32): GlassKnobs {
        return GlassKnobs{
            glass_opacity: 1.0, frost_opacity: 0.0, tint_alpha: 0.0, corner_radius: radius,
            tint_rgb: 0, style: style as u32, appearance: GlassAppearance.Dark as u32,
        };
    }
}

pub const CAP_ROUND: u32 = 1;
pub const CAP_DASH: u32 = 16;
pub const STROKE_OVERLAY: u32 = 4;

pub struct CornerRadii {
    tl: f32 = 0.0,
    tr: f32 = 0.0,
    br: f32 = 0.0,
    bl: f32 = 0.0,

    static fn init(tl: f32, tr: f32, br: f32, bl: f32): CornerRadii { return CornerRadii{ tl: tl, tr: tr, br: br, bl: bl }; }
    static fn zero(): CornerRadii { return CornerRadii{}; }
    static fn fromArray(a: [4]f32): CornerRadii { return CornerRadii{ tl: a[0], tr: a[1], br: a[2], bl: a[3] }; }
    fn toArray(): [4]f32 { return [_.tl, _.tr, _.br, _.bl]; }
    fn eql(other: CornerRadii): bool { return _.tl == other.tl && _.tr == other.tr && _.br == other.br && _.bl == other.bl; }
}

@inline pub fn maxClipRadius(r: [4]f32): f32 {
    return maxF32(maxF32(nonnegF32(r[0]), nonnegF32(r[1])), maxF32(nonnegF32(r[2]), nonnegF32(r[3])));
}
@inline pub fn hasClipRadii(r: [4]f32): bool { return maxClipRadius(r) > 0.01; }

pub const FACE_REGULAR: u8 = 0;
pub const FACE_MEDIUM: u8 = 1;
pub const FACE_SEMIBOLD: u8 = 2;
pub const FACE_BOLD: u8 = 3;
pub const FACE_MONO: u8 = 4;
pub const FACE_LIGHT: u8 = 5;
pub const FACE_TABULAR_MONO: u8 = 6;
pub const FACE_USER: u8 = 16;

/// External GPU texture slot bit (`UI_IMAGE_EXTERNAL`) and slot cap (`UI_MAX_EXTERNAL = 64`).
pub const IMAGE_EXTERNAL: u32 = 2147483648;
pub const MAX_EXTERNAL: u32 = 64;

pub struct ExternalSlot {
    raw: u32,

    static fn init(n: u32): ExternalSlot? { return if (n == 0 || n > MAX_EXTERNAL) null else ExternalSlot{ raw: n }; }
    fn eql(other: ExternalSlot): bool { return _.raw == other.raw; }
}

pub struct ImageId {
    raw: u32 = 0,

    static fn none(): ImageId { return ImageId{ raw: 0 }; }
    static fn uploaded(id: u32): ImageId { return ImageId{ raw: id & 0x7FFF_FFFF }; }
    static fn external(slot: ExternalSlot): ImageId { return ImageId{ raw: IMAGE_EXTERNAL | slot.raw }; }
    fn isNone(): bool { return _.raw == 0; }
    fn isExternal(): bool { return (_.raw & IMAGE_EXTERNAL) != 0; }
    fn externalSlot(): ExternalSlot? { return if (_.isExternal()) ExternalSlot.init(_.raw ^ IMAGE_EXTERNAL) else null; }
    fn eql(other: ImageId): bool { return _.raw == other.raw; }
}

pub enum ExternalSource: u32 { MetalTexture = 0, PixelBuffer = 1, Surface = 2 }
pub enum PixelOrder: u32 { Rgba8 = 0, Bgra8 = 1 }

// --- GPU `@c struct` Instance ABI (100% layout parity with mac/ui_types.h) ---

pub const QUAD_RECT: u32 = 0;
pub const QUAD_VIBRANCY: u32 = 1;
pub const QUAD_GLASS: u32 = 2;
pub const QUAD_GLASS_SURFACE: u32 = 2;
pub const QUAD_GLASS_PILL: u32 = 3;
pub const QUAD_GLOW: u32 = 4;
pub const QUAD_GRADIENT: u32 = 5;
pub const QUAD_MATERIAL_BASE: u32 = 64;
pub const MAX_MATERIALS: u32 = 8;

pub const QUAD_SQUIRCLE: u32 = 1;
pub const QUAD_OVERLAY: u32 = 4;
pub const QUAD_FROST: u32 = 16;
pub const QUAD_CLIP_INDEX: u32 = 32;
pub const IMAGE_CLIP_INDEX: u32 = 32;
pub const QUAD_FIELD_MARK: u32 = 64;

pub const MAX_DRAW_BAND: u32 = 255;
pub const QUAD_DRAW_BAND_SHIFT: u32 = 8;
pub const QUAD_DRAW_BAND_MASK: u32 = 0xFF00;
pub const IMAGE_DRAW_BAND_SHIFT: u32 = 8;
pub const IMAGE_DRAW_BAND_MASK: u32 = 0xFF00;
pub const TRI_BAND_SHIFT: u32 = 8;
pub const TRI_BAND_MASK: u32 = 0xFF00;
pub const STROKE_BAND_SHIFT: u32 = 8;
pub const STROKE_BAND_MASK: u32 = 0xFF00;
pub const QUAD_OVERLAY_BAND_SHIFT: u32 = 8;
pub const QUAD_OVERLAY_BAND_MASK: u32 = 65280;
pub const IMAGE_OVERLAY_BAND_SHIFT: u32 = 8;
pub const IMAGE_OVERLAY_BAND_MASK: u32 = 65280;
pub const MAX_OVERLAY_BAND: u32 = 255;

pub const RUN_TRIM_CAP: u8 = 4;
pub const RUN_WRAP_HEIGHT_RATIO: f32 = 2.2;
pub const RUN_BANDED: u8 = 8;
pub const RUN_ON_LIGHT: u8 = 16;
pub const RUN_ON_DARK: u8 = 32;
pub const RUN_CLIP_INDEX: u8 = 64;
pub const RUN_OVERLAY: u8 = 128;

pub const STROKE_LINE: u32 = 0;
pub const STROKE_BEZIER: u32 = 1;
pub const STROKE_ARC: u32 = 2;

pub const TRI_SHARP_AB: u32 = 8;
pub const TRI_SHARP_BC: u32 = 16;
pub const TRI_SHARP_CA: u32 = 32;

pub const ICON_SYMBOL: u8 = 0;
pub const ICON_FILE: u8 = 1;
pub const ICON_EMOJI: u8 = 2;
pub const ICON_PREWARM: u8 = 3;
pub const ICON_CLIP_INDEX: u8 = 64;
pub const ICON_OVERLAY: u8 = 128;
pub const ICON_MULTICOLOR: u8 = 8;
pub const ICON_KIND_MASK: u8 = 0x03;
pub const ICON_BAND_LO_SHIFT: u8 = 2;
pub const ICON_BAND_LO_MASK: u8 = 0x3C;
pub const ICON_WEIGHT_MASK: u8 = 0x07;
pub const ICON_BAND_HI_MASK: u8 = 0xF0;

/// 80 bytes, align 16, no padding.
pub @c struct QuadInst {
    rect: [4]f32 align(16),
    clip: [4]f32 align(16),
    kind: u32,
    flags: u32,
    radii: [4]f16 align(8),
    border: [4]f16 align(8),
    fill: [4]f16 align(8),
    second_ink: [4]f16 align(8),
    shadow: [4]f16 align(8),

    fn withRadii(tl: f32, tr: f32, br: f32, bl: f32): QuadInst {
        return QuadInst{
            rect: _.rect, clip: _.clip, kind: _.kind, flags: _.flags,
            radii: half4(halfBorderW(tl), halfBorderW(tr), halfBorderW(br), halfBorderW(bl)),
            border: _.border, fill: _.fill, second_ink: _.second_ink, shadow: _.shadow,
        };
    }

    fn withClipIx(clip_ix: u32): QuadInst {
        const base: u32 = _.flags & 0xFFDF;
        if (clip_ix == NO_CLIP) {
            return QuadInst{ rect: _.rect, clip: _.clip, kind: _.kind, flags: base, radii: _.radii, border: _.border, fill: _.fill, second_ink: _.second_ink, shadow: _.shadow };
        }
        if ((clip_ix as usize) < MAX_CLIPS) {
            return QuadInst{ rect: _.rect, clip: _.clip, kind: _.kind, flags: base | QUAD_CLIP_INDEX | (clip_ix << 16), radii: _.radii, border: _.border, fill: _.fill, second_ink: _.second_ink, shadow: _.shadow };
        }
        return QuadInst{ rect: _.rect, clip: [-1.0, -1.0, 0.0, 0.0], kind: _.kind, flags: base, radii: _.radii, border: _.border, fill: _.fill, second_ink: _.second_ink, shadow: _.shadow };
    }
}

/// 48 bytes, align 16, no padding.
pub @c struct FrostUniforms {
    rect: [4]f32 align(16),
    viewport_pt: [2]f32 align(8),
    radius: f32,
    alpha: f32,
    scale: f32,
    squircle: u32,
    pad: [2]f32 align(8),
}

/// 32 bytes, align 8, no padding.
pub @c struct GlyphInst {
    pos: [2]f32 align(8),
    color: [4]f16 align(8),
    size: [2]f16 align(4),
    uv_pos: [2]f16 align(4),
    uv_size: [2]f16 align(4),
    clip_ix: u32,
}

/// 64 bytes, align 16, no padding.
pub @c struct StrokeInst {
    ctrl: [4]f32 align(16),
    end_w: [4]f32 align(16),
    arc: [4]f16 align(8),
    ink: [4]f16 align(8),
    meta: [4]u32 align(16),

    fn withBand(band: u32): StrokeInst {
        const caps: u32 = (_.meta[2] & (0xFFFF_FFFF ^ STROKE_BAND_MASK)) | ((band & MAX_DRAW_BAND) << STROKE_BAND_SHIFT);
        return StrokeInst{ ctrl: _.ctrl, end_w: _.end_w, arc: _.arc, ink: _.ink, meta: [_.meta[0], _.meta[1], caps, _.meta[3]] };
    }
}

/// 64 bytes, align 16, no padding.
pub @c struct TriInst {
    a: [2]f32 align(8),
    b: [2]f32 align(8),
    c: [2]f32 align(8),
    ink_a: [4]f16 align(8),
    ink_b: [4]f16 align(8),
    ink_c: [4]f16 align(8),
    meta: [4]u32 align(16),

    fn withBand(band: u32): TriInst {
        const fl: u32 = (_.meta[1] & (0xFFFF_FFFF ^ TRI_BAND_MASK)) | ((band & MAX_DRAW_BAND) << TRI_BAND_SHIFT);
        return TriInst{ a: _.a, b: _.b, c: _.c, ink_a: _.ink_a, ink_b: _.ink_b, ink_c: _.ink_c, meta: [_.meta[0], fl, _.meta[2], _.meta[3]] };
    }
}

/// 64 bytes, align 16, no padding.
pub @c struct TextRun {
    rect: [4]f32 align(16),
    clip: [4]f32 align(16),
    byte_off: u32,
    byte_len: u32,
    size_milli: u16,
    face: u8,
    align_bits: u8,
    rgba: [4]u8,
    shift: [2]f32 align(8),
    loose: f32,
    fade_y: f32,

    fn shifted(dx: f32, dy: f32, loose: f32): TextRun {
        return TextRun{
            rect: _.rect, clip: _.clip, byte_off: _.byte_off, byte_len: _.byte_len,
            size_milli: _.size_milli, face: _.face, align_bits: _.align_bits, rgba: _.rgba,
            shift: [dx, dy], loose: clamp01(loose), fade_y: _.fade_y,
        };
    }
}

/// 48 bytes, align 16, no padding.
pub @c struct IconRun {
    rect: [4]f32 align(16),
    clip: [4]f32 align(16),
    byte_off: u32,
    byte_len: u32,
    size_milli: u16,
    kind: u8,
    weight: u8,
    rgba: [4]u8,

    fn withBand(band: u32): IconRun {
        const b: u8 = (band & MAX_DRAW_BAND) as u8;
        return IconRun{
            rect: _.rect, clip: _.clip, byte_off: _.byte_off, byte_len: _.byte_len,
            size_milli: _.size_milli,
            kind: (_.kind & (0xFF ^ ICON_BAND_LO_MASK)) | ((b & 0x0F) << ICON_BAND_LO_SHIFT),
            weight: (_.weight & (0xFF ^ ICON_BAND_HI_MASK)) | (b & ICON_BAND_HI_MASK),
            rgba: _.rgba,
        };
    }
}

/// 64 bytes, align 16, no padding.
pub @c struct ImageInst {
    rect: [4]f32 align(16),
    clip: [4]f32 align(16),
    uv: [4]f32 align(16),
    tint: [4]f16 align(8),
    image: u32,
    flags: u32,

    fn withClipIx(clip_ix: u32): ImageInst {
        const base: u32 = _.flags & 0xFFDF;
        if (clip_ix == NO_CLIP) {
            return ImageInst{ rect: _.rect, clip: _.clip, uv: _.uv, tint: _.tint, image: _.image, flags: base };
        }
        if ((clip_ix as usize) < MAX_CLIPS) {
            return ImageInst{ rect: _.rect, clip: _.clip, uv: _.uv, tint: _.tint, image: _.image, flags: base | IMAGE_CLIP_INDEX | (clip_ix << 16) };
        }
        return ImageInst{ rect: _.rect, clip: [-1.0, -1.0, 0.0, 0.0], uv: _.uv, tint: _.tint, image: _.image, flags: base };
    }
}

/// 24 bytes, align 8, no padding.
pub @c struct HostEvent { kind: u32, mods: u32, a: i32, b: i32, t_ns: u64 }

/// 16 bytes, align 8, no padding.
pub @c struct FrameUniforms { viewport_pt: [2]f32 align(8), scale: f32, frame_ix: u32 }

// --- GPU Instance Helpers & Constructors ---

@inline pub fn textRunIsWrapped(align_bits: u8, size_pt: f32, rect_h: f32): bool {
    return (align_bits & RUN_TRIM_CAP) == 0 && isFiniteF32(rect_h) && rect_h > size_pt * RUN_WRAP_HEIGHT_RATIO;
}
@inline pub fn rect4(r: Rect): [4]f32 { return [r.x, r.y, r.w, r.h]; }
@inline pub fn half4(a: f32, b: f32, c: f32, d: f32): [4]f16 { return [@floatCast(a), @floatCast(b), @floatCast(c), @floatCast(d)]; }
@inline pub fn half2(a: f32, b: f32): [2]f16 { return [@floatCast(a), @floatCast(b)]; }
@inline pub fn mulAlpha(v: f32, alpha_mul: f32): f32 { return if (!(v > 0.0) || !(alpha_mul > 0.0)) 0.0 else v * alpha_mul; }
@inline pub fn halfMulAlpha(v: f32, alpha_mul: f32): f32 {
    if (!isFiniteF32(v) || !isFiniteF32(alpha_mul)) return 0.0;
    const p = mulAlpha(v, alpha_mul);
    return if (p > PAINT_HALF_MAX) PAINT_HALF_MAX else p;
}

pub fn premul(c: Color, alpha_mul: f32): [4]f16 {
    const a: f32 = mulAlpha(c.a, alpha_mul);
    if (!(a > 0.0)) return half4(0.0, 0.0, 0.0, 0.0);
    return half4(if (c.r == 0.0) 0.0 else c.r * a, if (c.g == 0.0) 0.0 else c.g * a, if (c.b == 0.0) 0.0 else c.b * a, a);
}

@inline pub fn halfBorderW(w: f32): f32 { const v = nonnegF32(w); return if (v > PAINT_HALF_MAX) PAINT_HALF_MAX else v; }
@inline pub fn halfSigned(v: f32): f32 {
    if (!isFiniteF32(v) || v == 0.0) return 0.0;
    return if (v > PAINT_HALF_MAX) PAINT_HALF_MAX else if (v < -PAINT_HALF_MAX) -PAINT_HALF_MAX else v;
}

pub fn clipRect(r: Rect): ClipRect { return ClipRect{ rect: rect4(r), radii: [0.0, 0.0, 0.0, 0.0] }; }
pub fn clipRectRounded(r: Rect, tl: f32, tr: f32, br: f32, bl: f32): ClipRect {
    return ClipRect{ rect: rect4(r), radii: [nonnegF32(tl), nonnegF32(tr), nonnegF32(br), nonnegF32(bl)] };
}
pub fn clipRectUniform(r: Rect, radius: f32): ClipRect {
    const rad = nonnegF32(radius);
    return ClipRect{ rect: rect4(r), radii: [rad, rad, rad, rad] };
}
@inline pub fn quadFlagsForBand(band: u32, overlay: bool): u32 {
    return (if (overlay) QUAD_OVERLAY else 0) | ((band << QUAD_DRAW_BAND_SHIFT) & QUAD_DRAW_BAND_MASK);
}

pub fn quad(
    rect: Rect, clip: Rect, kind: u32, flags: u32, radius: f32, border_w: f32,
    fill: Color, border_col: Color, shadow_blur: f32, shadow_dy: f32, shadow_alpha: f32, alpha_mul: f32,
): QuadInst {
    const r = halfBorderW(radius);
    return QuadInst{
        rect: rect4(rect), clip: rect4(clip), kind: kind, flags: flags,
        radii: half4(r, r, r, r), border: half4(halfBorderW(border_w), 0.0, 0.0, 0.0),
        fill: premul(fill, alpha_mul), second_ink: premul(border_col, alpha_mul),
        shadow: half4(halfBorderW(shadow_blur), halfSigned(shadow_dy), 0.0, clamp01(halfMulAlpha(shadow_alpha, alpha_mul))),
    };
}

pub fn glassQuad(
    rect: Rect, clip: Rect, kind: u32, flags: u32, radius: f32,
    fill: Color, rim_ink: Color, rim: GlassRim, alpha_mul: f32,
): QuadInst {
    const r = halfBorderW(radius);
    return QuadInst{
        rect: rect4(rect), clip: rect4(clip), kind: kind, flags: flags, radii: half4(r, r, r, r),
        border: half4(halfBorderW(rim.width), halfBorderW(rim.glow_spread), halfMulAlpha(rim.glow, alpha_mul), halfMulAlpha(rim.prism, alpha_mul)),
        fill: premul(fill, alpha_mul), second_ink: premul(rim_ink, alpha_mul),
        shadow: half4(halfSigned(rim.sheen), halfSigned(rim.corner), halfMulAlpha(rim.wash, alpha_mul), 0.0),
    };
}

pub fn gradientQuad(
    rect: Rect, clip: Rect, flags: u32, radius: f32, start_color: Color, end_color: Color,
    vertical: bool, border_w: f32, rim_alpha: f32, alpha_mul: f32,
): QuadInst {
    const r = halfBorderW(radius);
    return QuadInst{
        rect: rect4(rect), clip: rect4(clip), kind: QUAD_GRADIENT, flags: flags,
        radii: half4(r, r, r, r), border: half4(halfBorderW(border_w), 0.0, 0.0, 0.0),
        fill: premul(start_color, alpha_mul), second_ink: premul(end_color, alpha_mul),
        shadow: half4(if (vertical) 1.0 else 0.0, clamp01(halfMulAlpha(rim_alpha, alpha_mul)), 0.0, 0.0),
    };
}

pub fn glowQuad(cx: f32, cy: f32, rx: f32, ry: f32, clip: Rect, flags: u32, fill: Color, sigma: f32, alpha_mul: f32): QuadInst {
    return quad(Rect.init(cx - rx, cy - ry, rx * 2.0, ry * 2.0), clip, QUAD_GLOW, flags, 0.0, 0.0, fill, Color.clear(), sigma, 0.0, 0.0, alpha_mul);
}

pub fn frosted(q: QuadInst, frost: f32): QuadInst {
    return QuadInst{
        rect: q.rect, clip: q.clip, kind: q.kind, flags: q.flags | QUAD_FROST,
        radii: q.radii, border: [q.border[0], q.border[1], q.border[2], @floatCast(clamp01(frost))],
        fill: q.fill, second_ink: q.second_ink, shadow: q.shadow,
    };
}

pub fn glyph(px: f32, py: f32, w: f32, h: f32, u0: f32, v0: f32, du: f32, dv: f32, color: Color, clip_ix: u32): GlyphInst {
    return GlyphInst{ pos: [px, py], color: premul(color, 1.0), size: half2(w, h), uv_pos: half2(u0, v0), uv_size: half2(du, dv), clip_ix: clip_ix };
}

pub fn strokeInst(
    x0: f32, y0: f32, cx: f32, cy: f32, x1: f32, y1: f32,
    half_w: f32, len_pt: f32, s0: f32, s1: f32, feather_px: f32, dash_period: f32,
    dash_duty_q8: u32, kind: u32, caps: u32, ink: Color, alpha_mul: f32, clip_ix: u32,
): StrokeInst {
    return StrokeInst{
        ctrl: [x0, y0, cx, cy], end_w: [x1, y1, half_w, len_pt],
        arc: half4(s0, s1, feather_px, dash_period), ink: premul(ink, alpha_mul),
        meta: [clip_ix, dash_duty_q8, caps, kind],
    };
}

pub fn strokeZero(): StrokeInst {
    return strokeInst(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0, STROKE_LINE, 0, Color.clear(), 1.0, NO_CLIP);
}

pub fn triInst(
    ax: f32, ay: f32, bx: f32, by: f32, cx: f32, cy: f32,
    ink_a: Color, ink_b: Color, ink_c: Color, alpha_mul: f32, clip_ix: u32, flags: u32,
): TriInst {
    return TriInst{
        a: [ax, ay], b: [bx, by], c: [cx, cy],
        ink_a: premul(ink_a, alpha_mul), ink_b: premul(ink_b, alpha_mul), ink_c: premul(ink_c, alpha_mul),
        meta: [clip_ix, flags, 0, 0],
    };
}

pub fn triSolid(ax: f32, ay: f32, bx: f32, by: f32, cx: f32, cy: f32, ink: Color, alpha_mul: f32, clip_ix: u32, flags: u32): TriInst {
    return triInst(ax, ay, bx, by, cx, cy, ink, ink, ink, alpha_mul, clip_ix, flags);
}
pub fn triZero(): TriInst { return triSolid(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, Color.clear(), 1.0, NO_CLIP, 0); }

pub fn sizePtToMilli(size_pt: f32): u16 {
    if (!(size_pt > 0.0)) return 0;
    if (size_pt >= 1023.984375) return 65535;
    const q: f32 = @floor(size_pt * 64.0 + 0.5);
    return if (q < 1.0) 1 else if (q >= 65535.0) 65535 else (q as u16);
}

pub fn singleLineFieldTextBand(tr: Rect, size_pt: f32, zoom: f32, zoom_y: f32): Rect {
    if (!(size_pt > 0.0) || !isFiniteF32(size_pt) || !isFiniteF32(tr.h)) return tr;
    const sx: f32 = if (zoom > 0.0 && isFiniteF32(zoom)) zoom else 1.0;
    const sy: f32 = if (zoom_y > 0.0 && isFiniteF32(zoom_y)) zoom_y else sx;
    const max_h: f32 = minF32(size_pt, (sizePtToMilli(size_pt) as f32) / 64.0) * 2.0 * sy;
    if (!(max_h > 0.0) || !isFiniteF32(max_h) || tr.h <= max_h) return tr;
    return Rect{ x: tr.x, y: tr.y + (tr.h - max_h) * 0.5, w: tr.w, h: max_h };
}

pub fn textRun(
    rect: Rect, clip: Rect, byte_off: u32, byte_len: u32, size_pt: f32,
    face: u8, align_bits: u8, r: u8, g: u8, b: u8, a: u8,
): TextRun {
    return TextRun{
        rect: rect4(rect), clip: rect4(clip), byte_off: byte_off, byte_len: byte_len,
        size_milli: sizePtToMilli(size_pt), face: face, align_bits: align_bits,
        rgba: [r, g, b, a], shift: [0.0, 0.0], loose: 0.0, fade_y: 0.0,
    };
}

pub fn iconRun(
    rect: Rect, clip: Rect, byte_off: u32, byte_len: u32, size_pt: f32,
    kind: u8, weight: u8, r: u8, g: u8, b: u8, a: u8,
): IconRun {
    return IconRun{
        rect: rect4(rect), clip: rect4(clip), byte_off: byte_off, byte_len: byte_len,
        size_milli: sizePtToMilli(size_pt), kind: kind, weight: weight, rgba: [r, g, b, a],
    };
}

fn iconKindBits(base: u8, overlay: bool): u8 { return base | (if (overlay) ICON_OVERLAY else 0); }

pub fn iconSymbol(
    rect: Rect, clip: Rect, byte_off: u32, byte_len: u32, size_pt: f32,
    weight: u8, overlay: bool, r: u8, g: u8, b: u8, a: u8,
): IconRun {
    return iconRun(rect, clip, byte_off, byte_len, size_pt, iconKindBits(ICON_SYMBOL, overlay), weight, r, g, b, a);
}
pub fn iconFile(rect: Rect, clip: Rect, byte_off: u32, byte_len: u32, overlay: bool, alpha: u8): IconRun {
    return iconRun(rect, clip, byte_off, byte_len, 0.0, iconKindBits(ICON_FILE, overlay), 0, 0, 0, 0, alpha);
}
pub fn iconEmoji(rect: Rect, clip: Rect, byte_off: u32, byte_len: u32, overlay: bool, alpha: u8): IconRun {
    return iconRun(rect, clip, byte_off, byte_len, 0.0, iconKindBits(ICON_EMOJI, overlay), 0, 0, 0, 0, alpha);
}
pub fn iconPrewarm(byte_off: u32, byte_len: u32): IconRun {
    return iconRun(Rect.zero(), Rect.zero(), byte_off, byte_len, 0.0, ICON_PREWARM, 0, 0, 0, 0, 0);
}
pub fn imageInst(rect: Rect, clip: Rect, image: ImageId, flags: u32, alpha: f32): ImageInst {
    return ImageInst{ rect: rect4(rect), clip: rect4(clip), uv: [0.0, 0.0, 1.0, 1.0], tint: half4(alpha, alpha, alpha, alpha), image: image.raw, flags: flags };
}

// --- C11 & Metal ABI Header Emission ---

pub fn abiCHeader(alloc: std.mem.Allocator): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice("#ifndef UI_TYPES_H\n#define UI_TYPES_H\n#include <stdbool.h>\n#include <stddef.h>\n#include <stdint.h>\n\n")?;
    out.appendFmt("_Static_assert({} == 80, \"QuadInst: size\");\n_Static_assert({} == 16, \"QuadInst: align\");\n", .{ @sizeOf(QuadInst), @alignOf(QuadInst) })?;
    out.appendFmt("_Static_assert({} == 32, \"GlyphInst: size\");\n_Static_assert({} == 64, \"StrokeInst: size\");\n", .{ @sizeOf(GlyphInst), @sizeOf(StrokeInst) })?;
    out.appendFmt("_Static_assert({} == 64, \"TriInst: size\");\n_Static_assert({} == 64, \"ImageInst: size\");\n", .{ @sizeOf(TriInst), @sizeOf(ImageInst) })?;
    out.appendFmt("_Static_assert({} == 64, \"TextRun: size\");\n_Static_assert({} == 48, \"IconRun: size\");\n", .{ @sizeOf(TextRun), @sizeOf(IconRun) })?;
    out.appendFmt("_Static_assert({} == 24, \"HostEvent: size\");\n_Static_assert({} == 16, \"FrameUniforms: size\");\n", .{ @sizeOf(HostEvent), @sizeOf(FrameUniforms) })?;
    out.appendFmt("_Static_assert({} == 48, \"FrostUniforms: size\");\n_Static_assert({} == 32, \"ClipRect: size\");\n", .{ @sizeOf(FrostUniforms), @sizeOf(ClipRect) })?;
    out.appendFmt("_Static_assert({} == 28, \"GlassKnobs: size\");\n#endif\n", .{ @sizeOf(GlassKnobs) })?;
    return out;
}

pub fn abiMetalHeader(alloc: std.mem.Allocator): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice("#ifndef UI_TYPES_METAL\n#define UI_TYPES_METAL\n")?;
    out.appendSlice("struct QuadInst { float4 rect; float4 clip; uint kind; uint flags; half4 radii; half4 border; half4 fill; half4 second_ink; half4 shadow; };\n")?;
    out.appendSlice("struct GlyphInst { float2 pos; half4 color; half2 size; half2 uv_pos; half2 uv_size; uint clip_ix; };\n")?;
    out.appendSlice("struct StrokeInst { float4 ctrl; float4 end_w; half4 arc; half4 ink; uint4 meta; };\n")?;
    out.appendSlice("struct TriInst { float2 a; float2 b; float2 c; half4 ink_a; half4 ink_b; half4 ink_c; uint4 meta; };\n")?;
    out.appendSlice("struct ImageInst { float4 rect; float4 clip; float4 uv; half4 tint; uint image; uint flags; };\n")?;
    out.appendSlice("struct ClipRect { float4 rect; float4 radii; };\n#endif\n")?;
    return out;
}

// --- Live Box Bindings & Pre-Reserved RAII FrameBuffers ---

pub struct LiveBox { fill: Color, rect: Rect? = null }
pub struct LiveAt { node: u32, slot: u32 }

pub struct LiveTarget {
    slot: u32,
    quad_idx: u32,
    at: Rect,
    alpha: f32,
    clip: Rect,
    flags: u32,
    capsule: bool,
    expected: QuadInst,
}

fn sameHalf4(a: [4]f16, b: [4]f16): bool {
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const ab: u16 = @bitCast(a[i]);
        const bb: u16 = @bitCast(b[i]);
        if (ab != bb) return false;
    }
    return true;
}

fn sameQuadInstance(a: QuadInst, b: QuadInst): bool {
    return a.kind == QUAD_RECT && a.kind == b.kind && a.flags == b.flags
        && sameF32x4Bits(a.rect, b.rect) && sameF32x4Bits(a.clip, b.clip)
        && sameHalf4(a.radii, b.radii) && sameHalf4(a.border, b.border)
        && sameHalf4(a.fill, b.fill) && sameHalf4(a.second_ink, b.second_ink) && sameHalf4(a.shadow, b.shadow);
}

fn fitsAxis(offset: f32, size: f32, limit: f32): bool {
    if (!(offset >= 0.0 && size >= 0.0)) return false;
    return if (offset > size) size <= limit - offset else offset <= limit - size;
}

fn acceptsLive(t: LiveTarget, v: LiveBox): bool {
    const a: f32 = v.fill.a * t.alpha;
    if (!(v.fill.a >= 0.0 && v.fill.a <= 1.0 && absF32(v.fill.r * a) <= PAINT_HALF_MAX
        && absF32(v.fill.g * a) <= PAINT_HALF_MAX && absF32(v.fill.b * a) <= PAINT_HALF_MAX)) return false;
    if (r := v.rect) {
        const off = r.offset(t.at.x, t.at.y);
        return fitsAxis(r.x, r.w, t.at.w) && fitsAxis(r.y, r.h, t.at.h)
            && isFiniteF32(off.x) && isFiniteF32(off.y) && off.w >= 0.0 && off.h >= 0.0
            && isFiniteF32(off.right()) && isFiniteF32(off.bottom());
    }
    return true;
}

fn buildLiveQuad(t: LiveTarget, v: LiveBox): QuadInst {
    const at = if (r := v.rect) r.offset(t.at.x, t.at.y) else t.at;
    const hidden = at.w == 0.0 || at.h == 0.0;
    const rad = if (t.capsule) half4(
        minF32(nonnegF32(at.w), nonnegF32(at.h)) * 0.5,
        minF32(nonnegF32(at.w), nonnegF32(at.h)) * 0.5,
        minF32(nonnegF32(at.w), nonnegF32(at.h)) * 0.5,
        minF32(nonnegF32(at.w), nonnegF32(at.h)) * 0.5,
    ) else t.expected.radii;
    return QuadInst{
        rect: rect4(at),
        clip: rect4(if (hidden) emptyClip() else t.clip),
        kind: t.expected.kind,
        flags: if (hidden) (t.flags & 0xFFDF) else t.flags,
        radii: rad,
        border: t.expected.border,
        fill: premul(v.fill, t.alpha),
        second_ink: t.expected.second_ink,
        shadow: t.expected.shadow,
    };
}

/// Pre-reserved Strict-RAII GPU frame instance planes (`quads`, `tris`, `icons`, `runs`,
/// `glyphs`, `strokes`, `images`, `clips`, `text`, plus `ClipIndex` and `live_targets`).
pub struct FrameBuffers {
    quads: ManagedVec<QuadInst>,
    tris: ManagedVec<TriInst>,
    icons: ManagedVec<IconRun>,
    runs: ManagedVec<TextRun>,
    glyphs: ManagedVec<GlyphInst>,
    strokes: ManagedVec<StrokeInst>,
    images: ManagedVec<ImageInst>,
    clips: ManagedVec<ClipRect>,
    text: OwnedBytes,
    glass_layers: u8 = 0,
    glyph_layers: u8 = 0,
    live_targets: ManagedVec<LiveTarget>,
    live_valid: bool = false,
    clip_index: ClipIndex,
    ghost_images_from: usize = 0,
    ghost_images_end: usize = 0,

    static fn init(alloc: std.mem.Allocator): FrameBuffers ! RaiiColError {
        let fb = FrameBuffers.empty(alloc);
        fb.quads.reserve(820)?;
        fb.tris.reserve(1024)?;
        fb.icons.reserve(256)?;
        fb.runs.reserve(680)?;
        fb.glyphs.reserve(4096)?;
        fb.strokes.reserve(2048)?;
        fb.images.reserve(64)?;
        fb.clips.reserve(MAX_CLIPS)?;
        fb.text.reserve(2048)?;
        return fb;
    }

    static fn empty(alloc: std.mem.Allocator): FrameBuffers {
        return FrameBuffers{
            quads: ManagedVec<QuadInst>.init(alloc), tris: ManagedVec<TriInst>.init(alloc),
            icons: ManagedVec<IconRun>.init(alloc), runs: ManagedVec<TextRun>.init(alloc),
            glyphs: ManagedVec<GlyphInst>.init(alloc), strokes: ManagedVec<StrokeInst>.init(alloc),
            images: ManagedVec<ImageInst>.init(alloc), clips: ManagedVec<ClipRect>.init(alloc),
            text: OwnedBytes.init(alloc), live_targets: ManagedVec<LiveTarget>.init(alloc),
            clip_index: ClipIndex.empty(alloc),
        };
    }

    fn clear(*_) {
        _.retireLive();
        _.quads.clearRetainingCapacity();
        _.tris.clearRetainingCapacity();
        _.icons.clearRetainingCapacity();
        _.runs.clearRetainingCapacity();
        _.glyphs.clearRetainingCapacity();
        _.strokes.clearRetainingCapacity();
        _.images.clearRetainingCapacity();
        _.clips.clearRetainingCapacity();
        _.text.clearRetainingCapacity();
        _.glass_layers = 0;
        _.glyph_layers = 0;
        _.ghost_images_from = 0;
        _.ghost_images_end = 0;
    }

    fn isLiveValid(): bool { return _.live_valid; }
    fn retireLive(*_) { _.live_valid = false; _.live_targets.clearRetainingCapacity(); }

    fn applyLive(*_, values: []const LiveBox): bool {
        if (!_.live_valid) return false;
        const n = _.live_targets.len;
        const targets = _.live_targets.asSlice();
        const quads_slice = _.quads.asSlice();
        let valid = true;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const t = targets[i];
            const q_idx: usize = t.quad_idx as usize;
            if (q_idx >= quads_slice.len || !sameQuadInstance(quads_slice[q_idx], t.expected)) {
                _.retireLive();
                return false;
            }
            const slot: usize = t.slot as usize;
            if (slot >= values.len || !acceptsLive(t, values[slot])) valid = false;
        }
        if (!valid) return false;
        let targets_mut = _.live_targets.asMutSlice();
        let quads_mut = _.quads.asMutSlice();
        i = 0;
        while (i < n) : (i += 1) {
            const t = targets_mut[i];
            const q = buildLiveQuad(t, values[t.slot as usize]);
            quads_mut[t.quad_idx as usize] = q;
            targets_mut[i].expected = q;
        }
        return true;
    }

    fn deinit(*_) {
        _.quads.deinit();
        _.tris.deinit();
        _.icons.deinit();
        _.runs.deinit();
        _.glyphs.deinit();
        _.strokes.deinit();
        _.images.deinit();
        _.clips.deinit();
        _.text.deinit();
        _.live_targets.deinit();
        _.clip_index.deinit();
    }

    ~init() { _.deinit(); }
}
