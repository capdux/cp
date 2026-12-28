// Origin: Ported from _ref/blood/pkg/ui/android/access.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// TalkBack accessibility projection (`readerEnabledScene`, `projectReaderScene`, `scrollPageScene`,
// `visibleScene`, `ReaderAction`, `EV_ACCESS`, `EV_ACCESS_ACTION`). Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { isValidUtf8 } from "cap:unicode";
import { HostEvent, Id, NO_KEY, Rect, clipTo, isFiniteF32, nonnegF32 } from "../gpu/abi.cp";
import { FrameKind } from "../slab/slab.cp";
import {
    A11yEphemera, A11yNode, MARK_CLICK_LABEL, MARK_FOCUS_REQ, MARK_LIVE_POLITE, MARK_LOCALE,
    MARK_PANE_TITLE, MARK_RANGE, MARK_RANGE_ADJ, MARK_SLIDER, MARK_TRAVERSAL, Role,
} from "../a11y.cp";
import { activeModalRange } from "../routing/projectionHit.cp";
import { a11yEventId } from "../window/coreEvents.cp";
import { Scene, syncDeclToA11y, syncShownToA11y } from "../runtime/stepCore.cp";
import { EV_ACCESS, EV_ACCESS_ACTION, f32ToBits, pushU32Le, pushU64Le } from "./view.cp";

export { EV_ACCESS, EV_ACCESS_ACTION };

pub const LONG_CLICK: u32 = 4;
pub const SCROLL_FORWARD: u32 = 5;
pub const SCROLL_BACKWARD: u32 = 6;
pub const SET_TEXT: u32 = 7;
pub const CUSTOM: u32 = 8;
pub const SET_PROGRESS: u32 = 9;
pub const EXPAND: u32 = 10;
pub const COLLAPSE: u32 = 11;
pub const DISMISS: u32 = 12;
pub const TAG_CLICK_LABEL: u32 = 10;
pub const TAG_RANGE: u32 = 11;
pub const TAG_TRAVERSAL: u32 = 12;
pub const TAG_FOCUS_REQ: u32 = 13;
pub const TAG_PANE_TITLE: u32 = 14;
pub const TAG_LOCALE: u32 = 15;
pub const TAG_EXPAND: u32 = 16;
pub const TAG_COLLAPSE: u32 = 17;
pub const TAG_DISMISS: u32 = 18;
pub const FLAG_LIVE_POLITE: u32 = 256;

/// Action slot for a `ReaderAction` entry projected to Android accessibility.
pub enum ReaderActionKind: u8 {
    Custom = 0, LongClick = 1, Expand = 2, Collapse = 3, Dismiss = 4,
    fn wireTag(): u32 {
        switch (_) {
            .Custom => return CUSTOM, .LongClick => return LONG_CLICK,
            .Expand => return TAG_EXPAND, .Collapse => return TAG_COLLAPSE, .Dismiss => return TAG_DISMISS,
        }
    }
}

/// Optional app action projected to Android TalkBack.
pub struct ReaderAction {
    id: Id = NO_KEY, label: []const u8 = "", kind: ReaderActionKind = ReaderActionKind.Custom,
    static fn custom(id: Id, label: []const u8): ReaderAction { return ReaderAction{ id: id, label: label, kind: ReaderActionKind.Custom }; }
    static fn longClick(id: Id, label: []const u8): ReaderAction { return ReaderAction{ id: id, label: label, kind: ReaderActionKind.LongClick }; }
    static fn expand(id: Id, label: []const u8): ReaderAction { return ReaderAction{ id: id, label: label, kind: ReaderActionKind.Expand }; }
    static fn collapse(id: Id, label: []const u8): ReaderAction { return ReaderAction{ id: id, label: label, kind: ReaderActionKind.Collapse }; }
    static fn dismiss(id: Id, label: []const u8): ReaderAction { return ReaderAction{ id: id, label: label, kind: ReaderActionKind.Dismiss }; }
}

