// Origin: Ported from _ref/blood/pkg/ui/style.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Public layout, icon, style, typography, opacity window, transition, and box-descriptor types.

import std from "std";
import {
    Color, CornerRadii, CornerShape, Glass, GlassRim, Gradient, Id, NO_KEY,
    MAX_LAYOUT_F32, TextAlign, TextTrim, clamp01, nonnegF32, isFiniteF32, minF32, absF32,
} from "./gpu/abi.cp";

// --- Layout Sizing, Alignment, Justification & Grid Tracks ---

pub enum Sizing {
    Fixed: f32,
    Fill,
    Hug,

    static fn fixed(pt: f32): Sizing { return Sizing{ .Fixed = pt }; }
    static fn fill(): Sizing { return Sizing.Fill; }
    static fn hug(): Sizing { return Sizing.Hug; }

    fn eql(other: Sizing): bool {
        switch (_) {
            .Fixed a => switch (other) { .Fixed b => return a == b, else => return false, },
            .Fill => switch (other) { .Fill => return true, else => return false, },
            .Hug => switch (other) { .Hug => return true, else => return false, },
        }
    }
}

pub enum Align { Start, Center, End, Baseline }

pub enum Justify { Start, Center, End, SpaceBetween, SpaceAround, SpaceEvenly }

pub enum GridTrack {
    Fixed: f32,
    Fr: f32,
    Auto,

    static fn fixed(pt: f32): GridTrack { return GridTrack{ .Fixed = pt }; }
    static fn fr(n: f32): GridTrack { return GridTrack{ .Fr = n }; }
    static fn autoTrack(): GridTrack { return GridTrack.Auto; }

    fn eql(other: GridTrack): bool {
        switch (_) {
            .Fixed a => switch (other) { .Fixed b => return a == b, else => return false, },
            .Fr a => switch (other) { .Fr b => return a == b, else => return false, },
            .Auto => switch (other) { .Auto => return true, else => return false, },
        }
    }
}

// --- Icon Configuration ---

pub enum IconKind { Symbol, File, Emoji, Prewarm }

pub enum IconTint {
    StyleInk,
    ColorVal: Color,
    Native: f32,

    static fn styleInk(): IconTint { return IconTint.StyleInk; }
    static fn color(c: Color): IconTint { return IconTint{ .ColorVal = c }; }
    static fn native(alpha: f32): IconTint { return IconTint{ .Native = alpha }; }
    static fn nativeOpaque(): IconTint { return IconTint{ .Native = 1.0 }; }

    fn eql(other: IconTint): bool {
        switch (_) {
            .StyleInk => switch (other) { .StyleInk => return true, else => return false, },
            .ColorVal a => switch (other) { .ColorVal b => return a.eql(b), else => return false, },
            .Native a => switch (other) { .Native b => return a == b, else => return false, },
        }
    }
}

pub struct IconSpec {
    kind: IconKind = IconKind.Symbol,
    weight: u8 = 0,
    pt_size: f32 = 0.0,
    tint: IconTint = IconTint.StyleInk,
    overlay: bool = false,

    fn eql(other: IconSpec): bool {
        return _.kind == other.kind && _.weight == other.weight && _.pt_size == other.pt_size
            && _.tint.eql(other.tint) && _.overlay == other.overlay;
    }
}

// --- Insets & Presentation OpacityWindow ---

pub struct Insets {
    left: f32 = 0.0,
    top: f32 = 0.0,
    right: f32 = 0.0,
    bottom: f32 = 0.0,
    specified: bool = true,

    static fn unset(): Insets { return Insets{ left: 0.0, top: 0.0, right: 0.0, bottom: 0.0, specified: false }; }
    static fn zero(): Insets { return Insets{ left: 0.0, top: 0.0, right: 0.0, bottom: 0.0, specified: true }; }
    static fn all(pt: f32): Insets { return Insets{ left: pt, top: pt, right: pt, bottom: pt, specified: true }; }
    static fn xy(x: f32, y: f32): Insets { return Insets{ left: x, top: y, right: x, bottom: y, specified: true }; }

