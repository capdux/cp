// Origin: Ported from _ref/blood/pkg/ui/a11y.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Accessibility semantic tree engine (`Access`): preorder visibility & backdrop occlusion walk,
// list-row/sticky-header seating, linear-time derived accessible naming, incremental tree diff,
// C ABI update/coalesced packing (macOS AX / Win UIA / Linux AT-SPI), hit testing, keyboard
// focus navigation, and live-region announcement emission. Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    Id, NO_KEY, NO_NODE, Rect, clipTo, emptyClip, finiteRect, isFiniteF32, isNoClip,
} from "./gpu/abi.cp";
import {
    A11Y_DERIVED_LABEL_MAX_BYTES, A11Y_ORIGIN_CAP, A11Y_STACK_PROBE_MIN, A11yClipEdges,
    A11yClipStack, A11yDeclInput, A11yEphemera, A11yListMeta, A11yMark, A11yNode, A11yOriginFrame,
    A11yOriginStack, A11yOwnerFrame, A11yPendingName, A11yShownInput, A11yStackFrame,
    A11yVisibleText, CHECKED, DISABLED, EXPANDED, FNV_BASIS, FNV_PRIME, LIVE_ASSERTIVE_FLAG,
    LIVE_POLITE_FLAG, LiveAnnouncement, LiveAnnouncer, LivePoliteness, MARK_IMAGE, MARK_LABEL,
    MARK_LIVE_ASSERTIVE, MARK_LIVE_POLITE, MARK_RADIO, MARK_RANGE, MARK_RANGE_ADJ, MARK_SLIDER,
    NodeVis, OverlayBackdrop, PackedSpan, READ_ONLY, Role, RowSeat, SELECTABLE, SELECTED, Seat,
    Sem, SemTree, TreeUpdate, a11yClipsChildren, a11yEmittedAncestorOverflow, a11yInnerClipRect,
    a11yNodeArea, a11yViewportOpen, clampU32, isButtonNodeKind, isContainerKind,
    isScrollOrListKind, isStackNodeKind, isTextNodeKind, packSlice, roleOf, sameSem, textHash,
    utf8Floor,
} from "./a11y.cp";

export {
    Role, A11yNode, Sem, SemTree, TreeUpdate, LivePoliteness, LiveAnnouncement, LiveAnnouncer,
    Seat, RowSeat, OverlayBackdrop, A11yListMeta, A11yMark, A11yDeclInput, A11yShownInput, A11yEphemera,
    CHECKED, EXPANDED, SELECTED, DISABLED, SELECTABLE, READ_ONLY,
    LIVE_POLITE_FLAG, LIVE_ASSERTIVE_FLAG,
    MARK_RADIO, MARK_IMAGE, MARK_LIVE_POLITE, MARK_LIVE_ASSERTIVE, MARK_RANGE, MARK_RANGE_ADJ,
    MARK_SLIDER, MARK_LABEL,
};

// --- Platform Bridge Descriptors (macOS AX / Win UIA / Linux AT-SPI) ---

pub enum PlatformBridgeKind: u8 { MacOsAx = 0, WinUia = 1, LinuxAtSpi = 2 }

pub struct PlatformNodeDesc {
    id: Id = NO_KEY, parent: Id = NO_KEY, platform: PlatformBridgeKind = PlatformBridgeKind.MacOsAx,
    role: Role = Role.Group, role_name: string = "", uia_control_type: u32 = 0,
    bounds_window: Rect = Rect{}, flags: u8 = 0, pos_in_set: u32 = 0, set_size: u32 = 0, focusable: bool = false,
}

// --- Modal Backdrop Occlusion & Preorder Visibility Walker (`VisWalk`) ---

fn modalBackdropCover(decl: &A11yDeclInput, shown: &A11yShownInput, k: usize): Rect? {
    if (!decl.isModalBackdrop(k) || k >= shown.liveRowLen()) return null;
    if (!shown.id.buf[k].eql(decl.id.buf[k])) return null;
    const al = shown.alpha.buf[k];
    if (!isFiniteF32(al) || !(al > 0.0) || !shown.style.buf[k].overlay) return null;
    const r = shown.presented.buf[k];
    const cl = shown.clip.buf[k];
    const cover = if (isNoClip(cl)) r else clipTo(cl, r);
    return if (finiteRect(cover) && cover.w > 0.0 && cover.h > 0.0) cover else null;
}

pub fn collectOverlays(
    decl: &A11yDeclInput, shown: &A11yShownInput, out: *ManagedVec<OverlayBackdrop>,
): void ! RaiiColError {
    out.clearRetainingCapacity();
    if (!decl.has_overlay) return;
    const live = shown.liveRowLen();
    const n = if (decl.len() < live) decl.len() else live;
    let k: usize = 0;
    while (k < n) : (k += 1) {
        if (cover := modalBackdropCover(decl, shown, k)) {
            out.push(OverlayBackdrop{ at: k, end: decl.end.buf[k] as usize, cover: cover })?;
        }
    }
}

fn backdropViewport(shown: &A11yShownInput): Rect {
    if (finiteRect(shown.viewport) && shown.viewport.w > 0.0 && shown.viewport.h > 0.0) return shown.viewport;
    if (shown.presented.len > 0) {
        const root = shown.presented.buf[0];
        if (finiteRect(root) && root.w > 0.0 && root.h > 0.0) return root;
    }
    return Rect.zero();
}

fn backdropTestArea(decl: &A11yDeclInput, shown: &A11yShownInput, i: usize, area: Rect, vp: Rect): Rect? {
    let cur = area;
    let p = decl.parent.buf[i];
    while (p != NO_NODE) {
        const px: usize = p as usize;
        if (isScrollOrListKind(decl.kind.buf[px])) {
            cur = clipTo(cur, a11yInnerClipRect(shown, px));
            if (!(cur.w > 0.0 && cur.h > 0.0)) return null;
        }
        p = decl.parent.buf[px];
    }
    if (vp.w > 0.0 && vp.h > 0.0) {
        cur = clipTo(cur, vp);
        if (!(cur.w > 0.0 && cur.h > 0.0)) return null;
    }
    return cur;
}

