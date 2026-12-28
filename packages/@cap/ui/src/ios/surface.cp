// Origin: Ported from _ref/blood/pkg/ui/ios/surface.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure Safe CP iOS UIKit + Metal surface driver: `IosSurface<Msg>`, `IosInsets` (Dynamic Island /
// notch / home indicator / keyboard), wire event routing (`EV_TICK`..`EV_KEY`, `EV_SELECT` = 256,
// `EV_A11Y_ACTION`), request flags (`REQ_WANTS_FRAME`..`REQ_DRAGGING`), `UITextField` UTF-16
// mirror, VoiceOver A11y projection, `revealFocus` scroll, and suspend/resume snapshot codec.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { HostEvent, Id, NO_KEY, NO_NODE, Rect, TextRun, ThemeKind, clipTo, isFiniteF32, minF32, nonnegF32 } from "../gpu/abi.cp";
import { Insets } from "../style.cp";
import { FrameKind } from "../slab/slab.cp";
import { TextMeasurer, contentHLaid, scrollViewportH } from "../slab/layout.cp";
import { Selection, editSnap, editUtf16, utf8Scalar } from "../text/editCore.cp";
import { Button, FieldBinding, FieldKind, InputMask } from "../view/events.cp";
import { Lane, Pick, Target } from "../routing/authority.cp";
import { PointerState } from "../routing/ephemera.cp";
import { isScrollKind } from "../routing/projectionHit.cp";
import { A11yNode, FNV_BASIS, Role, fnv1aFrom } from "../a11y.cp";
import { WindowCore } from "../window/core.cp";
import { DISPLAY_HAS_NOTCH, DISPLAY_IS_PRIMARY, DISPLAY_TOP_LEFT_ORIGIN, WindowDisplayMetrics } from "../window/display.cp";
import {
    A11Y_ACT_FOCUS, A11Y_ACT_PRESS, A11Y_ACT_VOICE, EV_A11Y_ACTION, EV_BLUR, EV_COMMIT,
    EV_DOWN, EV_KEY, EV_MOVE, EV_PREEDIT, EV_RESIZE, EV_SCROLL, EV_TICK, EV_UP,
    ScrollPhase, a11yEventId, buttonFromMods, macKey, macMods,
} from "../window/coreEvents.cp";
import { Cmds } from "../runtime/helpers.cp";
import { Scene } from "../runtime/stepCore.cp";
import { targetLiveAdmitted } from "../runtime/stepLayout.cp";
import { EncodeScratch, HeadlessStepBackend, PresentPlan } from "../runtime/stepPaint.cp";
import { RuntimeInput, isFlingCancelDown } from "../runtime/stepInput.cp";
import { InputPumpResult, StepOptions, pumpInput, stepFrame } from "../runtime/stepPost.cp";

// --- Wire Request Flags, Event Constants & Snapshot Limits ---
pub const REQ_WANTS_FRAME: u32 = 1;
pub const REQ_WANTS_KEYBOARD: u32 = 2;
pub const REQ_SNAPSHOT: u32 = 4;
pub const REQ_DRAGGING: u32 = 16; // bit 3 (8) reserved for host key-handled replies
pub const EV_SELECT: u32 = 256; // UIKit UTF-16 selection ends in (a, b)
pub const IOS_MAX_EDITOR_BYTES: u32 = 0x00FF_FFFF;
pub const IOS_DRAG_THRESHOLD_PT: f32 = 7.0;
pub const IOS_SNAPSHOT_VERSION: u32 = 1;
pub const IOS_MAX_SNAPSHOT_SCROLLS: usize = 64;
const IOS_SNAPSHOT_MAGIC: [8]u8 = ['C', 'P', 'I', 'O', 'S', '0', '0', '1'];

// --- Safe-Area & Keyboard Insets (`IosInsets`) ---
pub struct IosInsets {
    top: f32 = 0.0, bottom: f32 = 0.0, left: f32 = 0.0, right: f32 = 0.0,
    keyboard_h: f32 = 0.0, scale: f32 = 3.0,
    has_dynamic_island: bool = false, has_home_indicator: bool = false,

    static fn zero(): IosInsets { return IosInsets{ scale: 2.0 }; }
    static fn iphoneDynamicIsland(): IosInsets { return IosInsets{ top: 59.0, bottom: 34.0, scale: 3.0, has_dynamic_island: true, has_home_indicator: true }; }
    static fn iphoneNotch(): IosInsets { return IosInsets{ top: 47.0, bottom: 34.0, scale: 3.0, has_home_indicator: true }; }
    static fn ipad(): IosInsets { return IosInsets{ top: 24.0, bottom: 20.0, scale: 2.0, has_home_indicator: true }; }
    fn withKeyboard(kb_h: f32): IosInsets { let n = _; n.keyboard_h = nonnegF32(kb_h); return n; }
    fn keyboardActive(): bool { return _.keyboard_h > 0.0; }
    fn effectiveBottom(): f32 { return if (_.keyboard_h > _.bottom) _.keyboard_h else _.bottom; }
    fn contentRect(vw: f32, vh: f32): Rect {
        const x = nonnegF32(_.left); const y = nonnegF32(_.top);
        return Rect.init(x, y, nonnegF32(nonnegF32(vw) - x - nonnegF32(_.right)), nonnegF32(nonnegF32(vh) - y - _.effectiveBottom()));
    }
    fn toInsets(): Insets { return Insets{ top: nonnegF32(_.top), right: nonnegF32(_.right), bottom: _.effectiveBottom(), left: nonnegF32(_.left) }; }
    fn toDisplayMetrics(vw: f32, vh: f32): WindowDisplayMetrics {
        const frame_r = Rect.init(0.0, 0.0, nonnegF32(vw), nonnegF32(vh));
        const has_top = _.has_dynamic_island || _.top > 24.0;
        const ear_w: f32 = if (has_top && frame_r.w > 126.0) ((frame_r.w - 126.0) * 0.5) else 0.0;
        const flags: u32 = DISPLAY_IS_PRIMARY | DISPLAY_TOP_LEFT_ORIGIN | (if (has_top) DISPLAY_HAS_NOTCH else 0);
        return WindowDisplayMetrics.init(frame_r, _.contentRect(vw, vh), _.toInsets(), ear_w, ear_w, _.scale, flags);
    }
    fn eql(other: IosInsets): bool {
        return _.top == other.top && _.bottom == other.bottom && _.left == other.left && _.right == other.right
            && _.keyboard_h == other.keyboard_h && _.scale == other.scale
            && _.has_dynamic_island == other.has_dynamic_island && _.has_home_indicator == other.has_home_indicator;
    }
}

