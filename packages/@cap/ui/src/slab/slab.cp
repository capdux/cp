// Origin: Ported from _ref/blood/pkg/ui/slab/slab.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// 4-phase Retained Slab engine (`Decl`, `Laid`, `Shown`, `Projected`, `SlabFrame`):
// Phase 1 (`Build`) writes `Decl`; Phase 2 (`Layout`) writes `Laid`; Phase 3 (`Paint`) writes
// `Shown` and `Projected`; Phase 4 (`Present`) reads only. Every column group clears retaining
// capacity so warm frames perform zero heap reallocations. Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    Color, CornerRadii, Id, ImageId, LiveAt, NO_CLIP, NO_KEY, NO_NODE, Rect, StrokeInst, TriInst,
    absF32, clamp01, clipTo, emptyClip, finiteRect, isFiniteF32, isNoClip, minF32, nonnegF32,
    sameRectBits,
} from "../gpu/abi.cp";
import {
    CanvasDrift, CanvasRec, PaintAt, PaintTextAt, clipRoundedTo, innerClipBox, resolveCornerRadii,
    triInClip, triIsOverlay,
} from "../gpu/paint.cp";
import {
    BUTTON_PAD_X, BUTTON_PAD_Y, CELL_BUTTON_PAD_X, CELL_BUTTON_PAD_Y, CardSlot, EncodeDecl,
    FADE_TEXT_BACKDROP, FADE_TEXT_FIELD, FADE_TEXT_MULTILINE, FADE_TEXT_PLACEHOLDER, FIELD_PAD_Y,
    FOCUS, FadeIcon, FadeImage, FadeText, GridKindData, HOVER, IconAt, ImageAt, MAX_CARDS, Mark,
    NodeKind, PRESS, READ_ONLY, SCALE_XY_CAP, ScaleXyAnchor, ScaleXyOrigin, ScaleXySelf, TextSlide,
} from "../gpu/encodePrimitives.cp";
import {
    Align, BoxSpec, Font, GlyphMetrics, GridTrack, IconSpec, Insets, Justify, Overscroll, Size,
    Sizing, Style, Transition,
} from "../style.cp";
import { ImeCursor } from "../field/textField.cp";
import { HostText } from "../text/measureCache.cp";
import { ListAt } from "./fenwick.cp";

export {
    NodeKind, GridKindData, IconAt, ImageAt, Mark, TextSlide, FadeText, FadeIcon, FadeImage,
    CardSlot, ScaleXyAnchor, ScaleXySelf, ScaleXyOrigin, HOVER, PRESS, FOCUS, FADE_TEXT_FIELD,
    FADE_TEXT_MULTILINE, FADE_TEXT_BACKDROP, FADE_TEXT_PLACEHOLDER, MAX_CARDS, SCALE_XY_CAP,
    READ_ONLY, BUTTON_PAD_X, BUTTON_PAD_Y, FIELD_PAD_Y, CELL_BUTTON_PAD_X, CELL_BUTTON_PAD_Y,
};

// ============================================================================
// Constants, Hashing & Frame Phase / Cause / Kind Vocabulary
// ============================================================================

pub const NO_SLOT: u32 = 4294967295;
const MAX_TABLE_CAP: usize = 1 << 28;
const MAX_TABLE_SIZE: usize = 1 << 29;
pub const HOST_MEMO_MAX_BYTES: usize = 256;
pub const SURFACE_DELTA_EPS: f32 = 0.001;
const MAX_IMAGE_STAMP: u64 = std.math.maxInt(u64) - 1;

let g_image_stamp_counter: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

/// Mints a monotonic zero-allocation stamp shared by live `FadeImage` snapshots and host invalidation.
pub fn nextImageStamp(): u64 {
    const prev = g_image_stamp_counter.fetchAdd(1, .monotonic);
    return if (prev > MAX_IMAGE_STAMP) MAX_IMAGE_STAMP else prev;
}

/// Computes power-of-two open-addressed table size >= `2 * n` (floor 16).
pub fn tableSize(n: usize): usize {
    if (n >= MAX_TABLE_CAP) return MAX_TABLE_SIZE;
    const need = n * 2;
    let s: usize = 16;
    while (s < need) { s = s * 2; }
    return s;
}

/// Scaled sidecar reservation floor (0 when `cap == 0`).
@inline
pub fn subCap(cap: usize, floor: usize, scaled: usize): usize {
    if (cap == 0) return 0;
    return if (floor > scaled) floor else scaled;
}

@inline
fn mix64(v: u64): u64 {
    let x = v;
    x ^= x >> 30;
    x *%= 0xBF58_476D_1CE4_E5B9;
    x ^= x >> 27;
    x *%= 0x94D0_49BB_1331_11EB;
    return x ^ (x >> 31);
}

/// The four phases of a frame, in execution order.
pub enum FramePhase {
    Build,
    Layout,
    Paint,
    Present,
}

/// Why a frame runs `draw` again.
pub enum Cause {
    Open,
    Msg,
    Viewport,
    Motion,

    fn rank(): u8 {
        switch (_) {
            .Motion => return 0,
            .Viewport => return 1,
            .Msg => return 2,
            .Open => return 3,
        }
    }
}

/// How much of a frame runs: `Paint` re-commits layout, `Relayout` re-solves declaration at new
/// viewport size, `Rebuild` runs `draw`.
pub enum FrameKind {
    Idle,
    Paint,
    Relayout,
    Rebuild: Cause,

    static fn rebuild(c: Cause): FrameKind { return FrameKind{ .Rebuild = c }; }

    fn rank(): u8 {
        switch (_) {
            .Idle => return 0,
            .Paint => return 1,
            .Relayout => return 2,
            .Rebuild _ => return 3,
        }
    }

    fn isRebuildMsg(): bool {
        switch (_) {
            .Rebuild c => return c == Cause.Msg,
            else => return false,
        }
    }

    fn eql(other: FrameKind): bool {
        switch (_) {
            .Idle => switch (other) { .Idle => return true, else => return false },
            .Paint => switch (other) { .Paint => return true, else => return false },
            .Relayout => switch (other) { .Relayout => return true, else => return false },
            .Rebuild a => switch (other) { .Rebuild b => return a == b, else => return false },
        }
    }

    /// Joins two pending frame kinds; for two rebuilds, the higher-priority cause wins.
    static fn join(a: FrameKind, b: FrameKind): FrameKind {
        switch (a) {
            .Rebuild x => {
                switch (b) {
                    .Rebuild y => return if (y.rank() > x.rank()) b else a,
                    else => return a,
                }
            },
            else => return if (b.rank() > a.rank()) b else a,
        }
    }

    fn tagText(): string {
        switch (_) {
            .Idle => return "idle",
            .Paint => return "paint",
            .Relayout => return "relayout",
            .Rebuild c => {
                switch (c) {
                    .Open => return "rebuild:open",
                    .Msg => return "rebuild:msg",
                    .Viewport => return "rebuild:viewport",
                    .Motion => return "rebuild:motion",
                }
            },
        }
    }
}

/// True when a `fade_exit` node of kind `k` may spawn an exit ghost.
@inline
pub fn isGhostableKind(k: NodeKind): bool {
    switch (k) {
        .Spacer, .Surface _ => return false,
        else => return true,
    }
}

// ============================================================================
// Style Deduplication Index (Generation-Stamped Open Addressing)
// ============================================================================

pub struct StyleBucket {
    gen: u32 = 0,
    slot: u32 = 0,
}

/// Generation-stamped open-addressed style palette index supporting O(1) warm-frame reset
/// and private-tail in-place replacement without splitting probe chains.
pub struct StyleIndex {
    buckets: ManagedVec<StyleBucket>,
    gen: u32 = 0,
    tail_node: u32 = NO_SLOT,
    tail_bucket: usize = 0,

    static fn init(alloc: std.mem.Allocator, cap: usize): StyleIndex ! RaiiColError {
        const size = tableSize(cap);
        let buckets = ManagedVec<StyleBucket>.init(alloc);
        let ok = false;
        defer if (!ok) buckets.~init();
        buckets.reserve(size)?;
        let i: usize = 0;
        while (i < size) : (i += 1) { buckets.appendAssumeCapacity(StyleBucket{}); }
        let ix = StyleIndex{ buckets: move buckets };
        ix.reset();
        ok = true;
        return ix;
    }

