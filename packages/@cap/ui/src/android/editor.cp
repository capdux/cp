// Origin: Ported from _ref/blood/pkg/ui/android/editor.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Native Android soft-keyboard / IME overlay protocol (`AndroidEditor`, `ImeFollow`, `EditorTap`,
// `EditorSpan`, `EditResult`, UTF-16 <-> UTF-8 cursor/selection sync). Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { isValidUtf8 } from "cap:unicode";
import { Color, FrameBuffers, HostEvent, Id, NO_KEY, QUAD_FIELD_MARK, Rect, clipTo, isFiniteF32, maxF32, minF32 } from "../gpu/abi.cp";
import { BUTTON_PAD_X, BUTTON_PAD_Y, buttonTextRectIn, editorTextRectIn } from "../gpu/encodePrimitives.cp";
import { Font, Insets as UiInsets, Sizing, Style } from "../style.cp";
import { Selection, editUtf16, utf8Scalar } from "../text/editCore.cp";
import { FieldBinding, FieldKind, FieldSpec } from "../view/events.cp";
import { View } from "../view/builder.cp";
import { a11yEventId } from "../window/coreEvents.cp";
import { Scene } from "../runtime/stepCore.cp";
import {
    EV_EDIT, EV_EDITOR_DISMISS, EV_EDITOR_HEIGHT, EV_EDITOR_READY, EV_EDITOR_TAP, EV_SUBMIT,
    f32FromBits, f32ToBits, loadU32Le, loadU64Le, storeU32Le, storeU64Le,
} from "./view.cp";

export { EV_EDIT, EV_SUBMIT, EV_EDITOR_HEIGHT, EV_EDITOR_READY, EV_EDITOR_DISMISS, EV_EDITOR_TAP };

pub const EDITOR_TAP_LAST_VISIBLE_LINE: u32 = 1;
pub const EDITOR_TAP_BYTES: usize = 56;
pub const IME_FOLLOW_SCALE: u32 = 10000;
pub const EDITOR_SPAN_MEDIUM: u32 = 1;
pub const EDITOR_WIRE_HEADER_BYTES: usize = 96;
pub const EDITOR_WIRE_SPAN_BYTES: usize = 16;
pub const EDITOR_ACTION_DOCK_TO_IME: u32 = 0x8000_0000;
pub const EDITOR_ACTION_HOLD_IME: u32 = 0x4000_0000;
pub const EDITOR_ACTION_NO_CAP_SENTENCES: u32 = 0x2000_0000;
pub const EDITOR_ACTION_SHOW_IME_WHILE_HELD: u32 = 0x1000_0000;
pub const EDITOR_ACTION_FORWARD_ARROWS: u32 = 0x0800_0000;
pub const EDITOR_ACTION_TOP_INSET: u32 = 0x0400_0000;
pub const EDITOR_ACTION_SWIPE_DISMISS: u32 = 0x0200_0000;
pub const EDITOR_ACTION_FOLLOW_CARET: u32 = 0x0100_0000;
pub const EDITOR_ACTION_SMOOTH_IME_STEP: u32 = 0x0080_0000;
pub const EDITOR_ACTION_HIDE_PAINT: u32 = 0x0040_0000;
pub const EDITOR_ACTION_IME_FOLLOW: u32 = 0x0020_0000;
pub const EDITOR_ACTION_BG_RGB: u32 = 0x0010_0000;

/// Decoded 56-byte `EV_EDITOR_TAP` payload from a focused multiline native editor.
pub struct EditorTap {
    field: Id = NO_KEY, revision: u64 = 0,
    local_x: f32 = 0.0, local_y: f32 = 0.0, field_w: f32 = 0.0, viewport_h: f32 = 0.0,
    began_ms: u64 = 0, ended_ms: u64 = 0, utf8_offset: u32 = 0, on_last_visible_line: bool = false,