// --- UTF-16 <-> UTF-8 Offset Conversion & `UITextField` Mirror ---
pub fn byteAtUtf16(bytes: []const u8, at: usize, len: usize, units: i32): usize {
    if (units <= 0 || at >= bytes.len) return 0;
    const avail = bytes.len - at;
    const end = at + (if (len < avail) len else avail);
    let left = units; let p = at;
    while (p < end && left > 0) {
        const sc = utf8Scalar(bytes, p, end);
        if (sc.step == 0) break;
        const u16_step: i32 = if (sc.codepoint >= 0x10000) 2 else 1;
        if (left < u16_step) break;
        left -= u16_step; p += sc.step;
    }
    return p - at;
}

pub fn utf16AtByte(bytes: []const u8, at: usize, len: usize, byte_off: usize): u32 { return editUtf16(bytes, at, len, byte_off); }

pub struct IosTextFieldMirror {
    field_id: Id = NO_KEY, mirrored_id: Id = NO_KEY, text: OwnedBytes,
    sel_start_u16: u32 = 0, sel_end_u16: u32 = 0, editor_budget: u32 = 0,
    marked_active: bool = false, wants_keyboard: bool = false, mirroring: bool = false,

    static fn init(alloc: std.mem.Allocator): IosTextFieldMirror { return IosTextFieldMirror{ text: OwnedBytes.init(alloc) }; }
    fn textSlice(): []const u8 { return _.text.asSlice(); }
    fn utf16Len(): u32 { return editUtf16(_.text.asSlice(), 0, _.text.len, _.text.len); }
    fn clear(*_) {
        _.field_id = NO_KEY; _.mirrored_id = NO_KEY; _.text.clearRetainingCapacity();
        _.sel_start_u16 = 0; _.sel_end_u16 = 0; _.marked_active = false; _.wants_keyboard = false; _.editor_budget = 0;
    }
    /// Mirrors focused field text & UTF-16 selection; guards active CJK IME `marked_active`.
    fn mirrorField(*_, field_id: Id, utf8_text: []const u8, sel_start_u16: u32, sel_end_u16: u32, edited: bool): bool ! RaiiColError {
        const switched = !_.mirrored_id.eql(field_id);
        if (!switched && _.marked_active) return false;
        _.mirroring = true; defer _.mirroring = false;
        const prev_len_u16 = _.utf16Len();
        const prev_sel_end = if (_.sel_end_u16 >= _.sel_start_u16) _.sel_end_u16 else _.sel_start_u16;
        const text_same = std.mem.eql(u8, _.text.asSlice(), utf8_text);
        let lo = if (sel_start_u16 <= sel_end_u16) sel_start_u16 else sel_end_u16;
        let hi = if (sel_start_u16 <= sel_end_u16) sel_end_u16 else sel_start_u16;
        if (edited && !switched) {
            lo = _.sel_start_u16; hi = prev_sel_end;
            if (!text_same) {
                const next_u16 = editUtf16(utf8_text, 0, utf8_text.len, utf8_text.len);
                const tail: u32 = if (prev_len_u16 >= prev_sel_end) (prev_len_u16 - prev_sel_end) else 0;
                const pos: u32 = if (next_u16 > tail) (next_u16 - tail) else 0;
                lo = pos; hi = pos;
            }
        }
        const replaced = switched || !text_same;
        if (replaced) { _.text.clearRetainingCapacity(); if (utf8_text.len > 0) _.text.appendSlice(utf8_text)?; }
        _.field_id = field_id; _.mirrored_id = field_id;
        const max_u16 = _.utf16Len();
        const c_lo = if (lo > max_u16) max_u16 else lo;
        const c_hi = if (hi > max_u16) max_u16 else (if (hi < c_lo) c_lo else hi);
        const sel_changed = c_lo != _.sel_start_u16 || c_hi != _.sel_end_u16;
        _.sel_start_u16 = c_lo; _.sel_end_u16 = c_hi;
        return replaced || sel_changed;
    }
    fn shouldAcceptEdit(next_utf8: []const u8): bool {
        let i: usize = 0;
        while (i < next_utf8.len) : (i += 1) { if (next_utf8[i] == '\n' || next_utf8[i] == '\r') return false; }
        return next_utf8.len <= (_.editor_budget as usize) || next_utf8.len < _.text.len;
    }
    fn toEditorA11yNode(value_at: u32, value_len: u32): A11yNode {
        const lo = if (_.sel_start_u16 <= _.sel_end_u16) _.sel_start_u16 else _.sel_end_u16;
        const hi = if (_.sel_start_u16 <= _.sel_end_u16) _.sel_end_u16 else _.sel_start_u16;
        return A11yNode{
            id: _.field_id.bits, parent: 0, x: 0.0, y: 0.0, w: 0.0, h: 0.0,
            label_at: 0, label_len: 0, value_at: value_at, value_len: value_len,
            pos_in_set: lo, set_size: hi, role: Role.TextField.raw(), flags: 0, reserved: 0, pad: 0,
        };
    }
    fn deinit(*_) { _.~init(); }
    ~init() { _.text.~init(); }
}