    /// Resets the table in O(1) by advancing generation; slots only touch plain style slot 0.
    fn reset(*_) {
        if (_.gen == std.math.maxInt(u32)) {
            let i: usize = 0;
            while (i < _.buckets.len) : (i += 1) { _.buckets.buf[i].gen = 0; }
            _.gen = 0;
        }
        _.gen += 1;
        _.tail_node = NO_SLOT;
        _.tail_bucket = 0;
        if (_.buckets.len > 0) {
            const mask = _.buckets.len - 1;
            const home: usize = (mix64(Style.plain().hashBits()) as usize) & mask;
            _.buckets.buf[home] = StyleBucket{ gen: _.gen, slot: 0 };
        }
    }

    /// Probes for `s` in `styles`, returning either the matching bucket or the first vacant bucket.
    fn probe(styles: []const Style, s: Style): usize {
        const mask = _.buckets.len - 1;
        let b: usize = (mix64(s.hashBits()) as usize) & mask;
        while (true) {
            const found = _.buckets.buf[b];
            if (found.gen != _.gen || styles[found.slot as usize].eql(s)) return b;
            b = (b + 1) & mask;
        }
    }

    /// Rebuilds the table to `bucket_count` (power of two) and re-inserts `styles[1..]`.
    fn reindex(*_, bucket_count: usize, styles: []const Style): void ! RaiiColError {
        _.buckets.clearRetainingCapacity();
        _.buckets.reserve(bucket_count)?;
        let i: usize = 0;
        while (i < bucket_count) : (i += 1) { _.buckets.appendAssumeCapacity(StyleBucket{}); }
        _.reset();
        let s_idx: usize = 1;
        while (s_idx < styles.len) : (s_idx += 1) {
            const b = _.probe(styles, styles[s_idx]);
            _.buckets.buf[b] = StyleBucket{ gen: _.gen, slot: s_idx as u32 };
        }
    }

    fn grow(*_, styles: []const Style): void ! RaiiColError {
        const next_size = if (_.buckets.len == 0) 16 else _.buckets.len * 2;
        _.reindex(next_size, styles)?;
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.buckets.~init(); _.gen = 0; _.tail_node = NO_SLOT; _.tail_bucket = 0; }
}

// ============================================================================
// Auxiliary Declaration & Surface Records
// ============================================================================

/// Node `node` carries shared element handoff tag `tag`.
pub struct Share {
    node: u32 = 0,
    tag: Id = NO_KEY,
    fn eql(other: Share): bool { return _.node == other.node && _.tag.eql(other.tag); }
}

/// Declared native surface leaf attached to `node`.
pub struct SurfaceAt {
    node: u32 = 0,
    slot_id: u32 = 0,
    fn eql(other: SurfaceAt): bool { return _.node == other.node && _.slot_id == other.slot_id; }
}

/// Resolved placement of a hosted native surface slot in window points.
pub struct SurfacePlacement {
    slot_id: u32 = 0,
    rect: Rect = Rect{},
    radii: CornerRadii = CornerRadii{},
    clip: Rect = Rect{},
    visible: bool = false,
    overlay: bool = false,
}

/// One local-space `TriInst` attached to `node` in `Decl.tris`.
pub struct TriAt {
    node: u32 = 0,
    tri: TriInst,
    clip: Rect = Rect{},
}

/// Key binding declared during Phase 1 (`first match wins`).
pub struct KeyBind {
    key_code: u32 = 0,
    mods: u16 = 0,
    msg: u32 = 0,
    id: Id = NO_KEY,
    scope: Id = NO_KEY,
    owner: Id = NO_KEY,
}

/// Per-node non-uniform scale & child scale override (`Ephemera.set_scale_xy`).
pub struct ScaleXy {
    sx: f32 = 1.0,
    sy: f32 = 1.0,
    child_sx: f32 = 1.0,
    child_sy: f32 = 1.0,
    anchor_x: f32 = 0.5,
    anchor_y: f32 = 0.5,
}

/// Sidecar reservation capacities scaled from node capacity.
pub struct SidecarCaps {
    tags: usize = 0,
    clips: usize = 0,
    surfaces: usize = 0,

    static fn forCap(cap: usize): SidecarCaps {
        return SidecarCaps{
            tags: subCap(cap, 16, cap),
            clips: subCap(cap, 32, cap),
            surfaces: subCap(cap, 8, cap / 8),
        };
    }
}

// ============================================================================
// Layout Source & Per-Frame Host Text Probe Memo
// ============================================================================

/// Identifies which deterministic text backend produced a cached `MemoLayout`.
pub enum LayoutSource {
    Host: HostText,
    Outline: [4]u32,

    static fn outlineSignature(advance: f32, line: f32, ascent: f32, cap: f32): LayoutSource {
        const b0: u32 = @bitCast(advance);
        const b1: u32 = @bitCast(line);
        const b2: u32 = @bitCast(ascent);
        const b3: u32 = @bitCast(cap);
        const sig: [4]u32 = [b0, b1, b2, b3];
        return LayoutSource{ .Outline = sig };
    }

    fn eql(other: LayoutSource): bool {
        switch (_) {
            .Host a => {
                switch (other) {
                    .Host b => return a.handle == b.handle && a.fontset_rev == b.fontset_rev && a.fallback_adv == b.fallback_adv,
                    else => return false,
                }
            },
            .Outline a => {
                switch (other) {
                    .Outline b => return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3],
                    else => return false,
                }
            },
        }
    }
}

/// One sequential probe record stored in `HostMemo`.
pub struct HostMemoEntry {
    valid: bool = false,
    byte_off: u32 = 0,
    byte_len: u32 = 0,
    font_key: u32 = 0,
    font_pt_bits: u32 = 0,
    has_width: bool = false,
    width_bits: u32 = 0,
    ink: GlyphMetrics = GlyphMetrics{},
}

/// Sequential per-frame text probe cache attached to `Laid` so warm frames and `MemoLayout`
/// regions skip redundant host shaping calls in O(1).
pub struct HostMemo {
    entries: ManagedVec<HostMemoEntry>,
    bytes: OwnedBytes,
    next: usize = 0,
    limit: usize = 0,
    source: LayoutSource? = null,
    hits: u64 = 0,
    misses: u64 = 0,

    static fn init(alloc: std.mem.Allocator, cap: usize): HostMemo ! RaiiColError {
        let m = HostMemo{
            entries: ManagedVec<HostMemoEntry>.init(alloc),
            bytes: OwnedBytes.init(alloc),
        };
        let ok = false;
        defer if (!ok) m.~init();
        if (cap > 0) {
            m.entries.reserve(cap)?;
            m.bytes.reserve(subCap(cap, 256, cap * 16))?;
        }
        ok = true;
        return m;
    }

    fn openSource(*_, src: LayoutSource, max_probes: usize) {
        if (prev := _.source) {
            if (!prev.eql(src)) {
                _.entries.clearRetainingCapacity();
                _.bytes.clearRetainingCapacity();
            }
        }
        _.source = src;
        _.next = 0;
        _.limit = max_probes;
        _.hits = 0;
        _.misses = 0;
    }

    fn closeSource(*_) {
        _.next = 0;
        _.limit = 0;
    }

    fn activeSource(): LayoutSource? { return _.source; }

    fn find(*_, slot: usize, text: []const u8, font: Font, width: f32?): GlyphMetrics? {
        if (slot >= _.entries.len) return null;
        const e = _.entries.buf[slot];
        if (!e.valid || (e.byte_len as usize) != text.len) return null;
        const fkey = font.measureKey();
        const pt_bits: u32 = @bitCast(font.effectivePt());
        if (e.font_key != fkey || e.font_pt_bits != pt_bits) return null;
        if (w := width) {
            const w_bits: u32 = @bitCast(w);
            if (!e.has_width || e.width_bits != w_bits) return null;
        } else if (e.has_width) {
            return null;
        }
        const off: usize = e.byte_off as usize;
        const end: usize = off + text.len;
        if (end > _.bytes.len) return null;
        if (!std.mem.eql(u8, _.bytes.asSlice()[off..end], text)) return null;
        _.hits += 1;
        return e.ink;
    }

