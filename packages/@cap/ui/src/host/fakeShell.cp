// Origin: Ported from _ref/blood/pkg/ui/host/abi.blood and _ref/blood/pkg/ui/inspect/tape.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified cross-platform host ABI descriptors (`Capabilities`, `SurfaceMode`, `PointerCursor`,
// `HostImeCursor`, `PixelSize`, `ShaderReloadStatus`, `DisplayMetrics`, `A11yNode`), headless
// deterministic `FakeShell`, layout engine (`ViewLaid`), and `HeadlessScene<Msg>` runner.

import std from "std";
import { ManagedVec, OwnedBytes, OwnedStr, RaiiColError } from "cap:col";
import {
    ClipRect, Color, FrameBuffers, GlassKnobs, HostEvent, Id, NO_CLIP, NO_KEY, NO_NODE,
    PixelOrder, Rect, ThemeKind, clipTo, finiteRect, isFiniteF32, isNoClip, maxF32, minF32,
    nonnegF32,
} from "../gpu/abi.cp";
import {
    Align, Font, GlyphMetrics, GridTrack, Insets, Justify, Size, Sizing, Style,
} from "../style.cp";
import {
    CanvasRec, EncodeDecl, EncodeShown, FOCUS, HOVER, NodeKind, PRESS, buttonTextRectIn,
    editorTextRectIn, innerClipBox, insetRect, isGlassStyle, resolveCornerRadii,
} from "../gpu/index.cp";
import { encodeGpu, ensureFrameBuffersFor } from "../gpu/encode.cp";
import { KeyIn, KeyKind, Mods } from "../text/editCore.cp";
import {
    Button, ControlRegistry, DragEvent, DragKind, DragRequest, FocusCandidate, Input, InputEvent,
    InputFlag, InputKind, InputMask, InputRequest, KeyRouteKind, SceneInputKind, resolveKeyChord,
    stepFocusOrder,
} from "../view/events.cp";
import {
    DISABLED, ViewDecl, ViewMarkQuery, declNodeOverlay, findRightClickSlot, hasNodeMark,
    isDraggableNode, isInputHandlerNode, isViewMultilineField, nodeInputMask, viewFieldFlags,
} from "../view/node.cp";
import { View } from "../view/builder.cp";
import { OutlineText } from "./outlineText.cp";

// --- Unified Cross-Platform Window Host ABI Constants & Types (`host/abi.blood`) ---

pub const QUIT_APP: u32 = 1;
pub const EV_REOPEN: u32 = 19;

pub const HAPTIC_ALIGNMENT: u32 = 0;
pub const HAPTIC_LEVEL_CHANGE: u32 = 1;
pub const HAPTIC_GENERIC: u32 = 2;

const WINDOW_KIND_STANDARD: u64 = 0;
const WINDOW_KIND_FLOATING_PANEL: u64 = 1;
const WINDOW_KIND_OVERLAY_HUD: u64 = 2;

pub const WINDOW_START_HIDDEN: u64 = 128;
pub const WINDOW_HEADLESS_DAEMON: u64 = 256;
pub const WINDOW_NO_KEY: u64 = 512;
pub const WINDOW_IGNORES_MOUSE: u64 = 1024;
pub const WINDOW_ACTIVATING: u64 = 2048;
pub const WINDOW_UNIFIED_TOOLBAR: u64 = 4096;
pub const WINDOW_SCALE_1X: u64 = 8192;
pub const WINDOW_LIGHT: u64 = 16384;
pub const WINDOW_TABBED: u64 = 32768;
pub const MAX_WINDOWS: u64 = 16;

pub const PRESENT_OFFSCREEN: u64 = 8;
pub const PRESENT_SYNC_TX: u64 = 16;
pub const OVERLAY_HIT_CAP: u64 = 16384;

pub const SHADER_RELOAD_IDLE: u32 = 0;
pub const SHADER_RELOAD_BUSY: u32 = 1;
pub const SHADER_RELOAD_OK: u32 = 2;
pub const SHADER_RELOAD_ERROR: u32 = 3;

pub const UI_SCALE_MIN_MILLI: u64 = 750;
pub const UI_SCALE_MAX_MILLI: u64 = 1600;

pub const CAP_TRIS: u64 = 1;
pub const CAP_ICONS: u64 = 2;
pub const CAP_GLASS: u64 = 4;
pub const CAP_HAPTICS: u64 = 8;
pub const CAP_HOTKEYS: u64 = 16;
pub const CAP_EXTERNAL_TEX: u64 = 32;
pub const CAP_SHADER_RELOAD: u64 = 64;
pub const CAP_UI_SCALE: u64 = 128;
pub const CAP_PANEL_ORIGIN: u64 = 256;
pub const CAP_LAYER_OVERLAY: u64 = 512;
pub const CAP_SCREEN_SHARE_PRIV: u64 = 1024;
pub const CAP_DOCK_ICON: u64 = 2048;
pub const CAP_HIDE_TO_APP: u64 = 4096;
pub const CAP_A11Y: u64 = 8192;
pub const CAP_IME: u64 = 16384;
pub const CAP_QUAD_FROST: u64 = 262144;
pub const CAP_MAC_ALL: u64 = 0x47FFF;

pub enum PanelFocus: u8 { NonActivating = 0, Activating = 1, NoKey = 2 }
pub enum BackingScale: u8 { Retina2x = 0, Scale1x = 1 }

pub struct StandardSurfaceSpec {
    start_hidden: bool = false,
    unified_toolbar: bool = false,
    tabbed: bool = false,
    min_w_pt: f32 = 0.0,
    min_h_pt: f32 = 0.0,
}

pub struct FloatingPanelSpec {
    start_hidden: bool = false,
    focus: PanelFocus = PanelFocus.NonActivating,
    ignores_mouse: bool = false,
    min_w_pt: f32 = 0.0,
    min_h_pt: f32 = 0.0,
}

pub struct OverlayHudSpec {
    start_hidden: bool = false,
    ignores_mouse: bool = false,
}

pub struct HeadlessSurfaceSpec {
    scale: BackingScale = BackingScale.Retina2x,
    min_w_pt: f32 = 0.0,
    min_h_pt: f32 = 0.0,
}

pub enum SurfaceMode {
    Standard: StandardSurfaceSpec,
    FloatingPanel: FloatingPanelSpec,
    OverlayHud: OverlayHudSpec,
    Headless: HeadlessSurfaceSpec,

    static fn standard(): SurfaceMode { return SurfaceMode{ .Standard = StandardSurfaceSpec{} }; }
    static fn headless(scale: BackingScale): SurfaceMode { return SurfaceMode{ .Headless = HeadlessSurfaceSpec{ scale: scale } }; }

    fn openBits(): u64 {
        switch (_) {
            .Standard s => {
                return WINDOW_KIND_STANDARD
                    | (if (s.start_hidden) WINDOW_START_HIDDEN else 0)
                    | (if (s.unified_toolbar) WINDOW_UNIFIED_TOOLBAR else 0)
                    | (if (s.tabbed) WINDOW_TABBED else 0);
            },
            .FloatingPanel p => {
                const focus_bit: u64 = switch (p.focus) {
                    .NonActivating => 0,
                    .Activating => WINDOW_ACTIVATING,
                    .NoKey => WINDOW_NO_KEY,
                };
                return WINDOW_KIND_FLOATING_PANEL
                    | focus_bit
                    | (if (p.start_hidden) WINDOW_START_HIDDEN else 0)
                    | (if (p.ignores_mouse) WINDOW_IGNORES_MOUSE else 0);
            },
            .OverlayHud o => {
                return WINDOW_KIND_OVERLAY_HUD
                    | WINDOW_NO_KEY
                    | (if (o.start_hidden) WINDOW_START_HIDDEN else 0)
                    | (if (o.ignores_mouse) WINDOW_IGNORES_MOUSE else 0);
            },
            .Headless h => {
                const scale_bit: u64 = if (h.scale == BackingScale.Scale1x) WINDOW_SCALE_1X else 0;
                return WINDOW_KIND_STANDARD | WINDOW_HEADLESS_DAEMON | scale_bit;
            },
        }
    }

