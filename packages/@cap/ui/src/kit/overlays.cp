// Origin: Ported from _ref/blood/pkg/ui/kit/{dialog,drawer,menu,popover,tooltip}.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Overlay widgets & headless FSMs: Dialog, Drawer, Popover, TooltipWith (hover delay/cooldown FSM),
// and MenuWith (structured entries + keyboard navigation & typeahead FSM).

import std from "std";
import {
    Color, CornerRadii, CornerShape, FACE_MEDIUM, FACE_REGULAR, FACE_SEMIBOLD, ThemeKind,
    isFiniteF32, nonnegF32,
} from "../gpu/abi.cp";
import {
    Align, BoxSpec, Font, Insets, Sizing, Style, StyleId,
} from "../style.cp";
import {
    A11Y_DISABLED, A11Y_EXPANDED, A11Y_NONE, A11Y_SELECTABLE, A11Y_SELECTED, FeedbackTone,
    KitKeyCode, KitMods, KitTree, dividerH, kitButtonFillStates, kitStatusColor, kitTheme,
    sectionHeading,
} from "./navigation.cp";
import { kbd } from "./feedback.cp";

// ============================================================================
// Widget 21: Modal Dialog (`dialog.blood`)
// ============================================================================

pub const DIALOG_WIDTH: f32 = 420.0;
pub const DIALOG_RADIUS: f32 = 8.0;

pub fn modalScrimStyle(v: *KitTree, base: Color, theme: ThemeKind): StyleId {
    const alpha: f32 = if (theme == ThemeKind.Dark) 0.56 else 0.36;
    return v.style(Style{
        overlay: true,
        blocks_input: true,
        bg: base.withAlpha(alpha),
    });
}

pub fn overlayBackdrop(v: *KitTree, on_click_msg: u64?) {
    const backdrop_st = v.style(Style{ bg: Color.clear(), pad: Insets.zero() });
    * = v.rect("backdrop", BoxSpec{ style: backdrop_st, w: Sizing.Fill, h: Sizing.Fill });
    if (msg := on_click_msg) {
        v.onClick(msg);
    }
    v.decorative();
}

pub fn dialogPanelHeader(v: *KitTree, title: string, text_color: Color, on_escape_msg: u64?) {
    v.describeDialog();
    if (msg := on_escape_msg) {
        v.keyGlobal(KitKeyCode.Escape, KitMods.none(), msg);
    }
    if (title.len > 0) {
        const title_st = v.style(Style{
            font: Font.sized(16.0, FACE_SEMIBOLD),
            color: text_color,
        });
        * = v.text("title", title, title_st);
    }
}

/// Opens a centered modal overlay dialog themed by `theme` when `open` is true.
/// Returns `false` (emitting 0 nodes) when `!open`; when returning `true`, caller emits body
/// children inside `key/center/middle/panel` and finishes with `dialogEnd(v)`.
pub fn dialogBegin(
    v: *KitTree,
    key_name: string,
    open: bool,
    title: string,
    theme: ThemeKind,
    on_close_msg: u64,
): bool {
    if (!open) return false;
    const t = kitTheme(theme);
    const surface = t.surface;
    const border = t.subtle.withAlpha(0.35);
    const stack_st = modalScrimStyle(v, Color.srgb(0, 0, 0, 1.0), theme);

    * = v.beginStack(key_name, BoxSpec{ style: stack_st, w: Sizing.Fill, h: Sizing.Fill });
    overlayBackdrop(v, on_close_msg);
    * = v.beginCol("center", BoxSpec.fill());
    * = v.spacer("top", Sizing.fixed(0.0), Sizing.Fill);
    * = v.beginRow("middle", BoxSpec{ h: Sizing.Hug });
    * = v.spacer("left", Sizing.Fill, Sizing.fixed(0.0));

    const panel_st = v.style(Style{
        overlay: true,
        blocks_input: true,
        bg: surface,
        border_w: 1.0,
        border: border,
        radius: DIALOG_RADIUS,
        pad: Insets.all(20.0),
    });
    * = v.beginCol("panel", BoxSpec{ style: panel_st, w: Sizing.fixed(DIALOG_WIDTH), h: Sizing.Hug, gap: 14.0 });
    dialogPanelHeader(v, title, t.text, on_close_msg);
    return true;
}