    fn record(*_, slot: usize, text: []const u8, font: Font, width: f32?, ink: GlyphMetrics): void ! RaiiColError {
        while (_.entries.len <= slot) {
            _.entries.push(HostMemoEntry{})?;
        }
        const off: u32 = _.bytes.len as u32;
        if (text.len > 0) _.bytes.appendSlice(text)?;
        const pt_bits: u32 = @bitCast(font.effectivePt());
        let has_w = false;
        let w_bits: u32 = 0;
        if (w := width) {
            has_w = true;
            w_bits = @bitCast(w);
        }
        _.entries.buf[slot] = HostMemoEntry{
            valid: true,
            byte_off: off,
            byte_len: text.len as u32,
            font_key: font.measureKey(),
            font_pt_bits: pt_bits,
            has_width: has_w,
            width_bits: w_bits,
            ink: ink,
        };
        _.misses += 1;
    }

    fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.bytes.clearRetainingCapacity();
        _.next = 0;
        _.limit = 0;
        _.source = null;
        _.hits = 0;
        _.misses = 0;
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.entries.~init(); _.bytes.~init(); _.next = 0; _.limit = 0; _.source = null; }
}

// ============================================================================
// Phase 1: Retained Pre-Order Declaration Slab (`Decl`)
// ============================================================================

/// Phase 1: what `draw` declared in pre-order. `end_idx[i]` is one past node `i`'s last
/// descendant, so direct children are `i + 1`, then `end_idx[child]` in turn. Every column
/// clears retaining capacity so warm frames perform zero heap allocations.
pub struct Decl {
    id: ManagedVec<Id>, kind: ManagedVec<NodeKind>, w: ManagedVec<Sizing>, h: ManagedVec<Sizing>,
    gap: ManagedVec<f32>, parent: ManagedVec<u32>, end_idx: ManagedVec<u32>, style: ManagedVec<u32>,
    justify: ManagedVec<Justify>, min_w: ManagedVec<f32>, max_w: ManagedVec<f32>,
    min_h: ManagedVec<f32>, max_h: ManagedVec<f32>, snap: ManagedVec<bool>, pad: ManagedVec<Insets>,
    msg: ManagedVec<u32?>, text_at: ManagedVec<u32>, text_len: ManagedVec<u32>, font: ManagedVec<Font>,
    bytes: OwnedBytes, tracks: ManagedVec<GridTrack>, lists: ManagedVec<ListAt>,
    shares: ManagedVec<Share>, marks: ManagedVec<Mark>, slides: ManagedVec<TextSlide>,
    live_boxes: ManagedVec<LiveAt>, paints: ManagedVec<PaintAt>, paint_texts: ManagedVec<PaintTextAt>,
    styles: ManagedVec<Style>, palette: StyleIndex, palette_gen: u64 = 0,
    canvases: ManagedVec<CanvasRec>, strokes: ManagedVec<StrokeInst>, canvas_clip: ManagedVec<Rect>,
    drift: ManagedVec<CanvasDrift>, images: ManagedVec<ImageAt>, icons: ManagedVec<IconAt>,
    surfaces: ManagedVec<SurfaceAt>, tris: ManagedVec<TriAt>, keys: ManagedVec<KeyBind>,
    has_routes: bool = false, has_overlay: bool = false, focus_fade_scale: f32 = 1.0,
    sprung: ManagedVec<u32>, owner_gen: ManagedVec<u64>,

    static fn init(alloc: std.mem.Allocator, cap: usize): Decl ! RaiiColError {
        const styles_cap: usize = if (cap == 0) 1 else (if (64 > cap + 1) 64 else cap + 1);
        let palette = StyleIndex.init(alloc, styles_cap)?;
        let ok = false;
        let d = Decl{
            id: ManagedVec<Id>.init(alloc), kind: ManagedVec<NodeKind>.init(alloc),
            w: ManagedVec<Sizing>.init(alloc), h: ManagedVec<Sizing>.init(alloc),
            gap: ManagedVec<f32>.init(alloc), parent: ManagedVec<u32>.init(alloc),
            end_idx: ManagedVec<u32>.init(alloc), style: ManagedVec<u32>.init(alloc),
            justify: ManagedVec<Justify>.init(alloc), min_w: ManagedVec<f32>.init(alloc),
            max_w: ManagedVec<f32>.init(alloc), min_h: ManagedVec<f32>.init(alloc),
            max_h: ManagedVec<f32>.init(alloc), snap: ManagedVec<bool>.init(alloc),
            pad: ManagedVec<Insets>.init(alloc), msg: ManagedVec<u32?>.init(alloc),
            text_at: ManagedVec<u32>.init(alloc), text_len: ManagedVec<u32>.init(alloc),
            font: ManagedVec<Font>.init(alloc), bytes: OwnedBytes.init(alloc),
            tracks: ManagedVec<GridTrack>.init(alloc), lists: ManagedVec<ListAt>.init(alloc),
            shares: ManagedVec<Share>.init(alloc), marks: ManagedVec<Mark>.init(alloc),
            slides: ManagedVec<TextSlide>.init(alloc), live_boxes: ManagedVec<LiveAt>.init(alloc),
            paints: ManagedVec<PaintAt>.init(alloc), paint_texts: ManagedVec<PaintTextAt>.init(alloc),
            styles: ManagedVec<Style>.init(alloc), palette: move palette,
            canvases: ManagedVec<CanvasRec>.init(alloc), strokes: ManagedVec<StrokeInst>.init(alloc),
            canvas_clip: ManagedVec<Rect>.init(alloc), drift: ManagedVec<CanvasDrift>.init(alloc),
            images: ManagedVec<ImageAt>.init(alloc), icons: ManagedVec<IconAt>.init(alloc),
            surfaces: ManagedVec<SurfaceAt>.init(alloc), tris: ManagedVec<TriAt>.init(alloc),
            keys: ManagedVec<KeyBind>.init(alloc), sprung: ManagedVec<u32>.init(alloc),
            owner_gen: ManagedVec<u64>.init(alloc),
        };
        defer if (!ok) d.~init();
        d.styles.reserve(styles_cap)?;
        d.styles.appendAssumeCapacity(Style.plain());
        if (cap > 0) {
            d.id.reserve(cap)?; d.kind.reserve(cap)?; d.w.reserve(cap)?; d.h.reserve(cap)?;
            d.gap.reserve(cap)?; d.parent.reserve(cap)?; d.end_idx.reserve(cap)?; d.style.reserve(cap)?;
            d.justify.reserve(cap)?; d.min_w.reserve(cap)?; d.max_w.reserve(cap)?;
            d.min_h.reserve(cap)?; d.max_h.reserve(cap)?; d.snap.reserve(cap)?; d.pad.reserve(cap)?;
            d.msg.reserve(cap)?; d.text_at.reserve(cap)?; d.text_len.reserve(cap)?; d.font.reserve(cap)?;
            d.bytes.reserve(subCap(cap, 256, cap * 32))?; d.tracks.reserve(subCap(cap, 16, cap))?;
            d.lists.reserve(subCap(cap, 16, cap / 4))?; d.shares.reserve(subCap(cap, 16, cap))?;
            d.marks.reserve(cap)?; d.live_boxes.reserve(cap)?;
            d.images.reserve(subCap(cap, 16, cap / 4))?; d.icons.reserve(subCap(cap, 64, cap))?;
            d.surfaces.reserve(subCap(cap, 8, cap / 8))?; d.keys.reserve(subCap(cap, 32, cap))?;
            d.sprung.reserve(cap)?; d.owner_gen.reserve(cap)?;
        }
        ok = true;
        return d;
    }

    fn len(): usize { return _.id.len; }

    /// Interns `s` into the deduplicated style palette, allowing in-place replacement of the
    /// newest unshared private tail slot.
    fn internStyle(*_, node: u32, s: Style): u32 ! RaiiColError {
        if (node != NO_SLOT && _.palette.tail_node == node && ((node as usize) + 1 == _.len())) {
            _.palette.buckets.buf[_.palette.tail_bucket].gen = 0;
            _.palette.tail_node = NO_SLOT;
            if (_.styles.len > 1) _.styles.truncate(_.styles.len - 1);
            _.palette_gen = _.palette_gen +% 1;
        }
        let b = _.palette.probe(_.styles.asSlice(), s);
        const found = _.palette.buckets.buf[b];
        if (found.gen == _.palette.gen) {
            if (b == _.palette.tail_bucket) _.palette.tail_node = NO_SLOT;
            return found.slot;
        }
        if (_.styles.len >= _.palette.buckets.len / 2) {
            _.palette.grow(_.styles.asSlice())?;
            b = _.palette.probe(_.styles.asSlice(), s);
        }
        const slot: u32 = _.styles.len as u32;
        _.styles.push(s)?;
        if (s.overlay) _.has_overlay = true;
        _.palette.buckets.buf[b] = StyleBucket{ gen: _.palette.gen, slot: slot };
        _.palette.tail_node = node;
        _.palette.tail_bucket = b;
        _.palette_gen = _.palette_gen +% 1;
        return slot;
    }