    fn startsHidden(): bool {
        switch (_) {
            .Standard s => return s.start_hidden,
            .FloatingPanel p => return p.start_hidden,
            .OverlayHud o => return o.start_hidden,
            .Headless => return false,
        }
    }

    fn minSizePt(): Size {
        switch (_) {
            .Standard s => return Size{ w: s.min_w_pt, h: s.min_h_pt },
            .FloatingPanel p => return Size{ w: p.min_w_pt, h: p.min_h_pt },
            .OverlayHud => return Size{ w: 0.0, h: 0.0 },
            .Headless h => return Size{ w: h.min_w_pt, h: h.min_h_pt },
        }
    }
}

pub enum WindowLevel: u8 {
    Normal = 0,
    Floating = 1,
    Status = 2,
    PopUp = 3,
    ScreenSaver = 4,

    fn bits(): u64 { return (@intFromEnum(_)) as u64; }
}

pub enum PointerCursor: u32 {
    Default = 0,
    Pointer = 1,
    Text = 2,
    ResizeEW = 3,
    ResizeNS = 4,

    fn raw(): u32 { return (@intFromEnum(_)) as u32; }

    static fn fromRaw(raw_val: u32): PointerCursor? {
        if (raw_val == 0) return PointerCursor.Default;
        if (raw_val == 1) return PointerCursor.Pointer;
        if (raw_val == 2) return PointerCursor.Text;
        if (raw_val == 3) return PointerCursor.ResizeEW;
        if (raw_val == 4) return PointerCursor.ResizeNS;
        return null;
    }
}

pub fn pixelOrderRaw(order: PixelOrder): u64 {
    return if (order == PixelOrder.Bgra8) 1 else 0;
}

/// 8 bytes, align 8, zero padding (`UI_CAP_*`).
pub @c struct Capabilities {
    bits: u64 = 0,

    static fn none(): Capabilities { return Capabilities{ bits: 0 }; }
    static fn fromBits(raw_bits: u64): Capabilities { return Capabilities{ bits: raw_bits }; }
    static fn macAll(): Capabilities { return Capabilities{ bits: CAP_MAC_ALL }; }
    fn has(bit: u64): bool { return (_.bits & bit) == bit && bit != 0; }
    fn isEmpty(): bool { return _.bits == 0; }
    fn eql(other: Capabilities): bool { return _.bits == other.bits; }
}

/// Committed IME cursor snapshot (`UiImeCursor` in `ui_host_abi.h`): 32 bytes, align 4.
pub @c struct HostImeCursor {
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = 0.0,
    h: f32 = 0.0,
    sel_start: u32 = 0,
    sel_end: u32 = 0,
    active: u32 = 0,
    pad: u32 = 0,

    static fn inactive(): HostImeCursor { return HostImeCursor{}; }
    static fn at(rect: Rect, sel_start: u32, sel_end: u32): HostImeCursor {
        const s = if (sel_start <= sel_end) sel_start else sel_end;
        const e = if (sel_start <= sel_end) sel_end else sel_start;
        return HostImeCursor{ x: rect.x, y: rect.y, w: rect.w, h: rect.h, sel_start: s, sel_end: e, active: 1, pad: 0 };
    }
}

pub struct PixelSize {
    w: u32 = 0,
    h: u32 = 0,

    static fn unpack(packed_val: u64): PixelSize {
        return PixelSize{
            w: (packed_val >> 32) as u32,
            h: (packed_val & 0xFFFF_FFFF) as u32,
        };
    }

    fn isEmpty(): bool { return _.w == 0 || _.h == 0; }
    fn byteLen(): u64 { return (_.w as u64) * (_.h as u64) * 4; }
    fn eql(other: PixelSize): bool { return _.w == other.w && _.h == other.h; }
}

pub struct ShaderReloadStatus {
    gen: u32 = 0,
    state: u32 = 0,
    elapsed_ms: u32 = 0,
    msg_len: u32 = 0,

    static fn unpack(packed_val: u64): ShaderReloadStatus {
        return ShaderReloadStatus{
            gen: (packed_val & 0xFFFF_FFFF) as u32,
            state: ((packed_val >> 32) & 0xF) as u32,
            elapsed_ms: ((packed_val >> 36) & 0xFFFF) as u32,
            msg_len: ((packed_val >> 52) & 0xFFF) as u32,
        };
    }
}

/// Screen/display geometry snapshot (`UiDisplayMetrics` in `ui_host_abi.h`): 48 bytes, align 4.
pub @c struct DisplayMetrics {
    frame_x: f32 = 0.0,
    frame_y: f32 = 0.0,
    frame_w: f32 = 0.0,
    frame_h: f32 = 0.0,
    vis_x: f32 = 0.0,
    vis_y: f32 = 0.0,
    vis_w: f32 = 0.0,
    vis_h: f32 = 0.0,
    scale: f32 = 1.0,
    refresh_hz: f32 = 60.0,
    display_id: u32 = 0,
    flags: u32 = 0,
}

/// Accessibility tree node record (`UiA11yNode` in `ui_host_abi.h`): 48 bytes, align 8.
pub @c struct A11yNode {
    id: u64 = 0,
    parent_id: u64 = 0,
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = 0.0,
    h: f32 = 0.0,
    label_off: u32 = 0,
    label_len: u32 = 0,
    role: u16 = 0,
    flags: u16 = 0,
    pad: u32 = 0,
}

/// Incremental accessibility update pushed to a shell backend on frame completion.
pub struct A11yUpdate {
    nodes: ManagedVec<A11yNode>,
    removed: ManagedVec<u64>,
    text: OwnedBytes,
    focus_id: u64 = 0,
    focus_changed: bool = false,

    static fn init(alloc: std.mem.Allocator): A11yUpdate {
        return A11yUpdate{
            nodes: ManagedVec<A11yNode>.init(alloc),
            removed: ManagedVec<u64>.init(alloc),
            text: OwnedBytes.init(alloc),
        };
    }

    fn size(): u64 { return (_.nodes.len as u64) + (_.removed.len as u64) + (if (_.focus_changed) 1 else 0); }

    fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.removed.clearRetainingCapacity();
        _.text.clearRetainingCapacity();
        _.focus_changed = false;
    }

    fn deinit(*_) { _.nodes.deinit(); _.removed.deinit(); _.text.deinit(); }
    ~init() { _.deinit(); }
}

/// Emits C11 ABI header assertions matching `host_abi_c_header()` in Blood `host/abi.blood`.
pub fn hostAbiCHeader(alloc: std.mem.Allocator): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice("#ifndef UI_HOST_ABI_GEN_H\n#define UI_HOST_ABI_GEN_H\n#include <stdint.h>\n#include <stddef.h>\n")?;
    out.appendFmt("_Static_assert({} == 8, \"Capabilities: size\");\n", .{@sizeOf(Capabilities)})?;
    out.appendFmt("_Static_assert({} == 32, \"HostImeCursor: size\");\n", .{@sizeOf(HostImeCursor)})?;
    out.appendFmt("_Static_assert({} == 48, \"DisplayMetrics: size\");\n", .{@sizeOf(DisplayMetrics)})?;
    out.appendFmt("_Static_assert({} == 48, \"A11yNode: size\");\n", .{@sizeOf(A11yNode)})?;
    out.appendSlice("typedef uint64_t (*UiLiveEventFn)(uint64_t target_host, const HostEvent *ev, uint64_t ctx);\n#endif\n")?;
    return out;
}