/// Closes a modal dialog opened by `dialogBegin` (only call when `dialogBegin` returned `true`).
pub fn dialogEnd(v: *KitTree) {
    v.end(); // panel
    * = v.spacer("right", Sizing.Fill, Sizing.fixed(0.0));
    v.end(); // middle
    * = v.spacer("bottom", Sizing.fixed(0.0), Sizing.Fill);
    v.end(); // center
    v.end(); // stack
}

// ============================================================================
// Widget 22: Edge-Anchored Modal Drawer (`drawer.blood`)
// ============================================================================

pub const DRAWER_DEFAULT_SIZE: f32 = 360.0;
pub const DRAWER_RADIUS: f32 = 10.0;

/// Viewport edge to which a `drawer` sheet is anchored.
pub enum DrawerEdge: u8 { Left = 0, Right = 1, Top = 2, Bottom = 3 }

/// Placement, thickness, and dismissal policy for `drawerBegin`/`drawerEnd`.
pub struct DrawerSpec {
    edge: DrawerEdge = DrawerEdge.Right,
    size: f32 = 360.0,
    dismiss_on_scrim: bool = true,
    dismiss_on_escape: bool = true,

    fn eql(other: DrawerSpec): bool {
        return _.edge == other.edge && _.size == other.size
            && _.dismiss_on_scrim == other.dismiss_on_scrim
            && _.dismiss_on_escape == other.dismiss_on_escape;
    }
}

pub fn drawerSize(size: f32): f32 {
    if (!isFiniteF32(size) || size <= 0.0) return DRAWER_DEFAULT_SIZE;
    return nonnegF32(size);
}

pub fn drawerRadii(edge: DrawerEdge): CornerRadii {
    const r = DRAWER_RADIUS;
    switch (edge) {
        .Left => return CornerRadii.init(0.0, r, r, 0.0),
        .Right => return CornerRadii.init(r, 0.0, 0.0, r),
        .Top => return CornerRadii.init(0.0, 0.0, r, r),
        .Bottom => return CornerRadii.init(r, r, 0.0, 0.0),
    }
}

fn openDrawerPanel(
    v: *KitTree,
    title: string,
    w: Sizing,
    h: Sizing,
    edge: DrawerEdge,
    theme: ThemeKind,
    on_escape_msg: u64?,
) {
    const t = kitTheme(theme);
    const border = t.subtle.withAlpha(0.35);
    const panel_st = v.style(Style{
        overlay: true,
        blocks_input: true,
        bg: t.surface,
        border_w: 1.0,
        border: border,
        radii: drawerRadii(edge),
        pad: Insets.all(20.0),
        shadow_blur: 16.0,
        shadow_alpha: 0.24,
    });
    * = v.beginCol("panel", BoxSpec{ style: panel_st, w: w, h: h, gap: 14.0 });
    dialogPanelHeader(v, title, t.text, on_escape_msg);
}

/// Opens an edge-anchored overlay sheet at `key/anchor/panel` with `A11Y_DIALOG`.
/// Returns `false` (emitting 0 nodes) when `!open`; when returning `true`, caller emits body
/// children and finishes with `drawerEnd(v, spec.edge)`.
pub fn drawerBegin(
    v: *KitTree,
    key_name: string,
    open: bool,
    title: string,
    theme: ThemeKind,
    spec: DrawerSpec,
    on_close_msg: u64,
): bool {
    if (!open) return false;
    const t = kitTheme(theme);
    const scrim_base = if (theme == ThemeKind.Dark) t.bg else t.text;
    const sheet_size = drawerSize(spec.size);
    const stack_st = modalScrimStyle(v, scrim_base, theme);

    * = v.beginStack(key_name, BoxSpec{ style: stack_st, w: Sizing.Fill, h: Sizing.Fill });
    const scrim_msg: u64? = if (spec.dismiss_on_scrim) on_close_msg else null;
    overlayBackdrop(v, scrim_msg);
    const esc_msg: u64? = if (spec.dismiss_on_escape) on_close_msg else null;

    switch (spec.edge) {
        .Left => {
            * = v.beginRow("anchor", BoxSpec.fill());
            openDrawerPanel(v, title, Sizing.fixed(sheet_size), Sizing.Fill, DrawerEdge.Left, theme, esc_msg);
        },
        .Right => {
            * = v.beginRow("anchor", BoxSpec.fill());
            * = v.spacer("spacer", Sizing.Fill, Sizing.fixed(0.0));
            openDrawerPanel(v, title, Sizing.fixed(sheet_size), Sizing.Fill, DrawerEdge.Right, theme, esc_msg);
        },
        .Top => {
            * = v.beginCol("anchor", BoxSpec.fill());
            openDrawerPanel(v, title, Sizing.Fill, Sizing.fixed(sheet_size), DrawerEdge.Top, theme, esc_msg);
        },
        .Bottom => {
            * = v.beginCol("anchor", BoxSpec.fill());
            * = v.spacer("spacer", Sizing.fixed(0.0), Sizing.Fill);
            openDrawerPanel(v, title, Sizing.Fill, Sizing.fixed(sheet_size), DrawerEdge.Bottom, theme, esc_msg);
        },
    }
    return true;
}

