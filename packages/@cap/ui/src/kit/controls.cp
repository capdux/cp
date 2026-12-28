// Origin: Ported from _ref/blood/pkg/ui/kit/{button,checkbox,controls,radio,segments_choice,slider,switch}.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Interactive input controls: Button, IconButton, Checkbox, Radio, Segments, SegmentsOf,
// TextField chrome, Range Slider (with keyboard/drag & @cap/motion spring), and Switch (with @cap/motion pose/clock/track).

import std from "std";
import {
    Color, CornerShape, FACE_MEDIUM, Id, NO_KEY, Rect, TextAlign, ThemeKind,
    clamp01, isFiniteF32, maxF32, minF32, nonnegF32,
} from "../gpu/abi.cp";
import {
    Align, BoxSpec, Font, IconTint, Insets, Sizing, SpringSpec, Style, Transition,
} from "../style.cp";
import { TextField } from "../field/index.cp";
import {
    SNAP, SWIFT, Spring, Value, advance as springAdvance, moving, pose, rest, retarget, segment,
} from "../../../motion/src/index.cp";
import {
    A11Y_DISABLED, A11Y_NONE, A11Y_SELECTABLE, A11Y_SELECTED, ButtonFillStates, FeedbackTone,
    KitDragEvent, KitDragKind, KitKeyCode, KitMods, KitTree, kitButtonFillStates, kitStatusColor,
    kitTheme,
} from "./navigation.cp";

// Helper converting a `@cap/motion` `Spring` preset to a `Style` `Transition` curve.
fn motionCurve(s: Spring): Transition {
    const dur = if (s.duration > 0.01) s.duration else 0.25;
    const stiffness: f32 = (6.2831855 / dur) * (6.2831855 / dur);
    const zeta: f32 = clamp01(1.0 - s.bounce);
    const damping: f32 = 2.0 * zeta * (6.2831855 / dur);
    return Transition{ .Curve = SpringSpec{ stiffness: stiffness, damping: damping, mass: 1.0 } };
}

// ============================================================================
// Widget 7: Button & IconButton (`button.blood`)
// ============================================================================

const DISABLED_OPACITY: f32 = 0.45;

/// Visual emphasis for a button.
pub enum ButtonKind: u8 { Primary = 0, Secondary = 1, Ghost = 2, Danger = 3 }

/// Height, padding, and glyph scale preset for a button or icon button.
pub enum ButtonSize: u8 {
    Sm = 0,
    Md = 1,
    Lg = 2,

    fn metrics(): ButtonMetrics {
        switch (_) {
            .Sm => return ButtonMetrics{
                font_pt: 11.5,
                pad: Insets.xy(8.0, 4.0),
                h: 26.0,
                icon_box: 14.0,
                icon_pt: 12.0,
            },
            .Md => return ButtonMetrics{
                font_pt: 13.0,
                pad: Insets.xy(12.0, 6.0),
                h: 32.0,
                icon_box: 16.0,
                icon_pt: 14.0,
            },
            .Lg => return ButtonMetrics{
                font_pt: 14.0,
                pad: Insets.xy(16.0, 9.0),
                h: 40.0,
                icon_box: 20.0,
                icon_pt: 16.0,
            },
        }
    }
}

pub struct ButtonMetrics {
    font_pt: f32 = 13.0,
    pad: Insets = Insets.xy(12.0, 6.0),
    h: f32 = 32.0,
    icon_box: f32 = 16.0,
    icon_pt: f32 = 14.0,
}

/// Configuration for `button`.
pub struct ButtonStyle {
    kind: ButtonKind = ButtonKind.Secondary,
    size: ButtonSize = ButtonSize.Md,
    radius: f32 = 6.0,
    disabled: bool = false,
    fill: bool = false,

    static fn primary(): ButtonStyle { return ButtonStyle{ kind: ButtonKind.Primary }; }
    static fn secondary(): ButtonStyle { return ButtonStyle{ kind: ButtonKind.Secondary }; }
    static fn ghost(): ButtonStyle { return ButtonStyle{ kind: ButtonKind.Ghost }; }
    static fn danger(): ButtonStyle { return ButtonStyle{ kind: ButtonKind.Danger }; }
    fn withSize(sz: ButtonSize): ButtonStyle { let s = _; s.size = sz; return s; }
    fn withRadius(r: f32): ButtonStyle { let s = _; s.radius = r; return s; }
    fn withDisabled(d: bool): ButtonStyle { let s = _; s.disabled = d; return s; }
    fn withFill(f: bool): ButtonStyle { let s = _; s.fill = f; return s; }
}

pub struct ButtonColors {
    bg: Color,
    fg: Color,
    border: Color,
    border_w: f32,
}

