// Origin: Ported from _ref/blood/pkg/ui/view.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Declarative View Builder (`View<Msg>`, `Group`, `KeyScope`, `ProbePrune`) supporting LIFO and
// closure-scoped containers (`col`/`row`/`stack`/`scroll`/`grid`/`list`/`vstack`/`hstack`/`zstack`),
// leaves (`text`/`button`/`toggle`/`spacer`/`rect`/`icon`/`image`/`surface`/`canvas`/`field`),
// style interning, springs, memoization, event handlers (`onClick`/`onRightClick`/`onDrag`/
// `onInput`/`key`/`onKey`), virtual `scope` message mapping, and accessibility `describe*` marks.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    Color, Id, ImageId, LiveAt, NO_KEY, NO_NODE, ROOT_KEY, Rect, TriInst, clamp01,
    isFiniteF32, key, nonnegF32,
} from "../gpu/abi.cp";
import {
    Align, BoxSpec, Direction, Font, GridTrack, IconKind, IconSpec, IconTint, Insets,
    Justify, OpacityWindow, Size, Sizing, Style, StyleId, TextAlign,
} from "../style.cp";
import { PaintAt, PaintRect, PaintTextAt, Pin } from "../gpu/paint.cp";
import { GridKindData, IconAt, ImageAt, NodeKind } from "../gpu/encodePrimitives.cp";
import { KeyIn, Mods, Selection } from "../text/editCore.cp";
import { HostText, MeasureTextFn, TextMeasureCache } from "../text/measureCache.cp";
import { FieldAction, FieldChange, GlyphStop, TextField } from "../field/textField.cp";
import {
    ControlRegistry, DragEvent, DragRequest, FieldBinding, FieldInputOwner, FieldKind,
    FieldRequest, FieldSpec, INPUT_REPLY_MASKED, INPUT_REPLY_NONE, INPUT_REPLY_PASS,
    INPUT_REPLY_SEND, INPUT_REPLY_TAKE, InputEvent, InputMask, InputRequest, KeyBind,
    Reply, ReplyTag, SimpleFieldBook, SimpleFieldScope, fieldSingleLine, hashKeyIn, hashMods,
} from "./events.cp";
import {
    CHECKED, DISABLED, EXPANDED, ListAt, MemoBook, MemoHandle, MemoRecording, MemoSpan,
    NO_SLOT, SELECTABLE, SELECTED, Share, SpringScope, SpringToken, Sticky, SurfaceAt, TimeVal,
    TriAt, VIEW_MARK_CLICK_LABEL, VIEW_MARK_FOCUS_REQ, VIEW_MARK_IMAGE, VIEW_MARK_LABEL,
    VIEW_MARK_LIVE_POLITE, VIEW_MARK_LOCALE, VIEW_MARK_PANE_TITLE, VIEW_MARK_RADIO,
    VIEW_MARK_RANGE, VIEW_MARK_RANGE_ADJ, VIEW_MARK_SLIDER, VIEW_MARK_TRAVERSAL, VIEW_READ_ONLY,
    ViewDecl, ViewMark, ViewMarkQuery, ViewSpringBook, CanvasCtx, canvasFinish, findRightClickSlot,
    hasNodeMark, insertMarkSorted, isButtonNodeKind, isScrollNodeKind, isTextNodeKind,
    sanitizeInsets, spliceChildDecl, viewFieldFlags,
} from "./node.cp";

pub struct FieldSlotFont {
    slot: u32 = 0,
    font: Font = Font{},
}

// --- Scopes, Probe Pruning & Linear-Style LIFO `Group` Handle ---

/// Virtual key prefix pushed by `View.scope` without inserting a layout node.
pub struct KeyScope {
    depth: usize = 0,
    id: Id = NO_KEY,
}

/// Pruning state for a scratch event probe draw (`View.is_probe == true`).
pub enum ProbePrune: u8 {
    Off = 0,
    Active = 1,
    Satisfied = 2,
}

let g_group_gen: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

fn nextGroupGen(): u64 {
    const id = g_group_gen.fetchAdd(1, .monotonic);
    return if (id == 0) g_group_gen.fetchAdd(1, .monotonic) else id;
}

/// An open container token closed exactly once by `View.end` / `View.tryEnd` in strict LIFO order.
pub struct Group {
    node: u32 = NO_NODE,
    gen: u64 = 0,

    fn nodeIndex(): u32 { return _.node; }
    fn isValid(): bool { return _.node != NO_NODE && _.gen != 0; }
}

/// Canvas begin token returned by `View.canvasBegin` / `View.canvasBeginStyled`.
pub struct CanvasBegin {
    node: u32 = NO_NODE,
    start_stroke: u32 = 0,
}

/// Errors returned by LIFO group pairing or view finalization assertions.
pub err ViewError {
    UnclosedGroups,
    UnclosedMemos,
    UnclosedScopes,
    LifoGroupMismatch,
    OutOfMemory,
}

fn mapColErr(e: RaiiColError): ViewError {
    * = e;
    return ViewError.OutOfMemory;
}

fn subCap(cap: usize, min_v: usize, max_v: usize): usize {
    if (cap == 0) return 0;
    const base = cap / 4;
    if (base < min_v) return if (min_v < max_v) min_v else max_v;
    return if (base > max_v) max_v else base;
}

