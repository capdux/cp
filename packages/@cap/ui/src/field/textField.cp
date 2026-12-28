// Origin: Ported from _ref/blood/pkg/ui/field/field.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Single-line TextField subsystem ported from Blood `field/{field,input,layout,host}.blood`:
// directional grapheme selection, word-jump & multi-click drag, IME preedit/commit + UTF-16 cursor,
// bounded coalescing undo/redo stacks, masked password display, horizontal scroll, and paint plan.

import std from "std";
import { ManagedVec, OwnedBytes, OwnedStr, RaiiColError } from "cap:col";
import { decodeUtf8Lossy, encodeUtf8, displayWidth } from "cap:unicode";
import {
    CaretUnit, Edge, EditKeyKind, KeyIn, KeyKind, Mods, Selection,
    cleanLetterSpacing, editKeyOn, editRun, editStep, editUtf16,
    nextUtf8Cluster, nonnegF32, prevUtf8Cluster, snapBoundary, trackedAdvance,
} from "../text/editCore.cp";
import { NativeFieldOffsetsFn, SpanWidthFn, hostFieldOffsets } from "./offsets.cp";

pub const FIELD_HISTORY_BYTES: usize = 1048576;
pub const FIELD_HISTORY_COUNT: usize = 64;
pub const FIELD_GROUP_NS: u64 = 750000000;
pub const FIELD_CLICK_REPEAT_NS: u64 = 450000000;
pub const FIELD_CLICK_REPEAT_DIST: f32 = 4.0;
pub const DEFAULT_MASK_CHAR: u32 = 0x2022;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FieldAction: u8 { Pass = 0, Handled = 1, Changed = 2, Copy = 3, Cut = 4, Paste = 5 }

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FieldEdit: u8 { Separate = 0, Typing = 1, Backspace = 2, Delete = 3 }

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FieldFocus: u8 { Inactive = 0, Visible = 1, BlinkingOff = 2 }

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FieldOperation: u8 { Select = 0, Type = 1, Commit = 2, Paste = 3, Backspace = 4, ForwardDelete = 5, Cut = 6, Undo = 7, Redo = 8 }

@[Copy, Clone, PartialEq, Debug]
pub struct FieldRect { pub x: f32 = 0.0, pub y: f32 = 0.0, pub w: f32 = 0.0, pub h: f32 = 0.0 }

@[Copy, Clone, PartialEq, Debug]
pub struct FieldColor { pub r: f32 = 0.0, pub g: f32 = 0.0, pub b: f32 = 0.0, pub a: f32 = 1.0 }

@[Copy, Clone, PartialEq, Debug]
pub struct FieldInk {
    pub text: FieldColor = FieldColor{ r: 1.0, g: 1.0, b: 1.0, a: 1.0 },
    pub placeholder: FieldColor = FieldColor{ r: 0.6, g: 0.6, b: 0.6, a: 1.0 },
    pub selection: FieldColor = FieldColor{ r: 0.2, g: 0.45, b: 0.9, a: 0.4 },
    pub caret: FieldColor = FieldColor{ r: 1.0, g: 1.0, b: 1.0, a: 1.0 },
    pub caret_width: f32 = 1.5,
}

@[Copy, Clone, PartialEq, Debug]
pub struct ImeCursor {
    pub x: f32 = 0.0, pub y: f32 = 0.0, pub w: f32 = 0.0, pub h: f32 = 0.0,
    pub sel_start: u32 = 0, pub sel_end: u32 = 0, pub active: u32 = 0, pub pad: u32 = 0,
    pub static fn inactive(): ImeCursor { return ImeCursor{}; }
}

@[Copy, Clone, PartialEq, Debug]
pub struct GlyphStop { pub byte: usize = 0, pub x: f32 = 0.0 }

@[Copy, Clone, PartialEq, Debug]
pub struct FieldFont {
    pub size: f32 = 13.0,
    pub face: u8 = 0,
    pub letter_spacing: f32 = 0.0,
    pub tabular_digits: bool = false,

    pub fn featureBits(): u32 {
        const digits: u32 = if (_.tabular_digits) 512 else 0;
        const spacing = cleanLetterSpacing(_.letter_spacing);
        const eff_pt = nonnegF32(_.size);
        if (spacing == 0.0 || !(eff_pt > 0.0)) return digits;
        const em = spacing / eff_pt;
        const raw_units = @abs(em) * 4096.0;
        const units_f: f32 = if (raw_units > 1021.0) 1021.0 else raw_units;
        const scaled: f32 = if (units_f > 256.0) (256.0 + (units_f - 256.0) / 3.0) else units_f;
        const magnitude: u32 = @round(scaled) as u32;
        const sign: u32 = if (em < 0.0 && magnitude > 0) 1024 else 0;
        return digits | sign | magnitude;
    }

    pub fn measureKey(): u32 { return (_.face as u32) | (_.featureBits() << 8); }
}