// --- Frame Classification & Headless `FakeShell` ---

pub enum FrameKind: u8 {
    Idle = 0,
    Paint = 1,
    Relayout = 2,
    Rebuild = 3,

    fn slug(): string {
        switch (_) {
            .Idle => return "idle",
            .Paint => return "paint",
            .Relayout => return "relayout",
            .Rebuild => return "rebuild",
        }
    }
}

pub struct ProjectedHit {
    node: u32 = 0,
    id: Id = NO_KEY,
    rect: Rect = Rect{},
    overlay: bool = false,
}

pub struct ProjectedFrame {
    quads: usize = 0,
    runs: usize = 0,
    hits: usize = 0,
    strokes: usize = 0,
    tris: usize = 0,
    icons: usize = 0,
    images: usize = 0,
}

/// Headless deterministic shell counting every presented frame, draw lane, a11y update,
/// cursor change, fullscreen toggle, clipboard buffer, and queued host events.
pub struct FakeShell {
    presented: u64 = 0,
    quads: u64 = 0,
    runs: u64 = 0,
    hits: u64 = 0,
    strokes: u64 = 0,
    tris: u64 = 0,
    icons: u64 = 0,
    images: u64 = 0,
    fullscreens: u64 = 0,
    a11y_updates: u64 = 0,
    a11y_nodes: u64 = 0,
    a11y_removed: u64 = 0,
    cursor: PointerCursor = PointerCursor.Default,
    cursor_changes: u64 = 0,
    visible: bool = true,
    light_theme: bool = false,
    level: WindowLevel = WindowLevel.Normal,
    ui_scale_milli: u64 = 1000,
    pixel_size: PixelSize = PixelSize{ w: 1600, h: 1200 },
    caps: Capabilities = Capabilities{ bits: CAP_MAC_ALL },
    glass: GlassKnobs = GlassKnobs.off(),
    ime_cursor: HostImeCursor = HostImeCursor{},
    now_ns: u64 = 0,
    title: OwnedStr,
    clipboard: OwnedBytes,
    overlay_hits: ManagedVec<ClipRect>,
    overlay_blocking_len: usize = 0,
    event_queue: ManagedVec<HostEvent>,
    last_fb: FrameBuffers,

    static fn init(alloc: std.mem.Allocator): FakeShell {
        return FakeShell{
            title: OwnedStr.init(alloc),
            clipboard: OwnedBytes.init(alloc),
            overlay_hits: ManagedVec<ClipRect>.init(alloc),
            event_queue: ManagedVec<HostEvent>.init(alloc),
            last_fb: FrameBuffers.empty(alloc),
        };
    }

    fn setCursor(*_, next_cursor: PointerCursor) {
        if (_.cursor == next_cursor) return;
        _.cursor = next_cursor;
        _.cursor_changes += 1;
    }

    fn fullscreen(*_) { _.fullscreens += 1; }
    fn setVisible(*_, vis: bool) { _.visible = vis; }
    fn setTheme(*_, light: bool) { _.light_theme = light; }
    fn setWindowLevel(*_, lvl: WindowLevel) { _.level = lvl; }
    fn setGlass(*_, knobs: GlassKnobs) { _.glass = knobs; }
    fn setImeCursor(*_, cur: HostImeCursor) { _.ime_cursor = cur; }
    fn advanceClock(*_, delta_ns: u64) { _.now_ns +%= delta_ns; }

    fn setUiScale(*_, scale_milli: u64): bool {
        if (scale_milli < UI_SCALE_MIN_MILLI || scale_milli > UI_SCALE_MAX_MILLI) return false;
        _.ui_scale_milli = scale_milli;
        return true;
    }

    fn setTitle(*_, txt: []const u8): void ! RaiiColError {
        _.title.clearRetainingCapacity();
        _.title.appendSlice(txt)?;
    }

    fn clipboardWrite(*_, txt: []const u8): void ! RaiiColError {
        _.clipboard.clearRetainingCapacity();
        _.clipboard.appendSlice(txt)?;
    }

    fn clipboardRead(): []const u8 { return _.clipboard.asSlice(); }

    fn setOverlayHits(*_, rects: []const ClipRect, blocking_len: usize): bool ! RaiiColError {
        if (blocking_len > rects.len || (rects.len as u64) > OVERLAY_HIT_CAP) return false;
        _.overlay_hits.clearRetainingCapacity();
        let i: usize = 0;
        while (i < rects.len) : (i += 1) { _.overlay_hits.push(rects[i])?; }
        _.overlay_blocking_len = blocking_len;
        return true;
    }

    fn postEvent(*_, ev: HostEvent): void ! RaiiColError {
        _.event_queue.push(ev)?;
    }

    fn poll(*_, out: []HostEvent): usize {
        const take = if (_.event_queue.len < out.len) _.event_queue.len else out.len;
        const qs = _.event_queue.asSlice();
        let i: usize = 0;
        while (i < take) : (i += 1) { out[i] = qs[i]; }
        if (take > 0) {
            const rem = _.event_queue.len - take;
            let qm = _.event_queue.asMutSlice();
            let j: usize = 0;
            while (j < rem) : (j += 1) { qm[j] = qm[j + take]; }
            _.event_queue.len = rem;
        }
        return take;
    }

    fn present(*_, proj: ProjectedFrame) {
        _.presented += 1;
        _.quads = proj.quads as u64;
        _.runs = proj.runs as u64;
        _.hits = proj.hits as u64;
        _.strokes = proj.strokes as u64;
        _.tris = proj.tris as u64;
        _.icons = proj.icons as u64;
        _.images = proj.images as u64;
    }

    fn presentBuffers(*_, fb: &FrameBuffers, hit_count: usize, decl_strokes: usize) {
        _.presented += 1;
        _.quads = fb.quads.len as u64;
        _.runs = fb.runs.len as u64;
        _.hits = hit_count as u64;
        _.strokes = (decl_strokes + fb.strokes.len) as u64;
        _.tris = fb.tris.len as u64;
        _.icons = fb.icons.len as u64;
        _.images = fb.images.len as u64;
    }

    fn access(*_, upd: &A11yUpdate) {
        if (upd.size() == 0) return;
        _.a11y_updates += 1;
        _.a11y_nodes += upd.nodes.len as u64;
        _.a11y_removed += upd.removed.len as u64;
    }

    fn deinit(*_) {
        _.title.deinit();
        _.clipboard.deinit();
        _.overlay_hits.deinit();
        _.event_queue.deinit();
        _.last_fb.deinit();
    }
    ~init() { _.deinit(); }
}

// --- Deterministic Headless Layout Solver (`ViewLaid`) ---

/// Computed natural metrics, single-line text widths, and placed rects for a `ViewDecl`.
pub struct ViewLaid {
    nat: ManagedVec<GlyphMetrics>,
    line: ManagedVec<f32>,
    rects: ManagedVec<Rect>,
    scroll_y: ManagedVec<f32>,
    cell_medium: bool = false,

    static fn init(alloc: std.mem.Allocator): ViewLaid {
        return ViewLaid{
            nat: ManagedVec<GlyphMetrics>.init(alloc),
            line: ManagedVec<f32>.init(alloc),
            rects: ManagedVec<Rect>.init(alloc),
            scroll_y: ManagedVec<f32>.init(alloc),
        };
    }

    fn clear(*_) {
        _.nat.clearRetainingCapacity();
        _.line.clearRetainingCapacity();
        _.rects.clearRetainingCapacity();
        _.scroll_y.clearRetainingCapacity();
    }

    fn isCellMedium(): bool { return _.cell_medium; }