pub fn buttonColors(theme: ThemeKind, kind: ButtonKind): ButtonColors {
    const t = kitTheme(theme);
    switch (kind) {
        .Primary => return ButtonColors{
            bg: t.accent,
            fg: Color.fromRgb(0xffffff, 1.0),
            border: Color.clear(),
            border_w: 0.0,
        },
        .Secondary => return ButtonColors{
            bg: t.surface,
            fg: t.text,
            border: t.subtle.withAlpha(0.25),
            border_w: 1.0,
        },
        .Ghost => return ButtonColors{
            bg: Color.clear(),
            fg: t.text,
            border: Color.clear(),
            border_w: 0.0,
        },
        .Danger => {
            const c = kitStatusColor(theme, FeedbackTone.Danger);
            return ButtonColors{
                bg: Color.overSrgb(t.surface, c, 0.14),
                fg: c,
                border: c.withAlpha(0.35),
                border_w: 1.0,
            };
        },
    }
}

/// Emits a themed push button that sends `msg_id` when activated.
/// When `spec.disabled` is true, renders a non-interactive styled box marked `A11Y_DISABLED`
/// with no message route.
pub fn button(
    v: *KitTree,
    key_name: string,
    label: string,
    spec: ButtonStyle,
    theme: ThemeKind,
    msg_id: u64,
) {
    const colors = buttonColors(theme, spec.kind);
    const m = spec.size.metrics();
    const w: Sizing = if (spec.fill) Sizing.Fill else Sizing.Hug;
    const font = Font.aligned(m.font_pt, FACE_MEDIUM, TextAlign.Center);

    if (spec.disabled) {
        const st = v.style(Style{
            bg: colors.bg,
            border_w: colors.border_w,
            border: colors.border,
            radius: spec.radius,
            pad: m.pad,
            opacity: DISABLED_OPACITY,
        });
        * = v.beginRow(key_name, BoxSpec{ style: st, w: w, h: Sizing.fixed(m.h), align_mode: Align.Center });
        v.describe(A11Y_DISABLED, "");
        const label_st = v.style(Style{
            font: font,
            color: colors.fg,
        });
        * = v.textBox("label", label, w, Sizing.Hug, label_st);
        v.end();
        return;
    }

    const states = kitButtonFillStates(colors.bg, colors.fg);
    const id = v.scopeId().child(key_name);
    const st = v.style(Style{
        font: font,
        bg: colors.bg,
        hover_bg: states.hover_bg,
        pressed_bg: states.pressed_bg,
        color: colors.fg,
        border_w: colors.border_w,
        border: colors.border,
        radius: spec.radius,
        pad: m.pad,
        focus_for: id,
    });
    * = v.buttonBox(key_name, label, w, Sizing.fixed(m.h), st, msg_id);
}

/// Emits a square icon button (`26`, `32`, or `40` pt) whose `"action"` child owns the
/// hit target, focus ring, and accessible `label`, with a centered decorative symbol overlay.
pub fn iconButton(
    v: *KitTree,
    key_name: string,
    label: string,
    symbol: string,
    size: ButtonSize,
    kind: ButtonKind,
    theme: ThemeKind,
    msg_id: u64,
) {
    const colors = buttonColors(theme, kind);
    const states = kitButtonFillStates(colors.bg, colors.fg);
    const m = size.metrics();
    const side = m.h;
    const inset = (side - m.icon_box) * 0.5;

    * = v.beginStack(key_name, BoxSpec{ w: Sizing.fixed(side), h: Sizing.fixed(side) });
    const action_id = v.scopeId().child("action");
    const action_st = v.style(Style{
        bg: colors.bg,
        hover_bg: states.hover_bg,
        pressed_bg: states.pressed_bg,
        border_w: colors.border_w,
        border: colors.border,
        radius: 6.0,
        pad: Insets.zero(),
        focus_for: action_id,
    });
    * = v.buttonBox("action", "", Sizing.Fill, Sizing.Fill, action_st, msg_id);
    v.describeLabel(label);

    const overlay_st = v.style(Style{ pad: Insets.all(inset) });
    * = v.beginCol("overlay", BoxSpec{ style: overlay_st, h: Sizing.Fill });
    v.decorative();
    * = v.systemSymbol("icon", symbol, m.icon_box, m.icon_pt, FACE_MEDIUM, IconTint.color(colors.fg));
    v.end(); // overlay
    v.end(); // stack
}

// ============================================================================
// Widget 8: Checkbox (`checkbox.blood`)
// ============================================================================

pub const CHECKBOX_SIZE: f32 = 16.0;
pub const CHECKBOX_ROW_H: f32 = 28.0;
pub const CHECKBOX_GAP: f32 = 8.0;

pub enum CheckState: u8 {
    Unchecked = 0,
    Checked = 1,
    Indeterminate = 2,

    fn isChecked(): bool { return _ == CheckState.Checked; }
    fn isActive(): bool { return _ != CheckState.Unchecked; }
    fn isIndeterminate(): bool { return _ == CheckState.Indeterminate; }
    fn toggled(): CheckState {
        return if (_ == CheckState.Checked) CheckState.Unchecked else CheckState.Checked;
    }
}

