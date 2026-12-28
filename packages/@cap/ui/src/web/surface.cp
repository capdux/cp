// Origin: Ported from _ref/blood/pkg/ui/web/surface.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Zero-import wasm32-ready browser surface over `Scene<Msg>` and headless `EncodeScratch`.
// Drives frames via `WebSurface.step` / `stepIme`, emits the 128-byte (32-word) `WebFrameHeader`
// and growable 12-plane snapshot (`quads`, `tris`, `icons`, `runs`, `glyphs`, `strokes`, `images`,
// `clips`, `text`, `controls`, `names`, `surfaces`), routes pointer/wheel/key/IME/DOM-editor events,
// projects accessibility controls with modal detection, and packs portal placements. Pure Safe CP.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    CornerRadii, FrameBuffers, GlyphInst, HostEvent, IconRun, Id, ImageInst, NO_KEY, NO_NODE,
    QuadInst, Rect, StrokeInst, TextRun, ThemeKind, TriInst, isFiniteF32,
} from "../gpu/abi.cp";
import { ClipRect } from "../gpu/clipIndex.cp";
import { A11yNode, Role, clampU32 } from "../a11y.cp";
import { Cause, Decl, FrameKind, NodeKind, Projected, Shown, SurfacePlacement } from "../slab/slab.cp";
import { TextMeasurer } from "../slab/layout.cp";
import { MotionPref } from "../motion/track.cp";
import { Selection, editSnap, editUtf16, utf8Scalar } from "../text/editCore.cp";
import { FieldChange, FieldOperation } from "../field/textField.cp";
import { FieldBinding, FieldKind } from "../view/events.cp";
import { Owner } from "../routing/authority.cp";
import { Caret, Ephemera, FieldSelection } from "../routing/ephemera.cp";
import { modalBackdropCover, projectControls } from "../routing/projectionHit.cp";
import {
    DecodedInput, DecodedInputKind, EV_A11Y_ACTION, EV_COMMIT, EV_DOWN, EV_HOTKEY, EV_KEY,
    EV_PREEDIT, EV_QUIT, EV_TEXT, EV_TICK, decodeHostEvent, decodeImeEvent,
} from "../window/coreEvents.cp";
import { growVec } from "../window/reserve.cp";
import { Cmds } from "../runtime/helpers.cp";
import { Scene } from "../runtime/stepCore.cp";
import { RuntimeInput, RuntimeInputKind, stepInputEvent } from "../runtime/stepInput.cp";
import { EncodeScratch, HeadlessStepBackend } from "../runtime/stepPaint.cp";
import { StepOptions, pumpDueTimers, pumpMessage, stepFrame } from "../runtime/stepPost.cp";

// --- Wire Contract Constants (1:1 parity with `surface.blood` & `web/abi.js`) ---

pub const ABI_VERSION: u32 = 2;
pub const HEADER_WORDS: u64 = 32;
pub const HEADER_BYTES: usize = 128;
pub const PLANE_COUNT: usize = 12;
pub const DEFAULT_CAPACITY: usize = 128;
pub const MAX_EDIT_BYTES: usize = 1048576;

pub const FLAG_BUSY: u32 = 1;
pub const FLAG_RING: u32 = 2;
pub const FLAG_ANIMATING: u32 = 4;
pub const FLAG_HAS_DEADLINE: u32 = 8;
pub const FLAG_QUIT: u32 = 16;
pub const FLAG_HAS_FOCUS_VALUE: u32 = 32;
pub const FLAG_MODAL: u32 = 64;

pub const SURFACE_VISIBLE: u32 = 1;
pub const SURFACE_OVERLAY: u32 = 2;
pub const CTRL_OVERLAY: u8 = 128;

pub const EDIT_SELECT: u32 = 0;
pub const EDIT_TYPE: u32 = 1;
pub const EDIT_PASTE: u32 = 2;
pub const EDIT_BACKSPACE: u32 = 3;
pub const EDIT_FORWARD_DELETE: u32 = 4;
pub const EDIT_CUT: u32 = 5;
pub const EDIT_UNDO: u32 = 6;
pub const EDIT_REDO: u32 = 7;
pub const EDIT_COMMIT: u32 = 8;

pub const WASM_EXPORT_ALLOC: string = "cap_web_alloc";
pub const WASM_EXPORT_FREE: string = "cap_web_free";
pub const WASM_EXPORT_OPEN: string = "cap_web_open_surface";
pub const WASM_EXPORT_CLOSE: string = "cap_web_close_surface";
pub const WASM_EXPORT_STEP: string = "cap_web_step_surface";
pub const WASM_EXPORT_EDIT: string = "cap_web_edit_surface";

// --- Wire C-ABI Structs: `SurfaceWire` (64 B) & `WebFrameHeader` (128 B) ---

/// Packed 64-byte portal placement for `View.surface`, matching `SurfacePlacement` (align 4, no pad).
pub @c struct SurfaceWire {
    slot_id: u32 = 0,
    flags: u32 = 0,
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = 0.0,
    h: f32 = 0.0,
    tl: f32 = 0.0,
    tr: f32 = 0.0,
    br: f32 = 0.0,
    bl: f32 = 0.0,
    clip_x: f32 = 0.0,
    clip_y: f32 = 0.0,
    clip_w: f32 = 0.0,
    clip_h: f32 = 0.0,
    pad0: u32 = 0,
    pad1: u32 = 0,

    fn isVisible(): bool { return (_.flags & SURFACE_VISIBLE) != 0; }
    fn isOverlay(): bool { return (_.flags & SURFACE_OVERLAY) != 0; }
    fn eql(other: SurfaceWire): bool {
        return _.slot_id == other.slot_id && _.flags == other.flags
            && _.x == other.x && _.y == other.y && _.w == other.w && _.h == other.h
            && _.tl == other.tl && _.tr == other.tr && _.br == other.br && _.bl == other.bl
            && _.clip_x == other.clip_x && _.clip_y == other.clip_y
            && _.clip_w == other.clip_w && _.clip_h == other.clip_h && _.pad0 == other.pad0 && _.pad1 == other.pad1;
    }
    static fn fromPlacement(place: SurfacePlacement): SurfaceWire {
        const sflags: u32 = (if (place.visible) SURFACE_VISIBLE else 0) | (if (place.overlay) SURFACE_OVERLAY else 0);
        return SurfaceWire{
            slot_id: place.slot_id, flags: sflags, x: place.rect.x, y: place.rect.y, w: place.rect.w, h: place.rect.h,
            tl: place.radii.tl, tr: place.radii.tr, br: place.radii.br, bl: place.radii.bl,
            clip_x: place.clip.x, clip_y: place.clip.y, clip_w: place.clip.w, clip_h: place.clip.h, pad0: 0, pad1: 0,
        };
    }
}