fn splitmixAuto(z_in: u64): u64 {
    let z = (z_in ^ (z_in >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

fn autoAvalanche(tag: u64, h: u64): u64 {
    const gamma: u64 = 0x9e3779b97f4a7c15;
    return splitmixAuto((h ^ (tag *% gamma)) +% gamma);
}

fn autoStepKey(parent: Id, local_hash: u64): Id {
    const bits: u64 = std.math.rotl(u64, parent.bits, 13) ^ local_hash;
    return Id{ bits: if (bits == 0) 1 else bits };
}

fn fillAncestorTrail(d: &ViewDecl, start: usize, trail: *ManagedVec<Id>, require_named: bool): bool ! RaiiColError {
    const n = d.len();
    const parents = d.parent.asSlice();
    const ids = d.id.asSlice();
    let cur = start;
    while (true) {
        const p = parents[cur];
        if (p == NO_NODE) return true;
        const pi: usize = p as usize;
        if (pi >= cur || pi >= n) return !require_named;
        const pid = ids[pi];
        if (pid.isNone()) {
            if (require_named) return false;
            cur = pi;
            continue;
        }
        trail.push(pid)?;
        cur = pi;
    }
}

fn fillHoverTrail(d: &ViewDecl, hover: Id, trail: *ManagedVec<Id>): void ! RaiiColError {
    trail.clearRetainingCapacity();
    if (hover.isNone() || d.len() == 0) return;
    if (node := d.find(hover)) {
        * = fillAncestorTrail(d, node as usize, trail, false)?;
    }
}

fn writeDecimalU64(buf: *[24]u8, value: u64): usize {
    if (value == 0) {
        buf.*[0] = '0';
        return 1;
    }
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = value;
    while (v > 0) {
        tmp[n] = ('0' as u8) + ((v % 10) as u8);
        v /= 10;
        n += 1;
    }
    let i: usize = 0;
    while (i < n) : (i += 1) {
        buf.*[i] = tmp[n - 1 - i];
    }
    return n;
}

// --- Phase 1 Declarative Writer (`View<Msg>`) ---

/// Phase 1 declarative view writer. Owns the flat `ViewDecl` slab, message slots, field bindings,
/// retained `SimpleFieldBook`, scalar `ViewSpringBook`, subtree `MemoBook`, and `TextMeasureCache`.
pub struct View<Msg> {
    alloc: std.mem.Allocator,
    window: u64 = 1,
    decl: ViewDecl,
    memo: MemoBook<Msg>,
    simple_fields: SimpleFieldBook,
    springs: ViewSpringBook,
    msgs: ManagedVec<Msg>,
    fields: ManagedVec<FieldBinding>,
    field_stops: ManagedVec<GlyphStop>,
    request: FieldRequest? = null,
    drag_request: DragRequest? = null,
    input_request: InputRequest? = null,
    input_reply: u8 = INPUT_REPLY_NONE,
    is_probe: bool = false,
    request_consumed: bool = false,
    reply: Msg? = null,
    open: ManagedVec<u32>,
    next_ord: ManagedVec<u32>,
    scopes: ManagedVec<KeyScope>,
    msg_floor: usize = 0,
    last_closed: u32 = NO_NODE,
    hover_trail: ManagedVec<Id>,
    probe_trail: ManagedVec<Id>,
    probe_prune: ProbePrune = ProbePrune.Off,
    probe_target_seen: bool = false,
    measure: TextMeasureCache,
    vw: f32 = 0.0,
    vh: f32 = 0.0,
    now_ns: u64 = 0,
    hovered: Id = NO_KEY,
    reads_viewport: bool = false,
    reads_hover: bool = false,
    reads_measure: bool = false,
    measure_miss: bool = false,
    measure_font_epoch: u64 = 0,
    measure_fill_rev: u64 = 0,
    edit_gen: u64 = 0,
    memo_edit_floor: usize = 0xFFFF_FFFF_FFFF_FFFF,
    memo_poisoned: bool = false,
    memo_uncached: bool = false,
    group_gen: u64 = 1,

    static fn empty(alloc: std.mem.Allocator, vw: f32, vh: f32): View<Msg> ! RaiiColError {
        return View<Msg>.init(alloc, 64, vw, vh);
    }

    static fn init(alloc: std.mem.Allocator, cap: usize, vw: f32, vh: f32): View<Msg> ! RaiiColError {
        const open_cap = subCap(cap, 16, cap);
        const ord_cap: usize = if (cap == 0) 1 else open_cap + 1;
        let next_ord = ManagedVec<u32>.init(alloc);
        next_ord.reserve(ord_cap)?;
        next_ord.appendAssumeCapacity(0);
        let msgs = ManagedVec<Msg>.init(alloc);
        if (cap > 0) msgs.reserve(cap)?;
        let fields = ManagedVec<FieldBinding>.init(alloc);
        const fcap = subCap(cap, 8, cap);
        if (fcap > 0) fields.reserve(fcap)?;
        let field_stops = ManagedVec<GlyphStop>.init(alloc);
        if (cap > 0) field_stops.reserve(cap * 4)?;
        let open = ManagedVec<u32>.init(alloc);
        if (open_cap > 0) open.reserve(open_cap)?;
        let hover_trail = ManagedVec<Id>.init(alloc);
        if (open_cap > 0) hover_trail.reserve(open_cap)?;
        let probe_trail = ManagedVec<Id>.init(alloc);
        const pcap: usize = if (cap < 16) cap else 16;
        if (pcap > 0) probe_trail.reserve(pcap)?;
        const decl = ViewDecl.init(alloc, cap)?;
        return View<Msg>{
            alloc: alloc,
            window: 1,
            decl: move decl,
            memo: MemoBook<Msg>.init(alloc),
            simple_fields: SimpleFieldBook.init(alloc),
            springs: ViewSpringBook.init(alloc),
            msgs: move msgs,
            fields: move fields,
            field_stops: move field_stops,
            open: move open,
            next_ord: move next_ord,
            scopes: ManagedVec<KeyScope>.init(alloc),
            hover_trail: move hover_trail,
            probe_trail: move probe_trail,
            measure: TextMeasureCache.empty(alloc),
            vw: nonnegF32(vw),
            vh: nonnegF32(vh),
            now_ns: 0,
            hovered: NO_KEY,
            group_gen: nextGroupGen(),
        };
    }

    /// Resets the declaration for a new draw pass while retaining all buffer capacity.
    fn begin(*_): void ! RaiiColError {
        _.memo.advance();
        if (_.request != null || _.drag_request != null || _.input_request != null || _.request_consumed || _.reply != null || _.is_probe) {
            _.simple_fields.armed = false;
        }
        _.simple_fields.beginFrame();
        _.springs.begin();
        _.decl.clear()?;
        _.msgs.clearRetainingCapacity();
        _.fields.clearRetainingCapacity();
        _.field_stops.clearRetainingCapacity();
        _.request = null;
        _.drag_request = null;
        _.input_request = null;
        _.input_reply = INPUT_REPLY_NONE;
        _.is_probe = false;
        _.probe_prune = ProbePrune.Off;
        _.probe_target_seen = false;
        _.probe_trail.clearRetainingCapacity();
        _.last_closed = NO_NODE;
        _.request_consumed = false;
        _.reply = null;
        _.open.clearRetainingCapacity();
        _.next_ord.clearRetainingCapacity();
        _.next_ord.push(0)?;
        _.scopes.clearRetainingCapacity();
        _.hover_trail.clearRetainingCapacity();
        _.hovered = NO_KEY;
        _.reads_viewport = false;
        _.reads_hover = false;
        _.reads_measure = false;
        _.measure_miss = false;
        _.measure.clearPending();
        _.measure_font_epoch = _.measure.font_epoch;
        _.measure_fill_rev = _.measure.fill_rev;
        _.edit_gen +%= 1;
        _.memo_edit_floor = 0xFFFF_FFFF_FFFF_FFFF;
        _.memo_poisoned = false;
        _.group_gen = nextGroupGen();
    }

    /// Checks that every opened `Group`, memo, and scope was closed before layout reads `decl`.
    fn finishBuild(): void ! ViewError {
        if (_.open.len != 0) return ViewError.UnclosedGroups;
        if (_.memo.stack.len != 0) return ViewError.UnclosedMemos;
        if (_.scopes.len != 0) return ViewError.UnclosedScopes;
    }

    // --- Viewport, Hover, Scope Identity & Probe Queries ---

    fn vp(): Size { return Size{ w: _.vw, h: _.vh }; }
    fn nodeCount(): usize { return _.decl.len(); }
    fn width(*_): f32 { _.reads_viewport = true; return _.vw; }
    fn height(*_): f32 { _.reads_viewport = true; return _.vh; }
    fn hoveredId(*_): Id { _.reads_hover = true; return _.hovered; }

    fn isHovered(*_, id: Id): bool {
        _.reads_hover = true;
        return !id.isNone() && _.hovered.eql(id);
    }

    fn hoverWithin(*_, id: Id): bool {
        _.reads_hover = true;
        if (id.isNone()) return false;
        if (_.hovered.eql(id)) return true;
        const tr = _.hover_trail.asSlice();
        let i: usize = 0;
        while (i < tr.len) : (i += 1) {
            if (tr[i].eql(id)) return true;
        }
        return false;
    }

    fn seedHover(*_, prior: &ViewDecl, hover: Id): void ! RaiiColError {
        _.hovered = hover;
        fillHoverTrail(prior, hover, *_.hover_trail)?;
    }

    fn seedProbe(*_, prior: &ViewDecl, target: Id, include_self: bool): void ! RaiiColError {
        _.probe_trail.clearRetainingCapacity();
        _.probe_prune = ProbePrune.Off;
        const n = prior.len();
        if (target.isNone() || n == 0) return;
        const ids = prior.id.asSlice();
        let found = n;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (ids[i].eql(target)) {
                if (found != n) return;
                found = i;
            }
        }
        if (found == n) return;
        if (include_self) _.probe_trail.push(target)?;
        if (fillAncestorTrail(prior, found, *_.probe_trail, true)?) {
            _.probe_prune = ProbePrune.Active;
        } else {
            _.probe_trail.clearRetainingCapacity();
        }
    }

    fn endProbe(*_) {
        _.is_probe = false;
        _.probe_prune = ProbePrune.Off;
        _.probe_target_seen = false;
        _.probe_trail.clearRetainingCapacity();
    }

    fn probeDone(): bool {
        switch (_.probe_prune) {
            .Off => return false,
            .Satisfied => return true,
            .Active => return _.request_consumed || _.reply != null,
        }
    }

    fn probeEnter(): bool {
        switch (_.probe_prune) {
            .Off => return true,
            .Satisfied => return false,
            .Active => {
                if (_.request_consumed || _.reply != null) return false;
                const depth = _.open.len;
                if (depth == 0) return true;
                const node: usize = _.open.asSlice()[depth - 1] as usize;
                if (node >= _.decl.len()) return true;
                const id = _.decl.id.asSlice()[node];
                if (id.isNone()) return true;
                const tr = _.probe_trail.asSlice();
                let i: usize = 0;
                while (i < tr.len) : (i += 1) {
                    if (tr[i].eql(id)) return true;
                }
                return false;
            },
        }
    }

    fn scopeId(): Id {
        const depth = _.open.len;
        const sn = _.scopes.len;
        if (sn > 0 && _.scopes.asSlice()[sn - 1].depth == depth) {
            return _.scopes.asSlice()[sn - 1].id;
        }
        if (depth > 0) {
            return _.decl.id.asSlice()[_.open.asSlice()[depth - 1] as usize];
        }
        return ROOT_KEY;
    }

    fn idAt(name: string, ix: u64): Id {
        return _.scopeId().child(name).index(ix);
    }

    fn lastId(): Id {
        const n = _.decl.len();
        return if (n == 0) NO_KEY else _.decl.id.asSlice()[n - 1];
    }

    fn lastScopedNode(): u32? {
        if (_.last_closed != NO_NODE) {
            const ix: usize = _.last_closed as usize;
            if (ix >= _.msg_floor && ix < _.decl.len()) return _.last_closed;
        }
        const depth = _.open.len;
        if (depth > 0) {
            const top = _.open.asSlice()[depth - 1];
            const ix: usize = top as usize;
            if (ix >= _.msg_floor && ix < _.decl.len()) return top;
        }
        return null;
    }

    fn rtl(): bool {
        if (_.open.len == 0) return false;
        const parent: usize = _.open.asSlice()[_.open.len - 1] as usize;
        return _.decl.styleOf(parent).direction == Direction.RightToLeft;
    }

    fn nextAutoId(*_): Id {
        const top = _.next_ord.len - 1;
        let ords = _.next_ord.asMutSlice();
        const ord = ords[top];
        ords[top] = ord +% 1;
        return autoStepKey(_.scopeId(), autoAvalanche(3, ord as u64));
    }

    fn resolveStyleSlot(st_id: StyleId): u32 {
        const raw = st_id.rawVal();
        return if ((raw as usize) < _.decl.styles.len) raw else 0;
    }

    fn directedSlot(*_, slot: u32, leaf: bool, font: Font): u32 ! RaiiColError {
        const cur = _.decl.styles.asSlice()[slot as usize];
        if (cur.direction == Direction.LeftToRight || (cur.direction == Direction.Inherit && !_.rtl())) {
            return slot;
        }
        let st = cur;
        st.direction = Direction.RightToLeft;
        if (leaf) {
            const old_l = st.pad.left;
            st.pad.left = st.pad.right;
            st.pad.right = old_l;
            if (st.text_align == null && font.text_align == TextAlign.Left) {
                st.text_align = TextAlign.Right;
            }
        }
        return _.decl.internStyle(NO_SLOT, st);
    }

    // --- Measurement Cache Bridge ---

    fn measureBytes(*_, txt: []const u8, font: Font): f32 ! RaiiColError {
        if (txt.len == 0) return 0.0;
        const sc = font.effectiveScale();
        const size_pt = font.effectivePt();
        if (!(sc > 0.0) || !(size_pt > 0.0)) return 0.0;
        _.reads_measure = true;
        const res = _.measure.lookupOrQueue(txt, size_pt, sc, font.face, font.featureBits())?;
        if (res.missed) _.measure_miss = true;
        return res.width;
    }

    fn measureText(*_, txt: string, font: Font): f32 ! RaiiColError { return _.measureBytes(txt, font); }

    fn advanceMeasureFrame(*_) { _.measure.advanceFrame(); }
    fn clearPendingMeasure(*_) { _.measure.clearPending(); }
    fn hasPendingMeasure(): bool { return _.measure.pendingLen() > 0; }
    fn syncMeasureHost(*_, host: HostText) { _.measure.syncHost(host); }

    fn resolvePendingMeasure(*_, cb: MeasureTextFn, user_data: usize): usize ! RaiiColError {
        return _.measure.resolvePending(cb, user_data);
    }

    fn measureStale(): bool {
        return _.reads_measure
            && (_.measure_font_epoch != _.measure.font_epoch
                || (_.measure_miss && _.measure_fill_rev != _.measure.fill_rev)
                || _.measure.pendingLen() > 0);
    }

    // --- Style Palette Interning ---

    fn style(*_, s: Style): StyleId ! RaiiColError {
        let clean = s.withPad(if (s.pad.specified) sanitizeInsets(s.pad) else Insets.unset())
            .withRadius(nonnegF32(s.radius))
            .withOpacity(clamp01(s.opacity))
            .withOpacityWindow(s.opacity_window.normalize());
        if (ho := s.hover_opacity) clean = clean.withHoverOpacity(clamp01(ho));
        if (po := s.pressed_opacity) clean = clean.withPressedOpacity(clamp01(po));
        const slot = _.decl.internStyle(NO_SLOT, clean)?;
        _.edit_gen +%= 1;
        return StyleId.fromRaw(slot);
    }

    fn lookupStyle(id: StyleId): Style {
        const slot: usize = id.rawVal() as usize;
        return if (slot < _.decl.styles.len) _.decl.styles.asSlice()[slot] else Style.plain();
    }

    // --- Core Low-Level Node Insertion ---

    fn putIdStyled(
        *_, id: Id, kind: NodeKind, w: Sizing, h: Sizing, gap: f32,
        msg_slot: u32?, txt: []const u8, font: Font, style_slot: u32,
    ): u32 ! RaiiColError {
        const ix = _.decl.id.len;
        const depth = _.open.len;
        const parent: u32 = if (depth > 0) _.open.asSlice()[depth - 1] else NO_NODE;
        const resolved = _.directedSlot(style_slot, true, font)?;
        _.decl.id.push(id)?; _.decl.kind.push(kind)?; _.decl.w.push(w)?; _.decl.h.push(h)?;
        _.decl.gap.push(gap)?; _.decl.parent.push(parent)?; _.decl.end_idx.push((ix + 1) as u32)?;
        _.decl.style.push(resolved)?; _.decl.justify.push(Justify.Start)?;
        _.decl.min_w.push(0.0)?; _.decl.max_w.push(0.0)?; _.decl.min_h.push(0.0)?; _.decl.max_h.push(0.0)?;
        _.decl.snap.push(false)?; _.decl.pad.push(Insets.unset())?; _.decl.msg.push(msg_slot)?;
        _.decl.text_at.push(_.decl.bytes.len as u32)?; _.decl.text_len.push(txt.len as u32)?; _.decl.font.push(font)?;
        if (txt.len > 0) _.decl.bytes.appendSlice(txt)?;
        _.edit_gen +%= 1;
        _.last_closed = ix as u32;
        return ix as u32;
    }

    fn putStyled(
        *_, name: string, kind: NodeKind, w: Sizing, h: Sizing, gap: f32,
        msg_slot: u32?, txt: []const u8, st: StyleId,
    ): u32 ! RaiiColError {
        const id = _.scopeId().child(name);
        const slot = _.resolveStyleSlot(st);
        const font = _.decl.styles.asSlice()[slot as usize].font;
        return _.putIdStyled(id, kind, w, h, gap, msg_slot, txt, font, slot);
    }

    fn openBoxId(*_, id: Id, kind: NodeKind, gap: f32, b: BoxSpec): Group ! RaiiColError {
        const ix = _.decl.id.len;
        const depth = _.open.len;
        const parent: u32 = if (depth > 0) _.open.asSlice()[depth - 1] else NO_NODE;
        const slot = _.directedSlot(_.resolveStyleSlot(b.style), false, Font.body())?;
        _.decl.id.push(id)?; _.decl.kind.push(kind)?; _.decl.w.push(b.w)?; _.decl.h.push(b.h)?;
        _.decl.gap.push(gap)?; _.decl.parent.push(parent)?; _.decl.end_idx.push((ix + 1) as u32)?;
        _.decl.style.push(slot)?; _.decl.justify.push(b.justify)?;
        _.decl.min_w.push(nonnegF32(b.min_w))?; _.decl.max_w.push(nonnegF32(b.max_w))?;
        _.decl.min_h.push(nonnegF32(b.min_h))?; _.decl.max_h.push(nonnegF32(b.max_h))?;
        _.decl.snap.push(b.snap)?; _.decl.pad.push(if (b.pad.specified) sanitizeInsets(b.pad) else Insets.unset())?;
        _.decl.msg.push(null)?; _.decl.text_at.push(_.decl.bytes.len as u32)?;
        _.decl.text_len.push(0)?; _.decl.font.push(Font.body())?;
        const node: u32 = ix as u32;
        _.open.push(node)?; _.next_ord.push(0)?; _.last_closed = NO_NODE; _.edit_gen +%= 1;
        return Group{ node: node, gen: _.group_gen };
    }

    // --- Open / End LIFO Containers ---

    fn openRow(*_, name: string, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.scopeId().child(name), NodeKind{ .Row = b.align_mode }, b.gap, b); }
    fn openRowBytes(*_, name: []const u8, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.scopeId().childBytes(name), NodeKind{ .Row = b.align_mode }, b.gap, b); }
    fn openRowIx(*_, ix: u64, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.scopeId().index(ix), NodeKind{ .Row = b.align_mode }, b.gap, b); }
    fn openRowAt(*_, name: string, ix: u64, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.idAt(name, ix), NodeKind{ .Row = b.align_mode }, b.gap, b); }
    fn openCol(*_, name: string, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.scopeId().child(name), NodeKind{ .Col = b.align_mode }, b.gap, b); }
    fn openColBytes(*_, name: []const u8, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.scopeId().childBytes(name), NodeKind{ .Col = b.align_mode }, b.gap, b); }
    fn openColIx(*_, ix: u64, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.scopeId().index(ix), NodeKind{ .Col = b.align_mode }, b.gap, b); }
    fn openColAt(*_, name: string, ix: u64, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.idAt(name, ix), NodeKind{ .Col = b.align_mode }, b.gap, b); }
    fn openStack(*_, name: string, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.scopeId().child(name), NodeKind.Stack, 0.0, b); }
    fn openStackBytes(*_, name: []const u8, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.scopeId().childBytes(name), NodeKind.Stack, 0.0, b); }
    fn openStackIx(*_, ix: u64, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.scopeId().index(ix), NodeKind.Stack, 0.0, b); }
    fn openStackAt(*_, name: string, ix: u64, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.idAt(name, ix), NodeKind.Stack, 0.0, b); }
    fn openScroll(*_, name: string, b: BoxSpec): Group ! RaiiColError { _.decl.has_routes = true; return _.openBoxId(_.scopeId().child(name), NodeKind.Scroll, b.gap, b); }
    fn openGrid(*_, name: string, b: BoxSpec, cols: []const GridTrack): Group ! RaiiColError {
        const at: u32 = _.decl.tracks.len as u32;
        let i: usize = 0;
        while (i < cols.len) : (i += 1) { _.decl.tracks.push(cols[i])?; }
        return _.openBoxId(_.scopeId().child(name), NodeKind{ .Grid = GridKindData{ at: at, cols: cols.len as u32 } }, b.gap, b);
    }
    fn openList(*_, name: string, b: BoxSpec, at: ListAt): Group ! RaiiColError {
        _.reads_viewport = true;
        const top: f32 = if (isFiniteF32(at.top)) at.top else 0.0;
        let sticky_clean: Sticky? = null;
        if (s := at.sticky) sticky_clean = Sticky{ row: s.row, y: if (isFiniteF32(s.y)) s.y else 0.0 };
        const ix: u32 = _.decl.lists.len as u32;
        _.decl.lists.push(ListAt{ first: at.first, end: at.end, top: top, total_h: nonnegF32(at.total_h), sticky: sticky_clean })?;
        return _.openBoxId(_.scopeId().child(name), NodeKind{ .List = ix }, 0.0, b);
    }
    fn openVstack(*_, gap: f32): Group ! RaiiColError { return _.openBoxId(_.nextAutoId(), NodeKind{ .Col = Align.Start }, gap, BoxSpec{ w: Sizing.Fill, h: Sizing.Hug, gap: gap }); }
    fn openHstack(*_, gap: f32): Group ! RaiiColError { return _.openBoxId(_.nextAutoId(), NodeKind{ .Row = Align.Center }, gap, BoxSpec{ w: Sizing.Fill, h: Sizing.Hug, gap: gap, align_mode: Align.Center }); }
    fn openZstack(*_): Group ! RaiiColError { return _.openBoxId(_.nextAutoId(), NodeKind.Stack, 0.0, BoxSpec{ w: Sizing.Fill, h: Sizing.Fill }); }
    fn openVstackBox(*_, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.nextAutoId(), NodeKind{ .Col = b.align_mode }, b.gap, b); }
    fn openHstackBox(*_, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.nextAutoId(), NodeKind{ .Row = b.align_mode }, b.gap, b); }
    fn openZstackBox(*_, b: BoxSpec): Group ! RaiiColError { return _.openBoxId(_.nextAutoId(), NodeKind.Stack, 0.0, b); }

    /// Attempts to close `g` in strict LIFO order. Returns `true` when closed, `false` on mismatch.
    fn tryEnd(*_, g: Group): bool {
        const depth = _.open.len;
        const min_depth: usize = if (_.scopes.len > 0) _.scopes.asSlice()[_.scopes.len - 1].depth else 0;
        if (depth > min_depth && g.gen != 0 && g.gen == _.group_gen && _.open.asSlice()[depth - 1] == g.node && (g.node as usize) < _.decl.end_idx.len) {
            _.last_closed = g.node;
            _.decl.end_idx.asMutSlice()[g.node as usize] = _.decl.id.len as u32;
            _.open.len = depth - 1;
            if (_.next_ord.len > depth) _.next_ord.len = depth;
            _.edit_gen +%= 1;
            return true;
        }
        return false;
    }

    /// Closes `g` in strict LIFO order, returning `ViewError.LifoGroupMismatch` on mismatch.
    fn end(*_, g: Group): void ! ViewError { if (!_.tryEnd(g)) return ViewError.LifoGroupMismatch; }

    // --- Scoped Closure Containers (with Pruned Probe Entry) ---

    fn row(*_, name: string, b: BoxSpec, body: auto): void ! ViewError {
        const g = _.openRow(name, b) catch |e| return mapColErr(e);
        if (!_.is_probe || _.probeEnter()) body(_);
        _.end(g)?;
    }
    fn col(*_, name: string, b: BoxSpec, body: auto): void ! ViewError {
        const g = _.openCol(name, b) catch |e| return mapColErr(e);
        if (!_.is_probe || _.probeEnter()) body(_);
        _.end(g)?;
    }
    fn stack(*_, name: string, b: BoxSpec, body: auto): void ! ViewError {
        const g = _.openStack(name, b) catch |e| return mapColErr(e);
        if (!_.is_probe || _.probeEnter()) body(_);
        _.end(g)?;
    }
    fn scroll(*_, name: string, b: BoxSpec, body: auto): void ! ViewError {
        const g = _.openScroll(name, b) catch |e| return mapColErr(e);
        if (!_.is_probe || _.probeEnter()) body(_);
        _.end(g)?;
    }
    fn grid(*_, name: string, b: BoxSpec, cols: []const GridTrack, body: auto): void ! ViewError {
        const g = _.openGrid(name, b, cols) catch |e| return mapColErr(e);
        if (!_.is_probe || _.probeEnter()) body(_);
        _.end(g)?;
    }
    fn list(*_, name: string, b: BoxSpec, at: ListAt, body: auto): void ! ViewError {
        const g = _.openList(name, b, at) catch |e| return mapColErr(e);
        if (!_.is_probe || _.probeEnter()) body(_);
        _.end(g)?;
    }
    fn vstack(*_, gap: f32, body: auto): void ! ViewError {
        const g = _.openVstack(gap) catch |e| return mapColErr(e);
        if (!_.is_probe || _.probeEnter()) body(_);
        _.end(g)?;
    }
    fn hstack(*_, gap: f32, body: auto): void ! ViewError {
        const g = _.openHstack(gap) catch |e| return mapColErr(e);
        if (!_.is_probe || _.probeEnter()) body(_);
        _.end(g)?;
    }
    fn zstack(*_, body: auto): void ! ViewError {
        const g = _.openZstack() catch |e| return mapColErr(e);
        if (!_.is_probe || _.probeEnter()) body(_);
        _.end(g)?;
    }

    // --- Leaves: Text, Buttons, Toggles, Spacers, Rect, Icons, Images, Surfaces, Paint ---

    fn textBox(*_, name: string, txt: string, w: Sizing, h: Sizing, st: StyleId): void ! RaiiColError {
        * = _.putStyled(name, NodeKind.Text, w, h, 0.0, null, txt, st)?;
    }

    fn text(*_, name: string, txt: string, st: StyleId): void ! RaiiColError {
        _.textBox(name, txt, Sizing.Hug, Sizing.Hug, st)?;
    }

    fn label(*_, txt: string): void ! RaiiColError {
        _.labelStyled(txt, StyleId.none())?;
    }

    fn labelStyled(*_, txt: string, st: StyleId): void ! RaiiColError {
        const id = _.nextAutoId();
        const slot = _.resolveStyleSlot(st);
        const font = _.decl.styles.asSlice()[slot as usize].font;
        * = _.putIdStyled(id, NodeKind.Text, Sizing.Hug, Sizing.Hug, 0.0, null, txt, font, slot)?;
    }

    fn item(*_, ix: u64, txt: string, font: Font): void ! RaiiColError {
        const id = _.scopeId().index(ix);
        * = _.putIdStyled(id, NodeKind.Text, Sizing.Fill, Sizing.Hug, 0.0, null, txt, font, 0)?;
    }

    fn itemStyled(*_, ix: u64, txt: string, st: StyleId): void ! RaiiColError {
        const id = _.scopeId().index(ix);
        const slot = _.resolveStyleSlot(st);
        const font = _.decl.styles.asSlice()[slot as usize].font;
        * = _.putIdStyled(id, NodeKind.Text, Sizing.Fill, Sizing.Hug, 0.0, null, txt, font, slot)?;
    }

    fn buttonBox(*_, name: string, lbl: string, w: Sizing, h: Sizing, st: StyleId, msg: Msg): void ! RaiiColError {
        _.decl.has_routes = true;
        const at: u32 = _.msgs.len as u32;
        _.msgs.push(msg)?;
        * = _.putStyled(name, NodeKind.Button, w, h, 0.0, at, lbl, st)?;
    }

    fn button(*_, name: string, lbl: string, msg: Msg): void ! RaiiColError {
        _.buttonBox(name, lbl, Sizing.Hug, Sizing.Hug, StyleId.none(), msg)?;
    }

    fn buttonStyled(*_, name: string, lbl: string, st: StyleId, msg: Msg): void ! RaiiColError {
        _.buttonBox(name, lbl, Sizing.Hug, Sizing.Hug, st, msg)?;
    }

    fn action(*_, lbl: string, msg: Msg): void ! RaiiColError {
        _.actionStyled(lbl, StyleId.none(), msg)?;
    }

    fn actionStyled(*_, lbl: string, st: StyleId, msg: Msg): void ! RaiiColError {
        _.decl.has_routes = true;
        const at: u32 = _.msgs.len as u32;
        _.msgs.push(msg)?;
        const id = _.nextAutoId();
        const slot = _.resolveStyleSlot(st);
        const font = _.decl.styles.asSlice()[slot as usize].font;
        * = _.putIdStyled(id, NodeKind.Button, Sizing.Hug, Sizing.Hug, 0.0, at, lbl, font, slot)?;
    }

    fn toggle(*_, name: string, lbl: string, checked: bool, next_msg: Msg): void ! RaiiColError { _.toggleStyled(name, lbl, checked, StyleId.none(), next_msg)?; }
    fn toggleStyled(*_, name: string, lbl: string, checked: bool, st: StyleId, next_msg: Msg): void ! RaiiColError { _.buttonStyled(name, lbl, st, next_msg)?; _.describeSwitch(checked)?; }
    fn spacer(*_, name: string, w: Sizing, h: Sizing): void ! RaiiColError { * = _.putStyled(name, NodeKind.Spacer, w, h, 0.0, null, "", StyleId.none())?; }
    fn spacerStyled(*_, name: string, w: Sizing, h: Sizing, st: StyleId): void ! RaiiColError { * = _.putStyled(name, NodeKind.Spacer, w, h, 0.0, null, "", st)?; }
    fn space(*_): void ! RaiiColError { * = _.putIdStyled(_.nextAutoId(), NodeKind.Spacer, Sizing.Fill, Sizing.Fill, 0.0, null, "", Font.body(), 0)?; }
    fn rect(*_, name: string, b: BoxSpec): void ! RaiiColError { const g = _.openCol(name, b)?; * = _.tryEnd(g); }
    fn image(*_, name: string, size: Size, img: ImageId): void ! RaiiColError { _.imageStyled(name, size, img, StyleId.none())?; }
    fn imageStyled(*_, name: string, size: Size, img: ImageId, st: StyleId): void ! RaiiColError {
        const node = _.putStyled(name, NodeKind.Spacer, Sizing.fixed(size.w), Sizing.fixed(size.h), 0.0, null, "", st)?;
        _.decl.images.push(ImageAt{ node: node, image: img })?;
    }
    fn surface(*_, name: string, slot_id: u32, w: Sizing, h: Sizing): void ! RaiiColError { _.surfaceStyled(name, slot_id, w, h, StyleId.none())?; }
    fn surfaceStyled(*_, name: string, slot_id: u32, w: Sizing, h: Sizing, st: StyleId): void ! RaiiColError {
        const node = _.putStyled(name, NodeKind{ .Surface = slot_id }, w, h, 0.0, null, "", st)?;
        _.decl.surfaces.push(SurfaceAt{ node: node, slot_id: slot_id })?;
    }
    fn icon(*_, name: string, symbol_or_path: string, size: Size, spec: IconSpec): void ! RaiiColError { _.iconStyled(name, symbol_or_path, size, spec, StyleId.none())?; }
    fn iconStyled(*_, name: string, symbol_or_path: string, size: Size, spec: IconSpec, st: StyleId): void ! RaiiColError {
        const node = _.putStyled(name, NodeKind.Icon, Sizing.fixed(size.w), Sizing.fixed(size.h), 0.0, null, symbol_or_path, st)?;
        _.decl.icons.push(IconAt{ node: node, spec: spec })?;
    }
    fn systemSymbol(*_, name: string, symbol: string, box_pt: f32, pt_size: f32, weight: u8, tint: IconTint): void ! RaiiColError {
        _.systemSymbolStyled(name, symbol, box_pt, pt_size, weight, tint, StyleId.none())?;
    }
    fn systemSymbolStyled(*_, name: string, symbol: string, box_pt: f32, pt_size: f32, weight: u8, tint: IconTint, st: StyleId): void ! RaiiColError {
        _.iconStyled(name, symbol, Size.init(box_pt, box_pt), IconSpec{ kind: IconKind.Symbol, weight: weight, pt_size: pt_size, tint: tint }, st)?;
    }
    fn paintRect(*_, mark: PaintRect): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        _.decl.paints.push(PaintAt{ node: node, mark: mark, caret_ink: false })?;
        _.memoEdit(node as usize);
    }

    /// Attaches a retained-node-free `PaintTextAt` decoration to the current scoped target node.
    fn paintText(*_, txt: string, x: f32, y: f32, w: f32, h: f32, font: Font, ink: Color, pin_x: Pin, pin_y: Pin, trim_cap: bool): void ! RaiiColError {
        if (txt.len == 0) return;
        const node = _.lastScopedNode() ?? return;
        const off: u32 = _.decl.bytes.len as u32;
        _.decl.bytes.appendSlice(txt)?;
        const r8: u8 = if (ink.r >= 1.0) 255 else if (ink.r <= 0.0) 0 else (@floor(ink.r * 255.0 + 0.5) as u8);
        const g8: u8 = if (ink.g >= 1.0) 255 else if (ink.g <= 0.0) 0 else (@floor(ink.g * 255.0 + 0.5) as u8);
        const b8: u8 = if (ink.b >= 1.0) 255 else if (ink.b <= 0.0) 0 else (@floor(ink.b * 255.0 + 0.5) as u8);
        const al: u8 = switch (font.text_align) { .Left => 0, .Center => 1, .Right => 2 };
        _.decl.paint_texts.push(PaintTextAt{
            node: node, byte_off: off, byte_len: txt.len as u32,
            x: x, y: y, w: w, h: h, scale: font.effectiveScale(), size_pt: font.effectivePt(),
            run_style: font.runStyle(), color_a: clamp01(ink.a),
            ink_lin: 0.2126 * ink.r + 0.7152 * ink.g + 0.0722 * ink.b,
            rgb: [r8, g8, b8], face: font.face, text_align: al,
            flags: PaintTextAt.packFlags(pin_x, pin_y, trim_cap),
        })?;
        _.memoEdit(node as usize);
    }

    /// Registers the target node for zero-redraw live-box patching (`FrameBuffers.applyLive`).
    fn liveBox(*_, slot: u32): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        _.decl.live_boxes.push(LiveAt{ node: node, slot: slot })?;
        _.memoEdit(node as usize);
    }

    // --- Canvas Strokes & Triangle Meshes ---

    fn canvasBegin(*_, name: string, size: Size): CanvasBegin ! RaiiColError {
        return _.canvasBeginStyled(name, size, StyleId.none());
    }

    fn canvasBeginStyled(*_, name: string, size: Size, st: StyleId): CanvasBegin ! RaiiColError {
        const node = _.putStyled(name, NodeKind.Spacer, Sizing.fixed(size.w), Sizing.fixed(size.h), 0.0, null, "", st)?;
        const start_stroke: u32 = _.decl.strokes.len as u32;
        return CanvasBegin{ node: node, start_stroke: start_stroke };
    }

    fn canvas(*_, name: string, size: Size, paint: auto): void ! RaiiColError {
        _.canvasStyled(name, size, StyleId.none(), paint)?;
    }

    fn canvasStyled(*_, name: string, size: Size, st: StyleId, paint: auto): void ! RaiiColError {
        let box = CanvasCtx.init(_.alloc, Rect.init(0.0, 0.0, size.w, size.h), _.now_ns);
        paint(*box, TimeVal.fromNs(_.now_ns));
        const cb = _.canvasBeginStyled(name, size, st)?;
        canvasFinish(*_.decl, cb.node, cb.start_stroke, &box)?;
    }

    fn canvasStatic(*_, name: string, size: Size, paint: auto): void ! RaiiColError {
        _.canvasStaticStyled(name, size, StyleId.none(), paint)?;
    }

    fn canvasStaticStyled(*_, name: string, size: Size, st: StyleId, paint: auto): void ! RaiiColError {
        let box = CanvasCtx.init(_.alloc, Rect.init(0.0, 0.0, size.w, size.h), 0);
        if (!_.is_probe) paint(*box);
        const cb = _.canvasBeginStyled(name, size, st)?;
        const c0 = _.decl.canvases.len;
        canvasFinish(*_.decl, cb.node, cb.start_stroke, &box)?;
        let cs = _.decl.canvases.asMutSlice();
        let ci = c0;
        while (ci < cs.len) : (ci += 1) { cs[ci].pure = true; }
    }

    /// Appends arbitrary triangle mesh primitives to a dedicated canvas box without the 128-tri cap.
    fn tris(*_, name: string, size: Size, mesh: []const TriInst, st: StyleId): void ! RaiiColError {
        const node = _.putStyled(name, NodeKind.Spacer, Sizing.fixed(size.w), Sizing.fixed(size.h), 0.0, null, "", st)?;
        let i: usize = 0;
        while (i < mesh.len) : (i += 1) {
            _.decl.tris.push(TriAt{ node: node, tri: mesh[i], clip: Rect.zero() })?;
        }
    }

    // --- Event Handlers: `onClick`, `onRightClick`, `onDrag`, `onInput`, `key`, `onKey` ---

    fn onClick(*_, msg: Msg): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        const ix: usize = node as usize;
        const k = _.decl.kind.asSlice()[ix];
        if (isScrollNodeKind(k)) return;
        const ff = viewFieldFlags(&_.decl, ix);
        if (isButtonNodeKind(k) && _.decl.msg.asSlice()[ix] == null && ff.is_field) return;
        if (prev := _.decl.msg.asSlice()[ix]) {
            _.msgs.asMutSlice()[prev as usize] = msg;
        } else {
            const at: u32 = _.msgs.len as u32;
            _.msgs.push(msg)?;
            _.decl.msg.asMutSlice()[ix] = at;
        }
        _.decl.has_routes = true;
        _.memoEdit(ix);
    }

    fn onRightClick(*_, msg: Msg): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        const ix: usize = node as usize;
        const k = _.decl.kind.asSlice()[ix];
        if (isScrollNodeKind(k) || _.decl.id.asSlice()[ix].isNone()) return;
        const ff = viewFieldFlags(&_.decl, ix);
        if (isButtonNodeKind(k) && _.decl.msg.asSlice()[ix] == null && ff.is_field) return;
        if (prev := findRightClickSlot(&_.decl, node)) {
            _.msgs.asMutSlice()[prev as usize] = msg;
        } else {
            const at: u32 = _.msgs.len as u32;
            _.msgs.push(msg)?;
            insertMarkSorted(*_.decl, ViewMark{ node: node, right_click: at })?;
        }
        _.decl.has_routes = true;
        _.memoEdit(ix);
    }

    fn markDraggableLast(*_): bool ! RaiiColError {
        const node = _.lastScopedNode() ?? return false;
        const ix: usize = node as usize;
        const k = _.decl.kind.asSlice()[ix];
        if (isScrollNodeKind(k)) return false;
        const ff = viewFieldFlags(&_.decl, ix);
        if (isButtonNodeKind(k) && _.decl.msg.asSlice()[ix] == null && ff.is_field) return false;
        if (!hasNodeMark(&_.decl, ix, ViewMarkQuery.Draggable)) {
            insertMarkSorted(*_.decl, ViewMark{ node: node, draggable: true })?;
        }
        _.decl.has_routes = true;
        _.memoEdit(ix);
        return true;
    }

    fn takeDragEvent(*_): DragEvent? {
        const req = _.drag_request ?? return null;
        const node = _.lastScopedNode() ?? return null;
        if (_.decl.id.asSlice()[node as usize].bits != req.key) return null;
        _.drag_request = null;
        _.request_consumed = true;
        return req.event;
    }

    fn onDrag(*_, send: auto): void ! RaiiColError {
        if (_.markDraggableLast()?) {
            if (ev := _.takeDragEvent()) {
                if (msg := send(ev)) _.reply = msg;
            }
        }
    }

    fn markInputLast(*_, mask: InputMask): bool ! RaiiColError {
        const bits = mask.bits();
        if (bits == 0 || _.last_closed == NO_NODE) return false;
        const node = _.last_closed;
        const ix: usize = node as usize;
        if (ix < _.msg_floor || ix >= _.decl.len()) return false;
        if (isScrollNodeKind(_.decl.kind.asSlice()[ix]) || _.decl.id.asSlice()[ix].isNone()) return false;
        if (hasNodeMark(&_.decl, ix, ViewMarkQuery.InputHandler)) return false;
        insertMarkSorted(*_.decl, ViewMark{ node: node, input_mask: bits })?;
        _.decl.has_routes = true;
        _.memoEdit(ix);
        return true;
    }

    fn takeInputEvent(*_, mask: InputMask): InputEvent? {
        if (_.last_closed == NO_NODE) return null;
        const ix: usize = _.last_closed as usize;
        if (ix < _.msg_floor || ix >= _.decl.len()) return null;
        const want = _.decl.id.asSlice()[ix].bits;
        if (req := _.input_request) {
            if (req.key == want) {
                _.input_request = null;
                _.request_consumed = true;
                _.probe_target_seen = true;
                if (mask.intersects(InputMask.fromKind(req.event.kind))) {
                    return req.event;
                }
                _.input_reply = INPUT_REPLY_MASKED;
                return null;
            }
        }
        return null;
    }

    fn recordInputReply(*_, reply: Reply<Msg>) {
        switch (reply.tag) {
            .Send => {
                _.reply = reply.msg;
                _.input_reply = INPUT_REPLY_SEND;
            },
            .Take => _.input_reply = INPUT_REPLY_TAKE,
            .Pass => _.input_reply = INPUT_REPLY_PASS,
        }
    }

    fn onInput(*_, send: auto): void ! RaiiColError {
        _.onInputMasked(InputMask.all(), send)?;
    }

    fn onInputMasked(*_, mask: InputMask, send: auto): void ! RaiiColError {
        if (_.markInputLast(mask)?) {
            if (ev := _.takeInputEvent(mask)) {
                _.recordInputReply(send(ev));
            }
        }
    }

    /// Declares a window/scope keyboard shortcut binding.
    fn keyBind(*_, k: KeyIn, mods: Mods, msg: Msg): void ! RaiiColError {
        const at: u32 = _.msgs.len as u32;
        _.msgs.push(msg)?;
        _.decl.has_routes = true;
        const depth = _.open.len;
        const scope = if (depth == 0) NO_KEY else _.decl.id.asSlice()[_.open.asSlice()[depth - 1] as usize];
        const id_base = if (depth == 0 && _.scopes.len == 0) NO_KEY else _.scopeId();
        const id = id_base.child("key").index(hashKeyIn(k)).index(hashMods(mods));
        _.decl.keys.push(KeyBind{ key: k, mods: mods, msg: at, id: id, scope: scope, owner: NO_KEY })?;
        _.edit_gen +%= 1;
    }

    /// Attaches a focus-owned key binding to the target node in the current scope.
    fn onKey(*_, k: KeyIn, mods: Mods, msg: Msg): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        const owner = _.decl.id.asSlice()[node as usize];
        if (owner.isNone()) return;
        const at: u32 = _.msgs.len as u32;
        _.msgs.push(msg)?;
        _.decl.has_routes = true;
        const id = owner.child("on_key").index(hashKeyIn(k)).index(hashMods(mods));
        _.decl.keys.push(KeyBind{ key: k, mods: mods, msg: at, id: id, scope: owner, owner: owner })?;
        _.memoEdit(node as usize);
    }

    // --- Text Fields (`platformField`, `textField`, `field`) ---

    fn resolveFieldSlotFont(spec: FieldSpec): FieldSlotFont {
        const slot = _.resolveStyleSlot(spec.style);
        let font = if ((slot as usize) < _.decl.styles.len) _.decl.styles.asSlice()[slot as usize].font else Font.body();
        if (ft := spec.font) font = ft;
        return FieldSlotFont{ slot: slot, font: font };
    }

    fn declareFieldWithHint(
        *_, name: string, lbl: string, hint: string, w: Sizing, h: Sizing, font: Font,
        style_slot: u32, txt: []const u8, sel: Selection, rev: u64, kind: FieldKind,
        read_only: bool, input_owner: FieldInputOwner,
    ): void ! RaiiColError {
        _.decl.has_routes = true;
        const id = _.scopeId().child(name);
        const display = if (txt.len == 0 && !read_only) hint else txt;
        const node = _.putIdStyled(id, NodeKind.Button, w, h, 0.0, null, display, font, style_slot)?;
        const lbl_at: u32 = _.decl.bytes.len as u32;
        if (lbl.len > 0) _.decl.bytes.appendSlice(lbl)?;
        const val_len: u32 = txt.len as u32;
        insertMarkSorted(*_.decl, ViewMark{
            node: node,
            multiline_field: kind == FieldKind.MultiLine,
            has_field_label: true,
            field_label_at: lbl_at,
            field_label_len: lbl.len as u32,
            flags: if (read_only) VIEW_READ_ONLY else 0,
            value_at: _.decl.text_at.asSlice()[node as usize],
            value_len: val_len,
        })?;
        const first_stop: u32 = _.field_stops.len as u32;
        _.fields.push(FieldBinding{
            node: node,
            id: id,
            selection: sel,
            text_rev: rev,
            first_stop: first_stop,
            stop_count: 0,
            kind: kind,
            value_len: val_len,
            read_only: read_only,
            input_owner: input_owner,
        })?;
    }

    fn platformField(
        *_, name: string, lbl: string, value: []const u8, sel: Selection, rev: u64,
        multiline: bool, spec: FieldSpec,
    ): void ! RaiiColError {
        _.platformFieldWithHint(name, lbl, lbl, value, sel, rev, multiline, spec)?;
    }

    fn platformFieldWithHint(
        *_, name: string, lbl: string, hint: string, value: []const u8, sel: Selection, rev: u64,
        multiline: bool, spec: FieldSpec,
    ): void ! RaiiColError {
        const rf = _.resolveFieldSlotFont(spec);
        const kind = if (multiline) FieldKind.MultiLine else FieldKind.SingleLine;
        _.declareFieldWithHint(name, lbl, hint, spec.w, spec.h, rf.font, rf.slot, value, sel, rev, kind, false, FieldInputOwner.Platform)?;
        if (multiline && _.fields.len > 0) {
            let last = *_.fields.asMutSlice()[_.fields.len - 1];
            if (spec.top_inset > 0.0 && isFiniteF32(spec.top_inset)) last.top_inset = spec.top_inset;
            if (spec.scroll_y > 0.0 && isFiniteF32(spec.scroll_y)) last.scroll_y = spec.scroll_y;
            last.swipe_dismiss = spec.swipe_dismiss;
            last.follow_caret = spec.follow_caret;
            last.smooth_ime_step = spec.smooth_ime_step;
        }
    }

    fn takeFieldChange(*_, f: &TextField): FieldChange? {
        if (req := _.request) {
            if (req.route.target.owner.key == _.lastId().bits) {
                _.probe_target_seen = true;
                if (!f.read_only && req.route.kind == FieldKind.SingleLine && f.accepts(req.route.text_rev, req.change)) {
                    _.request = null;
                    return req.change;
                }
            }
        }
        return null;
    }

    fn textField(*_, name: string, lbl: string, f: &TextField, spec: FieldSpec, send: auto): void ! RaiiColError {
        const rf = _.resolveFieldSlotFont(spec);
        _.declareFieldWithHint(name, lbl, lbl, spec.w, spec.h, rf.font, rf.slot, f.text(), f.selection, f.rev, FieldKind.SingleLine, f.read_only, FieldInputOwner.Scene)?;
        if (_.request != null) {
            if (change := _.takeFieldChange(f)) {
                _.reply = send(change);
            }
            return;
        }
        if (_.drag_request != null || _.request_consumed || _.reply != null || _.input_request != null || _.is_probe) return;
        const cnt = f.appendStops(*_.field_stops)?;
        if (_.fields.len > 0) _.fields.asMutSlice()[_.fields.len - 1].stop_count = cnt;
    }

    /// Declares a string-backed single-line field with engine-held `SimpleFieldBook` state.
    fn field(*_, name: string, lbl: string, value: []const u8, spec: FieldSpec, send: auto): void ! RaiiColError {
        const rf = _.resolveFieldSlotFont(spec);
        const id = _.scopeId().child(name);
        const probe_active = _.request != null || _.drag_request != null || _.request_consumed || _.reply != null || _.input_request != null || _.is_probe;
        if (probe_active) _.simple_fields.armed = false;
        const pre_len = _.simple_fields.len();
        const idx = _.simple_fields.ensure(id.bits, value)?;
        const existed = idx < pre_len;
        if (!probe_active) _.simple_fields.markSeen(idx);
        // Reconcile external string value if changed
        if (!std.mem.eql(u8, _.simple_fields.entries.asSlice()[idx].state.text(), value)) {
            const clean = fieldSingleLine(_.alloc, value)?;
            if (!std.mem.eql(u8, _.simple_fields.entries.asSlice()[idx].state.text(), clean.asSlice())) {
                if (existed) _.simple_fields.recordRollback(idx)?;
                _.simple_fields.entries.asMutSlice()[idx].state.set(clean.asSlice())?;
            }
        }
        // Snapshot current field state metadata for declaration
        const cur_sel = _.simple_fields.entries.asSlice()[idx].state.selection;
        const cur_rev = _.simple_fields.entries.asSlice()[idx].state.rev;
        const cur_ro = _.simple_fields.entries.asSlice()[idx].state.read_only;
        let txt_copy = OwnedBytes.init(_.alloc);
        txt_copy.appendSlice(_.simple_fields.entries.asSlice()[idx].state.text())?;
        _.declareFieldWithHint(name, lbl, lbl, spec.w, spec.h, rf.font, rf.slot, txt_copy.asSlice(), cur_sel, cur_rev, FieldKind.SingleLine, cur_ro, FieldInputOwner.Scene)?;
        if (_.request != null) {
            if (change := _.takeFieldChange(&_.simple_fields.entries.asSlice()[idx].state)) {
                if (existed) _.simple_fields.recordRollback(idx)?;
                _.request_consumed = true;
                const act = _.simple_fields.entries.asMutSlice()[idx].state.applyChange(change)?;
                if (act == FieldAction.Changed) {
                    _.reply = send(_.simple_fields.entries.asSlice()[idx].state.text());
                }
            }
        } else if (!probe_active) {
            const cnt = _.simple_fields.entries.asSlice()[idx].state.appendStops(*_.field_stops)?;
            if (_.fields.len > 0) _.fields.asMutSlice()[_.fields.len - 1].stop_count = cnt;
        }
    }

    fn pruneSimpleFields(*_) { _.simple_fields.prune(); }
    fn disarmSimpleFields(*_) { _.simple_fields.armed = false; _.simple_fields.next = 0; }
    fn beginSimpleFieldProbe(*_) {
        _.simple_fields.clearRollback();
        _.simple_fields.rb_floor = 0;
        _.simple_fields.scope_depth = 0;
        _.simple_fields.tx_len = _.simple_fields.len();
        _.simple_fields.armed = false;
        _.simple_fields.next = 0;
    }
    fn rollbackSimpleFields(*_) {
        _.simple_fields.truncateEntries(_.simple_fields.tx_len);
        _.simple_fields.rollbackTo(0);
        _.simple_fields.armed = false;
        _.simple_fields.next = 0;
        _.simple_fields.scope_depth = 0;
        _.simple_fields.rb_floor = 0;
    }
    fn purgeRetiredSimpleFields(*_, reg: &ControlRegistry) { _.simple_fields.purgeRetired(reg, _.window); }
    fn syncSimpleFieldOwners(*_, reg: &ControlRegistry) { _.simple_fields.syncOwners(reg, _.window); }

    // --- Springs & Memoization ---

    fn spring(*_, name: string, target: f32, token: SpringToken): f32 ! RaiiColError {
        _.memo.recording = null;
        _.memo_poisoned = true;
        return _.springs.at(_.scopeId().child(name), target, token, _.now_ns);
    }

    fn springSize(*_): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        const n = _.decl.sprung.len;
        if (n == 0 || _.decl.sprung.asSlice()[n - 1] < node) {
            _.decl.sprung.push(node)?;
            _.memoEdit(node as usize);
            return;
        }
        if (_.decl.sprung.asSlice()[n - 1] == node) return;
        let lo: usize = 0;
        let hi: usize = n;
        const sp = _.decl.sprung.asSlice();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (sp[mid] < node) { lo = mid + 1; } else { hi = mid; }
        }
        if (lo < n && sp[lo] == node) return;
        _.decl.sprung.push(node)?;
        let mut_sp = _.decl.sprung.asMutSlice();
        let k: usize = n;
        while (k > lo) { mut_sp[k] = mut_sp[k - 1]; k -= 1; }
        mut_sp[lo] = node;
        _.memoEdit(node as usize);
    }

    fn memoEdit(*_, node: usize) {
        if (node < _.memo_edit_floor) _.memo_edit_floor = node;
        _.memo.invalidateFrom(node);
        _.edit_gen +%= 1;
    }

    fn preserveMemoEntries(*_) {
        if (_.memo.entries.len > 0) _.memo.active = _.memo.entries.len;
    }

    fn beginMemo(*_, name: string, rev: u64): MemoHandle? ! RaiiColError {
        if (_.memo_uncached) return MemoHandle{ slot: 0, depth: _.memo.stack.len };
        if (_.is_probe && _.probeDone()) return null;
        const id = _.scopeId().child(name);
        const slot = _.memo.findOrCreate(id, rev)?;
        const depth = _.memo.stack.len;
        _.memo.stack.push(slot)?;
        if (depth == 0) {
            _.memo.recording = MemoRecording{
                slot: slot,
                start_node: _.decl.len(),
                start_bytes: _.decl.bytes.len,
                start_marks: _.decl.marks.len,
                start_keys: _.decl.keys.len,
                start_msgs: _.msgs.len,
            };
        }
        return MemoHandle{ slot: slot, depth: depth };
    }

    fn endMemo(*_, h: MemoHandle): void ! RaiiColError {
        if (_.memo_uncached) return;
        if (_.memo.stack.len > h.depth) _.memo.stack.len = h.depth;
        if (rec := _.memo.recording) {
            if (rec.slot == h.slot && h.depth == 0) {
                const end_node = _.decl.len();
                _.memo.spans.push(MemoSpan{ slot: h.slot, start_node: rec.start_node, end_node: end_node })?;
                if (h.slot < _.memo.entries.len) {
                    let e = *_.memo.entries.asMutSlice()[h.slot];
                    e.node_count = end_node - rec.start_node;
                    e.ready = true;
                }
                _.memo.recording = null;
            }
        }
    }

    fn abortMemo(*_, h: MemoHandle) {
        if (_.memo_uncached) return;
        if (_.memo.stack.len > h.depth) _.memo.stack.len = h.depth;
        if (rec := _.memo.recording) {
            if (rec.slot == h.slot) {
                if (h.slot < _.memo.entries.len) _.memo.entries.asMutSlice()[h.slot].ready = false;
                _.memo.recording = null;
            }
        }
    }

    fn abortOpenMemo(*_) {
        if (rec := _.memo.recording) {
            if (rec.slot < _.memo.entries.len) {
                let e = *_.memo.entries.asMutSlice()[rec.slot];
                e.ready = false;
                e.msg_len = 0;
            }
            _.memo.recording = null;
        }
        _.memo.stack.clearRetainingCapacity();
        _.memo.spans.clearRetainingCapacity();
        _.memo_poisoned = true;
        _.memo.active = _.memo.entries.len;
    }

    fn colRev(*_, name: string, rev: u64, b: BoxSpec, body: auto): void ! ViewError {
        const mh_opt = _.beginMemo(name, rev) catch |e| return mapColErr(e);
        if (mh := mh_opt) {
            const g = _.openCol(name, b) catch |e| {
                _.abortMemo(mh);
                return mapColErr(e);
            };
            if (!_.is_probe || _.probeEnter()) body(_);
            _.end(g) catch |e| {
                _.abortMemo(mh);
                return e;
            };
            _.endMemo(mh) catch |e| return mapColErr(e);
        }
    }

    fn rowRev(*_, name: string, rev: u64, b: BoxSpec, body: auto): void ! ViewError {
        const mh_opt = _.beginMemo(name, rev) catch |e| return mapColErr(e);
        if (mh := mh_opt) {
            const g = _.openRow(name, b) catch |e| {
                _.abortMemo(mh);
                return mapColErr(e);
            };
            if (!_.is_probe || _.probeEnter()) body(_);
            _.end(g) catch |e| {
                _.abortMemo(mh);
                return e;
            };
            _.endMemo(mh) catch |e| return mapColErr(e);
        }
    }

    // --- Virtual Key Prefix Scope (`pushScope` / `popScope`) ---

    /// Pushes a virtual key scope without emitting a layout node (preserves flat flex siblings).
    fn pushScope(*_, name: string): usize ! RaiiColError {
        const depth = _.open.len;
        const child_id = _.scopeId().child(name);
        const saved_ord: usize = _.next_ord.asSlice()[depth] as usize;
        _.next_ord.asMutSlice()[depth] = 0;
        _.scopes.push(KeyScope{ depth: depth, id: child_id })?;
        return saved_ord;
    }

    /// Pops the virtual key scope pushed by `pushScope`, restoring the parent sibling ordinal.
    fn popScope(*_, saved_ord: usize) {
        if (_.scopes.len == 0) return;
        const depth = _.scopes.asSlice()[_.scopes.len - 1].depth;
        _.scopes.len -= 1;
        if (depth < _.next_ord.len) _.next_ord.asMutSlice()[depth] = saved_ord as u32;
    }

    /// Executes `body` under virtual key prefix `name` without inserting a layout node.
    fn scoped(*_, name: string, body: auto): void ! ViewError {
        const saved_ord = _.pushScope(name) catch |e| return mapColErr(e);
        body(_);
        _.popScope(saved_ord);
    }

    // --- Semantic & Accessibility Marks (`shared`, `decorative`, `describe*`) ---

    fn shared(*_, tag: string): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        _.decl.shares.push(Share{ node: node, tag: key(tag) })?;
        _.memoEdit(node as usize);
    }

    fn decorative(*_): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        insertMarkSorted(*_.decl, ViewMark{ node: node, decorative: true })?;
        _.memoEdit(node as usize);
    }

    fn describeHeading(*_): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        if (!isTextNodeKind(_.decl.kind.asSlice()[node as usize])) return;
        insertMarkSorted(*_.decl, ViewMark{ node: node, is_heading: true })?;
        _.memoEdit(node as usize);
    }

    fn describeDialog(*_): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        insertMarkSorted(*_.decl, ViewMark{ node: node, is_dialog: true })?;
        _.memoEdit(node as usize);
    }

    fn describeSwitch(*_, checked: bool): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        insertMarkSorted(*_.decl, ViewMark{ node: node, is_switch: true, flags: if (checked) CHECKED else 0 })?;
        _.memoEdit(node as usize);
    }

    fn describeRadio(*_, checked: bool): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        insertMarkSorted(*_.decl, ViewMark{ node: node, extra: VIEW_MARK_RADIO, flags: if (checked) CHECKED else 0 })?;
        _.memoEdit(node as usize);
    }
    fn describeImage(*_, lbl: string): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        const at: u32 = _.decl.bytes.len as u32;
        if (lbl.len > 0) _.decl.bytes.appendSlice(lbl)?;
        insertMarkSorted(*_.decl, ViewMark{ node: node, extra: VIEW_MARK_IMAGE, value_at: at, value_len: lbl.len as u32 })?;
        _.memoEdit(node as usize);
    }
    fn describeLivePolite(*_): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        insertMarkSorted(*_.decl, ViewMark{ node: node, extra: VIEW_MARK_LIVE_POLITE })?;
        _.memoEdit(node as usize);
    }
    fn pushTextMark(*_, extra: u8, txt: string): void ! RaiiColError {
        if (txt.len == 0) return;
        const node = _.lastScopedNode() ?? return;
        const cur = _.decl.bytes.len;
        const max_u32: usize = 0xFFFF_FFFF;
        if (cur > max_u32 || txt.len > max_u32 - cur) return;
        _.decl.bytes.appendSlice(txt)?;
        insertMarkSorted(*_.decl, ViewMark{ node: node, extra: extra, value_at: cur as u32, value_len: txt.len as u32 })?;
        _.memoEdit(node as usize);
    }
    fn describeClickLabel(*_, lbl: string): void ! RaiiColError { _.pushTextMark(VIEW_MARK_CLICK_LABEL, lbl)?; }
    fn describePaneTitle(*_, title: string): void ! RaiiColError { _.pushTextMark(VIEW_MARK_PANE_TITLE, title)?; }
    fn describeLocale(*_, bcp47: string): void ! RaiiColError { _.pushTextMark(VIEW_MARK_LOCALE, bcp47)?; }
    fn describeLabel(*_, lbl: string): void ! RaiiColError { _.pushTextMark(VIEW_MARK_LABEL, lbl)?; }
    fn describeRange(*_, current: f32, min_v: f32, max_v: f32, adjustable: bool, slider: bool): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        const extra: u8 = if (slider) VIEW_MARK_SLIDER else if (adjustable) VIEW_MARK_RANGE_ADJ else VIEW_MARK_RANGE;
        insertMarkSorted(*_.decl, ViewMark{ node: node, extra: extra, aux0: @bitCast(current), aux1: @bitCast(min_v), aux2: @bitCast(max_v) })?;
        _.memoEdit(node as usize);
    }
    fn describeTraversal(*_, index: i32): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        const raw: u32 = @bitCast(index);
        insertMarkSorted(*_.decl, ViewMark{ node: node, extra: VIEW_MARK_TRAVERSAL, aux0: raw })?;
        _.memoEdit(node as usize);
    }
    fn requestA11yFocus(*_, seq: u64): void ! RaiiColError {
        if (seq == 0) return;
        const node = _.lastScopedNode() ?? return;
        insertMarkSorted(*_.decl, ViewMark{ node: node, extra: VIEW_MARK_FOCUS_REQ, aux0: (seq & 0xFFFF_FFFF) as u32, aux1: (seq >> 32) as u32 })?;
        _.memoEdit(node as usize);
    }
    fn describe(*_, flags: u8, value: string): void ! RaiiColError { _.describeBytes(flags, value)?; }
    fn describeBytes(*_, flags: u8, value: []const u8): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        const at: u32 = _.decl.bytes.len as u32;
        if (value.len > 0) _.decl.bytes.appendSlice(value)?;
        insertMarkSorted(*_.decl, ViewMark{ node: node, flags: flags, value_at: at, value_len: value.len as u32 })?;
        _.memoEdit(node as usize);
    }
    fn describeU64(*_, flags: u8, value: u64): void ! RaiiColError {
        const node = _.lastScopedNode() ?? return;
        let digits: [24]u8 = [0; 24];
        const len = writeDecimalU64(*digits, value);
        const at: u32 = _.decl.bytes.len as u32;
        _.decl.bytes.appendSlice(digits[0..len])?;
        insertMarkSorted(*_.decl, ViewMark{ node: node, flags: flags, value_at: at, value_len: len as u32 })?;
        _.memoEdit(node as usize);
    }

    fn deinit(*_) {
        _.decl.deinit(); _.memo.deinit(); _.simple_fields.deinit(); _.springs.deinit();
        _.msgs.deinit(); _.fields.deinit(); _.field_stops.deinit(); _.open.deinit();
        _.next_ord.deinit(); _.scopes.deinit(); _.hover_trail.deinit(); _.probe_trail.deinit(); _.measure.deinit();
    }
    ~init() { _.deinit(); }
}