/// Caret blink timer driven only while awake; never keeps a display link alive just to blink.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FieldBlink {
    pub visible: bool = true,
    pub since: u64 = 0,
    pub period_ns: u64 = 530000000,

    pub fn focus(active: bool): FieldFocus { return if (!active) .Inactive else if (_.visible) .Visible else .BlinkingOff; }
    pub fn wake(*_) { _.since = 0; _.visible = true; }
    pub fn tick(*_, now_ns: u64): bool {
        if (_.since == 0 || now_ns < _.since) _.since = now_ns;
        const show = _.period_ns == 0 || (((now_ns - _.since) / _.period_ns) % 2) == 0;
        const changed = _.visible != show;
        _.visible = show;
        return changed;
    }
}

@[Copy, Clone, PartialEq, Debug]
pub struct FieldPointer {
    pub down: bool = false, pub time: u64 = 0, pub x: f32 = 0.0, pub clicks: u32 = 0,
    pub origin: Selection = Selection{},

    pub fn repeated(x: f32, ns: u64): bool {
        return _.clicks > 0 && ns > _.time && (ns - _.time) <= FIELD_CLICK_REPEAT_NS && @abs(x - _.x) <= FIELD_CLICK_REPEAT_DIST;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FieldChange {
    pub operation: FieldOperation = .Select,
    pub selection: Selection = Selection{},
    pub text: []const u8 = "",
    pub time_ns: u64 = 0,
    pub basis: u64? = null,
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub enum FieldPaintKind: u8 { SelectionBar = 0, TextRun = 1, PlaceholderRun = 2, MarkedUnderline = 3, CaretBar = 4 }

@[Copy, Clone, PartialEq, Debug]
pub struct FieldPaintItem {
    pub kind: FieldPaintKind = .TextRun,
    pub rect: FieldRect = FieldRect{},
    pub color: FieldColor = FieldColor{},
    pub text_off: usize = 0,
    pub text_len: usize = 0,
}

pub struct FieldPaintPlan {
    pub items: ManagedVec<FieldPaintItem>,
    pub text_bytes: OwnedBytes,
    pub static fn init(alloc: std.mem.Allocator): FieldPaintPlan {
        return FieldPaintPlan{ items: ManagedVec<FieldPaintItem>.init(alloc), text_bytes: OwnedBytes.init(alloc) };
    }
    pub fn sliceOf(item: FieldPaintItem): []const u8 {
        return if (item.text_len == 0) "" else _.text_bytes.asSlice()[item.text_off .. item.text_off + item.text_len];
    }
    pub fn deinit(*_) { _.~init(); }
    ~init() { _.items.~init(); _.text_bytes.~init(); }
}

@[Copy, Clone]
struct FieldUndoMeta { off: usize = 0, len: usize = 0, selection: Selection = Selection{} }

/// Bounded undo/redo stack packing all snapshot strings into one `OwnedBytes` buffer.
pub struct FieldStack {
    entries: ManagedVec<FieldUndoMeta>,
    bytes: OwnedBytes,
    pub max_count: usize = FIELD_HISTORY_COUNT,
    pub max_bytes: usize = FIELD_HISTORY_BYTES,

    pub static fn init(alloc: std.mem.Allocator): FieldStack {
        return FieldStack{ entries: ManagedVec<FieldUndoMeta>.init(alloc), bytes: OwnedBytes.init(alloc) };
    }
    pub fn len(): usize { return _.entries.len; }
    pub fn byteCount(): usize { return _.bytes.len; }
    pub fn clear(*_) { _.entries.clearRetainingCapacity(); _.bytes.clearRetainingCapacity(); }

    fn popFront(*_) {
        const oldest = _.entries.orderedRemove(0) ?? return;
        const drop_len = oldest.len;
        if (drop_len > 0 && drop_len <= _.bytes.len) {
            const remain = _.bytes.len - drop_len;
            let k: usize = 0;
            while (k < remain) : (k += 1) { _.bytes.buf[k] = _.bytes.buf[drop_len + k]; }
            _.bytes.truncate(remain);
            let i: usize = 0;
            while (i < _.entries.len) : (i += 1) { _.entries.buf[i].off -= drop_len; }
        }
    }

    pub fn remember(*_, value: []const u8, selection: Selection): void ! RaiiColError {
        if (value.len > _.max_bytes) { _.clear(); return; }
        while (_.entries.len >= _.max_count || _.bytes.len + value.len > _.max_bytes) {
            if (_.entries.len == 0) break;
            _.popFront();
        }
        const off = _.bytes.len;
        _.bytes.appendSlice(value)?;
        _.entries.push(FieldUndoMeta{ off: off, len: value.len, selection: selection })?;
    }

    pub fn takeInto(*_, dst: *OwnedBytes): Selection? ! RaiiColError {
        const meta = _.entries.pop() ?? return null;
        dst.clearRetainingCapacity();
        if (meta.len > 0) dst.appendSlice(_.bytes.asSlice()[meta.off .. meta.off + meta.len])?;
        _.bytes.truncate(meta.off);
        return meta.selection;
    }

    pub fn deinit(*_) { _.~init(); }
    ~init() { _.entries.~init(); _.bytes.~init(); }
}

/// Sanitizes arbitrary text into a single line (newlines/tabs/CRLF -> space; control chars stripped).
pub fn fieldSingleLine(alloc: std.mem.Allocator, src_text: []const u8): OwnedStr ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    out.reserve(src_text.len)?;
    let at: usize = 0;
    let prev_cr = false;
    let enc_buf: [4]u8 = [0; 4];
    while (at < src_text.len) {
        const step = decodeUtf8Lossy(src_text, at);
        at += if (step.len > 0) (step.len as usize) else 1;
        const c = step.codepoint;
        if (c == 0x0A && prev_cr) { prev_cr = false; continue; }
        prev_cr = c == 0x0D;
        if (prev_cr || c == 0x0A || c == 0x09 || c == 0x2028 || c == 0x2029 || c == 0x85) {
            out.appendByte(0x20)?;
        } else if (c >= 32 && (c < 127 || c >= 160)) {
            const n = encodeUtf8(c, enc_buf[0..4]) catch 0;
            if (n > 0) out.appendSlice(enc_buf[0..n])?;
        }
    }
    ok = true;
    return out;
}

fn fieldLimit(x: f32, lo: f32, hi: f32): f32 { return if (x < lo) lo else if (x > hi) hi else x; }

/// Reveals `caret_x` inside `viewport_w` with a 20% (max 14pt) lookahead margin.
pub fn fieldRevealScroll(prev_scroll: f32, caret_x: f32, line_w: f32, viewport_w: f32): f32 {
    const room: f32 = if (viewport_w > 1.5) (viewport_w - 1.5) else 0.0;
    if (!(room > 0.0 && line_w > room && std.math.isFinite(caret_x) && std.math.isFinite(line_w))) return 0.0;
    const margin = fieldLimit(room * 0.2, 0.0, 14.0);
    const max_scroll = line_w - room;
    let offset: f32 = if (std.math.isFinite(prev_scroll)) fieldLimit(prev_scroll, 0.0, max_scroll) else 0.0;
    if (caret_x < offset) { offset = caret_x - margin; }
    else if (caret_x > offset + room) { offset = caret_x - room + margin; }
    return fieldLimit(offset, 0.0, max_scroll);
}

fn fieldSpliceInto(dst: *OwnedBytes, src: []const u8, lo: usize, hi: usize, insert: []const u8): void ! RaiiColError {
    dst.clearRetainingCapacity();
    dst.reserve(src.len - (hi - lo) + insert.len)?;
    dst.appendSlice(src[0..lo])?;
    dst.appendSlice(insert)?;
    dst.appendSlice(src[hi..src.len])?;
}

fn appendMaskedDisplay(dst: *OwnedBytes, src: []const u8, mask_cp: u32): void ! RaiiColError {
    dst.clearRetainingCapacity();
    let enc_buf: [4]u8 = [0; 4];
    const safe_cp: u32 = if (mask_cp >= 32 && mask_cp <= 0x10FFFF && !(mask_cp >= 0xD800 && mask_cp <= 0xDFFF)) mask_cp else DEFAULT_MASK_CHAR;
    const glyph_len = encodeUtf8(safe_cp, enc_buf[0..4]) catch 3;
    let at: usize = 0;
    while (at < src.len) {
        at = nextUtf8Cluster(src, at, src.len);
        dst.appendSlice(enc_buf[0..glyph_len])?;
    }
}

/// Shaped single-line stop map owned by a `TextField`.
pub struct FieldLine {
    pub dirty: bool = true,
    pub host: u64 = 0,
    pub font: FieldFont = FieldFont{},
    pub masked_shaped: bool = false,
    pub mask_cp_shaped: u32 = DEFAULT_MASK_CHAR,
    pub bytes: ManagedVec<usize>,
    pub x: ManagedVec<f32>,
    pub width: f32 = 0.0,
    pub scroll: f32 = 0.0,
    pub ordered: bool = true,

    pub static fn init(alloc: std.mem.Allocator): FieldLine {
        return FieldLine{ bytes: ManagedVec<usize>.init(alloc), x: ManagedVec<f32>.init(alloc) };
    }

    pub fn reset(*_) {
        _.dirty = true; _.host = 0; _.font = FieldFont{}; _.masked_shaped = false; _.mask_cp_shaped = DEFAULT_MASK_CHAR;
        _.bytes.clearRetainingCapacity(); _.x.clearRetainingCapacity(); _.width = 0.0; _.scroll = 0.0; _.ordered = true;
    }

    pub fn shape(
        *_, alloc: std.mem.Allocator, logical_text: []const u8, host: u64, font: FieldFont,
        masked: bool, mask_cp: u32, native_fn: NativeFieldOffsetsFn?, width_fn: SpanWidthFn?, user_data: usize,
    ): void ! RaiiColError {
        const clean = FieldFont{ size: nonnegF32(font.size), face: font.face, letter_spacing: cleanLetterSpacing(font.letter_spacing), tabular_digits: font.tabular_digits };
        if (!_.dirty && _.host == host && _.font.size == clean.size && _.font.face == clean.face &&
            _.font.letter_spacing == clean.letter_spacing && _.font.tabular_digits == clean.tabular_digits &&
            _.masked_shaped == masked && _.mask_cp_shaped == mask_cp) return;
        _.host = host; _.font = clean; _.masked_shaped = masked; _.mask_cp_shaped = mask_cp;
        _.dirty = false; _.bytes.clearRetainingCapacity(); _.x.clearRetainingCapacity(); _.width = 0.0; _.ordered = true;

        let at: usize = 0;
        _.bytes.push(0)?;
        while (at < logical_text.len) { at = nextUtf8Cluster(logical_text, at, logical_text.len); _.bytes.push(at)?; }
        const count = _.bytes.len;

        let masked_buf = OwnedBytes.init(alloc);
        defer masked_buf.~init();
        let masked_stops = ManagedVec<usize>.init(alloc);
        defer masked_stops.~init();
        if (masked && logical_text.len > 0) {
            appendMaskedDisplay(*masked_buf, logical_text, mask_cp)?;
            const step_bytes: usize = if (count > 1) (masked_buf.len / (count - 1)) else 0;
            masked_stops.reserve(count)?;
            let ci: usize = 0;
            while (ci < count) : (ci += 1) { masked_stops.appendAssumeCapacity(ci * step_bytes); }
        }
        const shape_text = if (masked) masked_buf.asSlice() else logical_text;
        const shape_stops = if (masked) masked_stops.asSlice() else _.bytes.asSlice();

        if (host != 0 && shape_text.len > 0 && clean.size > 0.0 && (native_fn != null || width_fn != null)) {
            const got = hostFieldOffsets(alloc, host, shape_text, clean.size, clean.measureKey() as u64, shape_stops, *_.x, native_fn, width_fn, user_data)?;
            if (got == count) {
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    const xv = _.x.buf[i];
                    if (xv < _.width) _.ordered = false;
                    if (xv > _.width) _.width = xv;
                }
            } else { _.x.clearRetainingCapacity(); }
        }
        if (_.x.len > 0) return;

        _.x.reserve(count)?;
        _.x.appendAssumeCapacity(0.0);
        let i: usize = 1;
        while (i < count) : (i += 1) {
            const cells: usize = displayWidth(shape_text[shape_stops[i - 1] .. shape_stops[i]]);
            _.width = nonnegF32(_.width + trackedAdvance((cells as f32) * clean.size * 0.55, clean.letter_spacing));
            _.x.appendAssumeCapacity(_.width);
        }
    }

    pub fn offset(byte: usize): f32 {
        let lo: usize = 0;
        let hi = _.bytes.len;
        if (hi == 0) return 0.0;
        while (lo + 1 < hi) {
            const mid = (lo + hi) / 2;
            if (_.bytes.buf[mid] <= byte) { lo = mid; } else { hi = mid; }
        }
        return _.x.buf[lo];
    }

    pub fn nearest(target: f32): usize {
        const count = _.x.len;
        if (count <= 1) return 0;
        let lo: usize = 0;
        let hi = count - 1;
        if (_.ordered) {
            while (lo < hi) {
                const mid = (lo + hi) / 2;
                if (target < (_.x.buf[mid] + _.x.buf[mid + 1]) * 0.5) { hi = mid; } else { lo = mid + 1; }
            }
        } else {
            let i: usize = 1;
            while (i < count) : (i += 1) {
                if (@abs(target - _.x.buf[i]) < @abs(target - _.x.buf[lo])) lo = i;
            }
        }
        return lo;
    }

    pub fn deinit(*_) { _.~init(); }
    ~init() { _.bytes.~init(); _.x.~init(); }
}

/// Complete single-line text editor with directional selection, IME, undo/redo, masking & scroll.
pub struct TextField {
    alloc: std.mem.Allocator,
    pub read_only: bool = false,
    pub masked: bool = false,
    pub mask_cp: u32 = DEFAULT_MASK_CHAR,
    pub ended_preedit: bool = false,
    value: OwnedBytes,
    pub rev: u64 = 0,
    pub selection: Selection = Selection{},
    marked_line: OwnedBytes,
    pub marked: Selection = Selection{},
    pub clause: Selection = Selection{},
    undo_stack: FieldStack,
    redo_stack: FieldStack,
    pub group: FieldEdit = .Separate,
    pub last_edit_ns: u64 = 0,
    pub pointer: FieldPointer = FieldPointer{},
    pub line: FieldLine,