    fn eql(other: Insets): bool {
        return _.left == other.left && _.top == other.top && _.right == other.right
            && _.bottom == other.bottom && _.specified == other.specified;
    }
}

pub struct PoseSample {
    value: f32 = 0.0,
    velocity: f32 = 0.0,
}

/// Maps resolved `0..1` presence opacity onto `[0, 1]` over `[start, end]` at presentation time.
pub struct OpacityWindow {
    start: f32 = 0.0,
    end: f32 = 1.0,

    static fn full(): OpacityWindow { return OpacityWindow{ start: 0.0, end: 1.0 }; }
    static fn init(start: f32, end: f32): OpacityWindow { return OpacityWindow{ start: start, end: end }; }
    fn eql(other: OpacityWindow): bool { return _.start == other.start && _.end == other.end; }

    fn normalize(): OpacityWindow {
        if (!isFiniteF32(_.start) || !isFiniteF32(_.end)) return OpacityWindow.full();
        if (_.start <= 0.0 && _.end >= 1.0) return OpacityWindow.full();
        const s = clamp01(_.start);
        const e = clamp01(_.end);
        return if (e <= s) OpacityWindow{ start: s, end: s } else OpacityWindow{ start: s, end: e };
    }

    fn apply(op: f32): f32 {
        const t = clamp01(op);
        if (_.start == 0.0 && _.end == 1.0) return t;
        const n = _.normalize();
        if (n.start == 0.0 && n.end == 1.0) return t;
        if (n.end <= n.start) {
            if (n.start == 0.0) return if (t > 0.0) 1.0 else 0.0;
            return if (t >= n.start) 1.0 else 0.0;
        }
        return clamp01((t - n.start) / (n.end - n.start));
    }

    fn applyPose(x: f32, v: f32): PoseSample {
        const cx = clamp01(x);
        const cv: f32 = if (isFiniteF32(v) && x >= 0.0 && x <= 1.0) v else 0.0;
        if (_.start == 0.0 && _.end == 1.0) return PoseSample{ value: cx, velocity: cv };
        const n = _.normalize();
        if (n.start == 0.0 && n.end == 1.0) return PoseSample{ value: cx, velocity: cv };
        const span = n.end - n.start;
        if (span <= 0.0) return PoseSample{ value: n.apply(cx), velocity: 0.0 };
        const a = clamp01((cx - n.start) / span);
        const inside = (x > n.start && x < n.end) || (x == n.start && cv > 0.0) || (x == n.end && cv < 0.0);
        let av: f32 = 0.0;
        if (inside) {
            const sv = cv / span;
            if (isFiniteF32(sv)) av = sv;
        }
        return PoseSample{ value: a, velocity: av };
    }

    fn invertPose(a: f32, v: f32, target: f32): PoseSample {
        const ca = clamp01(a);
        const cv: f32 = if (isFiniteF32(v)) v else 0.0;
        if (_.start == 0.0 && _.end == 1.0) return PoseSample{ value: ca, velocity: cv };
        const n = _.normalize();
        if (n.start == 0.0 && n.end == 1.0) return PoseSample{ value: ca, velocity: cv };
        const span = n.end - n.start;
        if (span <= 0.0) {
            const ct = clamp01(target);
            if (n.start == 0.0) {
                const rv: f32 = if (ca < 0.5) 0.0 else if (ct > 0.0) ct else 1.0;
                return PoseSample{ value: rv, velocity: 0.0 };
            }
            if (ca >= 0.5) return PoseSample{ value: if (ct >= n.start) ct else n.start, velocity: 0.0 };
            return PoseSample{ value: if (ct < n.start) ct else 0.0, velocity: 0.0 };
        }
        const rx = clamp01(n.start + ca * span);
        let rv: f32 = 0.0;
        if (ca > 0.0 && ca < 1.0) {
            const sv = cv * span;
            if (isFiniteF32(sv)) rv = sv;
        }
        return PoseSample{ value: rx, velocity: rv };
    }
}

// --- Motion Transition, Direction & Overscroll ---