/// Themed checkbox supporting unchecked, checked, and indeterminate states.
/// The 16x16 indicator is decorative; the `"action"` button owns label, hit target, and a11y state.
pub fn checkbox(
    v: *KitTree,
    key_name: string,
    label: string,
    state: CheckState,
    msg_id: u64,
    theme: ThemeKind,
) {
    const t = kitTheme(theme);
    const box_on = t.accent;
    const box_off = t.bg;
    const border = t.subtle.withAlpha(0.80);
    const mark = Color.fromRgb(0xffffff, 1.0);
    const active = state.isActive();
    const checked = state.isChecked();
    const mixed = state.isIndeterminate();

    * = v.beginStack(key_name, BoxSpec{ h: Sizing.fixed(CHECKBOX_ROW_H) });
    const action_id = v.scopeId().child("action");
    const action_st = v.style(Style{
        pad: Insets{ left: CHECKBOX_SIZE + CHECKBOX_GAP, top: 6.0, right: 8.0, bottom: 6.0 },
        bg: Color.clear(),
        color: t.text,
    });
    * = v.buttonBox("action", label, Sizing.Fill, Sizing.Fill, action_st, msg_id);
    v.describeSwitch(checked);
    if (mixed) v.describe(A11Y_NONE, "mixed");

    * = v.beginRow("overlay", BoxSpec{ h: Sizing.Fill, align_mode: Align.Center });
    v.decorative();
    const box_st = v.style(Style{
        radius: 4.0,
        corners: CornerShape.Rounded,
        border_w: if (active) 0.0 else 1.5,
        bg: if (active) box_on else box_off,
        border: if (active) null else border,
        focus_for: action_id,
    });
    * = v.beginStack("box", BoxSpec{ style: box_st, w: Sizing.fixed(CHECKBOX_SIZE), h: Sizing.fixed(CHECKBOX_SIZE) });
    const mark_st = v.style(Style{ opacity: if (checked) 1.0 else 0.0 });
    * = v.systemSymbolStyled("mark", "checkmark", CHECKBOX_SIZE, 11.0, 2, IconTint.color(mark), mark_st);

    const dash_row_st = v.style(Style{
        pad: Insets.xy(3.0, 0.0),
        opacity: if (mixed) 1.0 else 0.0,
    });
    * = v.beginRow("dash_row", BoxSpec{ style: dash_row_st, h: Sizing.Fill, align_mode: Align.Center });
    const dash_st = v.style(Style{ corners: CornerShape.Capsule, bg: mark });
    * = v.rect("dash", BoxSpec{ style: dash_st, w: Sizing.Fill, h: Sizing.fixed(2.0) });
    v.end(); // dash_row
    v.end(); // box
    v.end(); // overlay
    v.end(); // stack
}

// ============================================================================
// Widget 9: Radio Row & Radio Group (`radio.blood`)
// ============================================================================

pub const RADIO_SIZE: f32 = 16.0;
pub const RADIO_DOT: f32 = 8.0;
pub const RADIO_ROW_H: f32 = 28.0;
pub const RADIO_GAP: f32 = 8.0;
pub const RADIO_GROUP_GAP: f32 = 4.0;

/// Single radio option sharing one accessible hit target across its indicator ring and label.
pub fn radioRow(
    v: *KitTree,
    key_name: string,
    label: string,
    selected: bool,
    msg_id: u64,
    theme: ThemeKind,
) {
    const t = kitTheme(theme);
    const ring = t.subtle.withAlpha(0.80);
    const active = t.accent;
    const dot = Color.fromRgb(0xffffff, 1.0);
    const inset = (RADIO_SIZE - RADIO_DOT) * 0.5;

    * = v.beginStack(key_name, BoxSpec{ h: Sizing.fixed(RADIO_ROW_H) });
    const action_st = v.style(Style{
        pad: Insets{ left: RADIO_SIZE + RADIO_GAP, top: 6.0, right: 8.0, bottom: 6.0 },
        bg: Color.clear(),
        color: t.text,
    });
    * = v.buttonBox("action", label, Sizing.Fill, Sizing.Fill, action_st, msg_id);
    const owner = v.lastId();
    v.describe(if (selected) (A11Y_SELECTABLE | A11Y_SELECTED) else A11Y_SELECTABLE, "");

    * = v.beginRow("overlay", BoxSpec{ h: Sizing.Fill, align_mode: Align.Center });
    v.decorative();
    const ring_st = v.style(Style{
        corners: CornerShape.Circle,
        border_w: if (selected) 0.0 else 1.5,
        bg: if (selected) active else Color.clear(),
        border: if (selected) null else ring,
        pad: Insets.all(inset),
        focus_for: owner,
    });
    * = v.beginStack("ring", BoxSpec{ w: Sizing.fixed(RADIO_SIZE), h: Sizing.fixed(RADIO_SIZE), style: ring_st });
    const dot_st = v.style(Style{
        corners: CornerShape.Circle,
        bg: dot,
        opacity: if (selected) 1.0 else 0.0,
    });
    * = v.beginCol("dot", BoxSpec{ w: Sizing.fixed(RADIO_DOT), h: Sizing.fixed(RADIO_DOT), style: dot_st });
    v.end(); // dot
    v.end(); // ring
    v.end(); // overlay
    v.end(); // stack
}