    pub static fn init(alloc: std.mem.Allocator): TextField {
        return TextField{
            alloc: alloc, value: OwnedBytes.init(alloc), marked_line: OwnedBytes.init(alloc),
            undo_stack: FieldStack.init(alloc), redo_stack: FieldStack.init(alloc), line: FieldLine.init(alloc),
        };
    }

    pub static fn initMasked(alloc: std.mem.Allocator, bullet_cp: u32): TextField {
        let f = TextField.init(alloc);
        f.masked = true;
        f.mask_cp = if (bullet_cp == 0) DEFAULT_MASK_CHAR else bullet_cp;
        return f;
    }

    pub fn text(): []const u8 { return _.value.asSlice(); }
    pub fn markedText(): []const u8 { return _.marked_line.asSlice(); }
    pub fn len(): usize { return _.value.len; }
    pub fn undoCount(): usize { return _.undo_stack.len(); }
    pub fn redoCount(): usize { return _.redo_stack.len(); }
    pub fn scrollX(): f32 { return _.line.scroll; }
    pub fn lineWidth(): f32 { return _.line.width; }
    pub fn setReadOnly(*_, ro: bool) { _.read_only = ro; }
    pub fn setMasked(*_, enabled: bool) { if (_.masked != enabled) { _.masked = enabled; _.line.dirty = true; } }