pub struct SpringSpec {
    stiffness: f32 = 300.0,
    damping: f32 = 30.0,
    mass: f32 = 1.0,

    fn eql(other: SpringSpec): bool {
        return _.stiffness == other.stiffness && _.damping == other.damping && _.mass == other.mass;
    }
}

pub enum Transition {
    Inherit,
    Snap,
    Curve: SpringSpec,

    fn eql(other: Transition): bool {
        switch (_) {
            .Inherit => switch (other) { .Inherit => return true, else => return false, },
            .Snap => switch (other) { .Snap => return true, else => return false, },
            .Curve a => switch (other) { .Curve b => return a.eql(b), else => return false, },
        }
    }
}

pub enum Direction {
    Inherit,
    LeftToRight,
    RightToLeft,

    fn horizontal(x: f32): f32 { return if (_ == Direction.RightToLeft) -x else x; }
}

pub enum Overscroll { None, Stretch }

// --- Typography (`Size`, `GlyphMetrics`, `Font`) ---

pub struct Size {
    w: f32 = 0.0,
    h: f32 = 0.0,

    static fn init(w: f32, h: f32): Size { return Size{ w: w, h: h }; }
    fn eql(other: Size): bool { return _.w == other.w && _.h == other.h; }
}

pub struct GlyphMetrics {
    w: f32 = 0.0,
    h: f32 = 0.0,
    base: f32 = 0.0,
    cap: f32 = 0.0,

    fn eql(other: GlyphMetrics): bool {
        return _.w == other.w && _.h == other.h && _.base == other.base && _.cap == other.cap;
    }
}

pub fn cleanLetterSpacing(spacing: f32): f32 {
    return if (isFiniteF32(spacing) && spacing != 0.0) spacing else 0.0;
}

pub fn trackedAdvance(base: f32, spacing: f32): f32 {
    const b: f32 = if (isFiniteF32(base) && base > 0.0) base else 0.0;
    const ls: f32 = cleanLetterSpacing(spacing);
    if (ls >= 0.0 && b > MAX_LAYOUT_F32 - ls) return MAX_LAYOUT_F32;
    return nonnegF32(b + ls);
}

pub fn trackedSpanWidth(advance: f32, count: u64): f32 {
    if (count == 0) return 0.0;
    const n: f32 = count as f32;
    return if (advance > MAX_LAYOUT_F32 / n) MAX_LAYOUT_F32 else nonnegF32(advance * n);
}

pub fn lineInset(pitch: f32, natural: f32, baseline: f32): f32 {
    if (!(natural > 0.0) || !isFiniteF32(natural) || !isFiniteF32(pitch) || !isFiniteF32(baseline)) return 0.0;
    const ratio = baseline / natural;
    const extra = pitch - natural;
    return extra * (if (extra >= 0.0) ratio else 1.0 - ratio);
}

pub struct Font {
    scale: f32 = 1.0,
    face: u8 = 0,
    size_pt: f32 = 0.0,
    text_align: TextAlign = TextAlign.Left,
    explicit_face: bool = false,
    line_height: f32 = 0.0,
    trim_line_height: bool = true,
    tabular_digits: bool = false,
    letter_spacing: f32 = 0.0,

    static fn body(): Font { return Font{ scale: 1.0 }; }
    static fn sized(size_pt: f32, face: u8): Font { return Font.aligned(size_pt, face, TextAlign.Left); }

    static fn aligned(size_pt: f32, face: u8, text_align: TextAlign): Font {
        return Font{
            scale: nonnegF32(size_pt) / 13.0,
            face: face,
            size_pt: size_pt,
            text_align: text_align,
            explicit_face: true,
        };
    }

    fn eql(other: Font): bool {
        return _.scale == other.scale && _.face == other.face && _.size_pt == other.size_pt
            && _.text_align == other.text_align && _.explicit_face == other.explicit_face
            && _.line_height == other.line_height && _.trim_line_height == other.trim_line_height
            && _.tabular_digits == other.tabular_digits && _.letter_spacing == other.letter_spacing;
    }

