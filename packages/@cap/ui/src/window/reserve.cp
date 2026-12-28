// Origin: Ported from _ref/blood/pkg/ui/window/reserve.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Capacity growth, frame allocation budgets, pre-reserved slabs, geometric sidecar growth, and
// spare-capacity trimming for `@cap/ui` windows and scenes: preserves live springs, timers,
// authority rights, focus, and accessibility state across dynamic tree growth.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    Id, NO_NODE, Rect, isNoClip, sameRectBits,
} from "../gpu/abi.cp";
import { MotionPref } from "../motion/track.cp";
import { ScrollEphemera } from "../motion/morph.cp";
import {
    Cause, Decl, FrameKind, Laid, NodeKind, Shown, tableSize,
} from "../slab/slab.cp";
import {
    INITIAL_TRACK_CAP, IdIndex, SizeInputs, Tracks,
} from "../slab/motion.cp";

// ============================================================================
// Capacity Floors & Power-of-Two Growth Utilities
// ============================================================================

pub const STROKE_FLOOR: usize = 64;
pub const CANVAS_FLOOR: usize = 16;
pub const TRI_FLOOR: usize = 64;
pub const PAINT_FLOOR: usize = 64;
pub const TAG_FLOOR: usize = 16;
pub const CLIP_FLOOR: usize = 64;
pub const SURFACE_FLOOR: usize = 8;
pub const FADE_TEXT_FLOOR: usize = 64;
pub const FADE_ICON_FLOOR: usize = 32;
pub const FADE_BYTE_FLOOR: usize = 1024;
pub const SCROLL_RESERVE: usize = 16;
pub const PREEDIT_RESERVE: usize = 64;
pub const OPTED_NODE_LANE_COUNT: usize = 9;

/// Reserves `v` so it can hold at least `cap` elements without reallocating on warm pushes.
pub fn growVec(v: auto, cap: usize): void ! RaiiColError {
    if (cap > v.capacity()) {
        const need = if (cap > v.len) cap - v.len else 0;
        if (need > 0) v.reserve(need)?;
    }
}

/// Reserves `b` so it can hold at least `cap` bytes without reallocating on warm appends.
pub fn growBytes(b: *OwnedBytes, cap: usize): void ! RaiiColError {
    if (cap > b.capacity()) {
        const need = if (cap > b.len) cap - b.len else 0;
        if (need > 0) b.reserve(need)?;
    }
}

/// Scaled reservation floor (`0` when `cap == 0`).
pub fn reserveFloor(cap: usize, floor: usize, scaled: usize): usize {
    if (cap == 0) return 0;
    return if (floor > scaled) floor else scaled;
}

pub fn frameKeysCap(cap: usize): usize { return reserveFloor(cap, 32, cap); }
pub fn routingBackdropsCap(cap: usize): usize { return reserveFloor(cap, 8, cap); }

/// Doubles `max(floor, 8)` until it reaches at least `need` (overflow-safe).
pub fn nextPow2From(floor: usize, need: usize): usize {
    let cap: usize = if (floor < 8) 8 else floor;
    const half_max: usize = std.math.maxInt(usize) / 2;
    while (cap < need) {
        if (cap >= half_max) return need;
        cap *= 2;
    }
    return cap;
}

// ============================================================================
// Tracked Sidecar Capacities & Frame Allocation Budget
// ============================================================================

/// Tracked reserved capacities for lazily-grown `Decl` and rotating `Shown` sidecar buffers.
/// Warm frames skip redundant reserves when counts fit inside `WindowSidecarCaps`, and `trimSidecars`
/// releases spare backing storage back to geometric floors.
pub struct WindowSidecarCaps {
    /// Reserved count for `Decl.{strokes, canvas_clip, drift}` and `Shown.live` (both buffers).
    strokes: usize = 0,
    /// Reserved count for `Decl.canvases` and `Shown.lives` (both buffers).
    canvases: usize = 0,
    /// Reserved count for `Decl.tris` and `Shown.{tris, tri_nodes}` (both buffers).
    tris: usize = 0,
    /// Reserved count for `Decl.paints` (both buffers).
    paints: usize = 0,
    /// Reserved count for `Decl.paint_texts` (both buffers).
    paint_texts: usize = 0,
    /// Reserved count for `Shown.tags` (both buffers).
    tags: usize = 0,
    /// Reserved count for `Shown.{clips, clip_slot_radii}` (both buffers).
    clips: usize = 0,
    /// Reserved count for `Shown.surfaces` (both buffers).
    surfaces: usize = 0,

    static fn forCap(cap: usize): WindowSidecarCaps {
        return WindowSidecarCaps{
            tags: reserveFloor(cap, TAG_FLOOR, cap),
            clips: reserveFloor(cap, CLIP_FLOOR, cap),
            surfaces: reserveFloor(cap, SURFACE_FLOOR, cap / 8),
        };
    }

    fn recordShownReserve(*_, cap: usize) {
        const base = WindowSidecarCaps.forCap(cap);
        if (base.tags > _.tags) _.tags = base.tags;
        if (base.clips > _.clips) _.clips = base.clips;
        if (base.surfaces > _.surfaces) _.surfaces = base.surfaces;
    }

    fn eql(other: WindowSidecarCaps): bool {
        return _.strokes == other.strokes && _.canvases == other.canvases
            && _.tris == other.tris && _.paints == other.paints
            && _.paint_texts == other.paint_texts && _.tags == other.tags
            && _.clips == other.clips && _.surfaces == other.surfaces;
    }
}

/// Frame allocation budget & high-water telemetry for deterministic zero-alloc warm frames.
pub struct FrameBudget {
    max_nodes: usize = 16384,
    max_strokes: usize = 65536,
    max_tris: usize = 65536,
    max_clips: usize = 4096,
    max_surfaces: usize = 256,
    max_tracks: usize = 16384,
    high_water_nodes: usize = 0,
    high_water_tracks: usize = 0,
    growth_events: u64 = 0,
    trim_events: u64 = 0,
    warm_frames: u64 = 0,
    budget_breaches: u64 = 0,

    static fn standard(): FrameBudget { return FrameBudget{}; }

    static fn compact(): FrameBudget {
        return FrameBudget{
            max_nodes: 2048,
            max_strokes: 8192,
            max_tris: 8192,
            max_clips: 512,
            max_surfaces: 32,
            max_tracks: 2048,
        };
    }