pub struct AccessActionEvent { target: Id = NO_KEY, opcode: u32 = 0, payload: []const u8 = "", progress: f32? = null }

pub fn decodeAccessAction(ev: HostEvent, payload: []const u8): AccessActionEvent? {
    if (ev.kind != EV_ACCESS_ACTION) return null;
    const target = a11yEventId(ev);
    if (target.isNone()) return null;
    const op = ev.mods;
    if (op == SET_TEXT || op == LONG_CLICK || op == CUSTOM || op == EXPAND || op == COLLAPSE || op == DISMISS) {
        return if (isValidUtf8(payload)) AccessActionEvent{ target: target, opcode: op, payload: payload } else null;
    }
    if (op == SET_PROGRESS) {
        if (payload.len == 0 || !isValidUtf8(payload)) return null;
        const parsed = std.fmt.parseFloat(f32, payload) catch return null;
        return if (isFiniteF32(parsed)) AccessActionEvent{ target: target, opcode: op, payload: payload, progress: parsed } else null;
    }
    return if (op == SCROLL_FORWARD || op == SCROLL_BACKWARD) AccessActionEvent{ target: target, opcode: op } else null;
}

/// Scroll the requested viewport on `SCROLL_FORWARD`/`SCROLL_BACKWARD` unless `reader_hidden`.
pub fn scrollPageScene(comptime Msg: type, w: *Scene<Msg>, ev: HostEvent): bool {
    if (ev.kind != EV_ACCESS_ACTION || (ev.mods != SCROLL_FORWARD && ev.mods != SCROLL_BACKWARD)) return false;
    const id = a11yEventId(ev);
    const range = w.routing.scrollRangeOf(&w.latch, &w.authority, id) ?? return false;
    if (range.reader_hidden) return false;
    const dy: f32 = if (ev.mods == SCROLL_FORWARD) range.height else -range.height;
    if (!w.eph.scrollBy(id, dy, range.most, ev.t_ns)) return false;
    w.scroll_moved = true;
    w.pending = FrameKind.join(w.pending, FrameKind.Paint);
    return true;
}

/// Handles `EV_ACCESS` enable/defer/resume transitions for `CapView` TalkBack projection.
pub fn readerEnabledScene(comptime Msg: type, w: *Scene<Msg>, platform_semantics: *bool, ev: HostEvent): bool ! RaiiColError {
    const on = ev.a != 0;
    const deferred = !on || ev.b != 0;
    platform_semantics.* = false;
    const was_deferred = w.a11y.swapDeferSync(deferred);
    if (on && !deferred) {
        const live: usize = w.slab.shown.exiting_from as usize;
        let synced = false;
        if (was_deferred && w.slab.decl.len() == live && live <= w.slab.shown.liveRowLen()) {
            syncDeclToA11y(&w.slab.decl, &w.live_meta, *w.a11y_decl)?;
            syncShownToA11y(&w.slab.shown, w.slab.viewport_w, w.slab.viewport_h, *w.a11y_shown)?;
            w.a11y.begin();
            w.a11y.sync(&w.a11y_decl, &w.a11y_shown, A11yEphemera{ focus: w.eph.focus, voice: w.eph.voice, scroll_clock: w.eph.scroll_clock }, true)?;
            synced = true;
        }
        if (ev.mods == 0 || (was_deferred && !synced)) w.invalidate();
    }
    return on;
}

