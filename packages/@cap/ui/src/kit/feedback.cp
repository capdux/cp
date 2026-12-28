// Origin: Ported from _ref/blood/pkg/ui/kit/{avatar,badge,feedback,progress,rolling_number,skeleton,toast}.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Feedback & Data Display widgets: Avatar, Badge, Kbd, Callout, Toast, EmptyState, Tooltip,
// ProgressBar, Meter, Spinner, RollingNumber (backed by `@cap/motion` Odometer), Skeleton, and ToastQueue/ToastStack.

import std from "std";
import { ManagedVec, OwnedStr, RaiiColError } from "cap:col";
import {
    CAP_ROUND, Color, CornerShape, FACE_MEDIUM, FACE_MONO, FACE_REGULAR, FACE_SEMIBOLD,
    FACE_TABULAR_MONO, ImageId, TextAlign, ThemeKind, clamp01, isFiniteF32, maxF32, minF32,
    nonnegF32,
} from "../gpu/abi.cp";
import {
    Align, BoxSpec, Font, GridTrack, Insets, Size, Sizing, Style,
} from "../style.cp";
import {
    Odometer, SETTLE, SWIFT, TAU, Value, advance as springAdvance, moving, rest, retarget,
} from "../../../motion/src/index.cp";
import {
    A11Y_NONE, FeedbackTone, KitCanvasArc, KitTree, kitButtonFillStates, kitStatusColor, kitTheme,
} from "./navigation.cp";

// ============================================================================
// Widget 14: Avatar (`avatar.blood`)
// ============================================================================

pub const DEFAULT_AVATAR_PT: f32 = 28.0;

/// Corner contour for `avatarInitials` and `avatarImage`.
pub enum AvatarShape: u8 { Circle = 0, Rounded = 1 }

fn avatarSize(size_pt: f32): f32 {
    if (!isFiniteF32(size_pt) || size_pt <= 0.0) return DEFAULT_AVATAR_PT;
    return nonnegF32(size_pt);
}

struct AvatarContour { corners: CornerShape, radius: f32 }

fn avatarCorners(shape: AvatarShape, size: f32): AvatarContour {
    switch (shape) {
        .Circle => return AvatarContour{ corners: CornerShape.Circle, radius: 0.0 },
        .Rounded => return AvatarContour{ corners: CornerShape.Rounded, radius: size * 0.25 },
    }
}

/// Fixed `size_pt x size_pt` square showing centered `initials`. Non-positive or non-finite defaults to `28.0` pt.
pub fn avatarInitials(
    v: *KitTree,
    key_name: string,
    initials: string,
    size_pt: f32,
    bg: Color,
    fg: Color,
    shape: AvatarShape,
) {
    const size = avatarSize(size_pt);
    const contour = avatarCorners(shape, size);
    const st = v.style(Style{
        corners: contour.corners,
        radius: contour.radius,
        bg: bg,
        clip_children: true,
    });
    * = v.beginRow(key_name, BoxSpec{ style: st, w: Sizing.fixed(size), h: Sizing.fixed(size), align_mode: Align.Center });
    const text_st = v.style(Style{
        font: Font.aligned(size * 0.42, FACE_MEDIUM, TextAlign.Center),
        color: fg,
    });
    * = v.textBox("initials", initials, Sizing.Fill, Sizing.Hug, text_st);
    v.end();
}

/// Fixed `size_pt x size_pt` clipped container rendering `img`. Non-positive or non-finite defaults to `28.0` pt.
pub fn avatarImage(
    v: *KitTree,
    key_name: string,
    img: ImageId,
    size_pt: f32,
    shape: AvatarShape,
) {
    const size = avatarSize(size_pt);
    const contour = avatarCorners(shape, size);
    const st = v.style(Style{
        corners: contour.corners,
        radius: contour.radius,
        clip_children: true,
    });
    * = v.beginStack(key_name, BoxSpec{ style: st, w: Sizing.fixed(size), h: Sizing.fixed(size) });
    * = v.image("image", Size.init(size, size), img);
    v.end();
}

// ============================================================================
// Widget 15: Badge & Kbd (`badge.blood`)
// ============================================================================

/// Semantic tone for a badge chip.
pub enum BadgeTone: u8 {
    Neutral = 0,
    Accent = 1,
    Ok = 2,
    Warn = 3,
    Danger = 4,
    Link = 5,
}

pub struct ColorPair { bg: Color, fg: Color }