/// Closes a drawer sheet opened by `drawerBegin` (only call when `drawerBegin` returned `true`).
pub fn drawerEnd(v: *KitTree, edge: DrawerEdge) {
    v.end(); // panel
    switch (edge) {
        .Left => { * = v.spacer("spacer", Sizing.Fill, Sizing.fixed(0.0)); },
        .Top => { * = v.spacer("spacer", Sizing.fixed(0.0), Sizing.Fill); },
        else => {},
    }
    v.end(); // anchor
    v.end(); // stack
}

// ============================================================================
// Widget 23: Positioned Overlay Popover (`popover.blood`)
// ============================================================================

const POPOVER_MARGIN: f32 = 8.0;
const POPOVER_GAP: f32 = 8.0;
const POPOVER_SHADOW_BLUR: f32 = 14.0;
const POPOVER_SHADOW_DY: f32 = 6.0;
const POPOVER_SHADOW_ALPHA: f32 = 0.24;
const POPOVER_BORDER_ALPHA: f32 = 0.35;
const POPOVER_SCRIM_DARK_ALPHA: f32 = 0.22;
const POPOVER_SCRIM_LIGHT_ALPHA: f32 = 0.12;

/// Cross-axis alignment of a `popover` (and `menuWith`) panel along its chosen side.
pub enum PopoverAlign: u8 { Start = 0, Center = 1, End = 2 }

/// Edge preference for overlay placement in `popover`, `tooltipWith`, and `menuWith`.
pub enum PopoverSide: u8 { Top = 0, Bottom = 1, Left = 2, Right = 3 }

/// Presentation and dismissal configuration for `popoverBegin`/`popoverEnd`.
pub struct PopoverConfig {
    width: f32 = 280.0,
    max_height: f32 = 360.0,
    radius: f32 = 8.0,
    pad: f32 = 12.0,
    side: PopoverSide = PopoverSide.Bottom,
    align_mode: PopoverAlign = PopoverAlign.Start,
    dismiss_on_outside: bool = true,
    dismiss_on_escape: bool = true,

    fn eql(other: PopoverConfig): bool {
        return _.width == other.width && _.max_height == other.max_height
            && _.radius == other.radius && _.pad == other.pad
            && _.side == other.side && _.align_mode == other.align_mode
            && _.dismiss_on_outside == other.dismiss_on_outside
            && _.dismiss_on_escape == other.dismiss_on_escape;
    }
}

/// Controlled open/closed state for a `popover`.
pub struct PopoverState {
    open: bool = false,

    static fn init(): PopoverState { return PopoverState{ open: false }; }
    fn setOpen(*_, open: bool) { _.open = open; }
    fn toggle(*_) { _.open = !_.open; }
    fn close(*_) { _.open = false; }
    fn eql(other: PopoverState): bool { return _.open == other.open; }
}

pub fn popoverState(): PopoverState { return PopoverState.init(); }
pub fn popoverOpen(s: *PopoverState) { s.setOpen(true); }
pub fn popoverClose(s: *PopoverState) { s.close(); }
pub fn popoverToggle(s: *PopoverState) { s.toggle(); }

struct PopoverSpacers { top: bool, bottom: bool, left: bool, right: bool }

fn popoverSpacers(side: PopoverSide, align_mode: PopoverAlign): PopoverSpacers {
    const lead = align_mode == PopoverAlign.Center || align_mode == PopoverAlign.End;
    const trail = align_mode == PopoverAlign.Start || align_mode == PopoverAlign.Center;
    switch (side) {
        .Top => return PopoverSpacers{ top: false, bottom: true, left: lead, right: trail },
        .Bottom => return PopoverSpacers{ top: true, bottom: false, left: lead, right: trail },
        .Left => return PopoverSpacers{ top: lead, bottom: trail, left: false, right: true },
        .Right => return PopoverSpacers{ top: lead, bottom: trail, left: true, right: false },
    }
}