    static fn decode(data: []const u8): EditorTap? {
        if (data.len != EDITOR_TAP_BYTES) return null;
        const fb = loadU64Le(data, 0); if (fb == 0) return null;
        const lx = f32FromBits(loadU32Le(data, 16)); const ly = f32FromBits(loadU32Le(data, 20));
        const fw = f32FromBits(loadU32Le(data, 24)); const vh = f32FromBits(loadU32Le(data, 28));
        if (!isFiniteF32(lx) || !isFiniteF32(ly) || !isFiniteF32(fw) || !isFiniteF32(vh) || fw <= 0.0 || vh <= 0.0) return null;
        const began = loadU64Le(data, 32); const ended = loadU64Le(data, 40);
        if (ended < began) return null;
        const flags = loadU32Le(data, 52);
        if ((flags & (0xFFFF_FFFF ^ EDITOR_TAP_LAST_VISIBLE_LINE)) != 0) return null;
        return EditorTap{
            field: Id{ bits: fb }, revision: loadU64Le(data, 8), local_x: lx, local_y: ly, field_w: fw, viewport_h: vh,
            began_ms: began, ended_ms: ended, utf8_offset: loadU32Le(data, 48), on_last_visible_line: (flags & EDITOR_TAP_LAST_VISIBLE_LINE) != 0,
        };
    }
    fn encode(out: []u8): bool {
        if (out.len < EDITOR_TAP_BYTES) return false;
        storeU64Le(out, 0, _.field.bits); storeU64Le(out, 8, _.revision);
        storeU32Le(out, 16, f32ToBits(_.local_x)); storeU32Le(out, 20, f32ToBits(_.local_y));
        storeU32Le(out, 24, f32ToBits(_.field_w)); storeU32Le(out, 28, f32ToBits(_.viewport_h));
        storeU64Le(out, 32, _.began_ms); storeU64Le(out, 40, _.ended_ms);
        storeU32Le(out, 48, _.utf8_offset); storeU32Le(out, 52, if (_.on_last_visible_line) EDITOR_TAP_LAST_VISIBLE_LINE else 0);
        return true;
    }
}

pub enum Keyboard: u8 {
    Text = 0, Message = 1, Password = 2, Link = 3, Number = 4, Plain = 5,
    fn wireCode(): u32 { return (@intFromEnum(_)) as u32; }
    fn isMultiline(): bool { return _ == Keyboard.Message; }
}
pub enum ReturnKey: u8 {
    Done = 0, Next = 1, Send = 2, Newline = 3, Search = 4, Go = 5,
    fn wireCode(): u32 { return (@intFromEnum(_)) as u32; }
}

/// Interactive IME inset control (`Follow`, `FinishHidden`, `FinishShown`, `HideWhileHeld`).
pub enum ImeFollow {
    Follow: f32, FinishHidden, FinishShown, HideWhileHeld,
    static fn follow(shown: f32): ImeFollow { return ImeFollow{ .Follow = shown }; }
    fn encode(): u32 {
        switch (_) {
            .Follow shown => {
                let q: u32 = 0;
                if (!isFiniteF32(shown)) { q = if (shown > 0.0) IME_FOLLOW_SCALE else 0; }
                else if (shown <= 0.0) { q = 0; }
                else if (shown >= 1.0) { q = IME_FOLLOW_SCALE; }
                else { const r: u32 = @round(shown * 10000.0) as u32; q = if (r > IME_FOLLOW_SCALE) IME_FOLLOW_SCALE else r; }
                return 1 | (q << 16);
            },
            .FinishHidden => return 2, .FinishShown => return 3, .HideWhileHeld => return 4,
        }
    }
    static fn decode(word: u32): ImeFollow? {
        if ((word & 0x0000_FF00) != 0) return null;
        const mode = word & 0xFF; const q = (word >> 16) & 0xFFFF;
        if (mode == 1) return if (q > IME_FOLLOW_SCALE) null else ImeFollow{ .Follow = (q as f32) / 10000.0 };
        if (q != 0) return null;
        if (mode == 2) return ImeFollow.FinishHidden;
        if (mode == 3) return ImeFollow.FinishShown;
        return if (mode == 4) ImeFollow.HideWhileHeld else null;
    }
    fn eql(o: ImeFollow): bool {
        switch (_) {
            .Follow a => switch (o) { .Follow b => return a == b, else => return false },
            .FinishHidden => switch (o) { .FinishHidden => return true, else => return false },
            .FinishShown => switch (o) { .FinishShown => return true, else => return false },
            .HideWhileHeld => switch (o) { .HideWhileHeld => return true, else => return false },
        }
    }
}