/// Projects visible semantic nodes into clipped presentation coordinates.
pub fn visibleScene(comptime Msg: type, w: &Scene<Msg>, out_nodes: *ManagedVec<A11yNode>): void ! RaiiColError {
    out_nodes.clearRetainingCapacity();
    const d_len = w.slab.decl.len(); const s_len = w.slab.shown.liveRowLen();
    const n: usize = if (d_len < s_len) d_len else s_len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const id = w.slab.shown.id.buf[i];
        if (!id.eql(w.slab.decl.id.buf[i])) continue;
        const alpha = w.slab.shown.alpha.buf[i];
        if (!isFiniteF32(alpha) || !(alpha > 0.0)) continue;
        const sem = w.a11y.node(id) ?? continue;
        if (sem.label_len == 0) continue;
        const r = clipTo(w.slab.shown.clip.buf[i], w.slab.shown.presented.buf[i]);
        if (r.w > 0.0 && r.h > 0.0) {
            let wire = sem.toAbi(sem.label_at, sem.value_at);
            wire.x = r.x; wire.y = r.y; wire.w = r.w; wire.h = r.h;
            out_nodes.push(wire)?;
        }
    }
}

struct TravEntry { end_node: usize = 0, trav: u32 = 0 }
struct FocusReqEntry { end_node: usize = 0, seq: u64 = 0 }

fn pushSpan(bytes: *OwnedBytes, src: []const u8, at: u32, len: u32): void ! RaiiColError {
    const start: usize = at as usize; const n: usize = len as usize;
    if (n == 0 || start > src.len || n > src.len - start) { pushU32Le(bytes, 0)?; return; }
    pushU32Le(bytes, len)?; bytes.appendSlice(src[start .. start + n])?;
}
fn pushTaggedSpan(bytes: *OwnedBytes, tag: u32, src: []const u8, at: u32, len: u32): void ! RaiiColError {
    if (len == 0) return;
    const start: usize = at as usize; const n: usize = len as usize;
    if (start > src.len || n > src.len - start) return;
    pushU32Le(bytes, tag)?; pushSpan(bytes, src, at, len)?;
}
fn declNodeRect(comptime Msg: type, w: &Scene<Msg>, i: usize): Rect {
    const raw = w.slab.shown.presented.buf[i];
    const is_text = switch (w.slab.decl.kind.buf[i]) { .Text => true, else => false };
    if (!is_text || !isFiniteF32(raw.w) || !isFiniteF32(raw.h)) return raw;
    const pad = w.slab.shown.style.buf[i].pad;
    const l = nonnegF32(pad.left); const t = nonnegF32(pad.top);
    const r = nonnegF32(pad.right); const b = nonnegF32(pad.bottom);
    return Rect.init(raw.x + l, raw.y + t, nonnegF32(raw.w - l - r), nonnegF32(raw.h - t - b));
}