    /// Appends one node in pre-order and returns its node index; caller later sets `end_idx` via
    /// `closeNode(idx)` after appending any children.
    fn pushNode(*_, id: Id, kind: NodeKind, box_spec: BoxSpec, parent_node: u32, style_slot: u32): u32 ! RaiiColError {
        const idx: u32 = _.id.len as u32;
        _.id.push(id)?;
        _.kind.push(kind)?;
        _.w.push(box_spec.w)?;
        _.h.push(box_spec.h)?;
        _.gap.push(box_spec.gap)?;
        _.parent.push(parent_node)?;
        _.end_idx.push(idx + 1)?;
        _.style.push(style_slot)?;
        _.justify.push(box_spec.justify)?;
        _.min_w.push(box_spec.min_w)?;
        _.max_w.push(box_spec.max_w)?;
        _.min_h.push(box_spec.min_h)?;
        _.max_h.push(box_spec.max_h)?;
        _.snap.push(box_spec.snap)?;
        _.pad.push(box_spec.pad)?;
        _.msg.push(null)?;
        _.text_at.push(_.bytes.len as u32)?;
        _.text_len.push(0)?;
        _.font.push(if ((style_slot as usize) < _.styles.len) _.styles.buf[style_slot as usize].font else Font.body())?;
        switch (kind) {
            .Button, .Scroll => { _.has_routes = true; },
            else => {},
        }
        return idx;
    }

    /// Appends a text or button leaf with UTF-8 `label` bytes and closes its subtree span.
    fn pushTextNode(*_, id: Id, kind: NodeKind, box_spec: BoxSpec, parent_node: u32, style_slot: u32, label: []const u8): u32 ! RaiiColError {
        const idx = _.pushNode(id, kind, box_spec, parent_node, style_slot)?;
        const start_off: u32 = _.bytes.len as u32;
        if (label.len > 0) _.bytes.appendSlice(label)?;
        _.text_at.buf[idx as usize] = start_off;
        _.text_len.buf[idx as usize] = label.len as u32;
        return idx;
    }

    /// Closes container `node_idx`, recording `end_idx[node_idx] = decl.len()`.
    fn closeNode(*_, node_idx: u32) {
        const i: usize = node_idx as usize;
        if (i < _.end_idx.len) _.end_idx.buf[i] = _.id.len as u32;
    }

    /// Binary-search lower bound for `node` in sorted `marks`.
    fn markLowerBound(target_node: u32): usize {
        const ms = _.marks.asSlice();
        let lo: usize = 0;
        let hi: usize = ms.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (ms[mid].node < target_node) lo = mid + 1 else hi = mid;
        }
        return lo;
    }

    /// Inserts `m` keeping `marks` sorted by non-decreasing `node`.
    fn insertMarkSorted(*_, m: Mark): void ! RaiiColError {
        if (_.marks.len == 0 || _.marks.buf[_.marks.len - 1].node <= m.node) {
            _.marks.push(m)?;
            return;
        }
        const pos = _.markLowerBound(m.node);
        let ins = pos;
        while (ins < _.marks.len && _.marks.buf[ins].node == m.node) : (ins += 1) {}
        _.marks.insert(ins, m)?;
    }

    @inline
    fn styleOf(i: usize): Style {
        const s_idx: usize = _.style.buf[i] as usize;
        return if (s_idx < _.styles.len) _.styles.buf[s_idx] else Style.plain();
    }

    @inline
    fn clipsChildren(i: usize): bool { return _.styles.buf[_.style.buf[i] as usize].clip_children; }

    @inline
    fn overscroll(i: usize): Overscroll { return _.styles.buf[_.style.buf[i] as usize].overscroll; }

    @inline
    fn scrollFadeTop(i: usize): u8 { return _.styles.buf[_.style.buf[i] as usize].scroll_fade_top; }

    @inline
    fn snapsChildren(i: usize): bool {
        return _.snap.buf[i] || _.styles.buf[_.style.buf[i] as usize].snap_children;
    }

    @inline
    fn padOf(i: usize): Insets {
        const p = _.pad.buf[i];
        return if (p.specified) p else _.styles.buf[_.style.buf[i] as usize].pad;
    }

    @inline
    fn isOverlay(i: usize): bool { return _.styles.buf[_.style.buf[i] as usize].overlay; }

    /// True if any declared canvas has time-drifting strokes requiring continuous repaints.
    fn drifting(): bool {
        const cs = _.canvases.asSlice();
        let i: usize = 0;
        while (i < cs.len) : (i += 1) {
            if (cs[i].drifts) return true;
        }
        return false;
    }

    /// Finds the first declared node matching `id`.
    fn find(id: Id): u32? {
        const ids = _.id.asSlice();
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            if (ids[i].eql(id)) return i as u32;
        }
        return null;
    }

    /// Clears all columns retaining heap capacity for zero-allocation warm frames.
    fn clear(*_) {
        _.id.clearRetainingCapacity(); _.kind.clearRetainingCapacity(); _.w.clearRetainingCapacity();
        _.h.clearRetainingCapacity(); _.gap.clearRetainingCapacity(); _.parent.clearRetainingCapacity();
        _.end_idx.clearRetainingCapacity(); _.style.clearRetainingCapacity(); _.justify.clearRetainingCapacity();
        _.min_w.clearRetainingCapacity(); _.max_w.clearRetainingCapacity(); _.min_h.clearRetainingCapacity();
        _.max_h.clearRetainingCapacity(); _.snap.clearRetainingCapacity(); _.pad.clearRetainingCapacity();
        _.msg.clearRetainingCapacity(); _.text_at.clearRetainingCapacity(); _.text_len.clearRetainingCapacity();
        _.font.clearRetainingCapacity(); _.bytes.clearRetainingCapacity(); _.tracks.clearRetainingCapacity();
        _.lists.clearRetainingCapacity(); _.shares.clearRetainingCapacity(); _.marks.clearRetainingCapacity();
        _.slides.clearRetainingCapacity(); _.live_boxes.clearRetainingCapacity(); _.paints.clearRetainingCapacity();
        _.paint_texts.clearRetainingCapacity(); _.styles.clearRetainingCapacity(); _.palette.reset();
        _.canvases.clearRetainingCapacity(); _.strokes.clearRetainingCapacity(); _.canvas_clip.clearRetainingCapacity();
        _.drift.clearRetainingCapacity(); _.images.clearRetainingCapacity(); _.icons.clearRetainingCapacity();
        _.surfaces.clearRetainingCapacity(); _.tris.clearRetainingCapacity(); _.keys.clearRetainingCapacity();
        _.sprung.clearRetainingCapacity(); _.owner_gen.clearRetainingCapacity();
        _.has_routes = false; _.has_overlay = false; _.focus_fade_scale = 1.0;
        if (_.styles.capacity() > 0) _.styles.appendAssumeCapacity(Style.plain())
        else { * = _.styles.push(Style.plain()) catch {}; }
    }

    /// Copies the subset of columns required by `gpu/encode.cp`'s `EncodeDecl`.
    fn copyToEncodeDecl(dst: *EncodeDecl): void ! RaiiColError {
        dst.clear();
        dst.id.appendSlice(_.id.asSlice())?; dst.kind.appendSlice(_.kind.asSlice())?;
        dst.parent.appendSlice(_.parent.asSlice())?; dst.end_idx.appendSlice(_.end_idx.asSlice())?;
        dst.msg.appendSlice(_.msg.asSlice())?; dst.text_at.appendSlice(_.text_at.asSlice())?;
        dst.text_len.appendSlice(_.text_len.asSlice())?; dst.font.appendSlice(_.font.asSlice())?;
        dst.bytes.appendSlice(_.bytes.asSlice())?; dst.marks.appendSlice(_.marks.asSlice())?;
        dst.slides.appendSlice(_.slides.asSlice())?; dst.live_boxes.appendSlice(_.live_boxes.asSlice())?;
        dst.paints.appendSlice(_.paints.asSlice())?; dst.paint_texts.appendSlice(_.paint_texts.asSlice())?;
        dst.images.appendSlice(_.images.asSlice())?; dst.icons.appendSlice(_.icons.asSlice())?;
        dst.tris_len_hint = _.tris.len; dst.strokes_len_hint = _.strokes.len; dst.has_routes = _.has_routes;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.id.~init(); _.kind.~init(); _.w.~init(); _.h.~init(); _.gap.~init();
        _.parent.~init(); _.end_idx.~init(); _.style.~init(); _.justify.~init();
        _.min_w.~init(); _.max_w.~init(); _.min_h.~init(); _.max_h.~init();
        _.snap.~init(); _.pad.~init(); _.msg.~init(); _.text_at.~init();
        _.text_len.~init(); _.font.~init(); _.bytes.~init(); _.tracks.~init();
        _.lists.~init(); _.shares.~init(); _.marks.~init(); _.slides.~init();
        _.live_boxes.~init(); _.paints.~init(); _.paint_texts.~init();
        _.styles.~init(); _.palette.~init(); _.canvases.~init(); _.strokes.~init();
        _.canvas_clip.~init(); _.drift.~init(); _.images.~init(); _.icons.~init();
        _.surfaces.~init(); _.tris.~init(); _.keys.~init(); _.sprung.~init();
        _.owner_gen.~init();
    }
}

