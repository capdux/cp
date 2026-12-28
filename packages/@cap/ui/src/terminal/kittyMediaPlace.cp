// Origin: Ported from _ref/blood/pkg/ui/terminal/kitty_media.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure Kitty graphics placement resolver: O((P + R) log (P + R)) relative-anchor DFS with cycle
// breaking, sub-pixel viewport clipping & proportional crop adjustment, U+10EEEE Unicode
// placeholder diacritic scanning (reusing `tokens/types.cp`), virtual span coalescing, and
// O(W log W) first-seen-preserving custom-glyph request deduplication.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { isFiniteF32 } from "../gpu/abi.cp";
import { KITTY_PLACEHOLDER, kittyDiacriticIndex } from "../tokens/types.cp";
import {
    KM_SEQ_INDEX_MASK, KM_VIRTUAL_SEQ_BASE, KittyAnchorKind, KittyGraphicsStore, KittyImage,
    KittyPlacement, KittyVirtualRun, KmIdxEntry, KmVirtSpan, MediaSnapshot, ResolvedKittyDraw,
    WantGlyphTex, kittyTexKey, kmActiveFrame, kmFrameDims, kmFrameFingerprint,
} from "./kittyMediaCore.cp";

// --- Cell Metrics & Placement Geometry Types ---

/// Terminal pane cell grid metrics in logical points and device pixel scale.
pub struct CellMetrics {
    cell_w: f32 = 8.4,
    cell_h: f32 = 18.0,
    ascent: f32 = 14.0,
    descent: f32 = 4.0,
    pad_x: f32 = 8.0,
    pad_y: f32 = 8.0,
    scale_factor: f32 = 2.0,
}

/// Cell-level snapshot input for scanning `U+10EEEE` Kitty Unicode placeholder cells.
pub struct PlaceholderCellInput {
    base_cp: u32 = 0,
    diacritic_row: u32 = 0,
    diacritic_col: u32 = 0,
    diacritic_msb: u32 = 0,
    fg_rgb24: u32 = 0,
    ul_rgb24: u32 = 0,
    has_fg_rgb: bool = false,
    has_ul_rgb: bool = false,
}

struct KmRelPos {
    known: bool = false,
    col: i64 = 0,
    row: i64 = 0,
}

struct KmClipped {
    x_pt: f32 = 0.0,
    y_pt: f32 = 0.0,
    w_pt: f32 = 0.0,
    h_pt: f32 = 0.0,
    cx: u32 = 0,
    cy: u32 = 0,
    cw_px: u32 = 0,
    ch_px: u32 = 0,
}

struct KmAxisCrop {
    pos: u32 = 0,
    span: u32 = 0,
}

struct KmPlacementSrc {
    img_idx: usize = 0,
    frame: u32 = 1,
    x: u32 = 0,
    y: u32 = 0,
    w: u32 = 0,
    h: u32 = 0,
}

// --- In-Place O(n log n) Heapsort Helpers (Zero Stack Overflow, Deterministic) ---

fn siftDownIdx(s: []KmIdxEntry, start: usize, end: usize) {
    let root = start;
    while (root * 2 + 1 < end) {
        const child = root * 2 + 1;
        let pick = if (s[root].lessThan(s[child])) child else root;
        if (child + 1 < end && s[pick].lessThan(s[child + 1])) pick = child + 1;
        if (pick == root) return;
        const tmp = s[root];
        s[root] = s[pick];
        s[pick] = tmp;
        root = pick;
    }
}

pub fn kmSortIdx(entries: *ManagedVec<KmIdxEntry>) {
    let s = entries.asMutSlice();
    const n = s.len;
    if (n < 2) return;
    let start = n / 2;
    while (start > 0) {
        start -= 1;
        siftDownIdx(s, start, n);
    }
    let end = n;
    while (end > 1) {
        end -= 1;
        const tmp = s[0];
        s[0] = s[end];
        s[end] = tmp;
        siftDownIdx(s, 0, end);
    }
}

fn siftDownDraw(s: []ResolvedKittyDraw, start: usize, end: usize) {
    let root = start;
    while (root * 2 + 1 < end) {
        const child = root * 2 + 1;
        let pick = if (s[root].lessThan(s[child])) child else root;
        if (child + 1 < end && s[pick].lessThan(s[child + 1])) pick = child + 1;
        if (pick == root) return;
        const tmp = s[root];
        s[root] = s[pick];
        s[pick] = tmp;
        root = pick;
    }
}

pub fn kmSortDraws(draws: *ManagedVec<ResolvedKittyDraw>) {
    let s = draws.asMutSlice();
    const n = s.len;
    if (n < 2) return;
    let start = n / 2;
    while (start > 0) {
        start -= 1;
        siftDownDraw(s, start, n);
    }
    let end = n;
    while (end > 1) {
        end -= 1;
        const tmp = s[0];
        s[0] = s[end];
        s[end] = tmp;
        siftDownDraw(s, 0, end);
    }
}

