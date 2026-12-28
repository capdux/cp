// Origin: Ported from _ref/blood/pkg/ui/routing/ephemera.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Ephemeral frame-rate UI state (`Ephemera`): hover/press/focus/caret/selection/IME preedit,
// bounded LRU scroll & rubber-band spring table (X and Y axes), Android-style stretch physics
// on both axes, non-uniform presentation scales (`ScaleXy`), stretch anchor outsets, and
// transient Popup/Menu dismissal stack (click-outside & Escape dismissal). Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Pose, Spring } from "../../../motion/src/index.cp";
import { Id, NO_KEY, Rect, absF32, isFiniteF32, maxF32, minF32, nonnegF32, } from "../gpu/abi.cp";
import { Overscroll } from "../style.cp";
import { Decl, FOCUS, HOVER, Laid, NO_SLOT, NodeKind, PRESS, SCALE_XY_CAP, Shown, tableSize, } from "../slab/slab.cp";
import { contentHLaid, scrollViewportH } from "../slab/layout.cp";
import { IdIndex, Sprung } from "../slab/motion.cp";
import { band, clampScroll, unband } from "../motion/track.cp";
import { Button, Input, SceneInputKind } from "../view/events.cp";
import { Edge, Selection as DocSelection, snapBoundary } from "../text/editCore.cp";
import { DragGrip, InputGrip, InputTarget, Owner, Pick, } from "./authority.cp";
import {
    EdgeStretch, STRETCH_FLING_DESTRETCH, STRETCH_OUTSET_CAP, ScrollAt, StretchOutset,
    StretchOutsetPair, StretchPair, StretchPhase, StretchRelaxResult, isPosFinite,
    rubberBandPanSprung, stretchFlingDistancePx,
} from "./overscroll.cp";
import { focusOccluded, isListKind, isScrollKind } from "./projectionHit.cp";

// ============================================================================
// Constants & Core Ephemera POD Types
// ============================================================================

const PREEDIT_RESERVE: usize = 512;
const SCROLL_RESERVE: usize = 64;
const INPUT_CLICK_WINDOW_NS: u64 = 400_000_000;
const INPUT_CLICK_RADIUS_SQ: f32 = 16.0;
const VISITED_SCROLL_SLOT: u32 = NO_SLOT - 1;
pub const POPUP_STACK_CAP: usize = 16;

/// The insertion point in the text field `field`, as a byte offset.
pub struct Caret {
    field: Id = NO_KEY, at: u32 = 0,
    fn eql(other: Caret): bool { return _.field.eql(other.field) && _.at == other.at; }
}

/// Last model-declared selection acknowledged for the focused field.
pub struct DeclaredSelection {
    owner: Owner = Owner{},
    text_rev: u64 = 0, anchor: u64 = 0, caret: u64 = 0,
    fn eql(other: DeclaredSelection): bool {
        return _.owner.eql(other.owner)
            && _.text_rev == other.text_rev
            && _.anchor == other.anchor
            && _.caret == other.caret;
    }
}

/// A selected byte range in `field`; `anchor` stays where the selection began.
pub struct FieldSelection {
    field: Id = NO_KEY, anchor: u32 = 0, head: u32 = 0,
    fn eql(other: FieldSelection): bool {
        return _.field.eql(other.field) && _.anchor == other.anchor && _.head == other.head;
    }
}

/// Active IME preedit/marked composition range in `field`; UTF-8 bytes live in `Ephemera.preedit_bytes`.
pub struct Preedit {
    field: Id = NO_KEY, len: u32 = 0, cursor_start: u32 = 0, cursor_end: u32 = 0, doc_rev: u64 = 0,
    start: u64 = 0, end: u64 = 0,
    fn eql(other: Preedit): bool {
        return _.field.eql(other.field)
            && _.len == other.len
            && _.cursor_start == other.cursor_start
            && _.cursor_end == other.cursor_end
            && _.doc_rev == other.doc_rev
            && _.start == other.start
            && _.end == other.end;
    }
}

/// Result of consuming active IME preedit on commit.
pub struct CommitPreeditResult { had_active: bool = false, was_composed: bool = false, }

/// Incremental document edit delta used to reconcile or cancel an active IME preedit.
pub struct EditDelta { rev: u64 = 0, at: u64 = 0, deleted_len: u64 = 0, inserted_len: u64 = 0, }

/// Remaps a byte offset across `delta` (helper mirroring `ui.doc.remap_selection`).
fn remapOffset(pos: u64, delta: EditDelta): u64 {
    if (pos < delta.at) return pos;
    const del_end = delta.at +| delta.deleted_len;
    if (pos <= del_end) return delta.at +| delta.inserted_len;
    return (pos - delta.deleted_len) +| delta.inserted_len;
}

/// Remaps a `DocSelection` across an applied `EditDelta`.
pub fn remapDocSelection(sel: DocSelection, delta: EditDelta): DocSelection {
    return DocSelection{
        anchor: remapOffset(sel.anchor as u64, delta) as usize,
        caret: remapOffset(sel.caret as u64, delta) as usize,
    };
}

/// Whether something sliding under the pointer's last place would be under a pointer at all.
pub enum PointerState {
    /// It left the window, or a finger let go.
    Away, Hovers,
    /// It came down without hovering first (touch), and is away again once `serial` lets go.
    Touches: u64,
    fn isAway(): bool { switch (_) { .Away => return true, else => return false } }
    fn isHovers(): bool { switch (_) { .Hovers => return true, else => return false } }
    fn isTouches(): bool { switch (_) { .Touches _ => return true, else => return false } }
}

/// Multi-click counter for `View.on_input` presses (same node and button within 400 ms and 4 pt).
pub struct InputClickTracker {
    has_last: bool = false,
    last_owner: Owner = Owner{},
    last_epoch: u64 = 0, last_button: Button = Button.Left, last_x: f32 = 0.0, last_y: f32 = 0.0,
    last_ns: u64 = 0, count: u32 = 0,
    fn record(*_, owner: Owner, epoch: u64, button: Button, x: f32, y: f32, now_ns: u64): u32 {
        const finite = isFiniteF32(x) && isFiniteF32(y);
        const same = _.has_last && _.last_owner.eql(owner) && _.last_epoch == epoch && _.last_button == button;
        const in_time = now_ns >= _.last_ns && (now_ns - _.last_ns) <= INPUT_CLICK_WINDOW_NS;
        let in_radius = false;
        if (same && finite && isFiniteF32(_.last_x) && isFiniteF32(_.last_y)) {
            const dx = x - _.last_x; const dy = y - _.last_y;
            in_radius = dx * dx + dy * dy <= INPUT_CLICK_RADIUS_SQ;
        }
        const next: u32 = if (same && in_time && in_radius) (if (_.count == std.math.maxInt(u32)) std.math.maxInt(u32) else _.count + 1) else 1;
        _.has_last = finite; _.last_owner = owner; _.last_epoch = epoch; _.last_button = button; _.last_x = x;
        _.last_y = y; _.last_ns = now_ns; _.count = next;
        return next;
    }
    fn reset(*_) { _.has_last = false; _.count = 0; }
}

/// Per-node non-uniform presentation scale applied after layout, optionally with a separate
/// scale applied to direct children around the node's presented bounds.
pub struct EphemeraScaleXy {
    id: Id = NO_KEY, sx: f32 = 1.0, sy: f32 = 1.0, anchor_x: f32 = 0.5, anchor_y: f32 = 0.5,
    child_sx: f32 = 1.0, child_sy: f32 = 1.0, child_anchor_x: f32 = 0.5, child_anchor_y: f32 = 0.0,
    fn eql(other: EphemeraScaleXy): bool {
        return _.id.eql(other.id)
            && _.sx == other.sx && _.sy == other.sy
            && _.anchor_x == other.anchor_x && _.anchor_y == other.anchor_y
            && _.child_sx == other.child_sx && _.child_sy == other.child_sy
            && _.child_anchor_x == other.child_anchor_x && _.child_anchor_y == other.child_anchor_y;
    }
}

enum ScrollKind: u8 { Scroll = 0, ListResidual = 1 }