    fn resolvedBase(d: &ViewDecl, node: usize, box_h: f32): f32 {
        if (node < _.nat.len && _.nat.asSlice()[node].base > 0.0) {
            const nat = _.nat.asSlice()[node];
            if (box_h > nat.h) return (box_h - nat.h) * 0.5 + nat.base;
            return nat.base;
        }
        const pt = if (node < d.font.len) d.font.asSlice()[node].effectivePt() else 13.0;
        const b = pt * 0.75;
        return if (b < box_h) b else (box_h * 0.5);
    }

    fn deinit(*_) {
        _.nat.deinit();
        _.line.deinit();
        _.rects.deinit();
        _.scroll_y.deinit();
    }
    ~init() { _.deinit(); }
}

fn nodePad(d: &ViewDecl, node: usize): Insets {
    if (node < d.pad.len && d.pad.asSlice()[node].specified) return d.pad.asSlice()[node];
    const st = d.styleOf(node);
    if (st.pad.specified) return st.pad;
    return Insets.zero();
}

fn clampDim(v: f32, min_v: f32, max_v: f32): f32 {
    let out = nonnegF32(v);
    if (min_v > 0.0 && out < min_v) out = min_v;
    if (max_v > 0.0 && out > max_v) out = max_v;
    return out;
}

fn sizingVal(sz: Sizing, avail: f32, hug: f32): f32 {
    switch (sz) {
        .Fixed pt => return nonnegF32(pt),
        .Fill => return nonnegF32(avail),
        .Hug => return nonnegF32(hug),
    }
}

fn isFillSizing(sz: Sizing): bool {
    switch (sz) { .Fill => return true, else => return false, }
}

/// Bottom-up natural size measurement + top-down box placement for `ViewDecl` using `OutlineText`.
pub fn layoutViewDecl(d: &ViewDecl, vw: f32, vh: f32, text: OutlineText, laid: *ViewLaid): void ! RaiiColError {
    laid.clear();
    const n = d.len();
    if (n == 0) return;
    laid.nat.reserve(n)?;
    laid.line.reserve(n)?;
    laid.rects.reserve(n)?;
    laid.scroll_y.reserve(n)?;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        laid.nat.appendAssumeCapacity(GlyphMetrics{});
        laid.line.appendAssumeCapacity(0.0);
        laid.rects.appendAssumeCapacity(Rect.zero());
        laid.scroll_y.appendAssumeCapacity(0.0);
    }
    // Pass 1: measure leaves and bottom-up container natural sizes (reverse preorder)
    let nat_m = laid.nat.asMutSlice();
    let line_m = laid.line.asMutSlice();
    let idx: usize = n;
    while (idx > 0) {
        idx -= 1;
        const k = d.kind.asSlice()[idx];
        const pad = nodePad(d, idx);
        const px = pad.left + pad.right;
        const py = pad.top + pad.bottom;
        const min_w = d.min_w.asSlice()[idx];
        const max_w = d.max_w.asSlice()[idx];
        const min_h = d.min_h.asSlice()[idx];
        const max_h = d.max_h.asSlice()[idx];
        switch (k) {
            .Text => {
                const gm = if (d.text_len.asSlice()[idx] > 0)
                    text.measureLine(d.font.asSlice()[idx], d.bytes.asSlice(), d.text_at.asSlice()[idx], d.text_len.asSlice()[idx])
                else
                    text.measureEmpty(d.font.asSlice()[idx]);
                line_m[idx] = gm.w;
                nat_m[idx] = GlyphMetrics{
                    w: clampDim(gm.w + px, min_w, max_w),
                    h: clampDim(gm.h + py, min_h, max_h),
                    base: gm.base,
                    cap: gm.cap,
                };
            },
            .Button => {
                const gm = if (d.text_len.asSlice()[idx] > 0)
                    text.measureLine(d.font.asSlice()[idx], d.bytes.asSlice(), d.text_at.asSlice()[idx], d.text_len.asSlice()[idx])
                else
                    text.measureEmpty(d.font.asSlice()[idx]);
                line_m[idx] = gm.w;
                const bx: f32 = if (pad.specified) px else 16.0;
                const by: f32 = if (pad.specified) py else 8.0;
                nat_m[idx] = GlyphMetrics{
                    w: clampDim(gm.w + bx, min_w, max_w),
                    h: clampDim(gm.h + by, min_h, max_h),
                    base: gm.base,
                    cap: gm.cap,
                };
            },
            .Spacer, .Icon, .Surface => {
                const sw = sizingVal(d.w.asSlice()[idx], 0.0, 0.0);
                const sh = sizingVal(d.h.asSlice()[idx], 0.0, 0.0);
                nat_m[idx] = GlyphMetrics{ w: clampDim(sw, min_w, max_w), h: clampDim(sh, min_h, max_h) };
            },
            .Col, .Scroll, .List => {
                const end: usize = d.end_idx.asSlice()[idx] as usize;
                const gap = nonnegF32(d.gap.asSlice()[idx]);
                let sum_h: f32 = 0.0;
                let max_cw: f32 = 0.0;
                let cnt: usize = 0;
                let ch = idx + 1;
                while (ch < end && ch < n) {
                    const cw = sizingVal(d.w.asSlice()[ch], nat_m[ch].w, nat_m[ch].w);
                    const ch_h = sizingVal(d.h.asSlice()[ch], nat_m[ch].h, nat_m[ch].h);
                    if (cw > max_cw) max_cw = cw;
                    sum_h += ch_h;
                    cnt += 1;
                    const nxt: usize = d.end_idx.asSlice()[ch] as usize;
                    ch = if (nxt > ch) nxt else (ch + 1);
                }
                if (cnt > 1) sum_h += gap * ((cnt - 1) as f32);
                nat_m[idx] = GlyphMetrics{
                    w: clampDim(max_cw + px, min_w, max_w),
                    h: clampDim(sum_h + py, min_h, max_h),
                };
            },
            .Row => {
                const end: usize = d.end_idx.asSlice()[idx] as usize;
                const gap = nonnegF32(d.gap.asSlice()[idx]);
                let sum_w: f32 = 0.0;
                let max_ch: f32 = 0.0;
                let cnt: usize = 0;
                let ch = idx + 1;
                while (ch < end && ch < n) {
                    const cw = sizingVal(d.w.asSlice()[ch], nat_m[ch].w, nat_m[ch].w);
                    const ch_h = sizingVal(d.h.asSlice()[ch], nat_m[ch].h, nat_m[ch].h);
                    sum_w += cw;
                    if (ch_h > max_ch) max_ch = ch_h;
                    cnt += 1;
                    const nxt: usize = d.end_idx.asSlice()[ch] as usize;
                    ch = if (nxt > ch) nxt else (ch + 1);
                }
                if (cnt > 1) sum_w += gap * ((cnt - 1) as f32);
                nat_m[idx] = GlyphMetrics{
                    w: clampDim(sum_w + px, min_w, max_w),
                    h: clampDim(max_ch + py, min_h, max_h),
                };
            },
            .Stack => {
                const end: usize = d.end_idx.asSlice()[idx] as usize;
                let max_cw: f32 = 0.0;
                let max_ch: f32 = 0.0;
                let ch = idx + 1;
                while (ch < end && ch < n) {
                    const cw = sizingVal(d.w.asSlice()[ch], nat_m[ch].w, nat_m[ch].w);
                    const ch_h = sizingVal(d.h.asSlice()[ch], nat_m[ch].h, nat_m[ch].h);
                    if (cw > max_cw) max_cw = cw;
                    if (ch_h > max_ch) max_ch = ch_h;
                    const nxt: usize = d.end_idx.asSlice()[ch] as usize;
                    ch = if (nxt > ch) nxt else (ch + 1);
                }
                nat_m[idx] = GlyphMetrics{
                    w: clampDim(max_cw + px, min_w, max_w),
                    h: clampDim(max_ch + py, min_h, max_h),
                };
            },
            .Grid g => {
                const end: usize = d.end_idx.asSlice()[idx] as usize;
                const gap = nonnegF32(d.gap.asSlice()[idx]);
                const cols: usize = if (g.cols > 0) (g.cols as usize) else 1;
                let row_h: f32 = 0.0;
                let total_h: f32 = 0.0;
                let col_idx: usize = 0;
                let rows: usize = 0;
                let ch = idx + 1;
                while (ch < end && ch < n) {
                    const ch_h = sizingVal(d.h.asSlice()[ch], nat_m[ch].h, nat_m[ch].h);
                    if (ch_h > row_h) row_h = ch_h;
                    col_idx += 1;
                    if (col_idx >= cols) {
                        total_h += row_h;
                        row_h = 0.0;
                        col_idx = 0;
                        rows += 1;
                    }
                    const nxt: usize = d.end_idx.asSlice()[ch] as usize;
                    ch = if (nxt > ch) nxt else (ch + 1);
                }
                if (col_idx > 0) { total_h += row_h; rows += 1; }
                if (rows > 1) total_h += gap * ((rows - 1) as f32);
                nat_m[idx] = GlyphMetrics{
                    w: clampDim(vw, min_w, max_w),
                    h: clampDim(total_h + py, min_h, max_h),
                };
            },
        }
    }
    // Pass 2: top-down placement
    let rects_m = laid.rects.asMutSlice();
    const root_w = clampDim(sizingVal(d.w.asSlice()[0], vw, nat_m[0].w), d.min_w.asSlice()[0], d.max_w.asSlice()[0]);
    const root_h = clampDim(sizingVal(d.h.asSlice()[0], vh, nat_m[0].h), d.min_h.asSlice()[0], d.max_h.asSlice()[0]);
    rects_m[0] = Rect.init(0.0, 0.0, root_w, root_h);

    let p: usize = 0;
    while (p < n) : (p += 1) {
        const pr = rects_m[p];
        const pad = nodePad(d, p);
        const inner = Rect.init(
            pr.x + pad.left,
            pr.y + pad.top,
            nonnegF32(pr.w - pad.left - pad.right),
            nonnegF32(pr.h - pad.top - pad.bottom),
        );
        const end: usize = d.end_idx.asSlice()[p] as usize;
        const gap = nonnegF32(d.gap.asSlice()[p]);
        switch (d.kind.asSlice()[p]) {
            .Col al => {
                placeVerticalChildren(d, nat_m, rects_m, p, end, inner, gap, al, 0.0);
            },
            .Scroll => {
                const sy = laid.scroll_y.asSlice()[p];
                placeVerticalChildren(d, nat_m, rects_m, p, end, inner, gap, Align.Start, sy);
            },
            .List list_ix => {
                const top_off: f32 = if ((list_ix as usize) < d.lists.len) d.lists.asSlice()[list_ix as usize].top else 0.0;
                placeVerticalChildren(d, nat_m, rects_m, p, end, inner, 0.0, Align.Start, top_off);
            },
            .Row al => {
                placeHorizontalChildren(d, nat_m, rects_m, p, end, inner, gap, al);
            },
            .Stack => {
                let ch = p + 1;
                while (ch < end && ch < n) {
                    const cw = clampDim(sizingVal(d.w.asSlice()[ch], inner.w, nat_m[ch].w), d.min_w.asSlice()[ch], d.max_w.asSlice()[ch]);
                    const ch_h = clampDim(sizingVal(d.h.asSlice()[ch], inner.h, nat_m[ch].h), d.min_h.asSlice()[ch], d.max_h.asSlice()[ch]);
                    rects_m[ch] = Rect.init(inner.x, inner.y, cw, ch_h);
                    const nxt: usize = d.end_idx.asSlice()[ch] as usize;
                    ch = if (nxt > ch) nxt else (ch + 1);
                }
            },
            .Grid g => {
                placeGridChildren(d, nat_m, rects_m, p, end, inner, gap, g.at as usize, g.cols as usize);
            },
            .Text => {
                // Re-measure wrapped natural height when narrower than single-line advance
                if (d.text_len.asSlice()[p] > 0 && line_m[p] > inner.w && inner.w > 0.0) {
                    const wrapped = text.measureWrap(d.font.asSlice()[p], d.bytes.asSlice(), d.text_at.asSlice()[p], d.text_len.asSlice()[p], inner.w);
                    nat_m[p].h = wrapped.h + pad.top + pad.bottom;
                }
            },
            .Button, .Spacer, .Icon, .Surface => {},
        }
    }
}