// --- Background State Snapshot Codec (`IosSnapshotState`) ---
pub struct IosScrollSnapshot { id: Id = NO_KEY, offset_y: f32 = 0.0 }
pub struct IosSnapshotState {
    viewport_w: f32 = 0.0, viewport_h: f32 = 0.0, insets: IosInsets = IosInsets{},
    focus: Id = NO_KEY, sel_start_u16: u32 = 0, sel_end_u16: u32 = 0,
    platform_semantics: bool = true, path_breaks: bool = false,
    scrolls: ManagedVec<IosScrollSnapshot>,
    static fn init(alloc: std.mem.Allocator): IosSnapshotState { return IosSnapshotState{ scrolls: ManagedVec<IosScrollSnapshot>.init(alloc) }; }
    fn deinit(*_) { _.~init(); }
    ~init() { _.scrolls.~init(); }
}

fn pushU32Le(out: *OwnedBytes, v: u32): void ! RaiiColError {
    const b: [4]u8 = [(v & 0xFF) as u8, ((v >> 8) & 0xFF) as u8, ((v >> 16) & 0xFF) as u8, ((v >> 24) & 0xFF) as u8];
    out.appendSlice(b[0..4])?;
}
fn pushU64Le(out: *OwnedBytes, v: u64): void ! RaiiColError { pushU32Le(out, (v & 0xFFFF_FFFF) as u32)?; pushU32Le(out, ((v >> 32) & 0xFFFF_FFFF) as u32)?; }
fn pushF32Le(out: *OwnedBytes, v: f32): void ! RaiiColError { const b: u32 = @bitCast(v); pushU32Le(out, b)?; }
fn readU32Le(data: []const u8, off: *usize): u32? {
    if (off.* + 4 > data.len) return null;
    const i = off.*; off.* = i + 4;
    return (data[i] as u32) | ((data[i + 1] as u32) << 8) | ((data[i + 2] as u32) << 16) | ((data[i + 3] as u32) << 24);
}
fn readU64Le(data: []const u8, off: *usize): u64? { const lo = readU32Le(data, off) ?? return null; const hi = readU32Le(data, off) ?? return null; return (lo as u64) | ((hi as u64) << 32); }
fn readF32Le(data: []const u8, off: *usize): f32? { const bits = readU32Le(data, off) ?? return null; return @bitCast(bits); }

pub fn decodeIosSnapshot(alloc: std.mem.Allocator, data: []const u8, out_payload: *OwnedBytes): IosSnapshotState? ! RaiiColError {
    if (data.len < 16 || !std.mem.eql(u8, data[0..8], IOS_SNAPSHOT_MAGIC[0..8])) return null;
    const body_len = data.len - 8; let tail_off: usize = body_len;
    if (fnv1aFrom(FNV_BASIS, data[0..body_len]) != (readU64Le(data, *tail_off) ?? return null)) return null;
    let off: usize = 8; const body = data[0..body_len];
    if ((readU32Le(body, *off) ?? return null) != IOS_SNAPSHOT_VERSION) return null;
    const flags = readU32Le(body, *off) ?? return null;
    let fv: [8]f32 = [0.0; 8]; let fi: usize = 0;
    while (fi < 8) : (fi += 1) { fv[fi] = readF32Le(body, *off) ?? return null; }
    const focus_bits = readU64Le(body, *off) ?? return null;
    const sel_lo = readU32Le(body, *off) ?? return null; const sel_hi = readU32Le(body, *off) ?? return null;
    const scroll_n = readU32Le(body, *off) ?? return null; const payload_n = readU32Le(body, *off) ?? return null;
    if ((scroll_n as usize) > IOS_MAX_SNAPSHOT_SCROLLS) return null;
    let st = IosSnapshotState.init(alloc); let ok = false; defer if (!ok) st.~init();
    st.viewport_w = nonnegF32(fv[0]); st.viewport_h = nonnegF32(fv[1]);
    st.insets = IosInsets{
        top: nonnegF32(fv[2]), bottom: nonnegF32(fv[3]), left: nonnegF32(fv[4]), right: nonnegF32(fv[5]),
        keyboard_h: nonnegF32(fv[6]), scale: if (isFiniteF32(fv[7]) && fv[7] > 0.0) fv[7] else 2.0,
        has_dynamic_island: (flags & 1) != 0, has_home_indicator: (flags & 2) != 0,
    };
    st.platform_semantics = (flags & 4) != 0; st.path_breaks = (flags & 8) != 0;
    st.focus = Id{ bits: focus_bits }; st.sel_start_u16 = sel_lo; st.sel_end_u16 = sel_hi;
    let i: u32 = 0;
    while (i < scroll_n) : (i += 1) {
        const sid = readU64Le(body, *off) ?? return null; const sy = readF32Le(body, *off) ?? return null;
        st.scrolls.push(IosScrollSnapshot{ id: Id{ bits: sid }, offset_y: nonnegF32(sy) })?;
    }
    if (off + (payload_n as usize) != body.len) return null;
    out_payload.clearRetainingCapacity();
    if (payload_n > 0) out_payload.appendSlice(body[off..off + (payload_n as usize)])?;
    ok = true; return move st;
}