fn rectCovers(cover: Rect, target: Rect): bool {
    const cx0: f64 = cover.x as f64; const cy0: f64 = cover.y as f64;
    const tx0: f64 = target.x as f64; const ty0: f64 = target.y as f64;
    return cx0 <= tx0 + 0.5 && cy0 <= ty0 + 0.5
        && (cx0 + (cover.w as f64)) >= (tx0 + (target.w as f64)) - 0.5
        && (cy0 + (cover.h as f64)) >= (ty0 + (target.h as f64)) - 0.5;
}

pub fn a11yCoveredByBackdrop(
    decl: &A11yDeclInput, shown: &A11yShownInput, overlays: []const OverlayBackdrop, i: usize, area: Rect,
): bool {
    const vp = backdropViewport(shown);
    const own_overlay = shown.style.buf[i].overlay;
    const i_end: usize = decl.end.buf[i] as usize;
    let resolved = false;
    let test_area = Rect.zero();
    let oi: usize = 0;
    while (oi < overlays.len) : (oi += 1) {
        const ov = overlays[oi];
        const k = ov.at;
        if ((i >= k && i < ov.end) || (i < k && k < i_end)) continue;
        if (own_overlay && k <= i) continue;
        if (!resolved) {
            if (ta := backdropTestArea(decl, shown, i, area, vp)) { test_area = ta; resolved = true; }
            else return true;
        }
        if (rectCovers(ov.cover, test_area)) return true;
    }
    return false;
}

pub struct VisWalk {
    any_ov: bool = false, live: usize = 0, hash: u64 = FNV_BASIS,
    hidden_until: usize = 0, occluded_until: usize = 0, scroll_until: usize = 0,
    inner_clip_until: usize = 0, clips: A11yClipStack = A11yClipStack{},

    static fn init(any_ov: bool, live: usize): VisWalk { return VisWalk{ any_ov: any_ov, live: live }; }

    fn step(*_, decl: &A11yDeclInput, shown: &A11yShownInput, overlays: []const OverlayBackdrop, i: usize): NodeVis {
        if (i < _.hidden_until) { _.hash = _.hash *% FNV_PRIME; return NodeVis.Hidden; }
        if (_.clips.sp > 0) _.clips.popTo(i);
        const in_scroll = i < _.scroll_until;
        const alpha_ok = i < _.live && shown.id.buf[i].eql(decl.id.buf[i])
            && isFiniteF32(shown.alpha.buf[i]) && shown.alpha.buf[i] > 0.0;
        const area = if (alpha_ok) a11yNodeArea(decl, shown, i, in_scroll, i < _.inner_clip_until, &_.clips) else emptyClip();
        if (!alpha_ok || !(area.w > 0.0 && area.h > 0.0)) {
            _.hash = _.hash *% FNV_PRIME;
            if (!alpha_ok || a11yClipsChildren(decl, i)) {
                const end: usize = decl.end.buf[i] as usize;
                if (end > _.hidden_until) _.hidden_until = end;
                return NodeVis.Hidden;
            }
            return NodeVis.Skipped;
        }
        const k = decl.kind.buf[i];
        if (isScrollOrListKind(k)) {
            const end: usize = decl.end.buf[i] as usize;
            if (a11yViewportOpen(shown, i, area)) {
                if (end > _.scroll_until) _.scroll_until = end;
                _.clips.pushScroll(i, end);
            } else if (end > _.hidden_until) { _.hidden_until = end; }
        } else if (in_scroll && decl.clipsChildren(i)) {
            const end: usize = decl.end.buf[i] as usize;
            if (end > _.inner_clip_until) _.inner_clip_until = end;
            _.clips.pushClip(a11yInnerClipRect(shown, i), i, end);
        }
        const occluded = _.any_ov && (
            (i < _.occluded_until && !shown.style.buf[i].overlay)
            || a11yCoveredByBackdrop(decl, shown, overlays, i, area)
        );
        if (occluded) {
            if (isContainerKind(k) && a11yClipsChildren(decl, i)) {
                const end: usize = decl.end.buf[i] as usize;
                if (end > _.occluded_until) _.occluded_until = end;
            }
            _.hash = _.hash *% FNV_PRIME;
            return NodeVis.Skipped;
        }
        _.hash = (_.hash ^ 1) *% FNV_PRIME;
        return NodeVis{ .Visible = area };
    }
}

pub fn visibilitySignature(decl: &A11yDeclInput, shown: &A11yShownInput, overlays: []const OverlayBackdrop): u64 {
    let walk = VisWalk.init(overlays.len > 0, shown.liveRowLen());
    let i: usize = 0;
    while (i < decl.len()) : (i += 1) { * = walk.step(decl, shown, overlays, i); }
    return walk.hash;
}

pub fn offscreenRow(decl: &A11yDeclInput, shown: &A11yShownInput, curr: &SemTree, old: Sem): bool {
    if (old.role != Role.ListItem || old.pos_in_set == 0) return false;
    const found_ix = decl.findId(old.parent);
    if (found_ix == null) return false;
    const ix = found_ix.?;
    let list_at: usize = 0;
    switch (decl.kind.buf[ix]) { .List at => list_at = at as usize, else => { return false; } }
    if (list_at >= decl.lists.len || ix >= shown.liveRowLen() || !shown.id.buf[ix].eql(decl.id.buf[ix])) return false;
    const inner = a11yInnerClipRect(shown, ix);
    if (!(inner.w > 0.0 && inner.h > 0.0)) return false;
    const list = decl.lists.buf[list_at];
    if (old.set_size != list.count || old.pos_in_set > list.count) return false;
    if (old.pos_in_set > list.first && old.pos_in_set <= list.end) return false;
    let ni: usize = 0;
    while (ni < curr.nodes.len) : (ni += 1) {
        if (curr.nodes.buf[ni].id.eql(old.parent)) return curr.nodes.buf[ni].role == Role.List;
    }
    return false;
}