fn tintedBadge(c: Color): ColorPair {
    return ColorPair{ bg: c.withAlpha(0.14), fg: c };
}

pub fn badgeColors(theme: ThemeKind, tone: BadgeTone): ColorPair {
    const t = kitTheme(theme);
    switch (tone) {
        .Neutral => return ColorPair{ bg: t.border, fg: t.muted },
        .Accent => {
            const fg: u32 = if (theme == ThemeKind.Dark) 0xf87171 else 0xb91c1c;
            return ColorPair{ bg: t.accent.withAlpha(0.14), fg: Color.fromRgb(fg, 1.0) };
        },
        .Ok => return tintedBadge(kitStatusColor(theme, FeedbackTone.Ok)),
        .Warn => return tintedBadge(kitStatusColor(theme, FeedbackTone.Warn)),
        .Danger => return tintedBadge(kitStatusColor(theme, FeedbackTone.Danger)),
        .Link => return tintedBadge(kitStatusColor(theme, FeedbackTone.Info)),
    }
}

/// Emits a themed inline badge chip wrapping `label`.
pub fn badge(v: *KitTree, key_name: string, label: string, tone: BadgeTone, theme: ThemeKind) {
    const colors = badgeColors(theme, tone);
    const st = v.style(Style{
        bg: colors.bg,
        radius: 4.0,
        corners: CornerShape.Rounded,
        pad: Insets.xy(6.0, 2.0),
    });
    * = v.beginRow(key_name, BoxSpec{ style: st, w: Sizing.Hug, h: Sizing.Hug, align_mode: Align.Center });
    const text_st = v.style(Style{
        font: Font.sized(11.0, FACE_MEDIUM),
        color: colors.fg,
    });
    * = v.text("label", label, text_st);
    v.end();
}

/// Emits a compact monospace keyboard shortcut chip with a subtle sunken surface and hairline border.
pub fn kbd(v: *KitTree, key_name: string, keys: string, theme: ThemeKind) {
    const t = kitTheme(theme);
    const st = v.style(Style{
        bg: t.bg,
        border: t.subtle.withAlpha(0.30),
        border_w: 1.0,
        radius: 4.0,
        pad: Insets.xy(5.0, 2.0),
    });
    * = v.beginRow(key_name, BoxSpec{ style: st, w: Sizing.Hug, h: Sizing.Hug, align_mode: Align.Center });
    const text_st = v.style(Style{
        font: Font.sized(11.0, FACE_MONO),
        color: t.muted,
    });
    * = v.text("keys", keys, text_st);
    v.end();
}

// ============================================================================
// Widget 16: Feedback — Callout, Toast, EmptyState, Tooltip (`feedback.blood`)
// ============================================================================

pub fn toneSymbol(tone: FeedbackTone): string {
    switch (tone) {
        .Info => return "i",
        .Ok => return "✓",
        .Warn => return "!",
        .Danger => return "×",
    }
}

pub struct FeedbackColors { bg: Color, border: Color, ink: Color }

pub fn feedbackColors(theme: ThemeKind, tone: FeedbackTone): FeedbackColors {
    const fg = kitStatusColor(theme, tone);
    const surface = kitTheme(theme).surface;
    return FeedbackColors{
        bg: Color.overSrgb(surface, fg, 0.14),
        border: fg.withAlpha(0.45),
        ink: fg,
    };
}

/// Renders a compact themed callout banner with an accent bar, symbol, optional title, and message.
pub fn callout(
    v: *KitTree,
    key_name: string,
    tone: FeedbackTone,
    title: string,
    message: string,
    theme: ThemeKind,
) {
    const t = kitTheme(theme);
    const fc = feedbackColors(theme, tone);
    const root_st = v.style(Style{
        bg: fc.bg,
        border_w: 1.0,
        border: fc.border,
        radius: 6.0,
        pad: Insets.xy(12.0, 10.0),
    });
    * = v.beginRow(key_name, BoxSpec{ h: Sizing.Hug, gap: 10.0, align_mode: Align.Center, style: root_st });
    const accent_st = v.style(Style{ bg: fc.ink, corners: CornerShape.Capsule });
    * = v.beginCol("accent", BoxSpec{ w: Sizing.fixed(3.0), h: Sizing.Fill, style: accent_st });
    v.decorative();
    v.end();

    const symbol_st = v.style(Style{ font: Font.sized(13.0, FACE_SEMIBOLD), color: fc.ink });
    * = v.text("symbol", toneSymbol(tone), symbol_st);
    v.decorative();

    * = v.beginCol("content", BoxSpec{ h: Sizing.Hug, gap: 2.0 });
    if (title.len > 0) {
        const title_st = v.style(Style{ font: Font.sized(13.0, FACE_SEMIBOLD), color: fc.ink });
        * = v.text("title", title, title_st);
    }
    const message_st = v.style(Style{ color: t.muted });
    * = v.text("message", message, message_st);
    v.end(); // content
    v.end(); // root
}