fn siftDownSpan(s: []KmVirtSpan, start: usize, end: usize) {
    let root = start;
    while (root * 2 + 1 < end) {
        const child = root * 2 + 1;
        let pick = if (s[root].lessThan(s[child])) child else root;
        if (child + 1 < end && s[pick].lessThan(s[child + 1])) pick = child + 1;
        if (pick == root) return;
        const tmp = s[root];
        s[root] = s[pick];
        s[pick] = tmp;
        root = pick;
    }
}

fn kmSortSpans(spans: *ManagedVec<KmVirtSpan>) {
    let s = spans.asMutSlice();
    const n = s.len;
    if (n < 2) return;
    let start = n / 2;
    while (start > 0) {
        start -= 1;
        siftDownSpan(s, start, n);
    }
    let end = n;
    while (end > 1) {
        end -= 1;
        const tmp = s[0];
        s[0] = s[end];
        s[end] = tmp;
        siftDownSpan(s, 0, end);
    }
}

fn orderLess(out_slice: []const WantGlyphTex, ia: usize, ib: usize): bool {
    const ka = out_slice[ia].tex_key;
    const kb = out_slice[ib].tex_key;
    if (ka.lessThan(kb)) return true;
    if (kb.lessThan(ka)) return false;
    return ia < ib;
}

fn siftDownOrder(order: []usize, out_slice: []const WantGlyphTex, start: usize, end: usize) {
    let root = start;
    while (root * 2 + 1 < end) {
        const child = root * 2 + 1;
        let pick = if (orderLess(out_slice, order[root], order[child])) child else root;
        if (child + 1 < end && orderLess(out_slice, order[pick], order[child + 1])) pick = child + 1;
        if (pick == root) return;
        const tmp = order[root];
        order[root] = order[pick];
        order[pick] = tmp;
        root = pick;
    }
}

/// Deduplicates `out` by `tex_key` in O(W log W), preserving first-seen order.
pub fn kmDedupWantGlyphs(alloc: std.mem.Allocator, out: *ManagedVec<WantGlyphTex>): void ! RaiiColError {
    const n = out.len;
    if (n < 2) return;
    let order = ManagedVec<usize>.init(alloc);
    order.reserve(n)?;
    let i: usize = 0;
    while (i < n) : (i += 1) { order.push(i)?; }
    let ord_mut = order.asMutSlice();
    const out_ro = out.asSlice();
    let start = n / 2;
    while (start > 0) {
        start -= 1;
        siftDownOrder(ord_mut, out_ro, start, n);
    }
    let end = n;
    while (end > 1) {
        end -= 1;
        const tmp = ord_mut[0];
        ord_mut[0] = ord_mut[end];
        ord_mut[end] = tmp;
        siftDownOrder(ord_mut, out_ro, 0, end);
    }
    let keep = ManagedVec<bool>.init(alloc);
    keep.reserve(n)?;
    i = 0;
    while (i < n) : (i += 1) { keep.push(false)?; }
    let keep_mut = keep.asMutSlice();
    const ord_s = order.asSlice();
    keep_mut[ord_s[0]] = true;
    let k: usize = 1;
    while (k < n) : (k += 1) {
        if (!out_ro[ord_s[k]].tex_key.eql(out_ro[ord_s[k - 1]].tex_key)) keep_mut[ord_s[k]] = true;
    }
    let out_mut = out.asMutSlice();
    let w: usize = 0;
    let r: usize = 0;
    while (r < n) : (r += 1) {
        if (keep_mut[r]) {
            if (w != r) {
                const tmp = out_mut[w];
                out_mut[w] = out_mut[r];
                out_mut[r] = tmp;
            }
            w += 1;
        }
    }
    out.truncate(w);
}

// --- Sorted Index Lookup Tables ---

pub fn kmIdxLowerBound(entries: []const KmIdxEntry, k1: u32, k2: u32): usize {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const e = entries[mid];
        if (e.k1 < k1 || (e.k1 == k1 && e.k2 < k2)) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return lo;
}

pub fn kmIdxHasK1(entries: []const KmIdxEntry, k1: u32): bool {
    const i = kmIdxLowerBound(entries, k1, 0);
    return i < entries.len && entries[i].k1 == k1;
}

pub fn kmIdxFindK1(entries: []const KmIdxEntry, k1: u32): usize? {
    const i = kmIdxLowerBound(entries, k1, 0);
    if (i < entries.len && entries[i].k1 == k1) return entries[i].idx;
    return null;
}

pub fn kmIndexImages(alloc: std.mem.Allocator, images: []const KittyImage): ManagedVec<KmIdxEntry> ! RaiiColError {
    let out = ManagedVec<KmIdxEntry>.init(alloc);
    out.reserve(images.len)?;
    let i: usize = 0;
    while (i < images.len) : (i += 1) {
        out.push(KmIdxEntry{ k1: images[i].id, k2: 0, idx: i })?;
    }
    kmSortIdx(*out);
    return out;
}