// --- Scene Editor Lookup, Selection, Cancel & Touch-Focus Deferral ---
pub struct IosEditorRef { field: FieldBinding = FieldBinding{}, text_at: u32 = 0, text_len: u32 = 0 }

pub fn findCurrentField(comptime Msg: type, w: &Scene<Msg>, id: Id): FieldBinding? {
    if (id.isNone()) return null;
    const fields = if (w.staged) w.draft_fields.asSlice() else w.live_fields.asSlice();
    let i: usize = 0; while (i < fields.len) : (i += 1) { if (fields[i].id.eql(id)) return fields[i]; }
    return null;
}

pub fn activeEditor(comptime Msg: type, w: &Scene<Msg>): IosEditorRef? {
    const f = findCurrentField(Msg, w, w.eph.focus) ?? return null;
    if (f.kind != FieldKind.SingleLine || f.read_only) return null;
    const decl = if (w.staged) &w.draft_decl else &w.slab.decl;
    const ni: usize = f.node as usize;
    if (ni >= decl.text_at.len || ni >= decl.text_len.len) return null;
    return IosEditorRef{ field: f, text_at: decl.text_at.buf[ni], text_len: decl.text_len.buf[ni] };
}

pub fn activeFieldSelection(comptime Msg: type, w: &Scene<Msg>, f: FieldBinding, bytes: []const u8, at: usize, len: usize): Selection {
    let raw = f.selection;
    if (sel := w.eph.selection) { if (sel.field.eql(f.id)) raw = Selection{ anchor: sel.anchor as usize, caret: sel.head as usize }; }
    else if (c := w.eph.caret) { if (c.field.eql(f.id)) raw = Selection{ anchor: c.at as usize, caret: c.at as usize }; }
    return Selection{ anchor: editSnap(bytes, at, len, raw.anchor), caret: editSnap(bytes, at, len, raw.caret) };
}

pub fn selectUtf16(comptime Msg: type, w: *Scene<Msg>, anchor_u16: i32, caret_u16: i32): bool {
    const ed = activeEditor(Msg, w) ?? return false;
    const bytes = if (w.staged) w.draft_decl.bytes.asSlice() else w.slab.decl.bytes.asSlice();
    const at: usize = ed.text_at as usize; const len: usize = ed.text_len as usize;
    const a = editSnap(bytes, at, len, byteAtUtf16(bytes, at, len, anchor_u16));
    const c = editSnap(bytes, at, len, byteAtUtf16(bytes, at, len, caret_u16));
    const changed = w.eph.select(ed.field.id, a as u32, c as u32);
    if (changed) w.pending = FrameKind.join(w.pending, FrameKind.Paint);
    return changed;
}

pub fn cancel(comptime Msg: type, w: *Scene<Msg>) {
    w.eph.held_field_tap = null;
    if (w.eph.pointer.isTouches()) w.eph.pointer = PointerState.Away;
    const cleared_press = w.eph.pressTo(NO_KEY);
    const cleared_grip = w.eph.input_grip != null;
    if (cleared_grip) { w.eph.input_grip = null; w.input_down_passed.clearRetainingCapacity(); }
    if (cleared_press || cleared_grip) w.pending = FrameKind.join(w.pending, FrameKind.Paint);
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
        if (findCurrentField(Msg, w, id) == null || w.dragRectFor(id.bits) != null || w.inputRectFor(id.bits) != null) return false;
        hold_field = p;
    } else {
        if (w.eph.focus.isNone() && w.eph.input_focused == null) return false;
        if (w.routing.pickInputBelow(&w.latch, &w.authority, &w.members, x, y, w.pointerRoutesLen(), InputMask.all()) != null) return false;
    }
    w.eph.input_clicks.reset();
    if (w.eph.pressTo(NO_KEY)) w.pending = FrameKind.join(w.pending, FrameKind.Paint);
    w.eph.pointer = PointerState{ .Touches = 0 };
    if (isFiniteF32(x) && isFiniteF32(y)) { w.eph.pointer_x = x; w.eph.pointer_y = y; }
    w.eph.held_field_tap = hold_field;
    return true;
}

enum HeldFieldTapUp: u8 { Pass = 0, Cancel = 1, Focus = 2 }

fn takeHeldFieldTapUp(comptime Msg: type, w: *Scene<Msg>, ev: HostEvent): HeldFieldTapUp {
    if (ev.kind != EV_UP || buttonFromMods(ev.mods) != Button.Left) return HeldFieldTapUp.Pass;
    const down = w.eph.held_field_tap ?? return HeldFieldTapUp.Pass;
    if (w.hasPointerCapture() || !w.eph.press.isNone()) { w.eph.held_field_tap = null; return HeldFieldTapUp.Pass; }
    const id = Id{ bits: down.target.owner.key };
    const x: f32 = (ev.a as f32) / 16.0; const y: f32 = (ev.b as f32) / 16.0;
    let focus_tap = false;
    if (findCurrentField(Msg, w, id) != null) { if (up := w.pick(Lane.Control, x, y)) { if (down.target.eql(up.target)) focus_tap = true; } }
    if (focus_tap) { clearHeldTouch(Msg, w); return HeldFieldTapUp.Focus; }
    w.eph.held_field_tap = null; return HeldFieldTapUp.Cancel;
}