    fn allowsNodes(n: usize): bool { return n <= _.max_nodes; }
    fn allowsSidecars(caps: WindowSidecarCaps): bool {
        return caps.strokes <= _.max_strokes && caps.tris <= _.max_tris
            && caps.clips <= _.max_clips && caps.surfaces <= _.max_surfaces;
    }

    fn noteFrame(*_, nodes: usize, tracks: usize, caps: WindowSidecarCaps, grew: bool): bool {
        if (nodes > _.high_water_nodes) _.high_water_nodes = nodes;
        if (tracks > _.high_water_tracks) _.high_water_tracks = tracks;
        if (grew) {
            _.growth_events += 1;
        } else {
            _.warm_frames += 1;
        }
        const ok = nodes <= _.max_nodes && tracks <= _.max_tracks && _.allowsSidecars(caps);
        if (!ok) _.budget_breaches += 1;
        return ok;
    }

    fn noteTrim(*_) { _.trim_events += 1; }
}

// ============================================================================
// Core Slab Reservation (`Decl`, `Laid`, `SizeInputs`, `Shown`)
// ============================================================================

/// Pre-reserves all primary columns of `Decl` for `cap` nodes and grows `StyleIndex` if needed.
pub fn reserveDecl(d: *Decl, cap: usize): void ! RaiiColError {
    const styles_cap: usize = if (cap == 0) 1 else (if (64 > cap + 1) 64 else cap + 1);
    const quarter: usize = reserveFloor(cap, 16, cap / 4);
    growVec(*d.id, cap)?; growVec(*d.kind, cap)?; growVec(*d.w, cap)?; growVec(*d.h, cap)?;
    growVec(*d.gap, cap)?; growVec(*d.parent, cap)?; growVec(*d.end_idx, cap)?; growVec(*d.style, cap)?;
    growVec(*d.justify, cap)?; growVec(*d.min_w, cap)?; growVec(*d.max_w, cap)?; growVec(*d.min_h, cap)?;
    growVec(*d.max_h, cap)?; growVec(*d.snap, cap)?; growVec(*d.pad, cap)?; growVec(*d.msg, cap)?;
    growVec(*d.text_at, cap)?; growVec(*d.text_len, cap)?; growVec(*d.font, cap)?;
    growBytes(*d.bytes, reserveFloor(cap, 256, cap * 32))?;
    growVec(*d.tracks, reserveFloor(cap, 16, cap))?; growVec(*d.lists, quarter)?;
    growVec(*d.shares, reserveFloor(cap, 16, cap))?; growVec(*d.marks, cap)?;
    growVec(*d.slides, cap)?; growVec(*d.live_boxes, cap)?; growVec(*d.images, quarter)?;
    growVec(*d.icons, reserveFloor(cap, 64, cap))?; growVec(*d.surfaces, reserveFloor(cap, 8, cap / 8))?;
    growVec(*d.keys, reserveFloor(cap, 32, cap))?; growVec(*d.sprung, cap)?; growVec(*d.owner_gen, cap)?;
    growVec(*d.styles, styles_cap)?;
    const style_buckets = nextPow2From(16, styles_cap *| 2);
    if (style_buckets > d.palette.buckets.len) d.palette.reindex(style_buckets, d.styles.asSlice())?;
}

/// Pre-reserves all layout columns of `Laid` and expands `HostMemo` up to `min(cap, 1024)`.
pub fn reserveLaid(l: *Laid, cap: usize): void ! RaiiColError {
    growVec(*l.nat, cap)?; growVec(*l.target, cap)?; growVec(*l.base, cap)?; growVec(*l.line, cap)?;
    growVec(*l.probes, cap)?; growVec(*l.cap, cap)?; growVec(*l.line_h, cap)?;
    growVec(*l.track_w, reserveFloor(cap, 16, cap))?;
    const old_limit = l.memo.limit;
    const limit: usize = if (cap < 1024) cap else 1024;
    if (limit > old_limit) {
        if (l.memo.next == old_limit) l.memo.next = limit;
        l.memo.limit = limit;
        growVec(*l.memo.entries, limit)?;
    }
}

/// Pre-reserves spring size-placement inputs (`widths`, `heights`, `active`).
pub fn reserveSizes(s: *SizeInputs, cap: usize): void ! RaiiColError {
    growVec(*s.widths, cap)?; growVec(*s.heights, cap)?; growVec(*s.active, cap)?;
}

/// Pre-reserves a `Shown` slab (`2 * cap` rows for live + exiting ghosts, base sidecars, and fields).
pub fn reserveShown(s: *Shown, cap: usize): void ! RaiiColError {
    const rows = cap *| 2;
    growVec(*s.id, rows)?; growVec(*s.kind, rows)?; growVec(*s.laid, rows)?; growVec(*s.presented, rows)?;
    growVec(*s.scales, rows)?; growVec(*s.scales_y, rows)?; growVec(*s.clip, rows)?; growVec(*s.clip_radii, rows)?;
    growVec(*s.alpha, rows)?; growVec(*s.state, rows)?; growVec(*s.style, rows)?; growVec(*s.exit_transition, rows)?;
    const base = WindowSidecarCaps.forCap(cap);
    growVec(*s.tags, base.tags)?; growVec(*s.clips, base.clips)?;
    growVec(*s.clip_slot_radii, base.clips)?; growVec(*s.surfaces, base.surfaces)?;
    growVec(*s.field_slides, reserveFloor(cap, 8, cap))?;
    growVec(*s.field_paints, reserveFloor(cap, 16, cap * 2))?;
    growBytes(*s.field_text, reserveFloor(cap, 512, cap * 16))?;
    s.ghost_cap = cap;
}

// ============================================================================
// Sidecar Bounds (`declClipBound`, `declFadeNeed`) & Geometric `ensureSidecars`
// ============================================================================