/// Opens a themed overlay popover panel at `key/frame/middle/panel` when `open` is true.
/// Returns `false` (emitting 0 nodes) when `!open`; when `true`, caller emits body children
/// and calls `popoverEnd(v, config)`.
pub fn popoverBegin(
    v: *KitTree,
    key_name: string,
    open: bool,
    theme: ThemeKind,
    config: PopoverConfig,
    on_close_msg: u64,
): bool {
    if (!open) return false;
    const t = kitTheme(theme);
    const border = t.subtle.withAlpha(POPOVER_BORDER_ALPHA);
    const radius = nonnegF32(config.radius);
    const pad = nonnegF32(config.pad);
    const w_pt = nonnegF32(config.width);
    const max_h_pt = nonnegF32(config.max_height);
    const panel_w: Sizing = if (w_pt > 0.0) Sizing.fixed(w_pt) else Sizing.Hug;
    const has_max_h = max_h_pt > 0.0;
    const sp = popoverSpacers(config.side, config.align_mode);

    const scrim_alpha: f32 = if (theme == ThemeKind.Dark) POPOVER_SCRIM_DARK_ALPHA else POPOVER_SCRIM_LIGHT_ALPHA;
    const scrim_bg: Color? = if (config.dismiss_on_outside) kitTheme(ThemeKind.Dark).bg.withAlpha(scrim_alpha) else null;

    const stack_st = v.style(Style{
        overlay: true,
        blocks_input: config.dismiss_on_outside,
        bg: scrim_bg,
    });
    * = v.beginStack(key_name, BoxSpec{ style: stack_st, w: Sizing.Fill, h: Sizing.Fill });
    if (config.dismiss_on_escape) {
        v.keyGlobal(KitKeyCode.Escape, KitMods.none(), on_close_msg);
    }
    if (config.dismiss_on_outside) {
        overlayBackdrop(v, on_close_msg);
    }
    const frame_st = v.style(Style{ pad: Insets.all(POPOVER_MARGIN) });
    * = v.beginCol("frame", BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, style: frame_st });
    if (sp.top) {
        * = v.spacer("top", Sizing.fixed(0.0), Sizing.Fill);
    }
    * = v.beginRow("middle", BoxSpec{ w: Sizing.Fill, h: Sizing.Hug });
    if (sp.left) {
        * = v.spacer("left", Sizing.Fill, Sizing.fixed(0.0));
    }
    const panel_st = v.style(Style{
        overlay: true,
        blocks_input: true,
        bg: t.surface,
        border_w: 1.0,
        border: border,
        radius: radius,
        corners: if (radius > 0.0) CornerShape.Rounded else CornerShape.Sharp,
        pad: Insets.all(pad),
        shadow_blur: POPOVER_SHADOW_BLUR,
        shadow_dy: POPOVER_SHADOW_DY,
        shadow_alpha: POPOVER_SHADOW_ALPHA,
        clip_children: has_max_h,
    });
    * = v.beginCol("panel", BoxSpec{
        style: panel_st,
        w: panel_w,
        h: Sizing.Hug,
        max_h: max_h_pt,
        gap: POPOVER_GAP,
    });
    v.describe(A11Y_EXPANDED, "popover");
    return true;
}

/// Closes a popover opened by `popoverBegin` (only call when `popoverBegin` returned `true`).
pub fn popoverEnd(v: *KitTree, config: PopoverConfig) {
    const sp = popoverSpacers(config.side, config.align_mode);
    v.end(); // panel
    if (sp.right) {
        * = v.spacer("right", Sizing.Fill, Sizing.fixed(0.0));
    }
    v.end(); // middle
    if (sp.bottom) {
        * = v.spacer("bottom", Sizing.fixed(0.0), Sizing.Fill);
    }
    v.end(); // frame
    v.end(); // stack
}

// ============================================================================
// Widget 24: Tooltip Delay/Cooldown FSM & High-Contrast Overlay (`tooltip.blood`)
// ============================================================================

/// Default hover delay before a cold tooltip opens, in milliseconds.
pub const DEFAULT_TOOLTIP_OPEN_DELAY_MS: u32 = 450;
/// Default warm cooldown window after leaving a visible tooltip, in milliseconds.
pub const DEFAULT_TOOLTIP_COOLDOWN_MS: u32 = 300;
/// Default maximum width for `tooltipWith`, in points.
pub const DEFAULT_TOOLTIP_MAX_WIDTH: f32 = 240.0;