    pub fn displayTextInto(dst: *OwnedBytes): void ! RaiiColError {
        const src = if (_.marked_line.len > 0) _.marked_line.asSlice() else _.value.asSlice();
        if (_.masked) { appendMaskedDisplay(dst, src, _.mask_cp)?; }
        else { dst.clearRetainingCapacity(); dst.appendSlice(src)?; }
    }

    pub fn set(*_, src_text: []const u8): void ! RaiiColError {
        let clean = fieldSingleLine(_.alloc, src_text)?;
        defer clean.~init();
        _.rev += 1;
        _.value.clearRetainingCapacity();
        _.value.appendSlice(clean.asSlice())?;
        _.selection = Selection{ anchor: _.value.len, caret: _.value.len };
        _.undo_stack.clear(); _.redo_stack.clear(); _.blur(); _.line.reset();
    }

    pub fn selected(): []const u8 {
        const lo = _.selection.start();
        const hi = _.selection.end();
        const v = _.value.asSlice();
        if (lo >= v.len || hi <= lo) return "";
        return v[lo .. (if (hi > v.len) v.len else hi)];
    }

    pub fn unmark(*_) {
        if (_.marked_line.len == 0) return;
        _.marked_line.clearRetainingCapacity();
        _.marked = Selection{}; _.clause = Selection{}; _.line.dirty = true;
    }

