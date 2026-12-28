// Origin: Ported from _ref/blood/pkg/ui/android/android.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure Safe CP Android surface driver (`AndroidSurface<Msg>`, `AndroidViewHostState`,
// `AndroidHandleTable`, `FocusFade`, `AndroidFrameRate`, `route`, `cancel`, `visible`,
// `step`, `show`, `frame`, `requests`, `viewRequests`, and generational snapshot round-trip).
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { HostEvent, Id, NO_KEY, NO_NODE, TextRun, ThemeKind, isFiniteF32, maxF32, minF32 } from "../gpu/abi.cp";
import { FrameKind, KeyBind, NO_SLOT } from "../slab/slab.cp";
import { TextMeasurer } from "../slab/layout.cp";
import { MotionPref } from "../motion/track.cp";
import { Button } from "../view/events.cp";
import { DISABLED, VIEW_READ_ONLY, ViewDecl } from "../view/node.cp";
import { View } from "../view/builder.cp";
import { Lane, Pick } from "../routing/authority.cp";
import { PointerState } from "../routing/ephemera.cp";
import { RouteMeta, RouteNodeMark } from "../routing/projectionHit.cp";
import { encodeKeyCode, encodeModsBits } from "../routing/routes.cp";
import { A11yNode } from "../a11y.cp";
import { WindowCore } from "../window/core.cp";
import {
    EV_BLUR, EV_DOWN, EV_RESIZE, EV_SCROLL, EV_TICK, EV_UP,
    a11yEventId, buttonFromMods, decodeHostEvent, decodeImeEvent,
} from "../window/coreEvents.cp";
import { Cmds } from "../runtime/helpers.cp";
import { FrameRate, Scene } from "../runtime/stepCore.cp";
import { runLayoutPhase, stepAbortDraw, stepBegin, stepEndDraw } from "../runtime/stepLayout.cp";
import { EncodeScratch, HeadlessStepBackend, PresentPlan, encodeFrameToScratch, runPaintPhase } from "../runtime/stepPaint.cp";
import { RuntimeInput, RuntimeInputKind, isFlingCancelDown } from "../runtime/stepInput.cp";
import { StepOptions, finishPresentPhase, pumpInput, stepFrame } from "../runtime/stepPost.cp";
import {
    AndroidInsets, BACK_CANCEL, Edges, EV_ACCESS, EV_ACCESS_ACTION, EV_BACK, EV_DISPLAY_RATE,
    EV_EDGES, EV_EDITOR_DISMISS, EV_EDITOR_READY, EV_EDITOR_TAP, MAX_EDITOR_BYTES,
    REQ_BACK, REQ_BACK_PREVIEW, REQ_CAPTURE, REQ_DRAGGING, REQ_HANDLED, REQ_SNAPSHOT,
    REQ_WANTS_FRAME, REQ_WANTS_KEYBOARD, ScrollVelocity, decodeBackPreview,
    f32FromBits, f32ToBits, loadU32Le, loadU64Le, pushU32Le, pushU64Le, scrollVelocity, stripNonFinger,
} from "./view.cp";
import { ReaderAction, projectReaderScene, readerEnabledScene, scrollPageScene, visibleScene } from "./access.cp";
import { AndroidEditor, noteEditorReadyScene, overlayScene, presentedField } from "./editor.cp";

pub const MAX_TEXT_RUN_PX: f32 = 2048.0;
pub const MAX_TEXT_RUNS: usize = 262_144;
pub const MIN_DISPLAY_SCALE: f32 = 0.5;
pub const FALLBACK_DISPLAY_SCALE: f32 = 8.0;
pub const FOCUS_FADE_IN_MS: f32 = 45.0;
pub const FOCUS_FADE_OUT_MS: f32 = 150.0;
pub const MAX_FRAME_RATE_MILLI_HZ: u32 = 1_000_000;
pub const ANDROID_SNAPSHOT_MAGIC: u32 = 0x4350_414E;
pub const ANDROID_SNAPSHOT_VERSION: u32 = 1;
const SNAPSHOT_HEADER_BYTES: usize = 68;

pub fn maxTextRunDpForScale(scale: f32): f32 {
    const s: f32 = if (isFiniteF32(scale) && scale > 0.0) maxF32(scale, MIN_DISPLAY_SCALE) else FALLBACK_DISPLAY_SCALE;
    return MAX_TEXT_RUN_PX / s;
}
fn displayMaxTextRunDp(handle: u64, scale: f32?): f32 {
    if (handle == 0) return MAX_TEXT_RUN_PX;
    if (sc := scale) return maxTextRunDpForScale(sc);
    return MAX_TEXT_RUN_PX / FALLBACK_DISPLAY_SCALE;
}

pub enum AndroidFrameRate {
    Auto, Low, Normal, High, Fixed: f32,
    static fn fixed(hz: f32): AndroidFrameRate { return AndroidFrameRate{ .Fixed = hz }; }
}
pub struct EncodedFrameRate {
    kind: u32 = 0, milli_hz: u32 = 0,
    fn eql(o: EncodedFrameRate): bool { return _.kind == o.kind && _.milli_hz == o.milli_hz; }
}
pub fn encodeFrameRate(rate: AndroidFrameRate): EncodedFrameRate {
    switch (rate) {
        .Auto => return EncodedFrameRate{ kind: 0, milli_hz: 0 },
        .Low => return EncodedFrameRate{ kind: 1, milli_hz: 0 },
        .Normal => return EncodedFrameRate{ kind: 2, milli_hz: 0 },
        .High => return EncodedFrameRate{ kind: 3, milli_hz: 0 },
        .Fixed hz => {
            if (!isFiniteF32(hz) || !(hz > 0.0)) return EncodedFrameRate{};
            if (hz >= 1000.0) return EncodedFrameRate{ kind: 4, milli_hz: MAX_FRAME_RATE_MILLI_HZ };
            const milli: u32 = @round(hz * 1000.0) as u32;
            if (milli == 0) return EncodedFrameRate{};
            return EncodedFrameRate{ kind: 4, milli_hz: if (milli > MAX_FRAME_RATE_MILLI_HZ) MAX_FRAME_RATE_MILLI_HZ else milli };
        },
    }
}