    fn effectivePt(): f32 {
        const pt = nonnegF32(_.size_pt);
        return if (pt > 0.0) pt else 13.0 * nonnegF32(_.scale);
    }

    fn effectiveScale(): f32 {
        const pt = nonnegF32(_.size_pt);
        return if (pt > 0.0) pt / 13.0 else nonnegF32(_.scale);
    }

    fn pitch(): f32 {
        return @round(minF32(nonnegF32(_.line_height), 255.9375) * 16.0) / 16.0;
    }

    fn blockHeight(natural: f32, lines: u64): f32 {
        const count: u64 = if (lines > 0) lines else 1;
        const p = _.pitch();
        if (p == 0.0) return natural * (count as f32);
        return if (_.trim_line_height) natural + p * ((count - 1) as f32) else p * (count as f32);
    }

    fn featureBits(): u32 {
        const digits: u32 = if (_.tabular_digits) 512 else 0;
        const spacing = cleanLetterSpacing(_.letter_spacing);
        const eff_pt = _.effectivePt();
        if (spacing == 0.0 || !(eff_pt > 0.0)) return digits;
        const em = spacing / eff_pt;
        const units = minF32(absF32(em) * 4096.0, 1021.0);
        const scaled = if (units > 256.0) 256.0 + (units - 256.0) / 3.0 else units;
        const magnitude: u32 = @round(scaled) as u32;
        const sign: u32 = if (em < 0.0 && magnitude > 0) 1024 else 0;
        return digits | sign | magnitude;
    }

    fn measureKey(): u32 { return (_.face as u32) | (_.featureBits() << 8); }

    fn runStyle(): u32 {
        const p_q: u32 = (_.pitch() * 16.0) as u32;
        const untrimmed: u32 = if (p_q > 0 && !_.trim_line_height) 0x8000_0000 else 0;
        return (_.featureBits() << 8) | (p_q << 19) | untrimmed;
    }

    fn setLines(m: GlyphMetrics, lines: u64): GlyphMetrics {
        const p = _.pitch();
        if (p == 0.0) return m;
        const cnt: u64 = if (lines > 1) lines else 1;
        const natural = m.h / (cnt as f32);
        const base = if (_.trim_line_height) m.base else m.base + lineInset(p, natural, m.base);
        return GlyphMetrics{ w: m.w, h: _.blockHeight(natural, lines), base: base, cap: m.cap };
    }
}

// --- Style, StyleId & Box ---

fn optColorEql(a: Color?, b: Color?): bool {
    if (va := a) { if (vb := b) return va.eql(vb); return false; }
    return b == null;
}

fn optF32Eql(a: f32?, b: f32?): bool {
    if (va := a) { if (vb := b) return va == vb; return false; }
    return b == null;
}

fn optRadiiEql(a: CornerRadii?, b: CornerRadii?): bool {
    if (va := a) { if (vb := b) return va.eql(vb); return false; }
    return b == null;
}

fn optTextAlignEql(a: TextAlign?, b: TextAlign?): bool {
    if (va := a) { if (vb := b) return va == vb; return false; }
    return b == null;
}

fn optGlassRimEql(a: GlassRim?, b: GlassRim?): bool {
    if (va := a) { if (vb := b) return va.eql(vb); return false; }
    return b == null;
}

fn optGradientEql(a: Gradient?, b: Gradient?): bool {
    if (va := a) { if (vb := b) return va.eql(vb); return false; }
    return b == null;
}

fn mixHashU64(h: u64, v: u64): u64 { return (h ^ v) *% 0x94D0_49BB_1331_11EB; }
fn mixHashF32(h: u64, v: f32): u64 { const bits: u32 = @bitCast(v); return mixHashU64(h, bits as u64); }
fn mixHashOptColor(h: u64, c: Color?): u64 {
    if (v := c) return mixHashU64(mixHashU64(h, 1), v.hashBits());
    return mixHashU64(h, 0);
}