/// Renders a non-blocking floating toast banner on the overlay layer with an optional dismiss button.
pub fn toast(
    v: *KitTree,
    key_name: string,
    tone: FeedbackTone,
    message: string,
    dismiss_label: string,
    theme: ThemeKind,
    on_dismiss_msg: u64?,
) {
    const t = kitTheme(theme);
    const fc = feedbackColors(theme, tone);
    const root_st = v.style(Style{
        overlay: true,
        blocks_input: false,
        bg: fc.bg,
        border_w: 1.0,
        border: fc.border,
        radius: 6.0,
        pad: Insets.xy(14.0, 10.0),
    });
    * = v.beginRow(key_name, BoxSpec{ w: Sizing.Hug, h: Sizing.Hug, gap: 12.0, align_mode: Align.Center, style: root_st });
    const symbol_st = v.style(Style{ font: Font.sized(13.0, FACE_SEMIBOLD), color: fc.ink });
    * = v.text("symbol", toneSymbol(tone), symbol_st);
    v.decorative();

    const message_st = v.style(Style{ color: t.text });
    * = v.text("message", message, message_st);

    if (msg := on_dismiss_msg) {
        const label = if (dismiss_label.len > 0) dismiss_label else "Dismiss";
        const id = v.scopeId().child("dismiss");
        const dismiss_st = v.style(Style{
            bg: Color.clear(),
            color: fc.ink,
            pad: Insets.xy(8.0, 4.0),
            radius: 4.0,
            focus_for: id,
        });
        * = v.buttonStyled("dismiss", label, dismiss_st, msg);
    }
    v.end();
}

/// Renders a centered empty-state placeholder with optional symbol, title, detail, and action button.
pub fn emptyState(
    v: *KitTree,
    key_name: string,
    symbol: string,
    title: string,
    detail: string,
    action_label: string,
    theme: ThemeKind,
    on_action_msg: u64?,
) {
    const t = kitTheme(theme);
    const root_st = v.style(Style{ pad: Insets.all(24.0) });
    * = v.beginCol(key_name, BoxSpec{ h: Sizing.Fill, style: root_st });
    * = v.spacer("top", Sizing.fixed(0.0), Sizing.Fill);
    * = v.beginRow("center", BoxSpec{ h: Sizing.Hug });
    * = v.spacer("left", Sizing.Fill, Sizing.fixed(0.0));
    * = v.beginCol("body", BoxSpec{ w: Sizing.Hug, h: Sizing.Hug, gap: 6.0 });

    if (symbol.len > 0) {
        const symbol_st = v.style(Style{ font: Font.aligned(24.0, FACE_REGULAR, TextAlign.Center), color: t.subtle });
        * = v.textBox("symbol", symbol, Sizing.Fill, Sizing.Hug, symbol_st);
        v.decorative();
    }
    if (title.len > 0) {
        const title_st = v.style(Style{ font: Font.aligned(15.0, FACE_SEMIBOLD, TextAlign.Center), color: t.text });
        * = v.textBox("title", title, Sizing.Fill, Sizing.Hug, title_st);
    }
    if (detail.len > 0) {
        const detail_st = v.style(Style{ font: Font.aligned(13.0, FACE_REGULAR, TextAlign.Center), color: t.muted });
        * = v.textBox("detail", detail, Sizing.Fill, Sizing.Hug, detail_st);
    }
    if (msg := on_action_msg) {
        const row_st = v.style(Style{ pad: Insets{ left: 0.0, top: 8.0, right: 0.0, bottom: 0.0 } });
        * = v.beginRow("action_row", BoxSpec{ h: Sizing.Hug, style: row_st });
        * = v.spacer("aleft", Sizing.Fill, Sizing.fixed(0.0));
        const states = kitButtonFillStates(t.surface, t.text);
        const id = v.scopeId().child("action");
        const action_st = v.style(Style{
            bg: t.surface,
            hover_bg: states.hover_bg,
            pressed_bg: states.pressed_bg,
            color: t.text,
            radius: 6.0,
            pad: Insets.xy(14.0, 7.0),
            focus_for: id,
        });
        * = v.buttonStyled("action", action_label, action_st, msg);
        * = v.spacer("aright", Sizing.Fill, Sizing.fixed(0.0));
        v.end(); // action_row
    }

    v.end(); // body
    * = v.spacer("right", Sizing.Fill, Sizing.fixed(0.0));
    v.end(); // center
    * = v.spacer("bottom", Sizing.fixed(0.0), Sizing.Fill);
    v.end(); // root
}