pub struct FontAssetBind { handle: u64 = 0, face: u8 = 0, weight: u16 = 0, italic: bool = false, path_off: usize = 0, path_len: usize = 0 }

/// Pure Safe CP representation of Android `WindowHost` + `AndroidViewHost` callbacks.
pub struct AndroidViewHostState {
    display_scale: f32? = null, wake_delay_ns: i64 = -1, frame_rate_kind: u32 = 0, frame_rate_milli: u32 = 0,
    present_count: u64 = 0, a11y_update_count: u64 = 0, last_max_run_dp: f32 = MAX_TEXT_RUN_PX,
    last_run_count: usize = 0, last_quad_count: usize = 0,
    font_binds: ManagedVec<FontAssetBind>, font_paths: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): AndroidViewHostState {
        return AndroidViewHostState{ font_binds: ManagedVec<FontAssetBind>.init(alloc), font_paths: OwnedBytes.init(alloc) };
    }
    fn setDisplayScale(*_, scale: f32?) { _.display_scale = scale; }
    fn queryDisplayScale(handle: u64): f32? { return if (handle == 0) null else _.display_scale; }
    fn setWakeDelay(*_, handle: u64, delay_ns: i64) { if (handle != 0) _.wake_delay_ns = delay_ns; }
    fn setFrameRate(*_, handle: u64, kind: u32, milli_hz: u32) { if (handle != 0) { _.frame_rate_kind = kind; _.frame_rate_milli = milli_hz; } }
    fn bindFont(*_, handle: u64, face: u8, path: []const u8, weight: u16, italic: bool): bool ! RaiiColError {
        if (handle == 0 || weight > 1000 || path.len == 0) return false;
        const off = _.font_paths.len; _.font_paths.appendSlice(path)?;
        _.font_binds.push(FontAssetBind{ handle: handle, face: face, weight: weight, italic: italic, path_off: off, path_len: path.len })?;
        return true;
    }
    fn deinit(*_) { _.font_binds.~init(); _.font_paths.~init(); }
    ~init() { _.deinit(); }
}
pub fn bindFontAsset(host: *AndroidViewHostState, handle: u64, face: u8, path: []const u8, weight: u16, italic: bool): bool ! RaiiColError {
    return host.bindFont(handle, face, path, weight, italic);
}

struct HandleSlot { active: bool = false, gen: u32 = 1 }
/// Opaque non-zero generational handle table `(gen << 32) | (slot + 1)` matching `CapAndroidApp.h`.
pub struct AndroidHandleTable {
    slots: [64]HandleSlot = [HandleSlot{}; 64], live_count: usize = 0,
    static fn init(): AndroidHandleTable { return AndroidHandleTable{}; }
    fn open(*_): u64 {
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (!_.slots[i].active) {
                _.slots[i].active = true; if (_.slots[i].gen == 0) _.slots[i].gen = 1; _.live_count += 1;
                return ((_.slots[i].gen as u64) << 32) | ((i as u64) + 1);
            }
        }
        return 0;
    }
    fn resolve(handle: u64): usize? {
        const slot1: u64 = handle & 0xFFFF_FFFF; const gen: u32 = (handle >> 32) as u32;
        if (slot1 == 0 || slot1 > 64 || gen == 0) return null;
        const idx: usize = (slot1 - 1) as usize;
        return if (_.slots[idx].active && _.slots[idx].gen == gen) idx else null;
    }
    fn isLive(handle: u64): bool { return _.resolve(handle) != null; }
    fn close(*_, handle: u64): bool {
        const idx = _.resolve(handle) ?? return false;
        _.slots[idx].active = false;
        _.slots[idx].gen = if (_.slots[idx].gen == 0xFFFF_FFFF) 1 else (_.slots[idx].gen + 1);
        _.live_count -= 1; return true;
    }
}