/// Binary 128-byte (32-word) C-ABI header matching `HEADER` byte offsets in `web/abi.js`.
pub @c struct WebFrameHeader {
    abi: u32 = ABI_VERSION,
    flags: u32 = 0,
    quads: u32 = 0,
    tris: u32 = 0,
    icons: u32 = 0,
    runs: u32 = 0,
    glyphs: u32 = 0,
    strokes: u32 = 0,
    images: u32 = 0,
    clips: u32 = 0,
    text_bytes: u32 = 0,
    controls: u32 = 0,
    name_bytes: u32 = 0,
    surfaces: u32 = 0,
    focus_lo: u32 = 0,
    focus_hi: u32 = 0,
    deadline_lo: u32 = 0,
    deadline_hi: u32 = 0,
    selection_anchor: u32 = 0,
    selection_caret: u32 = 0,
    glass_layers: u32 = 0,
    glyph_layers: u32 = 0,
    focus_rev_lo: u32 = 0,
    focus_rev_hi: u32 = 0,
    focus_value_at: u32 = 0,
    focus_value_len: u32 = 0,
    reserved: [6]u32 = [0; 6],

    fn focusId(): u64 { return (_.focus_lo as u64) | ((_.focus_hi as u64) << 32); }
    fn deadlineNs(): u64 { return (_.deadline_lo as u64) | ((_.deadline_hi as u64) << 32); }
    fn focusRev(): u64 { return (_.focus_rev_lo as u64) | ((_.focus_rev_hi as u64) << 32); }

    fn toWords(): [32]u32 {
        return [
            _.abi, _.flags, _.quads, _.tris, _.icons, _.runs, _.glyphs, _.strokes,
            _.images, _.clips, _.text_bytes, _.controls, _.name_bytes, _.surfaces,
            _.focus_lo, _.focus_hi, _.deadline_lo, _.deadline_hi,
            _.selection_anchor, _.selection_caret, _.glass_layers, _.glyph_layers,
            _.focus_rev_lo, _.focus_rev_hi, _.focus_value_at, _.focus_value_len,
            _.reserved[0], _.reserved[1], _.reserved[2], _.reserved[3], _.reserved[4], _.reserved[5],
        ];
    }

    static fn fromWords(w: [32]u32): WebFrameHeader {
        return WebFrameHeader{
            abi: w[0], flags: w[1], quads: w[2], tris: w[3], icons: w[4], runs: w[5],
            glyphs: w[6], strokes: w[7], images: w[8], clips: w[9], text_bytes: w[10],
            controls: w[11], name_bytes: w[12], surfaces: w[13],
            focus_lo: w[14], focus_hi: w[15], deadline_lo: w[16], deadline_hi: w[17],
            selection_anchor: w[18], selection_caret: w[19], glass_layers: w[20], glyph_layers: w[21],
            focus_rev_lo: w[22], focus_rev_hi: w[23], focus_value_at: w[24], focus_value_len: w[25],
            reserved: [w[26], w[27], w[28], w[29], w[30], w[31]],
        };
    }

    fn eql(other: WebFrameHeader): bool {
        const a = _.toWords(); const b = other.toWords();
        let i: usize = 0; while (i < 32) : (i += 1) { if (a[i] != b[i]) return false; }
        return true;
    }
}

// --- Wakeup Union & High-Level `FrameHeader` ---

pub enum WebWakeupKind: u8 { Idle = 0, At = 1, Now = 2 }

pub struct WebWakeup {
    kind: WebWakeupKind = WebWakeupKind.Idle,
    deadline_ns: u64 = 0,

    static fn idle(): WebWakeup { return WebWakeup{ kind: WebWakeupKind.Idle, deadline_ns: 0 }; }
    static fn now(): WebWakeup { return WebWakeup{ kind: WebWakeupKind.Now, deadline_ns: 0 }; }
    static fn at(deadline_ns: u64): WebWakeup { return WebWakeup{ kind: WebWakeupKind.At, deadline_ns: deadline_ns }; }
    fn isIdle(): bool { return _.kind == WebWakeupKind.Idle; }
    fn isNow(): bool { return _.kind == WebWakeupKind.Now; }
    fn isAt(): bool { return _.kind == WebWakeupKind.At; }
    fn eql(other: WebWakeup): bool { return _.kind == other.kind && _.deadline_ns == other.deadline_ns; }

    /// Decodes ABI v2 flags/deadline into a single canonical wakeup (Quit > Now > At > Idle).
    static fn decodeFlags(flags: u32, deadline_ns: u64): WebWakeup {
        if ((flags & FLAG_QUIT) != 0) return WebWakeup.idle();
        if ((flags & FLAG_ANIMATING) != 0) return WebWakeup.now();
        if ((flags & FLAG_HAS_DEADLINE) != 0) return WebWakeup.at(deadline_ns);
        return WebWakeup.idle();
    }
}

/// Exact counts and scheduling metadata for the most recently stepped frame.
pub struct FrameHeader {
    focus_ring: bool = false, wakeup: WebWakeup = WebWakeup{},
    quads: u32 = 0, tris: u32 = 0, icons: u32 = 0, runs: u32 = 0, glyphs: u32 = 0,
    strokes: u32 = 0, images: u32 = 0, clips: u32 = 0, text_bytes: u32 = 0,
    controls: u32 = 0, name_bytes: u32 = 0, surfaces: u32 = 0,
    focus: u64 = 0, selection_anchor: u32 = 0, selection_caret: u32 = 0,
    glass_layers: u32 = 0, glyph_layers: u32 = 0,
    quit: bool = false, focus_rev: u64 = 0,
    has_focus_value: bool = false, focus_value_at: u32 = 0, focus_value_len: u32 = 0,
    has_modal: bool = false,

    fn toWire(): WebFrameHeader {
        let words: [32]u32 = [0; 32];
        * = writeHeader(_, words[0..32]);
        return WebFrameHeader.fromWords(words);
    }

    static fn fromWire(w: WebFrameHeader): FrameHeader {
        const is_quit = (w.flags & FLAG_QUIT) != 0;
        const has_fv = !is_quit && (w.flags & FLAG_HAS_FOCUS_VALUE) != 0;
        return FrameHeader{
            focus_ring: (w.flags & FLAG_RING) != 0,
            wakeup: WebWakeup.decodeFlags(w.flags, w.deadlineNs()),
            quads: w.quads, tris: w.tris, icons: w.icons, runs: w.runs, glyphs: w.glyphs,
            strokes: w.strokes, images: w.images, clips: w.clips, text_bytes: w.text_bytes,
            controls: w.controls, name_bytes: w.name_bytes, surfaces: w.surfaces,
            focus: w.focusId(), selection_anchor: w.selection_anchor, selection_caret: w.selection_caret,
            glass_layers: w.glass_layers, glyph_layers: w.glyph_layers,
            quit: is_quit, focus_rev: w.focusRev(), has_focus_value: has_fv,
            focus_value_at: if (has_fv) w.focus_value_at else 0,
            focus_value_len: if (has_fv) w.focus_value_len else 0,
            has_modal: !is_quit && (w.flags & FLAG_MODAL) != 0,
        };
    }

    fn eql(other: FrameHeader): bool {
        return _.focus_ring == other.focus_ring && _.wakeup.eql(other.wakeup)
            && _.quads == other.quads && _.tris == other.tris && _.icons == other.icons
            && _.runs == other.runs && _.glyphs == other.glyphs && _.strokes == other.strokes
            && _.images == other.images && _.clips == other.clips && _.text_bytes == other.text_bytes
            && _.controls == other.controls && _.name_bytes == other.name_bytes && _.surfaces == other.surfaces
            && _.focus == other.focus && _.selection_anchor == other.selection_anchor
            && _.selection_caret == other.selection_caret && _.glass_layers == other.glass_layers
            && _.glyph_layers == other.glyph_layers && _.quit == other.quit
            && _.focus_rev == other.focus_rev && _.has_focus_value == other.has_focus_value
            && _.focus_value_at == other.focus_value_at && _.focus_value_len == other.focus_value_len
            && _.has_modal == other.has_modal;
    }
}

/// Serializes `h` into the first `HEADER_WORDS` (32) entries of `out`. Returns `1` on success.
pub fn writeHeader(h: FrameHeader, out: []u32): u32 {
    if ((out.len as u64) < HEADER_WORDS) return 0;
    const has_fv = !h.quit && h.has_focus_value;
    const is_modal = !h.quit && h.has_modal;
    let flags: u32 = (if (h.focus_ring) FLAG_RING else 0)
        | (if (h.quit) FLAG_QUIT else 0)
        | (if (has_fv) FLAG_HAS_FOCUS_VALUE else 0)
        | (if (is_modal) FLAG_MODAL else 0);
    let deadline_ns: u64 = 0;
    if (!h.quit) {
        switch (h.wakeup.kind) {
            .Idle => {},
            .At => { flags = flags | FLAG_BUSY | FLAG_HAS_DEADLINE; deadline_ns = h.wakeup.deadline_ns; },
            .Now => { flags = flags | FLAG_BUSY | FLAG_ANIMATING; },
        }
    }
    const fv_at: u32 = if (has_fv) h.focus_value_at else 0;
    const fv_len: u32 = if (has_fv) h.focus_value_len else 0;
    out[0] = ABI_VERSION;
    out[1] = flags;
    out[2] = h.quads;
    out[3] = h.tris;
    out[4] = h.icons;
    out[5] = h.runs;
    out[6] = h.glyphs;
    out[7] = h.strokes;
    out[8] = h.images;
    out[9] = h.clips;
    out[10] = h.text_bytes;
    out[11] = h.controls;
    out[12] = h.name_bytes;
    out[13] = h.surfaces;
    out[14] = (h.focus & 0xFFFF_FFFF) as u32;
    out[15] = ((h.focus >> 32) & 0xFFFF_FFFF) as u32;
    out[16] = (deadline_ns & 0xFFFF_FFFF) as u32;
    out[17] = ((deadline_ns >> 32) & 0xFFFF_FFFF) as u32;
    out[18] = h.selection_anchor;
    out[19] = h.selection_caret;
    out[20] = h.glass_layers;
    out[21] = h.glyph_layers;
    out[22] = (h.focus_rev & 0xFFFF_FFFF) as u32;
    out[23] = ((h.focus_rev >> 32) & 0xFFFF_FFFF) as u32;
    out[24] = fv_at;
    out[25] = fv_len;
    let i: usize = 26;
    while (i < (HEADER_WORDS as usize)) : (i += 1) { out[i] = 0; }
    return 1;
}