fn shouldBlurOnTapUp(comptime Msg: type, w: &Scene<Msg>, ev: HostEvent): bool {
    return ev.kind == EV_UP && buttonFromMods(ev.mods) == Button.Left && w.eph.pointer.isTouches()
        && w.eph.held_field_tap == null && w.eph.grip == null && w.eph.press.isNone()
        && !w.hasPointerCapture() && (!w.eph.focus.isNone() || w.eph.input_focused != null);
}

// --- Wire Event Routing (`route`) ---
pub struct IosRouteOutcome<Msg> {
    handled: bool = false, deferred_focus: bool = false, selection_changed: bool = false,
    blur_dispatched: bool = false, a11y_activated: bool = false,
    pump: InputPumpResult<Msg> = InputPumpResult<Msg>{},
}

fn hostEventToRuntimeInput(ev: HostEvent, ime_text: []const u8): RuntimeInput? {
    if (ev.kind == EV_TICK) return RuntimeInput.tick(ev.t_ns);
    if (ev.kind == EV_RESIZE) return RuntimeInput.resize((ev.a as f32) / 16.0, (ev.b as f32) / 16.0);
    if (ev.kind == EV_MOVE) return RuntimeInput.moveEv((ev.a as f32) / 16.0, (ev.b as f32) / 16.0);
    if (ev.kind == EV_DOWN) return RuntimeInput.down((ev.a as f32) / 16.0, (ev.b as f32) / 16.0, buttonFromMods(ev.mods));
    if (ev.kind == EV_UP) return RuntimeInput.up((ev.a as f32) / 16.0, (ev.b as f32) / 16.0, buttonFromMods(ev.mods));
    if (ev.kind == EV_SCROLL) return RuntimeInput.wheel(0.0, 0.0, (ev.a as f32) / 16.0, (ev.b as f32) / 16.0, ScrollPhase.Changed, ScrollPhase.None, true);
    if (ev.kind == EV_KEY) return RuntimeInput.keyEv(macKey(ev.a), macMods(ev.mods));
    if (ev.kind == EV_BLUR) return RuntimeInput.cancel();
    if (ev.kind == EV_PREEDIT) return RuntimeInput.preedit(ime_text, if (ev.a > 0) (ev.a as u32) else 0, if (ev.b > 0) (ev.b as u32) else (ime_text.len as u32));
    if (ev.kind == EV_COMMIT) return RuntimeInput.commit(ime_text, (ev.mods & 1) != 0);
    if (ev.kind == EV_A11Y_ACTION) {
        const tid = a11yEventId(ev);
        if (ev.mods == A11Y_ACT_PRESS) return RuntimeInput.activate(tid);
        if (ev.mods == A11Y_ACT_FOCUS) return RuntimeInput.focus(tid);
        if (ev.mods == A11Y_ACT_VOICE) return RuntimeInput.voice(tid);
    }
    return null;
}

pub fn route(
    comptime App: type, comptime Msg: type, w: *Scene<Msg>, app: *App, ev: HostEvent, ime_text: []const u8,
    on_fn: fn (*App, Msg, *Cmds<Msg>) void ! RaiiColError,
    refresh_draw_fn: (fn (&App, *Scene<Msg>) void ! RaiiColError)?,
): IosRouteOutcome<Msg> ! RaiiColError {
    let out = IosRouteOutcome<Msg>{};
    if (ev.t_ns > 0 && ev.t_ns > w.now_ns) { if (w.now_ns == 0) w.rebaseClock(ev.t_ns) else w.now_ns = ev.t_ns; }
    if (ev.kind == EV_SELECT) { out.selection_changed = selectUtf16(Msg, w, ev.a, ev.b); out.handled = true; return out; }
    if (ev.kind == EV_BLUR) clearHeldTouch(Msg, w);
    if (ev.kind == EV_RESIZE || ev.kind == EV_SCROLL) {
        clearHeldTouch(Msg, w);
        if (w.hasPointerCapture()) { * = pumpInput(App, Msg, w, app, RuntimeInput.cancel(), on_fn, refresh_draw_fn)?; if (w.quit) { out.handled = true; return out; } }
        else { cancel(Msg, w); }
    }
    if (ev.kind == EV_TICK && ev.t_ns < w.now_ns) return out;
    if (holdTouchFocus(Msg, w, ev)) { out.handled = true; out.deferred_focus = true; return out; }
    if (ev.kind == EV_DOWN && buttonFromMods(ev.mods) == Button.Left) clearHeldTouch(Msg, w);
    const tap_up = takeHeldFieldTapUp(Msg, w, ev);
    if (tap_up == HeldFieldTapUp.Focus) {
        const down_ev = HostEvent{ kind: EV_DOWN, mods: 0, a: ev.a, b: ev.b, t_ns: ev.t_ns };
        if (rd := hostEventToRuntimeInput(down_ev, "")) * = pumpInput(App, Msg, w, app, rd, on_fn, refresh_draw_fn)?;
        if (!w.quit) { if (ru := hostEventToRuntimeInput(ev, ime_text)) out.pump = pumpInput(App, Msg, w, app, ru, on_fn, refresh_draw_fn)?; }
        out.handled = true; return out;
    }
    const blur_tap = (tap_up == HeldFieldTapUp.Pass) && shouldBlurOnTapUp(Msg, w, ev);
    if (ri := hostEventToRuntimeInput(ev, ime_text)) {
        out.pump = pumpInput(App, Msg, w, app, ri, on_fn, refresh_draw_fn)?;
        out.handled = true;
        if (ev.kind == EV_A11Y_ACTION && ev.mods == A11Y_ACT_PRESS) out.a11y_activated = true;
    }
    if (blur_tap || tap_up == HeldFieldTapUp.Cancel) clearHeldTouch(Msg, w);
    if (blur_tap && !w.quit) { * = pumpInput(App, Msg, w, app, RuntimeInput.focus(NO_KEY), on_fn, refresh_draw_fn)?; out.blur_dispatched = true; }
    return out;
}