/// Material 3 linear 45 ms in / 150 ms out keyboard-focus state-layer fade tracker.
pub struct FocusFade {
    active_id: Id = NO_KEY, active_alpha: f32 = 0.0, leaving_id: Id = NO_KEY, leaving_alpha: f32 = 0.0,
    last_ns: u64 = 0, has_time: bool = false,
    fn busy(): bool { return (!_.active_id.isNone() && _.active_alpha < 1.0) || (!_.leaving_id.isNone() && _.leaving_alpha > 0.0); }
    fn advance(*_, cur_id: Id, now_ns: u64, scale: f32) {
        if (!isFiniteF32(scale) || scale <= 0.0) {
            _.active_id = cur_id; _.active_alpha = if (cur_id.isNone()) 0.0 else 1.0;
            _.leaving_id = NO_KEY; _.leaving_alpha = 0.0; _.last_ns = now_ns; _.has_time = true; return;
        }
        const dt_ms: f32 = if (_.has_time && now_ns > _.last_ns) @floatCast(((now_ns - _.last_ns) as f64) / 1_000_000.0) else 0.0;
        _.last_ns = now_ns; _.has_time = true;
        if (!_.leaving_id.isNone()) {
            const next = _.leaving_alpha - dt_ms / (FOCUS_FADE_OUT_MS * scale);
            if (next <= 0.0) { _.leaving_id = NO_KEY; _.leaving_alpha = 0.0; } else { _.leaving_alpha = next; }
        }
        if (cur_id.eql(_.active_id)) {
            if (!_.active_id.isNone() && _.active_alpha < 1.0) _.active_alpha = minF32(1.0, _.active_alpha + dt_ms / (FOCUS_FADE_IN_MS * scale));
            return;
        }
        const old_id = _.active_id; const old_alpha = _.active_alpha;
        const start_alpha: f32 = if (!cur_id.isNone() && cur_id.eql(_.leaving_id)) _.leaving_alpha else 0.0;
        if (!old_id.isNone() && old_alpha > 0.0) { _.leaving_id = old_id; _.leaving_alpha = old_alpha; }
        else if (cur_id.eql(_.leaving_id)) { _.leaving_id = NO_KEY; _.leaving_alpha = 0.0; }
        _.active_id = cur_id; _.active_alpha = start_alpha;
    }
}

pub fn cancelScene(comptime Msg: type, w: *Scene<Msg>) {
    w.eph.held_field_tap = null;
    if (w.eph.pointer.isTouches()) w.eph.pointer = PointerState.Away;
    const cp = w.eph.pressTo(NO_KEY); const cg = w.eph.input_grip != null;
    if (cg) { w.eph.input_grip = null; w.input_down_passed.clearRetainingCapacity(); }
    if (cp || cg) w.pending = FrameKind.join(w.pending, FrameKind.Paint);
}
fn clearHeldTouch(comptime Msg: type, w: *Scene<Msg>) {
    w.eph.held_field_tap = null;
    if (w.eph.pointer.isTouches() && !w.hasPointerCapture() && w.eph.press.isNone()) {
        w.eph.pointer = PointerState.Away; w.eph.grip = null; w.eph.grip_serial = 0;
    }
}
fn holdTouchFocus(comptime Msg: type, w: *Scene<Msg>, ev: HostEvent): bool {
    if (ev.kind != EV_DOWN || buttonFromMods(ev.mods) != Button.Left || w.hasPointerCapture() || w.eph.input_hover != null) return false;
    const x: f32 = (ev.a as f32) / 16.0; const y: f32 = (ev.b as f32) / 16.0;
    if (isFlingCancelDown(Msg, w, x, y, if (ev.t_ns != 0) ev.t_ns else w.now_ns)) return false;
    let hold_field: Pick? = null;
    if (p := w.pick(Lane.Control, x, y)) {
        if (ev.mods != 0) return false;
        const id = Id{ bits: p.target.owner.key };
        if (presentedField(Msg, w, id) == null || w.dragRectFor(id.bits) != null || w.inputRectFor(id.bits) != null) return false;
        hold_field = p;
    } else if (w.eph.focus.isNone() && w.eph.input_focused == null) return false;
    w.eph.input_clicks.reset();
    if (w.eph.pressTo(NO_KEY)) w.pending = FrameKind.join(w.pending, FrameKind.Paint);
    w.eph.pointer = PointerState{ .Touches = 0 };
    if (isFiniteF32(x) && isFiniteF32(y)) { w.eph.pointer_x = x; w.eph.pointer_y = y; }
    w.eph.held_field_tap = hold_field; return true;
}
enum HeldFieldTapUp: u8 { Pass = 0, Cancel = 1, Focus = 2 }
fn takeHeldFieldTapUp(comptime Msg: type, w: *Scene<Msg>, ev: HostEvent): HeldFieldTapUp {
    if (ev.kind != EV_UP || buttonFromMods(ev.mods) != Button.Left) return HeldFieldTapUp.Pass;
    const down = w.eph.held_field_tap ?? return HeldFieldTapUp.Pass;
    if (w.hasPointerCapture() || !w.eph.press.isNone()) { w.eph.held_field_tap = null; return HeldFieldTapUp.Pass; }
    let ok_tap = false;
    if (presentedField(Msg, w, Id{ bits: down.target.owner.key }) != null) {
        if (up := w.pick(Lane.Control, (ev.a as f32) / 16.0, (ev.b as f32) / 16.0)) { if (down.target.eql(up.target)) ok_tap = true; }
    }
    if (ok_tap) { clearHeldTouch(Msg, w); return HeldFieldTapUp.Focus; }
    w.eph.held_field_tap = null; return HeldFieldTapUp.Cancel;
}
fn shouldBlurOnTapUp(comptime Msg: type, w: &Scene<Msg>, ev: HostEvent): bool {
    return ev.kind == EV_UP && buttonFromMods(ev.mods) == Button.Left && w.eph.pointer.isTouches()
        && w.eph.held_field_tap == null && w.eph.grip == null && w.eph.press.isNone()
        && !w.hasPointerCapture() && (!w.eph.focus.isNone() || w.eph.input_focused != null);
}
fn hostEventToRuntimeInput(ev: HostEvent, px: f32, py: f32, payload: []const u8): RuntimeInput? {
    if (ev.kind == 15 || ev.kind == 16) {
        const d = decodeImeEvent(ev, payload) ?? return null;
        return if (ev.kind == 15) RuntimeInput{ kind: RuntimeInputKind.Preedit, text: d.text, cursor_start: d.cursor_start, cursor_end: d.cursor_end, now_ns: d.time_ns }
            else RuntimeInput{ kind: RuntimeInputKind.Commit, text: d.text, composed: d.composed, now_ns: d.time_ns };
    }
    const d = decodeHostEvent(ev, px, py) ?? return null;
    switch (d.kind) {
        .Tick => return RuntimeInput{ kind: RuntimeInputKind.Tick, now_ns: d.time_ns },
        .Resize => return RuntimeInput{ kind: RuntimeInputKind.Resize, width: d.x, height: d.y, now_ns: d.time_ns },
        .Move => return RuntimeInput{ kind: RuntimeInputKind.Move, x: d.x, y: d.y, mods: d.mods, now_ns: d.time_ns },
        .Down => return RuntimeInput{ kind: RuntimeInputKind.Down, x: d.x, y: d.y, button: d.button, mods: d.mods, now_ns: d.time_ns },
        .Up => return RuntimeInput{ kind: RuntimeInputKind.Up, x: d.x, y: d.y, button: d.button, mods: d.mods, now_ns: d.time_ns },
        .Wheel => return RuntimeInput{ kind: RuntimeInputKind.Wheel, x: d.x, y: d.y, dx: d.dx, dy: d.dy, phase: d.phase, momentum_phase: d.momentum_phase, precise: d.precise, mods: d.mods, now_ns: d.time_ns },
        .Key => return RuntimeInput{ kind: RuntimeInputKind.Key, key: d.key, mods: d.mods, now_ns: d.time_ns },
        .Cancel => return RuntimeInput{ kind: RuntimeInputKind.Cancel, now_ns: d.time_ns },
        .Activate => return RuntimeInput{ kind: RuntimeInputKind.Activate, id: d.target, now_ns: d.time_ns },
        .FocusTarget => return RuntimeInput{ kind: RuntimeInputKind.Focus, id: d.target, now_ns: d.time_ns },
        .VoiceTarget => return RuntimeInput{ kind: RuntimeInputKind.Voice, id: d.target, now_ns: d.time_ns },
        else => return null,
    }
}