/// Renders a decorative, click-through overlay tooltip chip for `text`.
pub fn tooltip(v: *KitTree, key_name: string, text: string, theme: ThemeKind) {
    if (text.len == 0) return;
    const t = kitTheme(theme);
    const tip_st = v.style(Style{
        overlay: true,
        blocks_input: false,
        bg: t.surface.withAlpha(0.96),
        border_w: 1.0,
        border: t.subtle.withAlpha(0.35),
        radius: 4.0,
        pad: Insets.xy(8.0, 4.0),
    });
    * = v.beginRow(key_name, BoxSpec{ w: Sizing.Hug, h: Sizing.Hug, style: tip_st });
    v.decorative();
    const label_st = v.style(Style{ font: Font.sized(11.0, FACE_MEDIUM), color: t.text });
    * = v.text("label", text, label_st);
    v.end();
}

// ============================================================================
// Widget 17: Progress Bar, Meter & GPU Spinner (`progress.blood`)
// ============================================================================

pub const PROGRESS_DEFAULT_H: f32 = 6.0;
pub const SPINNER_DEFAULT_SIZE: f32 = 16.0;
pub const SPINNER_RAD_PER_S: f32 = 5.5;

/// Spring-smoothed determinate progress value backed by `@cap/motion` `SETTLE`.
pub struct ProgressMotion {
    val: Value,

    static fn init(initial: f32): ProgressMotion {
        return ProgressMotion{ val: rest(clamp01(initial)) };
    }

    fn set(*_, target: f32, reduced: bool) {
        const clamped = clamp01(target);
        if (reduced) {
            _.val = rest(clamped);
        } else {
            retarget(*_.val, clamped);
        }
    }

    fn advance(*_, dt: f32): bool {
        return springAdvance(*_.val, SETTLE.enter, nonnegF32(dt), 0.0005);
    }

    fn value(): f32 { return clamp01(_.val.x); }
    fn isMoving(): bool { return moving(_.val); }
}

fn progressBarFill(v: *KitTree, key_name: string, value: f32, width: f32, track: Color, fill: Color) {
    const clamped = clamp01(value);
    const h = PROGRESS_DEFAULT_H;
    const fill_opacity: f32 = if (clamped > 0.0) 1.0 else 0.0;

    if (isFiniteF32(width) && width > 0.0) {
        const fill_w = width * clamped;
        const row_st = v.style(Style{
            corners: CornerShape.Capsule,
            bg: track,
            clip_children: true,
        });
        * = v.beginRow(key_name, BoxSpec{ w: Sizing.fixed(width), h: Sizing.fixed(h), style: row_st });
        const fill_st = v.style(Style{
            corners: CornerShape.Capsule,
            bg: fill,
            opacity: fill_opacity,
        });
        * = v.beginCol("fill", BoxSpec{ w: Sizing.fixed(fill_w), h: Sizing.Fill, style: fill_st });
        v.end(); // fill
        v.end(); // row
        return;
    }

    const rest_frac = 1.0 - clamped;
    let col_a: GridTrack = GridTrack.fr(clamped);
    let col_b: GridTrack = GridTrack.fr(rest_frac);
    if (clamped <= 0.0) {
        col_a = GridTrack.fixed(0.0);
        col_b = GridTrack.fr(1.0);
    } else if (rest_frac <= 0.0) {
        col_a = GridTrack.fr(1.0);
        col_b = GridTrack.fixed(0.0);
    }
    const grid_st = v.style(Style{
        corners: CornerShape.Capsule,
        bg: track,
        clip_children: true,
    });
    * = v.beginGrid2(key_name, BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(h), style: grid_st }, col_a, col_b);
    const fill_st = v.style(Style{
        corners: CornerShape.Capsule,
        bg: fill,
        opacity: fill_opacity,
    });
    * = v.beginCol("fill", BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(h), style: fill_st });
    v.end();
    * = v.spacer("rest", Sizing.Fill, Sizing.fixed(h));
    v.end(); // grid
}