fn placeVerticalChildren(
    d: &ViewDecl, nat_m: []GlyphMetrics, rects_m: []Rect,
    parent: usize, end: usize, inner: Rect, gap: f32, al: Align, scroll_offset: f32,
) {
    const n = d.len();
    let fixed_h: f32 = 0.0;
    let fill_cnt: usize = 0;
    let total_cnt: usize = 0;
    let ch = parent + 1;
    while (ch < end && ch < n) {
        total_cnt += 1;
        if (isFillSizing(d.h.asSlice()[ch])) {
            fill_cnt += 1;
        } else {
            fixed_h += clampDim(sizingVal(d.h.asSlice()[ch], inner.h, nat_m[ch].h), d.min_h.asSlice()[ch], d.max_h.asSlice()[ch]);
        }
        const nxt: usize = d.end_idx.asSlice()[ch] as usize;
        ch = if (nxt > ch) nxt else (ch + 1);
    }
    const gaps_h: f32 = if (total_cnt > 1) (gap * ((total_cnt - 1) as f32)) else 0.0;
    const fill_each: f32 = if (fill_cnt > 0) (nonnegF32(inner.h - fixed_h - gaps_h) / (fill_cnt as f32)) else 0.0;
    let cur_y = inner.y - scroll_offset;
    ch = parent + 1;
    while (ch < end && ch < n) {
        const cw = clampDim(sizingVal(d.w.asSlice()[ch], inner.w, nat_m[ch].w), d.min_w.asSlice()[ch], d.max_w.asSlice()[ch]);
        const raw_h = if (isFillSizing(d.h.asSlice()[ch])) fill_each else sizingVal(d.h.asSlice()[ch], inner.h, nat_m[ch].h);
        const ch_h = clampDim(raw_h, d.min_h.asSlice()[ch], d.max_h.asSlice()[ch]);
        const cx: f32 = switch (al) {
            .Center => inner.x + nonnegF32(inner.w - cw) * 0.5,
            .End => inner.x + nonnegF32(inner.w - cw),
            .Start, .Baseline => inner.x,
        };
        rects_m[ch] = Rect.init(cx, cur_y, cw, ch_h);
        cur_y += ch_h + gap;
        const nxt: usize = d.end_idx.asSlice()[ch] as usize;
        ch = if (nxt > ch) nxt else (ch + 1);
    }
}