fn syncAndroidViewDecl(comptime Msg: type, vd: &ViewDecl, w: *Scene<Msg>): void ! RaiiColError {
    w.slab.decl.clear(); w.live_meta.clear();
    let si: usize = 1;
    while (si < vd.styles.len) : (si += 1) { * = w.slab.decl.internStyle(NO_SLOT, vd.styles.buf[si])?; }
    if (vd.len() > 0) {
        w.slab.decl.id.appendSlice(vd.id.asSlice())?; w.slab.decl.kind.appendSlice(vd.kind.asSlice())?;
        w.slab.decl.w.appendSlice(vd.w.asSlice())?; w.slab.decl.h.appendSlice(vd.h.asSlice())?;
        w.slab.decl.gap.appendSlice(vd.gap.asSlice())?; w.slab.decl.parent.appendSlice(vd.parent.asSlice())?;
        w.slab.decl.end_idx.appendSlice(vd.end_idx.asSlice())?; w.slab.decl.style.appendSlice(vd.style.asSlice())?;
        w.slab.decl.justify.appendSlice(vd.justify.asSlice())?;
        w.slab.decl.min_w.appendSlice(vd.min_w.asSlice())?; w.slab.decl.max_w.appendSlice(vd.max_w.asSlice())?;
        w.slab.decl.min_h.appendSlice(vd.min_h.asSlice())?; w.slab.decl.max_h.appendSlice(vd.max_h.asSlice())?;
        w.slab.decl.snap.appendSlice(vd.snap.asSlice())?; w.slab.decl.pad.appendSlice(vd.pad.asSlice())?;
        w.slab.decl.msg.appendSlice(vd.msg.asSlice())?;
        w.slab.decl.text_at.appendSlice(vd.text_at.asSlice())?; w.slab.decl.text_len.appendSlice(vd.text_len.asSlice())?;
        w.slab.decl.font.appendSlice(vd.font.asSlice())?;
    }
    if (vd.bytes.len > 0) w.slab.decl.bytes.appendSlice(vd.bytes.asSlice())?;
    w.slab.decl.has_routes = vd.has_routes; w.slab.decl.has_overlay = vd.has_overlay;
    let ki: usize = 0;
    while (ki < vd.keys.len) : (ki += 1) {
        const vk = vd.keys.buf[ki];
        w.slab.decl.keys.push(KeyBind{ key_code: encodeKeyCode(vk.key), mods: encodeModsBits(vk.mods), msg: vk.msg, id: vk.id, scope: vk.scope, owner: vk.owner })?;
    }
    let mi: usize = 0;
    while (mi < vd.marks.len) : (mi += 1) {
        const vm = vd.marks.buf[mi];
        const is_f = vm.multiline_field || vm.has_field_label; const ro = (vm.flags & VIEW_READ_ONLY) != 0;
        if ((vm.flags & DISABLED) != 0 || vm.draggable || vm.input_mask != 0 || vm.right_click != null || is_f || ro) {
            w.live_meta.insertSorted(RouteNodeMark{ node: vm.node, flags: vm.flags, draggable: vm.draggable, input_mask: vm.input_mask, right_click: vm.right_click, is_field: is_f, read_only: ro })?;
        }
    }
}

pub struct RestoredSurfaceMeta {
    handle_gen: u32 = 1, insets: AndroidInsets = AndroidInsets{}, pixel_scale: f32 = 1.0,
    focused: Id = NO_KEY, reader_active: bool = false, frame_rate: AndroidFrameRate = AndroidFrameRate.Auto,
}