const TOOLTIP_RADIUS: f32 = 5.0;
const TOOLTIP_BORDER_ALPHA: f32 = 0.50;
const TOOLTIP_SHADOW_BLUR: f32 = 8.0;
const TOOLTIP_SHADOW_DY: f32 = 2.0;
const TOOLTIP_SHADOW_ALPHA: f32 = 0.22;
const TOOLTIP_ENTER_DY: f32 = 2.0;
const TOOLTIP_FONT_PT: f32 = 11.0;

pub enum TooltipPhase: u8 { Hidden = 0, HoverDelay = 1, Visible = 2, Cooldown = 3 }

/// Configuration for `TooltipState` timing and `tooltipWith` presentation.
pub struct TooltipConfig {
    open_delay_ms: u32 = DEFAULT_TOOLTIP_OPEN_DELAY_MS,
    cooldown_ms: u32 = DEFAULT_TOOLTIP_COOLDOWN_MS,
    max_width: f32 = DEFAULT_TOOLTIP_MAX_WIDTH,
    side: PopoverSide = PopoverSide.Top,

    fn eql(other: TooltipConfig): bool {
        return _.open_delay_ms == other.open_delay_ms && _.cooldown_ms == other.cooldown_ms
            && _.max_width == other.max_width && _.side == other.side;
    }
}

/// Pure headless hover delay and warm cooldown state machine for a tooltip.
pub struct TooltipState {
    phase: TooltipPhase = TooltipPhase.Hidden,
    elapsed_ms: u32 = 0,

    static fn init(): TooltipState { return TooltipState{}; }
    fn isVisible(): bool { return _.phase == TooltipPhase.Visible; }
    fn isHidden(): bool { return _.phase == TooltipPhase.Hidden; }
    fn isDelaying(): bool { return _.phase == TooltipPhase.HoverDelay; }
    fn isCoolingDown(): bool { return _.phase == TooltipPhase.Cooldown; }

    /// Begins showing the tooltip on pointer enter/focus. Shows immediately during warm cooldown or when delay == 0.
    fn onEnter(*_, config: TooltipConfig) {
        switch (_.phase) {
            .Hidden => {
                if (config.open_delay_ms == 0) {
                    _.phase = TooltipPhase.Visible;
                    _.elapsed_ms = 0;
                } else {
                    _.phase = TooltipPhase.HoverDelay;
                    _.elapsed_ms = 0;
                }
            },
            .Cooldown => {
                _.phase = TooltipPhase.Visible;
                _.elapsed_ms = 0;
            },
            else => {},
        }
    }

    /// Handles pointer leave/blur: cancels `HoverDelay` to `Hidden`, moves `Visible` into `Cooldown` (or `Hidden`).
    fn onLeave(*_, config: TooltipConfig) {
        switch (_.phase) {
            .Visible => {
                if (config.cooldown_ms == 0) {
                    _.phase = TooltipPhase.Hidden;
                    _.elapsed_ms = 0;
                } else {
                    _.phase = TooltipPhase.Cooldown;
                    _.elapsed_ms = 0;
                }
            },
            .HoverDelay => {
                _.phase = TooltipPhase.Hidden;
                _.elapsed_ms = 0;
            },
            else => {},
        }
    }

    /// Immediately cancels the tooltip to `Hidden` on pointer down without entering cooldown.
    fn onPointerDown(*_) {
        _.phase = TooltipPhase.Hidden;
        _.elapsed_ms = 0;
    }

    fn reset(*_) {
        _.phase = TooltipPhase.Hidden;
        _.elapsed_ms = 0;
    }

    /// Advances pending `HoverDelay` or `Cooldown` timers by `dt_ms` using saturating arithmetic.
    /// Returns `true` when transitioning between phases (`HoverDelay -> Visible` or `Cooldown -> Hidden`).
    fn tick(*_, dt_ms: u32, config: TooltipConfig): bool {
        switch (_.phase) {
            .HoverDelay => {
                const next = _.elapsed_ms +| dt_ms;
                if (next >= config.open_delay_ms) {
                    _.phase = TooltipPhase.Visible;
                    _.elapsed_ms = 0;
                    return true;
                }
                _.elapsed_ms = next;
                return false;
            },
            .Cooldown => {
                const next = _.elapsed_ms +| dt_ms;
                if (next >= config.cooldown_ms) {
                    _.phase = TooltipPhase.Hidden;
                    _.elapsed_ms = 0;
                    return true;
                }
                _.elapsed_ms = next;
                return false;
            },
            else => return false,
        }
    }
}