fn kmFindVirtualIndexed(
    exact: []const KmIdxEntry, zero_pid: []const KmIdxEntry, any_tbl: []const KmIdxEntry, image_id: u32,
    placement_id: u32
): usize? {
    const i = kmIdxLowerBound(exact, image_id, placement_id);
    if (i < exact.len && exact[i].k1 == image_id && exact[i].k2 == placement_id) return exact[i].idx;
    if (placement_id == 0) {
        const j = kmIdxLowerBound(any_tbl, image_id, 0);
        if (j < any_tbl.len && any_tbl[j].k1 == image_id) return any_tbl[j].idx;
    } else {
        const j = kmIdxLowerBound(zero_pid, image_id, 0);
        if (j < zero_pid.len && zero_pid[j].k1 == image_id) return zero_pid[j].idx;
    }
    return null;
}

fn kmFindParentIndexed(
    exact: []const KmIdxEntry, any_tbl: []const KmIdxEntry, parent_image_id: u32, parent_placement_id: u32,
    self_idx: usize
): usize? {
    if (parent_placement_id != 0) {
        let i = kmIdxLowerBound(exact, parent_image_id, parent_placement_id);
        while (i < exact.len && exact[i].k1 == parent_image_id && exact[i].k2 == parent_placement_id) : (i += 1) {
            if (exact[i].idx != self_idx) return exact[i].idx;
        }
        return null;
    }
    let i = kmIdxLowerBound(any_tbl, parent_image_id, 0);
    while (i < any_tbl.len && any_tbl[i].k1 == parent_image_id) : (i += 1) {
        if (any_tbl[i].idx != self_idx) return any_tbl[i].idx;
    }
    return null;
}

fn kmIndexVirtualRuns(
    runs: []const KittyVirtualRun, exact: *ManagedVec<KmIdxEntry>, zero_pid: *ManagedVec<KmIdxEntry>,
    any_tbl: *ManagedVec<KmIdxEntry>
): void ! RaiiColError {
    let i: usize = 0;
    while (i < runs.len) : (i += 1) {
        const r = runs[i];
        exact.push(KmIdxEntry{ k1: r.image_id, k2: r.placement_id, idx: i })?;
        if (r.placement_id == 0) {
            zero_pid.push(KmIdxEntry{ k1: r.image_id, k2: 0, idx: i })?;
        }
        any_tbl.push(KmIdxEntry{ k1: r.image_id, k2: 0, idx: i })?;
    }
    kmSortIdx(exact);
    kmSortIdx(zero_pid);
    kmSortIdx(any_tbl);
}

fn kmIndexVirtualPlacements(
    placements: []const KittyPlacement, alt_screen: bool, exact: *ManagedVec<KmIdxEntry>,
    zero_pid: *ManagedVec<KmIdxEntry>, any_tbl: *ManagedVec<KmIdxEntry>
): void ! RaiiColError {
    let i: usize = 0;
    while (i < placements.len) : (i += 1) {
        if (placements[i].alt_screen == alt_screen && placements[i].anchor.kind == KittyAnchorKind.Virtual) {
            const iid = placements[i].image_id;
            const pid = placements[i].placement_id;
            exact.push(KmIdxEntry{ k1: iid, k2: pid, idx: i })?;
            if (pid == 0) zero_pid.push(KmIdxEntry{ k1: iid, k2: 0, idx: i })?;
            any_tbl.push(KmIdxEntry{ k1: iid, k2: 0, idx: i })?;
        }
    }
    kmSortIdx(exact);
    kmSortIdx(zero_pid);
    kmSortIdx(any_tbl);
}

// --- Unicode Placeholder (`U+10EEEE`) Diacritic Grid Scanner ---