// ============================================================================
// Phase 2: Laid Geometry Slab (`Laid`)
// ============================================================================

/// Phase 2 output: natural sizes, resolved target rectangles, first baselines, one-line widths,
/// per-node text probe counts (bounded <= 2), grid column widths, and host probe memo.
pub struct Laid {
    nat: ManagedVec<Size>,
    target: ManagedVec<Rect>,
    base: ManagedVec<f32>,
    line: ManagedVec<f32>,
    probes: ManagedVec<u8>,
    track_w: ManagedVec<f32>,
    cap: ManagedVec<f32>,
    line_h: ManagedVec<f32>,
    memo: HostMemo,
    cell_medium: bool = false,
    viewport_w: f32 = 0.0,
    viewport_h: f32 = 0.0,
    /// Monotonic layout revision counter (incremented on each layout solve).
    layout_rev: u64 = 0,

    static fn init(alloc: std.mem.Allocator, cap: usize): Laid ! RaiiColError {
        let memo = HostMemo.init(alloc, cap)?;
        let ok = false;
        let l = Laid{
            nat: ManagedVec<Size>.init(alloc),
            target: ManagedVec<Rect>.init(alloc),
            base: ManagedVec<f32>.init(alloc),
            line: ManagedVec<f32>.init(alloc),
            probes: ManagedVec<u8>.init(alloc),
            track_w: ManagedVec<f32>.init(alloc),
            cap: ManagedVec<f32>.init(alloc),
            line_h: ManagedVec<f32>.init(alloc),
            memo: move memo,
        };
        defer if (!ok) l.~init();
        if (cap > 0) {
            l.nat.reserve(cap)?;
            l.target.reserve(cap)?;
            l.base.reserve(cap)?;
            l.line.reserve(cap)?;
            l.probes.reserve(cap)?;
            l.cap.reserve(cap)?;
            l.line_h.reserve(cap)?;
            l.track_w.reserve(subCap(cap, 16, cap))?;
        }
        ok = true;
        return l;
    }

    fn isCellMedium(): bool { return _.cell_medium; }

    fn mostProbes(): u8 {
        let most: u8 = 0;
        const ps = _.probes.asSlice();
        let i: usize = 0;
        while (i < ps.len) : (i += 1) { if (ps[i] > most) most = ps[i]; }
        return most;
    }

    fn allProbes(): u64 {
        let total: u64 = 0;
        const ps = _.probes.asSlice();
        let i: usize = 0;
        while (i < ps.len) : (i += 1) { total += ps[i] as u64; }
        return total;
    }

    fn clear(*_) {
        _.nat.clearRetainingCapacity();
        _.target.clearRetainingCapacity();
        _.base.clearRetainingCapacity();
        _.line.clearRetainingCapacity();
        _.probes.clearRetainingCapacity();
        _.track_w.clearRetainingCapacity();
        _.cap.clearRetainingCapacity();
        _.line_h.clearRetainingCapacity();
        _.cell_medium = false;
        _.viewport_w = 0.0;
        _.viewport_h = 0.0;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.nat.~init(); _.target.~init(); _.base.~init(); _.line.~init();
        _.probes.~init(); _.track_w.~init(); _.cap.~init(); _.line_h.~init();
        _.memo.~init();
    }
}

// ============================================================================
// Phase 3: Presented Frame Slab (`Shown`) & Surface / Triangle Helpers
// ============================================================================

@inline
fn sanitizeGroupAlpha(a: f32): f32 {
    return if (a >= 0.0 && a <= 1.0) a else 1.0;
}

@inline
fn sameClipSlot(a_clip: Rect, a_radii: [4]f32, clip: Rect, radii: [4]f32): bool {
    const ar0: u32 = @bitCast(a_radii[0]); const br0: u32 = @bitCast(radii[0]);
    const ar1: u32 = @bitCast(a_radii[1]); const br1: u32 = @bitCast(radii[1]);
    const ar2: u32 = @bitCast(a_radii[2]); const br2: u32 = @bitCast(radii[2]);
    const ar3: u32 = @bitCast(a_radii[3]); const br3: u32 = @bitCast(radii[3]);
    return sameRectBits(a_clip, clip) && ar0 == br0 && ar1 == br1 && ar2 == br2 && ar3 == br3;
}

/// Optional focused single-line field horizontal scroll offset carried across commits.
pub struct FieldScrollState {
    id: Id = NO_KEY,
    offset_x: f32 = 0.0,
}

/// Anchor pair returned by `Shown.unscaleAnchor`.
pub struct AnchorPair {
    ax: f32 = 0.5,
    ay: f32 = 0.5,
}

/// Phase 3 committed presentation slab holding live rows (`0..exiting_from`) and exiting ghost
/// rows (`exiting_from..`), card slots, clips, strokes, triangles, surfaces, and fade payloads.
pub struct Shown {
    rotation_supported: bool = false, snap_scaled_text_origin: bool = false,
    focus_state_layer: bool = false, focus_layer_alpha: f32 = 1.0,
    focus_fade_anchor: u32 = NO_NODE, focus_fade_alpha: f32 = 0.0,
    rotation_from: usize = std.math.maxInt(usize), rotation_end: usize = 0,
    group_alpha: f32 = 1.0, stretch_x: f32 = 0.0, stretch_y: f32 = 0.0,
    stretch_fade_top: f32 = 0.0, stretch_overlay: bool = false,
    stretch_rect: Rect = Rect{}, stretch_clip: Rect = Rect{},
    stretch_clip_radii: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    card_slots: [4]CardSlot = [CardSlot{}, CardSlot{}, CardSlot{}, CardSlot{}], card_len: u8 = 0,
    id: ManagedVec<Id>, kind: ManagedVec<NodeKind>, laid: ManagedVec<Rect>, presented: ManagedVec<Rect>,
    scales: ManagedVec<f32>, scales_y: ManagedVec<f32>,
    scale_origins: [16]ScaleXyOrigin = [ScaleXyOrigin{}; 16],
    scale_origin_len: usize = 0, scale_origin_overflow: bool = false,
    clip: ManagedVec<Rect>, clip_radii: ManagedVec<[4]f32>, alpha: ManagedVec<f32>,
    state: ManagedVec<u8>, style: ManagedVec<Style>, exit_transition: ManagedVec<Transition>,
    tags: ManagedVec<Share>, clips: ManagedVec<Rect>, clip_slot_radii: ManagedVec<[4]f32>,
    live: ManagedVec<StrokeInst>, lives: ManagedVec<CanvasRec>, surfaces: ManagedVec<SurfacePlacement>,
    tris: ManagedVec<TriInst>, tri_nodes: ManagedVec<u32>,
    field_slides: ManagedVec<TextSlide>, field_paints: ManagedVec<PaintAt>, field_text: OwnedBytes,
    field_preedit_node: u32 = NO_NODE, ime_cursor: ImeCursor = ImeCursor{},
    fade_texts: ManagedVec<FadeText>, fade_icons: ManagedVec<FadeIcon>,
    fade_images: ManagedVec<FadeImage>, fade_bytes: OwnedBytes, ghost_payload: ManagedVec<u32>,
    ghost_texts_from: u32 = 0, ghost_icons_from: u32 = 0, ghost_images_from: u32 = 0, ghost_bytes_from: u32 = 0,
    fade_texts_cap: usize = 0, fade_icons_cap: usize = 0, fade_images_cap: usize = 0,
    fade_bytes_cap: usize = 0, ghost_payload_cap: usize = 0,
    exiting_from: u32 = 0, fade_exit_count: usize = 0, focus_anchor: u32 = NO_NODE,
    focus_visible: bool = false, has_hover_effects: bool = false, has_state_opacity: bool = false,
    cancel_ime: bool = false, moving: bool = false, scrolling: bool = false, bounds_settled: bool = false,
    viewport_w: f32 = 0.0, viewport_h: f32 = 0.0, cell_medium: bool = false,
    field_scroll: FieldScrollState? = null, ghost_cap: usize = 0,