// --- VoiceOver A11y Projection (`visible`, `pushEditor`) & `revealFocus` ---
pub fn visible(comptime Msg: type, w: &Scene<Msg>, nodes: *ManagedVec<A11yNode>): void ! RaiiColError {
    nodes.clearRetainingCapacity();
    const decl = &w.slab.decl; const shown = &w.slab.shown;
    const n = if (decl.len() < shown.liveRowLen()) decl.len() else shown.liveRowLen();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const id = shown.id.buf[i];
        if (!id.eql(decl.id.buf[i])) continue;
        const alpha = shown.alpha.buf[i];
        if (!isFiniteF32(alpha) || !(alpha > 0.0)) continue;
        const sem = w.a11y.node(id) ?? continue;
        if (sem.label_len == 0) continue;
        const r = clipTo(shown.clip.buf[i], shown.presented.buf[i]);
        if (r.w > 0.0 && r.h > 0.0) {
            let wire = sem.toAbi(sem.label_at, sem.value_at);
            wire.x = r.x; wire.y = r.y; wire.w = r.w; wire.h = r.h;
            nodes.push(wire)?;
        }
    }
}

pub fn pushEditor(comptime Msg: type, w: &Scene<Msg>): A11yNode? {
    const ed = activeEditor(Msg, w) ?? return null;
    const bytes = if (w.staged) w.draft_decl.bytes.asSlice() else w.slab.decl.bytes.asSlice();
    const sel = activeFieldSelection(Msg, w, ed.field, bytes, ed.text_at as usize, ed.text_len as usize);
    const lo_b = sel.start(); const hi_b = sel.end();
    const u16_lo = utf16AtByte(bytes, ed.text_at as usize, ed.text_len as usize, lo_b);
    const u16_hi: u32 = if (lo_b == hi_b) u16_lo else utf16AtByte(bytes, ed.text_at as usize, ed.text_len as usize, hi_b);
    return A11yNode{
        id: ed.field.id.bits, parent: 0, x: 0.0, y: 0.0, w: 0.0, h: 0.0,
        label_at: 0, label_len: 0, value_at: ed.text_at, value_len: ed.text_len,
        pos_in_set: u16_lo, set_size: u16_hi, role: Role.TextField.raw(), flags: 0, reserved: 0, pad: 0,
    };
}

struct RevealTarget { id: Id = NO_KEY, rearm: Target? = null }

fn revealTarget(comptime Msg: type, w: &Scene<Msg>, pending: Target?): RevealTarget {
    if (!w.eph.focus.isNone()) return RevealTarget{ id: w.eph.focus, rearm: null };
    if (pf := pending) {
        if (targetLiveAdmitted(&w.authority, pf)) {
            const id = Id{ bits: pf.owner.key };
            if (findCurrentField(Msg, w, id) != null) return RevealTarget{ id: id, rearm: pf };
        }
    }
    return RevealTarget{};
}

/// Scrolls ancestor `Scroll` containers so the focused field sits inside visible viewports.
fn revealFocus(comptime Msg: type, s: *IosSurface<Msg>, pending: Target?): bool {
    const rt = revealTarget(Msg, &s.window, pending);
    const n_laid = s.window.slab.laid.target.len;
    const height: f32 = if (n_laid > 0) s.window.slab.laid.target.buf[0].h else 0.0;
    if (!(height > 0.0) || (s.revealed_focus.eql(rt.id) && s.revealed_h == height)) return false;
    if (rt.id.isNone() || findCurrentField(Msg, &s.window, rt.id) == null) { s.revealed_focus = rt.id; s.revealed_h = height; return false; }
    const ni: usize = (s.window.slab.decl.find(rt.id) ?? return false) as usize;
    if (ni >= n_laid) return false;
    let check = s.window.slab.decl.parent.buf[ni];
    while (check != NO_NODE) {
        const ci: usize = check as usize;
        if (isScrollKind(s.window.slab.decl.kind.buf[ci]) && !(scrollViewportH(&s.window.slab.decl, ci, s.window.slab.laid.target.buf[ci]) > 0.0)) return false;
        check = s.window.slab.decl.parent.buf[ci];
    }
    s.revealed_focus = rt.id; s.revealed_h = height;
    const field_r = s.window.slab.laid.target.buf[ni];
    let y = field_r.y; let moved = false;
    let cur = s.window.slab.decl.parent.buf[ni];
    while (cur != NO_NODE) {
        const i: usize = cur as usize;
        if (isScrollKind(s.window.slab.decl.kind.buf[i])) {
            const view = s.window.slab.laid.target.buf[i];
            const view_h = scrollViewportH(&s.window.slab.decl, i, view);
            const inner_y = view.y + 0.5 * nonnegF32(view.h - view_h);
            const limit = nonnegF32(contentHLaid(&s.window.slab.decl, i, s.window.slab.laid.target.asSlice()) - view_h);
            const scroll_id = s.window.slab.decl.id.buf[i];
            const at = s.window.eph.scrollAt(scroll_id, s.window.now_ns).x;
            const margin = minF32(8.0, 0.5 * nonnegF32(view_h - field_r.h));
            const top = (y - inner_y) - margin; const bottom = (y - inner_y) + field_r.h + margin;
            const to: f32 = if (field_r.h >= view_h || top < at) top else if (bottom > at + view_h) (bottom - view_h) else at;
            if (to != at && s.window.eph.scrollBy(scroll_id, to - at, limit, s.window.now_ns)) moved = true;
            y -= s.window.eph.scrollAt(scroll_id, s.window.now_ns).x;
        }
        cur = s.window.slab.decl.parent.buf[i];
    }
    if (moved) { if (pf := rt.rearm) s.window.pending_focus = pf; }
    return moved;
}