/// Conservative upper bound on appended `Shown.{clips, clip_slot_radii}` slots during
/// `paint_live` and `resolveTris`.
pub fn declClipBound(d: &Decl): usize {
    const raw = d.canvases.len +| d.strokes.len +| d.tris.len;
    if (raw <= 64) return raw;
    let n = d.canvases.len;
    const ccs = d.canvas_clip.asSlice();
    let i: usize = 0;
    while (i < ccs.len) : (i += 1) {
        if (!isNoClip(ccs[i])) n += 1;
    }
    let has_prev = false;
    let prev_node: u32 = NO_NODE;
    let prev_clip = Rect.zero();
    const tris = d.tris.asSlice();
    i = 0;
    while (i < tris.len) : (i += 1) {
        const ta = tris[i];
        if (!has_prev || ta.node != prev_node || !sameRectBits(ta.clip, prev_clip)) {
            n += 1;
            has_prev = true;
            prev_node = ta.node;
            prev_clip = ta.clip;
        }
    }
    return n;
}

/// Conservative upper bound on fade-exit payload counts emitted from live rows of `Decl`.
pub struct FadeNeed {
    texts: usize = 0,
    icons: usize = 0,
    images: usize = 0,
    bytes: usize = 0,

    fn isZero(): bool { return _.texts == 0 && _.icons == 0 && _.images == 0 && _.bytes == 0; }
}

fn findImageAtNode(d: &Decl, node: usize, cursor: *usize): bool {
    const imgs = d.images.asSlice();
    while (cursor.* < imgs.len && (imgs[cursor.*].node as usize) < node) {
        cursor.* += 1;
    }
    return cursor.* < imgs.len && (imgs[cursor.*].node as usize) == node;
}

fn isButtonFieldRow(d: &Decl, node: usize): bool {
    const marks = d.marks.asSlice();
    let i: usize = 0;
    while (i < marks.len) : (i += 1) {
        if ((marks[i].node as usize) == node && (marks[i].has_field_label || marks[i].multiline_field)) return true;
    }
    return false;
}

/// Conservative upper bound on `(fade_texts, fade_icons, fade_images, fade_bytes)` emitted from
/// live rows of `d`. Returns all zeros in `O(d.styles.len)` when no style sets `fade_exit`.
pub fn declFadeNeed(d: &Decl): FadeNeed {
    let any_fade = false;
    const styles = d.styles.asSlice();
    let si: usize = 0;
    while (si < styles.len) : (si += 1) {
        if (styles[si].fade_exit) {
            any_fade = true;
            break;
        }
    }
    if (!any_fade) return FadeNeed{};
    let need = FadeNeed{};
    let img_ix: usize = 0;
    let fade_end: usize = 0;
    const n = d.len();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const st_idx: usize = d.style.buf[i] as usize;
        const st = if (st_idx < styles.len) styles[st_idx] else styles[0];
        if (st.fade_exit || i < fade_end) {
            if (!st.snap_children) {
                const e: usize = d.end_idx.buf[i] as usize;
                if (e > fade_end) fade_end = e;
            }
            const tl: usize = d.text_len.buf[i] as usize;
            switch (d.kind.buf[i]) {
                .Text => {
                    if (tl > 0) {
                        need.texts += 1;
                        need.bytes = need.bytes +| tl;
                    }
                },
                .Button => {
                    if (tl > 0 || isButtonFieldRow(d, i)) {
                        need.texts += 1;
                        need.bytes = need.bytes +| tl;
                    }
                },
                .Icon => {
                    if (tl > 0) {
                        need.icons += 1;
                        need.bytes = need.bytes +| tl;
                    }
                },
                .Spacer => {
                    if (findImageAtNode(d, i, *img_ix)) need.images += 1;
                },
                else => {},
            }
        }
    }
    return need;
}

fn growSidecarPair(
    a: auto, b: auto, need: usize, floor: usize, cap: *usize,
): bool ! RaiiColError {
    if (need <= cap.*) return false;
    const next = nextPow2From(floor, need);
    growVec(a, next)?;
    growVec(b, next)?;
    cap.* = next;
    return true;
}