    static fn init(alloc: std.mem.Allocator, cap: usize): Shown ! RaiiColError {
        const rows_cap = cap * 2;
        const base = SidecarCaps.forCap(cap);
        let s = Shown{
            id: ManagedVec<Id>.init(alloc), kind: ManagedVec<NodeKind>.init(alloc),
            laid: ManagedVec<Rect>.init(alloc), presented: ManagedVec<Rect>.init(alloc),
            scales: ManagedVec<f32>.init(alloc), scales_y: ManagedVec<f32>.init(alloc),
            clip: ManagedVec<Rect>.init(alloc), clip_radii: ManagedVec<[4]f32>.init(alloc),
            alpha: ManagedVec<f32>.init(alloc), state: ManagedVec<u8>.init(alloc),
            style: ManagedVec<Style>.init(alloc), exit_transition: ManagedVec<Transition>.init(alloc),
            tags: ManagedVec<Share>.init(alloc), clips: ManagedVec<Rect>.init(alloc),
            clip_slot_radii: ManagedVec<[4]f32>.init(alloc), live: ManagedVec<StrokeInst>.init(alloc),
            lives: ManagedVec<CanvasRec>.init(alloc), surfaces: ManagedVec<SurfacePlacement>.init(alloc),
            tris: ManagedVec<TriInst>.init(alloc), tri_nodes: ManagedVec<u32>.init(alloc),
            field_slides: ManagedVec<TextSlide>.init(alloc), field_paints: ManagedVec<PaintAt>.init(alloc),
            field_text: OwnedBytes.init(alloc), fade_texts: ManagedVec<FadeText>.init(alloc),
            fade_icons: ManagedVec<FadeIcon>.init(alloc), fade_images: ManagedVec<FadeImage>.init(alloc),
            fade_bytes: OwnedBytes.init(alloc), ghost_payload: ManagedVec<u32>.init(alloc),
            ghost_cap: cap,
        };
        let ok = false;
        defer if (!ok) s.~init();
        if (rows_cap > 0) {
            s.id.reserve(rows_cap)?; s.kind.reserve(rows_cap)?; s.laid.reserve(rows_cap)?;
            s.presented.reserve(rows_cap)?; s.scales.reserve(rows_cap)?; s.scales_y.reserve(rows_cap)?;
            s.clip.reserve(rows_cap)?; s.clip_radii.reserve(rows_cap)?; s.alpha.reserve(rows_cap)?;
            s.state.reserve(rows_cap)?; s.style.reserve(rows_cap)?; s.exit_transition.reserve(rows_cap)?;
        }
        if (base.tags > 0) s.tags.reserve(base.tags)?;
        if (base.clips > 0) { s.clips.reserve(base.clips)?; s.clip_slot_radii.reserve(base.clips)?; }
        if (base.surfaces > 0) s.surfaces.reserve(base.surfaces)?;
        if (cap > 0) {
            s.field_slides.reserve(subCap(cap, 8, cap))?;
            s.field_paints.reserve(subCap(cap, 16, cap * 2))?;
            s.field_text.reserve(subCap(cap, 512, cap * 16))?;
        }
        ok = true;
        return s;
    }

    fn cards(): []const CardSlot {
        const n: usize = if ((_.card_len as usize) < MAX_CARDS) (_.card_len as usize) else MAX_CARDS;
        return _.card_slots[0..n];
    }

    fn syncCard0(*_) {
        if (_.card_len > 0) {
            const c0 = _.card_slots[0];
            _.rotation_from = c0.start_row;
            _.rotation_end = c0.end_row;
            _.group_alpha = c0.group_alpha;
            _.stretch_x = c0.stretch_x;
            _.stretch_y = c0.stretch_y;
            _.stretch_fade_top = c0.stretch_fade_top;
            _.stretch_overlay = c0.stretch_overlay;
            _.stretch_rect = c0.stretch_rect;
            _.stretch_clip = c0.stretch_clip;
            _.stretch_clip_radii = c0.stretch_clip_radii;
        } else {
            _.rotation_from = std.math.maxInt(usize);
            _.rotation_end = 0;
            _.group_alpha = 1.0;
            _.stretch_x = 0.0;
            _.stretch_y = 0.0;
            _.stretch_fade_top = 0.0;
            _.stretch_overlay = false;
            _.stretch_rect = Rect.zero();
            _.stretch_clip = Rect.zero();
            _.stretch_clip_radii = [0.0, 0.0, 0.0, 0.0];
        }
    }

    fn cardCanClaim(start_row: usize, end_row: usize): bool {
        const n: usize = _.card_len as usize;
        if (n >= MAX_CARDS || start_row >= end_row) return false;
        return n == 0 || start_row >= _.card_slots[n - 1].end_row;
    }

    fn cardPush(*_, slot: CardSlot): bool {
        if (!_.cardCanClaim(slot.start_row, slot.end_row)) return false;
        const k: usize = _.card_len as usize;
        _.card_slots[k] = slot;
        _.card_len = (k + 1) as u8;
        if (k == 0) _.syncCard0();
        return true;
    }

    fn cardAtRoot(start_row: usize): usize? {
        const n: usize = if ((_.card_len as usize) < MAX_CARDS) (_.card_len as usize) else MAX_CARDS;
        let k: usize = 0;
        while (k < n) : (k += 1) {
            if (_.card_slots[k].start_row == start_row) return k;
        }
        return null;
    }

    fn cardSetGroupAlpha(*_, k: usize, alpha_val: f32) {
        const n: usize = if ((_.card_len as usize) < MAX_CARDS) (_.card_len as usize) else MAX_CARDS;
        if (k >= n) return;
        _.card_slots[k].group_alpha = alpha_val;
        if (k == 0) _.group_alpha = alpha_val;
    }

    fn groupAlphaAt(i: usize): f32 {
        if (_.card_len == 0) return 1.0;
        const nc: usize = if ((_.card_len as usize) < MAX_CARDS) (_.card_len as usize) else MAX_CARDS;
        let k: usize = 0;
        while (k < nc) : (k += 1) {
            const c = _.card_slots[k];
            if (i >= c.start_row && i < c.end_row && !c.isStretch()) {
                return sanitizeGroupAlpha(c.group_alpha);
            }
        }
        return 1.0;
    }

    fn clear(*_) {
        _.card_len = 0; _.syncCard0();
        _.id.clearRetainingCapacity(); _.kind.clearRetainingCapacity(); _.laid.clearRetainingCapacity();
        _.presented.clearRetainingCapacity(); _.scales.clearRetainingCapacity(); _.scales_y.clearRetainingCapacity();
        _.scale_origin_len = 0; _.scale_origin_overflow = false;
        _.clip.clearRetainingCapacity(); _.clip_radii.clearRetainingCapacity(); _.alpha.clearRetainingCapacity();
        _.state.clearRetainingCapacity(); _.style.clearRetainingCapacity(); _.exit_transition.clearRetainingCapacity();
        _.tags.clearRetainingCapacity(); _.clips.clearRetainingCapacity(); _.clip_slot_radii.clearRetainingCapacity();
        _.live.clearRetainingCapacity(); _.lives.clearRetainingCapacity(); _.surfaces.clearRetainingCapacity();
        _.tris.clearRetainingCapacity(); _.tri_nodes.clearRetainingCapacity();
        _.field_slides.clearRetainingCapacity(); _.field_paints.clearRetainingCapacity(); _.field_text.clearRetainingCapacity();
        _.fade_texts.clearRetainingCapacity(); _.fade_icons.clearRetainingCapacity();
        _.fade_images.clearRetainingCapacity(); _.fade_bytes.clearRetainingCapacity(); _.ghost_payload.clearRetainingCapacity();
        _.ghost_texts_from = 0; _.ghost_icons_from = 0; _.ghost_images_from = 0; _.ghost_bytes_from = 0;
        _.field_preedit_node = NO_NODE; _.ime_cursor = ImeCursor.inactive();
        _.focus_anchor = NO_NODE; _.focus_layer_alpha = 1.0; _.focus_fade_anchor = NO_NODE; _.focus_fade_alpha = 0.0;
        _.focus_visible = false; _.has_hover_effects = false; _.has_state_opacity = false;
        _.cancel_ime = false; _.moving = false; _.scrolling = false; _.bounds_settled = false;
        _.cell_medium = false; _.field_scroll = null; _.exiting_from = 0; _.fade_exit_count = 0;
        _.viewport_w = 0.0; _.viewport_h = 0.0;
    }