// --- Main iOS Surface Driver (`IosSurface<Msg>`) ---
pub struct IosSurface<Msg> {
    alloc: std.mem.Allocator,
    window: Scene<Msg>, shell: WindowCore, scratch: EncodeScratch, backend: HeadlessStepBackend,
    measurer: TextMeasurer = TextMeasurer.outlineDefault(), insets: IosInsets = IosInsets{},
    mirror: IosTextFieldMirror,
    a11y_nodes: ManagedVec<A11yNode>, a11y_removed: ManagedVec<u64>,
    expanded_text: OwnedBytes, expanded_runs: ManagedVec<TextRun>,
    platform_semantics: bool = true, last_a11y_focus: Id = NO_KEY,
    revealed_focus: Id = NO_KEY, revealed_h: f32 = 0.0,
    unshown: bool = false, path_breaks: bool = false, dirty: bool = false, suspended: bool = false,
    last_editor_node: A11yNode? = null, frame_presents: u64 = 0,

    static fn open(alloc: std.mem.Allocator, cap: usize, vw: f32, vh: f32, theme: ThemeKind): IosSurface<Msg> ! RaiiColError {
        let win = Scene<Msg>.open(alloc, cap, vw, vh)?; let ok_w = false; defer if (!ok_w) win.~init();
        let sh = WindowCore.init(alloc, theme)?; let ok_s = false; defer if (!ok_s) sh.~init();
        let sc = EncodeScratch.init(alloc, theme)?; let ok_e = false; defer if (!ok_e) sc.~init();
        ok_w = true; ok_s = true; ok_e = true;
        return IosSurface<Msg>{
            alloc: alloc, window: move win, shell: move sh, scratch: move sc,
            backend: HeadlessStepBackend.init(alloc, true), mirror: IosTextFieldMirror.init(alloc),
            a11y_nodes: ManagedVec<A11yNode>.init(alloc), a11y_removed: ManagedVec<u64>.init(alloc),
            expanded_text: OwnedBytes.init(alloc), expanded_runs: ManagedVec<TextRun>.init(alloc),
        };
    }

    fn setInsets(*_, next: IosInsets, screen_w: f32, screen_h: f32): bool {
        const content = next.contentRect(screen_w, screen_h);
        const changed = !_.insets.eql(next) || _.window.slab.viewport_w != content.w || _.window.slab.viewport_h != content.h;
        _.insets = next; _.window.setPixelScale(next.scale);
        if (changed) { _.window.slab.viewport_w = content.w; _.window.slab.viewport_h = content.h; _.window.pending = FrameKind.join(_.window.pending, FrameKind.Relayout); _.dirty = true; }
        return changed;
    }

    fn routeEvent(*_, comptime App: type, app: *App, ev: HostEvent, ime_text: []const u8, on_fn: fn (*App, Msg, *Cmds<Msg>) void ! RaiiColError, refresh_draw_fn: (fn (&App, *Scene<Msg>) void ! RaiiColError)?): IosRouteOutcome<Msg> ! RaiiColError {
        if (_.suspended) return IosRouteOutcome<Msg>{};
        if (ev.kind == EV_PREEDIT) _.mirror.marked_active = ime_text.len > 0;
        if (ev.kind == EV_COMMIT) _.mirror.marked_active = false;
        const out = route(App, Msg, *_.window, app, ev, ime_text, on_fn, refresh_draw_fn)?;
        if (out.handled) * = _.syncMirror(ev.kind == EV_COMMIT || ev.kind == EV_PREEDIT)?;
        return out;
    }

    fn syncMirror(*_, edited: bool): bool ! RaiiColError {
        if (ed := activeEditor(Msg, &_.window)) {
            const bytes = if (_.window.staged) _.window.draft_decl.bytes.asSlice() else _.window.slab.decl.bytes.asSlice();
            const at: usize = ed.text_at as usize; const len: usize = ed.text_len as usize;
            const txt = if (at <= bytes.len && len <= bytes.len - at) bytes[at..at + len] else "";
            const sel = activeFieldSelection(Msg, &_.window, ed.field, bytes, at, len);
            _.mirror.wants_keyboard = true;
            return _.mirror.mirrorField(ed.field.id, txt, utf16AtByte(bytes, at, len, sel.start()), utf16AtByte(bytes, at, len, sel.end()), edited)?;
        }
        if (_.mirror.wants_keyboard || !_.mirror.mirrored_id.isNone()) { _.mirror.clear(); return true; }
        return false;
    }

    fn stepHidden(*_, comptime App: type, app: &App, draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError): PresentPlan ! RaiiColError {
        const pending = _.window.pending_focus;
        let plan = stepFrame(App, Msg, *_.window, app, draw_fn, &_.measurer, StepOptions.standard(), *_.scratch, *_.backend)?;
        switch (plan.kind) { .Idle => return plan, else => {} }
        _.unshown = true;
        if (revealFocus(Msg, _, pending)) {
            _.window.pending = FrameKind.Paint;
            plan = stepFrame(App, Msg, *_.window, app, draw_fn, &_.measurer, StepOptions.standard(), *_.scratch, *_.backend)?;
        }
        return plan;
    }

    fn hasUnshown(): bool { return _.unshown; }