pub fn markSignature(decl: &A11yDeclInput): u64 {
    let h: u64 = decl.marks.len as u64;
    const bytes = decl.bytes.asSlice();
    let i: usize = 0;
    while (i < decl.marks.len) : (i += 1) {
        const mk = decl.marks.buf[i];
        let bits: u64 = 0;
        if (mk.is_switch) bits |= 1;
        if (mk.is_dialog) bits |= 2;
        if (mk.multiline_field) bits |= 4;
        if (mk.decorative) bits |= 8;
        if (mk.has_field_label) bits |= 16;
        if (mk.draggable) bits |= 32;
        if (mk.input_mask != 0) bits |= 64;
        if (mk.is_heading) bits |= 128;
        if (mk.has_right_click) bits |= 256;
        h = (h ^ (mk.node as u64)) *% FNV_PRIME;
        const packed: u64 = ((mk.input_mask as u64) << 32) | ((mk.extra as u64) << 24) | ((mk.flags as u64) << 16) | bits;
        h = (h ^ packed) *% FNV_PRIME;
        if (mk.extra != 0) {
            h = (h ^ (mk.aux0 as u64)) *% FNV_PRIME;
            h = (h ^ (mk.aux1 as u64)) *% FNV_PRIME;
            h = (h ^ (mk.aux2 as u64)) *% FNV_PRIME;
        }
        if (mk.has_field_label) {
            h = (h ^ (mk.field_label_len as u64)) *% FNV_PRIME;
            if (mk.field_label_len != 0) h = (h ^ textHash(bytes, mk.field_label_at, mk.field_label_len)) *% FNV_PRIME;
        }
        if (mk.value_len != 0) h = (h ^ textHash(bytes, mk.value_at, mk.value_len)) *% FNV_PRIME;
    }
    return h;
}

// --- Derived Naming & Text Format Helpers ---

fn appendDerivedSpan(t: *SemTree, src: []const u8, at: u32, len: u32, wrote: usize): usize ! RaiiColError {
    if (len == 0 || wrote >= A11Y_DERIVED_LABEL_MAX_BYTES) return wrote;
    const start: usize = at as usize;
    const n: usize = len as usize;
    if (start > src.len || n > src.len - start) return wrote;
    const need_sep: usize = if (wrote > 0) 1 else 0;
    if (wrote + need_sep >= A11Y_DERIVED_LABEL_MAX_BYTES) return A11Y_DERIVED_LABEL_MAX_BYTES;
    const rem = A11Y_DERIVED_LABEL_MAX_BYTES - wrote - need_sep;
    const take = if (n <= rem) n else utf8Floor(src, start, rem);
    if (take == 0) return if (n > rem) A11Y_DERIVED_LABEL_MAX_BYTES else wrote;
    const before = t.bytes.len;
    if (before > 4294967295 - need_sep - take) return A11Y_DERIVED_LABEL_MAX_BYTES;
    if (need_sep == 1) t.bytes.appendByte(32)?;
    const copied = t.putText(src, at, take as u32)?;
    if (copied.len == 0) { t.bytes.truncate(before); return wrote; }
    return if (n > rem) A11Y_DERIVED_LABEL_MAX_BYTES else (wrote + need_sep + (copied.len as usize));
}

fn popExpiredOwners(owners: *ManagedVec<A11yOwnerFrame>, i: usize) {
    while (owners.len > 0 && (owners.buf[owners.len - 1].end as usize) <= i) { owners.truncate(owners.len - 1); }
}

fn popExpiredStacks(stacks: *ManagedVec<A11yStackFrame>, i: usize) {
    while (stacks.len > 0 && (stacks.buf[stacks.len - 1].end as usize) <= i) { stacks.truncate(stacks.len - 1); }
}

fn appendAsciiSanitized(out: *OwnedBytes, bytes: []const u8, at: u32, len: u32): void ! RaiiColError {
    const start: usize = at as usize;
    const n: usize = len as usize;
    if (start > bytes.len || n > bytes.len - start) return;
    let i: usize = start;
    while (i < start + n) : (i += 1) { out.appendByte(if (bytes[i] < 128) bytes[i] else 63)?; }
}

fn appendU64Decimal(out: *OwnedBytes, v_in: u64): void ! RaiiColError {
    if (v_in == 0) { out.appendByte(48)?; return; }
    let digits: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = v_in;
    while (v > 0) { digits[n] = (48 + (v % 10)) as u8; v = v / 10; n += 1; }
    while (n > 0) { n -= 1; out.appendByte(digits[n])?; }
}

// --- Access Semantic Tree Engine ---

pub struct Access {
    curr: SemTree, was: SemTree, update: TreeUpdate,
    seat: ManagedVec<Seat>, overlays: ManagedVec<OverlayBackdrop>,
    vis_text: ManagedVec<A11yVisibleText>, pending_names: ManagedVec<A11yPendingName>,
    active_owners: ManagedVec<A11yOwnerFrame>, active_stacks: ManagedVec<A11yStackFrame>,
    focus: Id = NO_KEY, voice: Id = NO_KEY, diffs: u64 = 0, marks_sig: u64 = 0,
    vis_sig: u64 = 0, moving: bool = false, scrolling: bool = false, scroll_clock: u64 = 0,
    defer_sync: bool = false,

    static fn init(alloc: std.mem.Allocator, cap: usize): Access ! RaiiColError {
        const ov_cap: usize = if (cap < 16) 16 else if (cap > 64) 64 else cap;
        let curr = SemTree.init(alloc, cap)?;
        let ok_was = false;
        defer if (!ok_was) curr.~init();
        let was = SemTree.init(alloc, cap)?;
        let ok_upd = false;
        defer if (!ok_upd) was.~init();
        let update = TreeUpdate.init(alloc, cap)?;
        let ok_rest = false;
        defer if (!ok_rest) update.~init();
        let seat = ManagedVec<Seat>.init(alloc);
        let overlays = ManagedVec<OverlayBackdrop>.init(alloc);
        defer if (!ok_rest) { seat.~init(); overlays.~init(); }
        if (cap > 0) seat.reserve(cap)?;
        overlays.reserve(ov_cap)?;
        ok_rest = true; ok_upd = true; ok_was = true;
        return Access{
            curr: move curr, was: move was, update: move update, seat: move seat, overlays: move overlays,
            vis_text: ManagedVec<A11yVisibleText>.init(alloc), pending_names: ManagedVec<A11yPendingName>.init(alloc),
            active_owners: ManagedVec<A11yOwnerFrame>.init(alloc), active_stacks: ManagedVec<A11yStackFrame>.init(alloc),
        };
    }