/// Scans a row-major viewport cell grid (`rows * cols`) for `U+10EEEE` Kitty Unicode placeholder
/// clusters, decoding `(image_id, placement_id, src_row, src_col)` via `tokens/types.cp`
/// `kittyDiacriticIndex` and coalescing adjacent runs horizontally & vertically into `out`.
pub fn scanGridVirtualPlaceholders(
    cells: []const PlaceholderCellInput, rows: u64, cols: u64, out: *ManagedVec<KittyVirtualRun>
): void ! RaiiColError {
    out.clearRetainingCapacity();
    if (rows == 0 || cols == 0) return;
    const total = (rows as usize) * (cols as usize);
    if (cells.len < total) return;
    let r: u64 = 0;
    while (r < rows) : (r += 1) {
        let c: u64 = 0;
        while (c < cols) {
            const idx = (r as usize) * (cols as usize) + (c as usize);
            const cell = cells[idx];
            if (cell.base_cp != KITTY_PLACEHOLDER || !cell.has_fg_rgb) {
                c += 1;
                continue;
            }
            const row_diac: u32 = if (cell.diacritic_row != 0)
                (if (di := kittyDiacriticIndex(cell.diacritic_row)) (di as u32) else 0)
            else
                0;
            const col_diac: u32 = if (cell.diacritic_col != 0)
                (if (di := kittyDiacriticIndex(cell.diacritic_col)) (di as u32) else 0)
            else
                0;
            const msb_diac: u32 = if (cell.diacritic_msb != 0)
                (if (di := kittyDiacriticIndex(cell.diacritic_msb)) (di as u32) else 0)
            else
                0;
            const image_id: u32 = (cell.fg_rgb24 & 0x00FF_FFFF) | ((msb_diac & 0xFF) << 24);
            const placement_id: u32 = if (cell.has_ul_rgb) (cell.ul_rgb24 & 0x00FF_FFFF) else 0;
            if (image_id == 0) {
                c += 1;
                continue;
            }

            // Extend horizontally across contiguous columns with same image/placement/src_row
            // and sequential src_col (or implicit omitted diacritic continuation).
            let run_w: u32 = 1;
            let nc: u64 = c + 1;
            while (nc < cols) : (nc += 1) {
                const nidx = (r as usize) * (cols as usize) + (nc as usize);
                const ncell = cells[nidx];
                if (ncell.base_cp != KITTY_PLACEHOLDER || !ncell.has_fg_rgb) break;
                const n_msb: u32 = if (ncell.diacritic_msb != 0)
                    (if (di := kittyDiacriticIndex(ncell.diacritic_msb)) (di as u32) else 0)
                else
                    msb_diac;
                const n_img: u32 = (ncell.fg_rgb24 & 0x00FF_FFFF) | ((n_msb & 0xFF) << 24);
                const n_pid: u32 = if (ncell.has_ul_rgb) (ncell.ul_rgb24 & 0x00FF_FFFF) else 0;
                if (n_img != image_id || n_pid != placement_id) break;
                const n_row: u32 = if (ncell.diacritic_row != 0)
                    (if (di := kittyDiacriticIndex(ncell.diacritic_row)) (di as u32) else 0)
                else
                    row_diac;
                const n_col: u32 = if (ncell.diacritic_col != 0)
                    (if (di := kittyDiacriticIndex(ncell.diacritic_col)) (di as u32) else 0)
                else
                    (col_diac + run_w);
                if (n_row != row_diac || n_col != col_diac + run_w) break;
                run_w += 1;
            }

            // Merge vertically with a previous row run when aligned in col, width, and src_row.
            let merged = false;
            if (out.len > 0) {
                let runs_mut = out.asMutSlice();
                let ri: usize = runs_mut.len;
                while (ri > 0) {
                    ri -= 1;
                    if (runs_mut[ri].row + (runs_mut[ri].height_rows as u64) == r
                        && runs_mut[ri].col == c
                        && runs_mut[ri].width_cols == run_w
                        && runs_mut[ri].image_id == image_id
                        && runs_mut[ri].placement_id == placement_id
                        && runs_mut[ri].src_col == col_diac
                        && runs_mut[ri].src_row + runs_mut[ri].height_rows == row_diac) {
                        runs_mut[ri].height_rows += 1;
                        merged = true;
                        break;
                    }
                }
            }
            if (!merged) {
                out.push(KittyVirtualRun{
                    image_id: image_id,
                    placement_id: placement_id,
                    row: r,
                    col: c,
                    src_row: row_diac,
                    src_col: col_diac,
                    width_cols: run_w,
                    height_rows: 1,
                })?;
            }
            c += run_w as u64;
        }
    }
}

// --- Relative Position DFS & Viewport Clipping ---