fn placeHorizontalChildren(
    d: &ViewDecl, nat_m: []GlyphMetrics, rects_m: []Rect,
    parent: usize, end: usize, inner: Rect, gap: f32, al: Align,
) {
    const n = d.len();
    let fixed_w: f32 = 0.0;
    let fill_cnt: usize = 0;
    let total_cnt: usize = 0;
    let ch = parent + 1;
    while (ch < end && ch < n) {
        total_cnt += 1;
        if (isFillSizing(d.w.asSlice()[ch])) {
            fill_cnt += 1;
        } else {
            fixed_w += clampDim(sizingVal(d.w.asSlice()[ch], inner.w, nat_m[ch].w), d.min_w.asSlice()[ch], d.max_w.asSlice()[ch]);
        }
        const nxt: usize = d.end_idx.asSlice()[ch] as usize;
        ch = if (nxt > ch) nxt else (ch + 1);
    }
    const gaps_w: f32 = if (total_cnt > 1) (gap * ((total_cnt - 1) as f32)) else 0.0;
    const fill_each: f32 = if (fill_cnt > 0) (nonnegF32(inner.w - fixed_w - gaps_w) / (fill_cnt as f32)) else 0.0;
    let cur_x = inner.x;
    ch = parent + 1;
    while (ch < end && ch < n) {
        const raw_w = if (isFillSizing(d.w.asSlice()[ch])) fill_each else sizingVal(d.w.asSlice()[ch], inner.w, nat_m[ch].w);
        const cw = clampDim(raw_w, d.min_w.asSlice()[ch], d.max_w.asSlice()[ch]);
        const ch_h = clampDim(sizingVal(d.h.asSlice()[ch], inner.h, nat_m[ch].h), d.min_h.asSlice()[ch], d.max_h.asSlice()[ch]);
        const cy: f32 = switch (al) {
            .Center => inner.y + nonnegF32(inner.h - ch_h) * 0.5,
            .End => inner.y + nonnegF32(inner.h - ch_h),
            .Start, .Baseline => inner.y,
        };
        rects_m[ch] = Rect.init(cur_x, cy, cw, ch_h);
        cur_x += cw + gap;
        const nxt: usize = d.end_idx.asSlice()[ch] as usize;
        ch = if (nxt > ch) nxt else (ch + 1);
    }
}

fn placeGridChildren(
    d: &ViewDecl, nat_m: []GlyphMetrics, rects_m: []Rect,
    parent: usize, end: usize, inner: Rect, gap: f32, track_at: usize, cols_in: usize,
) {
    const n = d.len();
    const cols: usize = if (cols_in > 0) cols_in else 1;
    const tracks = d.tracks.asSlice();
    let fixed_sum: f32 = 0.0;
    let fr_sum: f32 = 0.0;
    let c: usize = 0;
    while (c < cols) : (c += 1) {
        const ti = track_at + c;
        if (ti < tracks.len) {
            switch (tracks[ti]) {
                .Fixed pt => fixed_sum += nonnegF32(pt),
                .Fr f => fr_sum += nonnegF32(f),
                .Auto => fr_sum += 1.0,
            }
        } else {
            fr_sum += 1.0;
        }
    }
    const gaps_w: f32 = if (cols > 1) (gap * ((cols - 1) as f32)) else 0.0;
    const avail_fr = nonnegF32(inner.w - fixed_sum - gaps_w);
    const fr_unit: f32 = if (fr_sum > 0.0) (avail_fr / fr_sum) else 0.0;

    let cur_y = inner.y;
    let ch = parent + 1;
    while (ch < end && ch < n) {
        let row_start = ch;
        let row_h: f32 = 0.0;
        let col_i: usize = 0;
        let scan = row_start;
        while (scan < end && scan < n && col_i < cols) {
            const h_i = clampDim(sizingVal(d.h.asSlice()[scan], inner.h, nat_m[scan].h), d.min_h.asSlice()[scan], d.max_h.asSlice()[scan]);
            if (h_i > row_h) row_h = h_i;
            col_i += 1;
            const nxt: usize = d.end_idx.asSlice()[scan] as usize;
            scan = if (nxt > scan) nxt else (scan + 1);
        }
        let cur_x = inner.x;
        col_i = 0;
        while (ch < end && ch < n && col_i < cols) {
            const ti = track_at + col_i;
            let col_w: f32 = fr_unit;
            if (ti < tracks.len) {
                switch (tracks[ti]) {
                    .Fixed pt => col_w = nonnegF32(pt),
                    .Fr f => col_w = nonnegF32(f) * fr_unit,
                    .Auto => col_w = fr_unit,
                }
            }
            const cw = clampDim(col_w, d.min_w.asSlice()[ch], d.max_w.asSlice()[ch]);
            const ch_h = clampDim(sizingVal(d.h.asSlice()[ch], row_h, nat_m[ch].h), d.min_h.asSlice()[ch], d.max_h.asSlice()[ch]);
            rects_m[ch] = Rect.init(cur_x, cur_y, cw, ch_h);
            cur_x += col_w + gap;
            col_i += 1;
            const nxt: usize = d.end_idx.asSlice()[ch] as usize;
            ch = if (nxt > ch) nxt else (ch + 1);
        }
        cur_y += row_h + gap;
    }
}

// --- Headless Deterministic Scene Driver (`HeadlessScene<Msg>`) ---

/// Self-contained headless scene managing a declared `View<Msg>`, layout (`ViewLaid`),
/// GPU `EncodeDecl`/`EncodeShown`/`FrameBuffers`, interaction focus/hover/press state,
/// a11y diff summary, and deterministic multi-frame simulation on `FakeShell` + `OutlineText`.
pub struct HeadlessScene<Msg> {
    alloc: std.mem.Allocator,
    view: View<Msg>,
    laid: ViewLaid,
    enc_decl: EncodeDecl,
    enc_shown: EncodeShown,
    fb: FrameBuffers,
    registry: ControlRegistry,
    a11y: A11yUpdate,
    prev_a11y_count: usize = 0,
    theme: ThemeKind = ThemeKind.Dark,
    focused: Id = NO_KEY,
    hovered: Id = NO_KEY,
    pressed: Id = NO_KEY,
    focus_visible: bool = false,
    dirty_draw: bool = true,
    dirty_layout: bool = true,
    dirty_paint: bool = true,
    frame_count: u64 = 0,
    now_ns: u64 = 0,
    last_pointer_x: f32 = 0.0,
    last_pointer_y: f32 = 0.0,
    dispatched: ManagedVec<Msg>,

    static fn init(alloc: std.mem.Allocator, vw: f32, vh: f32): HeadlessScene<Msg> ! RaiiColError {
        const v = View<Msg>.empty(alloc, vw, vh)?;
        const fb = FrameBuffers.init(alloc)?;
        return HeadlessScene<Msg>{
            alloc: alloc,
            view: move v,
            laid: ViewLaid.init(alloc),
            enc_decl: EncodeDecl.init(alloc),
            enc_shown: EncodeShown.init(alloc),
            fb: move fb,
            registry: ControlRegistry.init(alloc),
            a11y: A11yUpdate.init(alloc),
            dispatched: ManagedVec<Msg>.init(alloc),
        };
    }

    fn viewport(): Rect { return Rect.init(0.0, 0.0, _.view.vw, _.view.vh); }
    fn readsViewport(): bool { return _.view.reads_viewport; }
    fn setFocus(*_, id: Id, visible: bool) { _.focused = id; _.focus_visible = visible; _.dirty_paint = true; }
    fn setTheme(*_, theme: ThemeKind) { _.theme = theme; _.dirty_paint = true; }

    fn rectOf(id: Id): Rect? {
        if (id.isNone()) return null;
        if (ix := _.view.decl.find(id)) {
            const u: usize = ix as usize;
            if (u < _.enc_shown.presented.len) return _.enc_shown.presented.asSlice()[u];
        }
        return null;
    }

    fn hitTest(x: f32, y: f32): u32? {
        const n = _.view.decl.len();
        if (n == 0 || _.enc_shown.presented.len < n) return null;
        // Overlay interactive hits take priority over base hits (top-most declaration order wins)
        let pass: u8 = 0;
        while (pass < 2) : (pass += 1) {
            const want_ov = pass == 0;
            let i: usize = n;
            while (i > 0) {
                i -= 1;
                if (_.enc_shown.style.asSlice()[i].overlay != want_ov) continue;
                const interactive = _.view.decl.msg.asSlice()[i] != null
                    || isDraggableNode(&_.view.decl, i)
                    || isInputHandlerNode(&_.view.decl, i);
                if (!interactive) continue;
                if (hasNodeMark(&_.view.decl, i, ViewMarkQuery{ .Flag = DISABLED })) continue;
                const r = _.enc_shown.presented.asSlice()[i];
                const c = _.enc_shown.clip.asSlice()[i];
                const vis = if (isNoClip(c)) r else clipTo(c, r);
                if (vis.contains(x, y)) return i as u32;
            }
        }
        return null;
    }