    fn swapDeferSync(*_, deferred: bool): bool { const prev = _.defer_sync; _.defer_sync = deferred; return prev; }
    fn begin(*_) { _.update.clear(); }

    fn swapTrees(*_) {
        const old = move _.was;
        _.was = move _.curr;
        _.curr = move old;
    }

    fn seatAll(*_, decl: &A11yDeclInput): void ! RaiiColError {
        const n = decl.len();
        _.seat.clearRetainingCapacity();
        if (decl.lists.len == 0) return;
        _.seat.reserve(n)?;
        let idx: usize = 0;
        while (idx < n) : (idx += 1) { _.seat.appendAssumeCapacity(Seat.Plain); }
        let i: usize = 0;
        while (i < n) : (i += 1) {
            let list_at: usize = 0;
            let is_list = false;
            switch (decl.kind.buf[i]) { .List at => { list_at = at as usize; is_list = true; }, else => {}, }
            if (!is_list || list_at >= decl.lists.len) continue;
            const end: usize = decl.end.buf[i] as usize;
            const meta = decl.lists.buf[list_at];
            let k: u64 = 0;
            let j: usize = i + 1;
            while (j < end && j < n) {
                const next: usize = decl.end.buf[j] as usize;
                const is_header = next >= end && meta.has_sticky;
                const umax: u64 = 18446744073709551615;
                const base = if (k >= umax - meta.first) umax else meta.first + k;
                const pos = if (base == umax) umax else base + 1;
                _.seat.buf[j] = if (is_header) Seat.Header else Seat{ .Row = RowSeat{ pos: pos, total: meta.count } };
                k += 1;
                if (next <= j) break;
                j = next;
            }
        }
    }

    fn preserveSkippedContainer(
        *_, decl: &A11yDeclInput, i: usize, flags: u8, is_interactive: bool, disabled_until: usize,
    ): usize ! RaiiColError {
        const end: usize = decl.end.buf[i] as usize;
        const next_disabled = if (i >= disabled_until && (flags & DISABLED) != 0) end else disabled_until;
        if (decl.has_routes && end > i + 1 && i < (NO_NODE as usize)) {
            if (is_interactive) {
                popExpiredOwners(*_.active_owners, i);
                _.active_owners.push(A11yOwnerFrame{ node: i as u32, end: decl.end.buf[i], pending_ix: NO_NODE })?;
            }
            if (isStackNodeKind(decl.kind.buf[i])) {
                popExpiredStacks(*_.active_stacks, i);
                _.active_stacks.push(A11yStackFrame{ node: i as u32, end: decl.end.buf[i], text_start: _.vis_text.len })?;
            }
        }
        return next_disabled;
    }

    fn resolvePendingNames(*_, src: []const u8, n_nodes: usize): void ! RaiiColError {
        const n_pending = _.pending_names.len;
        if (n_pending == 0) return;
        let extra_probes: usize = n_nodes * 2;
        const n_text = _.vis_text.len;
        let p: usize = 0;
        while (p < n_pending) : (p += 1) {
            const start_usize = _.curr.bytes.len;
            if (start_usize > 4294967295) break;
            const start_u32: u32 = start_usize as u32;
            const pn = _.pending_names.buf[p];
            let wrote: usize = 0;
            let cur = pn.own_first;
            while (cur != NO_NODE && (cur as usize) < n_text && wrote < A11Y_DERIVED_LABEL_MAX_BYTES) {
                const vt = _.vis_text.buf[cur as usize];
                cur = vt.next_owned;
                if (!pn.edges.containsTol(vt.edges)) continue;
                wrote = appendDerivedSpan(*_.curr, src, vt.text_at, vt.text_len, wrote)?;
            }
            if (_.curr.bytes.len == start_usize && wrote == 0 && pn.owner_limit != NO_NODE) {
                let local_probes: usize = A11Y_STACK_PROBE_MIN;
                let j: usize = pn.stack_lo as usize;
                const hi_raw: usize = pn.stack_hi as usize;
                const hi = if (hi_raw < n_text) hi_raw else n_text;
                while (j < hi && wrote < A11Y_DERIVED_LABEL_MAX_BYTES) {
                    if (local_probes > 0) local_probes -= 1 else if (extra_probes > 0) extra_probes -= 1 else break;
                    const vt = _.vis_text.buf[j];
                    j += 1;
                    if (vt.owner != NO_NODE && vt.owner >= pn.owner_limit) continue;
                    if (!pn.edges.containsTol(vt.edges)) continue;
                    wrote = appendDerivedSpan(*_.curr, src, vt.text_at, vt.text_len, wrote)?;
                }
            }
            const len_usize = _.curr.bytes.len - start_usize;
            if (len_usize > 0 && len_usize <= 4294967295) {
                const llen: u32 = len_usize as u32;
                const s_ix: usize = pn.sem_ix as usize;
                _.curr.nodes.buf[s_ix].label_at = start_u32;
                _.curr.nodes.buf[s_ix].label_len = llen;
                _.curr.nodes.buf[s_ix].label = textHash(_.curr.bytes.asSlice(), start_u32, llen);
            }
        }
    }