/// Runs `body` on a scoped child `View<Child>`, appending mapped nodes directly into `parent`
/// under key prefix `name` and mapping all emitted child messages through `wrap(child_msg) -> Msg`.
pub fn viewScope<Msg, Child>(
    parent: *View<Msg>,
    name: string,
    wrap: auto,
    body: auto,
): void ! ViewError {
    const saved_ord = parent.pushScope(name) catch |e| return mapColErr(e);
    let child = View<Child>.init(parent.alloc, 16, parent.vw, parent.vh) catch |e| {
        parent.popScope(saved_ord);
        return mapColErr(e);
    };
    child.now_ns = parent.now_ns;
    child.hovered = parent.hovered;
    child.is_probe = parent.is_probe;
    child.memo_uncached = true;
    child.window = parent.window;
    const scope_prefix = parent.scopeId();
    child.scopes.push(KeyScope{ depth: 0, id: scope_prefix }) catch |e| {
        parent.popScope(saved_ord);
        return mapColErr(e);
    };
    body(*child);
    if (child.open.len != 0) {
        parent.popScope(saved_ord);
        return ViewError.UnclosedGroups;
    }
    parent.reads_viewport = parent.reads_viewport || child.reads_viewport;
    parent.reads_hover = parent.reads_hover || child.reads_hover;
    parent.reads_measure = parent.reads_measure || child.reads_measure;
    parent.measure_miss = parent.measure_miss || child.measure_miss;
    const msg_base: u32 = parent.msgs.len as u32;
    const parent_top: u32 = if (parent.open.len > 0) parent.open.asSlice()[parent.open.len - 1] else NO_NODE;
    let mi: usize = 0;
    while (mi < child.msgs.len) : (mi += 1) {
        parent.msgs.push(wrap(child.msgs.asSlice()[mi])) catch |e| {
            parent.popScope(saved_ord);
            return mapColErr(e);
        };
    }
    if (cr := child.reply) {
        if (parent.reply == null && !parent.request_consumed) parent.reply = wrap(cr);
    }
    const last_node = spliceChildDecl(parent.alloc, *parent.decl, &child.decl, parent_top, msg_base) catch |e| {
        parent.popScope(saved_ord);
        return mapColErr(e);
    };
    if (last_node != NO_NODE) parent.last_closed = last_node;
    parent.popScope(saved_ord);
}