/// Vertical radio group themed by `theme`. Empty `labels` is a no-op; indexed row keys
/// prevent collisions when options share label text.
pub fn radioGroup(
    v: *KitTree,
    key_name: string,
    labels: []const string,
    selected: u64,
    theme: ThemeKind,
    pick_base_msg: u64,
) {
    if (labels.len == 0) return;
    * = v.beginCol(key_name, BoxSpec{ gap: RADIO_GROUP_GAP, h: Sizing.Hug });
    let i: usize = 0;
    while (i < labels.len) : (i += 1) {
        const i64_u: u64 = i as u64;
        const is_selected = i64_u == selected;
        * = v.beginRowIx(i64_u, BoxSpec{ h: Sizing.fixed(RADIO_ROW_H) });
        radioRow(v, "option", labels[i], is_selected, pick_base_msg + i64_u, theme);
        v.end();
    }
    v.end();
}

// ============================================================================
// Widget 10 & 11: Segments, SegmentsOf (Choice), & TextField Chrome (`controls.blood`, `segments_choice.blood`)
// ============================================================================

/// Discrete typed choice descriptor mirroring Blood `ui.Choice` for `segmentsOf`.
pub struct ChoiceSet {
    labels: []const string,

    static fn fromLabels(labels: []const string): ChoiceSet {
        return ChoiceSet{ labels: labels };
    }

    fn count(): u64 { return _.labels.len as u64; }
    fn isValid(index: u64): bool { return index < (_.labels.len as u64); }
    fn label(index: u64): string {
        if (index >= (_.labels.len as u64)) return "";
        return _.labels[index as usize];
    }
    fn indexOf(name: string): u64? {
        let i: usize = 0;
        while (i < _.labels.len) : (i += 1) {
            if (std.mem.eql(u8, _.labels[i], name)) return i as u64;
        }
        return null;
    }
}

fn segmentItem(v: *KitTree, lbl: string, width: f32, selected: bool, theme: ThemeKind, msg_id: u64) {
    const t = kitTheme(theme);
    const id = v.scopeId().child(lbl);
    const item_st = v.style(Style{
        font: Font.aligned(12.0, 0, TextAlign.Center),
        focus_for: id,
        radius: 7.0,
        bg: Color.clear(),
        color: if (selected) t.text else t.muted,
    });
    * = v.buttonBox(lbl, lbl, Sizing.fixed(width), Sizing.Fill, item_st, msg_id);
    v.describe(if (selected) (A11Y_SELECTABLE | A11Y_SELECTED) else A11Y_SELECTABLE, "");
}

/// Shared shell for `segments` and `segmentsOf`: one selection plate moves behind the actions
/// using `@cap/motion`'s `SNAP.enter` curve.
fn segmentsShellBegin(
    v: *KitTree,
    key_name: string,
    count: u64,
    choice: u64,
    width: f32,
    theme: ThemeKind,
): f32 {
    if (count == 0 || !isFiniteF32(width) || width <= 4.0) return 0.0;
    const t = kitTheme(theme);
    const w: f32 = (width - 4.0) / (count as f32);
    const st = v.style(Style{ radius: 9.0, pad: Insets.xy(2.0, 2.0), bg: t.bg });
    * = v.beginStack(key_name, BoxSpec{ style: st, w: Sizing.fixed(width), h: Sizing.fixed(30.0) });

    * = v.beginRow("rail", BoxSpec.fill());
    v.decorative();
    if (choice < count) {
        * = v.spacer("left", Sizing.fixed((choice as f32) * w), Sizing.Fill);
        const choice_st = v.style(Style{
            radius: 7.0,
            transition: motionCurve(SNAP.enter),
            bg: t.border,
        });
        * = v.rect("choice", BoxSpec{ style: choice_st, w: Sizing.fixed(w), h: Sizing.Fill });
    }
    v.end(); // rail

    * = v.beginRow("items", BoxSpec.fill());
    return w;
}

fn segmentsShellEnd(v: *KitTree) {
    v.end(); // items
    v.end(); // stack
}

/// Segmented picker with sliding indicator plate (`SNAP.enter` curve).
/// Empty `labels`, non-finite widths, and `width <= 4.0` are ignored.
pub fn segments(
    v: *KitTree,
    key_name: string,
    labels: []const string,
    choice: u64,
    width: f32,
    theme: ThemeKind,
    pick_base_msg: u64,
) {
    const item_w = segmentsShellBegin(v, key_name, labels.len as u64, choice, width, theme);
    if (!(item_w > 0.0)) return;
    let i: usize = 0;
    while (i < labels.len) : (i += 1) {
        const i64_u: u64 = i as u64;
        segmentItem(v, labels[i], item_w, i64_u == choice, theme, pick_base_msg + i64_u);
    }
    segmentsShellEnd(v);
}