/// Reserves both `Decl` buffers (`primary` and `other`) and both rotating `Shown` buffers
/// (`shown` and `prev`) geometrically for `primary`'s actual sidecar counts, updating `caps`.
/// Returns `true` if any buffer grew (0 allocations on warm frames when counts fit in `caps`).
pub fn ensureSidecars(
    primary: *Decl,
    other: *Decl,
    shown: *Shown,
    prev: *Shown,
    caps: *WindowSidecarCaps,
): bool ! RaiiColError {
    let grew = false;
    const strokes = primary.strokes.len;
    const canvases = primary.canvases.len;
    const tris = primary.tris.len;
    const paints = primary.paints.len;
    const paint_texts = primary.paint_texts.len;
    const tags = primary.shares.len;
    const surfaces = primary.surfaces.len;

    if (strokes > caps.strokes) {
        const next = nextPow2From(STROKE_FLOOR, strokes);
        growVec(*primary.strokes, next)?;
        growVec(*primary.canvas_clip, next)?;
        growVec(*primary.drift, next)?;
        growVec(*other.strokes, next)?;
        growVec(*other.canvas_clip, next)?;
        growVec(*other.drift, next)?;
        growVec(*shown.live, next)?;
        growVec(*prev.live, next)?;
        caps.strokes = next;
        grew = true;
    }
    if (canvases > caps.canvases) {
        const next = nextPow2From(CANVAS_FLOOR, canvases);
        growVec(*primary.canvases, next)?;
        growVec(*other.canvases, next)?;
        growVec(*shown.lives, next)?;
        growVec(*prev.lives, next)?;
        caps.canvases = next;
        grew = true;
    }
    if (tris > caps.tris) {
        const next = nextPow2From(TRI_FLOOR, tris);
        growVec(*primary.tris, next)?;
        growVec(*other.tris, next)?;
        growVec(*shown.tris, next)?;
        growVec(*prev.tris, next)?;
        growVec(*shown.tri_nodes, next)?;
        growVec(*prev.tri_nodes, next)?;
        caps.tris = next;
        grew = true;
    }
    if (growSidecarPair(*primary.paints, *other.paints, paints, PAINT_FLOOR, *caps.paints)?) grew = true;
    if (growSidecarPair(*primary.paint_texts, *other.paint_texts, paint_texts, PAINT_FLOOR, *caps.paint_texts)?) grew = true;
    if (growSidecarPair(*shown.tags, *prev.tags, tags, TAG_FLOOR, *caps.tags)?) grew = true;
    if (growSidecarPair(*shown.surfaces, *prev.surfaces, surfaces, SURFACE_FLOOR, *caps.surfaces)?) grew = true;

    if (canvases > 0 || strokes > 0 || tris > 0) {
        const raw_clips = canvases +| strokes +| tris;
        if (raw_clips > caps.clips) {
            const clips = declClipBound(primary);
            if (clips > caps.clips) {
                const next = nextPow2From(CLIP_FLOOR, clips);
                growVec(*shown.clips, next)?;
                growVec(*shown.clip_slot_radii, next)?;
                growVec(*prev.clips, next)?;
                growVec(*prev.clip_slot_radii, next)?;
                caps.clips = next;
                grew = true;
            }
        }
    }

    const live_f = declFadeNeed(primary);
    const prev_ft = if (shown.fade_texts.len > prev.fade_texts.len) shown.fade_texts.len else prev.fade_texts.len;
    const prev_fi = if (shown.fade_icons.len > prev.fade_icons.len) shown.fade_icons.len else prev.fade_icons.len;
    const prev_fim = if (shown.fade_images.len > prev.fade_images.len) shown.fade_images.len else prev.fade_images.len;
    const prev_fb = if (shown.fade_bytes.len > prev.fade_bytes.len) shown.fade_bytes.len else prev.fade_bytes.len;
    const has_fade_text = live_f.texts > 0 || prev_ft > 0 || shown.fade_exit_count > 0 || prev.fade_exit_count > 0;
    const max_field_text = if (shown.field_text.len > prev.field_text.len) shown.field_text.len else prev.field_text.len;
    const preedit_fb: usize = if (has_fade_text) max_field_text else 0;
    const preedit_ft: usize = if (preedit_fb > 0) 1 else 0;

    // Pre-warm 2x live + prev so an immediate full-tree exit wave stays allocation-free.
    const need_ft = live_f.texts +| live_f.texts +| prev_ft +| preedit_ft;
    const need_fi = live_f.icons +| live_f.icons +| prev_fi;
    const need_fim = live_f.images +| live_f.images +| prev_fim;
    const need_fb = live_f.bytes +| live_f.bytes +| prev_fb +| preedit_fb;

    if (need_ft > shown.fade_texts_cap || need_ft > prev.fade_texts_cap) {
        const next = nextPow2From(FADE_TEXT_FLOOR, need_ft);
        if (next > shown.fade_texts_cap) { growVec(*shown.fade_texts, next)?; shown.fade_texts_cap = next; }
        if (next > prev.fade_texts_cap) { growVec(*prev.fade_texts, next)?; prev.fade_texts_cap = next; }
        grew = true;
    }
    if (need_fi > shown.fade_icons_cap || need_fi > prev.fade_icons_cap) {
        const next = nextPow2From(FADE_ICON_FLOOR, need_fi);
        if (next > shown.fade_icons_cap) { growVec(*shown.fade_icons, next)?; shown.fade_icons_cap = next; }
        if (next > prev.fade_icons_cap) { growVec(*prev.fade_icons, next)?; prev.fade_icons_cap = next; }
        grew = true;
    }
    if (need_fim > shown.fade_images_cap || need_fim > prev.fade_images_cap) {
        const next = nextPow2From(FADE_ICON_FLOOR, need_fim);
        if (next > shown.fade_images_cap) { growVec(*shown.fade_images, next)?; shown.fade_images_cap = next; }
        if (next > prev.fade_images_cap) { growVec(*prev.fade_images, next)?; prev.fade_images_cap = next; }
        grew = true;
    }
    if (need_fb > shown.fade_bytes_cap || need_fb > prev.fade_bytes_cap) {
        const next = nextPow2From(FADE_BYTE_FLOOR, need_fb);
        if (next > shown.fade_bytes_cap) { growBytes(*shown.fade_bytes, next)?; shown.fade_bytes_cap = next; }
        if (next > prev.fade_bytes_cap) { growBytes(*prev.fade_bytes, next)?; prev.fade_bytes_cap = next; }
        grew = true;
    }
    if (need_ft > 0 || need_fi > 0 || need_fim > 0) {
        const max_gc = if (shown.ghost_cap > prev.ghost_cap) shown.ghost_cap else prev.ghost_cap;
        const need_gp = if (max_gc > primary.len()) max_gc else primary.len();
        if (need_gp > shown.ghost_payload_cap || need_gp > prev.ghost_payload_cap) {
            const next = nextPow2From(FADE_TEXT_FLOOR, need_gp);
            if (next > shown.ghost_payload_cap) { growVec(*shown.ghost_payload, next)?; shown.ghost_payload_cap = next; }
            if (next > prev.ghost_payload_cap) { growVec(*prev.ghost_payload, next)?; prev.ghost_payload_cap = next; }
            grew = true;
        }
    }
    return grew;
}

// ============================================================================
// Motion Tracks, Scroll Ephemera & Auxiliary Slabs Reservation
// ============================================================================

pub fn reserveScrollEphemera(e: *ScrollEphemera, cap: usize): void ! RaiiColError {
    const sc = reserveFloor(cap, SCROLL_RESERVE, cap);
    growVec(*e.entries, sc)?;
}

pub fn reserveIdIndex(alloc: std.mem.Allocator, ix: *IdIndex, ids: []const Id, cap: usize): void ! RaiiColError {
    if (tableSize(cap) <= ix.slots.len) return;
    let fresh = IdIndex.init(alloc, cap)?;
    let ok = false;
    defer if (!ok) fresh.~init();
    if (ids.len > 0) fresh.fill(ids)?;
    ok = true;
    ix.*.~init();
    ix.* = move fresh;
}

/// Ensures `t.items` holds at least `track_cap` entries and `t.keyed` stays at <= 50% load,
/// preserving live tracks. Allocates nothing when both already meet `track_cap`.
pub fn reserveTrackSlots(alloc: std.mem.Allocator, t: *Tracks, track_cap: usize): void ! RaiiColError {
    if (track_cap > t.items_cap) {
        growVec(*t.items, track_cap)?;
        t.items_cap = track_cap;
    }
    const size = tableSize(track_cap);
    if (size > t.keyed.slots.len) {
        let fresh_k = IdIndex.init(alloc, track_cap)?;
        t.keyed.~init();
        t.keyed = move fresh_k;
        t.reindexInPlace();
    }
}