    fn showSingleLine(*_, max_run_dp: f32, max_runs: u64): bool ! RaiiColError {
        * = max_run_dp; * = max_runs;
        if (!_.unshown) return false;
        _.unshown = false;
        if (_.platform_semantics) {
            visible(Msg, &_.window, *_.a11y_nodes)?;
            _.a11y_removed.clearRetainingCapacity(); _.last_a11y_focus = _.window.eph.focus;
            _.last_editor_node = pushEditor(Msg, &_.window);
        } else { _.last_editor_node = null; }
        _.shell.syncMovingRunLoose(_.window.wantsFrameNow())?;
        _.frame_presents += 1; _.shell.restoreAutoLoose();
        * = _.syncMirror(false)?;
        return true;
    }

    fn frame(*_, comptime App: type, app: &App, draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError): PresentPlan ! RaiiColError { return _.frameSingleLine(App, app, draw_fn, 0.0, 0); }
    fn frameSingleLine(*_, comptime App: type, app: &App, draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError, max_run_dp: f32, max_runs: u64): PresentPlan ! RaiiColError {
        const plan = _.stepHidden(App, app, draw_fn)?; * = _.showSingleLine(max_run_dp, max_runs)?; return plan;
    }

    fn requests(editor_bytes: u32, dirty_flag: bool): u32 {
        const clamped: u32 = if (editor_bytes > IOS_MAX_EDITOR_BYTES) IOS_MAX_EDITOR_BYTES else editor_bytes;
        let flags: u32 = if (_.window.wantsFrame()) REQ_WANTS_FRAME else 0;
        if (clamped > 0) flags = flags | REQ_WANTS_KEYBOARD | (clamped << 8);
        if (dirty_flag || _.dirty) flags = flags | REQ_SNAPSHOT;
        if (_.window.isDragging()) flags = flags | REQ_DRAGGING;
        return flags;
    }

    fn suspendSurface(*_, app_payload: []const u8, out_snapshot: *OwnedBytes): void ! RaiiColError {
        cancel(Msg, *_.window); _.suspended = true;
        out_snapshot.clearRetainingCapacity(); out_snapshot.appendSlice(IOS_SNAPSHOT_MAGIC[0..8])?;
        pushU32Le(out_snapshot, IOS_SNAPSHOT_VERSION)?;
        const flags: u32 = (if (_.insets.has_dynamic_island) 1 as u32 else 0 as u32) | (if (_.insets.has_home_indicator) 2 as u32 else 0 as u32)
            | (if (_.platform_semantics) 4 as u32 else 0 as u32) | (if (_.path_breaks) 8 as u32 else 0 as u32);
        pushU32Le(out_snapshot, flags)?;
        const fv: [8]f32 = [_.window.slab.viewport_w, _.window.slab.viewport_h, _.insets.top, _.insets.bottom, _.insets.left, _.insets.right, _.insets.keyboard_h, _.insets.scale];
        let fi: usize = 0; while (fi < 8) : (fi += 1) { pushF32Le(out_snapshot, fv[fi])?; }
        pushU64Le(out_snapshot, _.window.eph.focus.bits)?;
        pushU32Le(out_snapshot, _.mirror.sel_start_u16)?; pushU32Le(out_snapshot, _.mirror.sel_end_u16)?;
        const sc_n: usize = if (_.window.eph.scroll.len > IOS_MAX_SNAPSHOT_SCROLLS) IOS_MAX_SNAPSHOT_SCROLLS else _.window.eph.scroll.len;
        pushU32Le(out_snapshot, sc_n as u32)?; pushU32Le(out_snapshot, app_payload.len as u32)?;
        let i: usize = 0;
        while (i < sc_n) : (i += 1) { pushU64Le(out_snapshot, _.window.eph.scroll.buf[i].id.bits)?; pushF32Le(out_snapshot, _.window.eph.scroll.buf[i].y.seg.target)?; }
        if (app_payload.len > 0) out_snapshot.appendSlice(app_payload)?;
        pushU64Le(out_snapshot, fnv1aFrom(FNV_BASIS, out_snapshot.asSlice()))?;
        _.dirty = false;
    }

    fn resumeSurface(*_, snapshot_bytes: []const u8, out_payload: *OwnedBytes): bool ! RaiiColError {
        _.suspended = false;
        const dec_state = decodeIosSnapshot(_.alloc, snapshot_bytes, out_payload)? ?? return false;
        _.insets = dec_state.insets;
        _.window.slab.viewport_w = dec_state.viewport_w; _.window.slab.viewport_h = dec_state.viewport_h;
        _.window.setPixelScale(dec_state.insets.scale);
        _.platform_semantics = dec_state.platform_semantics; _.path_breaks = dec_state.path_breaks;
        * = _.window.eph.focusTo(dec_state.focus);
        _.mirror.field_id = dec_state.focus;
        _.mirror.sel_start_u16 = dec_state.sel_start_u16; _.mirror.sel_end_u16 = dec_state.sel_end_u16;
        let i: usize = 0;
        while (i < dec_state.scrolls.len) : (i += 1) {
            const sc = dec_state.scrolls.buf[i];
            if (!sc.id.isNone()) * = _.window.eph.scrollBy(sc.id, sc.offset_y, sc.offset_y + 10000.0, _.window.now_ns);
        }
        _.window.pending = FrameKind.join(_.window.pending, FrameKind.Relayout);
        return true;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.window.~init(); _.shell.~init(); _.scratch.~init(); _.backend.~init(); _.mirror.~init();
        _.a11y_nodes.~init(); _.a11y_removed.~init(); _.expanded_text.~init(); _.expanded_runs.~init();
    }
}