pub fn writeHeaderBytes(h: FrameHeader, out: []u8): u32 {
    if (out.len < HEADER_BYTES) return 0;
    let words: [32]u32 = [0; 32];
    if (writeHeader(h, words[0..32]) == 0) return 0;
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        const w = words[i]; const off = i * 4;
        out[off] = (w & 0xFF) as u8; out[off + 1] = ((w >> 8) & 0xFF) as u8;
        out[off + 2] = ((w >> 16) & 0xFF) as u8; out[off + 3] = ((w >> 24) & 0xFF) as u8;
    }
    return 1;
}

pub fn readHeaderBytes(src: []const u8): WebFrameHeader? {
    if (src.len < HEADER_BYTES) return null;
    let words: [32]u32 = [0; 32];
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        const off = i * 4;
        words[i] = (src[off] as u32) | ((src[off + 1] as u32) << 8)
            | ((src[off + 2] as u32) << 16) | ((src[off + 3] as u32) << 24);
    }
    return WebFrameHeader.fromWords(words);
}

// --- Growable 12-Plane Binary Frame Snapshot (`WebPlaneId`, `WebFrameSnapshot`) ---

pub enum WebPlaneId: usize {
    Quads = 0, Tris = 1, Icons = 2, Runs = 3, Glyphs = 4, Strokes = 5,
    Images = 6, Clips = 7, Text = 8, Controls = 9, Names = 10, Surfaces = 11,

    fn index(): usize { return @intFromEnum(_); }
    fn stride(): usize {
        switch (_) {
            .Quads => return @sizeOf(QuadInst), .Tris => return @sizeOf(TriInst),
            .Icons => return @sizeOf(IconRun), .Runs => return @sizeOf(TextRun),
            .Glyphs => return @sizeOf(GlyphInst), .Strokes => return @sizeOf(StrokeInst),
            .Images => return @sizeOf(ImageInst), .Clips => return @sizeOf(ClipRect),
            .Text => return 1, .Controls => return @sizeOf(A11yNode),
            .Names => return 1, .Surfaces => return @sizeOf(SurfaceWire),
        }
    }
}

pub struct WebPlaneSpan {
    byte_off: u32 = 0, byte_len: u32 = 0, count: u32 = 0, stride: u32 = 0,
    fn byteEnd(): usize { return (_.byte_off as usize) + (_.byte_len as usize); }
}

/// Growable 12-plane contiguous binary snapshot starting with the 128-byte `WebFrameHeader`
/// followed by 16-byte-aligned plane payloads. Retains capacity across frames (0 warm allocs).
pub struct WebFrameSnapshot {
    header: WebFrameHeader = WebFrameHeader{},
    spans: [PLANE_COUNT]WebPlaneSpan = [WebPlaneSpan{}; PLANE_COUNT],
    payload: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): WebFrameSnapshot {
        return WebFrameSnapshot{ header: WebFrameHeader{}, spans: [WebPlaneSpan{}; PLANE_COUNT], payload: OwnedBytes.init(alloc) };
    }
    fn clear(*_) {
        _.header = WebFrameHeader{};
        let i: usize = 0; while (i < PLANE_COUNT) : (i += 1) { _.spans[i] = WebPlaneSpan{}; }
        _.payload.clearRetainingCapacity();
    }
    fn totalBytes(): usize { return _.payload.len; }
    fn span(plane: WebPlaneId): WebPlaneSpan { return _.spans[plane.index()]; }
    fn headerBytes(): []const u8 { return if (_.payload.len < HEADER_BYTES) "" else _.payload.asSlice()[0..HEADER_BYTES]; }
    fn planeBytes(plane: WebPlaneId): []const u8 {
        const sp = _.spans[plane.index()]; const start: usize = sp.byte_off as usize; const n: usize = sp.byte_len as usize;
        if (n == 0 || start > _.payload.len || n > _.payload.len - start) return "";
        return _.payload.asSlice()[start..start + n];
    }
    fn alignTo16(*_): void ! RaiiColError {
        const rem: usize = _.payload.len & 15;
        if (rem == 0) return;
        let pad: usize = 16 - rem;
        while (pad > 0) : (pad -= 1) { _.payload.appendByte(0)?; }
    }
    fn appendPlaneSlice(*_, comptime T: type, plane: WebPlaneId, items: []const T): void ! RaiiColError {
        _.alignTo16()?;
        const off: u32 = clampU32(_.payload.len as u64);
        const stride_val: u32 = @sizeOf(T) as u32;
        if (items.len > 0) {
            const raw: []const u8 = std.mem.sliceAsBytes(items);
            _.payload.appendSlice(raw)?;
            _.spans[plane.index()] = WebPlaneSpan{ byte_off: off, byte_len: clampU32(raw.len as u64), count: clampU32(items.len as u64), stride: stride_val };
        } else {
            _.spans[plane.index()] = WebPlaneSpan{ byte_off: off, byte_len: 0, count: 0, stride: stride_val };
        }
    }
    fn deinit(*_) { _.~init(); }
    ~init() { _.payload.~init(); }
}

// --- Edit Wire Codec & UTF-8 / UTF-16 DOM Editor Helpers ---

pub fn decodeEditOp(command: u32): FieldOperation? {
    switch (command) {
        EDIT_SELECT => return FieldOperation.Select,
        EDIT_TYPE => return FieldOperation.Type,
        EDIT_PASTE => return FieldOperation.Paste,
        EDIT_BACKSPACE => return FieldOperation.Backspace,
        EDIT_FORWARD_DELETE => return FieldOperation.ForwardDelete,
        EDIT_CUT => return FieldOperation.Cut,
        EDIT_UNDO => return FieldOperation.Undo,
        EDIT_REDO => return FieldOperation.Redo,
        EDIT_COMMIT => return FieldOperation.Commit,
        else => return null,
    }
}

pub fn encodeEditOp(op: FieldOperation): u32 {
    switch (op) {
        .Select => return EDIT_SELECT, .Type => return EDIT_TYPE, .Paste => return EDIT_PASTE,
        .Backspace => return EDIT_BACKSPACE, .ForwardDelete => return EDIT_FORWARD_DELETE,
        .Cut => return EDIT_CUT, .Undo => return EDIT_UNDO, .Redo => return EDIT_REDO,
        .Commit => return EDIT_COMMIT,
    }
}

pub fn utf8Valid(data: []const u8): bool { return std.unicode.utf8ValidateSlice(data); }
pub fn utf8ToUtf16Offset(text: []const u8, byte_off: usize): u32 { return editUtf16(text, 0, text.len, byte_off); }

/// Converts a DOM UTF-16 code unit index within `text` into a UTF-8 byte offset,
/// clamping cleanly on surrogate pair boundaries and end-of-string.
pub fn utf16ToUtf8Offset(text: []const u8, utf16_units: u32): usize {
    let units: u32 = 0;
    let p: usize = 0;
    while (p < text.len && units < utf16_units) {
        const sc = utf8Scalar(text, p, text.len);
        if (sc.step == 0) break;
        const step_units: u32 = if (sc.codepoint >= 0x10000) 2 else 1;
        if (units + step_units > utf16_units) break;
        units += step_units;
        p += sc.step;
    }
    return p;
}

// --- Pure Projection, Modal Detection & Run Filtering Helpers (`surface.blood`) ---

fn isKeyboardEvent(kind: u32): bool { return kind == EV_KEY || kind == EV_TEXT || kind == EV_HOTKEY; }
pub fn quitHeader(): FrameHeader { return FrameHeader{ focus_ring: false, wakeup: WebWakeup.idle(), quit: true }; }