/// Pre-reserves `Tracks` working tables for a tree of `cap` nodes while keeping track slots
/// decoupled (`INITIAL_TRACK_CAP`) until animated frames grow via `ensureTrackCapacity`.
pub fn reserveTracks(alloc: std.mem.Allocator, t: *Tracks, cap: usize): void ! RaiiColError {
    const min_tracks: usize = if (cap == 0) 0 else INITIAL_TRACK_CAP;
    reserveTrackSlots(alloc, t, min_tracks)?;
    growVec(*t.handoffs, reserveFloor(cap, 16, cap * 2))?;
    const was_cap = cap *| 2;
    if (tableSize(was_cap) > t.was.slots.len) {
        let fw = IdIndex.init(alloc, was_cap)?;
        t.was.~init();
        t.was = move fw;
    }
    if (tableSize(cap) > t.now.slots.len) {
        let fn_ix = IdIndex.init(alloc, cap)?;
        t.now.~init();
        t.now = move fn_ix;
    }
    growVec(*t.dups, cap)?;
    growVec(*t.morph.samples, cap)?;
    growVec(*t.morph.rows, cap)?;
}

/// Ensures `t.items` and `t.keyed` cover every track `startTracks` / `resumeRow` / `keepGhosts`
/// can insert during `kind`, without multiplying un-animated live nodes.
pub fn ensureTrackCapacity(
    alloc: std.mem.Allocator,
    t: *Tracks,
    d: &Decl,
    prev: &Shown,
    kind: FrameKind,
): bool ! RaiiColError {
    const cur = t.items.len;
    let add: usize = 0;
    if (t.morph.pending) {
        add = add +| (t.morph.samples.len *| 13);
    }
    let is_msg = false;
    switch (kind) {
        .Rebuild c => { if (c == Cause.Msg) is_msg = true; },
        else => {},
    }
    const prev_live: usize = prev.exiting_from as usize;
    const prev_has_ghosts = prev.id.len > prev_live;
    const instant = t.pref == MotionPref.Instant && cur == 0 && t.handoffs.len == 0 && !prev_has_ghosts && !t.sizing;

    if (is_msg && !instant) {
        if (!t.morph.pending && (t.pref == MotionPref.Full || t.sizing)) {
            add = add +| (d.sprung.len *| 2);
        }
        if (!t.morph.pending) {
            if (prev.tags.len > 0 && d.shares.len > 0) {
                add = add +| d.shares.len;
            }
            let any_style_motion = false;
            const styles = d.styles.asSlice();
            let si: usize = 0;
            while (si < styles.len) : (si += 1) {
                const st = styles[si];
                let is_snap = false;
                let is_curve = false;
                switch (st.transition) {
                    .Snap => is_snap = true,
                    .Curve => is_curve = true,
                    else => {},
                }
                if (!is_snap && (st.animate || is_curve || st.fade_enter || st.enter_dy != 0.0)) {
                    any_style_motion = true;
                    break;
                }
            }
            if (any_style_motion) {
                let i: usize = 0;
                while (i < d.len()) : (i += 1) {
                    const st = d.styleOf(i);
                    let is_snap = false;
                    let is_curve = false;
                    switch (st.transition) {
                        .Snap => is_snap = true,
                        .Curve => is_curve = true,
                        else => {},
                    }
                    if (!is_snap) {
                        if (st.animate || is_curve) {
                            add = add +| OPTED_NODE_LANE_COUNT;
                        } else {
                            if (st.fade_enter) add = add +| 1;
                            if (st.enter_dy != 0.0) add = add +| 1;
                        }
                    }
                }
            }
            if (prev_has_ghosts) {
                t.now.fill(d.id.asSlice())?;
                let j = prev_live;
                while (j < prev.id.len) : (j += 1) {
                    const id = prev.id.buf[j];
                    if (row := t.now.find(d.id.asSlice(), id)) {
                        const next = d.styleOf(row);
                        let skip = next.animate;
                        switch (next.transition) {
                            .Curve, .Snap => skip = true,
                            else => {},
                        }
                        if (!skip) add = add +| OPTED_NODE_LANE_COUNT;
                    }
                }
            }
        }
        if (t.pref != MotionPref.Instant) {
            add = add +| prev.fade_exit_count;
        }
    }
    const need = cur +| add;
    if (need <= t.items_cap && need <= t.keyed.slots.len / 2) return false;
    reserveTrackSlots(alloc, t, nextPow2From(INITIAL_TRACK_CAP, need))?;
    return true;
}

// ============================================================================
// Spare Capacity Trimming (`trimTracks`, `trimSidecars`)
// ============================================================================

pub enum DraftTrim: u8 { Keep = 0, Reset = 1 }

pub fn trimTarget(floor: usize, need: usize, base: usize): usize {
    if (need == 0) return base;
    const p2 = nextPow2From(floor, need);
    return if (base > p2) base else p2;
}

pub fn shrinkCopyVec(alloc: std.mem.Allocator, v: auto, target: usize): void ! RaiiColError {
    const VecType = @TypeOf(v.*);
    const n = v.len;
    const cap = if (target > n) target else n;
    if (cap == 0) {
        v.*.~init();
        v.* = VecType.init(alloc);
        return;
    }
    let fresh = VecType.init(alloc);
    let ok = false;
    defer if (!ok) fresh.~init();
    fresh.reserve(cap)?;
    const src = v.asSlice();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        fresh.appendAssumeCapacity(src[i]);
    }
    ok = true;
    v.*.~init();
    v.* = move fresh;
}

pub fn shrinkCopyBytes(alloc: std.mem.Allocator, b: *OwnedBytes, target: usize): void ! RaiiColError {
    const n = b.len;
    const cap = if (target > n) target else n;
    if (cap == 0) {
        b.*.~init();
        b.* = OwnedBytes.init(alloc);
        return;
    }
    let fresh = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) fresh.~init();
    fresh.reserve(cap)?;
    if (n > 0) fresh.appendSlice(b.asSlice())?;
    ok = true;
    b.*.~init();
    b.* = move fresh;
}

pub fn resetVec(alloc: std.mem.Allocator, v: auto, target: usize): void ! RaiiColError {
    const VecType = @TypeOf(v.*);
    let fresh = VecType.init(alloc);
    let ok = false;
    defer if (!ok) fresh.~init();
    if (target > 0) fresh.reserve(target)?;
    ok = true;
    v.*.~init();
    v.* = move fresh;
}