    fn build(*_, decl: &A11yDeclInput, shown: &A11yShownInput, voice: Id): u64 ! RaiiColError {
        _.curr.clear(); _.vis_text.clearRetainingCapacity(); _.pending_names.clearRetainingCapacity();
        _.active_owners.clearRetainingCapacity(); _.active_stacks.clearRetainingCapacity();
        let walk = VisWalk.init(_.overlays.len > 0, shown.liveRowLen());
        let deco_until: usize = 0;
        let origins = A11yOriginStack{};
        let saw_voice = false;
        let disabled_until: usize = 0;
        let m: usize = 0;
        const src_bytes = decl.bytes.asSlice();
        let i: usize = 0;
        while (i < decl.len()) : (i += 1) {
            const k = decl.kind.buf[i];
            let is_switch = false; let is_radio = false; let is_image = false;
            let has_range = false; let is_adj_range = false; let is_heading = false;
            let is_dialog = false; let is_draggable = false; let is_input_handler = false; let is_right_click = false;
            let has_explicit_label = false; let explicit_at: u32 = 0; let explicit_len: u32 = 0;
            let has_field_label = false; let field_at: u32 = 0; let field_len: u32 = 0;
            let has_alt_label = false; let alt_at: u32 = 0; let alt_len: u32 = 0;
            let flags: u8 = 0; let vat: u32 = 0; let vlen: u32 = 0;
            while (m < decl.marks.len && (decl.marks.buf[m].node as usize) == i) : (m += 1) {
                const mk = decl.marks.buf[m];
                if (mk.decorative) { const end: usize = decl.end.buf[i] as usize; if (end > deco_until) deco_until = end; }
                is_heading = is_heading || mk.is_heading; is_dialog = is_dialog || mk.is_dialog;
                is_draggable = is_draggable || mk.draggable; is_input_handler = is_input_handler || mk.input_mask != 0;
                is_right_click = is_right_click || mk.has_right_click;
                if (mk.extra == MARK_RANGE || mk.extra == MARK_RANGE_ADJ || mk.extra == MARK_SLIDER) {
                    has_range = true; is_adj_range = mk.extra != MARK_RANGE;
                }
                if (mk.extra == MARK_LIVE_POLITE) flags |= LIVE_POLITE_FLAG;
                if (mk.extra == MARK_LIVE_ASSERTIVE) flags |= LIVE_ASSERTIVE_FLAG;
                if (mk.extra == MARK_IMAGE) {
                    is_image = true;
                    if (mk.value_len > 0) { has_alt_label = true; alt_at = mk.value_at; alt_len = mk.value_len; }
                }
                if (mk.extra == MARK_LABEL && mk.value_len > 0) {
                    has_explicit_label = true; explicit_at = mk.value_at; explicit_len = mk.value_len;
                }
                if (mk.has_field_label) { has_field_label = true; field_at = mk.field_label_at; field_len = mk.field_label_len; }
                if (mk.is_switch || mk.extra == MARK_RADIO) {
                    is_switch = mk.is_switch; is_radio = !mk.is_switch; flags = flags & (255 ^ CHECKED);
                }
                flags = flags | mk.flags;
                if (mk.extra == 0 && mk.value_len > 0) { vat = mk.value_at; vlen = mk.value_len; }
            }
            const step = walk.step(decl, shown, _.overlays.asSlice(), i);
            let is_hidden = false; let is_visible = false; let area = Rect.zero();
            switch (step) {
                .Hidden => is_hidden = true,
                .Skipped => {},
                .Visible r => { is_visible = true; area = r; },
            }
            if (is_hidden || i < deco_until) continue;
            let is_scroll = false;
            switch (k) { .Scroll => is_scroll = true, else => {}, }
            const non_scroll_routes = !is_scroll && decl.has_routes;
            const has_msg = i < decl.has_msg.len && decl.has_msg.buf[i];
            const clickable = non_scroll_routes && (has_msg || is_draggable);
            const secondary_only = isButtonNodeKind(k) && non_scroll_routes && is_right_click && decl.isSecondaryOnly(i);
            const is_interactive = clickable || (isButtonNodeKind(k) && !secondary_only) || has_field_label
                || is_switch || is_radio || is_adj_range || is_dialog || (non_scroll_routes && is_input_handler);
            if (!is_visible) {
                disabled_until = _.preserveSkippedContainer(decl, i, flags, is_interactive, disabled_until)?;
                continue;
            }
            if (decl.has_routes) { popExpiredOwners(*_.active_owners, i); popExpiredStacks(*_.active_stacks, i); }
            if (i < disabled_until) flags |= DISABLED else if ((flags & DISABLED) != 0) disabled_until = decl.end.buf[i] as usize;
            const seat: Seat = if (is_heading) Seat.Header else if (_.seat.len == 0) Seat.Plain else _.seat.buf[i];
            const action_click = non_scroll_routes && has_msg;
            const raw_llen: u32 = if (isTextNodeKind(k) || isButtonNodeKind(k)) decl.text_len.buf[i] else 0;
            let label_at: u32 = decl.text_at.buf[i]; let label_len: u32 = raw_llen;
            if (has_explicit_label) { label_at = explicit_at; label_len = explicit_len; }
            else if (has_field_label) { label_at = field_at; label_len = field_len; }
            else if (has_alt_label) { label_at = alt_at; label_len = alt_len; }
            if (decl.has_routes && isTextNodeKind(k) && label_len > 0 && !is_interactive && _.vis_text.len < (NO_NODE as usize)) {
                const te = A11yClipEdges.fromRect(area);
                if (!te.empty) {
                    const has_owner = _.active_owners.len > 0;
                    const cur_owner: u32 = if (has_owner) _.active_owners.buf[_.active_owners.len - 1].node else NO_NODE;
                    const vt_ix: u32 = _.vis_text.len as u32;
                    _.vis_text.push(A11yVisibleText{ owner: cur_owner, text_at: label_at, text_len: label_len, next_owned: NO_NODE, edges: te })?;
                    if (has_owner) {
                        const p_ix = _.active_owners.buf[_.active_owners.len - 1].pending_ix;
                        if (p_ix != NO_NODE) {
                            const pi: usize = p_ix as usize;
                            if (_.pending_names.buf[pi].own_first == NO_NODE) {
                                _.pending_names.buf[pi].own_first = vt_ix; _.pending_names.buf[pi].own_last = vt_ix;
                            } else {
                                _.vis_text.buf[_.pending_names.buf[pi].own_last as usize].next_owned = vt_ix;
                                _.pending_names.buf[pi].own_last = vt_ix;
                            }
                        }
                    }
                }
            }
            if (origins.sp > 0) origins.popTo(i);
            let role_opt: Role? = null;
            if (has_field_label) role_opt = Role.TextField
            else if (is_switch) role_opt = Role.Switch
            else if (is_radio) role_opt = Role.RadioButton
            else if (is_image) role_opt = Role.Image
            else if (is_dialog) role_opt = Role.Dialog
            else {
                if (base := roleOf(k, seat, clickable)) {
                    role_opt = if (secondary_only && base == Role.Button) null else base;
                }
                if (role_opt == null && (has_range || has_explicit_label || (non_scroll_routes && is_input_handler))) {
                    role_opt = Role.Group;
                }
            }
            let pending_ix: u32 = NO_NODE;
            if (final_role := role_opt) {
                const p = decl.parent.buf[i];
                let sem_parent = NO_KEY; let origin = Rect.zero();
                if (p != NO_NODE) {
                    if (i >= origins.overflow_until) {
                        if (origins.sp > 0) {
                            const top = origins.frames[origins.sp - 1];
                            sem_parent = top.id; origin = Rect.init(top.x, top.y, 0.0, 0.0);
                        }
                    } else {
                        const anc = a11yEmittedAncestorOverflow(decl, shown, _.curr.ids.asSlice(), p, &origins);
                        sem_parent = anc.id; origin = anc.origin;
                    }
                }
                const lspan = if (label_len != 0) _.curr.putText(src_bytes, label_at, label_len)? else PackedSpan{};
                const vspan = if (vlen != 0) _.curr.putText(src_bytes, vat, vlen)? else PackedSpan{};
                let pos: u64 = 0; let set_total: u64 = 0;
                switch (seat) { .Row rs => { pos = rs.pos; set_total = rs.total; }, else => {}, }
                const id = decl.id.buf[i];
                if (id.eql(voice)) saw_voice = true;
                _.curr.ids.push(id)?;
                _.curr.nodes.push(Sem{
                    id: id, parent: sem_parent, role: final_role,
                    label_at: lspan.at, label_len: lspan.len, label: textHash(_.curr.bytes.asSlice(), lspan.at, lspan.len),
                    value_at: vspan.at, value_len: vspan.len,
                    value: if (vspan.len == 0) FNV_BASIS else textHash(src_bytes, vat, vspan.len),
                    flags: flags, pos_in_set: pos, set_size: set_total,
                    bounds: Rect.init(area.x - origin.x, area.y - origin.y, area.w, area.h),
                })?;
                const sem_ix = _.curr.nodes.len - 1;
                const has_children = (decl.end.buf[i] as usize) > i + 1;
                let is_list_or_grid = false;
                switch (k) { .List _, .Grid _ => is_list_or_grid = true, else => {}, }
                if (label_len == 0 && action_click && vlen == 0 && !has_field_label && !is_dialog
                    && final_role.derivesName() && !is_list_or_grid && !decl.isModalBackdrop(i)
                    && sem_ix < (NO_NODE as usize) && _.pending_names.len < (NO_NODE as usize)) {
                    const pe = A11yClipEdges.fromRect(area);
                    if (!pe.empty) {
                        let owner_limit: u32 = NO_NODE; let stack_lo: u32 = 0; let stack_hi: u32 = 0;
                        if (p != NO_NODE && _.active_stacks.len > 0) {
                            const sf = _.active_stacks.buf[_.active_stacks.len - 1];
                            if (sf.node == p && sf.text_start < _.vis_text.len) {
                                owner_limit = p; stack_lo = sf.text_start as u32; stack_hi = _.vis_text.len as u32;
                            }
                        }
                        if (has_children || owner_limit != NO_NODE) {
                            pending_ix = _.pending_names.len as u32;
                            _.pending_names.push(A11yPendingName{
                                sem_ix: sem_ix as u32, owner_limit: owner_limit, stack_lo: stack_lo,
                                stack_hi: stack_hi, own_first: NO_NODE, own_last: NO_NODE, edges: pe,
                            })?;
                        }
                    }
                }
                const end: usize = decl.end.buf[i] as usize;
                if (end > i + 1) {
                    if (i < origins.overflow_until) { if (end > origins.overflow_until) origins.overflow_until = end; }
                    else if (origins.sp < A11Y_ORIGIN_CAP) {
                        origins.frames[origins.sp] = A11yOriginFrame{ id: id, node: i as u32, end: decl.end.buf[i], x: area.x, y: area.y };
                        origins.sp += 1;
                    } else { origins.overflow_until = end; origins.overflow_base = _.curr.ids.len - 1; }
                }
            }
            const sub_end: usize = decl.end.buf[i] as usize;
            if (sub_end > i + 1 && i < (NO_NODE as usize)) {
                if (decl.has_routes && is_interactive) {
                    _.active_owners.push(A11yOwnerFrame{ node: i as u32, end: decl.end.buf[i], pending_ix: pending_ix })?;
                }
                if (decl.has_routes && isStackNodeKind(k)) {
                    _.active_stacks.push(A11yStackFrame{ node: i as u32, end: decl.end.buf[i], text_start: _.vis_text.len })?;
                }
            }
        }
        _.resolvePendingNames(src_bytes, decl.len())?;
        if (!voice.isNone() && !saw_voice) {
            if (found_v := _.was.find(voice)) {
                if (found_v < _.was.nodes.len) {
                    let s = _.was.nodes.buf[found_v];
                    if (offscreenRow(decl, shown, &_.curr, s)) {
                        const lspan = _.curr.putText(_.was.bytes.asSlice(), s.label_at, s.label_len)?;
                        const vspan = _.curr.putText(_.was.bytes.asSlice(), s.value_at, s.value_len)?;
                        s.label_at = lspan.at; s.label_len = lspan.len;
                        s.value_at = vspan.at; s.value_len = vspan.len;
                        _.curr.ids.push(voice)?;
                        _.curr.nodes.push(s)?;
                    }
                }
            }
        }
        _.curr.seal()?;
        return walk.hash;
    }