/// True when a visible semantic `Role.Dialog` node sits inside an active modal backdrop.
pub fn hasActiveModalDialog(comptime Msg: type, win: &Scene<Msg>): bool {
    const decl = &win.slab.decl;
    if (!decl.has_overlay) return false;
    const shown = &win.slab.shown;
    const d_len = decl.len();
    const s_len = shown.liveRowLen();
    const n = if (d_len < s_len) d_len else s_len;
    let k: usize = 0;
    while (k < n) {
        if (modalBackdropCover(decl, shown, k) == null) { k += 1; continue; }
        const raw_end: usize = decl.end_idx.buf[k] as usize;
        const end = if (raw_end < n) raw_end else n;
        let i: usize = k;
        while (i < end) : (i += 1) {
            const a = shown.alpha.buf[i];
            if (!isFiniteF32(a) || !(a > 0.0)) continue;
            const id = decl.id.buf[i];
            if (!shown.id.buf[i].eql(id)) continue;
            if (sem := win.a11y.node(id)) { if (sem.role == Role.Dialog) return true; }
        }
        k = if (end > k) end else (k + 1);
    }
    return false;
}

pub struct SelectionPair { anchor: u32 = 0, caret: u32 = 0 }
struct SnappedField { anchor: usize = 0, caret: usize = 0, value_len: usize = 0 }
struct FieldEditPlan {
    op: FieldOperation = FieldOperation.Select, target: Id = NO_KEY,
    anchor: usize = 0, caret: usize = 0, had_focus: bool = false, owner_before: Owner? = null,
}
struct StepSnapshot {
    ev: HostEvent = HostEvent{ kind: 0, mods: 0, a: 0, b: 0, t_ns: 0 }, dispatch: bool = true,
    focus: Id = NO_KEY, focus_owner: Owner? = null, caret: Caret? = null, selection: FieldSelection? = null,
}
enum StepOutcome: u8 { Dispatched = 0, Idle = 1, Stopped = 2 }

fn optOwnerEql(a: Owner?, b: Owner?): bool {
    if (oa := a) { if (ob := b) return oa.eql(ob); return false; }
    return b == null;
}
fn optCaretEql(a: Caret?, b: Caret?): bool {
    if (ca := a) { if (cb := b) return ca.eql(cb); return false; }
    return b == null;
}
fn optFieldSelEql(a: FieldSelection?, b: FieldSelection?): bool {
    if (sa := a) { if (sb := b) return sa.eql(sb); return false; }
    return b == null;
}

fn isEditableSingleField(fields: []const FieldBinding, id: Id): bool {
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        if (fields[i].id.eql(id)) return fields[i].kind == FieldKind.SingleLine && !fields[i].read_only;
    }
    return false;
}

fn isMultilineFieldId(fields: []const FieldBinding, id: Id): bool {
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        if (fields[i].id.eql(id)) return fields[i].kind == FieldKind.MultiLine;
    }
    return false;
}

fn snapFieldPair(decl: &Decl, field: FieldBinding, anchor: usize, caret: usize): SelectionPair? {
    const node: usize = field.node as usize;
    if (node >= decl.text_at.len) return null;
    const base: usize = decl.text_at.buf[node] as usize;
    const vlen: usize = field.value_len as usize;
    const bytes = decl.bytes.asSlice();
    return SelectionPair{
        anchor: clampU32(editSnap(bytes, base, vlen, anchor) as u64),
        caret: clampU32(editSnap(bytes, base, vlen, caret) as u64),
    };
}

fn snappedFieldSelection(decl: &Decl, fields: []const FieldBinding, target: Id): SelectionPair? {
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        const f = fields[i];
        if (!f.id.eql(target)) continue;
        if (f.kind != FieldKind.SingleLine || f.read_only) return null;
        return snapFieldPair(decl, f, f.selection.anchor, f.selection.caret);
    }
    return null;
}

fn snapFieldInDecl(
    decl: &Decl, fields: []const FieldBinding, target: Id, basis: u64, anchor: u32, caret: u32,
): SnappedField? {
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        const f = fields[i];
        if (!f.id.eql(target)) continue;
        if (f.kind != FieldKind.SingleLine || f.read_only || f.text_rev != basis) return null;
        if (anchor > f.value_len || caret > f.value_len) return null;
        const node: usize = f.node as usize;
        if (node >= decl.text_at.len) return null;
        const base: usize = decl.text_at.buf[node] as usize;
        const vlen: usize = f.value_len as usize;
        const bytes = decl.bytes.asSlice();
        return SnappedField{
            anchor: editSnap(bytes, base, vlen, anchor as usize),
            caret: editSnap(bytes, base, vlen, caret as usize),
            value_len: vlen,
        };
    }
    return null;
}

/// Reads the focused editable single-line field's live ephemeral selection so `Escape` collapses
/// reach the host `<input>` instead of being overwritten by declared `field.selection`.
fn publishedFieldSelection(eph: &Ephemera, decl: &Decl, fid: Id, field: FieldBinding): SelectionPair {
    if (!field.read_only) {
        if (sel := eph.selection) {
            if (sel.field.eql(fid)) {
                if (pair := snapFieldPair(decl, field, sel.anchor as usize, sel.head as usize)) return pair;
                return SelectionPair{
                    anchor: if (sel.anchor < field.value_len) sel.anchor else field.value_len,
                    caret: if (sel.head < field.value_len) sel.head else field.value_len,
                };
            }
        }
        if (c := eph.caret) {
            if (c.field.eql(fid)) {
                if (pair := snapFieldPair(decl, field, c.at as usize, c.at as usize)) return pair;
                const at = if (c.at < field.value_len) c.at else field.value_len;
                return SelectionPair{ anchor: at, caret: at };
            }
        }
    }
    return SelectionPair{
        anchor: clampU32(field.selection.anchor as u64),
        caret: clampU32(field.selection.caret as u64),
    };
}

/// True when `target` appears in ascending-sorted `nodes`.
pub fn hasSortedNode(nodes: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = nodes.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (nodes[mid] == target) return true;
        if (nodes[mid] < target) lo = mid + 1 else hi = mid;
    }
    return false;
}

fn fieldSpanEnd(field: FieldBinding, text_at: []const u32, text_len: []const u32): u64 {
    const node: usize = field.node as usize;
    if (node >= text_at.len || node >= text_len.len) return 0;
    return (text_at[node] as u64) + (text_len[node] as u64);
}

fn upperBoundFieldEnd(
    fields: []const FieldBinding, text_at: []const u32, text_len: []const u32,
    start: usize, end: usize, target: u64,
): usize {
    if (start >= end) return start;
    let lo: usize = start;
    let hi: usize = end;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (fieldSpanEnd(fields[mid], text_at, text_len) <= target) lo = mid + 1 else hi = mid;
    }
    return lo;
}

fn runInSingleField(
    field: FieldBinding, text_at: []const u32, text_len: []const u32,
    preedit_node: u32, off: u64, run_end: u64,
): bool {
    if (field.kind != FieldKind.SingleLine || field.node == preedit_node) return false;
    const node: usize = field.node as usize;
    if (node >= text_at.len || node >= text_len.len) return false;
    const flen: u64 = text_len[node] as u64;
    if (flen == 0) return false;
    const fat: u64 = text_at[node] as u64;
    return off >= fat && run_end <= fat + flen;
}