/// Resolves all placement positions in strict O((P + R) log (P + R)) via indexed parent lookup
/// and iterative memoized DFS (breaking cycles without recursion or quadratic fixed-point passes).
fn kmResolvePositions(
    alloc: std.mem.Allocator, placements: []const KittyPlacement, virtual_runs: []const KittyVirtualRun,
    alt_screen: bool, vp_top_life: u64
): ManagedVec<KmRelPos> ! RaiiColError {
    const n = placements.len;
    let pos = ManagedVec<KmRelPos>.init(alloc);
    pos.reserve(n)?;
    let state = ManagedVec<u8>.init(alloc);
    state.reserve(n)?;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        pos.push(KmRelPos{})?;
        state.push(2)?;
    }
    let p_exact = ManagedVec<KmIdxEntry>.init(alloc);
    let p_any = ManagedVec<KmIdxEntry>.init(alloc);
    let vr_exact = ManagedVec<KmIdxEntry>.init(alloc);
    let vr_zero = ManagedVec<KmIdxEntry>.init(alloc);
    let vr_any = ManagedVec<KmIdxEntry>.init(alloc);
    if (virtual_runs.len > 0) kmIndexVirtualRuns(virtual_runs, *vr_exact, *vr_zero, *vr_any)?;
    let pos_mut = pos.asMutSlice();
    let state_mut = state.asMutSlice();
    i = 0;
    while (i < n) : (i += 1) {
        if (placements[i].alt_screen == alt_screen) {
            const iid = placements[i].image_id;
            const pid = placements[i].placement_id;
            p_exact.push(KmIdxEntry{ k1: iid, k2: pid, idx: i })?;
            p_any.push(KmIdxEntry{ k1: iid, k2: 0, idx: i })?;
            const anchor = placements[i].anchor;
            switch (anchor.kind) {
                .Absolute => {
                    const rr: i64 = if (alt_screen)
                        (anchor.abs_row as i64)
                    else
                        @bitCast(anchor.abs_row -% vp_top_life);
                    pos_mut[i] = KmRelPos{ known: true, col: anchor.col as i64, row: rr };
                },
                .Virtual => {
                    if (ri := kmFindVirtualIndexed(vr_exact.asSlice(), vr_zero.asSlice(), vr_any.asSlice(), iid, pid)) {
                        const r = virtual_runs[ri];
                        pos_mut[i] = KmRelPos{
                            known: true,
                            col: (r.col as i64) -% (r.src_col as i64),
                            row: (r.row as i64) -% (r.src_row as i64),
                        };
                    }
                },
                .Relative => { state_mut[i] = 0; },
            }
        }
    }
    kmSortIdx(*p_exact);
    kmSortIdx(*p_any);
    let stack = ManagedVec<usize>.init(alloc);
    const pe_s = p_exact.asSlice();
    const pa_s = p_any.asSlice();
    let k: usize = 0;
    while (k < n) : (k += 1) {
        if (state_mut[k] == 0) {
            stack.clearRetainingCapacity();
            let cur = k;
            while (state_mut[cur] == 0) {
                state_mut[cur] = 1;
                stack.push(cur)?;
                const anchor = placements[cur].anchor;
                if (anchor.kind == KittyAnchorKind.Relative) {
                    if (pi := kmFindParentIndexed(pe_s, pa_s, anchor.parent_image_id, anchor.parent_placement_id, cur)) {
                        cur = pi;
                    } else { break; }
                } else { break; }
            }
            const base_known = state_mut[cur] == 2 && pos_mut[cur].known;
            let base_col: i64 = if (base_known) pos_mut[cur].col else 0;
            let base_row: i64 = if (base_known) pos_mut[cur].row else 0;
            while (node := stack.pop()) {
                state_mut[node] = 2;
                if (base_known) {
                    const anchor = placements[node].anchor;
                    if (anchor.kind == KittyAnchorKind.Relative) {
                        base_col = base_col +% (anchor.offset_col as i64);
                        base_row = base_row +% (anchor.offset_row as i64);
                        pos_mut[node] = KmRelPos{ known: true, col: base_col, row: base_row };
                    }
                }
            }
        }
    }
    return pos;
}

fn kmCropFloor(u: f64, span: u32): u32 {
    if (std.math.isNan(u) || std.math.isInf(u) || !(u > 0.0) || span <= 1) return 0;
    if (u >= 1.0) return span - 1;
    const v: f64 = @floor(u * (span as f64));
    const n: u32 = v as u32;
    return if (n >= span) (span - 1) else n;
}

fn kmCropCeil(u: f64, span: u32): u32 {
    if (std.math.isNan(u) || std.math.isInf(u) || !(u > 0.0)) return 0;
    if (u >= 1.0) return span;
    const v: f64 = @ceil(u * (span as f64));
    const n: u32 = v as u32;
    return if (n > span) span else n;
}

fn kmClipAxis(raw0: f32, raw1: f32, dst_span: f32, c0: f32, c1: f32, src0: u32, src_span: u32): KmAxisCrop {
    if (c0 == raw0 && c1 == raw1) return KmAxisCrop{ pos: src0, span: src_span };
    const u0: f64 = ((c0 - raw0) as f64) / (dst_span as f64);
    const u1: f64 = ((c1 - raw0) as f64) / (dst_span as f64);
    const lo = kmCropFloor(u0, src_span);
    const hi_raw = kmCropCeil(u1, src_span);
    const hi = if (hi_raw > lo) hi_raw else (lo + 1);
    const hi_clamped = if (hi > src_span) src_span else hi;
    const lo_clamped = if (lo < hi_clamped) lo else (hi_clamped - 1);
    return KmAxisCrop{ pos: src0 + lo_clamped, span: hi_clamped - lo_clamped };
}

fn kmClipDraw(
    raw_x: f32, raw_y: f32, dst_w: f32, dst_h: f32, grid_w: f32, grid_h: f32, src_x: u32, src_y: u32,
    src_w: u32, src_h: u32
): KmClipped? {
    if (src_w == 0 || src_h == 0) return null;
    if (!isFiniteF32(raw_x) || !isFiniteF32(raw_y) || !isFiniteF32(dst_w) || !isFiniteF32(dst_h)) return null;
    if (!(dst_w > 0.0) || !(dst_h > 0.0)) return null;
    const rx1 = raw_x + dst_w;
    const ry1 = raw_y + dst_h;
    if (!isFiniteF32(rx1) || !isFiniteF32(ry1)) return null;
    const x0 = if (raw_x > 0.0) raw_x else 0.0;
    const y0 = if (raw_y > 0.0) raw_y else 0.0;
    const x1 = if (rx1 < grid_w) rx1 else grid_w;
    const y1 = if (ry1 < grid_h) ry1 else grid_h;
    if (!(x1 > x0) || !(y1 > y0)) return null;
    const ax = kmClipAxis(raw_x, rx1, dst_w, x0, x1, src_x, src_w);
    const ay = kmClipAxis(raw_y, ry1, dst_h, y0, y1, src_y, src_h);
    return KmClipped{
        x_pt: x0,
        y_pt: y0,
        w_pt: x1 - x0,
        h_pt: y1 - y0,
        cx: ax.pos,
        cy: ay.pos,
        cw_px: ax.span,
        ch_px: ay.span,
    };
}