    pub fn blur(*_) { _.unmark(); _.group = .Separate; _.ended_preedit = false; _.pointer = FieldPointer{}; }
    fn place(*_, anchor: usize, caret: usize) { _.unmark(); _.group = .Separate; _.ended_preedit = false; _.selection = Selection{ anchor: anchor, caret: caret }; }
    pub fn select(*_, anchor: usize, caret: usize) { _.place(snapBoundary(_.value.asSlice(), anchor, .Before), snapBoundary(_.value.asSlice(), caret, .Before)); }
    pub fn selectAll(*_) { _.place(0, _.value.len); }

    pub fn preedit(*_, pre_text: []const u8, start: usize, end: usize): void ! RaiiColError {
        if (_.read_only) return;
        _.ended_preedit = _.marked_line.len > 0;
        _.unmark(); _.group = .Separate;
        let clean = fieldSingleLine(_.alloc, pre_text)?;
        defer clean.~init();
        if (clean.len == 0) return;
        const lo = _.selection.start();
        fieldSpliceInto(*_.marked_line, _.value.asSlice(), lo, _.selection.end(), clean.asSlice())?;
        _.marked = Selection{ anchor: lo, caret: lo + clean.len };
        _.clause = Selection{ anchor: lo + snapBoundary(clean.asSlice(), start, .Before), caret: lo + snapBoundary(clean.asSlice(), end, .Before) };
        _.line.dirty = true;
    }

    fn applyEdit(*_, lo: usize, hi: usize, ins_text: []const u8, kind: FieldEdit, ns: u64): FieldAction ! RaiiColError {
        if (_.read_only) return .Handled;
        _.unmark(); _.ended_preedit = false;
        if (lo == hi && ins_text.len == 0) return .Handled;
        const cur = _.value.asSlice();
        if (std.mem.eql(u8, cur[lo..hi], ins_text)) { _.place(hi, hi); return .Handled; }
        const merge = kind != .Separate && _.group == kind && _.selection.isEmpty() && ns >= _.last_edit_ns && (ns - _.last_edit_ns) <= FIELD_GROUP_NS;
        if (!merge) _.undo_stack.remember(cur, _.selection)?;
        _.redo_stack.clear(); _.group = kind; _.last_edit_ns = ns;
        if (lo == cur.len && hi == cur.len) {
            _.value.appendSlice(ins_text)?;
        } else {
            let next_val = OwnedBytes.init(_.alloc);
            defer next_val.~init();
            fieldSpliceInto(*next_val, cur, lo, hi, ins_text)?;
            _.value.clearRetainingCapacity();
            _.value.appendSlice(next_val.asSlice())?;
        }
        _.rev += 1;
        const caret = snapBoundary(_.value.asSlice(), lo + ins_text.len, .After);
        _.selection = Selection{ anchor: caret, caret: caret };
        _.pointer = FieldPointer{}; _.line.dirty = true;
        return .Changed;
    }

    pub fn paste(*_, clip_text: []const u8): FieldAction ! RaiiColError {
        let clean = fieldSingleLine(_.alloc, clip_text)?;
        defer clean.~init();
        if (clean.len == 0) return .Handled;
        return _.applyEdit(_.selection.start(), _.selection.end(), clean.asSlice(), .Separate, 0);
    }

    pub fn cut(*_): FieldAction ! RaiiColError { return _.applyEdit(_.selection.start(), _.selection.end(), "", .Separate, 0); }