/// One retained Android surface bridging `Scene<Msg>` and `WindowCore` to `ANativeActivity`/`CapView`.
pub struct AndroidSurface<Msg> {
    alloc: std.mem.Allocator, scene: Scene<Msg>, core: WindowCore, scratch: EncodeScratch,
    backend: HeadlessStepBackend, measurer: TextMeasurer = TextMeasurer.outlineDefault(),
    opts: StepOptions = StepOptions.standard(), insets: AndroidInsets = AndroidInsets{}, edges: Edges = Edges{},
    focus_fade: FocusFade = FocusFade{}, overlaid: bool = false, platform_semantics: bool = true,
    path_breaks: bool = true, unshown: bool = false, reader_active: bool = false,
    back_enabled: bool = false, back_preview_enabled: bool = false, capture_requested: bool = false,
    stop_fling_requested: bool = false, frame_rate_mode: AndroidFrameRate = AndroidFrameRate.Auto,
    last_a11y_focus: Id = NO_KEY, last_back_phase: u32 = BACK_CANCEL, last_back_progress: f32 = 0.0,
    last_back_edge: i32 = -1, last_velocity: ScrollVelocity = ScrollVelocity{},
    expanded_runs: ManagedVec<TextRun>, expanded_text: OwnedBytes, visible_a11y: ManagedVec<A11yNode>,
    handle_gen: u32 = 1,

    static fn open(alloc: std.mem.Allocator, capacity: usize, theme: ThemeKind): AndroidSurface<Msg> ! RaiiColError {
        let scene = Scene<Msg>.open(alloc, capacity, 1.0, 1.0)?;
        let ok_sc = false; defer if (!ok_sc) scene.~init();
        let core = WindowCore.init(alloc, theme)?;
        let ok_co = false; defer if (!ok_co) core.~init();
        let scratch = EncodeScratch.init(alloc, theme)?;
        let ok_en = false; defer if (!ok_en) scratch.~init();
        core.disableGhostImages();
        scene.escape_keeps_pointer_focus = true;
        scene.slab.shown.rotation_supported = true; scene.slab.prev.rotation_supported = true;
        scene.slab.shown.snap_scaled_text_origin = true; scene.slab.prev.snap_scaled_text_origin = true;
        scene.slab.shown.focus_state_layer = true; scene.slab.prev.focus_state_layer = true;
        ok_sc = true; ok_co = true; ok_en = true;
        return AndroidSurface<Msg>{
            alloc: alloc, scene: move scene, core: move core, scratch: move scratch,
            backend: HeadlessStepBackend.init(alloc, true),
            expanded_runs: ManagedVec<TextRun>.init(alloc), expanded_text: OwnedBytes.init(alloc),
            visible_a11y: ManagedVec<A11yNode>.init(alloc),
        };
    }

    fn setInsets(*_, insets: AndroidInsets): bool {
        const clean = insets.sanitize();
        if (_.insets.eql(clean)) return false;
        _.insets = clean; return true;
    }
    fn applyDisplayScale(*_, scale: f32?) { if (sc := scale) _.scene.setPixelScale(sc); }
    fn setFrameRate(*_, rate: AndroidFrameRate) {
        _.frame_rate_mode = rate;
        switch (rate) { .Fixed hz => _.scene.setFrameRate(FrameRate{ .Fixed = hz }), else => _.scene.setFrameRate(FrameRate.Auto) }
    }
    fn cancel(*_) { cancelScene(Msg, *_.scene); }
    fn hasUnshown(): bool { return _.unshown; }