pub fn resetBytes(alloc: std.mem.Allocator, b: *OwnedBytes, target: usize): void ! RaiiColError {
    let fresh = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) fresh.~init();
    if (target > 0) fresh.reserve(target)?;
    ok = true;
    b.*.~init();
    b.* = move fresh;
}

fn trimDraftVec(alloc: std.mem.Allocator, v: auto, mode: DraftTrim, target: usize): void ! RaiiColError {
    switch (mode) {
        .Keep => shrinkCopyVec(alloc, v, target)?,
        .Reset => resetVec(alloc, v, target)?,
    }
}

fn trimDeclPair(
    alloc: std.mem.Allocator,
    live: auto,
    draft: auto,
    mode: DraftTrim,
    floor: usize,
    cap: *usize,
): void ! RaiiColError {
    const d_len: usize = if (mode == DraftTrim.Keep) draft.len else 0;
    const need = if (live.len > d_len) live.len else d_len;
    const target = trimTarget(floor, need, 0);
    if (cap.* <= target) return;
    shrinkCopyVec(alloc, live, target)?;
    trimDraftVec(alloc, draft, mode, target)?;
    cap.* = target;
}

fn trimShownPair(
    alloc: std.mem.Allocator,
    shown_v: auto,
    prev_v: auto,
    need: usize,
    floor: usize,
    base: usize,
    cap: *usize,
): void ! RaiiColError {
    const target = trimTarget(floor, need, base);
    if (cap.* <= target) return;
    shrinkCopyVec(alloc, shown_v, target)?;
    resetVec(alloc, prev_v, target)?;
    cap.* = target;
}

/// Shrinks `Tracks.items` and `Tracks.keyed` down to `INITIAL_TRACK_CAP` (or `0` when `allow_zero`
/// and empty), preserving all live tracks.
pub fn trimTracks(alloc: std.mem.Allocator, t: *Tracks, allow_zero: bool): void ! RaiiColError {
    const live = t.items.len;
    const target: usize = if (allow_zero && live == 0) 0
        else if (live <= INITIAL_TRACK_CAP) INITIAL_TRACK_CAP
        else nextPow2From(INITIAL_TRACK_CAP, live);
    if (t.items_cap > target) {
        shrinkCopyVec(alloc, *t.items, target)?;
        t.items_cap = target;
    }
    const want_slots = tableSize(target);
    if (t.keyed.slots.len > want_slots) {
        let fk = IdIndex.init(alloc, target)?;
        t.keyed.~init();
        t.keyed = move fk;
        t.reindexInPlace();
    }
}