/// Themed determinate progress bar. `value` clamps to `[0, 1]` (`NaN` -> `0`).
/// Positive finite `width` uses fixed width; `width <= 0` fills parent via a 2-column grid.
pub fn progressBar(v: *KitTree, key_name: string, value: f32, width: f32, theme: ThemeKind) {
    const t = kitTheme(theme);
    progressBarFill(v, key_name, value, width, t.subtle.withAlpha(0.30), t.accent);
}

/// Threshold-colored progress meter selecting Ok, Warn, or Danger status colors.
pub fn meter(
    v: *KitTree,
    key_name: string,
    value: f32,
    warn_at: f32,
    danger_at: f32,
    width: f32,
    theme: ThemeKind,
) {
    const clamped = clamp01(value);
    const sev: FeedbackTone = if (isFiniteF32(danger_at) && clamped >= danger_at)
        FeedbackTone.Danger
    else if (isFiniteF32(warn_at) && clamped >= warn_at)
        FeedbackTone.Warn
    else
        FeedbackTone.Ok;
    const track = kitTheme(theme).subtle.withAlpha(0.30);
    const fill = kitStatusColor(theme, sev);
    progressBarFill(v, key_name, clamped, width, track, fill);
}

/// Decorative spinning arc animated on GPU `Paint` frames with no `draw` calls.
/// Non-positive or non-finite `size_pt` defaults to `16.0`.
pub fn spinner(v: *KitTree, key_name: string, size_pt: f32, color: Color) {
    const size = if (isFiniteF32(size_pt) && size_pt > 0.0) size_pt else SPINNER_DEFAULT_SIZE;
    const stroke_w = maxF32(1.5, size * 0.125);
    const radius = maxF32(0.5, (size - stroke_w) * 0.5);
    const arc = KitCanvasArc{
        ink: color,
        stroke_w: stroke_w,
        radius: radius,
        start_angle: 0.0,
        sweep_angle: TAU * 0.75,
        caps: CAP_ROUND,
        spin_rad_per_s: SPINNER_RAD_PER_S,
    };
    * = v.canvasArc(key_name, Size.init(size, size), arc);
    v.decorative();
}

// ============================================================================
// Widget 18: Rolling Number (`rolling_number.blood` — backed by `@cap/motion` Odometer)
// ============================================================================

const NUMERALS: [10]string = ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9"];

pub struct NumberType {
    column: f32 = 10.0,
    height: f32 = 20.0,
    size: f32 = 14.0,
    color: Color = Color{},
    overlay: bool = false,

    /// Builds default display metrics for `size` in points using `theme`'s primary text ink.
    static fn fromTheme(theme: ThemeKind, size: f32): NumberType {
        const sz = nonnegF32(size);
        return NumberType{
            column: sz * 0.72,
            height: sz * 1.4,
            size: sz,
            color: kitTheme(theme).text,
            overlay: false,
        };
    }
}

fn emitNumberFace(v: *KitTree, key_name: string, digit: u64, offset: f32, f: NumberType) {
    const st = v.style(Style{
        font: Font.aligned(f.size, FACE_TABULAR_MONO, TextAlign.Center),
        color: f.color,
        overlay: f.overlay,
    });
    const idx: usize = (digit % 10) as usize;
    * = v.textBox(key_name, NUMERALS[idx], Sizing.Fill, Sizing.Fill, st);
    if (offset != 0.0) {
        const room = maxF32(0.0, 0.5 * (f.height - 0.73 * f.size) - 0.5);
        const fade = minF32(room, maxF32(0.12 * f.size, 2.5));
        v.slideText(0.0, offset * f.height, fade);
    }
}