    fn route(
        *_, comptime App: type, app: *App, ev: HostEvent, payload: []const u8,
        on_fn: fn (*App, Msg, *Cmds<Msg>) void ! RaiiColError,
        refresh_draw_fn: (fn (&App, *Scene<Msg>) void ! RaiiColError)?,
    ): void ! RaiiColError {
        if (ev.kind == EV_DISPLAY_RATE) {
            _.scene.setDisplayHz(if (ev.a > 0) ((ev.a as f32) / 1000.0) else 0.0, if (ev.b > 0) ((ev.b as f32) / 1000.0) else 0.0);
            return;
        }
        if (ev.kind == EV_EDITOR_READY) { noteEditorReadyScene(Msg, *_.scene, ev); return; }
        if (ev.kind == EV_EDITOR_DISMISS) {
            const id = a11yEventId(ev);
            if (!id.isNone() && _.scene.focused().eql(id)) {
                * = pumpInput(App, Msg, *_.scene, app, RuntimeInput{ kind: RuntimeInputKind.Focus, id: NO_KEY, now_ns: ev.t_ns }, on_fn, refresh_draw_fn)?;
            }
            return;
        }
        if (ev.kind == EV_EDITOR_TAP) return;
        if (ev.kind == EV_EDGES) { if (ed := Edges.decode(payload)) { _.edges = ed; if (_.setInsets(ed.combined())) _.scene.invalidate(); } return; }
        if (ev.kind == EV_BACK) {
            if (bp := decodeBackPreview(ev)) {
                _.last_back_phase = bp.phase; _.last_back_progress = bp.progress; _.last_back_edge = bp.edge;
                _.scene.pending = FrameKind.join(_.scene.pending, FrameKind.Paint);
            }
            return;
        }
        if (ev.kind == EV_ACCESS) { _.reader_active = _.readerEnabled(ev)?; return; }
        if (ev.kind == EV_ACCESS_ACTION) { * = _.scrollPage(ev); return; }

        const cev = stripNonFinger(ev);
        if (cev.kind == EV_SCROLL) _.last_velocity = scrollVelocity(payload);
        if (cev.t_ns > 0 && _.scene.now_ns == 0) _.scene.rebaseClock(cev.t_ns);
        if (cev.kind == EV_TICK && cev.t_ns < _.scene.now_ns) return;
        if (cev.kind == EV_BLUR) clearHeldTouch(Msg, *_.scene);
        if (cev.kind == EV_RESIZE || cev.kind == EV_SCROLL) {
            clearHeldTouch(Msg, *_.scene);
            if (_.scene.hasPointerCapture()) {
                * = pumpInput(App, Msg, *_.scene, app, RuntimeInput{ kind: RuntimeInputKind.Cancel, now_ns: cev.t_ns }, on_fn, refresh_draw_fn)?;
                if (_.scene.quit) return;
            } else { cancelScene(Msg, *_.scene); }
        }
        if (holdTouchFocus(Msg, *_.scene, cev)) return;
        if (cev.kind == EV_DOWN && buttonFromMods(cev.mods) == Button.Left) clearHeldTouch(Msg, *_.scene);
        const tap_up = takeHeldFieldTapUp(Msg, *_.scene, cev);
        if (tap_up == HeldFieldTapUp.Focus) {
            if (di := hostEventToRuntimeInput(HostEvent{ kind: EV_DOWN, mods: 0, a: cev.a, b: cev.b, t_ns: cev.t_ns }, _.scene.eph.pointer_x, _.scene.eph.pointer_y, "")) {
                * = pumpInput(App, Msg, *_.scene, app, di, on_fn, refresh_draw_fn)?;
            }
            if (!_.scene.quit) {
                if (ui := hostEventToRuntimeInput(cev, _.scene.eph.pointer_x, _.scene.eph.pointer_y, "")) * = pumpInput(App, Msg, *_.scene, app, ui, on_fn, refresh_draw_fn)?;
            }
            return;
        }
        const blur_tap = (tap_up == HeldFieldTapUp.Pass) && shouldBlurOnTapUp(Msg, &_.scene, cev);
        if (ri := hostEventToRuntimeInput(cev, _.scene.eph.pointer_x, _.scene.eph.pointer_y, payload)) * = pumpInput(App, Msg, *_.scene, app, ri, on_fn, refresh_draw_fn)?;
        if (blur_tap || tap_up == HeldFieldTapUp.Cancel) clearHeldTouch(Msg, *_.scene);
        if (blur_tap && !_.scene.quit) * = pumpInput(App, Msg, *_.scene, app, RuntimeInput{ kind: RuntimeInputKind.Focus, id: NO_KEY, now_ns: cev.t_ns }, on_fn, refresh_draw_fn)?;
    }

    fn syncFocusFade(*_): void ! RaiiColError {
        if (!_.scene.slab.shown.focus_state_layer) return;
        const anchor = _.scene.slab.shown.focus_anchor;
        const cur_id: Id = if (anchor != NO_NODE && (anchor as usize) < _.scene.slab.shown.id.len) _.scene.slab.shown.id.buf[anchor as usize] else NO_KEY;
        const scale: f32 = if (_.scene.motion.pref != MotionPref.Full) 0.0 else _.scene.slab.decl.focus_fade_scale;
        _.focus_fade.advance(cur_id, _.scene.now_ns, scale);
        let fade_anchor: u32 = NO_NODE; let fade_alpha: f32 = 0.0;
        if (!_.focus_fade.leaving_id.isNone() && _.focus_fade.leaving_alpha > 0.0) {
            if (node := _.scene.slab.decl.find(_.focus_fade.leaving_id)) {
                const ix: usize = node as usize;
                if (ix < (_.scene.slab.shown.exiting_from as usize) && ix < _.scene.slab.shown.id.len
                    && _.scene.slab.shown.id.buf[ix].eql(_.focus_fade.leaving_id) && node != anchor) { fade_anchor = node; fade_alpha = _.focus_fade.leaving_alpha; }
            }
            if (fade_anchor == NO_NODE) { _.focus_fade.leaving_id = NO_KEY; _.focus_fade.leaving_alpha = 0.0; }
        }
        const want_alpha: f32 = if (cur_id.isNone()) 1.0 else _.focus_fade.active_alpha;
        if (_.scene.slab.shown.focus_layer_alpha != want_alpha || _.scene.slab.shown.focus_fade_anchor != fade_anchor || _.scene.slab.shown.focus_fade_alpha != fade_alpha) {
            _.scene.slab.shown.focus_layer_alpha = want_alpha; _.scene.slab.shown.focus_fade_anchor = fade_anchor; _.scene.slab.shown.focus_fade_alpha = fade_alpha;
            * = encodeFrameToScratch(&_.scene.slab.decl, &_.scene.slab.shown, &_.scene.live_boxes, *_.scratch)?;
        }
    }