    pub fn commit(*_, inp_text: []const u8, ns: u64): FieldAction ! RaiiColError {
        if (_.read_only) return .Handled;
        const composed = _.marked_line.len > 0 || _.ended_preedit;
        _.ended_preedit = false; _.unmark();
        let clean = fieldSingleLine(_.alloc, inp_text)?;
        defer clean.~init();
        if (clean.len == 0) return .Handled;
        const kind: FieldEdit = if (composed || nextUtf8Cluster(clean.asSlice(), 0, clean.len) < clean.len) .Separate else .Typing;
        return _.applyEdit(_.selection.start(), _.selection.end(), clean.asSlice(), kind, ns);
    }

    pub fn commitIme(*_, ime_text: []const u8, ns: u64): FieldAction ! RaiiColError {
        if (_.read_only) return .Handled;
        _.group = .Separate; _.ended_preedit = true;
        return _.commit(ime_text, ns);
    }

    fn applyHistory(*_, is_redo: bool): FieldAction ! RaiiColError {
        if (_.read_only) return .Handled;
        _.blur();
        let snap_text = OwnedBytes.init(_.alloc);
        defer snap_text.~init();
        const opt_sel = if (is_redo) _.redo_stack.takeInto(*snap_text)? else _.undo_stack.takeInto(*snap_text)?;
        const sel = opt_sel ?? return .Handled;
        if (is_redo) { _.undo_stack.remember(_.value.asSlice(), _.selection)?; }
        else { _.redo_stack.remember(_.value.asSlice(), _.selection)?; }
        _.selection = sel;
        _.value.clearRetainingCapacity(); _.value.appendSlice(snap_text.asSlice())?;
        _.rev += 1; _.line.dirty = true;
        return .Changed;
    }

    pub fn undo(*_): FieldAction ! RaiiColError { return _.applyHistory(false); }
    pub fn redo(*_): FieldAction ! RaiiColError { return _.applyHistory(true); }

    pub fn moveCaret(*_, right: bool, extend: bool, unit: CaretUnit): FieldAction {
        const s = _.selection;
        const v = _.value.asSlice();
        const to: usize = if (!extend && unit == .Grapheme && !s.isEmpty()) (if (right) s.end() else s.start())
            else editStep(v, 0, v.len, s.caret, right, unit);
        _.place(if (extend) s.anchor else to, to);
        return .Handled;
    }

    pub fn deleteUnit(*_, right: bool, unit: CaretUnit, ns: u64): FieldAction ! RaiiColError {
        const range = _.selection;
        if (!range.isEmpty()) return _.cut();
        const v = _.value.asSlice();
        const to = editStep(v, 0, v.len, range.caret, right, unit);
        const kind: FieldEdit = if (unit != .Grapheme) .Separate else if (right) .Delete else .Backspace;
        const span = Selection{ anchor: range.caret, caret: to };
        return _.applyEdit(span.start(), span.end(), "", kind, ns);
    }