/// Copies runs from `src` into `dst` except active IME preedit splices and single-line field
/// spans covered by HTML `<input>` controls (or empty label placeholders), preserving order.
pub fn filterNonEditableRuns(
    src: []const TextRun, fields: []const FieldBinding, field_control_nodes: []const u32,
    text_at: []const u32, text_len: []const u32, decl_bytes_len: usize,
    preedit_node: u32, preedit_len: usize, dst: *ManagedVec<TextRun>,
): void ! RaiiColError {
    dst.clearRetainingCapacity();
    const field_n = fields.len;
    const decl_len64: u64 = decl_bytes_len as u64;
    const preedit_len64: u64 = preedit_len as u64;
    const preedit_end: u64 = if (preedit_node != NO_NODE && preedit_len64 > 0)
        (if (preedit_len64 > std.math.maxInt(u64) - decl_len64) std.math.maxInt(u64) else (decl_len64 + preedit_len64))
    else
        decl_len64;

    if (field_n == 0) {
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            const run = src[i];
            const off: u64 = run.byte_off as u64;
            const rlen: u64 = run.byte_len as u64;
            if (!(preedit_end > decl_len64 && rlen > 0 && off >= decl_len64 && off + rlen <= preedit_end)) {
                dst.push(run)?;
            }
        }
        return;
    }

    const max_end = fieldSpanEnd(fields[field_n - 1], text_at, text_len);
    let fi: usize = 0;
    let prev_off: u64 = 0;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const run = src[i];
        const off: u64 = run.byte_off as u64;
        const rlen: u64 = run.byte_len as u64;
        const run_end = off + rlen;
        if (preedit_end > decl_len64 && rlen > 0 && off >= decl_len64 && run_end <= preedit_end) continue;
        if (rlen == 0 || off >= max_end) { dst.push(run)?; continue; }
        if (off < prev_off) {
            fi = upperBoundFieldEnd(fields, text_at, text_len, 0, fi, off);
        } else if (fi < field_n && fieldSpanEnd(fields[fi], text_at, text_len) <= off) {
            fi += 1;
            if (fi < field_n && fieldSpanEnd(fields[fi], text_at, text_len) <= off) {
                fi = upperBoundFieldEnd(fields, text_at, text_len, fi + 1, field_n, off);
            }
        }
        prev_off = off;
        if (fi >= field_n
            || !runInSingleField(fields[fi], text_at, text_len, preedit_node, off, run_end)
            || (fields[fi].value_len > 0 && !hasSortedNode(field_control_nodes, fields[fi].node))) {
            dst.push(run)?;
        }
    }
}

fn copyAll(comptime T: type, src: []const T, out: []T): u32 {
    const n = src.len;
    if (out.len >= n && n > 0) {
        let i: usize = 0;
        while (i < n) : (i += 1) { out[i] = src[i]; }
    }
    return clampU32(n as u64);
}

fn decodedToRuntimeInput(dec_in: DecodedInput): RuntimeInput? {
    switch (dec_in.kind) {
        .Tick => return RuntimeInput.tick(dec_in.time_ns),
        .Resize => return RuntimeInput.resize(dec_in.x, dec_in.y),
        .Move => return RuntimeInput.moveEv(dec_in.x, dec_in.y),
        .Down => return RuntimeInput.down(dec_in.x, dec_in.y, dec_in.button),
        .Up => return RuntimeInput.up(dec_in.x, dec_in.y, dec_in.button),
        .Wheel => return RuntimeInput.wheel(
            dec_in.x, dec_in.y, dec_in.dx, dec_in.dy,
            dec_in.phase, dec_in.momentum_phase, dec_in.precise,
        ),
        .Key => return RuntimeInput.keyEv(dec_in.key, dec_in.mods),
        .Preedit => return RuntimeInput.preedit(dec_in.text, dec_in.cursor_start, dec_in.cursor_end),
        .Commit => return RuntimeInput.commit(dec_in.text, dec_in.composed),
        .Cancel => return RuntimeInput.cancel(),
        .Activate => return RuntimeInput.activate(dec_in.target),
        .FocusTarget => return RuntimeInput.focus(dec_in.target),
        .VoiceTarget => return RuntimeInput.voice(dec_in.target),
        else => return null,
    }
}

// --- `WebSurface<Msg>` (1:1 Port of `ui.web.Surface<Msg>`) ---

/// Retained browser surface owning `Scene<Msg>`, headless GPU `EncodeScratch`, `HeadlessStepBackend`,
/// and reusable projection/control/portal scratch buffers. Zero heap allocations on warm frames.
pub struct WebSurface<Msg> {
    alloc: std.mem.Allocator, scene: Scene<Msg>, scratch: EncodeScratch, backend: HeadlessStepBackend,
    measurer: TextMeasurer = TextMeasurer.outlineDefault(), opts: StepOptions = StepOptions.standard(),
    mirror: Projected, runs: ManagedVec<TextRun>, controls: ManagedVec<A11yNode>, surfaces: ManagedVec<SurfaceWire>,
    last_was_pointer: bool = false, sel_override: bool = false, sel_focus: Id = NO_KEY,
    sel_has_owner: bool = false, sel_owner_key: u64 = 0, sel_owner_gen: u64 = 0, sel_rev: u64 = 0,
    sel_anchor: u32 = 0, sel_caret: u32 = 0, sel_decl_anchor: usize = 0, sel_decl_caret: usize = 0,
    has_focus_value: bool = false, focus_value_at: u32 = 0, focus_value_len: u32 = 0,
    field_control_nodes: ManagedVec<u32>, pointer_x: f32 = 0.0, pointer_y: f32 = 0.0,
    last_header: FrameHeader = FrameHeader{},

    static fn open(alloc: std.mem.Allocator, width: f32, height: f32, reduced: bool): WebSurface<Msg> ! RaiiColError {
        return WebSurface<Msg>.openWithTheme(alloc, DEFAULT_CAPACITY, width, height, reduced, ThemeKind.Dark);
    }
    static fn openWithCapacity(alloc: std.mem.Allocator, capacity: usize, width: f32, height: f32, reduced: bool): WebSurface<Msg> ! RaiiColError {
        return WebSurface<Msg>.openWithTheme(alloc, capacity, width, height, reduced, ThemeKind.Dark);
    }
    static fn openWithTheme(alloc: std.mem.Allocator, capacity: usize, width: f32, height: f32, reduced: bool, theme: ThemeKind): WebSurface<Msg> ! RaiiColError {
        let scene = Scene<Msg>.open(alloc, capacity, width, height)?;
        let ok_sc = false; defer if (!ok_sc) scene.~init();
        if (reduced) scene.prefer(MotionPref.Reduced);
        let scratch = EncodeScratch.init(alloc, theme)?;
        let ok_enc = false; defer if (!ok_enc) scratch.~init();
        if (capacity > DEFAULT_CAPACITY) { scratch.fb.quads.reserve(capacity *| 2)?; scratch.fb.runs.reserve(capacity)?; }
        let mirror = Projected.init(alloc, capacity)?;
        let ok_mir = false; defer if (!ok_mir) mirror.~init();
        let runs = ManagedVec<TextRun>.init(alloc);
        let controls = ManagedVec<A11yNode>.init(alloc);
        let surfaces = ManagedVec<SurfaceWire>.init(alloc);
        let field_nodes = ManagedVec<u32>.init(alloc);
        let ok_vecs = false;
        defer if (!ok_vecs) { runs.~init(); controls.~init(); surfaces.~init(); field_nodes.~init(); }
        if (capacity > 0) { runs.reserve(capacity)?; controls.reserve(capacity)?; field_nodes.reserve(capacity)?; }
        surfaces.reserve(8)?;
        ok_sc = true; ok_enc = true; ok_mir = true; ok_vecs = true;
        return WebSurface<Msg>{
            alloc: alloc, scene: move scene, scratch: move scratch, backend: HeadlessStepBackend.init(alloc, true),
            measurer: TextMeasurer.outlineDefault(), opts: StepOptions.standard(), mirror: move mirror,
            runs: move runs, controls: move controls, surfaces: move surfaces, field_control_nodes: move field_nodes,
        };
    }

    fn reserve(*_, new_cap: usize): void ! RaiiColError {
        _.scene.reserve(new_cap)?;
        const quad_cap = new_cap *| 2;
        growVec(*_.scratch.fb.quads, quad_cap)?;
        growVec(*_.scratch.fb.runs, new_cap)?;
        growVec(*_.runs, new_cap)?;
        growVec(*_.controls, new_cap)?;
        growVec(*_.field_control_nodes, new_cap)?;
        growVec(*_.mirror.hits, new_cap)?;
        growVec(*_.surfaces, new_cap)?;
    }

    fn close(*_) {
        _.scene.quit = true; _.scene.close();
        _.has_focus_value = false; _.focus_value_at = 0; _.focus_value_len = 0;
        _.last_header = quitHeader();
    }

    /// Authoritative UTF-8 value of the focused editable single-line field when omitted from
    /// `controls` (such as when scrolled offscreen), or `null` otherwise.
    fn focusValue(): ([]const u8)? {
        if (!_.has_focus_value) return null;
        if (_.focus_value_len == 0) return "";
        const bytes = _.scene.slab.decl.bytes.asSlice();
        const at: usize = _.focus_value_at as usize;
        const n: usize = _.focus_value_len as usize;
        if (at > bytes.len || n > bytes.len - at) return null;
        const slice = bytes[at..at + n];
        return if (utf8Valid(slice)) slice else null;
    }