    fn step(*_, comptime App: type, app: &App, draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError, host: &AndroidViewHostState, handle: u64): PresentPlan ! RaiiColError {
        _.applyDisplayScale(host.queryDisplayScale(handle));
        if (_.focus_fade.busy() && _.scene.now_ns != _.focus_fade.last_ns) _.scene.pending = FrameKind.join(_.scene.pending, FrameKind.Paint);
        const plan = stepFrame(App, Msg, *_.scene, app, draw_fn, &_.measurer, _.opts, *_.scratch, *_.backend)?;
        if (plan.painted) _.unshown = true;
        _.syncFocusFade()?; return plan;
    }
    fn stepWithView(*_, comptime App: type, app: &App, view: *View<Msg>, draw_view_fn: fn (&App, *View<Msg>) void ! RaiiColError, host: &AndroidViewHostState, handle: u64): PresentPlan ! RaiiColError {
        _.applyDisplayScale(host.queryDisplayScale(handle));
        if (_.focus_fade.busy() && _.scene.now_ns != _.focus_fade.last_ns) _.scene.pending = FrameKind.join(_.scene.pending, FrameKind.Paint);
        const ctx = stepBegin(Msg, *_.scene)?;
        if (ctx.needsDraw()) {
            let drawn = false; defer if (!drawn) stepAbortDraw(Msg, *_.scene, ctx.kind);
            view.window = _.scene.routing.window; view.vw = _.scene.slab.viewport_w; view.vh = _.scene.slab.viewport_h;
            view.now_ns = _.scene.now_ns; view.hovered = _.scene.eph.hover;
            view.begin()?; draw_view_fn(app, view)?;
            syncAndroidViewDecl(Msg, &view.decl, *_.scene)?;
            _.scene.live_msgs.clearRetainingCapacity(); if (view.msgs.len > 0) _.scene.live_msgs.appendSlice(view.msgs.asSlice())?;
            _.scene.live_fields.clearRetainingCapacity(); if (view.fields.len > 0) _.scene.live_fields.appendSlice(view.fields.asSlice())?;
            _.scene.live_field_stops.clearRetainingCapacity(); if (view.field_stops.len > 0) _.scene.live_field_stops.appendSlice(view.field_stops.asSlice())?;
            _.scene.live_memo_state.reads_viewport = view.reads_viewport; _.scene.live_memo_state.reads_hover = view.reads_hover;
            _.scene.live_memo_state.hovered = view.hovered; _.scene.live_memo_state.edit_gen = view.edit_gen;
            drawn = true; stepEndDraw(Msg, *_.scene, ctx.kind)?;
        }
        const lo = runLayoutPhase(Msg, *_.scene, ctx.kind, &_.measurer, _.opts.layout_mode)?;
        const is_build = switch (ctx.kind) { .Rebuild _ => true, else => false };
        const po = runPaintPhase(Msg, *_.scene, ctx.kind, ctx, is_build, lo.ran, false, _.opts.projects_paint, !(_.opts.encode_gpu && !_.opts.defer_encode), *_.scratch)?;
        const plan = finishPresentPhase(Msg, *_.scene, ctx.kind, ctx, lo, po, *_.backend)?;
        if (plan.painted) _.unshown = true;
        _.syncFocusFade()?; return plan;
    }
    fn overlay(*_, id: Id): bool { return overlayScene(Msg, &_.scene, *_.scratch.fb, id, *_.overlaid); }

    fn show(*_, host: *AndroidViewHostState, handle: u64): bool ! RaiiColError {
        const was_overlaid = _.overlaid; _.overlaid = false;
        const has_frame = _.unshown;
        if ((!was_overlaid || !_.scene.platform_editor_drawn.eql(_.scene.focused())) && !_.scene.platform_editor_drawn.isNone()) {
            _.scene.platform_editor_drawn = NO_KEY; if (!has_frame) _.scene.invalidate();
        }
        if (!has_frame) return false;
        _.unshown = false;
        if (_.platform_semantics) {
            visibleScene(Msg, &_.scene, *_.visible_a11y)?; _.last_a11y_focus = _.scene.eph.focus;
            if (handle != 0) host.a11y_update_count += 1;
        }
        const max_dp = displayMaxTextRunDp(handle, host.queryDisplayScale(handle));
        _.expanded_runs.clearRetainingCapacity();
        const runs = _.scratch.fb.runs.asSlice(); const cap_r = if (runs.len < MAX_TEXT_RUNS) runs.len else MAX_TEXT_RUNS;
        let ri: usize = 0; while (ri < cap_r) : (ri += 1) { _.expanded_runs.push(runs[ri])?; }
        if (handle != 0) {
            host.present_count += 1; host.last_max_run_dp = max_dp;
            host.last_run_count = _.expanded_runs.len; host.last_quad_count = _.scratch.fb.quads.len;
        }
        return true;
    }
    fn frame(*_, comptime App: type, app: &App, draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError, host: *AndroidViewHostState, handle: u64): PresentPlan ! RaiiColError {
        const plan = _.step(App, app, draw_fn, host, handle)?; * = _.show(host, handle)?; return plan;
    }

    fn requests(editor_bytes: u32, dirty: bool): u32 {
        const capped = if (editor_bytes > MAX_EDITOR_BYTES) MAX_EDITOR_BYTES else editor_bytes;
        let flags: u32 = if (_.scene.wantsFrame() || _.focus_fade.busy()) REQ_WANTS_FRAME else 0;
        if (capped > 0) flags |= REQ_WANTS_KEYBOARD | (capped << 8);
        if (dirty) flags |= REQ_SNAPSHOT;
        if (_.scene.isDragging()) flags |= REQ_DRAGGING;
        if (_.scene.key_handled && !_.scene.quit) flags |= REQ_HANDLED;
        if (_.back_preview_enabled) flags |= REQ_BACK_PREVIEW else if (_.back_enabled) flags |= REQ_BACK;
        if (_.capture_requested || _.stop_fling_requested) flags |= REQ_CAPTURE;
        return flags;
    }
    fn nextWakeDelayNs(): i64 {
        if (_.scene.wantsFrameNow() || _.focus_fade.busy()) return 0;
        const due = _.scene.nextDeadlineNs() ?? return -1;
        const now = _.scene.now_ns;
        if (now == 0 || due <= now) return 0;
        const rem = due - now;
        if (rem < 1_000_000) return 0;
        return if (rem > 0x7FFF_FFFF_FFFF_FFFF) std.math.maxInt(i64) else (rem as i64);
    }
    fn viewRequests(host: *AndroidViewHostState, handle: u64, editor_bytes: u32, dirty: bool): u32 {
        let flags = _.requests(editor_bytes, dirty);
        const delay = _.nextWakeDelayNs();
        if (delay > 0) flags &= 0xFFFF_FFFF ^ REQ_WANTS_FRAME;
        const rate = encodeFrameRate(_.frame_rate_mode);
        host.setWakeDelay(handle, delay); host.setFrameRate(handle, rate.kind, rate.milli_hz);
        return flags;
    }