pub struct EditorSpan { start: u32 = 0, end: u32 = 0, rgb: u32 = 0, flags: u32 = 0 }

// UTF-16 <-> UTF-8 cursor/selection conversion (surrogate-pair safe).
pub fn utf8BoundaryFloor(value: []const u8, pos: usize): usize {
    let i = if (pos < value.len) pos else value.len;
    while (i > 0 && i < value.len && (value[i] & 0xC0) == 0x80) { i -= 1; }
    return i;
}
pub fn utf16ToUtf8Offset(bytes: []const u8, units: i32): usize {
    if (units <= 0 || bytes.len == 0) return 0;
    let left: i32 = units; let p: usize = 0;
    while (p < bytes.len && left > 0) {
        const sc = utf8Scalar(bytes, p, bytes.len);
        if (sc.step == 0) break;
        const step16: i32 = if (sc.codepoint >= 0x10000) 2 else 1;
        if (left < step16) break;
        left -= step16; p += sc.step;
    }
    return p;
}
pub fn utf8ToUtf16Offset(bytes: []const u8, byte_pos: usize): u32 {
    return editUtf16(bytes, 0, bytes.len, utf8BoundaryFloor(bytes, byte_pos));
}
pub struct Utf16Selection {
    anchor: u32 = 0, caret: u32 = 0,
    fn eql(o: Utf16Selection): bool { return _.anchor == o.anchor && _.caret == o.caret; }
}
pub fn selectionToUtf16(bytes: []const u8, sel: Selection): Utf16Selection {
    return Utf16Selection{ anchor: utf8ToUtf16Offset(bytes, sel.anchor), caret: utf8ToUtf16Offset(bytes, sel.caret) };
}
pub fn selectionFromUtf16(bytes: []const u8, anchor_u16: i32, caret_u16: i32): Selection {
    return Selection{ anchor: utf16ToUtf8Offset(bytes, anchor_u16), caret: utf16ToUtf8Offset(bytes, caret_u16) };
}

pub enum EditResultKind: u8 { Ignored = 0, Applied = 1, Conflict = 2 }
pub struct EditResult {
    kind: EditResultKind = EditResultKind.Ignored, revision: u64 = 0, value: OwnedBytes, selection: Selection = Selection{},
    static fn ignored(alloc: std.mem.Allocator): EditResult { return EditResult{ kind: EditResultKind.Ignored, value: OwnedBytes.init(alloc) }; }
    static fn applied(alloc: std.mem.Allocator): EditResult { return EditResult{ kind: EditResultKind.Applied, value: OwnedBytes.init(alloc) }; }
    static fn conflict(alloc: std.mem.Allocator, rev: u64, txt: []const u8, sel: Selection): EditResult ! RaiiColError {
        let buf = OwnedBytes.init(alloc); let ok = false; defer if (!ok) buf.~init();
        if (txt.len > 0) buf.appendSlice(txt)?;
        ok = true;
        return EditResult{ kind: EditResultKind.Conflict, revision: rev, value: move buf, selection: sel };
    }
    fn isApplied(): bool { return _.kind == EditResultKind.Applied; }
    fn isConflict(): bool { return _.kind == EditResultKind.Conflict; }
    fn isIgnored(): bool { return _.kind == EditResultKind.Ignored; }
    fn conflictText(): []const u8 { return _.value.asSlice(); }
    fn deinit(*_) { _.value.~init(); }
    ~init() { _.deinit(); }
}