/// Segmented control backed by a `ChoiceSet` descriptor without allocating a temporary label list.
pub fn segmentsOf(
    v: *KitTree,
    key_name: string,
    choices: ChoiceSet,
    selected_ix: u64,
    width: f32,
    theme: ThemeKind,
    pick_base_msg: u64,
) {
    const n = choices.count();
    const item_w = segmentsShellBegin(v, key_name, n, selected_ix, width, theme);
    if (!(item_w > 0.0)) return;
    let i: u64 = 0;
    while (i < n) : (i += 1) {
        segmentItem(v, choices.label(i), item_w, i == selected_ix, theme, pick_base_msg + i);
    }
    segmentsShellEnd(v);
}

/// Declares a single-line text field with standard kit chrome, reading text from `@cap/ui/src/field` `TextField`.
pub fn field(
    v: *KitTree,
    key_name: string,
    label: string,
    tf: *const TextField,
    theme: ThemeKind,
    msg_id: u64,
) {
    const t = kitTheme(theme);
    const id = v.scopeId().child(key_name);
    const st = v.style(Style{
        pad: Insets.xy(10.0, 6.0),
        radius: 6.0,
        focus_for: id,
        bg: t.bg,
        color: t.text,
        border_w: 1.0,
        border: t.border,
    });
    const display = tf.text();
    * = v.fieldNode(key_name, label, display, st, msg_id);
}

// ============================================================================
// Widget 12: Horizontal Range Slider (`slider.blood`)
// ============================================================================

pub const SLIDER_DEFAULT_WIDTH: f32 = 180.0;
pub const SLIDER_HEIGHT: f32 = 24.0;
pub const SLIDER_TRACK_H: f32 = 4.0;
pub const SLIDER_THUMB_SIZE: f32 = 16.0;
const SLIDER_DISABLED_OPACITY: f32 = 0.45;
const SLIDER_DEFAULT_STEP_FRAC: f64 = 0.01;
pub const SLIDER_PAGE_STEPS: i64 = 10;

/// Range, stepping, width, and enabled configuration for `slider` and its pure helpers.
pub struct SliderSpec {
    min: f32 = 0.0,
    max: f32 = 1.0,
    step: f32 = 0.0,
    width: f32 = 180.0,
    disabled: bool = false,

    fn eql(other: SliderSpec): bool {
        return _.min == other.min && _.max == other.max && _.step == other.step
            && _.width == other.width && _.disabled == other.disabled;
    }
}

fn sliderNormZero(value: f32): f32 {
    return if (value == 0.0) 0.0 else value;
}

struct SliderBounds { lo: f32, hi: f32 }

fn sliderBounds(spec: SliderSpec): SliderBounds {
    const min_ok = isFiniteF32(spec.min);
    const max_ok = isFiniteF32(spec.max);
    if (!min_ok && !max_ok) return SliderBounds{ lo: 0.0, hi: 0.0 };
    if (!min_ok) {
        const b = sliderNormZero(spec.max);
        return SliderBounds{ lo: b, hi: b };
    }
    if (!max_ok) {
        const b = sliderNormZero(spec.min);
        return SliderBounds{ lo: b, hi: b };
    }
    const lo = sliderNormZero(spec.min);
    if (spec.max <= spec.min) return SliderBounds{ lo: lo, hi: lo };
    return SliderBounds{ lo: lo, hi: sliderNormZero(spec.max) };
}

fn sliderWidth(width: f32): f32 {
    if (!isFiniteF32(width) || width <= 0.0) return SLIDER_DEFAULT_WIDTH;
    return maxF32(nonnegF32(width), SLIDER_THUMB_SIZE);
}

/// Clamps `value` into the finite range of `spec`.
pub fn sliderClamp(value: f32, spec: SliderSpec): f32 {
    const b = sliderBounds(spec);
    if (!isFiniteF32(value)) {
        return if (value > 0.0) b.hi else b.lo;
    }
    if (value <= b.lo) return b.lo;
    if (value >= b.hi) return b.hi;
    return sliderNormZero(value);
}

/// Clamps `value` into `spec` and snaps to the nearest multiple of `spec.step` from `spec.min`.
pub fn sliderSnap(value: f32, spec: SliderSpec): f32 {
    const clamped = sliderClamp(value, spec);
    const b = sliderBounds(spec);
    if (b.hi <= b.lo) return b.lo;
    if (!isFiniteF32(spec.step) || !(spec.step > 0.0)) return clamped;
    const lo64: f64 = b.lo as f64;
    const step64: f64 = spec.step as f64;
    const ticks: f64 = @round(((clamped as f64) - lo64) / step64);
    const snapped: f64 = lo64 + ticks * step64;
    if (std.math.isNan(snapped) || std.math.isInf(snapped)) return clamped;
    return sliderClamp(@floatCast(snapped), spec);
}

/// Maps `value` into `[0.0, 1.0]` across `spec`'s range.
pub fn sliderRatio(value: f32, spec: SliderSpec): f32 {
    const b = sliderBounds(spec);
    const span: f64 = (b.hi as f64) - (b.lo as f64);
    if (!(span > 0.0) || std.math.isNan(span) || std.math.isInf(span)) return 0.0;
    const clamped = sliderClamp(value, spec);
    const ratio: f32 = @floatCast(((clamped as f64) - (b.lo as f64)) / span);
    return clamp01(ratio);
}