/// Renders a non-interactive, high-contrast overlay tooltip when `visible` is true and `text` is non-empty.
pub fn tooltipWith(
    v: *KitTree,
    key_name: string,
    visible: bool,
    text: string,
    theme: ThemeKind,
    config: TooltipConfig,
) {
    if (!visible || text.len == 0) return;
    const t = kitTheme(theme);
    const max_w = nonnegF32(config.max_width);
    const enter_dy: f32 = switch (config.side) {
        .Top => TOOLTIP_ENTER_DY,
        .Bottom => -TOOLTIP_ENTER_DY,
        else => 0.0,
    };
    const tip_st = v.style(Style{
        overlay: true,
        blocks_input: false,
        bg: t.text,
        border_w: 1.0,
        border: t.border.withAlpha(TOOLTIP_BORDER_ALPHA),
        radius: TOOLTIP_RADIUS,
        pad: Insets.xy(8.0, 4.0),
        shadow_blur: TOOLTIP_SHADOW_BLUR,
        shadow_dy: TOOLTIP_SHADOW_DY,
        shadow_alpha: TOOLTIP_SHADOW_ALPHA,
        enter_dy: enter_dy,
    });
    * = v.beginRow(key_name, BoxSpec{ w: Sizing.Hug, h: Sizing.Hug, max_w: max_w, style: tip_st });
    v.describe(A11Y_NONE, text);
    const label_st = v.style(Style{
        font: Font.sized(TOOLTIP_FONT_PT, FACE_MEDIUM),
        color: t.bg,
    });
    * = v.text("label", text, label_st);
    v.decorative();
    v.end();
}

// ============================================================================
// Widget 25: Structured Overlay Menu & Keyboard/Typeahead FSM (`menu.blood`)
// ============================================================================

const MENU_ROW_H: f32 = 28.0;
const MENU_PAD: f32 = 4.0;
const MENU_GAP: f32 = 2.0;
const MENU_DISABLED_OPACITY: f32 = 0.45;
const MENU_DESTRUCTIVE_BG_ALPHA: f32 = 0.14;
const MENU_SHORTCUT_RIGHT_PAD: f32 = 64.0;
const MENU_MAX_SCAN_U32: usize = 4294967295;
const MENU_FONT_PT: f32 = 13.0;

pub enum MenuEntryKind: u8 { Action = 0, Separator = 1, SectionHeader = 2 }

/// One entry in a structured menu rendered by `menuWith`.
pub struct MenuEntry {
    kind: MenuEntryKind = MenuEntryKind.Action,
    id: string = "",
    label: string = "",
    shortcut: string = "",
    disabled: bool = false,
    destructive: bool = false,

    static fn action(id: string, label: string): MenuEntry {
        return MenuEntry{ kind: MenuEntryKind.Action, id: id, label: label };
    }
    static fn actionWithShortcut(id: string, label: string, shortcut: string): MenuEntry {
        return MenuEntry{ kind: MenuEntryKind.Action, id: id, label: label, shortcut: shortcut };
    }
    static fn actionDisabled(id: string, label: string): MenuEntry {
        return MenuEntry{ kind: MenuEntryKind.Action, id: id, label: label, disabled: true };
    }
    static fn actionDestructive(id: string, label: string, shortcut: string): MenuEntry {
        return MenuEntry{ kind: MenuEntryKind.Action, id: id, label: label, shortcut: shortcut, destructive: true };
    }
    static fn separator(): MenuEntry {
        return MenuEntry{ kind: MenuEntryKind.Separator };
    }
    static fn sectionHeader(label: string): MenuEntry {
        return MenuEntry{ kind: MenuEntryKind.SectionHeader, label: label };
    }

    fn isSelectable(): bool {
        return _.kind == MenuEntryKind.Action && !_.disabled;
    }
}

/// Presentation and dismissal configuration for `menuWith`.
pub struct MenuConfig {
    width: f32 = 220.0,
    max_height: f32 = 320.0,
    radius: f32 = 6.0,
    side: PopoverSide = PopoverSide.Bottom,
    align_mode: PopoverAlign = PopoverAlign.Start,
    dismiss_on_outside: bool = false,
    dismiss_on_escape: bool = true,
}

fn asciiLower(c: u8): u8 {
    return if (c >= 'A' && c <= 'Z') c + 32 else c;
}