    fn emitLiveAnnouncement(*_, s: Sem, prev_opt: Sem?): void ! RaiiColError {
        let pol = LivePoliteness.Off;
        if ((s.flags & LIVE_ASSERTIVE_FLAG) != 0) pol = LivePoliteness.Assertive
        else if ((s.flags & LIVE_POLITE_FLAG) != 0) pol = LivePoliteness.Polite;
        if (pol == LivePoliteness.Off) return;
        let changed = true;
        if (prev := prev_opt) changed = prev.label != s.label || prev.value != s.value;
        if (!changed) return;
        const txt = if (s.value_len > 0) _.curr.valueSlice(s) else _.curr.labelSlice(s);
        if (txt.len > 0) _.update.announcements.push(s.id, pol, txt)?;
    }

    fn diff(*_): void ! RaiiColError {
        let anchor = false; let next: usize = 0; let matched: usize = 0; let broke = false;
        let ci: usize = 0;
        while (ci < _.curr.nodes.len) : (ci += 1) {
            const s = _.curr.nodes.buf[ci];
            const prev_ix = _.was.find(s.id);
            if (prev_ix == null) {
                _.update.nodes.push(s)?;
                _.emitLiveAnnouncement(s, null)?;
                anchor = true;
                continue;
            }
            const i = prev_ix.?;
            if (i < next) {
                _.update.nodes.clearRetainingCapacity();
                let ri: usize = 0;
                while (ri < _.curr.nodes.len) : (ri += 1) {
                    const cur_node = _.curr.nodes.buf[ri];
                    _.update.nodes.push(cur_node)?;
                    if (pi := _.was.find(cur_node.id)) {
                        if (pi < _.was.nodes.len) _.emitLiveAnnouncement(cur_node, _.was.nodes.buf[pi])?;
                    } else { _.emitLiveAnnouncement(cur_node, null)?; }
                }
                broke = true;
                break;
            }
            if (i < _.was.nodes.len) {
                const prev_sem = _.was.nodes.buf[i];
                if (anchor || !sameSem(prev_sem, s)) _.update.nodes.push(s)?;
                _.emitLiveAnnouncement(s, prev_sem)?;
            } else {
                _.update.nodes.push(s)?;
                _.emitLiveAnnouncement(s, null)?;
            }
            anchor = false; next = i + 1; matched += 1;
        }
        if (!broke && matched == _.was.ids.len) return;
        let k: usize = 0;
        while (k < _.was.ids.len) : (k += 1) {
            const id = _.was.ids.buf[k];
            if (_.curr.find(id) == null) {
                if (first := _.was.find(id)) { if (first == k) _.update.removed.push(id)?; }
            }
        }
    }