    pub fn textInput(*_, cp: u32, mods: Mods, ns: u64): FieldAction ! RaiiColError {
        if (mods.cmd || mods.ctrl || cp < 32 || cp == 127 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return .Pass;
        let buf: [4]u8 = [0; 4];
        const n = encodeUtf8(cp, buf[0..4]) catch return .Pass;
        return _.commit(buf[0..n], ns);
    }

    pub fn key(*_, key_in: KeyIn, mods: Mods, ns: u64): FieldAction ! RaiiColError {
        return _.keyOn(key_in, mods, ns, @import("builtin").os.tag == .macos);
    }

    pub fn keyOn(*_, key_in: KeyIn, mods: Mods, ns: u64, mac: bool): FieldAction ! RaiiColError {
        const ek = editKeyOn(key_in, mods, mac);
        if (ek.kind == .Pass) return if (key_in.kind == .Space && !mods.cmd && !mods.ctrl) _.commit(" ", ns) else .Pass;
        if (ek.kind == .SelectAll) { _.selectAll(); return .Handled; }
        if (ek.kind == .Copy) return if (_.masked) .Handled else if (_.selection.isEmpty()) .Pass else .Copy;
        if (ek.kind == .Cut) return if (_.read_only || _.masked || _.selection.isEmpty()) .Handled else .Cut;
        if (ek.kind == .Paste) return if (_.read_only) .Handled else .Paste;
        if (ek.kind == .Undo) return _.undo();
        if (ek.kind == .Redo) return _.redo();
        if (ek.kind == .Move) return _.moveCaret(ek.right, ek.extend, ek.unit);
        if (ek.kind == .Delete) return _.deleteUnit(ek.right, ek.unit, ns);
        return .Pass;
    }

    pub fn press(*_, at: usize, x: f32, extend: bool, ns: u64) {
        const p = _.pointer;
        const clicks: u32 = if (!extend && p.repeated(x, ns)) ((p.clicks % 3) + 1) else 1;
        const v = _.value.asSlice();
        const caret = snapBoundary(v, at, .Before);
        let span = Selection{};
        if (clicks == 3) { span = Selection{ anchor: 0, caret: v.len }; }
        else if (clicks == 2) { const run = editRun(v, 0, v.len, caret); span = Selection{ anchor: run.start, caret: run.end }; }
        else { span = Selection{ anchor: if (extend) _.selection.anchor else caret, caret: caret }; }
        _.place(span.anchor, span.caret);
        _.pointer = FieldPointer{ down: true, time: ns, x: x, clicks: clicks, origin: span };
    }

    pub fn drag(*_, at: usize) {
        const p = _.pointer;
        if (!p.down || p.clicks == 3) return;
        const v = _.value.asSlice();
        const caret = snapBoundary(v, at, .Before);
        const origin = p.origin;
        if (p.clicks != 2) { _.place(origin.anchor, caret); }
        else if (caret < origin.start()) { const run = editRun(v, 0, v.len, caret); _.place(origin.end(), run.start); }
        else if (caret > origin.end()) { const run = editRun(v, 0, v.len, prevUtf8Cluster(v, 0, caret)); _.place(origin.start(), run.end); }
        else { _.place(origin.anchor, origin.caret); }
    }

    pub fn release(*_) { _.pointer.down = false; }

    pub fn accepts(displayed_rev: u64, change: FieldChange): bool {
        if (basis_rev := change.basis) return basis_rev == _.rev;
        return displayed_rev == _.rev || _.selection.eql(change.selection);
    }

    pub fn applyChange(*_, change: FieldChange): FieldAction ! RaiiColError {
        if (basis_rev := change.basis) { if (basis_rev != _.rev) return .Pass; }
        if (!_.selection.eql(change.selection)) _.select(change.selection.anchor, change.selection.caret);
        if (change.operation == .Select) return .Handled;
        if (change.operation == .Type) return _.commit(change.text, change.time_ns);
        if (change.operation == .Commit) return _.commitIme(change.text, change.time_ns);
        if (change.operation == .Paste) return _.paste(change.text);
        if (change.operation == .Backspace) return _.deleteUnit(false, .Grapheme, change.time_ns);
        if (change.operation == .ForwardDelete) return _.deleteUnit(true, .Grapheme, change.time_ns);
        if (change.operation == .Cut) return _.cut();
        if (change.operation == .Undo) return _.undo();
        if (change.operation == .Redo) return _.redo();
        return .Pass;
    }

    fn activeRange(): Selection { return if (_.marked_line.len > 0) _.clause else _.selection; }

    pub fn layout(*_, host: u64, font: FieldFont, width: f32, native_fn: NativeFieldOffsetsFn?, width_fn: SpanWidthFn?, user_data: usize): void ! RaiiColError {
        const src = if (_.marked_line.len > 0) _.marked_line.asSlice() else _.value.asSlice();
        _.line.shape(_.alloc, src, host, font, _.masked, _.mask_cp, native_fn, width_fn, user_data)?;
        _.line.scroll = fieldRevealScroll(_.line.scroll, _.line.offset(_.activeRange().caret), _.line.width, width);
    }

    pub fn layoutHeadless(*_, font: FieldFont, width: f32): void ! RaiiColError { _.layout(0, font, width, null, null, 0)?; }

    pub fn hit(x: f32): usize {
        if (_.line.dirty || _.line.x.len == 0) return if (x <= 0.0) 0 else _.value.len;
        const byte = _.line.bytes.buf[_.line.nearest(x + _.line.scroll)];
        if (_.marked_line.len == 0 || byte <= _.marked.start()) return byte;
        if (byte < _.marked.end()) return _.selection.start();
        return _.selection.end() + (byte - _.marked.end());
    }

    pub fn caretX(): f32 { return _.line.offset(_.activeRange().caret) - _.line.scroll; }

    pub fn byteX(byte: usize): f32? {
        if (_.line.dirty || _.marked_line.len != 0 || _.line.bytes.len == 0 || _.line.bytes.len != _.line.x.len) return null;
        return _.line.offset(if (byte > _.value.len) _.value.len else byte) - _.line.scroll;
    }

    pub fn imeCursor(viewport: FieldRect): ImeCursor {
        if (_.read_only) return ImeCursor.inactive();
        const s = _.selection;
        const v = _.value.asSlice();
        const lo = editUtf16(v, 0, v.len, s.start());
        const hi: u32 = if (s.isEmpty()) lo else editUtf16(v, 0, v.len, s.end());
        return ImeCursor{ x: viewport.x + _.caretX(), y: viewport.y, w: 1.5, h: viewport.h, sel_start: lo, sel_end: hi, active: 1 };
    }

    pub fn appendStops(out: *ManagedVec<GlyphStop>): u32 ! RaiiColError {
        if (_.line.dirty || _.marked_line.len != 0) return 0;
        let i: usize = 0;
        while (i < _.line.bytes.len) : (i += 1) {
            out.push(GlyphStop{ byte: _.line.bytes.buf[i], x: _.line.x.buf[i] - _.line.scroll })?;
        }
        return _.line.bytes.len as u32;
    }

    pub fn pointerDown(*_, viewport: FieldRect, x: f32, extend: bool, ns: u64) {
        const local = x - viewport.x;
        let at = _.hit(local);
        if (!extend && _.pointer.clicks == 1 && _.pointer.repeated(x, ns) &&
            at > 0 && _.line.ordered && !_.line.dirty && _.marked_line.len == 0 &&
            _.line.offset(at) > local + _.line.scroll)
        {
            at = prevUtf8Cluster(_.value.asSlice(), 0, at);
        }
        _.press(at, x, extend, ns);
    }

    pub fn pointerMove(*_, viewport: FieldRect, x: f32): bool {
        if (!_.pointer.down) return false;
        _.drag(_.hit(x - viewport.x));
        return true;
    }

    pub fn pointerUp(*_): bool { if (!_.pointer.down) return false; _.release(); return true; }

    /// Emits a headless `FieldPaintPlan` (selection bar, windowed text run, IME underline, caret).
    pub fn paintPlan(alloc: std.mem.Allocator, viewport: FieldRect, placeholder: []const u8, ink: FieldInk, focus: FieldFocus): FieldPaintPlan ! RaiiColError {
        let plan = FieldPaintPlan.init(alloc);
        let ok = false;
        defer if (!ok) plan.~init();
        if (viewport.w <= 0.0 || viewport.h <= 0.0) { ok = true; return plan; }

        const s = _.activeRange();
        if (focus != .Inactive && !s.isEmpty()) {
            const a = _.line.offset(s.anchor);
            const b = _.line.offset(s.caret);
            const sx = viewport.x + (if (a < b) a else b) - _.line.scroll;
            const left = fieldLimit(sx, viewport.x, viewport.x + viewport.w);
            const right = fieldLimit(sx + @abs(a - b), viewport.x, viewport.x + viewport.w);
            if (right > left) {
                plan.items.push(FieldPaintItem{ kind: .SelectionBar, rect: FieldRect{ x: left, y: viewport.y, w: right - left, h: viewport.h }, color: ink.selection })?;
            }
        }
        const has_marked = _.marked_line.len > 0;
        if (has_marked || _.value.len > 0) {
            const raw_src = if (has_marked) _.marked_line.asSlice() else _.value.asSlice();
            let start_b: usize = 0;
            let end_b: usize = raw_src.len;
            let origin: f32 = 0.0;
            let run_w: f32 = _.line.width;
            const count = _.line.bytes.len;
            if (count > 512 && _.line.ordered) {
                const left_i = _.line.nearest(_.line.scroll);
                const right_i = _.line.nearest(_.line.scroll + viewport.w);
                const first_i: usize = if (left_i > 12) (left_i - 12) else 0;
                const last_i: usize = if (right_i + 12 < count) (right_i + 12) else (count - 1);
                start_b = _.line.bytes.buf[first_i];
                end_b = _.line.bytes.buf[last_i];
                origin = _.line.x.buf[first_i];
                run_w = _.line.x.buf[last_i] - origin;
            }
            const off = plan.text_bytes.len;
            if (_.masked) {
                let tmp = OwnedBytes.init(alloc);
                defer tmp.~init();
                appendMaskedDisplay(*tmp, raw_src[start_b..end_b], _.mask_cp)?;
                plan.text_bytes.appendSlice(tmp.asSlice())?;
            } else {
                plan.text_bytes.appendSlice(raw_src[start_b..end_b])?;
            }
            plan.items.push(FieldPaintItem{
                kind: .TextRun, rect: FieldRect{ x: viewport.x + (origin - _.line.scroll), y: viewport.y, w: run_w + 2.0, h: viewport.h },
                color: ink.text, text_off: off, text_len: plan.text_bytes.len - off,
            })?;
            if (has_marked) {
                const ma = _.line.offset(_.marked.anchor);
                const mb = _.line.offset(_.marked.caret);
                const mx = viewport.x + (if (ma < mb) ma else mb) - _.line.scroll;
                const left = fieldLimit(mx, viewport.x, viewport.x + viewport.w);
                const right = fieldLimit(mx + @abs(ma - mb), viewport.x, viewport.x + viewport.w);
                if (right > left) {
                    plan.items.push(FieldPaintItem{ kind: .MarkedUnderline, rect: FieldRect{ x: left, y: viewport.y + viewport.h - 1.0, w: right - left, h: 1.0 }, color: ink.caret })?;
                }
            }
        } else if (placeholder.len > 0) {
            const off = plan.text_bytes.len;
            plan.text_bytes.appendSlice(placeholder)?;
            plan.items.push(FieldPaintItem{ kind: .PlaceholderRun, rect: viewport, color: ink.placeholder, text_off: off, text_len: placeholder.len })?;
        }
        if (focus == .Visible && s.isEmpty()) {
            const cx = viewport.x + _.caretX();
            const left = fieldLimit(cx, viewport.x, viewport.x + viewport.w);
            const right = fieldLimit(cx + ink.caret_width, viewport.x, viewport.x + viewport.w);
            if (right > left) {
                plan.items.push(FieldPaintItem{ kind: .CaretBar, rect: FieldRect{ x: left, y: viewport.y, w: right - left, h: viewport.h }, color: ink.caret })?;
            }
        }
        ok = true;
        return plan;
    }

    pub fn deinit(*_) { _.~init(); }
    ~init() { _.value.~init(); _.marked_line.~init(); _.undo_stack.~init(); _.redo_stack.~init(); _.line.~init(); }
}