pub struct SubmitEvent { field: Id = NO_KEY, revision: u64 = 0, action_code: i32 = 0 }
pub fn decodeSubmitEvent(ev: HostEvent, data: []const u8): SubmitEvent? {
    if (ev.kind != EV_SUBMIT || data.len < 16) return null;
    const bits = loadU64Le(data, 0);
    return if (bits == 0) null else SubmitEvent{ field: Id{ bits: bits }, revision: loadU64Le(data, 8), action_code: ev.a };
}

/// App-owned native Android text editor state. `revision` increments only on app writes.
pub struct AndroidEditor {
    alloc: std.mem.Allocator, value: OwnedBytes, selection: Selection = Selection{}, placeholder: OwnedBytes,
    hint_rgb: u32 = 0x888888, keyboard: Keyboard = Keyboard.Text, action: ReturnKey = ReturnKey.Done,
    height: f32 = 44.0, max_height: f32 = 160.0, line_height: f32 = 22.0, size: f32 = 16.0, face: u8 = 0,
    rgb: u32 = 0xFFFFFF, caret_rgb: u32? = null, spans: ManagedVec<EditorSpan>,
    dock_to_ime: bool = false, hold_ime: bool = false, no_cap_sentences: bool = false,
    show_ime_while_held: bool = false, forward_arrows: bool = false, top_inset: f32 = 0.0,
    swipe_dismiss: bool = false, follow_caret: bool = false, smooth_ime_step: bool = false,
    hide_paint: bool = false, ime_follow: ImeFollow? = null, bg_rgb: u32? = null, revision: u64 = 0,

    static fn init(alloc: std.mem.Allocator): AndroidEditor {
        return AndroidEditor{ alloc: alloc, value: OwnedBytes.init(alloc), placeholder: OwnedBytes.init(alloc), spans: ManagedVec<EditorSpan>.init(alloc) };
    }
    fn text(): []const u8 { return _.value.asSlice(); }
    fn placeholderText(): []const u8 { return _.placeholder.asSlice(); }
    fn setPlaceholder(*_, s: []const u8): void ! RaiiColError { _.placeholder.clearRetainingCapacity(); if (s.len > 0) _.placeholder.appendSlice(s)?; }
    fn pushSpan(*_, sp: EditorSpan): void ! RaiiColError { _.spans.push(sp)?; }

    fn set(*_, val: []const u8, anchor: usize, caret: usize): void ! RaiiColError {
        _.value.clearRetainingCapacity();
        if (val.len > 0) _.value.appendSlice(val)?;
        const s = _.value.asSlice();
        _.selection = Selection{ anchor: utf8BoundaryFloor(s, anchor), caret: utf8BoundaryFloor(s, caret) };
        _.revision += 1;
    }
    fn setUtf16(*_, val: []const u8, anchor_u16: i32, caret_u16: i32): void ! RaiiColError {
        _.value.clearRetainingCapacity();
        if (val.len > 0) _.value.appendSlice(val)?;
        _.selection = selectionFromUtf16(_.value.asSlice(), anchor_u16, caret_u16);
        _.revision += 1;
    }
    fn utf16Selection(): Utf16Selection { return selectionToUtf16(_.value.asSlice(), _.selection); }
    fn syncSelectionUtf16(*_, anchor_u16: i32, caret_u16: i32): bool {
        const next = selectionFromUtf16(_.value.asSlice(), anchor_u16, caret_u16);
        if (_.selection.eql(next)) return false;
        _.selection = next; return true;
    }