    fn buildFocusCandidates(out: *ManagedVec<FocusCandidate>): void ! RaiiColError {
        out.clearRetainingCapacity();
        const n = _.view.decl.len();
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const has_msg = _.view.decl.msg.asSlice()[i] != null;
            const ff = viewFieldFlags(&_.view.decl, i);
            const mask = nodeInputMask(&_.view.decl, i);
            if (!has_msg && !ff.is_field && mask == 0) continue;
            const r = if (i < _.enc_shown.presented.len) _.enc_shown.presented.asSlice()[i] else Rect.zero();
            const a = if (i < _.enc_shown.alpha.len) _.enc_shown.alpha.asSlice()[i] else 1.0;
            const ov = if (i < _.enc_shown.style.len) _.enc_shown.style.asSlice()[i].overlay else false;
            out.push(FocusCandidate{
                node: i as u32,
                id: _.view.decl.id.asSlice()[i],
                overlay: ov,
                disabled: hasNodeMark(&_.view.decl, i, ViewMarkQuery{ .Flag = DISABLED }),
                is_field: ff.is_field && !ff.read_only,
                has_selection: false,
                has_input: mask != 0,
                input_mask: mask,
                rect: r,
                alpha: a,
            })?;
        }
    }

    /// Processes one `Input` event, updating hover/press/focus/viewport and pushing any
    /// resulting `Msg`s into `_.dispatched`.
    fn routeInput(*_, ev: Input): void ! RaiiColError {
        if (ev.time_ns > _.now_ns) _.now_ns = ev.time_ns;
        switch (ev.kind) {
            .Tick => {
                if (_.view.springs.hasActive()) _.dirty_draw = true;
            },
            .Resize => {
                const nw = nonnegF32(ev.x);
                const nh = nonnegF32(ev.y);
                if (nw != _.view.vw || nh != _.view.vh) {
                    _.view.vw = nw;
                    _.view.vh = nh;
                    if (_.view.reads_viewport) { _.dirty_draw = true; } else { _.dirty_layout = true; }
                }
            },
            .Move => {
                _.last_pointer_x = ev.x;
                _.last_pointer_y = ev.y;
                const hit_id = if (node := _.hitTest(ev.x, ev.y)) _.view.decl.id.asSlice()[node as usize] else NO_KEY;
                if (!hit_id.eql(_.hovered)) {
                    _.hovered = hit_id;
                    if (_.view.reads_hover) { _.dirty_draw = true; } else { _.dirty_paint = true; }
                }
            },
            .Leave => {
                if (!_.hovered.isNone()) {
                    _.hovered = NO_KEY;
                    if (_.view.reads_hover) { _.dirty_draw = true; } else { _.dirty_paint = true; }
                }
            },
            .Down => {
                _.last_pointer_x = ev.x;
                _.last_pointer_y = ev.y;
                if (node := _.hitTest(ev.x, ev.y)) {
                    const id = _.view.decl.id.asSlice()[node as usize];
                    if (ev.button == Button.Right) {
                        if (rc_slot := findRightClickSlot(&_.view.decl, node)) {
                            if ((rc_slot as usize) < _.view.msgs.len) {
                                _.dispatched.push(_.view.msgs.asSlice()[rc_slot as usize])?;
                                _.dirty_draw = true;
                            }
                        }
                    } else if (ev.button == Button.Left) {
                        _.pressed = id;
                        _.focused = id;
                        _.focus_visible = false;
                        _.dirty_paint = true;
                    }
                } else {
                    _.pressed = NO_KEY;
                }
            },
            .Up => {
                if (ev.button == Button.Left && !_.pressed.isNone()) {
                    const was = _.pressed;
                    _.pressed = NO_KEY;
                    _.dirty_paint = true;
                    if (node := _.hitTest(ev.x, ev.y)) {
                        const ix: usize = node as usize;
                        if (_.view.decl.id.asSlice()[ix].eql(was)) {
                            if (slot := _.view.decl.msg.asSlice()[ix]) {
                                if ((slot as usize) < _.view.msgs.len) {
                                    _.dispatched.push(_.view.msgs.asSlice()[slot as usize])?;
                                    _.dirty_draw = true;
                                }
                            }
                        }
                    }
                }
            },
            .Cancel => {
                if (!_.pressed.isNone()) { _.pressed = NO_KEY; _.dirty_paint = true; }
            },
            .Wheel => {
                const n = _.view.decl.len();
                let i: usize = n;
                while (i > 0) {
                    i -= 1;
                    let is_scroll = false;
                    switch (_.view.decl.kind.asSlice()[i]) { .Scroll => is_scroll = true, else => {}, }
                    if (is_scroll && i < _.enc_shown.presented.len && _.enc_shown.presented.asSlice()[i].contains(ev.x, ev.y)) {
                        if (i < _.laid.scroll_y.len) {
                            const cur = _.laid.scroll_y.asSlice()[i];
                            const next_y = nonnegF32(cur + ev.dy);
                            if (next_y != cur) {
                                _.laid.scroll_y.asMutSlice()[i] = next_y;
                                _.dirty_layout = true;
                            }
                        }
                        break;
                    }
                }
            },
            .Key => {
                let cands = ManagedVec<FocusCandidate>.init(_.alloc);
                _.buildFocusCandidates(*cands)?;
                const route = resolveKeyChord(_.view.decl.keys.asSlice(), cands.asSlice(), _.focused, ev.key, ev.mods, false, false);
                switch (route.kind) {
                    .FocusKeyBind, .WindowKeyBind => {
                        if ((route.msg_slot as usize) < _.view.msgs.len) {
                            _.dispatched.push(_.view.msgs.asSlice()[route.msg_slot as usize])?;
                            _.dirty_draw = true;
                        }
                    },
                    .FocusNext, .FocusPrev => {
                        if (!route.target.eql(_.focused)) {
                            _.focused = route.target;
                            _.focus_visible = true;
                            _.dirty_paint = true;
                        }
                    },
                    .ActivateFocused => {
                        if (route.node != NO_NODE && (route.node as usize) < _.view.decl.msg.len) {
                            if (slot := _.view.decl.msg.asSlice()[route.node as usize]) {
                                if ((slot as usize) < _.view.msgs.len) {
                                    _.dispatched.push(_.view.msgs.asSlice()[slot as usize])?;
                                    _.dirty_draw = true;
                                }
                            }
                        }
                    },
                    .None, .InputHandler, .FieldEdit, .ClearSelection => {},
                }
            },
            .Activate => {
                if (ix := _.view.decl.find(ev.target)) {
                    if (slot := _.view.decl.msg.asSlice()[ix as usize]) {
                        if ((slot as usize) < _.view.msgs.len) {
                            _.dispatched.push(_.view.msgs.asSlice()[slot as usize])?;
                            _.dirty_draw = true;
                        }
                    }
                }
            },
            .Blur => { _.focused = NO_KEY; _.pressed = NO_KEY; _.dirty_paint = true; },
            .Focus, .KeyUp, .Mods, .Text, .Composing, .Quit, .Reopen => {},
        }
    }

    /// Rebuilds `enc_shown` from `view.decl` + `laid` and encodes into `fb`, then presents on `shell`.
    fn syncAndEncode(*_, text: OutlineText, shell: *FakeShell, kind: FrameKind): void ! RaiiColError {
        if (kind == FrameKind.Rebuild || kind == FrameKind.Relayout) {
            layoutViewDecl(&_.view.decl, _.view.vw, _.view.vh, text, *_.laid)?;
        }
        _.view.decl.syncEncodeDecl(*_.enc_decl)?;
        buildEncodeShownFromLaid(&_.view.decl, &_.laid, _.hovered, _.pressed, _.focused, _.focus_visible, *_.enc_shown)?;
        _.fb.clear();
        ensureFrameBuffersFor(*_.fb, &_.enc_decl, &_.enc_shown)?;
        encodeGpu(_.alloc, &_.enc_decl, &_.enc_shown, _.theme, *_.fb);
        // Build lightweight a11y update on structural rebuilds or focus change
        _.a11y.clear();
        const cur_n = _.view.decl.len();
        if (kind == FrameKind.Rebuild || cur_n != _.prev_a11y_count) {
            let i: usize = 0;
            while (i < cur_n) : (i += 1) {
                const r = _.enc_shown.presented.asSlice()[i];
                const p_idx = _.view.decl.parent.asSlice()[i];
                const pid: u64 = if (p_idx != NO_NODE && (p_idx as usize) < cur_n) _.view.decl.id.asSlice()[p_idx as usize].bits else 0;
                _.a11y.nodes.push(A11yNode{
                    id: _.view.decl.id.asSlice()[i].bits,
                    parent_id: pid,
                    x: r.x, y: r.y, w: r.w, h: r.h,
                    label_off: _.view.decl.text_at.asSlice()[i],
                    label_len: _.view.decl.text_len.asSlice()[i],
                })?;
            }
            _.prev_a11y_count = cur_n;
        }
        if (_.a11y.focus_id != _.focused.bits) {
            _.a11y.focus_id = _.focused.bits;
            _.a11y.focus_changed = true;
        }
        if (_.a11y.size() > 0) shell.access(&_.a11y);
        shell.presentBuffers(&_.fb, cur_n, _.view.decl.strokes.len);
        _.frame_count += 1;
    }

    /// Runs one deterministic frame step: draws if dirty, lays out if dirty, encodes & presents on `shell`.
    fn step(*_, app: auto, shell: *FakeShell, text: OutlineText, draw: auto): FrameKind ! RaiiColError {
        let kind = FrameKind.Idle;
        if (_.dirty_draw) {
            _.view.now_ns = _.now_ns;
            _.view.begin()?;
            _.view.hovered = _.hovered;
            draw(app, *_.view);
            _.dirty_draw = false;
            _.dirty_layout = false;
            _.dirty_paint = false;
            kind = FrameKind.Rebuild;
        } else if (_.dirty_layout) {
            _.dirty_layout = false;
            _.dirty_paint = false;
            kind = FrameKind.Relayout;
        } else if (_.dirty_paint) {
            _.dirty_paint = false;
            kind = FrameKind.Paint;
        } else {
            _.a11y.clear();
            return FrameKind.Idle;
        }
        _.syncAndEncode(text, shell, kind)?;
        return kind;
    }

    fn deinit(*_) {
        _.view.deinit();
        _.laid.deinit();
        _.enc_decl.deinit();
        _.enc_shown.deinit();
        _.fb.deinit();
        _.registry.deinit();
        _.a11y.deinit();
        _.dispatched.deinit();
    }
    ~init() { _.deinit(); }
}