fn kmResolvePlacementSrc(
    store: &KittyGraphicsStore, img_idx_tbl: []const KmIdxEntry, pl_idx: usize, image_id: u32
): KmPlacementSrc? {
    const img_idx = kmIdxFindK1(img_idx_tbl, image_id) ?? return null;
    const imgs = store.images.asSlice();
    const pls = store.placements.asSlice();
    const frame = kmActiveFrame(&imgs[img_idx]);
    const dims = kmFrameDims(&imgs[img_idx], frame);
    if (dims.width == 0 || dims.height == 0) return null;
    const x = if (pls[pl_idx].src_x < dims.width) pls[pl_idx].src_x else dims.width;
    const y = if (pls[pl_idx].src_y < dims.height) pls[pl_idx].src_y else dims.height;
    const pw = pls[pl_idx].src_w;
    const ph = pls[pl_idx].src_h;
    const w = if (pw > 0 && pw < dims.width - x) pw else (dims.width - x);
    const h = if (ph > 0 && ph < dims.height - y) ph else (dims.height - y);
    if (w == 0 || h == 0) return null;
    return KmPlacementSrc{ img_idx: img_idx, frame: frame, x: x, y: y, w: w, h: h };
}

fn kmEmitDirectPlacement(
    store: &KittyGraphicsStore, img_idx_tbl: []const KmIdxEntry, pl_idx: usize, rel_col: i64, rel_row: i64,
    cw: f32, ch: f32, scale: f32, grid_w: f32, grid_h: f32, out_draws: *ManagedVec<ResolvedKittyDraw>
): void ! RaiiColError {
    const pl = store.placements.asSlice()[pl_idx];
    const image_id = pl.image_id;
    const placement_id = pl.placement_id;
    const p_cols = if (pl.req_cols > 0) pl.req_cols else pl.cols;
    const p_rows = if (pl.req_rows > 0) pl.req_rows else pl.rows;
    const src = kmResolvePlacementSrc(store, img_idx_tbl, pl_idx, image_id) ?? return;
    const dst_w: f32 = if (p_cols > 0)
        ((p_cols as f32) * cw)
    else if (p_rows > 0)
        (((p_rows as f32) * ch) * ((src.w as f32) / (src.h as f32)))
    else
        ((src.w as f32) / scale);
    const dst_h: f32 = if (p_rows > 0)
        ((p_rows as f32) * ch)
    else if (p_cols > 0)
        (((p_cols as f32) * cw) * ((src.h as f32) / (src.w as f32)))
    else
        ((src.h as f32) / scale);
    const raw_x: f32 = (rel_col as f32) * cw + (pl.cell_x_off as f32) / scale;
    const raw_y: f32 = (rel_row as f32) * ch + (pl.cell_y_off as f32) / scale;
    const clipped = kmClipDraw(raw_x, raw_y, dst_w, dst_h, grid_w, grid_h, src.x, src.y, src.w, src.h) ?? return;
    const fp = kmFrameFingerprint(&store.images.asSlice()[src.img_idx], src.frame);
    out_draws.push(ResolvedKittyDraw{
        key_a: image_id,
        key_b: placement_id,
        seq: (pl_idx as u32) & KM_SEQ_INDEX_MASK,
        z_index: pl.z_index,
        x_pt: clipped.x_pt,
        y_pt: clipped.y_pt,
        w_pt: clipped.w_pt,
        h_pt: clipped.h_pt,
        tex_key: kittyTexKey(image_id, src.frame, clipped.cx, clipped.cy, clipped.cw_px, clipped.ch_px, fp),
    })?;
}