/// Fixed-width, right-aligned rolling decimal counter backed directly by `@cap/motion` `Odometer`.
/// Accessibility sees the semantic value once on the root; individual scrolling glyphs are decorative.
pub fn rollingNumber(v: *KitTree, key_name: string, o: *const Odometer, f: NumberType) {
    const wheels = o.wheels();
    const total_w: f32 = f.column * (wheels.len as f32);
    * = v.beginCol(key_name, BoxSpec{ w: Sizing.fixed(total_w), h: Sizing.fixed(f.height) });
    v.describe(A11Y_NONE, o.label());

    * = v.beginRow("digits", BoxSpec.fill());
    v.decorative();
    let col: usize = 0;
    while (col < wheels.len) : (col += 1) {
        const place: usize = wheels.len - col - 1;
        * = v.beginColIx(place as u64, BoxSpec{ w: Sizing.fixed(f.column), h: Sizing.Fill });
        const pos = wheels[place].faces();
        if (pos.reveal > 0.0) {
            const window_st = v.style(Style{
                clip_children: true,
                opacity: pos.reveal,
                snap_children: true,
            });
            * = v.beginStack("window", BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, style: window_st });
            const y = 1.0 - pos.reveal - pos.fraction;
            emitNumberFace(v, "first", pos.first, y, f);
            if (pos.fraction > 0.0) {
                emitNumberFace(v, "second", pos.second, y + 1.0, f);
            }
            v.end(); // window
        }
        v.end(); // col_ix
    }
    v.end(); // digits
    v.end(); // root col
}

// ============================================================================
// Widget 19: Skeleton Loading Placeholders (`skeleton.blood`)
// ============================================================================

pub const DEFAULT_SKELETON_LINE_PT: f32 = 12.0;

fn skeletonFill(theme: ThemeKind): Color {
    return kitTheme(theme).border.withAlpha(0.65);
}

/// Decorative placeholder box omitted from accessibility hit testing.
pub fn skeleton(v: *KitTree, key_name: string, w: Sizing, h: Sizing, radius: f32, theme: ThemeKind) {
    const fill = skeletonFill(theme);
    const r = nonnegF32(radius);
    const st = v.style(Style{ radius: r, bg: fill });
    * = v.beginCol(key_name, BoxSpec{ w: w, h: h, style: st });
    v.decorative();
    v.end();
}

/// `count` stacked decorative skeleton bars keyed via `beginColIx`. When `count == 0`, does nothing.
/// Non-positive or non-finite `line_h` defaults to `12.0` pt.
pub fn skeletonLines(
    v: *KitTree,
    key_name: string,
    count: u64,
    line_h: f32,
    gap: f32,
    theme: ThemeKind,
) {
    if (count == 0) return;
    const h = if (!isFiniteF32(line_h) || line_h <= 0.0) DEFAULT_SKELETON_LINE_PT else nonnegF32(line_h);
    const g = nonnegF32(gap);
    const r = minF32(4.0, h * 0.5);
    const fill = skeletonFill(theme);
    const st = v.style(Style{ radius: r, bg: fill });
    * = v.beginCol(key_name, BoxSpec{ h: Sizing.Hug, gap: g });
    v.decorative();
    let i: u64 = 0;
    while (i < count) : (i += 1) {
        * = v.beginColIx(i, BoxSpec{ h: Sizing.fixed(h), style: st });
        v.end();
    }
    v.end();
}

// ============================================================================
// Widget 20: Bounded Toast Queue & Stacked Overlay Renderer (`toast.blood`)
// ============================================================================

/// Default maximum number of concurrent toasts retained by `ToastQueue`.
pub const MAX_TOASTS: u64 = 5;
/// Default auto-dismiss lifetime for a non-sticky toast, in milliseconds.
pub const DEFAULT_TOAST_TTL_MS: u32 = 4000;

const TOAST_STACK_GAP: f32 = 8.0;
const TOAST_MAX_W: f32 = 380.0;
const TOAST_RADIUS: f32 = 6.0;
const TOAST_BG_ALPHA: f32 = 0.14;
const TOAST_BORDER_ALPHA: f32 = 0.45;
const TOAST_SHADOW_BLUR: f32 = 10.0;
const TOAST_SHADOW_DY: f32 = 4.0;
const TOAST_SHADOW_ALPHA: f32 = 0.20;

/// Semantic severity tone for a queued toast notification.
pub enum ToastTone: u8 {
    Info = 0,
    Success = 1,
    Warning = 2,
    Error = 3,

    fn toFeedback(): FeedbackTone {
        switch (_) {
            .Info => return FeedbackTone.Info,
            .Success => return FeedbackTone.Ok,
            .Warning => return FeedbackTone.Warn,
            .Error => return FeedbackTone.Danger,
        }
    }

    fn glyph(): string {
        switch (_) {
            .Info => return "i",
            .Success => return "✓",
            .Warning => return "!",
            .Error => return "×",
        }
    }
}