/// Projects `ViewDecl` + `ViewLaid` + interaction state into Wave 1 `EncodeShown`.
pub fn buildEncodeShownFromLaid(
    d: &ViewDecl, laid: &ViewLaid,
    hovered: Id, pressed: Id, focused: Id, focus_visible: bool,
    shown: *EncodeShown,
): void ! RaiiColError {
    shown.id.clearRetainingCapacity();
    shown.kind.clearRetainingCapacity();
    shown.presented.clearRetainingCapacity();
    shown.scales.clearRetainingCapacity();
    shown.scales_y.clearRetainingCapacity();
    shown.clip.clearRetainingCapacity();
    shown.clip_radii.clearRetainingCapacity();
    shown.alpha.clearRetainingCapacity();
    shown.state.clearRetainingCapacity();
    shown.style.clearRetainingCapacity();
    shown.clips.clearRetainingCapacity();
    shown.clip_slot_radii.clearRetainingCapacity();
    shown.live.clearRetainingCapacity();
    shown.lives.clearRetainingCapacity();
    shown.tris.clearRetainingCapacity();
    shown.tri_nodes.clearRetainingCapacity();
    shown.focus_visible = focus_visible;
    shown.focus_anchor = NO_NODE;
    shown.cell_medium = laid.cell_medium;
    const n = d.len();
    shown.exiting_from = n as u32;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const id = d.id.asSlice()[i];
        const st = d.styleOf(i);
        const r = if (i < laid.rects.len) laid.rects.asSlice()[i] else Rect.zero();
        const p = d.parent.asSlice()[i];
        let eff_clip = Rect.zero();
        let eff_radii: [4]f32 = [0.0, 0.0, 0.0, 0.0];
        let eff_alpha = st.opacity;
        if (p != NO_NODE && (p as usize) < i) {
            const pi: usize = p as usize;
            eff_clip = shown.clip.asSlice()[pi];
            eff_radii = shown.clip_radii.asSlice()[pi];
            eff_alpha *= shown.alpha.asSlice()[pi];
            const pst = shown.style.asSlice()[pi];
            let p_clips = pst.clip_children;
            switch (d.kind.asSlice()[pi]) {
                .Scroll, .List => p_clips = true,
                else => {},
            }
            if (p_clips) {
                const ib = innerClipBox(pst, shown.presented.asSlice()[pi]);
                eff_clip = if (isNoClip(eff_clip)) ib.rect else clipTo(eff_clip, ib.rect);
                eff_radii = ib.radii;
            }
        }
        let st_bits: u8 = 0;
        if (!id.isNone() && id.eql(hovered)) st_bits |= HOVER;
        if (!id.isNone() && id.eql(pressed)) st_bits |= PRESS;
        if (!id.isNone() && id.eql(focused)) {
            st_bits |= FOCUS;
            shown.focus_anchor = i as u32;
        }
        shown.id.push(id)?;
        shown.kind.push(d.kind.asSlice()[i])?;
        shown.presented.push(r)?;
        shown.scales.push(if (st.scale > 0.0) st.scale else 1.0)?;
        shown.scales_y.push(if (st.scale > 0.0) st.scale else 1.0)?;
        shown.clip.push(eff_clip)?;
        shown.clip_radii.push(eff_radii)?;
        shown.alpha.push(eff_alpha)?;
        shown.state.push(st_bits)?;
        shown.style.push(st)?;
    }
    // Copy canvas strokes & triangles into shown sidecars
    const cs = d.canvases.asSlice();
    const strokes = d.strokes.asSlice();
    i = 0;
    while (i < cs.len) : (i += 1) {
        let rec = cs[i];
        const ni: usize = rec.node as usize;
        if (ni < shown.alpha.len) {
            rec.alpha = shown.alpha.asSlice()[ni];
            rec.clip = shown.clip.asSlice()[ni];
        }
        const live_from: u32 = shown.live.len as u32;
        let si: usize = rec.start_idx as usize;
        const se: usize = rec.end_idx as usize;
        while (si < se && si < strokes.len) : (si += 1) {
            shown.live.push(strokes[si])?;
        }
        rec.start_idx = live_from;
        rec.end_idx = shown.live.len as u32;
        shown.lives.push(rec)?;
    }
    const ts = d.tris.asSlice();
    i = 0;
    while (i < ts.len) : (i += 1) {
        shown.tris.push(ts[i].tri)?;
        shown.tri_nodes.push(ts[i].node)?;
    }
}