/// Encodes the live semantic tree into the binary TalkBack wire stream read by `CapAccessibility.java`.
pub fn projectReaderScene(
    comptime Msg: type, alloc: std.mem.Allocator, w: &Scene<Msg>, actions: []const ReaderAction,
): OwnedBytes ! RaiiColError {
    const modal = activeModalRange(&w.slab.decl, &w.slab.shown);
    let bytes = OwnedBytes.init(alloc);
    let resolved = ManagedVec<u64>.init(alloc);
    let trav = ManagedVec<TravEntry>.init(alloc);
    let reqs = ManagedVec<FocusReqEntry>.init(alloc);
    let ok = false;
    defer { resolved.~init(); trav.~init(); reqs.~init(); if (!ok) bytes.~init(); }
    pushU64Le(*bytes, w.focused().bits)?; pushU32Le(*bytes, modal.depth)?;
    const a11y_n = w.a11yCount();
    if (a11y_n > 0) {
        resolved.reserve(a11y_n)?;
        let ri: usize = 0; while (ri < a11y_n) : (ri += 1) { resolved.appendAssumeCapacity(NO_KEY.bits); }
    }
    let m: usize = 0; let live_until: usize = 0;
    const a11y_marks = w.a11y_decl.marks.asSlice(); const has_a11y_marks = a11y_marks.len > 0;
    const decl_marks = w.slab.decl.marks.asSlice();
    const mark_src = if (has_a11y_marks) w.a11y_decl.bytes.asSlice() else w.slab.decl.bytes.asSlice();
    const names = w.a11y.curr.nameBytes();
    let i: usize = modal.start;
    while (i < modal.end) : (i += 1) {
        while (trav.len > 0 && trav.buf[trav.len - 1].end_node <= i) { trav.truncate(trav.len - 1); }
        while (reqs.len > 0 && reqs.buf[reqs.len - 1].end_node <= i) { reqs.truncate(reqs.len - 1); }
        const id = w.slab.shown.id.buf[i];
        if (!id.eql(w.slab.decl.id.buf[i])) continue;
        let live_polite = false;
        let click_at: u32 = 0; let click_len: u32 = 0; let pane_at: u32 = 0; let pane_len: u32 = 0;
        let locale_at: u32 = 0; let locale_len: u32 = 0;
        let range_kind: u32 = 0; let range_cur: u32 = 0; let range_min: u32 = 0; let range_max: u32 = 0;
        let has_trav = false; let own_trav: u32 = 0; let own_req: u64 = 0;
        if (has_a11y_marks) {
            while (m < a11y_marks.len && (a11y_marks[m].node as usize) < i) : (m += 1) {}
            while (m < a11y_marks.len && (a11y_marks[m].node as usize) == i) : (m += 1) {
                const mk = a11y_marks[m];
                if (mk.extra == MARK_LIVE_POLITE) { live_polite = true; }
                else if (mk.extra == MARK_CLICK_LABEL && mk.value_len > 0) { click_at = mk.value_at; click_len = mk.value_len; }
                else if (mk.extra == MARK_RANGE || mk.extra == MARK_RANGE_ADJ || mk.extra == MARK_SLIDER) {
                    range_kind = ((mk.extra - MARK_RANGE) as u32) + 1; range_cur = mk.aux0; range_min = mk.aux1; range_max = mk.aux2;
                } else if (mk.extra == MARK_TRAVERSAL) { has_trav = true; own_trav = mk.aux0; }
                else if (mk.extra == MARK_FOCUS_REQ) { const seq: u64 = (mk.aux0 as u64) | ((mk.aux1 as u64) << 32); if (seq != 0) own_req = seq; }
                else if (mk.extra == MARK_PANE_TITLE && mk.value_len > 0) { pane_at = mk.value_at; pane_len = mk.value_len; }
                else if (mk.extra == MARK_LOCALE && mk.value_len > 0) { locale_at = mk.value_at; locale_len = mk.value_len; }
            }
        } else {
            while (m < decl_marks.len && (decl_marks[m].node as usize) < i) : (m += 1) {}
            while (m < decl_marks.len && (decl_marks[m].node as usize) == i) : (m += 1) {
                const mk = decl_marks[m];
                if (mk.extra == MARK_LIVE_POLITE) live_polite = true
                else if (mk.extra == MARK_CLICK_LABEL && mk.value_len > 0) { click_at = mk.value_at; click_len = mk.value_len; }
                else if (mk.extra == MARK_PANE_TITLE && mk.value_len > 0) { pane_at = mk.value_at; pane_len = mk.value_len; }
                else if (mk.extra == MARK_LOCALE && mk.value_len > 0) { locale_at = mk.value_at; locale_len = mk.value_len; }
            }
        }
        const sub_end: usize = w.slab.decl.end_idx.buf[i] as usize;
        if (has_trav && sub_end > i + 1) trav.push(TravEntry{ end_node: sub_end, trav: own_trav })?;
        if (own_req != 0) reqs.push(FocusReqEntry{ end_node: sub_end, seq: own_req })?;
        const eff_trav: u32 = if (has_trav) own_trav else if (trav.len > 0) trav.buf[trav.len - 1].trav else 0;
        const prev_live_until = live_until;
        const eff_live = live_polite || i < prev_live_until;
        if (live_polite && sub_end > live_until) live_until = sub_end;
        const sem_index = w.a11y.curr.find(id) ?? continue;
        const sem = w.a11y.node(id) ?? continue;
        let parent_bits: u64 = NO_KEY.bits;
        if (!sem.parent.isNone()) {
            if (p_ix := w.a11y.curr.find(sem.parent)) { if (p_ix < resolved.len) parent_bits = resolved.buf[p_ix]; }
        }
        if (sem_index < resolved.len) resolved.buf[sem_index] = parent_bits;
        const alpha = w.slab.shown.alpha.buf[i];
        if (!isFiniteF32(alpha) || !(alpha > 0.0)) { live_until = prev_live_until; continue; }
        const r = clipTo(w.slab.shown.clip.buf[i], declNodeRect(Msg, w, i));
        if (r.w <= 0.0 || r.h <= 0.0) continue;
        if (sem.label_len == 0 && range_kind == 0 && pane_len == 0 && click_len == 0
            && !(eff_live && sem.value_len > 0) && sem.role != Role.ScrollView && sem.role != Role.List && sem.role != Role.TextField) continue;
        live_until = prev_live_until;
        if (sem_index < resolved.len) resolved.buf[sem_index] = id.bits;
        pushU64Le(*bytes, id.bits)?; pushU32Le(*bytes, sem.role.raw() as u32)?;
        pushU32Le(*bytes, (sem.flags as u32) | (if (eff_live) FLAG_LIVE_POLITE else 0))?;
        pushU64Le(*bytes, parent_bits)?;
        if (sem.role == Role.ScrollView || sem.role == Role.List) {
            let most: f32 = 0.0;
            const scrolls = w.routing.displayed.scrolls.asSlice();
            let si: usize = 0; while (si < scrolls.len) : (si += 1) { if (scrolls[si].key == id.bits) { most = scrolls[si].most; break; } }
            const scroll_y: f32 = if (sem.role == Role.List) 0.0 else w.scrollOf(id);
            pushU32Le(*bytes, f32ToBits(scroll_y))?; pushU32Le(*bytes, f32ToBits(most))?;
        }
        pushU32Le(*bytes, f32ToBits(r.x))?; pushU32Le(*bytes, f32ToBits(r.y))?;
        pushU32Le(*bytes, f32ToBits(r.w))?; pushU32Le(*bytes, f32ToBits(r.h))?;
        pushSpan(*bytes, names, sem.label_at, sem.label_len)?;
        pushSpan(*bytes, names, sem.value_at, sem.value_len)?;
        let ai: usize = 0;
        while (ai < actions.len) : (ai += 1) {
            const act = actions[ai];
            if (!act.id.eql(id) || act.label.len == 0) continue;
            pushU32Le(*bytes, act.kind.wireTag())?; pushU32Le(*bytes, act.label.len as u32)?; bytes.appendSlice(act.label)?;
        }
        pushTaggedSpan(*bytes, TAG_CLICK_LABEL, mark_src, click_at, click_len)?;
        if (range_kind > 0) {
            pushU32Le(*bytes, TAG_RANGE)?; pushU32Le(*bytes, range_kind - 1)?;
            pushU32Le(*bytes, range_cur)?; pushU32Le(*bytes, range_min)?; pushU32Le(*bytes, range_max)?;
        }
        if (eff_trav != 0) { pushU32Le(*bytes, TAG_TRAVERSAL)?; pushU32Le(*bytes, eff_trav)?; }
        const pane_only = pane_len > 0 && sem.label_len == 0;
        if (!pane_only && reqs.len > 0) { pushU32Le(*bytes, TAG_FOCUS_REQ)?; pushU64Le(*bytes, reqs.buf[reqs.len - 1].seq)?; reqs.clearRetainingCapacity(); }
        pushTaggedSpan(*bytes, TAG_PANE_TITLE, mark_src, pane_at, pane_len)?;
        pushTaggedSpan(*bytes, TAG_LOCALE, mark_src, locale_at, locale_len)?;
        pushU32Le(*bytes, 0)?;
    }
    ok = true;
    return bytes;
}