    fn receiveChecked(*_, id: Id, ev: HostEvent, data: []const u8): EditResult ! RaiiColError {
        if (ev.kind != EV_EDIT && ev.kind != EV_EDITOR_HEIGHT) return EditResult.ignored(_.alloc);
        if (data.len < 16 || loadU64Le(data, 0) != id.bits) return EditResult.ignored(_.alloc);
        const rev = loadU64Le(data, 8);
        if (ev.kind == EV_EDITOR_HEIGHT) {
            if (rev != _.revision || _.keyboard != Keyboard.Message) return EditResult.ignored(_.alloc);
            const h = minF32(_.max_height, maxF32(44.0, (ev.a as f32) / 16.0));
            if (_.height == h) return EditResult.ignored(_.alloc);
            _.height = h; return EditResult.applied(_.alloc);
        }
        if (ev.a < 0 || ev.b < 0) return EditResult.ignored(_.alloc);
        const slice = data[16..data.len];
        if (!isValidUtf8(slice)) return EditResult.ignored(_.alloc);
        const sel = Selection{ anchor: utf8BoundaryFloor(slice, ev.a as usize), caret: utf8BoundaryFloor(slice, ev.b as usize) };
        if (rev != _.revision) return EditResult.conflict(_.alloc, rev, slice, sel);
        _.value.clearRetainingCapacity();
        if (slice.len > 0) _.value.appendSlice(slice)?;
        _.selection = sel;
        return EditResult.applied(_.alloc);
    }
    fn receive(*_, id: Id, ev: HostEvent, data: []const u8): bool ! RaiiColError {
        let res = _.receiveChecked(id, ev, data)?; return res.isApplied();
    }

    fn display(alloc: std.mem.Allocator): OwnedBytes ! RaiiColError {
        let out = OwnedBytes.init(alloc); let ok = false; defer if (!ok) out.~init();
        const s = _.value.asSlice();
        if (_.keyboard != Keyboard.Password) { if (s.len > 0) out.appendSlice(s)?; }
        else { let i: usize = 0; while (i < s.len) : (i += 1) { if ((s[i] & 0xC0) != 0x80) out.appendSlice("\xE2\x80\xA2")?; } }
        ok = true; return out;
    }

    fn spec(comptime Msg: type, v: *View<Msg>, style: Style): FieldSpec ! RaiiColError {
        const slot = v.style(style.withColor(Color.fromRgb(_.rgb, 1.0)))?;
        return FieldSpec{
            w: Sizing.Fill, h: Sizing.fixed(_.height), font: Font.sized(_.size, _.face), style: slot,
            top_inset: _.top_inset, swipe_dismiss: _.swipe_dismiss, follow_caret: _.follow_caret, smooth_ime_step: _.smooth_ime_step,
        };
    }
    fn declare(comptime Msg: type, v: *View<Msg>, key_name: string, label: string, style: Style): void ! RaiiColError {
        const st = if (style.pad.specified) style else style.withPad(UiInsets.xy(BUTTON_PAD_X, BUTTON_PAD_Y));
        const fspec = _.spec(Msg, v, st)?;
        const hint: string = if (_.placeholder.len == 0) label else _.placeholder.asSlice();
        let disp = _.display(_.alloc)?;
        v.platformFieldWithHint(key_name, label, hint, disp.asSlice(), _.selection, _.revision, _.keyboard.isMultiline(), fspec)?;
    }