fn kmEmitVirtualRun(
    store: &KittyGraphicsStore, img_idx_tbl: []const KmIdxEntry, vp_exact: []const KmIdxEntry,
    vp_zero: []const KmIdxEntry, vp_any: []const KmIdxEntry, run: KittyVirtualRun, run_idx: usize, cw: f32,
    ch: f32, grid_w: f32, grid_h: f32, out_draws: *ManagedVec<ResolvedKittyDraw>
): void ! RaiiColError {
    const pl_idx = kmFindVirtualIndexed(vp_exact, vp_zero, vp_any, run.image_id, run.placement_id) ?? return;
    const pl = store.placements.asSlice()[pl_idx];
    const total_cols: u32 = if (pl.cols > 0) pl.cols else 1;
    const total_rows: u32 = if (pl.rows > 0) pl.rows else 1;
    if (run.src_col >= total_cols || run.src_row >= total_rows) return;
    const vis_cols: u32 = if (run.width_cols < total_cols - run.src_col) run.width_cols else (total_cols - run.src_col);
    const vis_rows: u32 = if (run.height_rows < total_rows - run.src_row) run.height_rows else (total_rows - run.src_row);
    if (vis_cols == 0 || vis_rows == 0) return;
    const src = kmResolvePlacementSrc(store, img_idx_tbl, pl_idx, run.image_id) ?? return;
    const sw64: u64 = src.w as u64;
    const sh64: u64 = src.h as u64;
    const tc64: u64 = total_cols as u64;
    const tr64: u64 = total_rows as u64;
    const ox0: u32 = (((run.src_col as u64) * sw64) / tc64) as u32;
    const ox1_raw: u32 = ((((run.src_col as u64) + (vis_cols as u64)) * sw64 + tc64 - 1) / tc64) as u32;
    const ox0_c: u32 = if (ox0 < src.w - 1) ox0 else (src.w - 1);
    const ox1_pre: u32 = if (ox1_raw > ox0_c) ox1_raw else (ox0_c + 1);
    const ox1_c: u32 = if (ox1_pre < src.w) ox1_pre else src.w;
    const oy0: u32 = (((run.src_row as u64) * sh64) / tr64) as u32;
    const oy1_raw: u32 = ((((run.src_row as u64) + (vis_rows as u64)) * sh64 + tr64 - 1) / tr64) as u32;
    const oy0_c: u32 = if (oy0 < src.h - 1) oy0 else (src.h - 1);
    const oy1_pre: u32 = if (oy1_raw > oy0_c) oy1_raw else (oy0_c + 1);
    const oy1_c: u32 = if (oy1_pre < src.h) oy1_pre else src.h;
    const raw_x: f32 = (run.col as f32) * cw;
    const raw_y: f32 = (run.row as f32) * ch;
    const dst_w: f32 = (vis_cols as f32) * cw;
    const dst_h: f32 = (vis_rows as f32) * ch;
    const clipped = kmClipDraw(
        raw_x, raw_y, dst_w, dst_h, grid_w, grid_h,
        src.x + ox0_c, src.y + oy0_c, ox1_c - ox0_c, oy1_c - oy0_c,
    ) ?? return;
    const fp = kmFrameFingerprint(&store.images.asSlice()[src.img_idx], src.frame);
    out_draws.push(ResolvedKittyDraw{
        key_a: run.image_id,
        key_b: run.placement_id,
        seq: KM_VIRTUAL_SEQ_BASE | ((run_idx as u32) & KM_SEQ_INDEX_MASK),
        z_index: pl.z_index,
        x_pt: clipped.x_pt,
        y_pt: clipped.y_pt,
        w_pt: clipped.w_pt,
        h_pt: clipped.h_pt,
        tex_key: kittyTexKey(run.image_id, src.frame, clipped.cx, clipped.cy, clipped.cw_px, clipped.ch_px, fp),
    })?;
}

/// Builds and coalesces row-sorted virtual placeholder spans for O(log V) `hasVirtualPlaceholder`.
pub fn kmBuildVirtualSpans(
    runs: []const KittyVirtualRun, vp_rows: u64, out: *ManagedVec<KmVirtSpan>
): void ! RaiiColError {
    out.clearRetainingCapacity();
    let i: usize = 0;
    while (i < runs.len) : (i += 1) {
        const r = runs[i];
        const w: u64 = r.width_cols as u64;
        if (w > 0) {
            const h: u64 = r.height_rows as u64;
            let dr: u64 = 0;
            while (dr < h && r.row + dr < vp_rows) : (dr += 1) {
                out.push(KmVirtSpan{ row: r.row + dr, col_start: r.col, col_end: r.col +| w })?;
            }
        }
    }
    const n = out.len;
    if (n < 2) return;
    kmSortSpans(out);
    let s = out.asMutSlice();
    let w: usize = 0;
    let r: usize = 1;
    while (r < n) : (r += 1) {
        if (s[r].row == s[w].row && s[r].col_start <= s[w].col_end) {
            if (s[r].col_end > s[w].col_end) s[w].col_end = s[r].col_end;
        } else {
            w += 1;
            s[w] = s[r];
        }
    }
    out.truncate(w + 1);
}

// --- Top-Level Kitty Snapshot Resolver ---