    fn pushFadeBytes(*_, src: []const u8, at: usize, len: usize): u32? {
        if (len == 0 || at > src.len || len > src.len - at) return null;
        const off = _.fade_bytes.len;
        const max_u32: usize = std.math.maxInt(u32) as usize;
        if (off > max_u32 || len > max_u32 - off) return null;
        _.fade_bytes.appendSlice(src[at .. at + len]) catch return null;
        return off as u32;
    }

    fn liveRowLen(): usize {
        let n: usize = _.exiting_from as usize;
        if (_.id.len < n) n = _.id.len;
        if (_.alpha.len < n) n = _.alpha.len;
        if (_.clip.len < n) n = _.clip.len;
        if (_.presented.len < n) n = _.presented.len;
        if (_.style.len < n) n = _.style.len;
        return n;
    }

    fn clipRadiiAt(i: usize): [4]f32 {
        const zero: [4]f32 = [0.0, 0.0, 0.0, 0.0];
        return if (i < _.clip_radii.len) _.clip_radii.buf[i] else zero;
    }

    fn exitTransitionAt(i: usize): Transition {
        return if (i < _.exit_transition.len) _.exit_transition.buf[i] else Transition.Inherit;
    }

    fn clipSlotRadiiAt(i: usize): [4]f32 {
        const zero: [4]f32 = [0.0, 0.0, 0.0, 0.0];
        return if (i < _.clip_slot_radii.len) _.clip_slot_radii.buf[i] else zero;
    }

    fn pushRoundedClip(*_, clip_r: Rect, radii: [4]f32): u32 ! RaiiColError {
        if (isNoClip(clip_r)) return NO_CLIP;
        const n = _.clips.len;
        if (_.clip_slot_radii.len > n) _.clip_slot_radii.truncate(n);
        while (_.clip_slot_radii.len < n) { _.clip_slot_radii.push([0.0, 0.0, 0.0, 0.0])?; }
        if (n > 0) {
            const last = n - 1;
            if (sameClipSlot(_.clips.buf[last], _.clip_slot_radii.buf[last], clip_r, radii)) return last as u32;
            let i: usize = 0;
            while (i < last) : (i += 1) {
                if (sameClipSlot(_.clips.buf[i], _.clip_slot_radii.buf[i], clip_r, radii)) return i as u32;
            }
        }
        const ix: u32 = n as u32;
        _.clips.push(clip_r)?;
        _.clip_slot_radii.push(radii)?;
        return ix;
    }

    fn pushClip(*_, clip_r: Rect): u32 ! RaiiColError {
        return _.pushRoundedClip(clip_r, [0.0, 0.0, 0.0, 0.0]);
    }

    fn find(id: Id): usize? {
        const ids = _.id.asSlice();
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            if (ids[i].eql(id)) return i;
        }
        return null;
    }

    fn scaleAt(i: usize): f32 { return if (i < _.scales.len) _.scales.buf[i] else 1.0; }

    fn scaleYAt(i: usize): f32 { return if (i < _.scales_y.len) _.scales_y.buf[i] else _.scaleAt(i); }

    fn recordScaleOrigin(*_, node: u32, style_scale: f32, sxy: ScaleXy) {
        const self_scaled = sxy.sx != 1.0 || sxy.sy != 1.0;
        const loose_children = sxy.child_sx != 1.0 || sxy.child_sy != 1.0;
        if (!self_scaled && !loose_children) return;
        let self_mode: ScaleXySelf = ScaleXySelf.StyleMode;
        if (self_scaled) {
            if (style_scale == 1.0 && sxy.sx == sxy.sy) {
                self_mode = ScaleXySelf{ .Uniform = ScaleXyAnchor{ ax: sxy.anchor_x, ay: sxy.anchor_y } };
            } else {
                self_mode = ScaleXySelf.Loose;
            }
        }
        if (_.scale_origin_len >= SCALE_XY_CAP) {
            _.scale_origin_overflow = true;
            return;
        }
        _.scale_origins[_.scale_origin_len] = ScaleXyOrigin{
            node: node,
            self_mode: self_mode,
            loose_children: loose_children,
        };
        _.scale_origin_len += 1;
    }

    fn unscaleAnchor(cur: usize, parent_node: u32): AnchorPair? {
        if (_.scale_origin_overflow) return null;
        let ax = _.style.buf[cur].anchor_x;
        let ay = _.style.buf[cur].anchor_y;
        const n = _.scale_origin_len;
        if (n == 0) return AnchorPair{ ax: ax, ay: ay };
        const cur_u32: u32 = cur as u32;
        let k: usize = 0;
        while (k < n) : (k += 1) {
            const e = _.scale_origins[k];
            if (e.node == cur_u32) {
                switch (e.self_mode) {
                    .StyleMode => {},
                    .Uniform u => { ax = u.ax; ay = u.ay; },
                    .Loose => return null,
                }
            }
            if (parent_node != NO_NODE && e.node == parent_node && e.loose_children) return null;
        }
        return AnchorPair{ ax: ax, ay: ay };
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.id.~init(); _.kind.~init(); _.laid.~init(); _.presented.~init();
        _.scales.~init(); _.scales_y.~init(); _.clip.~init(); _.clip_radii.~init();
        _.alpha.~init(); _.state.~init(); _.style.~init(); _.exit_transition.~init();
        _.tags.~init(); _.clips.~init(); _.clip_slot_radii.~init();
        _.live.~init(); _.lives.~init(); _.surfaces.~init(); _.tris.~init();
        _.tri_nodes.~init(); _.field_slides.~init(); _.field_paints.~init();
        _.field_text.~init(); _.fade_texts.~init(); _.fade_icons.~init();
        _.fade_images.~init(); _.fade_bytes.~init(); _.ghost_payload.~init();
    }
}

// ============================================================================
// Surface Placement Diff & Collection (ported from window/surface.blood)
// ============================================================================

fn f32Close(a: f32, b: f32): bool {
    if (!isFiniteF32(a) || !isFiniteF32(b)) return a == b || (a != a && b != b);
    const d = absF32(a - b);
    return isFiniteF32(d) && d <= SURFACE_DELTA_EPS;
}

fn rectClose(a: Rect, b: Rect): bool {
    return f32Close(a.x, b.x) && f32Close(a.y, b.y) && f32Close(a.w, b.w) && f32Close(a.h, b.h);
}

fn radiiClose(a: CornerRadii, b: CornerRadii): bool {
    return f32Close(a.tl, b.tl) && f32Close(a.tr, b.tr) && f32Close(a.br, b.br) && f32Close(a.bl, b.bl);
}

fn samePlacement(a: SurfacePlacement, b: SurfacePlacement): bool {
    return a.slot_id == b.slot_id && a.visible == b.visible && a.overlay == b.overlay
        && rectClose(a.rect, b.rect) && radiiClose(a.radii, b.radii) && rectClose(a.clip, b.clip);
}

/// True when any `SurfacePlacement` appeared, disappeared, changed visibility/layer, or moved > 0.001 pt.
pub fn surfacesDiffer(prev: []const SurfacePlacement, curr: []const SurfacePlacement): bool {
    const n = curr.len;
    if (prev.len != n) return true;
    if (n == 0) return false;
    let in_order = true;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (!samePlacement(prev[i], curr[i])) { in_order = false; break; }
    }
    if (in_order) return false;
    i = 0;
    while (i < n) : (i += 1) {
        let matched = false;
        let j: usize = 0;
        while (j < n) : (j += 1) {
            if (prev[j].slot_id == curr[i].slot_id && samePlacement(prev[j], curr[i])) { matched = true; break; }
        }
        if (!matched) return true;
    }
    i = 0;
    while (i < n) : (i += 1) {
        let matched = false;
        let j: usize = 0;
        while (j < n) : (j += 1) {
            if (curr[j].slot_id == prev[i].slot_id && samePlacement(prev[i], curr[j])) { matched = true; break; }
        }
        if (!matched) return true;
    }
    return false;
}