    /// Serializes the active editor state for `CapEditor.java` (96-byte header + strings + spans + tail).
    fn writeForScene(comptime Msg: type, w: &Scene<Msg>, id: Id, out: []u8): usize {
        if (id.isNone()) return 0;
        let r = Rect.zero(); let clip = Rect.zero(); let top_inset: f32 = 0.0;
        let swipe_dismiss = _.swipe_dismiss; let follow_caret = _.follow_caret; let smooth_ime_step = _.smooth_ime_step;
        if (w.focused().eql(id)) {
            if (f := presentedField(Msg, w, id)) {
                if (f.read_only) return 0;
                const n: usize = f.node as usize;
                if (n < w.slab.shown.presented.len && n < w.slab.shown.style.len && n < w.slab.shown.clip.len) {
                    const pres = w.slab.shown.presented.buf[n]; const pad = w.slab.shown.style.buf[n].pad;
                    r = if (f.kind == FieldKind.MultiLine) editorTextRectIn(pres, pad, w.slab.shown.cell_medium) else buttonTextRectIn(pres, pad, w.slab.shown.cell_medium);
                    if (f.kind == FieldKind.MultiLine) {
                        const raw = if (f.top_inset > 0.0) f.top_inset else _.top_inset;
                        if (raw > 0.0 && isFiniteF32(raw)) top_inset = raw;
                        if (f.swipe_dismiss) swipe_dismiss = true; if (f.follow_caret) follow_caret = true; if (f.smooth_ime_step) smooth_ime_step = true;
                    }
                    if (!_.hold_ime) {
                        const outer = if (top_inset > 0.0) Rect.init(r.x, r.y - top_inset, r.w, r.h + top_inset) else r;
                        clip = clipTo(w.slab.shown.clip.buf[n], outer);
                    }
                }
            } else if (!_.hold_ime) return 0;
        } else if (!_.hold_ime) return 0;

        const has_top = top_inset > 0.0; const has_follow = _.ime_follow != null; const has_bg = _.bg_rgb != null;
        const tail: usize = (if (has_top) 4 as usize else 0) + (if (has_follow) 4 as usize else 0) + (if (has_bg) 4 as usize else 0);
        const ph = _.placeholder.asSlice(); const val = _.value.asSlice(); const sc = _.spans.len;
        const size = EDITOR_WIRE_HEADER_BYTES + ph.len + val.len + sc * EDITOR_WIRE_SPAN_BYTES + tail;
        if (out.len < size) return size;

        storeU64Le(out, 0, id.bits); storeU64Le(out, 8, _.revision);
        storeU32Le(out, 16, _.selection.anchor as u32); storeU32Le(out, 20, _.selection.caret as u32);
        const rects: [10]f32 = [r.x, r.y, r.w, r.h, clip.x, clip.y, clip.w, clip.h, _.size, _.line_height];
        let ri: usize = 0; while (ri < 10) : (ri += 1) { storeU32Le(out, 24 + 4 * ri, f32ToBits(rects[ri])); }
        storeU32Le(out, 64, _.rgb); storeU32Le(out, 68, _.face as u32); storeU32Le(out, 72, _.keyboard.wireCode());
        let aw: u32 = _.action.wireCode();
        if (_.dock_to_ime) aw |= EDITOR_ACTION_DOCK_TO_IME; if (_.hold_ime) aw |= EDITOR_ACTION_HOLD_IME;
        if (_.no_cap_sentences) aw |= EDITOR_ACTION_NO_CAP_SENTENCES; if (_.show_ime_while_held) aw |= EDITOR_ACTION_SHOW_IME_WHILE_HELD;
        if (_.forward_arrows) aw |= EDITOR_ACTION_FORWARD_ARROWS; if (has_top) aw |= EDITOR_ACTION_TOP_INSET;
        if (swipe_dismiss) aw |= EDITOR_ACTION_SWIPE_DISMISS; if (follow_caret) aw |= EDITOR_ACTION_FOLLOW_CARET;
        if (smooth_ime_step) aw |= EDITOR_ACTION_SMOOTH_IME_STEP; if (_.hide_paint) aw |= EDITOR_ACTION_HIDE_PAINT;
        if (has_follow) aw |= EDITOR_ACTION_IME_FOLLOW; if (has_bg) aw |= EDITOR_ACTION_BG_RGB;
        storeU32Le(out, 76, aw); storeU32Le(out, 80, _.hint_rgb); storeU32Le(out, 84, ph.len as u32);
        let caret_word: u32 = 0; if (c := _.caret_rgb) { caret_word = c | 0xFF00_0000; }
        storeU32Le(out, 88, caret_word); storeU32Le(out, 92, sc as u32);
        let i: usize = 0; while (i < ph.len) : (i += 1) { out[EDITOR_WIRE_HEADER_BYTES + i] = ph[i]; }
        const val_at = EDITOR_WIRE_HEADER_BYTES + ph.len;
        i = 0; while (i < val.len) : (i += 1) { out[val_at + i] = val[i]; }
        const span_at = val_at + val.len;
        i = 0;
        while (i < sc) : (i += 1) {
            const sp = _.spans.buf[i]; const at = span_at + i * EDITOR_WIRE_SPAN_BYTES;
            storeU32Le(out, at, sp.start); storeU32Le(out, at + 4, sp.end); storeU32Le(out, at + 8, sp.rgb); storeU32Le(out, at + 12, sp.flags);
        }
        let tail_at = span_at + sc * EDITOR_WIRE_SPAN_BYTES;
        if (has_top) { storeU32Le(out, tail_at, f32ToBits(top_inset)); tail_at += 4; }
        if (fl := _.ime_follow) { storeU32Le(out, tail_at, fl.encode()); tail_at += 4; }
        if (bg := _.bg_rgb) { storeU32Le(out, tail_at, bg & 0x00FF_FFFF); }
        return size;
    }
    fn deinit(*_) { _.value.~init(); _.placeholder.~init(); _.spans.~init(); }
    ~init() { _.deinit(); }
}