    fn wakeup(): WebWakeup {
        if (_.scene.quit) return WebWakeup.idle();
        if (_.scene.wantsFrameNow()) return WebWakeup.now();
        if (deadline := _.scene.nextDeadlineNs()) return WebWakeup.at(deadline);
        return WebWakeup.idle();
    }

    fn header(): FrameHeader { return _.last_header; }
    fn writeLastHeader(out: []u32): u32 { return writeHeader(_.last_header, out); }

    fn beginStep(*_, now_ns: u64, kind: u32, mods: u32, a: i32, b: i32): StepSnapshot {
        if (kind == EV_DOWN) { _.last_was_pointer = true; }
        else if (isKeyboardEvent(kind)) { _.last_was_pointer = false; }
        const prev_now_ns = _.scene.now_ns;
        const t_ns = if (now_ns < prev_now_ns) prev_now_ns else now_ns;
        return StepSnapshot{
            ev: HostEvent{ kind: kind, mods: mods, a: a, b: b, t_ns: t_ns },
            dispatch: !(kind == EV_TICK && now_ns < prev_now_ns),
            focus: _.scene.eph.focus, focus_owner: _.scene.eph.focus_owner,
            caret: _.scene.eph.caret, selection: _.scene.eph.selection,
        };
    }

    fn settleStepEvent(*_, snap: StepSnapshot, outcome: StepOutcome): bool? {
        const kind = snap.ev.kind;
        let key_sel_changed = false;
        if (outcome == StepOutcome.Dispatched) {
            const same_focus = !snap.focus.isNone()
                && _.scene.eph.focus.eql(snap.focus)
                && optOwnerEql(_.scene.eph.focus_owner, snap.focus_owner);
            if (same_focus && kind == EV_DOWN) {
                const fields = if (_.scene.staged) _.scene.draft_fields.asSlice() else _.scene.live_fields.asSlice();
                if (isEditableSingleField(fields, snap.focus)) {
                    _.scene.eph.caret = snap.caret;
                    _.scene.eph.selection = snap.selection;
                }
            } else if (same_focus && isKeyboardEvent(kind)
                && (!optCaretEql(_.scene.eph.caret, snap.caret)
                    || !optFieldSelEql(_.scene.eph.selection, snap.selection))) {
                key_sel_changed = true;
            }
        } else if (outcome == StepOutcome.Stopped && kind == EV_QUIT) {
            _.scene.quit = true;
        }
        if (outcome == StepOutcome.Stopped || _.scene.quit) {
            _.has_focus_value = false; _.focus_value_at = 0; _.focus_value_len = 0;
            return null;
        }
        // Zero-key modality sentinel (`EV_KEY` with `a == 0, b == 0`) clears pointer_focus.
        if (kind == EV_KEY && snap.ev.a == 0 && snap.ev.b == 0 && _.scene.eph.pointer_focus) {
            _.scene.eph.pointer_focus = false;
            _.scene.pending = FrameKind.join(_.scene.pending, FrameKind.Paint);
        }
        // Keep pointer-focus active when a mouse click triggers an HTML focus event (`EV_A11Y_ACTION`).
        if (kind == EV_A11Y_ACTION && _.last_was_pointer && !_.scene.eph.focus.isNone()) {
            _.scene.eph.pointer_focus = true;
        }
        return key_sel_changed;
    }

    fn routeHostWireEvent(
        *_, comptime App: type, app: *App, snap: StepSnapshot, ime_text: []const u8,
        on_fn: fn (*App, Msg, *Cmds<Msg>) void ! RaiiColError,
    ): StepOutcome ! RaiiColError {
        if (_.scene.quit || snap.ev.kind == EV_QUIT) return StepOutcome.Stopped;
        if (snap.ev.t_ns > _.scene.now_ns) {
            if (_.scene.now_ns == 0) {
                _.scene.rebaseClock(snap.ev.t_ns);
            } else {
                const tick_out = stepInputEvent(Msg, *_.scene, RuntimeInput.tick(snap.ev.t_ns))?;
                if (tick_out.timers_due > 0) {
                    const upd = pumpDueTimers(App, Msg, *_.scene, app, snap.ev.t_ns, on_fn, null)?;
                    if (upd.quit_requested) return StepOutcome.Stopped;
                }
            }
        }
        if (!snap.dispatch || snap.ev.kind == 0) return StepOutcome.Idle;
        const dec_opt: DecodedInput? = if (snap.ev.kind == EV_PREEDIT || snap.ev.kind == EV_COMMIT)
            decodeImeEvent(snap.ev, ime_text)
        else
            decodeHostEvent(snap.ev, _.pointer_x, _.pointer_y);
        const dec_in = dec_opt ?? return StepOutcome.Idle;
        if (dec_in.kind == DecodedInputKind.Quit) return StepOutcome.Stopped;
        if (dec_in.kind == DecodedInputKind.Move || dec_in.kind == DecodedInputKind.Down || dec_in.kind == DecodedInputKind.Up) {
            _.pointer_x = dec_in.x; _.pointer_y = dec_in.y;
        }
        const rt_in = decodedToRuntimeInput(dec_in) ?? return StepOutcome.Idle;
        const inp_out = stepInputEvent(Msg, *_.scene, rt_in)?;
        if (msg := inp_out.dispatched_msg) {
            const upd = pumpMessage(App, Msg, *_.scene, app, msg, on_fn, null)?;
            if (upd.quit_requested) return StepOutcome.Stopped;
        } else if (smsg := inp_out.secondary_msg) {
            const upd = pumpMessage(App, Msg, *_.scene, app, smsg, on_fn, null)?;
            if (upd.quit_requested) return StepOutcome.Stopped;
        } else if (rt_in.kind == RuntimeInputKind.Tick && inp_out.timers_due > 0) {
            const upd = pumpDueTimers(App, Msg, *_.scene, app, snap.ev.t_ns, on_fn, null)?;
            if (upd.quit_requested) return StepOutcome.Stopped;
        }
        return if (_.scene.quit) StepOutcome.Stopped else StepOutcome.Dispatched;
    }