/// Phase 3 helper: populates `shown.surfaces` from `decl.surfaces` in declaration order.
pub fn collectSurfaces(decl: &Decl, shown: *Shown): void ! RaiiColError {
    if (decl.surfaces.len == 0) return;
    const n = shown.presented.len;
    const sa_slice = decl.surfaces.asSlice();
    let k: usize = 0;
    while (k < sa_slice.len) : (k += 1) {
        const sa = sa_slice[k];
        const i: usize = sa.node as usize;
        if (i >= n) continue;
        const rect = if (finiteRect(shown.presented.buf[i])) shown.presented.buf[i] else Rect.zero();
        const st = shown.style.buf[i];
        const raw_clip = shown.clip.buf[i];
        const clip_r = if (finiteRect(raw_clip)) raw_clip else emptyClip();
        const alpha_v = shown.alpha.buf[i];
        const rad_arr = resolveCornerRadii(st, rect);
        const radii = CornerRadii{ tl: rad_arr[0], tr: rad_arr[1], br: rad_arr[2], bl: rad_arr[3] };
        const clipped = clipTo(clip_r, rect);
        const visible = isFiniteF32(alpha_v) && alpha_v > 0.0 && rect.w > 0.0 && rect.h > 0.0
            && (isNoClip(clip_r) || (clipped.w > 0.0 && clipped.h > 0.0));
        shown.surfaces.push(SurfacePlacement{
            slot_id: sa.slot_id,
            rect: rect,
            radii: radii,
            clip: clip_r,
            visible: visible,
            overlay: st.overlay,
        })?;
    }
}

// ============================================================================
// Phase 3 Projection (`Hit`, `Quad`, `Run`, `Projected`) & 4-Phase `SlabFrame`
// ============================================================================

/// A pointer target: button, scroll container, or overlay backdrop blocker.
pub struct Hit {
    id: Id = NO_KEY,
    node: u32 = 0,
    at: Rect = Rect{},
    kind: NodeKind = NodeKind.Spacer,
    overlay: bool = false,
    blocks: bool = false,
    clip: Rect = Rect{},
    clip_radii: CornerRadii = CornerRadii{},
}

/// A filled quad projected from `Shown`.
pub struct Quad {
    at: Rect = Rect{},
    clip: Rect = Rect{},
    state: u8 = 0,
    alpha: f32 = 1.0,
}

/// A projected text run.
pub struct Run {
    at: Rect = Rect{},
    clip: Rect = Rect{},
    text_at: u32 = 0,
    text_len: u32 = 0,
    alpha: f32 = 1.0,
}

/// Phase 3's projection of `Shown`: hits, quads, and text runs back-to-front.
pub struct Projected {
    hits: ManagedVec<Hit>,
    quads: ManagedVec<Quad>,
    runs: ManagedVec<Run>,

    static fn init(alloc: std.mem.Allocator, cap: usize): Projected ! RaiiColError {
        let p = Projected{
            hits: ManagedVec<Hit>.init(alloc),
            quads: ManagedVec<Quad>.init(alloc),
            runs: ManagedVec<Run>.init(alloc),
        };
        let ok = false;
        defer if (!ok) p.~init();
        if (cap > 0) {
            p.hits.reserve(cap)?;
            p.quads.reserve(cap * 2)?;
            p.runs.reserve(cap)?;
        }
        ok = true;
        return p;
    }

    fn clear(*_) {
        _.hits.clearRetainingCapacity();
        _.quads.clearRetainingCapacity();
        _.runs.clearRetainingCapacity();
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.hits.~init(); _.quads.~init(); _.runs.~init(); }
}

/// One window's 4-phase retained slab (`Decl`, `Laid`, `Shown`, `prev`, `Projected`, `ran`).
/// All backing vectors are reserved at open and cleared in place across warm frames.
pub struct SlabFrame {
    decl: Decl,
    laid: Laid,
    shown: Shown,
    prev: Shown,
    projected: Projected,
    ran: ManagedVec<FramePhase>,
    viewport_w: f32 = 0.0,
    viewport_h: f32 = 0.0,
    frame_seq: u64 = 0,

    static fn init(alloc: std.mem.Allocator, cap: usize, vw: f32, vh: f32): SlabFrame ! RaiiColError {
        let decl = Decl.init(alloc, cap)?;
        let ok_decl = false;
        defer if (!ok_decl) decl.~init();
        let laid = Laid.init(alloc, cap)?;
        let ok_laid = false;
        defer if (!ok_laid) laid.~init();
        let shown = Shown.init(alloc, cap)?;
        let ok_shown = false;
        defer if (!ok_shown) shown.~init();
        let prev = Shown.init(alloc, cap)?;
        let ok_prev = false;
        defer if (!ok_prev) prev.~init();
        let projected = Projected.init(alloc, cap)?;
        let ok_proj = false;
        defer if (!ok_proj) projected.~init();
        let ran = ManagedVec<FramePhase>.init(alloc);
        let ok_ran = false;
        defer if (!ok_ran) ran.~init();
        if (cap > 0) ran.reserve(4)?;
        ok_decl = true;
        ok_laid = true;
        ok_shown = true;
        ok_prev = true;
        ok_proj = true;
        ok_ran = true;
        return SlabFrame{
            decl: move decl,
            laid: move laid,
            shown: move shown,
            prev: move prev,
            projected: move projected,
            ran: move ran,
            viewport_w: nonnegF32(vw),
            viewport_h: nonnegF32(vh),
        };
    }

    /// O(1) swap of `prev` and `shown` at the start of Phase 3 without copying any column vectors.
    fn swapShown(*_) {
        const tmp = move _.prev;
        _.prev = move _.shown;
        _.shown = move tmp;
    }

    /// Begins a new frame turn, clearing `ran` and incrementing `frame_seq`.
    fn beginTurn(*_) {
        _.ran.clearRetainingCapacity();
        _.frame_seq += 1;
    }

    /// Begins Phase 1 (`Build`), clearing `decl` retaining capacity.
    fn beginBuild(*_): void ! RaiiColError {
        _.decl.clear();
        _.ran.push(FramePhase.Build)?;
    }

    fn recordPhase(*_, phase: FramePhase): void ! RaiiColError {
        _.ran.push(phase)?;
    }

    /// Simple Phase 3 projection of `shown` into `projected` (`hits`, `quads`, `runs`).
    fn projectShown(*_): void ! RaiiColError {
        _.projected.clear();
        const live_n = _.shown.liveRowLen();
        let i: usize = 0;
        while (i < _.shown.id.len) : (i += 1) {
            const at = _.shown.presented.buf[i];
            const clip_r = _.shown.clip.buf[i];
            const alpha_v = _.shown.alpha.buf[i];
            const st = _.shown.style.buf[i];
            const k = _.shown.kind.buf[i];
            if (i < live_n) {
                const is_hit = switch (k) {
                    .Button, .Scroll, .List _ => true,
                    else => st.overlay && st.blocks_input,
                };
                if (is_hit && alpha_v > 0.0) {
                    const cr = _.shown.clipRadiiAt(i);
                    _.projected.hits.push(Hit{
                        id: _.shown.id.buf[i],
                        node: i as u32,
                        at: at,
                        kind: k,
                        overlay: st.overlay,
                        blocks: st.blocks_input,
                        clip: clip_r,
                        clip_radii: CornerRadii{ tl: cr[0], tr: cr[1], br: cr[2], bl: cr[3] },
                    })?;
                }
            }
            if (alpha_v > 0.0 && (st.bg != null || st.border_w > 0.0)) {
                _.projected.quads.push(Quad{
                    at: at,
                    clip: clip_r,
                    state: _.shown.state.buf[i],
                    alpha: alpha_v,
                })?;
            }
            if (i < live_n && alpha_v > 0.0 && _.decl.text_len.buf[i] > 0) {
                switch (k) {
                    .Text, .Button => {
                        _.projected.runs.push(Run{
                            at: at,
                            clip: clip_r,
                            text_at: _.decl.text_at.buf[i],
                            text_len: _.decl.text_len.buf[i],
                            alpha: alpha_v,
                        })?;
                    },
                    else => {},
                }
            }
        }
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.decl.~init();
        _.laid.~init();
        _.shown.~init();
        _.prev.~init();
        _.projected.~init();
        _.ran.~init();
    }
}