/// Maps a normalized `ratio` in `[0.0, 1.0]` back into `spec`'s range, clamping and snapping.
pub fn sliderFromRatio(ratio: f32, spec: SliderSpec): f32 {
    const b = sliderBounds(spec);
    if (b.hi <= b.lo) return b.lo;
    const r = clamp01(ratio);
    const raw: f32 = @floatCast((b.lo as f64) + ((b.hi as f64) - (b.lo as f64)) * (r as f64));
    return sliderSnap(raw, spec);
}

/// Advances `value` by `delta` steps (using `spec.step`, or 1% of span when `spec.step <= 0`).
pub fn sliderStepBy(value: f32, delta: i64, spec: SliderSpec): f32 {
    const b = sliderBounds(spec);
    const lo64: f64 = b.lo as f64;
    const hi64: f64 = b.hi as f64;
    const span: f64 = hi64 - lo64;
    if (!(span > 0.0) || std.math.isNan(span) || std.math.isInf(span)) return b.lo;
    const base = sliderClamp(value, spec);
    if (delta == 0) return sliderSnap(base, spec);
    const inc: f64 = if (isFiniteF32(spec.step) && spec.step > 0.0) (spec.step as f64) else span * SLIDER_DEFAULT_STEP_FRAC;
    const shifted: f64 = (base as f64) + (delta as f64) * inc;
    let bounded: f64 = shifted;
    if (std.math.isNan(shifted) || std.math.isInf(shifted)) {
        bounded = if (delta > 0) hi64 else lo64;
    } else if (shifted <= lo64) {
        bounded = lo64;
    } else if (shifted >= hi64) {
        bounded = hi64;
    }
    return sliderSnap(@floatCast(bounded), spec);
}

/// Computes the new slider value for a pointer drag event `ev` (respecting RTL and `Cancel`).
pub fn sliderDragValue(ev: KitDragEvent, current: f32, spec: SliderSpec, rtl: bool): f32? {
    if (ev.kind == KitDragKind.Cancel) return null;
    const span = ev.rect.w - SLIDER_THUMB_SIZE;
    const r: f32 = if (span > 0.0) (ev.x - ev.rect.x - SLIDER_THUMB_SIZE * 0.5) / span else 0.0;
    const next = sliderFromRatio(if (rtl) 1.0 - r else r, spec);
    if (next == current) return null;
    return next;
}

/// Spring-smoothed presentation ratio for a slider thumb, backed by `@cap/motion` `SWIFT`.
pub struct SliderMotion {
    ratio_val: Value,

    static fn init(value: f32, spec: SliderSpec): SliderMotion {
        return SliderMotion{ ratio_val: rest(sliderRatio(value, spec)) };
    }

    fn setTarget(*_, value: f32, spec: SliderSpec, reduced: bool) {
        const target = sliderRatio(value, spec);
        if (reduced) {
            _.ratio_val = rest(target);
        } else {
            retarget(*_.ratio_val, target);
        }
    }

    fn advance(*_, dt: f32): bool {
        return springAdvance(*_.ratio_val, SWIFT.enter, nonnegF32(dt), 0.001);
    }

    fn currentRatio(): f32 { return clamp01(_.ratio_val.x); }
    fn isMoving(): bool { return moving(_.ratio_val); }
}

/// Message slot offsets bound by `slider`:
/// `+0`: increment (+1), `+1`: decrement (-1), `+2`: page up (+10), `+3`: page down (-10),
/// `+4`: home (min), `+5`: end (max).
pub const SLIDER_MSG_INC: u64 = 0;
pub const SLIDER_MSG_DEC: u64 = 1;
pub const SLIDER_MSG_PAGE_INC: u64 = 2;
pub const SLIDER_MSG_PAGE_DEC: u64 = 3;
pub const SLIDER_MSG_MIN: u64 = 4;
pub const SLIDER_MSG_MAX: u64 = 5;