/// Releases spare backing storage across both `Decl` buffers and both rotating `Shown` buffers
/// while preserving every surviving live row, staged draft, and active fade-exit ghost payload.
pub fn trimSidecars(
    alloc: std.mem.Allocator,
    v_decl: *Decl,
    d_decl: *Decl,
    staged: bool,
    shown: *Shown,
    prev: *Shown,
    ghost_cap: usize,
    caps: *WindowSidecarCaps,
): void ! RaiiColError {
    if (!staged) {
        d_decl.strokes.clearRetainingCapacity();
        d_decl.canvas_clip.clearRetainingCapacity();
        d_decl.drift.clearRetainingCapacity();
        d_decl.canvases.clearRetainingCapacity();
        d_decl.tris.clearRetainingCapacity();
        d_decl.paints.clearRetainingCapacity();
        d_decl.paint_texts.clearRetainingCapacity();
    }
    const mode: DraftTrim = if (staged) DraftTrim.Keep else DraftTrim.Reset;

    // 1. Strokes / canvas_clip / drift / shown.live
    const d_s0 = if (d_decl.canvas_clip.len > d_decl.drift.len) d_decl.canvas_clip.len else d_decl.drift.len;
    const d_strokes: usize = if (staged) (if (d_decl.strokes.len > d_s0) d_decl.strokes.len else d_s0) else 0;
    const v_s0 = if (v_decl.canvas_clip.len > v_decl.drift.len) v_decl.canvas_clip.len else v_decl.drift.len;
    const v_strokes = if (v_decl.strokes.len > v_s0) v_decl.strokes.len else v_s0;
    const m_strokes = if (v_strokes > d_strokes) v_strokes else d_strokes;
    const need_strokes = if (m_strokes > shown.live.len) m_strokes else shown.live.len;
    const target_strokes = trimTarget(STROKE_FLOOR, need_strokes, 0);
    if (caps.strokes > target_strokes) {
        shrinkCopyVec(alloc, *v_decl.strokes, target_strokes)?;
        shrinkCopyVec(alloc, *v_decl.canvas_clip, target_strokes)?;
        shrinkCopyVec(alloc, *v_decl.drift, target_strokes)?;
        trimDraftVec(alloc, *d_decl.strokes, mode, target_strokes)?;
        trimDraftVec(alloc, *d_decl.canvas_clip, mode, target_strokes)?;
        trimDraftVec(alloc, *d_decl.drift, mode, target_strokes)?;
        shrinkCopyVec(alloc, *shown.live, target_strokes)?;
        resetVec(alloc, *prev.live, target_strokes)?;
        caps.strokes = target_strokes;
    }

    // 2. Canvases / shown.lives
    const d_canvases: usize = if (staged) d_decl.canvases.len else 0;
    const m_canv = if (v_decl.canvases.len > d_canvases) v_decl.canvases.len else d_canvases;
    const need_canvases = if (m_canv > shown.lives.len) m_canv else shown.lives.len;
    const target_canvases = trimTarget(CANVAS_FLOOR, need_canvases, 0);
    if (caps.canvases > target_canvases) {
        shrinkCopyVec(alloc, *v_decl.canvases, target_canvases)?;
        trimDraftVec(alloc, *d_decl.canvases, mode, target_canvases)?;
        shrinkCopyVec(alloc, *shown.lives, target_canvases)?;
        resetVec(alloc, *prev.lives, target_canvases)?;
        caps.canvases = target_canvases;
    }

    // 3. Triangles / tri_nodes
    const d_tris: usize = if (staged) d_decl.tris.len else 0;
    const m_t0 = if (v_decl.tris.len > d_tris) v_decl.tris.len else d_tris;
    const s_t0 = if (shown.tris.len > shown.tri_nodes.len) shown.tris.len else shown.tri_nodes.len;
    const need_tris = if (m_t0 > s_t0) m_t0 else s_t0;
    const target_tris = trimTarget(TRI_FLOOR, need_tris, 0);
    if (caps.tris > target_tris) {
        shrinkCopyVec(alloc, *v_decl.tris, target_tris)?;
        trimDraftVec(alloc, *d_decl.tris, mode, target_tris)?;
        shrinkCopyVec(alloc, *shown.tris, target_tris)?;
        resetVec(alloc, *prev.tris, target_tris)?;
        shrinkCopyVec(alloc, *shown.tri_nodes, target_tris)?;
        resetVec(alloc, *prev.tri_nodes, target_tris)?;
        caps.tris = target_tris;
    }

    // 4. Paints & paint_texts
    trimDeclPair(alloc, *v_decl.paints, *d_decl.paints, mode, PAINT_FLOOR, *caps.paints)?;
    trimDeclPair(alloc, *v_decl.paint_texts, *d_decl.paint_texts, mode, PAINT_FLOOR, *caps.paint_texts)?;

    // 5. Base-floored Shown sidecars (tags, clips, surfaces)
    const base = WindowSidecarCaps.forCap(ghost_cap);
    if (caps.tags > base.tags) {
        const d_tags: usize = if (staged) d_decl.shares.len else 0;
        const m_tg = if (v_decl.shares.len > d_tags) v_decl.shares.len else d_tags;
        const need_tags = if (m_tg > shown.tags.len) m_tg else shown.tags.len;
        trimShownPair(alloc, *shown.tags, *prev.tags, need_tags, TAG_FLOOR, base.tags, *caps.tags)?;
    }

    if (caps.clips > base.clips) {
        const v_clips = declClipBound(v_decl);
        const d_clips: usize = if (staged) declClipBound(d_decl) else 0;
        const s_clips = if (shown.clips.len > shown.clip_slot_radii.len) shown.clips.len else shown.clip_slot_radii.len;
        const m_cl = if (v_clips > d_clips) v_clips else d_clips;
        const need_clips = if (m_cl > s_clips) m_cl else s_clips;
        const target_clips = trimTarget(CLIP_FLOOR, need_clips, base.clips);
        if (caps.clips > target_clips) {
            shrinkCopyVec(alloc, *shown.clips, target_clips)?;
            shrinkCopyVec(alloc, *shown.clip_slot_radii, target_clips)?;
            resetVec(alloc, *prev.clips, target_clips)?;
            resetVec(alloc, *prev.clip_slot_radii, target_clips)?;
            caps.clips = target_clips;
        }
    }

    if (caps.surfaces > base.surfaces) {
        const d_surf: usize = if (staged) d_decl.surfaces.len else 0;
        const m_sf = if (v_decl.surfaces.len > d_surf) v_decl.surfaces.len else d_surf;
        const need_surf = if (m_sf > shown.surfaces.len) m_sf else shown.surfaces.len;
        trimShownPair(alloc, *shown.surfaces, *prev.surfaces, need_surf, SURFACE_FLOOR, base.surfaces, *caps.surfaces)?;
    }

    // 6. Fade-exit ghost payload buffers
    const need_ft = shown.fade_texts.len;
    const target_ft: usize = if (need_ft == 0) 0 else nextPow2From(FADE_TEXT_FLOOR, need_ft);
    if (shown.fade_texts_cap > target_ft || prev.fade_texts_cap > target_ft) {
        shrinkCopyVec(alloc, *shown.fade_texts, target_ft)?;
        shown.fade_texts_cap = target_ft;
        resetVec(alloc, *prev.fade_texts, target_ft)?;
        prev.fade_texts_cap = target_ft;
    }

    const need_fi = shown.fade_icons.len;
    const target_fi: usize = if (need_fi == 0) 0 else nextPow2From(FADE_ICON_FLOOR, need_fi);
    if (shown.fade_icons_cap > target_fi || prev.fade_icons_cap > target_fi) {
        shrinkCopyVec(alloc, *shown.fade_icons, target_fi)?;
        shown.fade_icons_cap = target_fi;
        resetVec(alloc, *prev.fade_icons, target_fi)?;
        prev.fade_icons_cap = target_fi;
    }

    const need_fim = shown.fade_images.len;
    const target_fim: usize = if (need_fim == 0) 0 else nextPow2From(FADE_ICON_FLOOR, need_fim);
    if (shown.fade_images_cap > target_fim || prev.fade_images_cap > target_fim) {
        shrinkCopyVec(alloc, *shown.fade_images, target_fim)?;
        shown.fade_images_cap = target_fim;
        resetVec(alloc, *prev.fade_images, target_fim)?;
        prev.fade_images_cap = target_fim;
    }

    const need_fb: usize = if (need_ft > 0 || need_fi > 0) (shown.fade_bytes.len +| shown.field_text.len) else 0;
    const target_fb: usize = if (need_fb == 0) 0 else nextPow2From(FADE_BYTE_FLOOR, need_fb);
    if (shown.fade_bytes_cap > target_fb || prev.fade_bytes_cap > target_fb) {
        shrinkCopyBytes(alloc, *shown.fade_bytes, target_fb)?;
        shown.fade_bytes_cap = target_fb;
        resetBytes(alloc, *prev.fade_bytes, target_fb)?;
        prev.fade_bytes_cap = target_fb;
    }

    const shown_ex: usize = shown.exiting_from as usize;
    const prev_ex: usize = prev.exiting_from as usize;
    const shown_ghosts: usize = if (shown.id.len > shown_ex) shown.id.len - shown_ex else 0;
    const prev_ghosts: usize = if (prev.id.len > prev_ex) prev.id.len - prev_ex else 0;
    const active_ghosts = if (shown_ghosts > prev_ghosts) shown_ghosts else prev_ghosts;
    const need_gp: usize = if (need_ft > 0 || need_fi > 0 || need_fim > 0)
        (if (shown.ghost_payload.len > active_ghosts) shown.ghost_payload.len else active_ghosts)
    else 0;
    const target_gp: usize = if (need_gp == 0) 0 else nextPow2From(FADE_TEXT_FLOOR, need_gp);
    if (shown.ghost_payload_cap > target_gp || prev.ghost_payload_cap > target_gp) {
        shrinkCopyVec(alloc, *shown.ghost_payload, target_gp)?;
        shown.ghost_payload_cap = target_gp;
        resetVec(alloc, *prev.ghost_payload, target_gp)?;
        prev.ghost_payload_cap = target_gp;
    }
}