// ============================================================================
// Transient Popup / Menu Stack & Dismissal Policy (Click-Outside & Escape)
// ============================================================================

/// Kind of transient overlay surface on the ephemera popup/menu stack.
pub enum PopupKind: u8 {
    Menu = 0, Popover = 1, Tooltip = 2, Dialog = 3,
}

/// Reason a popup/menu layer was dismissed from the ephemera stack.
pub enum DismissReason: u8 {
    None = 0, Escape = 1, OutsidePointer = 2, Explicit = 3, Cascade = 4,
}

/// One active transient popup, dropdown menu, tooltip, or modal sheet on the ephemera stack.
pub struct PopupLayer {
    id: Id = NO_KEY, kind: PopupKind = PopupKind.Menu,
    bounds: Rect = Rect{},
    anchor_bounds: Rect = Rect{},
    modal: bool = false, dismiss_on_escape: bool = true, dismiss_on_outside: bool = true,
    restore_focus: Id = NO_KEY,
    fn containsPoint(px: f32, py: f32): bool {
        if (_.bounds.contains(px, py)) return true;
        if (_.anchor_bounds.w > 0.0 && _.anchor_bounds.h > 0.0 && _.anchor_bounds.contains(px, py)) return true;
        return false;
    }
    fn eql(other: PopupLayer): bool {
        return _.id.eql(other.id)
            && _.kind == other.kind
            && _.bounds.eql(other.bounds)
            && _.modal == other.modal;
    }
}

/// Result of evaluating an Escape key or outside pointer press against the popup stack.
pub struct DismissOutcome {
    dismissed_count: usize = 0, top_dismissed: Id = NO_KEY, reason: DismissReason = DismissReason.None,
    consumed_event: bool = false,
}

// ============================================================================
// Ephemera Container
// ============================================================================

pub struct Ephemera {
    hover: Id = NO_KEY, press: Id = NO_KEY, grip: Pick? = null, grip_serial: u64 = 0,
    held_field_tap: Pick? = null, drag: DragGrip? = null, input_grip: InputGrip? = null,
    input_hover: InputTarget? = null, input_ancestors: ManagedVec<InputTarget>,
    input_focused: InputTarget? = null,
    input_focused_rect: Rect = Rect{},
    input_clicks: InputClickTracker = InputClickTracker{},
    focus: Id = NO_KEY, focus_owner: Owner? = null, pointer_focus: bool = false, voice: Id = NO_KEY,
    pointer_x: f32 = -1.0, pointer_y: f32 = -1.0, pointer: PointerState = PointerState.Away,
    caret: Caret? = null, selection: FieldSelection? = null, declared_selection: DeclaredSelection? = null,
    deferred_selection: DeclaredSelection? = null, preedit: Preedit? = null, preedit_bytes: OwnedBytes,
    preedit_document: Owner? = null, cancel_ime: bool = false, scroll: ManagedVec<ScrollAt>,
    scroll_cap: usize = 0, scroll_clock: u64 = 0, scroll_ix: IdIndex, pixel_scale: f32 = 1.0,
    scale_xy: [16]EphemeraScaleXy = [EphemeraScaleXy{}; 16],
    scale_xy_len: usize = 0,
    stretch_outset: [4]StretchOutset = [StretchOutset{}; 4],
    stretch_outset_len: usize = 0,
    popups: [16]PopupLayer = [PopupLayer{}; 16],
    popup_len: usize = 0,
    static fn withCapacity(alloc: std.mem.Allocator, cap: usize): Ephemera ! RaiiColError {
        const sc: usize = if (cap == 0) 0 else (if (SCROLL_RESERVE > cap) SCROLL_RESERVE else cap);
        const pb: usize = if (cap == 0) 0 else PREEDIT_RESERVE;
        let scroll_ix = if (sc == 0) IdIndex{ slots: ManagedVec<u32>.init(alloc), mask: 0, duplicates: false }
            else (IdIndex.init(alloc, sc)?);
        let ok_ix = false;
        defer if (!ok_ix) scroll_ix.~init();
        let e = Ephemera{
            input_ancestors: ManagedVec<InputTarget>.init(alloc), preedit_bytes: OwnedBytes.init(alloc),
            scroll: ManagedVec<ScrollAt>.init(alloc), scroll_cap: sc, scroll_ix: move scroll_ix,
        };
        ok_ix = true;
        let ok = false; defer if (!ok) e.~init();
        if (pb > 0) e.preedit_bytes.reserve(pb)?;
        if (sc > 0) e.scroll.reserve(sc)?;
        ok = true;
        return e;
    }
    static fn init(alloc: std.mem.Allocator): Ephemera ! RaiiColError {
        return Ephemera.withCapacity(alloc, SCROLL_RESERVE);
    }

    // ── Pointer & Interaction State ────────────────────────────────────────

    /// Follows what `ev` says about the pointer; returns true when it lifts the finger `serial` put down.
    fn followPointer(*_, ev: Input, serial: u64): bool {
        switch (ev.kind) {
            .Move => {
                if (!_.pointer.isTouches() && isFiniteF32(ev.x) && isFiniteF32(ev.y)) {
                    _.pointer = if (ev.x >= 0.0 && ev.y >= 0.0) PointerState.Hovers else PointerState.Away;
                }
            },
            .Down => {
                if (!_.pointer.isHovers()) _.pointer = PointerState{ .Touches = serial };
            },
            .Up => {
                switch (_.pointer) {
                    .Touches down => {
                        if (down == serial) { _.pointer = PointerState.Away; return true; }
                    },
                    else => {},
                }
            },
            .Leave => { if (!_.pointer.isTouches()) _.pointer = PointerState.Away; },
            .Cancel => { _.pointer = PointerState.Away; _.held_field_tap = null; },
            else => {},
        }
        return false;
    }