fn startsWithIgnoreAsciiCase(text: string, prefix: string): bool {
    if (text.len < prefix.len) return false;
    let k: usize = 0;
    while (k < prefix.len) : (k += 1) {
        if (asciiLower(text[k]) != asciiLower(prefix[k])) return false;
    }
    return true;
}

fn entryMatchesQuery(entry: MenuEntry, query: string): bool {
    return entry.isSelectable() && startsWithIgnoreAsciiCase(entry.label, query);
}

fn menuScanLen(entries: []const MenuEntry): usize {
    return if (entries.len > MENU_MAX_SCAN_U32) MENU_MAX_SCAN_U32 else entries.len;
}

/// Pure headless keyboard-navigation & typeahead state machine for `menuWith`.
pub struct MenuState {
    open: bool = false,
    highlighted: u32? = null,

    static fn init(): MenuState { return MenuState{ open: false, highlighted: null }; }

    fn setOpen(*_, open: bool) {
        _.open = open;
        if (!open) _.highlighted = null;
    }

    fn close(*_) {
        _.open = false;
        _.highlighted = null;
    }

    fn reset(*_) { _.close(); }

    fn clamp(*_, entries: []const MenuEntry) {
        const n = menuScanLen(entries);
        if (ix := _.highlighted) {
            const i: usize = ix as usize;
            if (i >= n || !entries[i].isSelectable()) {
                _.highlighted = null;
            }
        }
    }

    fn stepScan(*_, entries: []const MenuEntry, start_from: u32?, forward: bool): bool {
        const n = menuScanLen(entries);
        if (n == 0) {
            _.highlighted = null;
            return false;
        }
        const edge: usize = if (forward) 0 else n - 1;
        let start: usize = edge;
        if (ix := start_from) {
            const cur: usize = ix as usize;
            if (cur < n) {
                start = if (forward) (cur + 1) % n else (cur + n - 1) % n;
            }
        }
        let step: usize = 0;
        while (step < n) : (step += 1) {
            const i: usize = if (forward) (start + step) % n else (start + n - step) % n;
            if (entries[i].isSelectable()) {
                _.highlighted = i as u32;
                return true;
            }
        }
        _.highlighted = null;
        return false;
    }

    fn moveFirst(*_, entries: []const MenuEntry): bool { return _.stepScan(entries, null, true); }
    fn moveLast(*_, entries: []const MenuEntry): bool { return _.stepScan(entries, null, false); }
    fn moveNext(*_, entries: []const MenuEntry): bool { return _.stepScan(entries, _.highlighted, true); }
    fn movePrev(*_, entries: []const MenuEntry): bool { return _.stepScan(entries, _.highlighted, false); }

    /// Returns the highlighted index only when open and pointing to an in-bounds selectable action.
    fn selectHighlighted(entries: []const MenuEntry): u32? {
        if (!_.open) return null;
        const ix = _.highlighted orelse return null;
        const i: usize = ix as usize;
        const n = menuScanLen(entries);
        if (i < n && entries[i].isSelectable()) return ix;
        return null;
    }

    /// Highlights the first selectable entry whose label starts with `query` (ASCII case-insensitive).
    /// Single-byte queries cycle after current highlight; multi-byte queries start at current highlight.
    fn typeahead(*_, entries: []const MenuEntry, query: string): bool {
        const n = menuScanLen(entries);
        if (n == 0 || query.len == 0) return false;
        const cycle = query.len == 1;
        let start: usize = 0;
        if (ix := _.highlighted) {
            const cur: usize = ix as usize;
            if (cur < n) {
                start = if (cycle) (cur + 1) % n else cur;
            }
        }
        let step: usize = 0;
        while (step < n) : (step += 1) {
            const i = (start + step) % n;
            if (entryMatchesQuery(entries[i], query)) {
                _.highlighted = i as u32;
                return true;
            }
        }
        return false;
    }
}