    fn readerEnabled(*_, ev: HostEvent): bool ! RaiiColError {
        const on = readerEnabledScene(Msg, *_.scene, *_.platform_semantics, ev)?;
        _.reader_active = on;
        return on;
    }
    fn scrollPage(*_, ev: HostEvent): bool { return scrollPageScene(Msg, *_.scene, ev); }
    fn projectReader(*_, actions: []const ReaderAction): OwnedBytes ! RaiiColError { return projectReaderScene(Msg, _.alloc, &_.scene, actions); }
    fn visible(*_, out_nodes: *ManagedVec<A11yNode>): void ! RaiiColError { return visibleScene(Msg, &_.scene, out_nodes); }
    fn writeEditor(*_, editor: &AndroidEditor, id: Id, out: []u8): usize { return editor.writeForScene(Msg, &_.scene, id, out); }

    fn encodeSnapshot(alloc: std.mem.Allocator, app_payload: []const u8): OwnedBytes ! RaiiColError {
        let out = OwnedBytes.init(alloc); let ok = false; defer if (!ok) out.~init();
        out.reserve(SNAPSHOT_HEADER_BYTES + app_payload.len)?;
        pushU32Le(*out, ANDROID_SNAPSHOT_MAGIC)?; pushU32Le(*out, ANDROID_SNAPSHOT_VERSION)?;
        pushU32Le(*out, _.handle_gen)?; pushU32Le(*out, if (_.reader_active) 1 else 0)?;
        pushU32Le(*out, f32ToBits(_.insets.left))?; pushU32Le(*out, f32ToBits(_.insets.top))?;
        pushU32Le(*out, f32ToBits(_.insets.right))?; pushU32Le(*out, f32ToBits(_.insets.bottom))?;
        pushU32Le(*out, f32ToBits(_.scene.eph.pixel_scale))?;
        const rate = encodeFrameRate(_.frame_rate_mode);
        pushU32Le(*out, rate.kind)?; pushU32Le(*out, rate.milli_hz)?; pushU32Le(*out, app_payload.len as u32)?;
        pushU64Le(*out, _.scene.focused().bits)?; pushU64Le(*out, _.scene.now_ns)?;
        pushU32Le(*out, if (_.back_preview_enabled) 2 else if (_.back_enabled) 1 else 0)?;
        if (app_payload.len > 0) out.appendSlice(app_payload)?;
        ok = true; return out;
    }
    fn restoreSnapshot(*_, data: []const u8, out_app_payload: *OwnedBytes): RestoredSurfaceMeta? ! RaiiColError {
        out_app_payload.clearRetainingCapacity();
        if (data.len < SNAPSHOT_HEADER_BYTES || loadU32Le(data, 0) != ANDROID_SNAPSHOT_MAGIC || loadU32Le(data, 4) != ANDROID_SNAPSHOT_VERSION) return null;
        const hgen = loadU32Le(data, 8); const rflag = loadU32Le(data, 12) != 0;
        const ins = AndroidInsets.init(f32FromBits(loadU32Le(data, 16)), f32FromBits(loadU32Le(data, 20)), f32FromBits(loadU32Le(data, 24)), f32FromBits(loadU32Le(data, 28))).sanitize();
        const sc = f32FromBits(loadU32Le(data, 32));
        const rkind = loadU32Le(data, 36); const rmilli = loadU32Le(data, 40); const plen: usize = loadU32Le(data, 44) as usize;
        const foc = Id{ bits: loadU64Le(data, 48) }; const saved_ns = loadU64Le(data, 56); const bmode = loadU32Le(data, 64);
        if (data.len - SNAPSHOT_HEADER_BYTES != plen) return null;
        if (plen > 0) out_app_payload.appendSlice(data[SNAPSHOT_HEADER_BYTES .. data.len])?;
        _.handle_gen = if (hgen == 0) 1 else hgen; _.insets = ins; _.reader_active = rflag;
        if (isFiniteF32(sc) && sc > 0.0) _.scene.setPixelScale(sc);
        _.scene.now_ns = saved_ns; _.back_enabled = bmode == 1; _.back_preview_enabled = bmode == 2;
        let rate = AndroidFrameRate.Auto;
        if (rkind == 1) rate = AndroidFrameRate.Low else if (rkind == 2) rate = AndroidFrameRate.Normal
        else if (rkind == 3) rate = AndroidFrameRate.High else if (rkind == 4 && rmilli > 0) rate = AndroidFrameRate.fixed((rmilli as f32) / 1000.0);
        _.setFrameRate(rate);
        return RestoredSurfaceMeta{ handle_gen: _.handle_gen, insets: ins, pixel_scale: _.scene.eph.pixel_scale, focused: foc, reader_active: rflag, frame_rate: rate };
    }
    fn deinit(*_) { _.scene.~init(); _.core.~init(); _.scratch.~init(); _.backend.~init(); _.expanded_runs.~init(); _.expanded_text.~init(); _.visible_a11y.~init(); }
    ~init() { _.deinit(); }
}