/// One notification entry stored in `ToastQueue`.
/// A `ttl_ms` of `0` marks the toast as sticky so `ToastQueue.tick` never expires it.
pub struct ToastItem {
    id: u64 = 0,
    title: OwnedStr,
    detail: OwnedStr,
    ttl_ms: u32 = DEFAULT_TOAST_TTL_MS,
    elapsed_ms: u32 = 0,
    tone: ToastTone = ToastTone.Info,
    dismissible: bool = true,
    enter_spring: Value = Value{ x: 0.0, v: 0.0, to: 1.0 },

    static fn init(
        alloc: std.mem.Allocator,
        id: u64,
        tone: ToastTone,
        title: string,
        detail: string,
        ttl_ms: u32,
        dismissible: bool,
    ): ToastItem ! RaiiColError {
        let t_str = OwnedStr.fromSlice(alloc, title)?;
        errdefer t_str.deinit();
        let d_str = OwnedStr.fromSlice(alloc, detail)?;
        errdefer d_str.deinit();
        let enter_val = rest(0.0);
        retarget(*enter_val, 1.0);
        return ToastItem{
            id: id,
            title: move t_str,
            detail: move d_str,
            ttl_ms: ttl_ms,
            elapsed_ms: 0,
            tone: tone,
            dismissible: dismissible,
            enter_spring: enter_val,
        };
    }

    fn titleSlice(): string { return _.title.asSlice(); }
    fn detailSlice(): string { return _.detail.asSlice(); }
    fn isSticky(): bool { return _.ttl_ms == 0; }
    fn isExpired(): bool { return _.ttl_ms > 0 && _.elapsed_ms >= _.ttl_ms; }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.detail.deinit();
        _.title.deinit();
    }
}

/// Pure headless bounded FIFO queue of `ToastItem`s with monotonic IDs, eviction, pause, and spring entry.
pub struct ToastQueue {
    alloc: std.mem.Allocator,
    entries: ManagedVec<ToastItem>,
    max_items: u64 = MAX_TOASTS,
    next_id: u64 = 1,
    paused: bool = false,

    static fn init(alloc: std.mem.Allocator): ToastQueue {
        return ToastQueue.withMax(alloc, MAX_TOASTS);
    }

    static fn withMax(alloc: std.mem.Allocator, max_items: u64): ToastQueue {
        return ToastQueue{
            alloc: alloc,
            entries: ManagedVec<ToastItem>.init(alloc),
            max_items: max_items,
            next_id: 1,
            paused: false,
        };
    }

    fn len(): u64 { return _.entries.len as u64; }
    fn isEmpty(): bool { return _.entries.len == 0; }
    fn maxItems(): u64 { return _.max_items; }
    fn isPaused(): bool { return _.paused; }
    fn items(): []const ToastItem { return _.entries.asSlice(); }

    fn removeAt(*_, idx: usize) {
        if (idx >= _.entries.len) return;
        if (slot := _.entries.atMut(idx)) {
            slot.deinit();
        }
        let i = idx;
        while (i + 1 < _.entries.len) : (i += 1) {
            _.entries.buf[i] = _.entries.buf[i + 1];
        }
        _.entries.len -= 1;
        _.entries.items = _.entries.buf[0.._.entries.len];
    }

    /// Appends a toast, evicting the oldest entry if at `max_items`. Returns monotonic ID (`>= 1`) or `0` if `max_items == 0`.
    fn push(
        *_,
        tone: ToastTone,
        title: string,
        detail: string,
        ttl_ms: u32,
        dismissible: bool,
    ): u64 ! RaiiColError {
        if (_.max_items == 0) return 0;
        while ((_.entries.len as u64) >= _.max_items) {
            _.removeAt(0);
        }
        const id = _.next_id;
        _.next_id = _.next_id +| 1;
        let item = ToastItem.init(_.alloc, id, tone, title, detail, ttl_ms, dismissible)?;
        _.entries.push(move item)?;
        return id;
    }