/// Renders a themed horizontal slider with a track, active fill, and circular thumb.
pub fn slider(
    v: *KitTree,
    key_name: string,
    label: string,
    value: f32,
    spec: SliderSpec,
    theme: ThemeKind,
    base_msg_id: u64,
) {
    const t = kitTheme(theme);
    const width = sliderWidth(spec.width);
    const ratio = sliderRatio(value, spec);
    const travel = width - SLIDER_THUMB_SIZE;
    const thumb_x = travel * ratio;
    const fill_w: f32 = if (ratio > 0.0) thumb_x + SLIDER_THUMB_SIZE * 0.5 else 0.0;
    const pct: u64 = (@round(ratio * 100.0)) as u64;
    const track_color = t.subtle.withAlpha(0.32);
    const fill_color = t.accent;
    const thumb_bg = if (theme == ThemeKind.Dark) t.text else t.bg;
    const thumb_border = t.subtle.withAlpha(0.40);

    const root_st = v.style(Style{ opacity: if (spec.disabled) SLIDER_DISABLED_OPACITY else 1.0 });
    * = v.beginStack(key_name, BoxSpec{ w: Sizing.fixed(width), h: Sizing.fixed(SLIDER_HEIGHT), style: root_st });
    const action_st = v.style(Style{ bg: Color.clear(), pad: Insets.zero() });
    let focus_owner: Id = NO_KEY;

    if (spec.disabled) {
        * = v.beginCol("action", BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, style: action_st });
        v.describeLabel(label);
        v.describeU64(A11Y_DISABLED, pct);
        v.end();
    } else {
        focus_owner = v.scopeId().child("action");
        * = v.buttonBox("action", "", Sizing.Fill, Sizing.Fill, action_st, base_msg_id + SLIDER_MSG_INC);
        v.describeLabel(label);
        v.describeU64(A11Y_NONE, pct);
        const rtl = v.isRtl();
        v.onSliderDrag(spec.min, spec.max, spec.step, base_msg_id);
        v.onKey(if (rtl) KitKeyCode.Right else KitKeyCode.Left, KitMods.none(), base_msg_id + SLIDER_MSG_DEC);
        v.onKey(KitKeyCode.Down, KitMods.none(), base_msg_id + SLIDER_MSG_DEC);
        v.onKey(if (rtl) KitKeyCode.Left else KitKeyCode.Right, KitMods.none(), base_msg_id + SLIDER_MSG_INC);
        v.onKey(KitKeyCode.Up, KitMods.none(), base_msg_id + SLIDER_MSG_INC);
        v.onKey(KitKeyCode.PageDown, KitMods.none(), base_msg_id + SLIDER_MSG_PAGE_DEC);
        v.onKey(KitKeyCode.PageUp, KitMods.none(), base_msg_id + SLIDER_MSG_PAGE_INC);
        v.onKey(KitKeyCode.Home, KitMods.none(), base_msg_id + SLIDER_MSG_MIN);
        v.onKey(KitKeyCode.End, KitMods.none(), base_msg_id + SLIDER_MSG_MAX);
    }

    * = v.beginStack("visual", BoxSpec.fill());
    v.decorative();
    * = v.beginRow("track_row", BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, align_mode: Align.Center });
    const track_st = v.style(Style{
        corners: CornerShape.Capsule,
        bg: track_color,
        clip_children: true,
    });
    * = v.beginRow("track", BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(SLIDER_TRACK_H), style: track_st });
    const fill_st = v.style(Style{
        corners: CornerShape.Capsule,
        bg: fill_color,
        opacity: if (ratio > 0.0) 1.0 else 0.0,
    });
    * = v.beginCol("fill", BoxSpec{ w: Sizing.fixed(fill_w), h: Sizing.Fill, style: fill_st });
    v.end(); // fill
    v.end(); // track
    v.end(); // track_row

    const thumb_row_st = v.style(Style{
        pad: Insets{ left: thumb_x, top: 0.0, right: travel - thumb_x, bottom: 0.0 },
    });
    * = v.beginRow("thumb_row", BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, align_mode: Align.Center, style: thumb_row_st });
    const thumb_st = v.style(Style{
        corners: CornerShape.Circle,
        bg: thumb_bg,
        border_w: 1.0,
        border: thumb_border,
        shadow_blur: 2.0,
        shadow_dy: 0.5,
        shadow_alpha: 0.24,
        focus_for: focus_owner,
    });
    * = v.beginCol("thumb", BoxSpec{ w: Sizing.fixed(SLIDER_THUMB_SIZE), h: Sizing.fixed(SLIDER_THUMB_SIZE), style: thumb_st });
    v.end(); // thumb
    v.end(); // thumb_row
    v.end(); // visual
    v.end(); // root stack
}

// ============================================================================
// Widget 13: Switch (`switch.blood` — backed by `@cap/motion` closed-form springs)
// ============================================================================

pub struct SwitchSize {
    w: f32 = 44.0,
    h: f32 = 20.0,
    thumb_w: f32 = 26.0,

    fn track(right: f32, cy: f32): Rect {
        return Rect.init(right - _.w, cy - _.h * 0.5, _.w, _.h);
    }

    /// Concentric ends. Stretch consumes travel, never the two-point inset.
    fn thumb(position: f32, stretch: f32): Rect {
        const available = _.w - 4.0;
        const w = minF32(available, _.thumb_w + nonnegF32(stretch));
        return Rect.init(2.0 + clamp01(position) * (available - w), 2.0, w, _.h - 4.0);
    }
}

pub const REGULAR_SWITCH: SwitchSize = SwitchSize{ w: 44.0, h: 20.0, thumb_w: 26.0 };
pub const COMPACT_SWITCH: SwitchSize = SwitchSize{ w: 36.0, h: 22.0, thumb_w: 18.0 };

pub struct SwitchPose {
    x: f32 = 0.0,
    v: f32 = 0.0,

    static fn restPose(checked: bool): SwitchPose {
        return SwitchPose{ x: if (checked) 1.0 else 0.0, v: 0.0 };
    }