    fn finishStep(*_, key_sel_changed: bool): FrameHeader ! RaiiColError {
        let anchor: u32 = 0; let caret: u32 = 0; let focus_rev: u64 = 0;
        let has_multiline = false; let saw_focus_field = false;
        let focus_editable = false; let focus_node: u32 = NO_NODE; let focus_val_len: u32 = 0;
        let cur_has_owner = false; let cur_owner_key: u64 = 0; let cur_owner_gen: u64 = 0;
        if (o := _.scene.eph.focus_owner) { cur_has_owner = true; cur_owner_key = o.key; cur_owner_gen = o.gen; }

        const fields = _.scene.live_fields.asSlice();
        let fi: usize = 0;
        while (fi < fields.len) : (fi += 1) {
            const field = fields[fi];
            if (field.kind == FieldKind.MultiLine) { has_multiline = true; continue; }
            const node: usize = field.node as usize;
            if (node >= _.scene.slab.decl.id.len) continue;
            const fid = _.scene.slab.decl.id.buf[node];
            if (fid.eql(_.scene.eph.focus)) {
                saw_focus_field = true;
                if (!field.read_only) { focus_editable = true; focus_node = field.node; focus_val_len = field.value_len; }
                const decl_a = clampU32(field.selection.anchor as u64);
                const decl_c = clampU32(field.selection.caret as u64);
                if (field.read_only) {
                    _.sel_override = false; anchor = decl_a; caret = decl_c;
                } else if (key_sel_changed) {
                    const pair = publishedFieldSelection(&_.scene.eph, &_.scene.slab.decl, fid, field);
                    if (pair.anchor != decl_a || pair.caret != decl_c) {
                        _.sel_override = true; _.sel_focus = fid;
                        _.sel_has_owner = cur_has_owner; _.sel_owner_key = cur_owner_key; _.sel_owner_gen = cur_owner_gen;
                        _.sel_rev = field.text_rev; _.sel_anchor = pair.anchor; _.sel_caret = pair.caret;
                        _.sel_decl_anchor = field.selection.anchor; _.sel_decl_caret = field.selection.caret;
                    } else { _.sel_override = false; }
                    anchor = pair.anchor; caret = pair.caret;
                } else if (_.sel_override && _.sel_focus.eql(fid) && _.sel_has_owner == cur_has_owner
                    && _.sel_owner_key == cur_owner_key && _.sel_owner_gen == cur_owner_gen
                    && _.sel_rev == field.text_rev && _.sel_decl_anchor == field.selection.anchor
                    && _.sel_decl_caret == field.selection.caret) {
                    anchor = _.sel_anchor; caret = _.sel_caret;
                } else { _.sel_override = false; anchor = decl_a; caret = decl_c; }
                focus_rev = field.text_rev;
            }
        }
        if (!saw_focus_field) _.sel_override = false;

        const d_len = _.scene.slab.decl.len();
        const g_cap = _.scene.slab.shown.ghost_cap;
        const hit_cap = if (d_len > g_cap) d_len else g_cap;
        _.mirror.hits.clearRetainingCapacity();
        if (hit_cap > 0) growVec(*_.mirror.hits, hit_cap)?;
        _.controls.clearRetainingCapacity();
        _.field_control_nodes.clearRetainingCapacity();
        if (fields.len > 0) growVec(*_.field_control_nodes, fields.len)?;

        projectControls(&_.scene.slab.decl, &_.scene.slab.shown, &_.scene.live_meta, &_.scene.slab.projected, *_.mirror)?;
        let focus_in_controls = false;
        let hi: usize = 0;
        while (hi < _.mirror.hits.len) : (hi += 1) {
            const hit = _.mirror.hits.buf[hi];
            const is_btn = switch (hit.kind) { .Button => true, else => false };
            if (!is_btn) continue;
            if (sem := _.scene.a11y.node(hit.id)) {
                if (has_multiline && sem.role == Role.TextField && isMultilineFieldId(fields, hit.id)) continue;
                if (sem.role == Role.TextField) _.field_control_nodes.push(hit.node)?;
                let node = sem.toAbi(sem.label_at, sem.value_at);
                node.x = hit.at.x; node.y = hit.at.y; node.w = hit.at.w; node.h = hit.at.h;
                node.flags = if (hit.overlay) (node.flags | CTRL_OVERLAY) else (node.flags & (255 ^ CTRL_OVERLAY));
                if (node.id == _.scene.eph.focus.bits) focus_in_controls = true;
                _.controls.push(node)?;
            }
        }

        filterNonEditableRuns(
            _.scratch.fb.runs.asSlice(), fields, _.field_control_nodes.asSlice(),
            _.scene.slab.decl.text_at.asSlice(), _.scene.slab.decl.text_len.asSlice(),
            _.scene.slab.decl.bytes.len, _.scene.slab.shown.field_preedit_node,
            _.scene.slab.shown.field_text.len, *_.runs,
        )?;

        let has_fv = false; let fv_at: u32 = 0; let fv_len: u32 = 0;
        if (focus_editable && !focus_in_controls && !_.scene.eph.focus.isNone()) {
            if (isEditableSingleField(fields, _.scene.eph.focus)) {
                if (focus_val_len == 0) { has_fv = true; }
                else {
                    const node: usize = focus_node as usize;
                    if (node < _.scene.slab.decl.text_at.len) {
                        const at = _.scene.slab.decl.text_at.buf[node];
                        const at_u: usize = at as usize;
                        const len_u: usize = focus_val_len as usize;
                        const bytes_len = _.scene.slab.decl.bytes.len;
                        if (at_u <= bytes_len && len_u <= bytes_len - at_u) {
                            has_fv = true; fv_at = at; fv_len = focus_val_len;
                        }
                    }
                }
            }
        }
        _.has_focus_value = has_fv; _.focus_value_at = fv_at; _.focus_value_len = fv_len;

        _.surfaces.clearRetainingCapacity();
        const places = _.scene.slab.shown.surfaces.asSlice();
        let pi: usize = 0;
        while (pi < places.len) : (pi += 1) { _.surfaces.push(SurfaceWire.fromPlacement(places[pi]))?; }

        const fb_text_len = _.scratch.fb.text.len;
        const text_len = if (fb_text_len > 0) fb_text_len else _.scene.slab.decl.bytes.len;
        const hdr = FrameHeader{
            focus_ring: _.scene.slab.shown.focus_anchor != NO_NODE, wakeup: _.wakeup(),
            quads: clampU32(_.scratch.fb.quads.len as u64), tris: clampU32(_.scratch.fb.tris.len as u64),
            icons: clampU32(_.scratch.fb.icons.len as u64), runs: clampU32(_.runs.len as u64),
            glyphs: clampU32(_.scratch.fb.glyphs.len as u64), strokes: clampU32(_.scratch.fb.strokes.len as u64),
            images: clampU32(_.scratch.fb.images.len as u64), clips: clampU32(_.scratch.fb.clips.len as u64),
            text_bytes: clampU32(text_len as u64), controls: clampU32(_.controls.len as u64),
            name_bytes: clampU32(_.scene.a11y.curr.nameBytes().len as u64),
            surfaces: clampU32(_.surfaces.len as u64), focus: _.scene.eph.focus.bits,
            selection_anchor: anchor, selection_caret: caret,
            glass_layers: _.scratch.fb.glass_layers as u32, glyph_layers: _.scratch.fb.glyph_layers as u32,
            quit: false, focus_rev: focus_rev, has_focus_value: has_fv,
            focus_value_at: fv_at, focus_value_len: fv_len, has_modal: hasActiveModalDialog(Msg, &_.scene),
        };
        _.last_header = hdr;
        return hdr;
    }

    fn step(
        *_, comptime App: type, app: *App, now_ns: u64, kind: u32, mods: u32, a: i32, b: i32,
        draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError, on_fn: fn (*App, Msg, *Cmds<Msg>) void ! RaiiColError,
    ): FrameHeader ! RaiiColError {
        return _.stepIme(App, app, now_ns, kind, mods, a, b, "", draw_fn, on_fn);
    }

    fn stepIme(
        *_, comptime App: type, app: *App, now_ns: u64, kind: u32, mods: u32, a: i32, b: i32, ime_text: []const u8,
        draw_fn: fn (&App, *Scene<Msg>) void ! RaiiColError, on_fn: fn (*App, Msg, *Cmds<Msg>) void ! RaiiColError,
    ): FrameHeader ! RaiiColError {
        const snap = _.beginStep(now_ns, kind, mods, a, b);
        const outcome = _.routeHostWireEvent(App, app, snap, ime_text, on_fn)?;
        const key_sel_changed = _.settleStepEvent(snap, outcome) ?? {
            const qh = quitHeader(); _.last_header = qh; return qh;
        };
        * = stepFrame(App, Msg, *_.scene, app, draw_fn, &_.measurer, _.opts, *_.scratch, *_.backend)?;
        return _.finishStep(key_sel_changed);
    }

    fn planFieldEdit(id: u64, basis: u64, command: u32, anchor: u32, caret: u32, data_len: usize): FieldEditPlan? {
        if (_.scene.quit || data_len > MAX_EDIT_BYTES) return null;
        const op = decodeEditOp(command) ?? return null;
        const target = Id{ bits: id };
        const snapped_opt: SnappedField? = if (_.scene.staged)
            snapFieldInDecl(&_.scene.draft_decl, _.scene.draft_fields.asSlice(), target, basis, anchor, caret)
        else
            snapFieldInDecl(&_.scene.slab.decl, _.scene.live_fields.asSlice(), target, basis, anchor, caret);
        const snapped = snapped_opt ?? return null;
        const replaced: usize = if (snapped.anchor > snapped.caret) (snapped.anchor - snapped.caret) else (snapped.caret - snapped.anchor);
        const insert_len: usize = switch (op) { .Type, .Commit, .Paste => data_len, else => 0 };
        if (insert_len > 0 && (snapped.value_len - replaced) + insert_len > MAX_EDIT_BYTES) return null;
        return FieldEditPlan{
            op: op, target: target, anchor: snapped.anchor, caret: snapped.caret,
            had_focus: _.scene.eph.focus.eql(target), owner_before: _.scene.eph.focus_owner,
        };
    }