// ============================================================================
// Pre-Reserved Slabs for Accessibility, Membership & Frame Routing Data
// ============================================================================

/// Pre-reserved semantic accessibility slab matching `reserve_sem_tree` / `reserve_access`.
pub struct AccessReserveSlab {
    curr_ids: ManagedVec<Id>,
    was_ids: ManagedVec<Id>,
    curr_bytes: OwnedBytes,
    was_bytes: OwnedBytes,
    curr_index: IdIndex,
    was_index: IdIndex,
    seat: ManagedVec<u32>,

    static fn init(alloc: std.mem.Allocator, cap: usize): AccessReserveSlab ! RaiiColError {
        let curr_ix = IdIndex.init(alloc, cap)?;
        let ok_c = false; defer if (!ok_c) curr_ix.~init();
        let was_ix = IdIndex.init(alloc, cap)?;
        let ok_w = false; defer if (!ok_w) was_ix.~init();
        let s = AccessReserveSlab{
            curr_ids: ManagedVec<Id>.init(alloc),
            was_ids: ManagedVec<Id>.init(alloc),
            curr_bytes: OwnedBytes.init(alloc),
            was_bytes: OwnedBytes.init(alloc),
            curr_index: move curr_ix,
            was_index: move was_ix,
            seat: ManagedVec<u32>.init(alloc),
        };
        ok_c = true; ok_w = true;
        let ok = false; defer if (!ok) s.~init();
        s.reserve(alloc, cap)?;
        ok = true;
        return s;
    }

    fn reserve(*_, alloc: std.mem.Allocator, cap: usize): void ! RaiiColError {
        growVec(*_.curr_ids, cap)?;
        growVec(*_.was_ids, cap)?;
        growBytes(*_.curr_bytes, cap * 16 + 256)?;
        growBytes(*_.was_bytes, cap * 16 + 256)?;
        reserveIdIndex(alloc, *_.curr_index, _.curr_ids.asSlice(), cap)?;
        reserveIdIndex(alloc, *_.was_index, _.was_ids.asSlice(), cap)?;
        growVec(*_.seat, cap)?;
    }

    fn deinit(*_) {
        _.curr_ids.deinit(); _.was_ids.deinit();
        _.curr_bytes.deinit(); _.was_bytes.deinit();
        _.curr_index.deinit(); _.was_index.deinit();
        _.seat.deinit();
    }
    ~init() { _.deinit(); }
}

/// Pre-reserved routing membership & per-frame hit/input slab matching `reserve_membership`
/// and `reserve_frame_data`.
pub struct RoutingReserveSlab {
    live: ManagedVec<u32>,
    shortcuts: ManagedVec<u32>,
    flags: ManagedVec<u8>,
    tabs: ManagedVec<u32>,
    scrolls: ManagedVec<u32>,
    editors: ManagedVec<u32>,
    fields: ManagedVec<u32>,
    drags: ManagedVec<u32>,
    inputs: ManagedVec<u32>,
    keys: ManagedVec<u32>,
    occluded: ManagedVec<u8>,
    ids: ManagedVec<Id>,
    index: IdIndex,

    static fn init(alloc: std.mem.Allocator, cap: usize): RoutingReserveSlab ! RaiiColError {
        const id_cap = reserveFloor(cap, 32, cap);
        let ix = IdIndex.init(alloc, id_cap)?;
        let ok_ix = false; defer if (!ok_ix) ix.~init();
        let r = RoutingReserveSlab{
            live: ManagedVec<u32>.init(alloc), shortcuts: ManagedVec<u32>.init(alloc),
            flags: ManagedVec<u8>.init(alloc), tabs: ManagedVec<u32>.init(alloc),
            scrolls: ManagedVec<u32>.init(alloc), editors: ManagedVec<u32>.init(alloc),
            fields: ManagedVec<u32>.init(alloc), drags: ManagedVec<u32>.init(alloc),
            inputs: ManagedVec<u32>.init(alloc), keys: ManagedVec<u32>.init(alloc),
            occluded: ManagedVec<u8>.init(alloc), ids: ManagedVec<Id>.init(alloc),
            index: move ix,
        };
        ok_ix = true;
        let ok = false; defer if (!ok) r.~init();
        r.reserve(alloc, cap)?;
        ok = true;
        return r;
    }

    fn reserve(*_, alloc: std.mem.Allocator, cap: usize): void ! RaiiColError {
        const id_cap = reserveFloor(cap, 32, cap);
        growVec(*_.live, cap)?;
        growVec(*_.shortcuts, id_cap)?;
        growVec(*_.flags, cap)?;
        growVec(*_.tabs, cap)?;
        growVec(*_.scrolls, cap)?;
        growVec(*_.editors, cap)?;
        growVec(*_.fields, cap)?;
        growVec(*_.drags, cap)?;
        growVec(*_.inputs, cap)?;
        growVec(*_.keys, frameKeysCap(cap))?;
        growVec(*_.occluded, cap)?;
        growVec(*_.ids, id_cap)?;
        reserveIdIndex(alloc, *_.index, _.ids.asSlice(), id_cap)?;
    }

    fn clear(*_) {
        _.live.clearRetainingCapacity(); _.shortcuts.clearRetainingCapacity();
        _.flags.clearRetainingCapacity(); _.tabs.clearRetainingCapacity();
        _.scrolls.clearRetainingCapacity(); _.editors.clearRetainingCapacity();
        _.fields.clearRetainingCapacity(); _.drags.clearRetainingCapacity();
        _.inputs.clearRetainingCapacity(); _.keys.clearRetainingCapacity();
        _.occluded.clearRetainingCapacity(); _.ids.clearRetainingCapacity();
        _.index.clearSlots();
    }

    fn deinit(*_) {
        _.live.deinit(); _.shortcuts.deinit(); _.flags.deinit(); _.tabs.deinit();
        _.scrolls.deinit(); _.editors.deinit(); _.fields.deinit(); _.drags.deinit();
        _.inputs.deinit(); _.keys.deinit(); _.occluded.deinit(); _.ids.deinit();
        _.index.deinit();
    }
    ~init() { _.deinit(); }
}