    /// Sample the same closed-form `@cap/motion` spring response as the Slab thumb.
    fn step(*_, checked: bool, dt: f32): bool {
        const goal: f32 = if (checked) 1.0 else 0.0;
        if (_.x == goal && _.v == 0.0) return false;
        const curve = segment(SNAP.enter, _.x, _.v, goal);
        const next = pose(curve, nonnegF32(dt));
        const dx = if (next.x >= goal) next.x - goal else goal - next.x;
        const dv = if (next.v >= 0.0) next.v else -next.v;
        const is_moving = dx >= 0.001 || dv >= 0.02;
        _.x = if (is_moving) next.x else goal;
        _.v = if (is_moving) next.v else 0.0;
        return is_moving;
    }
}

/// Frame clock for direct-mode switch animations.
pub struct SwitchClock {
    previous_ns: u64 = 0,
    now_ns: u64 = 0,

    fn advance(*_, now_ns: u64, snap: bool) {
        _.previous_ns = if (snap) 0 else _.now_ns;
        _.now_ns = now_ns;
    }
}

/// Per-setting track that snaps on first visibility after a hidden gap and springs across continuous frames.
pub struct SwitchTrack {
    pose: SwitchPose = SwitchPose{},
    seen: u64 = 0,

    fn drive(*_, checked: bool, clock: SwitchClock): bool {
        const previous_ns = clock.previous_ns;
        const now_ns = clock.now_ns;
        const was_visible = _.seen != 0 && _.seen == previous_ns && now_ns >= previous_ns;
        _.seen = now_ns;
        if (!was_visible) {
            _.pose = SwitchPose.restPose(checked);
            return false;
        }
        const elapsed = now_ns - previous_ns;
        const dt: f32 = if (elapsed > 50_000_000 && _.pose.v == 0.0)
            (1.0 / 120.0)
        else
            minF32((elapsed as f32) / 1_000_000_000.0, 0.05);
        return _.pose.step(checked, dt);
    }
}

fn switchSized(
    v: *KitTree,
    key_name: string,
    label: string,
    checked: bool,
    msg_id: u64,
    theme: ThemeKind,
    size: SwitchSize,
) {
    const t = kitTheme(theme);
    const on_color = t.accent;
    const off_color = t.subtle.withAlpha(0.40);
    const thumb_color = t.text;

    * = v.beginStack(key_name, BoxSpec{ h: Sizing.fixed(42.0) });
    const owner = v.scopeId().child("action");
    const action_st = v.style(Style{
        pad: Insets{ left: 16.0, top: 12.0, right: size.w + 32.0, bottom: 12.0 },
        bg: Color.clear(),
        color: t.text,
    });
    * = v.buttonBox("action", label, Sizing.Fill, Sizing.Fill, action_st, msg_id);
    v.describeSwitch(checked);

    const overlay_st = v.style(Style{
        pad: Insets{ left: 0.0, top: 0.0, right: 16.0, bottom: 0.0 },
    });
    * = v.beginRow("overlay", BoxSpec{ h: Sizing.Fill, align_mode: Align.Center, style: overlay_st });
    v.decorative();
    * = v.spacer("lead", Sizing.Fill, Sizing.Fill);

    const response = motionCurve(SNAP.enter);
    const track_st = v.style(Style{ corners: CornerShape.Capsule, bg: off_color, focus_for: owner });
    * = v.beginStack("track", BoxSpec{ w: Sizing.fixed(size.w), h: Sizing.fixed(size.h), style: track_st });

    const accent_st = v.style(Style{
        corners: CornerShape.Capsule,
        bg: on_color,
        opacity: if (checked) 1.0 else 0.0,
        transition: response,
    });
    * = v.beginCol("accent", BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, style: accent_st });
    v.end(); // accent

    const knob = size.thumb(if (checked) 1.0 else 0.0, 0.0);
    const rail_st = v.style(Style{
        pad: Insets{ left: knob.x, top: knob.y, right: size.w - knob.w - knob.x, bottom: knob.y },
    });
    * = v.beginCol("rail", BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, style: rail_st });
    const thumb_st = v.style(Style{
        corners: CornerShape.Capsule,
        bg: thumb_color,
        transition: response,
        shadow_blur: 2.0,
        shadow_dy: 0.5,
        shadow_alpha: 0.24,
    });
    * = v.beginCol("thumb", BoxSpec{ w: Sizing.fixed(knob.w), h: Sizing.fixed(knob.h), style: thumb_st });
    v.end(); // thumb
    v.end(); // rail
    v.end(); // track
    v.end(); // overlay
    v.end(); // stack
}

/// Toggle switch with `REGULAR_SWITCH` track geometry (named `switchControl` as `switch` is a keyword).
pub fn switchControl(v: *KitTree, key_name: string, label: string, checked: bool, msg_id: u64, theme: ThemeKind) {
    switchSized(v, key_name, label, checked, msg_id, theme, REGULAR_SWITCH);
}

/// Toggle switch with `COMPACT_SWITCH` track geometry.
pub fn switchCompact(v: *KitTree, key_name: string, label: string, checked: bool, msg_id: u64, theme: ThemeKind) {
    switchSized(v, key_name, label, checked, msg_id, theme, COMPACT_SWITCH);
}