    fn sync(*_, decl: &A11yDeclInput, shown: &A11yShownInput, eph: A11yEphemera, laid_out: bool): void ! RaiiColError {
        if (_.defer_sync) return;
        const marks = markSignature(decl);
        collectOverlays(decl, shown, *_.overlays)?;
        const settled = shown.bounds_settled || (_.moving && !shown.moving) || (_.scrolling && !shown.scrolling);
        _.moving = shown.moving; _.scrolling = shown.scrolling;
        const forced = laid_out || !eph.voice.eql(_.voice) || marks != _.marks_sig || settled || _.scroll_clock != eph.scroll_clock;
        if (forced || visibilitySignature(decl, shown, _.overlays.asSlice()) != _.vis_sig) {
            _.marks_sig = marks; _.scroll_clock = eph.scroll_clock;
            _.swapTrees(); _.seatAll(decl)?;
            _.vis_sig = _.build(decl, shown, eph.voice)?;
            _.diff()?; _.voice = eph.voice; _.diffs += 1;
        }
        if (!eph.focus.eql(_.focus)) { _.update.focus = eph.focus; _.focus = eph.focus; }
    }

    fn announce(*_, node_id: Id, politeness: LivePoliteness, text: []const u8): void ! RaiiColError {
        _.update.announcements.push(node_id, politeness, text)?;
    }

    fn announcementCount(): usize { return _.update.announcements.len(); }
    fn announcementText(idx: usize): []const u8 { return _.update.announcements.textAt(idx); }

    fn packUpdate(nodes: *ManagedVec<A11yNode>, removed: *ManagedVec<u64>, bytes: *OwnedBytes): Id? ! RaiiColError {
        nodes.clearRetainingCapacity(); removed.clearRetainingCapacity(); bytes.clearRetainingCapacity();
        packSlice(_.update.nodes.asSlice(), _.curr.bytes.asSlice(), nodes, bytes)?;
        let k: usize = 0;
        while (k < _.update.removed.len) : (k += 1) { removed.push(_.update.removed.buf[k].bits)?; }
        return _.update.focus;
    }

    fn packFull(nodes: *ManagedVec<A11yNode>, removed: *ManagedVec<u64>, bytes: *OwnedBytes): Id? ! RaiiColError {
        nodes.clearRetainingCapacity(); removed.clearRetainingCapacity(); bytes.clearRetainingCapacity();
        packSlice(_.curr.nodes.asSlice(), _.curr.bytes.asSlice(), nodes, bytes)?;
        return _.focus;
    }