/// Visual, padding, clip, motion, and typography style of a declared node.
pub struct Style {
    direction: Direction = Direction.Inherit,
    pad: Insets = Insets{ left: 0.0, top: 0.0, right: 0.0, bottom: 0.0, specified: false },
    radius: f32 = 0.0,
    radii: CornerRadii? = null,
    squircle: bool = false,
    corners: CornerShape = CornerShape.Rounded,
    border_w: f32 = 0.0,
    bg: Color? = null,
    hover_bg: Color? = null,
    pressed_bg: Color? = null,
    border: Color? = null,
    hover_border: Color? = null,
    pressed_border: Color? = null,
    color: Color? = null,
    hover_color: Color? = null,
    pressed_color: Color? = null,
    caret_ink: Color? = null,
    font: Font = Font{},
    text_align: TextAlign? = null,
    text_trim: TextTrim = TextTrim.None,
    skip_text_measure: bool = false,
    shadow_blur: f32 = 0.0,
    shadow_dy: f32 = 0.0,
    shadow_alpha: f32 = 0.0,
    scale: f32 = 1.0,
    rotation: f32 = 0.0,
    anchor_x: f32 = 0.5,
    anchor_y: f32 = 0.5,
    opacity: f32 = 1.0,
    hover_opacity: f32? = null,
    pressed_opacity: f32? = null,
    inherit_hover: bool = false,
    opacity_window: OpacityWindow = OpacityWindow{},
    transition: Transition = Transition.Inherit,
    animate: bool = false,
    fade_enter: bool = false,
    fade_exit: bool = false,
    snap_children: bool = false,
    focus_for: Id = NO_KEY,
    enter_dy: f32 = 0.0,
    vibrancy: bool = false,
    clip_children: bool = false,
    overlay: bool = false,
    blocks_input: bool = true,
    frost: f32 = 0.0,
    glass: Glass = Glass.Flat,
    overscroll: Overscroll = Overscroll.None,
    scroll_fade_top: u8 = 0,
    group_opacity: bool = false,
    glass_rim: GlassRim? = null,
    gradient: Gradient? = null,

    static fn plain(): Style { return Style{}; }
    fn withBg(bg: Color): Style { let s = _; s.bg = bg; return s; }
    fn withHoverBg(hover_bg: Color): Style { let s = _; s.hover_bg = hover_bg; return s; }
    fn withPressedBg(pressed_bg: Color): Style { let s = _; s.pressed_bg = pressed_bg; return s; }
    fn withHoverBorder(hover_border: Color): Style { let s = _; s.hover_border = hover_border; return s; }
    fn withPressedBorder(pressed_border: Color): Style { let s = _; s.pressed_border = pressed_border; return s; }
    fn withColor(color: Color): Style { let s = _; s.color = color; return s; }
    fn withHoverColor(hover_color: Color): Style { let s = _; s.hover_color = hover_color; return s; }
    fn withPressedColor(pressed_color: Color): Style { let s = _; s.pressed_color = pressed_color; return s; }
    fn withPad(pad: Insets): Style { let s = _; s.pad = pad; return s; }
    fn withRadius(radius: f32): Style { let s = _; s.radius = radius; return s; }
    fn withBorder(w: f32, c: Color): Style { let s = _; s.border_w = w; s.border = c; return s; }
    fn withPadAll(pt: f32): Style { let s = _; s.pad = Insets.all(pt); return s; }
    fn withPadXy(x: f32, y: f32): Style { let s = _; s.pad = Insets.xy(x, y); return s; }
    fn withFont(font: Font): Style { let s = _; s.font = font; return s; }
    fn withCorners(corners: CornerShape): Style { let s = _; s.corners = corners; return s; }
    fn withOpacity(opacity: f32): Style { let s = _; s.opacity = opacity; return s; }
    fn withHoverOpacity(hover_opacity: f32): Style { let s = _; s.hover_opacity = hover_opacity; return s; }
    fn withPressedOpacity(pressed_opacity: f32): Style { let s = _; s.pressed_opacity = pressed_opacity; return s; }
    fn withInheritHover(inherit_hover: bool): Style { let s = _; s.inherit_hover = inherit_hover; return s; }
    fn withOpacityWindow(window: OpacityWindow): Style { let s = _; s.opacity_window = window; return s; }
    fn withFocusFor(focus_for: Id): Style { let s = _; s.focus_for = focus_for; return s; }
    fn withTransition(transition: Transition): Style { let s = _; s.transition = transition; return s; }
    fn withGlass(glass: Glass): Style { let s = _; s.glass = glass; return s; }
    fn withGlassRim(rim: GlassRim): Style { let s = _; s.glass_rim = rim; return s; }
    fn withFrost(frost: f32): Style { let s = _; s.frost = frost; return s; }
    fn withGradient(grad: Gradient): Style { let s = _; s.gradient = grad; return s; }
    fn withOverlay(overlay: bool): Style { let s = _; s.overlay = overlay; return s; }
    fn withClipChildren(clip_children: bool): Style { let s = _; s.clip_children = clip_children; return s; }
    fn withRadii(radii: CornerRadii): Style { let s = _; s.radii = radii; return s; }