    /// The `Shown.state` bits (`HOVER | PRESS | FOCUS`) of node `id`.
    fn state(id: Id): u8 {
        const hover_b: u8 = if (!id.isNone() && _.hover.eql(id)) HOVER else 0;
        const press_b: u8 = if (!id.isNone() && _.press.eql(id)) PRESS else 0;
        const focus_b: u8 = if (!id.isNone() && _.focus.eql(id)) FOCUS else 0;
        return hover_b | press_b | focus_b;
    }
    fn hoverTo(*_, id: Id): bool {
        const moved = !_.hover.eql(id);
        _.hover = id;
        return moved;
    }
    fn pressTo(*_, id: Id): bool {
        const moved = !_.press.eql(id);
        _.press = id;
        if (id.isNone()) {
            _.grip = null; _.grip_serial = 0;
            if (_.held_field_tap != null) {
                _.held_field_tap = null;
                if (_.pointer.isTouches()) _.pointer = PointerState.Away;
            }
            _.drag = null;
        }
        return moved;
    }
    fn hasAncestor(target: InputTarget): bool {
        const s = _.input_ancestors.asSlice(); let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].eql(target)) return true; } return false;
    }
    fn trackAncestor(*_, target: InputTarget): void ! RaiiColError {
        if (!_.hasAncestor(target)) _.input_ancestors.push(target)?;
    }
    fn forgetAncestor(*_, target: InputTarget): bool {
        const n = _.input_ancestors.len; let i: usize = 0;
        while (i < n) : (i += 1) {
            if (_.input_ancestors.buf[i].eql(target)) {
                let k = i;
                while (k + 1 < n) : (k += 1) { _.input_ancestors.buf[k] = _.input_ancestors.buf[k + 1]; }
                _.input_ancestors.truncate(n - 1);
                return true;
            }
        }
        return false;
    }
    fn tracksInput(target: InputTarget): bool {
        if (h := _.input_hover) { if (h.eql(target)) return true; } return _.hasAncestor(target);
    }
    fn clearInputState(*_) {
        _.input_grip = null; _.input_hover = null;
        _.input_ancestors.clearRetainingCapacity();
        _.input_focused = null; _.input_focused_rect = Rect.zero();
        _.input_clicks.reset();
        if (_.held_field_tap != null) {
            _.held_field_tap = null;
            if (_.pointer.isTouches()) _.pointer = PointerState.Away;
        }
    }
    fn focusTo(*_, id: Id): bool {
        const moved = !_.focus.eql(id) || _.pointer_focus;
        if (!_.focus.eql(id)) { _.focus_owner = null; _.declared_selection = null; _.deferred_selection = null; }
        _.pointer_focus = false; _.focus = id;
        if (moved) {
            if (val := _.preedit) { if (!val.field.eql(id)) * = _.cancelPreedit(); } } return moved;
    }
    fn voiceTo(*_, id: Id): bool {
        const moved = !_.voice.eql(id);
        _.voice = id;
        return moved;
    }
    fn caretTo(*_, field: Id, at: u32): bool {
        const next = Caret{ field: field, at: at };
        let same_caret = false;
        if (c := _.caret) { same_caret = c.eql(next); } const moved = !same_caret || _.selection != null;
        _.caret = next; _.selection = null;
        return moved;
    }
    fn select(*_, field: Id, anchor: u32, head: u32): bool {
        const next = FieldSelection{ field: field, anchor: anchor, head: head };
        const next_caret = Caret{ field: field, at: head };
        let same_sel = false;
        if (s := _.selection) { same_sel = s.eql(next); } let same_caret = false;
        if (c := _.caret) { same_caret = c.eql(next_caret); } const moved = !same_sel || !same_caret;
        _.selection = next; _.caret = next_caret;
        return moved;
    }

    // ── IME Preedit / Composition ──────────────────────────────────────────
    fn clearPreedit(*_): bool {
        const had = _.preedit != null;
        _.preedit = null; _.preedit_document = null;
        _.preedit_bytes.clearRetainingCapacity();
        return had;
    }
    fn takeCommitPreedit(*_, field: Id): CommitPreeditResult {
        let active = false;
        if (p := _.preedit) { active = p.field.eql(field); } const had = _.clearPreedit();
        return CommitPreeditResult{ had_active: had, was_composed: active };
    }
    fn setMarked(
        *_,
        field: Id, utf8: []const u8, cursor_start: u32, cursor_end: u32, doc_rev: u64, start: u64, end: u64,
    ): bool ! RaiiColError {
        if (utf8.len == 0) return _.clearPreedit();
        const max_u32: usize = std.math.maxInt(u32) as usize;
        const len_u32: u32 = if (utf8.len > max_u32) std.math.maxInt(u32) else (utf8.len as u32);
        const s0: u32 = if (cursor_start > len_u32) len_u32 else cursor_start;
        const e0: u32 = if (cursor_end > len_u32) len_u32 else cursor_end;
        const cs: u32 = if (s0 <= e0) s0 else e0;
        const ce: u32 = if (s0 <= e0) e0 else s0;
        const next = Preedit{
            field: field, len: len_u32, cursor_start: cs, cursor_end: ce, doc_rev: doc_rev, start: start,
            end: end,
        };
        const slice_in = utf8[0 .. len_u32 as usize];
        if (prev := _.preedit) {
            if (prev.eql(next) && std.mem.eql(u8, _.preedit_bytes.asSlice(), slice_in)) { return false; } }
                _.preedit_bytes.clearRetainingCapacity();
        _.preedit_bytes.appendSlice(slice_in)?;
        _.preedit_document = null; _.preedit = next;
        return true;
    }
    fn setPreedit(*_, field: Id, utf8: []const u8, cursor_start: u32, cursor_end: u32): bool ! RaiiColError {
        return _.setMarked(field, utf8, cursor_start, cursor_end, 0, 0, 0);
    }

    /// Updates composition only against the same committed revision and grapheme boundaries.
    fn beginPreedit(
        *_,
        field: Id, doc_text: []const u8, doc_rev: u64, sel: DocSelection, utf8: []const u8, cursor_start: u32,
        cursor_end: u32,
    ): bool ! RaiiColError {
        if (field.isNone() || !_.focus.eql(field)) return false;
        const start = sel.start(); const end = sel.end();
        if (start != snapBoundary(doc_text, start, Edge.Before)
            || end != snapBoundary(doc_text, end, Edge.After))
        { return false; }
        return _.setMarked(field, utf8, cursor_start, cursor_end, doc_rev, start as u64, end as u64);
    }
    fn cancelPreedit(*_): bool {
        if (!_.clearPreedit()) return false;
        _.cancel_ime = true;
        return true;
    }

    /// Reconciles an active preedit against an external document edit delta, cancelling on conflict.
    fn reconcilePreedit(*_, field: Id, doc_text: []const u8, doc_rev: u64, delta: EditDelta): bool {
        const mark = _.preedit ?? return false;
        if (!mark.field.eql(field) || delta.rev <= mark.doc_rev) return false;
        if (mark.doc_rev != delta.rev - 1 || delta.rev != doc_rev || mark.start > mark.end) {
            return _.cancelPreedit();
        }
        const doc_len: u64 = doc_text.len as u64;
        if (delta.at > doc_len || delta.inserted_len > doc_len - delta.at
            || delta.deleted_len > std.math.maxInt(u64) - delta.at) { return _.cancelPreedit(); }
            const extent = delta.at + delta.deleted_len;
        const point = mark.start == mark.end;
        const deletes = delta.at < mark.end && extent > mark.start;
        const crosses = point && delta.at <= mark.start && (extent > mark.start || delta.at == mark.start);
        if (deletes || crosses) return _.cancelPreedit();
        const before = delta.at < mark.start || (delta.at == mark.start && delta.deleted_len == 0);
        const old = DocSelection{ anchor: mark.start as usize, caret: mark.end as usize };
        const shifted = if (before) remapDocSelection(old, delta) else old;
        if (snapBoundary(doc_text, shifted.anchor, Edge.Before) != shifted.anchor
            || snapBoundary(doc_text, shifted.caret, Edge.After) != shifted.caret) { return _.cancelPreedit(); }
            let updated = mark;
        updated.doc_rev = delta.rev; updated.start = shifted.anchor as u64; updated.end = shifted.caret as u64;
        _.preedit = updated;
        return false;
    }
    fn preeditText(): []const u8 { return _.preedit_bytes.asSlice(); }

    // ── Popup / Menu Dismissal Stack ───────────────────────────────────────
    fn popupCount(): usize { return _.popup_len; }
    fn topPopup(): PopupLayer? { if (_.popup_len == 0) return null; return _.popups[_.popup_len - 1]; }
    fn hasModalPopup(): bool {
        let i: usize = 0;
        while (i < _.popup_len) : (i += 1) { if (_.popups[i].modal) return true; } return false;
    }

    /// True if `(px, py)` falls inside the topmost popup (or any popup above the topmost modal).
    fn containsPopupPoint(px: f32, py: f32): bool {
        if (_.popup_len == 0) return false;
        let i = _.popup_len;
        while (i > 0) {
            i -= 1;
            if (_.popups[i].containsPoint(px, py)) return true;
            if (_.popups[i].modal) return false;
        }
        return false;
    }

    /// Pushes or updates a transient popup/menu layer, capturing current focus for restoration.
    fn pushPopup(*_, layer: PopupLayer): bool {
        if (layer.id.isNone()) return false;
        const entry = PopupLayer{
            id: layer.id, kind: layer.kind, bounds: layer.bounds, anchor_bounds: layer.anchor_bounds,
            modal: layer.modal, dismiss_on_escape: layer.dismiss_on_escape,
            dismiss_on_outside: layer.dismiss_on_outside,
            restore_focus: if (layer.restore_focus.isNone()) _.focus else layer.restore_focus,
        };
        let i: usize = 0;
        while (i < _.popup_len) : (i += 1) {
            if (_.popups[i].id.eql(entry.id)) { _.popups[i] = entry; return true; } }
                if (_.popup_len >= POPUP_STACK_CAP) return false;
        _.popups[_.popup_len] = entry;
        _.popup_len += 1;
        return true;
    }

    /// Removes and returns the topmost popup, restoring its saved focus if present.
    fn popPopup(*_): PopupLayer? {
        if (_.popup_len == 0) return null;
        _.popup_len -= 1;
        const popped = _.popups[_.popup_len];
        _.popups[_.popup_len] = PopupLayer{};
        if (!popped.restore_focus.isNone()) { * = _.focusTo(popped.restore_focus); } return popped;
    }

    /// Dismisses a specific popup `id` and any nested popups stacked above it.
    fn dismissPopup(*_, id: Id): DismissOutcome {
        let idx: usize = _.popup_len; let i: usize = 0;
        while (i < _.popup_len) : (i += 1) {
            if (_.popups[i].id.eql(id)) { idx = i; break; } } if (idx == _.popup_len) return DismissOutcome{};
        const restore = _.popups[idx].restore_focus;
        const count = _.popup_len - idx; let k = idx;
        while (k < _.popup_len) : (k += 1) { _.popups[k] = PopupLayer{}; } _.popup_len = idx;
        if (!restore.isNone()) * = _.focusTo(restore);
        return DismissOutcome{
            dismissed_count: count, top_dismissed: id, reason: DismissReason.Explicit, consumed_event: true,
        };
    }

    /// Handles an `Escape` key press: dismisses the topmost escape-dismissable popup layer.
    fn dismissOnEscape(*_): DismissOutcome {
        if (_.popup_len == 0) return DismissOutcome{};
        const top = _.popups[_.popup_len - 1];
        if (!top.dismiss_on_escape) {
            return DismissOutcome{ consumed_event: top.modal };
        }
        const popped = _.popPopup() ?? return DismissOutcome{};
        return DismissOutcome{
            dismissed_count: 1, top_dismissed: popped.id, reason: DismissReason.Escape, consumed_event: true,
        };
    }

    /// Handles a pointer press at `(px, py)`: cascades dismissal of light-dismiss popups
    /// whose bounds (and anchor bounds) do not contain `(px, py)`, stopping at any popup that
    /// contains the point or blocks outside dismissal.
    fn dismissOnOutsidePointer(*_, px: f32, py: f32): DismissOutcome {
        if (_.popup_len == 0) return DismissOutcome{};
        let dismissed: usize = 0; let first_id = NO_KEY; let restore_target = NO_KEY; let consumed = false;
        while (_.popup_len > 0) {
            const top = _.popups[_.popup_len - 1];
            if (top.containsPoint(px, py)) break;
            if (!top.dismiss_on_outside) { if (top.modal) consumed = true; break; }
            if (dismissed == 0) first_id = top.id;
            restore_target = top.restore_focus;
            if (top.modal) consumed = true;
            _.popup_len -= 1;
            _.popups[_.popup_len] = PopupLayer{};
            dismissed += 1;
            // Modal layers consume the click that dismisses them without cascading past the modal.
            if (top.modal) break;
        }
        if (dismissed > 0 && !restore_target.isNone()) { * = _.focusTo(restore_target); } return DismissOutcome{
            dismissed_count: dismissed, top_dismissed: first_id,
            reason: if (dismissed > 0) DismissReason.OutsidePointer else DismissReason.None,
            consumed_event: consumed || dismissed > 0,
        };
    }
    fn dismissAllPopups(*_): usize {
        const count = _.popup_len;
        if (count == 0) return 0;
        const restore = _.popups[0].restore_focus;
        let i: usize = 0;
        while (i < count) : (i += 1) { _.popups[i] = PopupLayer{}; } _.popup_len = 0;
        if (!restore.isNone()) * = _.focusTo(restore);
        return count;
    }

    // ── Scroll LRU Table & Two-Axis Rubber-Band Panning ────────────────────
    fn scrollSlot(id: Id): usize {
        if (id.isNone()) return _.scroll.len;
        const s = _.scroll.asSlice(); let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].id.eql(id)) return i; } return s.len;
    }
    fn scrollVictim(t_ns: u64): usize {
        const s = _.scroll.asSlice(); let any_ix: usize = 0; let any_ts: u64 = s[0].touched; let has_idle = false;
        let idle_ix: usize = 0; let idle_ts: u64 = 0; let i: usize = 0;
        while (i < s.len) : (i += 1) {
            const item = s[i];
            if (item.touched < any_ts) { any_ts = item.touched; any_ix = i; }
                if (!item.y.busy(t_ns) && !item.x.busy(t_ns) && !item.stretch.isActive() && !item.stretch_x.isActive()
                && (!has_idle || item.touched < idle_ts)) {
                has_idle = true;
                idle_ts = item.touched;
                idle_ix = i;
            }
        }
        return if (has_idle) idle_ix else any_ix;
    }
    fn scrollOf(id: Id): f32 {
        const i = _.scrollSlot(id);
        return if (i < _.scroll.len) _.scroll.buf[i].y.seg.target else 0.0;
    }
    fn scrollOfX(id: Id): f32 {
        const i = _.scrollSlot(id);
        return if (i < _.scroll.len) _.scroll.buf[i].x.seg.target else 0.0;
    }
    fn scrollAt(id: Id, t_ns: u64): Pose {
        const i = _.scrollSlot(id);
        return if (i < _.scroll.len) _.scroll.buf[i].y.at(t_ns) else Pose{ x: 0.0, v: 0.0 };
    }
    fn scrollAtX(id: Id, t_ns: u64): Pose {
        const i = _.scrollSlot(id);
        return if (i < _.scroll.len) _.scroll.buf[i].x.at(t_ns) else Pose{ x: 0.0, v: 0.0 };
    }
    fn scrollBusy(t_ns: u64): bool {
        const s = _.scroll.asSlice(); let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].isAnyBusy(t_ns)) return true; } return false;
    }
    fn scrollSetAxis(*_, id: Id, sprung: Sprung, horizontal: bool, kind: ScrollKind, t_ns: u64): bool {
        if (id.isNone()) return false;
        const n = _.scroll.len; const i = _.scrollSlot(id);
        const was: f32 = if (i < n) (if (horizontal) _.scroll.buf[i].x.at(t_ns).x else _.scroll.buf[i].y.at(t_ns).x) else 0.0;
        const was_busy: bool = i < n && (if (horizontal) _.scroll.buf[i].x.busy(t_ns) else _.scroll.buf[i].y.busy(t_ns));
        const keep_stretch = if (i < n) _.scroll.buf[i].stretch else StretchPair.idle();
        const keep_stretch_x = if (i < n) _.scroll.buf[i].stretch_x else StretchPair.idle();
        const keep_other = if (i < n) (if (horizontal) _.scroll.buf[i].y else _.scroll.buf[i].x) else Sprung.rest(0.0);
        const keep_list_res = if (i < n) _.scroll.buf[i].list_residual else false;
        const now_x = sprung.at(t_ns).x; const busy = sprung.busy(t_ns);
        const changed = now_x != was || busy || was_busy;
        const other_zero_rest = !keep_other.busy(t_ns) && keep_other.seg.target == 0.0;
        const zero_rest = !busy && sprung.seg.target == 0.0 && other_zero_rest
            && !keep_stretch.isActive() && !keep_stretch_x.isActive();
        if (zero_rest) {
            if (i < n) {
                if (i + 1 < n) _.scroll.buf[i] = _.scroll.buf[n - 1];
                _.scroll.truncate(n - 1);
                if (changed) _.scroll_clock +%= 1;
            }
            return was != 0.0;
        }
        if (changed) _.scroll_clock +%= 1;
        const list_res: bool = if (horizontal) keep_list_res else (kind == ScrollKind.ListResidual && (busy || sprung.seg.target != 0.0));
        const entry = ScrollAt{
            id: id, y: if (horizontal) keep_other else sprung, x: if (horizontal) sprung else keep_other,
            touched: _.scroll_clock, stretch: keep_stretch, stretch_x: keep_stretch_x, list_residual: list_res,
        };
        if (i < n) {
            if (changed) {
                _.scroll.buf[i] = entry;
            } else if (!horizontal) { _.scroll.buf[i].list_residual = list_res; } } else if (n < _.scroll_cap) {
            _.scroll.appendAssumeCapacity(entry);
        } else if (n > 0) {
            const victim = _.scrollVictim(t_ns);
            _.scroll.buf[victim] = entry;
        } else { return false; }
        return now_x != was || busy;
    }
    fn setListScroll(*_, id: Id, y: f32, t_ns: u64): bool {
        if (!isFiniteF32(y)) return false;
        const val: f32 = if (y == 0.0) 0.0 else y;
        if (val != 0.0 && _.scroll_cap == 0 && _.scroll.len == 0) return false;
        * = _.scrollSetAxis(id, Sprung.rest(val), false, ScrollKind.ListResidual, t_ns);
        return _.scrollOf(id) == val;
    }
    fn scrollBy(*_, id: Id, dy: f32, most: f32, t_ns: u64): bool {
        if (!isFiniteF32(dy)) return false;
        const to = clampScroll(_.scrollAt(id, t_ns).x + dy, nonnegF32(most));
        return _.scrollSetAxis(id, Sprung.rest(to), false, ScrollKind.Scroll, t_ns);
    }
    fn scrollByX(*_, id: Id, dx: f32, most: f32, t_ns: u64): bool {
        if (!isFiniteF32(dx)) return false;
        const to = clampScroll(_.scrollAtX(id, t_ns).x + dx, nonnegF32(most));
        return _.scrollSetAxis(id, Sprung.rest(to), true, ScrollKind.Scroll, t_ns);
    }

    /// Trackpad vertical pan with 0.55 rubber band & `@cap/motion` spring snap-back.
    fn pan(*_, id: Id, dy: f32, most: f32, view_h: f32, t_ns: u64, spring_opt: Spring?): bool {
        if (!isFiniteF32(dy)) return false;
        const s = rubberBandPanSprung(_.scrollAt(id, t_ns).x, dy, most, view_h, t_ns, spring_opt);
        return _.scrollSetAxis(id, s, false, ScrollKind.Scroll, t_ns);
    }

    /// Trackpad horizontal pan with 0.55 rubber band & `@cap/motion` spring snap-back.
    fn panX(*_, id: Id, dx: f32, most: f32, view_w: f32, t_ns: u64, spring_opt: Spring?): bool {
        if (!isFiniteF32(dx)) return false;
        const s = rubberBandPanSprung(_.scrollAtX(id, t_ns).x, dx, most, view_w, t_ns, spring_opt);
        return _.scrollSetAxis(id, s, true, ScrollKind.Scroll, t_ns);
    }

    // ── Android-Style Two-Axis Stretch Methods (from overscroll.blood) ─────
    fn stretchPairAxis(id: Id, horizontal: bool): StretchPair {
        if (id.isNone()) return StretchPair.idle();
        const i = _.scrollSlot(id);
        if (i >= _.scroll.len) return StretchPair.idle();
        return if (horizontal) _.scroll.buf[i].stretch_x else _.scroll.buf[i].stretch;
    }
    fn stretchSetAxis(*_, id: Id, stretch: StretchPair, horizontal: bool, t_ns: u64): bool {
        if (id.isNone()) return false;
        const n = _.scroll.len; const i = _.scrollSlot(id);
        const was = if (i < n) (if (horizontal) _.scroll.buf[i].stretch_x else _.scroll.buf[i].stretch) else StretchPair.idle();
        if (stretch.eql(was)) return false;
        if (i < n) {
            const y = _.scroll.buf[i].y; const x = _.scroll.buf[i].x;
            const other = if (horizontal) _.scroll.buf[i].stretch else _.scroll.buf[i].stretch_x;
            if (!stretch.isActive() && !other.isActive()
                && !y.busy(t_ns) && y.seg.target == 0.0
                && !x.busy(t_ns) && x.seg.target == 0.0)
            {
                if (i + 1 < n) _.scroll.buf[i] = _.scroll.buf[n - 1];
                _.scroll.truncate(n - 1);
                _.scroll_clock +%= 1;
                return true;
            }
            _.scroll_clock +%= 1;
            if (horizontal) { _.scroll.buf[i].stretch_x = stretch; } else { _.scroll.buf[i].stretch = stretch; }
            _.scroll.buf[i].touched = _.scroll_clock;
            return true;
        }
        if (!stretch.isActive()) return false;
        _.scroll_clock +%= 1;
        const entry = ScrollAt{
            id: id, y: Sprung.rest(0.0), x: Sprung.rest(0.0), touched: _.scroll_clock,
            stretch: if (horizontal) StretchPair.idle() else stretch,
            stretch_x: if (horizontal) stretch else StretchPair.idle(), list_residual: false,
        };
        if (n < _.scroll_cap) { _.scroll.appendAssumeCapacity(entry); return true; } if (n > 0) {
            const victim = _.scrollVictim(t_ns);
            _.scroll.buf[victim] = entry;
            return true;
        }
        return false;
    }
    fn stretchSpan(id: Id, height: f32): f32 {
        if (!isPosFinite(height)) return height;
        const o = _.stretchOutsetAt(id);
        if (o.top > 0.0 || o.bottom > 0.0) {
            const sum = height + o.top + o.bottom;
            if (isPosFinite(sum)) return sum;
        }
        return height;
    }
    fn stretchCatchAxis(*_, id: Id, span: f32, horizontal: bool, t_ns: u64): bool {
        if (!isPosFinite(span)) return false;
        const p = _.stretchPairAxis(id, horizontal);
        if (!p.isActive()) return false;
        const span_px = span * _.pixel_scale;
        if (!isPosFinite(span_px)) return false;
        const top = if (p.top.isActive()) p.top.pullDistance(0.0, span_px, t_ns).edge else p.top;
        const bottom = if (p.bottom.isActive()) p.bottom.pullDistance(0.0, span_px, t_ns).edge else p.bottom;
        return _.stretchSetAxis(id, StretchPair{ top: top, bottom: bottom }, horizontal, t_ns);
    }
    fn stretchRelaxAxis(
        *_,
        id: Id, delta: f32, span: f32, is_fling: bool, horizontal: bool, t_ns: u64, hold: bool,
    ): StretchRelaxResult {
        if (!isFiniteF32(delta) || delta == 0.0 || !isPosFinite(span)) {
            return StretchRelaxResult{};
        }
        const p = _.stretchPairAxis(id, horizontal);
        if (!p.isActive()) return StretchRelaxResult{};
        const span_px = span * _.pixel_scale;
        if (!isPosFinite(span_px)) return StretchRelaxResult{};
        const mult: f32 = if (is_fling) STRETCH_FLING_DESTRETCH else 1.0;
        const is_top = delta > 0.0;
        const edge = if (is_top) p.top else p.bottom;
        if (!edge.isActive()) return StretchRelaxResult{};
        const mag: f32 = if (is_top) delta else -delta;
        const raw_d = (mag / span) * mult;
        const step_d: f32 = if (raw_d > 1.0) 1.0 else raw_d;
        const pr = edge.pullDistance(-step_d, span_px, t_ns);
        let next_edge = pr.edge;
        if (next_edge.isActive() && (is_fling || (!hold && edge.phase == StretchPhase.Recede))) {
            next_edge = next_edge.releaseEdge(t_ns);
        }
        let consumed: f32 = 0.0;
        if (next_edge.isActive()) {
            consumed = delta;
        } else {
            const used = minF32(mag, maxF32(0.0, (-pr.consumed_delta * span) / mult));
            consumed = if (used == 0.0) 0.0 else if (is_top) used else -used;
        }
        const next_pair = if (is_top) StretchPair{ top: next_edge, bottom: p.bottom }
            else StretchPair{ top: p.top, bottom: next_edge };
        const changed = _.stretchSetAxis(id, next_pair, horizontal, t_ns);
        return StretchRelaxResult{ consumed: consumed, changed: changed };
    }
    fn stretchPullAxis(*_, id: Id, delta: f32, span: f32, horizontal: bool, t_ns: u64): bool {
        if (!isFiniteF32(delta) || delta == 0.0 || !isPosFinite(span)) return false;
        const span_px = span * _.pixel_scale;
        if (!isPosFinite(span_px)) return false;
        const raw_d = absF32(delta) / span;
        const step_d: f32 = if (raw_d > 1.0) 1.0 else raw_d;
        const p = _.stretchPairAxis(id, horizontal);
        if (delta < 0.0) {
            const top = p.top.pullDistance(step_d, span_px, t_ns).edge;
            return _.stretchSetAxis(id, StretchPair{ top: top, bottom: p.bottom }, horizontal, t_ns);
        }
        const bottom = p.bottom.pullDistance(step_d, span_px, t_ns).edge;
        return _.stretchSetAxis(id, StretchPair{ top: p.top, bottom: bottom }, horizontal, t_ns);
    }
    fn stretchAbsorbAxis(*_, id: Id, v_px_s: f32, span: f32, horizontal: bool, t_ns: u64): bool {
        if (!isFiniteF32(v_px_s) || @round(v_px_s) == 0.0 || !isPosFinite(span)) return false;
        const span_px = span * _.pixel_scale;
        if (!isPosFinite(span_px)) return false;
        const p = _.stretchPairAxis(id, horizontal);
        if (v_px_s < 0.0) {
            const top = p.top.absorb(-v_px_s, span_px, t_ns);
            return _.stretchSetAxis(id, StretchPair{ top: top, bottom: p.bottom }, horizontal, t_ns);
        }
        const bottom = p.bottom.absorb(v_px_s, span_px, t_ns);
        return _.stretchSetAxis(id, StretchPair{ top: p.top, bottom: bottom }, horizontal, t_ns);
    }
    fn stretchAbsorbToRelaxAxis(*_, id: Id, v_px_s: f32, span: f32, horizontal: bool, t_ns: u64): bool {
        if (!isFiniteF32(v_px_s) || @round(v_px_s) == 0.0 || !isPosFinite(span)) return false;
        const span_px = span * _.pixel_scale;
        if (!isPosFinite(span_px)) return false;
        const p = _.stretchPairAxis(id, horizontal);
        const is_top = v_px_s > 0.0;
        const edge = if (is_top) p.top else p.bottom;
        if (!edge.isActive()) return false;
        const cur = edge.step(t_ns); const d = cur.activeDistance();
        if (!(d > 0.0 && stretchFlingDistancePx(_.pixel_scale, v_px_s) <= d * span_px)) return false;
        const next_edge = cur.absorb(if (is_top) -v_px_s else v_px_s, span_px, t_ns);
        const next_pair = if (is_top) StretchPair{ top: next_edge, bottom: p.bottom }
            else StretchPair{ top: p.top, bottom: next_edge };
        * = _.stretchSetAxis(id, next_pair, horizontal, t_ns);
        return true;
    }
    fn stretchReleaseAxis(*_, id: Id, horizontal: bool, t_ns: u64): bool {
        const p = _.stretchPairAxis(id, horizontal);
        if (!p.isActive()) return false;
        return _.stretchSetAxis(id, p.releasePair(t_ns), horizontal, t_ns);
    }

    // Vertical stretch public API
    fn stretchAt(id: Id, t_ns: u64): f32 { return _.stretchPairAxis(id, false).intensityAt(t_ns); }
    fn stretchActive(id: Id): bool { return _.stretchPairAxis(id, false).isActive(); }
    fn stretchCatch(*_, id: Id, height: f32, t_ns: u64): bool { return _.stretchCatchAxis(id, _.stretchSpan(id, height), false, t_ns); }
    fn stretchRelax(*_, id: Id, dy: f32, height: f32, is_fling: bool, t_ns: u64, hold: bool): StretchRelaxResult {
        return _.stretchRelaxAxis(id, dy, _.stretchSpan(id, height), is_fling, false, t_ns, hold);
    }
    fn stretchPull(*_, id: Id, dy: f32, height: f32, t_ns: u64): bool { return _.stretchPullAxis(id, dy, _.stretchSpan(id, height), false, t_ns); }
    fn stretchAbsorb(*_, id: Id, vy_px_s: f32, height: f32, t_ns: u64): bool { return _.stretchAbsorbAxis(id, vy_px_s, _.stretchSpan(id, height), false, t_ns); }
    fn stretchAbsorbToRelax(*_, id: Id, vy_px_s: f32, height: f32, t_ns: u64): bool { return _.stretchAbsorbToRelaxAxis(id, vy_px_s, _.stretchSpan(id, height), false, t_ns); }
    fn stretchRelease(*_, id: Id, t_ns: u64): bool { return _.stretchReleaseAxis(id, false, t_ns); }
    fn stretchFinish(*_, id: Id, t_ns: u64): bool { return _.stretchSetAxis(id, StretchPair.idle(), false, t_ns); }

    // Horizontal stretch public API
    fn stretchXAt(id: Id, t_ns: u64): f32 { return _.stretchPairAxis(id, true).intensityAt(t_ns); }
    fn stretchXActive(id: Id): bool { return _.stretchPairAxis(id, true).isActive(); }
    fn stretchXCatch(*_, id: Id, width: f32, t_ns: u64): bool { return _.stretchCatchAxis(id, width, true, t_ns); }
    fn stretchXRelax(*_, id: Id, dx: f32, width: f32, is_fling: bool, t_ns: u64, hold: bool): StretchRelaxResult {
        return _.stretchRelaxAxis(id, dx, width, is_fling, true, t_ns, hold);
    }
    fn stretchXPull(*_, id: Id, dx: f32, width: f32, t_ns: u64): bool { return _.stretchPullAxis(id, dx, width, true, t_ns); }
    fn stretchXAbsorb(*_, id: Id, vx_px_s: f32, width: f32, t_ns: u64): bool { return _.stretchAbsorbAxis(id, vx_px_s, width, true, t_ns); }
    fn stretchXAbsorbToRelax(*_, id: Id, vx_px_s: f32, width: f32, t_ns: u64): bool { return _.stretchAbsorbToRelaxAxis(id, vx_px_s, width, true, t_ns); }
    fn stretchXRelease(*_, id: Id, t_ns: u64): bool { return _.stretchReleaseAxis(id, true, t_ns); }
    fn stretchXFinish(*_, id: Id, t_ns: u64): bool { return _.stretchSetAxis(id, StretchPair.idle(), true, t_ns); }
    fn stretchReleaseAll(*_, t_ns: u64): bool {
        let changed = false; let i: usize = 0;
        while (i < _.scroll.len) : (i += 1) {
            const p = _.scroll.buf[i].stretch; const next = p.releasePair(t_ns);
            if (!next.eql(p)) { _.scroll.buf[i].stretch = next; changed = true; }
            const px = _.scroll.buf[i].stretch_x; const next_x = px.releasePair(t_ns);
            if (!next_x.eql(px)) { _.scroll.buf[i].stretch_x = next_x; changed = true; } }
                if (changed) _.scroll_clock +%= 1;
        return changed;
    }
    fn stretchFinishAll(*_, t_ns: u64): bool {
        let changed = false; let i: usize = 0;
        while (i < _.scroll.len) {
            const has_y = _.scroll.buf[i].stretch.isActive() || _.scroll.buf[i].stretch.isBusy();
            const has_x = _.scroll.buf[i].stretch_x.isActive() || _.scroll.buf[i].stretch_x.isBusy();
            if (has_y || has_x) {
                _.scroll.buf[i].stretch = StretchPair.idle();
                _.scroll.buf[i].stretch_x = StretchPair.idle();
                changed = true;
                if (_.scroll.buf[i].isAxisIdle(t_ns)) {
                    const last = _.scroll.len - 1;
                    if (i < last) _.scroll.buf[i] = _.scroll.buf[last];
                    _.scroll.truncate(last);
                    continue;
                }
            }
            i += 1;
        }
        if (changed) _.scroll_clock +%= 1;
        return changed;
    }
    fn advanceStretches(*_, t_ns: u64): bool {
        let changed = false; let i: usize = 0;
        while (i < _.scroll.len) {
            const p = _.scroll.buf[i].stretch; const px = _.scroll.buf[i].stretch_x;
            const next = if (p.isBusy()) p.step(t_ns) else p;
            const next_x = if (px.isBusy()) px.step(t_ns) else px;
            if (!next.eql(p) || !next_x.eql(px)) {
                _.scroll.buf[i].stretch = next;
                _.scroll.buf[i].stretch_x = next_x;
                changed = true;
                if (_.scroll.buf[i].isAxisIdle(t_ns)) {
                    const last = _.scroll.len - 1;
                    if (i < last) _.scroll.buf[i] = _.scroll.buf[last];
                    _.scroll.truncate(last);
                    continue;
                }
            }
            i += 1;
        }
        if (changed) _.scroll_clock +%= 1;
        return changed;
    }

    // ── Post-Layout Scroll Fitting & Stretch Pruning ───────────────────────
    fn clearIneligibleStretch(*_, s: usize, decl: &Decl, i: usize): bool {
        if (isScrollKind(decl.kind.buf[i])) return false;
        const wants = decl.overscroll(i) == Overscroll.Stretch;
        const is_list = isListKind(decl.kind.buf[i]);
        const drop_y = _.scroll.buf[s].stretch.isActive() && !(wants && is_list);
        const drop_x = _.scroll.buf[s].stretch_x.isActive() && !(wants && (decl.clipsChildren(i) || is_list));
        if (!drop_y && !drop_x) return false;
        if (drop_y) _.scroll.buf[s].stretch = StretchPair.idle();
        if (drop_x) _.scroll.buf[s].stretch_x = StretchPair.idle();
        _.scroll_clock +%= 1;
        _.scroll.buf[s].touched = _.scroll_clock;
        return true;
    }
    fn compactIdleScrolls(*_, t_ns: u64) {
        let s: usize = 0;
        while (s < _.scroll.len) {
            if (_.scroll.buf[s].isAxisIdle(t_ns)) {
                const last = _.scroll.len - 1;
                if (s < last) _.scroll.buf[s] = _.scroll.buf[last];
                _.scroll.truncate(last);
            } else { s += 1; }
        }
    }
    fn pruneStretchesIndexed(*_, decl: &Decl, size: usize): bool {
        const mask = size - 1; let k: usize = 0;
        while (k < size) : (k += 1) { _.scroll_ix.slots.buf[k] = NO_SLOT; } _.scroll_ix.mask = mask;
        let rem: usize = 0; let s: usize = 0;
        while (s < _.scroll.len) : (s += 1) {
            const id = _.scroll.buf[s].id;
            if (id.isNone() || (!_.scroll.buf[s].stretch.isActive() && !_.scroll.buf[s].stretch_x.isActive())) continue;
            let probe: usize = (id.bits as usize) & mask;
            while (true) {
                const at = _.scroll_ix.slots.buf[probe];
                if (at == NO_SLOT || _.scroll.buf[at as usize].id.eql(id)) break;
                probe = (probe + 1) & mask;
            }
            if (_.scroll_ix.slots.buf[probe] == NO_SLOT) { _.scroll_ix.slots.buf[probe] = s as u32; rem += 1; } }
                let cleared = false; let i: usize = 0;
        while (i < decl.len()) : (i += 1) {
            if (rem == 0) break;
            const id = decl.id.buf[i];
            if (id.isNone()) continue;
            let probe: usize = (id.bits as usize) & mask;
            let hit = size;
            while (true) {
                const at = _.scroll_ix.slots.buf[probe];
                if (at == NO_SLOT) break;
                if (at != VISITED_SCROLL_SLOT && _.scroll.buf[at as usize].id.eql(id)) { hit = probe; break; }
                probe = (probe + 1) & mask;
            }
            if (hit < size) {
                const slot_ix: usize = _.scroll_ix.slots.buf[hit] as usize;
                _.scroll_ix.slots.buf[hit] = VISITED_SCROLL_SLOT;
                rem -= 1;
                if (_.clearIneligibleStretch(slot_ix, decl, i)) cleared = true;
            }
        }
        return cleared;
    }
    fn pruneNonScrollStretches(*_, decl: &Decl, t_ns: u64): bool {
        let active: usize = 0; let only: usize = 0; let s: usize = 0;
        while (s < _.scroll.len) : (s += 1) {
            if (!_.scroll.buf[s].id.isNone()
                && (_.scroll.buf[s].stretch.isActive() || _.scroll.buf[s].stretch_x.isActive()))
            { only = s; active += 1; }
        }
        if (active == 0) return false;
        let cleared = false;
        if (active == 1) {
            if (ix := decl.find(_.scroll.buf[only].id)) {
                cleared = _.clearIneligibleStretch(only, decl, ix as usize);
            }
        } else {
            const size = tableSize(active);
            if (size <= _.scroll_ix.slots.len && _.scroll.len < (VISITED_SCROLL_SLOT as usize)) {
                cleared = _.pruneStretchesIndexed(decl, size);
            } else {
                s = 0;
                while (s < _.scroll.len) : (s += 1) {
                    const id = _.scroll.buf[s].id;
                    if (!id.isNone() && (_.scroll.buf[s].stretch.isActive() || _.scroll.buf[s].stretch_x.isActive())) {
                        if (ix := decl.find(id)) {
                            if (_.clearIneligibleStretch(s, decl, ix as usize)) cleared = true;
                        }
                    }
                }
            }
        }
        if (cleared) _.compactIdleScrolls(t_ns);
        return cleared;
    }
    fn clearScrollY(*_, s: usize, t_ns: u64): bool {
        const y = _.scroll.buf[s].y;
        const moved = y.seg.target != 0.0 || y.busy(t_ns) || y.at(t_ns).x != 0.0;
        _.scroll.buf[s].y = Sprung.rest(0.0);
        _.scroll.buf[s].list_residual = false;
        if (moved) { _.scroll_clock +%= 1; _.scroll.buf[s].touched = _.scroll_clock; } return moved;
    }
    fn clearListScrolls(*_, decl: &Decl, t_ns: u64): bool {
        if (_.scroll.len == 0) return false;
        let changed = false; let touched = false; let s: usize = 0;
        while (s < _.scroll.len) : (s += 1) {
            if (_.scroll.buf[s].list_residual) { touched = true; if (_.clearScrollY(s, t_ns)) changed = true; } }
                if (decl.lists.len > 0) {
            let i: usize = 0;
            while (i < decl.len()) : (i += 1) {
                if (!isListKind(decl.kind.buf[i])) continue;
                const slot = _.scrollSlot(decl.id.buf[i]);
                if (slot < _.scroll.len && _.clearScrollY(slot, t_ns)) { touched = true; changed = true; } } }
                    if (touched) _.compactIdleScrolls(t_ns);
        return changed;
    }

    /// After a layout, clamps every `NodeKind.Scroll` resting target to `0..=most` and releases
    /// or finishes ineligible stretches.
    fn fitScrolls(*_, decl: &Decl, laid: &Laid, t_ns: u64): bool {
        if (_.scroll.len == 0) return false;
        let changed = _.pruneNonScrollStretches(decl, t_ns);
        if (_.scroll.len == 0) return changed;
        let i: usize = 0;
        while (i < decl.len()) : (i += 1) {
            if (!isScrollKind(decl.kind.buf[i])) continue;
            const id = decl.id.buf[i]; const slot = _.scrollSlot(id);
            if (slot == _.scroll.len) continue;
            const height = scrollViewportH(decl, i, laid.target.buf[i]);
            const extent = contentHLaid(decl, i, laid.target.asSlice());
            const most: f32 = if (height > 0.0) nonnegF32(extent - height) else 0.0;
            const ov = decl.overscroll(i);
            const target = _.scroll.buf[slot].y.seg.target;
            if (_.scroll.buf[slot].list_residual || !(target >= 0.0)) {
                const y = _.scroll.buf[slot].y;
                const was_active = y.seg.target != 0.0 || y.busy(t_ns) || y.at(t_ns).x != 0.0;
                * = _.scrollSetAxis(id, Sprung.rest(0.0), false, ScrollKind.Scroll, t_ns);
                if (was_active) changed = true;
            } else if (height > 0.0 && target > most) {
                * = _.scrollSetAxis(id, Sprung.rest(most), false, ScrollKind.Scroll, t_ns);
                changed = true;
            }
            if (ov == Overscroll.None) { if (_.stretchXFinish(id, t_ns)) changed = true; }
            if (ov == Overscroll.None || (height > 0.0 && !(most > 0.0))) {
                if (_.stretchFinish(id, t_ns)) changed = true;
            } else if (height > 0.0) {
                const cur = _.scrollSlot(id);
                if (cur < _.scroll.len && _.scroll.buf[cur].stretch.bottom.isActive()
                    && _.scroll.buf[cur].y.seg.target + 0.5 < most) {
                    const p = _.scroll.buf[cur].stretch;
                    const next = StretchPair{ top: p.top, bottom: p.bottom.releaseEdge(t_ns) };
                    if (!next.eql(p)) {
                        _.scroll.buf[cur].stretch = next;
                        _.scroll_clock +%= 1;
                        changed = true;
                    }
                }
            }
        }
        return changed;
    }

    // ── Per-Node Non-Uniform Presentation Scale (`scale_xy`) ───────────────
    fn scaleXyAt(id: Id): EphemeraScaleXy? {
        if (_.scale_xy_len == 0 || id.isNone()) return null;
        const n: usize = if (_.scale_xy_len < SCALE_XY_CAP) _.scale_xy_len else SCALE_XY_CAP;
        let i: usize = 0;
        while (i < n) : (i += 1) { if (_.scale_xy[i].id.eql(id)) return _.scale_xy[i]; } return null;
    }
    fn clearScaleXy(*_, id: Id): bool {
        if (_.scale_xy_len == 0 || id.isNone()) return false;
        const n: usize = if (_.scale_xy_len < SCALE_XY_CAP) _.scale_xy_len else SCALE_XY_CAP;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (_.scale_xy[i].id.eql(id)) {
                const last = n - 1;
                if (i != last) _.scale_xy[i] = _.scale_xy[last];
                _.scale_xy[last] = EphemeraScaleXy{};
                _.scale_xy_len = last;
                _.scroll_clock +%= 1;
                return true;
            }
        }
        return false;
    }
    fn clearAllScaleXy(*_): bool {
        if (_.scale_xy_len == 0) return false;
        _.scale_xy_len = 0;
        _.scroll_clock +%= 1;
        return true;
    }
    fn setScaleXy(
        *_,
        id: Id, sx: f32, sy: f32, anchor_x: f32, anchor_y: f32, child_sx: f32, child_sy: f32, child_anchor_x: f32,
        child_anchor_y: f32,
    ): bool {
        if (id.isNone()) return false;
        const fx = sanitizeScaleFactor(sx); const fy = sanitizeScaleFactor(sy);
        const cx = sanitizeScaleFactor(child_sx); const cy = sanitizeScaleFactor(child_sy);
        if (fx == 1.0 && fy == 1.0 && cx == 1.0 && cy == 1.0) { return _.clearScaleXy(id); }
        const next = EphemeraScaleXy{
            id: id, sx: fx, sy: fy, anchor_x: sanitizeScaleAnchor(anchor_x, 0.5),
            anchor_y: sanitizeScaleAnchor(anchor_y, 0.5), child_sx: cx, child_sy: cy,
            child_anchor_x: sanitizeScaleAnchor(child_anchor_x, 0.5),
            child_anchor_y: sanitizeScaleAnchor(child_anchor_y, 0.0),
        };
        const n: usize = if (_.scale_xy_len < SCALE_XY_CAP) _.scale_xy_len else SCALE_XY_CAP;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (_.scale_xy[i].id.eql(id)) {
                if (_.scale_xy[i].eql(next)) return false;
                _.scale_xy[i] = next;
                _.scroll_clock +%= 1;
                return true;
            }
        }
        if (n >= SCALE_XY_CAP) return false;
        _.scale_xy[n] = next;
        _.scale_xy_len = n + 1;
        _.scroll_clock +%= 1;
        return true;
    }

    // ── Per-Node Vertical Stretch Anchor Outset (`stretch_outset`) ─────────
    fn stretchOutsetAt(id: Id): StretchOutsetPair {
        if (_.stretch_outset_len == 0 || id.isNone()) return StretchOutsetPair{};
        const n: usize = if (_.stretch_outset_len < STRETCH_OUTSET_CAP) _.stretch_outset_len else STRETCH_OUTSET_CAP;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (_.stretch_outset[i].id.eql(id)) {
                return StretchOutsetPair{ top: _.stretch_outset[i].top, bottom: _.stretch_outset[i].bottom };
            }
        }
        return StretchOutsetPair{};
    }
    fn clearStretchOutset(*_, id: Id): bool {
        if (_.stretch_outset_len == 0 || id.isNone()) return false;
        const n: usize = if (_.stretch_outset_len < STRETCH_OUTSET_CAP) _.stretch_outset_len else STRETCH_OUTSET_CAP;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (_.stretch_outset[i].id.eql(id)) {
                const last = n - 1; let k = i;
                while (k < last) : (k += 1) { _.stretch_outset[k] = _.stretch_outset[k + 1]; }
                _.stretch_outset[last] = StretchOutset{};
                _.stretch_outset_len = last;
                _.scroll_clock +%= 1;
                return true;
            }
        }
        return false;
    }
    fn clearAllStretchOutset(*_): bool {
        if (_.stretch_outset_len == 0) return false;
        _.stretch_outset_len = 0;
        _.scroll_clock +%= 1;
        return true;
    }
    fn setStretchOutset(*_, id: Id, top: f32, bottom: f32): bool {
        if (id.isNone()) return false;
        const t = sanitizeStretchOutset(top); const b = sanitizeStretchOutset(bottom);
        if (t == 0.0 && b == 0.0) return _.clearStretchOutset(id);
        const next = StretchOutset{ id: id, top: t, bottom: b };
        const n: usize = if (_.stretch_outset_len < STRETCH_OUTSET_CAP) _.stretch_outset_len else STRETCH_OUTSET_CAP;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (_.stretch_outset[i].id.eql(id)) {
                const changed = !_.stretch_outset[i].eql(next);
                const last = n - 1; let k = i;
                while (k < last) : (k += 1) { _.stretch_outset[k] = _.stretch_outset[k + 1]; }
                _.stretch_outset[last] = next;
                if (changed) _.scroll_clock +%= 1;
                return changed;
            }
        }
        if (n >= STRETCH_OUTSET_CAP) {
            let victim: usize = 0; let vi: usize = 0;
            while (vi < n) : (vi += 1) {
                if (!_.stretchActive(_.stretch_outset[vi].id)) { victim = vi; break; } }
                    const last = n - 1; let k = victim;
            while (k < last) : (k += 1) { _.stretch_outset[k] = _.stretch_outset[k + 1]; }
            _.stretch_outset[last] = next;
        } else { _.stretch_outset[n] = next; _.stretch_outset_len = n + 1; }
        _.scroll_clock +%= 1;
        return true;
    }
    fn deinit(*_) { _.~init(); }
    ~init() { _.input_ancestors.~init(); _.preedit_bytes.~init(); _.scroll.~init(); _.scroll_ix.~init(); }
}

fn sanitizeScaleFactor(v: f32): f32 { if (!isFiniteF32(v)) return 1.0; return if (v < 0.0) 0.0 else v; }
fn sanitizeScaleAnchor(v: f32, fallback: f32): f32 { return if (isFiniteF32(v)) v else fallback; }
fn sanitizeStretchOutset(v: f32): f32 { return if (!isFiniteF32(v) || v <= 0.0) 0.0 else v; }

// ============================================================================
// Focus Clearing & Occlusion Release Helpers (from authority.blood)
// ============================================================================

/// Clears focus, caret, selection, and focus owner on `eph`.
pub fn clearFocusState(eph: *Ephemera) {
    * = eph.focusTo(NO_KEY);
    eph.caret = null; eph.selection = null; eph.focus_owner = null;
}

/// Clears focus, caret, selection, and focus owner when `eph.focus` is fully covered
/// by an active modal backdrop in the committed, matching `(d, s)` pair.
pub fn releaseOccludedFocus(d: &Decl, s: &Shown, eph: *Ephemera): bool {
    const id = eph.focus;
    if (id.isNone() || !focusOccluded(d, s, id)) return false;
    clearFocusState(eph);
    return true;
}