/// Resolves all visible Kitty graphics placements (`.Absolute`, `.Relative`, and `.Virtual` +
/// `U+10EEEE` placeholder runs) into `out.draws`, clipped to `[0, grid_w] x [0, grid_h]`
/// and sorted by `(z_index, key_a, key_b, seq)`.
pub fn resolveKittySnapshot(
    alloc: std.mem.Allocator, store: &KittyGraphicsStore, virtual_runs_in: []const KittyVirtualRun,
    alt_screen: bool, snap_evicted_rows: u64, sb_len: u64, vp_offset: u64, vp_rows: u64, vp_cols: u64,
    metrics: CellMetrics, out: *MediaSnapshot
): void ! RaiiColError {
    const rev = store.currentRevision();
    const rev_changed = out.kitty_rev != rev;
    const had_draws = out.draws.len > 0;
    out.kitty_rev = rev;
    out.draws.clearRetainingCapacity();
    out.virtual_runs.clearRetainingCapacity();
    out.virtual_spans.clearRetainingCapacity();
    if (store.imageCount() == 0 || store.placementCount() == 0) {
        if (rev_changed || had_draws) out.needs_sync = true;
        return;
    }
    const cw = metrics.cell_w;
    const ch = metrics.cell_h;
    if (!isFiniteF32(cw) || !isFiniteF32(ch) || !(cw > 0.0) || !(ch > 0.0) || vp_rows == 0 || vp_cols == 0) {
        if (rev_changed || had_draws) out.needs_sync = true;
        return;
    }
    const scale: f32 = if (isFiniteF32(metrics.scale_factor) && metrics.scale_factor > 0.0) metrics.scale_factor else 1.0;
    const grid_w: f32 = (vp_cols as f32) * cw;
    const grid_h: f32 = (vp_rows as f32) * ch;
    if (!isFiniteF32(grid_w) || !isFiniteF32(grid_h) || !(grid_w > 0.0) || !(grid_h > 0.0)) {
        if (rev_changed || had_draws) out.needs_sync = true;
        return;
    }
    const pls = store.placements.asSlice();
    let screen_count: usize = 0;
    let has_virtual = false;
    let has_relative = false;
    let scan_i: usize = 0;
    while (scan_i < pls.len) : (scan_i += 1) {
        if (pls[scan_i].alt_screen == alt_screen) {
            screen_count += 1;
            if (pls[scan_i].anchor.kind == KittyAnchorKind.Virtual) has_virtual = true;
            if (pls[scan_i].anchor.kind == KittyAnchorKind.Relative) has_relative = true;
        }
    }
    if (screen_count == 0) {
        if (rev_changed || had_draws) out.needs_sync = true;
        return;
    }
    if (has_virtual && virtual_runs_in.len > 0) {
        out.virtual_runs.appendSlice(virtual_runs_in)?;
        kmBuildVirtualSpans(out.virtual_runs.asSlice(), vp_rows, *out.virtual_spans)?;
    }
    const top_in_buf: u64 = if (vp_offset >= sb_len) 0 else (sb_len - vp_offset);
    const vp_top_life: u64 = if (alt_screen) 0 else (snap_evicted_rows +% top_in_buf);
    let positions = ManagedVec<KmRelPos>.init(alloc);
    if (has_relative) {
        positions = kmResolvePositions(alloc, pls, out.virtual_runs.asSlice(), alt_screen, vp_top_life)?;
    }
    const img_idx_tbl = kmIndexImages(alloc, store.images.asSlice())?;
    const pos_s = positions.asSlice();
    let pi: usize = 0;
    while (pi < pls.len) : (pi += 1) {
        if (pls[pi].alt_screen == alt_screen) {
            const anchor = pls[pi].anchor;
            let has_pos = false;
            let rel_col: i64 = 0;
            let rel_row: i64 = 0;
            switch (anchor.kind) {
                .Absolute => {
                    rel_col = anchor.col as i64;
                    rel_row = if (alt_screen)
                        (anchor.abs_row as i64)
                    else
                        @bitCast(anchor.abs_row -% vp_top_life);
                    has_pos = true;
                },
                .Relative => {
                    if (pi < pos_s.len && pos_s[pi].known) {
                        rel_col = pos_s[pi].col;
                        rel_row = pos_s[pi].row;
                        has_pos = true;
                    }
                },
                .Virtual => {},
            }
            if (has_pos) {
                kmEmitDirectPlacement(
                    store, img_idx_tbl.asSlice(), pi, rel_col, rel_row,
                    cw, ch, scale, grid_w, grid_h, *out.draws,
                )?;
            }
        }
    }
    const vruns = out.virtual_runs.asSlice();
    if (vruns.len > 0) {
        let vp_exact = ManagedVec<KmIdxEntry>.init(alloc);
        let vp_zero = ManagedVec<KmIdxEntry>.init(alloc);
        let vp_any = ManagedVec<KmIdxEntry>.init(alloc);
        kmIndexVirtualPlacements(pls, alt_screen, *vp_exact, *vp_zero, *vp_any)?;
        let ri: usize = 0;
        while (ri < vruns.len) : (ri += 1) {
            kmEmitVirtualRun(
                store, img_idx_tbl.asSlice(),
                vp_exact.asSlice(), vp_zero.asSlice(), vp_any.asSlice(),
                vruns[ri], ri, cw, ch, grid_w, grid_h, *out.draws,
            )?;
        }
    }
    kmSortDraws(*out.draws);
    if (rev_changed || had_draws || out.draws.len > 0) out.needs_sync = true;
}