    fn packCoalesced(nodes: *ManagedVec<A11yNode>, removed: *ManagedVec<u64>, bytes: *OwnedBytes): Id? ! RaiiColError {
        nodes.clearRetainingCapacity(); bytes.clearRetainingCapacity();
        let kept: usize = 0;
        const deleting = _.update.removed.len != 0;
        let i: usize = 0;
        while (i < removed.len) : (i += 1) {
            const id = Id{ bits: removed.buf[i] };
            if (_.curr.find(id) != null) continue;
            if (deleting && _.was.find(id) != null) continue;
            removed.buf[kept] = id.bits; kept += 1;
        }
        removed.truncate(kept);
        let ri: usize = 0;
        while (ri < _.update.removed.len) : (ri += 1) { removed.push(_.update.removed.buf[ri].bits)?; }
        packSlice(_.curr.nodes.asSlice(), _.curr.bytes.asSlice(), nodes, bytes)?;
        return _.focus;
    }

    fn node(id: Id): Sem? {
        if (idx := _.curr.find(id)) { if (idx < _.curr.nodes.len) return _.curr.nodes.buf[idx]; }
        return null;
    }

    fn speakInto(id: Id, out: *OwnedBytes): void ! RaiiColError {
        out.clearRetainingCapacity();
        if (val := _.node(id)) {
            appendAsciiSanitized(out, _.curr.bytes.asSlice(), val.label_at, val.label_len)?;
            if (val.label_len > 0) out.appendSlice(", ")?;
            out.appendSlice(val.role.name())?;
            if (val.value_len > 0) {
                out.appendSlice(", ")?;
                appendAsciiSanitized(out, _.curr.bytes.asSlice(), val.value_at, val.value_len)?;
            }
            if ((val.flags & CHECKED) != 0) out.appendSlice(", checked")?;
            if ((val.flags & EXPANDED) != 0) out.appendSlice(", expanded")?;
            if ((val.flags & SELECTED) != 0) out.appendSlice(", selected")?;
            if ((val.flags & DISABLED) != 0) out.appendSlice(", dimmed")?;
            if ((val.flags & READ_ONLY) != 0) out.appendSlice(", read-only")?;
            if (val.set_size > 0) {
                out.appendSlice(", ")?;
                appendU64Decimal(out, val.pos_in_set)?;
                out.appendSlice(" of ")?;
                appendU64Decimal(out, val.set_size)?;
            }
        }
    }

    fn windowRectOf(id: Id): Rect? {
        const first_opt = _.node(id);
        if (first_opt == null) return null;
        const leaf = first_opt.?;
        let ox: f32 = leaf.bounds.x; let oy: f32 = leaf.bounds.y;
        let cur_parent = leaf.parent;
        let guard: usize = 0;
        while (!cur_parent.isNone() && guard < 256) : (guard += 1) {
            if (pnode := _.node(cur_parent)) { ox += pnode.bounds.x; oy += pnode.bounds.y; cur_parent = pnode.parent; }
            else break;
        }
        return Rect.init(ox, oy, leaf.bounds.w, leaf.bounds.h);
    }

    fn hitTest(px: f32, py: f32): Id? {
        if (!isFiniteF32(px) || !isFiniteF32(py)) return null;
        let i = _.curr.nodes.len;
        while (i > 0) {
            i -= 1;
            const s = _.curr.nodes.buf[i];
            if (r := _.windowRectOf(s.id)) { if (r.contains(px, py)) return s.id; }
        }
        return null;
    }

    static fn isFocusable(s: Sem): bool { return !s.isDisabled() && (s.role.isFocusableRole() || s.isSelectable()); }

    fn focusOrder(out: *ManagedVec<Id>): void ! RaiiColError {
        out.clearRetainingCapacity();
        let i: usize = 0;
        while (i < _.curr.nodes.len) : (i += 1) { if (Access.isFocusable(_.curr.nodes.buf[i])) out.push(_.curr.nodes.buf[i].id)?; }
    }

    fn focusFirst(): Id? {
        let i: usize = 0;
        while (i < _.curr.nodes.len) : (i += 1) { if (Access.isFocusable(_.curr.nodes.buf[i])) return _.curr.nodes.buf[i].id; }
        return null;
    }

    fn focusLast(): Id? {
        let i = _.curr.nodes.len;
        while (i > 0) { i -= 1; if (Access.isFocusable(_.curr.nodes.buf[i])) return _.curr.nodes.buf[i].id; }
        return null;
    }

    fn focusNext(current: Id): Id? {
        if (current.isNone()) return _.focusFirst();
        let found_cur = false;
        let i: usize = 0;
        while (i < _.curr.nodes.len) : (i += 1) {
            const s = _.curr.nodes.buf[i];
            if (found_cur && Access.isFocusable(s)) return s.id;
            if (s.id.eql(current)) found_cur = true;
        }
        return _.focusFirst();
    }

    fn focusPrev(current: Id): Id? {
        if (current.isNone()) return _.focusLast();
        let found_cur = false;
        let i = _.curr.nodes.len;
        while (i > 0) {
            i -= 1;
            const s = _.curr.nodes.buf[i];
            if (found_cur && Access.isFocusable(s)) return s.id;
            if (s.id.eql(current)) found_cur = true;
        }
        return _.focusLast();
    }

    fn describePlatformNode(id: Id, platform: PlatformBridgeKind): PlatformNodeDesc? {
        const s_opt = _.node(id);
        if (s_opt == null) return null;
        const s = s_opt.?;
        const wr = _.windowRectOf(id) ?? s.bounds;
        let rname = s.role.name();
        switch (platform) {
            .MacOsAx => rname = s.role.axRoleName(),
            .WinUia => rname = s.role.name(),
            .LinuxAtSpi => rname = s.role.atspiRoleName(),
        }
        return PlatformNodeDesc{
            id: s.id, parent: s.parent, platform: platform, role: s.role, role_name: rname,
            uia_control_type: s.role.uiaControlTypeId(), bounds_window: wr, flags: s.flags,
            pos_in_set: clampU32(s.pos_in_set), set_size: clampU32(s.set_size), focusable: Access.isFocusable(s),
        };
    }

    fn deinit(*_) {
        _.curr.~init(); _.was.~init(); _.update.~init(); _.seat.~init(); _.overlays.~init();
        _.vis_text.~init(); _.pending_names.~init(); _.active_owners.~init(); _.active_stacks.~init();
    }
    ~init() { _.deinit(); }
}