    /// Removes the toast with identifier `id`, returning `true` if one was removed.
    fn dismiss(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (_.entries.buf[i].id == id) {
                _.removeAt(i);
                return true;
            }
        }
        return false;
    }

    /// Removes every queued toast without resetting the monotonic ID sequence.
    fn dismissAll(*_) {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (slot := _.entries.atMut(i)) {
                slot.deinit();
            }
        }
        _.entries.clearRetainingCapacity();
    }

    fn pause(*_) { _.paused = true; }
    fn resumeTimers(*_) { _.paused = false; }

    /// Advances elapsed time on all non-sticky toasts by `dt_ms` using saturating addition and removes expired entries.
    fn tick(*_, dt_ms: u32): u64 {
        if (_.paused || _.entries.len == 0) return 0;
        let i: usize = 0;
        let removed: u64 = 0;
        while (i < _.entries.len) {
            const ttl = _.entries.buf[i].ttl_ms;
            if (ttl == 0) {
                i += 1;
                continue;
            }
            const next = _.entries.buf[i].elapsed_ms +| dt_ms;
            if (next >= ttl) {
                _.removeAt(i);
                removed += 1;
            } else {
                _.entries.buf[i].elapsed_ms = next;
                i += 1;
            }
        }
        return removed;
    }

    /// Advances `@cap/motion` entry springs for all queued toasts. Returns `true` if any are still moving.
    fn advanceMotion(*_, dt_s: f32): bool {
        let any_moving = false;
        const step = nonnegF32(dt_s);
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (slot := _.entries.atMut(i)) {
                if (springAdvance(*slot.enter_spring, SWIFT.enter, step, 0.001)) {
                    any_moving = true;
                }
            }
        }
        return any_moving;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.dismissAll();
        _.entries.deinit();
    }
}

/// Renders a non-blocking vertical overlay stack of themed toasts keyed by stable `item.id` (`key/<id>`).
pub fn toastStack(
    v: *KitTree,
    key_name: string,
    queue: *const ToastQueue,
    theme: ThemeKind,
    dismiss_base_msg: u64,
) {
    const items = queue.items();
    if (items.len == 0) return;
    const t = kitTheme(theme);
    const stack_st = v.style(Style{ overlay: true, blocks_input: false });
    * = v.beginCol(
        key_name,
        BoxSpec{ w: Sizing.Hug, h: Sizing.Hug, max_w: TOAST_MAX_W, gap: TOAST_STACK_GAP, style: stack_st },
    );

    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const id = items[i].id;
        const tone = items[i].tone;
        const dismissible = items[i].dismissible;
        const ink = kitStatusColor(theme, tone.toFeedback());
        const bg = Color.overSrgb(t.surface, ink, TOAST_BG_ALPHA);
        const border = ink.withAlpha(TOAST_BORDER_ALPHA);
        const opacity = clamp01(if (items[i].enter_spring.x > 0.0) items[i].enter_spring.x else 1.0);
        const card_st = v.style(Style{
            overlay: true,
            blocks_input: false,
            bg: bg,
            border_w: 1.0,
            border: border,
            radius: TOAST_RADIUS,
            pad: Insets.xy(14.0, 10.0),
            shadow_blur: TOAST_SHADOW_BLUR,
            shadow_dy: TOAST_SHADOW_DY,
            shadow_alpha: TOAST_SHADOW_ALPHA,
            opacity: opacity,
        });
        * = v.beginRowIx(id, BoxSpec{ w: Sizing.Hug, h: Sizing.Hug, gap: 12.0, align_mode: Align.Center, style: card_st });
        const sym_st = v.style(Style{ font: Font.sized(13.0, FACE_SEMIBOLD), color: ink });
        * = v.text("symbol", tone.glyph(), sym_st);
        v.decorative();

        * = v.beginCol("content", BoxSpec{ w: Sizing.Hug, h: Sizing.Hug, gap: 2.0 });
        const title_s = items[i].titleSlice();
        if (title_s.len > 0) {
            const title_st = v.style(Style{ font: Font.sized(13.0, FACE_SEMIBOLD), color: t.text });
            * = v.text("title", title_s, title_st);
        }
        const detail_s = items[i].detailSlice();
        if (detail_s.len > 0) {
            const detail_st = v.style(Style{ font: Font.sized(12.0, FACE_REGULAR), color: t.muted });
            * = v.text("detail", detail_s, detail_st);
        }
        v.end(); // content

        if (dismissible) {
            const btn_id = v.scopeId().child("dismiss");
            const btn_st = v.style(Style{
                bg: Color.clear(),
                color: ink,
                pad: Insets.xy(8.0, 4.0),
                radius: 4.0,
                focus_for: btn_id,
            });
            * = v.buttonStyled("dismiss", "Dismiss", btn_st, dismiss_base_msg + id);
        }
        v.end(); // row_ix
    }
    v.end(); // stack col
}