    fn settleFieldEdit(*_, target: Id, command: u32, ok: bool, had_focus: bool, owner_before: Owner?): bool {
        if (ok && _.sel_override && _.sel_focus.eql(target)) _.sel_override = false;
        if (ok && command == EDIT_SELECT && had_focus && _.scene.eph.focus.eql(target)
            && optOwnerEql(_.scene.eph.focus_owner, owner_before)) {
            const fresh_opt: SelectionPair? = if (_.scene.staged)
                snappedFieldSelection(&_.scene.draft_decl, _.scene.draft_fields.asSlice(), target)
            else
                snappedFieldSelection(&_.scene.slab.decl, _.scene.live_fields.asSlice(), target);
            if (fresh := fresh_opt) {
                if (fresh.anchor == fresh.caret) { * = _.scene.eph.caretTo(target, fresh.caret); }
                else { * = _.scene.eph.select(target, fresh.anchor, fresh.caret); }
                _.scene.eph.deferred_selection = null;
            }
        }
        return ok;
    }

    /// Routes one committed browser text edit into `app` against snapshot revision `basis`.
    fn edit(
        *_, comptime App: type, app: *App, id: u64, time_ns: u64, basis: u64, command: u32,
        anchor: u32, caret: u32, data: []const u8, edit_fn: fn (*App, *Scene<Msg>, Id, FieldChange) bool ! RaiiColError,
    ): bool ! RaiiColError {
        const plan = _.planFieldEdit(id, basis, command, anchor, caret, data.len) ?? return false;
        if (!utf8Valid(data)) return false;
        const change = FieldChange{
            operation: plan.op, selection: Selection{ anchor: plan.anchor, caret: plan.caret },
            text: data, time_ns: time_ns, basis: basis,
        };
        const ok = edit_fn(app, *_.scene, plan.target, change)?;
        if (ok) _.scene.pending = FrameKind.join(_.scene.pending, FrameKind.rebuild(Cause.Msg));
        return _.settleFieldEdit(plan.target, command, ok, plan.had_focus, plan.owner_before);
    }

    /// DOM convenience wrapper converting UTF-16 code-unit selection indices into UTF-8 bytes.
    fn editUtf16(
        *_, comptime App: type, app: *App, id: u64, time_ns: u64, basis: u64, command: u32,
        anchor_u16: u32, caret_u16: u32, data: []const u8, edit_fn: fn (*App, *Scene<Msg>, Id, FieldChange) bool ! RaiiColError,
    ): bool ! RaiiColError {
        const target = Id{ bits: id };
        const decl = if (_.scene.staged) &_.scene.draft_decl else &_.scene.slab.decl;
        const fields = if (_.scene.staged) _.scene.draft_fields.asSlice() else _.scene.live_fields.asSlice();
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            const f = fields[i];
            if (!f.id.eql(target)) continue;
            const node: usize = f.node as usize;
            if (node >= decl.text_at.len) return false;
            const base: usize = decl.text_at.buf[node] as usize;
            const vlen: usize = f.value_len as usize;
            const bytes = decl.bytes.asSlice();
            if (base > bytes.len || vlen > bytes.len - base) return false;
            const value_slice = bytes[base..base + vlen];
            return _.edit(
                App, app, id, time_ns, basis, command,
                clampU32(utf16ToUtf8Offset(value_slice, anchor_u16) as u64),
                clampU32(utf16ToUtf8Offset(value_slice, caret_u16) as u64),
                data, edit_fn,
            );
        }
        return false;
    }

    // --- 12-Plane Copy Methods & Zero-Copy Slice Accessors ---

    fn copyQuads(out: []QuadInst): u32 { return copyAll(QuadInst, _.scratch.fb.quads.asSlice(), out); }
    fn copyTris(out: []TriInst): u32 { return copyAll(TriInst, _.scratch.fb.tris.asSlice(), out); }
    fn copyIcons(out: []IconRun): u32 { return copyAll(IconRun, _.scratch.fb.icons.asSlice(), out); }
    fn copyRuns(out: []TextRun): u32 { return copyAll(TextRun, _.runs.asSlice(), out); }
    fn copyGlyphs(out: []GlyphInst): u32 { return copyAll(GlyphInst, _.scratch.fb.glyphs.asSlice(), out); }
    fn copyStrokes(out: []StrokeInst): u32 { return copyAll(StrokeInst, _.scratch.fb.strokes.asSlice(), out); }
    fn copyImages(out: []ImageInst): u32 { return copyAll(ImageInst, _.scratch.fb.images.asSlice(), out); }
    fn copyClips(out: []ClipRect): u32 { return copyAll(ClipRect, _.scratch.fb.clips.asSlice(), out); }
    fn copyText(out: []u8): u32 { return copyAll(u8, _.textSlice(), out); }
    fn copyControls(out: []A11yNode): u32 { return copyAll(A11yNode, _.controls.asSlice(), out); }
    fn copyNames(out: []u8): u32 { return copyAll(u8, _.scene.a11y.curr.nameBytes(), out); }
    fn copySurfaces(out: []SurfaceWire): u32 { return copyAll(SurfaceWire, _.surfaces.asSlice(), out); }

    fn quadsSlice(): []const QuadInst { return _.scratch.fb.quads.asSlice(); }
    fn trisSlice(): []const TriInst { return _.scratch.fb.tris.asSlice(); }
    fn iconsSlice(): []const IconRun { return _.scratch.fb.icons.asSlice(); }
    fn runsSlice(): []const TextRun { return _.runs.asSlice(); }
    fn glyphsSlice(): []const GlyphInst { return _.scratch.fb.glyphs.asSlice(); }
    fn strokesSlice(): []const StrokeInst { return _.scratch.fb.strokes.asSlice(); }
    fn imagesSlice(): []const ImageInst { return _.scratch.fb.images.asSlice(); }
    fn clipsSlice(): []const ClipRect { return _.scratch.fb.clips.asSlice(); }
    fn textSlice(): []const u8 {
        const fb_text = _.scratch.fb.text.asSlice();
        return if (fb_text.len > 0) fb_text else _.scene.slab.decl.bytes.asSlice();
    }
    fn controlsSlice(): []const A11yNode { return _.controls.asSlice(); }
    fn namesSlice(): []const u8 { return _.scene.a11y.curr.nameBytes(); }
    fn surfacesSlice(): []const SurfaceWire { return _.surfaces.asSlice(); }

    /// Packs the 128-byte `WebFrameHeader` and all 12 planes into a growable `WebFrameSnapshot`.
    fn packSnapshot(*_, out: *WebFrameSnapshot): WebFrameHeader ! RaiiColError {
        out.clear();
        const wire_hdr = _.last_header.toWire();
        out.header = wire_hdr;
        let hdr_bytes: [HEADER_BYTES]u8 = [0; HEADER_BYTES];
        * = writeHeaderBytes(_.last_header, hdr_bytes[0..HEADER_BYTES]);
        out.payload.appendSlice(hdr_bytes[0..HEADER_BYTES])?;
        out.appendPlaneSlice(QuadInst, WebPlaneId.Quads, _.quadsSlice())?;
        out.appendPlaneSlice(TriInst, WebPlaneId.Tris, _.trisSlice())?;
        out.appendPlaneSlice(IconRun, WebPlaneId.Icons, _.iconsSlice())?;
        out.appendPlaneSlice(TextRun, WebPlaneId.Runs, _.runsSlice())?;
        out.appendPlaneSlice(GlyphInst, WebPlaneId.Glyphs, _.glyphsSlice())?;
        out.appendPlaneSlice(StrokeInst, WebPlaneId.Strokes, _.strokesSlice())?;
        out.appendPlaneSlice(ImageInst, WebPlaneId.Images, _.imagesSlice())?;
        out.appendPlaneSlice(ClipRect, WebPlaneId.Clips, _.clipsSlice())?;
        out.appendPlaneSlice(u8, WebPlaneId.Text, _.textSlice())?;
        out.appendPlaneSlice(A11yNode, WebPlaneId.Controls, _.controlsSlice())?;
        out.appendPlaneSlice(u8, WebPlaneId.Names, _.namesSlice())?;
        out.appendPlaneSlice(SurfaceWire, WebPlaneId.Surfaces, _.surfacesSlice())?;
        return wire_hdr;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.scene.~init(); _.scratch.~init(); _.backend.~init(); _.mirror.~init();
        _.runs.~init(); _.controls.~init(); _.surfaces.~init(); _.field_control_nodes.~init();
    }
}