    fn eql(other: Style): bool {
        return _.direction == other.direction && _.pad.eql(other.pad) && _.radius == other.radius
            && optRadiiEql(_.radii, other.radii) && _.squircle == other.squircle
            && _.corners == other.corners && _.border_w == other.border_w
            && optColorEql(_.bg, other.bg) && optColorEql(_.hover_bg, other.hover_bg)
            && optColorEql(_.pressed_bg, other.pressed_bg) && optColorEql(_.border, other.border)
            && optColorEql(_.hover_border, other.hover_border) && optColorEql(_.pressed_border, other.pressed_border)
            && optColorEql(_.color, other.color) && optColorEql(_.hover_color, other.hover_color)
            && optColorEql(_.pressed_color, other.pressed_color) && optColorEql(_.caret_ink, other.caret_ink)
            && _.font.eql(other.font) && optTextAlignEql(_.text_align, other.text_align)
            && _.text_trim == other.text_trim && _.skip_text_measure == other.skip_text_measure
            && _.shadow_blur == other.shadow_blur && _.shadow_dy == other.shadow_dy
            && _.shadow_alpha == other.shadow_alpha && _.scale == other.scale
            && _.rotation == other.rotation && _.anchor_x == other.anchor_x
            && _.anchor_y == other.anchor_y && _.opacity == other.opacity
            && optF32Eql(_.hover_opacity, other.hover_opacity) && optF32Eql(_.pressed_opacity, other.pressed_opacity)
            && _.inherit_hover == other.inherit_hover && _.opacity_window.eql(other.opacity_window)
            && _.transition.eql(other.transition) && _.animate == other.animate
            && _.fade_enter == other.fade_enter && _.fade_exit == other.fade_exit
            && _.snap_children == other.snap_children && _.focus_for.eql(other.focus_for)
            && _.enter_dy == other.enter_dy && _.vibrancy == other.vibrancy
            && _.clip_children == other.clip_children && _.overlay == other.overlay
            && _.blocks_input == other.blocks_input && _.frost == other.frost
            && _.glass == other.glass && _.overscroll == other.overscroll
            && _.scroll_fade_top == other.scroll_fade_top && _.group_opacity == other.group_opacity
            && optGlassRimEql(_.glass_rim, other.glass_rim) && optGradientEql(_.gradient, other.gradient);
    }

    fn hashBits(): u64 {
        let h: u64 = 0x9E37_79B9_7F4A_7C15;
        h = mixHashU64(h, (@intFromEnum(_.direction)) as u64);
        h = mixHashF32(mixHashF32(mixHashF32(mixHashF32(h, _.pad.left), _.pad.top), _.pad.right), _.pad.bottom);
        h = mixHashU64(mixHashF32(h, _.radius), if (_.pad.specified) 1 else 0);
        h = mixHashU64(mixHashU64(h, if (_.squircle) 1 else 0), (@intFromEnum(_.corners)) as u64);
        h = mixHashOptColor(mixHashOptColor(mixHashOptColor(mixHashF32(h, _.border_w), _.bg), _.hover_bg), _.pressed_bg);
        h = mixHashOptColor(mixHashOptColor(mixHashOptColor(h, _.border), _.hover_border), _.pressed_border);
        h = mixHashOptColor(mixHashOptColor(mixHashOptColor(mixHashOptColor(h, _.color), _.hover_color), _.pressed_color), _.caret_ink);
        h = mixHashF32(mixHashU64(mixHashF32(h, _.font.scale), _.font.face as u64), _.font.size_pt);
        h = mixHashF32(mixHashF32(mixHashF32(h, _.shadow_blur), _.shadow_dy), _.shadow_alpha);
        h = mixHashF32(mixHashF32(mixHashF32(mixHashF32(h, _.scale), _.rotation), _.opacity), _.frost);
        h = mixHashU64(mixHashU64(mixHashU64(h, (@intFromEnum(_.glass)) as u64), if (_.overlay) 1 else 0), _.focus_for.bits);
        return h ^ (h >> 31);
    }
}