/// Renders a structured overlay menu using `popoverBegin`/`popoverEnd`.
/// Enabled rows live at `key/frame/middle/panel/<index>/box/item` and dispatch `on_select_base_msg + index`.
pub fn menuWith(
    v: *KitTree,
    key_name: string,
    state: MenuState,
    entries: []const MenuEntry,
    theme: ThemeKind,
    config: MenuConfig,
    on_close_msg: u64,
    on_select_base_msg: u64,
) {
    const n = menuScanLen(entries);
    if (!state.open || n == 0) return;
    const t = kitTheme(theme);
    const danger = kitStatusColor(theme, FeedbackTone.Danger);
    const item_radius = nonnegF32(nonnegF32(config.radius) - 2.0);
    const pop_cfg = PopoverConfig{
        width: config.width,
        max_height: config.max_height,
        radius: config.radius,
        pad: MENU_PAD,
        side: config.side,
        align_mode: config.align_mode,
        dismiss_on_outside: config.dismiss_on_outside,
        dismiss_on_escape: config.dismiss_on_escape,
    };

    if (!popoverBegin(v, key_name, true, theme, pop_cfg, on_close_msg)) return;

    let i: usize = 0;
    while (i < n) : (i += 1) {
        const entry = entries[i];
        const i64_u: u64 = i as u64;
        switch (entry.kind) {
            .Separator => {
                const sep_st = v.style(Style{ pad: Insets.xy(4.0, 3.0) });
                * = v.beginColIx(i64_u, BoxSpec{ h: Sizing.Hug, style: sep_st });
                dividerH(v, "sep", theme);
                v.end();
            },
            .SectionHeader => {
                const hdr_st = v.style(Style{
                    pad: Insets{ left: 8.0, top: 6.0, right: 8.0, bottom: 2.0 },
                });
                * = v.beginRowIx(i64_u, BoxSpec{ h: Sizing.Hug, style: hdr_st });
                sectionHeading(v, "heading", entry.label, theme);
                v.end();
            },
            .Action => {
                let is_hl = false;
                if (!entry.disabled) {
                    if (h := state.highlighted) {
                        is_hl = (h as usize) == i;
                    }
                }
                const fg = if (entry.destructive) danger else if (entry.disabled) t.muted else t.text;
                const bg = if (is_hl)
                    (if (entry.destructive) danger.withAlpha(MENU_DESTRUCTIVE_BG_ALPHA) else t.border)
                else
                    Color.clear();
                const face: u8 = if (is_hl) FACE_MEDIUM else FACE_REGULAR;
                const has_shortcut = entry.shortcut.len > 0;
                const right_pad: f32 = if (has_shortcut) MENU_SHORTCUT_RIGHT_PAD else 8.0;

                if (entry.disabled) {
                    const row_st = v.style(Style{
                        pad: Insets{ left: 8.0, top: 5.0, right: right_pad, bottom: 5.0 },
                        radius: item_radius,
                        bg: Color.clear(),
                        opacity: MENU_DISABLED_OPACITY,
                    });
                    * = v.beginRowIx(i64_u, BoxSpec{
                        h: Sizing.fixed(MENU_ROW_H),
                        gap: MENU_GAP,
                        align_mode: Align.Center,
                        style: row_st,
                    });
                    v.describe(A11Y_DISABLED, "");
                    const lbl_st = v.style(Style{
                        font: Font.sized(MENU_FONT_PT, FACE_REGULAR),
                        color: fg,
                    });
                    * = v.text("label", entry.label, lbl_st);
                    v.end();
                } else {
                    * = v.beginRowIx(i64_u, BoxSpec{ h: Sizing.fixed(MENU_ROW_H) });
                    * = v.beginStack("box", BoxSpec.fill());
                    const id = v.scopeId().child("item");
                    const states = kitButtonFillStates(bg, fg);
                    const item_st = v.style(Style{
                        font: Font.sized(MENU_FONT_PT, face),
                        pad: Insets{ left: 8.0, top: 5.0, right: right_pad, bottom: 5.0 },
                        radius: item_radius,
                        bg: bg,
                        hover_bg: states.hover_bg,
                        pressed_bg: states.pressed_bg,
                        color: fg,
                        focus_for: id,
                    });
                    * = v.buttonBox("item", entry.label, Sizing.Fill, Sizing.Fill, item_st, on_select_base_msg + i64_u);
                    const flags: u8 = if (is_hl) (A11Y_SELECTABLE | A11Y_SELECTED) else A11Y_SELECTABLE;
                    v.describe(flags, entry.shortcut);
                    if (has_shortcut) {
                        const orn_st = v.style(Style{
                            pad: Insets{ left: 0.0, top: 0.0, right: 8.0, bottom: 0.0 },
                        });
                        * = v.beginRow("ornament", BoxSpec{ h: Sizing.Fill, align_mode: Align.Center, style: orn_st });
                        v.decorative();
                        * = v.spacer("lead", Sizing.Fill, Sizing.Fill);
                        kbd(v, "shortcut", entry.shortcut, theme);
                        v.end(); // ornament
                    }
                    v.end(); // box
                    v.end(); // row_ix
                }
            },
        }
    }

    popoverEnd(v, pop_cfg);
}