pub fn presentedField(comptime Msg: type, w: &Scene<Msg>, id: Id): FieldBinding? {
    const fields = w.live_fields.asSlice();
    let i: usize = 0; while (i < fields.len) : (i += 1) { if (fields[i].id.eql(id)) return fields[i]; }
    return null;
}
pub fn noteEditorReadyScene(comptime Msg: type, w: *Scene<Msg>, ev: HostEvent) {
    const id = a11yEventId(ev);
    if (id.isNone()) { if (!w.platform_editor_drawn.isNone()) { w.platform_editor_drawn = NO_KEY; w.invalidate(); } return; }
    if (!w.focused().eql(id) || w.platform_editor_drawn.eql(id)) return;
    w.platform_editor_drawn = id; w.invalidate();
}
pub fn overlayScene(comptime Msg: type, w: &Scene<Msg>, fb: *FrameBuffers, id: Id, overlaid: *bool): bool {
    if (!w.focused().eql(id) || id.isNone()) return false;
    const f = presentedField(Msg, w, id) ?? return false;
    if (f.read_only) return false;
    overlaid.* = true;
    if (w.platform_editor_drawn.eql(id)) {
        const ix: usize = f.node as usize;
        if (ix < w.slab.decl.text_at.len && ix < w.slab.decl.text_len.len) {
            const at = w.slab.decl.text_at.buf[ix]; const len = w.slab.decl.text_len.buf[ix];
            let keep_r: usize = 0; let ri: usize = 0;
            while (ri < fb.runs.len) : (ri += 1) {
                const run = fb.runs.buf[ri];
                if (run.byte_off == at && run.byte_len == len) continue;
                fb.runs.buf[keep_r] = run; keep_r += 1;
            }
            fb.runs.truncate(keep_r);
        }
    }
    let keep_q: usize = 0; let qi: usize = 0;
    while (qi < fb.quads.len) : (qi += 1) {
        const q = fb.quads.buf[qi];
        if ((q.flags & QUAD_FIELD_MARK) != 0) continue;
        fb.quads.buf[keep_q] = q; keep_q += 1;
    }
    fb.quads.truncate(keep_q);
    return true;
}
pub fn encodeEditPayload(alloc: std.mem.Allocator, id: Id, rev: u64, txt: []const u8): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc); let ok = false; defer if (!ok) out.~init();
    out.reserve(16 + txt.len)?;
    let hdr: [16]u8 = [0; 16]; storeU64Le(hdr[0..16], 0, id.bits); storeU64Le(hdr[0..16], 8, rev);
    out.appendSlice(hdr[0..16])?; if (txt.len > 0) out.appendSlice(txt)?;
    ok = true; return out;
}