pub struct StyleId {
    raw: u32 = 0,

    static fn none(): StyleId { return StyleId{ raw: 0 }; }
    static fn fromRaw(raw: u32): StyleId { return StyleId{ raw: raw }; }
    fn rawVal(): u32 { return _.raw; }
    fn isNone(): bool { return _.raw == 0; }
    fn isSome(): bool { return _.raw != 0; }
    fn eql(other: StyleId): bool { return _.raw == other.raw; }
}

/// Flat layout descriptor (`ui.Box` in Blood; named `BoxSpec` in CP to avoid colliding with `Box<dyn Trait>`).
pub struct BoxSpec {
    style: StyleId = StyleId{ raw: 0 },
    w: Sizing = Sizing.Fill,
    h: Sizing = Sizing.Hug,
    gap: f32 = 0.0,
    min_w: f32 = 0.0,
    max_w: f32 = 0.0,
    min_h: f32 = 0.0,
    max_h: f32 = 0.0,
    align_mode: Align = Align.Start,
    justify: Justify = Justify.Start,
    snap: bool = false,
    pad: Insets = Insets{ left: 0.0, top: 0.0, right: 0.0, bottom: 0.0, specified: false },

    static fn fill(): BoxSpec { return BoxSpec{ w: Sizing.Fill, h: Sizing.Fill }; }
    static fn hug(): BoxSpec { return BoxSpec{ w: Sizing.Hug, h: Sizing.Hug }; }
    static fn fixed(w: f32, h: f32): BoxSpec { return BoxSpec{ w: Sizing.fixed(w), h: Sizing.fixed(h) }; }
    static fn withGapOnly(gap: f32): BoxSpec { return BoxSpec{ gap: gap }; }
    static fn row(gap: f32): BoxSpec { return BoxSpec{ h: Sizing.Hug, gap: gap, align_mode: Align.Center }; }
    static fn col(gap: f32): BoxSpec { return BoxSpec{ h: Sizing.Hug, gap: gap }; }
    fn withSize(w: Sizing, h: Sizing): BoxSpec { let b = _; b.w = w; b.h = h; return b; }
    fn withW(w: Sizing): BoxSpec { return _.withSize(w, _.h); }
    fn withH(h: Sizing): BoxSpec { return _.withSize(_.w, h); }
    fn withGap(gap: f32): BoxSpec { let b = _; b.gap = gap; return b; }
    fn withAlign(a: Align): BoxSpec { let b = _; b.align_mode = a; return b; }
    fn withJustify(justify: Justify): BoxSpec { let b = _; b.justify = justify; return b; }
    fn withMin(w: f32, h: f32): BoxSpec { let b = _; b.min_w = w; b.min_h = h; return b; }
    fn withMax(w: f32, h: f32): BoxSpec { let b = _; b.max_w = w; b.max_h = h; return b; }
    fn withStyle(s: StyleId): BoxSpec { let b = _; b.style = s; return b; }
    fn withPad(pad: Insets): BoxSpec { let b = _; b.pad = pad; return b; }
    fn withPadAll(pt: f32): BoxSpec { return _.withPad(Insets.all(pt)); }
    fn withPadXy(x: f32, y: f32): BoxSpec { return _.withPad(Insets.xy(x, y)); }
}
