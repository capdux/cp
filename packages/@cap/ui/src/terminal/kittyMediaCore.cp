// Origin: Ported from _ref/blood/pkg/ui/terminal/kitty_media.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Core Kitty graphics image store (with memory quota, LRU eviction, animation frames, and all
// `a=d` delete modes), pure PNG/RGB/RGBA frame decoding & cropping (reusing `cap:image` +
// `cap:zlib`), content-addressed `MediaTexKey`, `MediaGpuOp`, and `MediaSnapshot`.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Png, PngColorType } from "cap:image";
import { ZlibOptions, decompressZlib } from "cap:zlib";
import { ImageId } from "../gpu/abi.cp";
import { GlyphEntry, LineSize, TermRgb } from "./glyphRaster.cp";
import { KittyDeleteSelector } from "./kittyTransfer.cp";

// --- Constants & Limits ---

/// Default maximum concurrent Kitty graphics GPU textures tracked in one pane's `MediaCache`.
pub const KM_MAX_KITTY_SLOTS: u64 = 176;

/// Default maximum concurrent custom-glyph GPU textures tracked in one pane's `MediaCache`.
pub const KM_MAX_GLYPH_SLOTS: u64 = 48;

/// Default maximum aggregate resident RGBA8 bytes tracked across all slots in `MediaCache` (128 MiB).
pub const KM_MAX_RESIDENT_BYTES: u64 = 128 * 1024 * 1024;

/// Default maximum aggregate staged upload/replace RGBA8 bytes emitted in one `planMediaSync` (64 MiB).
pub const KM_MAX_PENDING_BYTES: u64 = 64 * 1024 * 1024;

/// Maximum total decoded RGBA8 bytes retained in the in-memory PNG frame cache (16 MiB).
pub const KM_MAX_PNG_CACHE_BYTES: u64 = 16 * 1024 * 1024;

/// Maximum pixel count (`width * height`) accepted for a single decoded Kitty frame or glyph.
pub const KM_MAX_IMAGE_PIXELS: u64 = 16 * 1024 * 1024;

/// Default Kitty image store quota in bytes (320 MiB).
pub const KM_DEFAULT_STORE_QUOTA: u64 = 320 * 1024 * 1024;

pub const KM_NS_PER_MS: u64 = 1_000_000;
pub const KM_VIRTUAL_SEQ_BASE: u32 = 0x8000_0000;
pub const KM_SEQ_INDEX_MASK: u32 = 0x7FFF_FFFF;

// --- Kitty Graphics Store Types (Images, Frames, Placements, Virtual Runs, Delete) ---

pub enum KittyImageDataKind: u8 {
    Rgba = 0,
    Rgb = 1,
    Png = 2,
}

pub struct KittyImageData {
    kind: KittyImageDataKind = KittyImageDataKind.Rgba,
    bytes: OwnedBytes,

    static fn fromRgba(alloc: std.mem.Allocator, data: []const u8): KittyImageData ! RaiiColError {
        return KittyImageData{ kind: KittyImageDataKind.Rgba, bytes: OwnedBytes.fromSlice(alloc, data)? };
    }

    static fn fromRgb(alloc: std.mem.Allocator, data: []const u8): KittyImageData ! RaiiColError {
        return KittyImageData{ kind: KittyImageDataKind.Rgb, bytes: OwnedBytes.fromSlice(alloc, data)? };
    }

    static fn fromPng(alloc: std.mem.Allocator, data: []const u8): KittyImageData ! RaiiColError {
        return KittyImageData{ kind: KittyImageDataKind.Png, bytes: OwnedBytes.fromSlice(alloc, data)? };
    }

    fn byteLen(): u64 { return _.bytes.len as u64; }

    fn deinit(*_) { _.bytes.deinit(); }

    ~init() { _.deinit(); }
}

pub enum KittyAnimState: u8 {
    Stopped = 0,
    Loading = 1,
    Running = 2,
}

pub struct KittyAnimFrame {
    width: u32 = 0,
    height: u32 = 0,
    gap_ms: i32 = 40,
    data_gen: u64 = 1,
    data: KittyImageData,

    fn deinit(*_) { _.data.deinit(); }

    ~init() { _.deinit(); }
}

pub struct KittyImage {
    id: u32 = 0,
    number: u32 = 0,
    width: u32 = 0,
    height: u32 = 0,
    root_gen: u64 = 1,
    root_gap_ms: i32 = 40,
    current_frame: u32 = 1,
    anim_state: KittyAnimState = KittyAnimState.Stopped,
    anim_loops: u32 = 0,
    loops_done: u32 = 0,
    anim_gen: u64 = 1,
    last_touch: u64 = 0,
    root: KittyImageData,
    frames: ManagedVec<KittyAnimFrame>,

    fn totalBytes(): u64 {
        let total = _.root.byteLen();
        const fs = _.frames.asSlice();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) { total +|= fs[i].data.byteLen(); }
        return total;
    }

    fn frameCount(): u32 { return (1 + _.frames.len) as u32; }

    fn deinit(*_) {
        _.root.deinit();
        let fs = _.frames.asMutSlice();
        let i: usize = 0;
        while (i < fs.len) : (i += 1) { fs[i].deinit(); }
        _.frames.deinit();
    }

    ~init() { _.deinit(); }
}

pub enum KittyAnchorKind: u8 {
    Absolute = 0,
    Relative = 1,
    Virtual = 2,
}

pub struct KittyPlacementAnchor {
    kind: KittyAnchorKind = KittyAnchorKind.Absolute,
    abs_row: u64 = 0,
    col: u64 = 0,
    parent_image_id: u32 = 0,
    parent_placement_id: u32 = 0,
    offset_col: i32 = 0,
    offset_row: i32 = 0,

    static fn absolute(abs_row: u64, col: u64): KittyPlacementAnchor {
        return KittyPlacementAnchor{ kind: KittyAnchorKind.Absolute, abs_row: abs_row, col: col };
    }

    static fn relative(parent_img: u32, parent_pl: u32, off_col: i32, off_row: i32): KittyPlacementAnchor {
        return KittyPlacementAnchor{
            kind: KittyAnchorKind.Relative,
            parent_image_id: parent_img,
            parent_placement_id: parent_pl,
            offset_col: off_col,
            offset_row: off_row,
        };
    }

    static fn virtual(): KittyPlacementAnchor { return KittyPlacementAnchor{ kind: KittyAnchorKind.Virtual }; }
}

pub struct KittyPlacement {
    image_id: u32 = 0,
    placement_id: u32 = 0,
    alt_screen: bool = false,
    anchor: KittyPlacementAnchor = KittyPlacementAnchor{},
    src_x: u32 = 0,
    src_y: u32 = 0,
    src_w: u32 = 0,
    src_h: u32 = 0,
    cell_x_off: u32 = 0,
    cell_y_off: u32 = 0,
    cols: u32 = 0,
    rows: u32 = 0,
    req_cols: u32 = 0,
    req_rows: u32 = 0,
    z_index: i32 = 0,
}

/// One coalesced rectangular run of `U+10EEEE` Kitty Unicode placeholder cells on screen.
pub struct KittyVirtualRun {
    image_id: u32 = 0,
    placement_id: u32 = 0,
    row: u64 = 0,
    col: u64 = 0,
    src_row: u32 = 0,
    src_col: u32 = 0,
    width_cols: u32 = 0,
    height_rows: u32 = 0,
}

/// Parameters for Kitty `a=d` placement/image deletion.
pub struct KittyDeleteParams {
    selector: KittyDeleteSelector = KittyDeleteSelector.AllVisible,
    free_data: bool = false,
    alt_screen: bool = false,
    image_id: u32 = 0,
    image_number: u32 = 0,
    placement_id: u32 = 0,
    id_range_end: u32 = 0,
    cursor_abs_row: u64 = 0,
    cursor_col: u64 = 0,
    cell_abs_row: u64 = 0,
    cell_col: u64 = 0,
    z_index: i32 = 0,
}

/// Self-contained Kitty Graphics Store with memory quota, LRU image eviction, animation state
/// machine, virtual/relative/absolute placements, and complete `a=d` deletion modes.
pub struct KittyGraphicsStore {
    alloc: std.mem.Allocator,
    images: ManagedVec<KittyImage>,
    placements: ManagedVec<KittyPlacement>,
    revision: u64 = 0,
    next_id: u32 = 1,
    next_gen: u64 = 1,
    touch_clock: u64 = 0,
    stored_bytes: u64 = 0,
    quota_bytes: u64 = KM_DEFAULT_STORE_QUOTA,
    evictions: u64 = 0,

    static fn init(alloc: std.mem.Allocator): KittyGraphicsStore {
        return KittyGraphicsStore.withQuota(alloc, KM_DEFAULT_STORE_QUOTA);
    }

    static fn withQuota(alloc: std.mem.Allocator, quota_bytes: u64): KittyGraphicsStore {
        return KittyGraphicsStore{
            alloc: alloc,
            images: ManagedVec<KittyImage>.init(alloc),
            placements: ManagedVec<KittyPlacement>.init(alloc),
            revision: 0,
            next_id: 1,
            next_gen: 1,
            touch_clock: 0,
            stored_bytes: 0,
            quota_bytes: quota_bytes,
            evictions: 0,
        };
    }

    fn imageCount(): usize { return _.images.len; }
    fn placementCount(): usize { return _.placements.len; }
    fn currentRevision(): u64 { return _.revision; }
    fn usedBytes(): u64 { return _.stored_bytes; }

    fn getImage(image_id: u32): usize? {
        const imgs = _.images.asSlice();
        let i: usize = 0;
        while (i < imgs.len) : (i += 1) { if (imgs[i].id == image_id) return i; }
        return null;
    }

    fn findImageByNumber(num: u32): usize? {
        if (num == 0) return null;
        const imgs = _.images.asSlice();
        let i: usize = imgs.len;
        while (i > 0) {
            i -= 1;
            if (imgs[i].number == num) return i;
        }
        return null;
    }

    fn removePlacementsForImage(*_, image_id: u32) {
        let i: usize = _.placements.len;
        while (i > 0) {
            i -= 1;
            if (_.placements.asSlice()[i].image_id == image_id) * = _.placements.orderedRemove(i);
        }
    }

    fn removeImageAt(*_, idx: usize) {
        if (idx >= _.images.len) return;
        const iid = _.images.asSlice()[idx].id;
        const sz = _.images.asSlice()[idx].totalBytes();
        _.stored_bytes = _.stored_bytes -| sz;
        _.images.asMutSlice()[idx].deinit();
        * = _.images.orderedRemove(idx);
        _.removePlacementsForImage(iid);
    }

    fn evictForQuota(*_, incoming_bytes: u64, protected_id: u32) {
        if (_.quota_bytes == 0 || incoming_bytes > _.quota_bytes) return;
        while (_.images.len > 0 && _.stored_bytes +| incoming_bytes > _.quota_bytes) {
            let victim: usize? = null;
            let best_touch: u64 = 0xFFFF_FFFF_FFFF_FFFF;
            const imgs = _.images.asSlice();
            let i: usize = 0;
            while (i < imgs.len) : (i += 1) {
                if (imgs[i].id == protected_id) continue;
                if (victim == null || imgs[i].last_touch < best_touch) {
                    best_touch = imgs[i].last_touch;
                    victim = i;
                }
            }
            if (vi := victim) {
                _.removeImageAt(vi);
                _.evictions += 1;
            } else { break; }
        }
    }

    /// Uploads or replaces a Kitty image, enforcing `quota_bytes` via LRU eviction.
    /// Returns the assigned (or requested) `image_id`.
    fn putImage(
        *_, req_id: u32, number: u32, width: u32, height: u32, move root_data: KittyImageData
    ): u32 ! RaiiColError {
        let id = req_id;
        if (id == 0) {
            id = _.next_id;
            _.next_id +%= 1;
            if (_.next_id == 0) _.next_id = 1;
        }
        const incoming_bytes = root_data.byteLen();
        if (existing := _.getImage(id)) _.removeImageAt(existing);
        _.evictForQuota(incoming_bytes, id);
        _.touch_clock +%= 1;
        _.next_gen +%= 1;
        const img = KittyImage{
            id: id,
            number: number,
            width: width,
            height: height,
            root_gen: _.next_gen,
            root_gap_ms: 40,
            current_frame: 1,
            anim_state: KittyAnimState.Stopped,
            anim_loops: 0,
            loops_done: 0,
            anim_gen: _.next_gen,
            last_touch: _.touch_clock,
            root: move root_data,
            frames: ManagedVec<KittyAnimFrame>.init(_.alloc),
        };
        _.images.push(move img)?;
        _.stored_bytes +|= incoming_bytes;
        _.revision +%= 1;
        return id;
    }

    /// Appends an extra animation frame (frame >= 2) to `image_id`. Returns the 1-based frame index.
    fn addFrame(
        *_, image_id: u32, width: u32, height: u32, gap_ms: i32, move frame_data: KittyImageData
    ): (u32?) ! RaiiColError {
        const idx = _.getImage(image_id) ?? return null;
        const incoming = frame_data.byteLen();
        _.evictForQuota(incoming, image_id);
        const cur_idx = _.getImage(image_id) ?? return null;
        _.next_gen +%= 1;
        _.touch_clock +%= 1;
        const frame = KittyAnimFrame{
            width: width,
            height: height,
            gap_ms: if (gap_ms == 0) 40 else gap_ms,
            data_gen: _.next_gen,
            data: move frame_data,
        };
        let imgs = _.images.asMutSlice();
        imgs[cur_idx].frames.push(move frame)?;
        imgs[cur_idx].last_touch = _.touch_clock;
        imgs[cur_idx].anim_gen = _.next_gen;
        _.stored_bytes +|= incoming;
        _.revision +%= 1;
        return imgs[cur_idx].frameCount();
    }

    /// Updates animation playback state (`Stopped`, `Loading`, `Running`) and loop limit.
    fn setAnimState(*_, image_id: u32, state: KittyAnimState, loops: u32, root_gap_ms: i32): bool {
        const idx = _.getImage(image_id) ?? return false;
        _.next_gen +%= 1;
        let imgs = _.images.asMutSlice();
        imgs[idx].anim_state = state;
        imgs[idx].anim_loops = loops;
        if (root_gap_ms != 0) imgs[idx].root_gap_ms = root_gap_ms;
        if (state == KittyAnimState.Stopped) imgs[idx].loops_done = 0;
        imgs[idx].anim_gen = _.next_gen;
        _.revision +%= 1;
        return true;
    }

    /// Advances the active animation frame for image at index `idx` per Kitty animation rules.
    /// Returns the new 1-based active frame number, or `null` when stopped/parked.
    fn advanceFrameAt(*_, idx: usize): u32? {
        if (idx >= _.images.len) return null;
        let imgs = _.images.asMutSlice();
        const extra = imgs[idx].frames.len;
        if (extra == 0 || imgs[idx].anim_state == KittyAnimState.Stopped) return null;
        const total: u32 = (1 + extra) as u32;
        const cur: u32 = if (imgs[idx].current_frame >= 1 && imgs[idx].current_frame <= total)
            imgs[idx].current_frame
        else
            1;
        if (cur < total) {
            imgs[idx].current_frame = cur + 1;
            _.revision +%= 1;
            return imgs[idx].current_frame;
        }
        // Reached the final frame: Loading parks until more frames arrive; Running checks loop cap.
        if (imgs[idx].anim_state == KittyAnimState.Loading) return null;
        // anim_loops: 0/1 = infinite, N > 1 = N - 1 full loops.
        if (imgs[idx].anim_loops > 1) {
            imgs[idx].loops_done += 1;
            if (imgs[idx].loops_done >= imgs[idx].anim_loops - 1) {
                imgs[idx].anim_state = KittyAnimState.Stopped;
                _.revision +%= 1;
                return null;
            }
        }
        imgs[idx].current_frame = 1;
        _.revision +%= 1;
        return 1;
    }

    /// Adds or replaces a placement (replacing any existing placement sharing `(image_id, placement_id)`
    /// on the same screen when `placement_id != 0`).
    fn addPlacement(*_, pl: KittyPlacement): bool ! RaiiColError {
        const img_idx = _.getImage(pl.image_id) ?? return false;
        _.touch_clock +%= 1;
        _.images.asMutSlice()[img_idx].last_touch = _.touch_clock;
        if (pl.placement_id != 0) {
            let i: usize = _.placements.len;
            while (i > 0) {
                i -= 1;
                const ex = _.placements.asSlice()[i];
                if (ex.image_id == pl.image_id && ex.placement_id == pl.placement_id && ex.alt_screen == pl.alt_screen) {
                    * = _.placements.orderedRemove(i);
                }
            }
        }
        _.placements.push(pl)?;
        _.revision +%= 1;
        return true;
    }

    fn hasAnyPlacement(image_id: u32): bool {
        const pls = _.placements.asSlice();
        let i: usize = 0;
        while (i < pls.len) : (i += 1) { if (pls[i].image_id == image_id) return true; }
        return false;
    }

    fn pruneUnreferencedImages(*_) {
        let i: usize = _.images.len;
        while (i > 0) {
            i -= 1;
            if (!_.hasAnyPlacement(_.images.asSlice()[i].id)) _.removeImageAt(i);
        }
    }

    /// Executes Kitty `a=d` deletion modes (all, id, number, cursor, cell, cell+z, column, row,
    /// z-index, id range, animation frames). Returns count of deleted placements/frames.
    fn deletePlacements(*_, params: KittyDeleteParams): usize {
        let removed: usize = 0;
        if (params.selector == KittyDeleteSelector.Frames) {
            if (idx := _.getImage(params.image_id)) {
                let imgs = _.images.asMutSlice();
                let fs = imgs[idx].frames.asMutSlice();
                let fi: usize = 0;
                while (fi < fs.len) : (fi += 1) {
                    _.stored_bytes = _.stored_bytes -| fs[fi].data.byteLen();
                    fs[fi].deinit();
                    removed += 1;
                }
                imgs[idx].frames.clearRetainingCapacity();
                imgs[idx].current_frame = 1;
                imgs[idx].anim_state = KittyAnimState.Stopped;
                _.revision +%= 1;
            }
            return removed;
        }
        let target_img_id = params.image_id;
        if (params.selector == KittyDeleteSelector.ByNumber) {
            if (idx := _.findImageByNumber(params.image_number)) {
                target_img_id = _.images.asSlice()[idx].id;
            } else { return 0; }
        }
        let i: usize = _.placements.len;
        while (i > 0) {
            i -= 1;
            const pl = _.placements.asSlice()[i];
            if (pl.alt_screen != params.alt_screen) continue;
            let hit = false;
            switch (params.selector) {
                .AllVisible => { hit = true; },
                .ById, .ByNumber => {
                    hit = pl.image_id == target_img_id
                        && (params.placement_id == 0 || pl.placement_id == params.placement_id);
                },
                .ByIdRange => {
                    const lo = params.image_id;
                    const hi = if (params.id_range_end >= lo) params.id_range_end else lo;
                    hit = pl.image_id >= lo && pl.image_id <= hi;
                },
                .ByZIndex => { hit = pl.z_index == params.z_index; },
                .AtCursor => { hit = placementCoversCell(pl, params.cursor_abs_row, params.cursor_col); },
                .AtCell => { hit = placementCoversCell(pl, params.cell_abs_row, params.cell_col); },
                .AtCellZ => {
                    hit = pl.z_index == params.z_index
                        && placementCoversCell(pl, params.cell_abs_row, params.cell_col);
                },
                .ByColumn => { hit = placementCoversCol(pl, params.cell_col); },
                .ByRow => { hit = placementCoversRow(pl, params.cell_abs_row); },
                .Frames => { hit = false; },
            }
            if (hit) {
                * = _.placements.orderedRemove(i);
                removed += 1;
            }
        }
        if (params.free_data) {
            if (params.selector == KittyDeleteSelector.AllVisible) {
                _.pruneUnreferencedImages();
            } else if (params.selector == KittyDeleteSelector.ById || params.selector == KittyDeleteSelector.ByNumber) {
                if (target_img_id != 0 && !_.hasAnyPlacement(target_img_id)) {
                    if (idx := _.getImage(target_img_id)) _.removeImageAt(idx);
                }
            } else if (removed > 0) {
                _.pruneUnreferencedImages();
            }
        }
        if (removed > 0 || params.free_data) _.revision +%= 1;
        return removed;
    }

    fn clear(*_) {
        let imgs = _.images.asMutSlice();
        let i: usize = 0;
        while (i < imgs.len) : (i += 1) { imgs[i].deinit(); }
        _.images.clearRetainingCapacity();
        _.placements.clearRetainingCapacity();
        _.stored_bytes = 0;
        _.revision +%= 1;
    }

    fn deinit(*_) {
        _.clear();
        _.images.deinit();
        _.placements.deinit();
    }

    ~init() { _.deinit(); }
}

fn placementCoversCell(pl: KittyPlacement, abs_row: u64, col: u64): bool {
    if (pl.anchor.kind != KittyAnchorKind.Absolute) return false;
    const w: u64 = if (pl.cols > 0) (pl.cols as u64) else 1;
    const h: u64 = if (pl.rows > 0) (pl.rows as u64) else 1;
    return abs_row >= pl.anchor.abs_row && abs_row < pl.anchor.abs_row +| h
        && col >= pl.anchor.col && col < pl.anchor.col +| w;
}

fn placementCoversCol(pl: KittyPlacement, col: u64): bool {
    if (pl.anchor.kind != KittyAnchorKind.Absolute) return false;
    const w: u64 = if (pl.cols > 0) (pl.cols as u64) else 1;
    return col >= pl.anchor.col && col < pl.anchor.col +| w;
}

fn placementCoversRow(pl: KittyPlacement, abs_row: u64): bool {
    if (pl.anchor.kind != KittyAnchorKind.Absolute) return false;
    const h: u64 = if (pl.rows > 0) (pl.rows as u64) else 1;
    return abs_row >= pl.anchor.abs_row && abs_row < pl.anchor.abs_row +| h;
}

// --- Content-Addressed Media Keys, GPU Ops, & MediaSnapshot ---

/// Kind of texture slot managed by `MediaCache`.
pub enum MediaTexKind: u8 {
    Kitty = 0,
    Glyph = 1,
}

/// Content-addressed key identifying one uploaded Kitty crop or rasterized custom glyph.
pub struct MediaTexKey {
    kind: MediaTexKind = MediaTexKind.Kitty,
    id: u32 = 0,
    frame: u32 = 0,
    sx: u32 = 0,
    sy: u32 = 0,
    sw: u32 = 0,
    sh: u32 = 0,
    rev: u64 = 0,

    fn eql(other: MediaTexKey): bool {
        return _.kind == other.kind && _.id == other.id && _.frame == other.frame
            && _.sx == other.sx && _.sy == other.sy && _.sw == other.sw
            && _.sh == other.sh && _.rev == other.rev;
    }

    fn lessThan(other: MediaTexKey): bool {
        const ka = _.kind as u8;
        const kb = other.kind as u8;
        if (ka != kb) return ka < kb;
        if (_.id != other.id) return _.id < other.id;
        if (_.frame != other.frame) return _.frame < other.frame;
        if (_.sx != other.sx) return _.sx < other.sx;
        if (_.sy != other.sy) return _.sy < other.sy;
        if (_.sw != other.sw) return _.sw < other.sw;
        if (_.sh != other.sh) return _.sh < other.sh;
        return _.rev < other.rev;
    }
}

pub enum MediaGpuOpKind: u8 {
    Upload = 0,
    Replace = 1,
    Release = 2,
}

/// Host GPU texture mutation planned by `planMediaSync` or `planReleaseAll`.
pub struct MediaGpuOp {
    kind: MediaGpuOpKind = MediaGpuOpKind.Release,
    slot_key: MediaTexKey = MediaTexKey{},
    image_id: ImageId = ImageId.none(),
    width: u32 = 0,
    height: u32 = 0,
    rgba: OwnedBytes,

    static fn upload(slot_key: MediaTexKey, width: u32, height: u32, move rgba: OwnedBytes): MediaGpuOp {
        return MediaGpuOp{
            kind: MediaGpuOpKind.Upload,
            slot_key: slot_key,
            image_id: ImageId.none(),
            width: width,
            height: height,
            rgba: move rgba,
        };
    }

    static fn replace(
        slot_key: MediaTexKey, image_id: ImageId, width: u32, height: u32, move rgba: OwnedBytes
    ): MediaGpuOp {
        return MediaGpuOp{
            kind: MediaGpuOpKind.Replace,
            slot_key: slot_key,
            image_id: image_id,
            width: width,
            height: height,
            rgba: move rgba,
        };
    }

    static fn releaseOp(alloc: std.mem.Allocator, image_id: ImageId): MediaGpuOp {
        return MediaGpuOp{
            kind: MediaGpuOpKind.Release,
            slot_key: MediaTexKey{},
            image_id: image_id,
            width: 0,
            height: 0,
            rgba: OwnedBytes.init(alloc),
        };
    }

    fn takeRgba(*_): OwnedBytes {
        const out = OwnedBytes{ alloc: _.rgba.alloc, buf: _.rgba.buf, len: _.rgba.len, items: _.rgba.items };
        _.rgba.buf = &.{};
        _.rgba.len = 0;
        _.rgba.items = &.{};
        return out;
    }

    fn deinit(*_) { _.rgba.deinit(); }

    ~init() { _.deinit(); }
}

/// Helper to cleanly deinit all `MediaGpuOp` entries inside a `ManagedVec<MediaGpuOp>`.
pub fn deinitMediaGpuOps(ops: *ManagedVec<MediaGpuOp>) {
    let s = ops.asMutSlice();
    let i: usize = 0;
    while (i < s.len) : (i += 1) { s[i].deinit(); }
    ops.clearRetainingCapacity();
}

/// Host-assigned texture handle returned by `executeMediaOps` for one `Upload` or `Replace`.
pub struct MediaUploadResult {
    slot_key: MediaTexKey = MediaTexKey{},
    image_id: ImageId = ImageId.none(),
}

/// One visible, viewport-clipped Kitty graphics draw sorted by `(z_index, key_a, key_b, seq)`.
pub struct ResolvedKittyDraw {
    key_a: u32 = 0,
    key_b: u32 = 0,
    seq: u32 = 0,
    z_index: i32 = 0,
    x_pt: f32 = 0.0,
    y_pt: f32 = 0.0,
    w_pt: f32 = 0.0,
    h_pt: f32 = 0.0,
    tex_key: MediaTexKey = MediaTexKey{},

    fn lessThan(other: ResolvedKittyDraw): bool {
        if (_.z_index != other.z_index) return _.z_index < other.z_index;
        if (_.key_a != other.key_a) return _.key_a < other.key_a;
        if (_.key_b != other.key_b) return _.key_b < other.key_b;
        return _.seq < other.seq;
    }
}

/// One custom glyph texture requested by the renderer for the current frame.
pub struct WantGlyphTex {
    cp: u32 = 0,
    fg: TermRgb = TermRgb{},
    box_w_pt: f32 = 0.0,
    box_h_pt: f32 = 0.0,
    ascent_pt: f32 = 0.0,
    scale_factor: f32 = 1.0,
    line_size: LineSize = LineSize.Single,
    tex_key: MediaTexKey = MediaTexKey{},
}

pub struct KmVirtSpan {
    row: u64 = 0,
    col_start: u64 = 0,
    col_end: u64 = 0,

    fn lessThan(other: KmVirtSpan): bool {
        if (_.row != other.row) return _.row < other.row;
        if (_.col_start != other.col_start) return _.col_start < other.col_start;
        return _.col_end < other.col_end;
    }
}

pub struct KmIdxEntry {
    k1: u32 = 0,
    k2: u32 = 0,
    idx: usize = 0,

    fn lessThan(other: KmIdxEntry): bool {
        if (_.k1 != other.k1) return _.k1 < other.k1;
        if (_.k2 != other.k2) return _.k2 < other.k2;
        return _.idx < other.idx;
    }
}

/// Immutable-to-renderer snapshot of visible Kitty placements, placeholder runs, and glyph defs.
pub struct MediaSnapshot {
    alloc: std.mem.Allocator,
    kitty_rev: u64 = 0,
    glyph_rev: u64 = 0,
    draws: ManagedVec<ResolvedKittyDraw>,
    glyph_entries: ManagedVec<GlyphEntry>,
    virtual_runs: ManagedVec<KittyVirtualRun>,
    virtual_spans: ManagedVec<KmVirtSpan>,
    needs_sync: bool = false,

    static fn empty(alloc: std.mem.Allocator): MediaSnapshot {
        return MediaSnapshot{
            alloc: alloc,
            kitty_rev: 0,
            glyph_rev: 0,
            draws: ManagedVec<ResolvedKittyDraw>.init(alloc),
            glyph_entries: ManagedVec<GlyphEntry>.init(alloc),
            virtual_runs: ManagedVec<KittyVirtualRun>.init(alloc),
            virtual_spans: ManagedVec<KmVirtSpan>.init(alloc),
            needs_sync: false,
        };
    }

    /// Return the index of custom glyph `cp` in `glyph_entries` (sorted by `cp`), or `null`.
    fn findGlyph(cp: u32): usize? {
        const ents = _.glyph_entries.asSlice();
        let lo: usize = 0;
        let hi: usize = ents.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mid_cp = ents[mid].cp;
            if (mid_cp == cp) return mid;
            if (mid_cp < cp) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    /// Return `true` when viewport cell `(row, col)` falls inside any `U+10EEEE` virtual run.
    fn hasVirtualPlaceholder(row: u64, col: u64): bool {
        const spans = _.virtual_spans.asSlice();
        let lo: usize = 0;
        let hi: usize = spans.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const s = spans[mid];
            if (s.row < row || (s.row == row && s.col_start <= col)) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        if (lo == 0) return false;
        const cand = spans[lo - 1];
        return cand.row == row && col < cand.col_end;
    }

    fn clearGlyphEntries(*_) {
        let ents = _.glyph_entries.asMutSlice();
        let i: usize = 0;
        while (i < ents.len) : (i += 1) { ents[i].deinit(); }
        _.glyph_entries.clearRetainingCapacity();
    }

    /// Clones registered custom glyph entries into this snapshot and sorts by `cp`.
    fn cloneGlyphEntries(*_, src: []const GlyphEntry, rev: u64): void ! RaiiColError {
        if (_.glyph_rev == rev) return;
        _.glyph_rev = rev;
        _.clearGlyphEntries();
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            const cloned = src[i].clone(_.alloc)?;
            _.glyph_entries.push(move cloned)?;
        }
        // Insertion sort by ascending `cp` (typically small glyph registry).
        let ents = _.glyph_entries.asMutSlice();
        let si: usize = 1;
        while (si < ents.len) : (si += 1) {
            let j = si;
            while (j > 0 && ents[j].cp < ents[j - 1].cp) {
                const tmp = ents[j - 1];
                ents[j - 1] = ents[j];
                ents[j] = tmp;
                j -= 1;
            }
        }
        _.needs_sync = true;
    }

    fn deinit(*_) {
        _.clearGlyphEntries();
        _.draws.deinit();
        _.glyph_entries.deinit();
        _.virtual_runs.deinit();
        _.virtual_spans.deinit();
    }

    ~init() { _.deinit(); }
}

// --- Texture Keys & Frame Accessors ---

pub fn kittyTexKey(image_id: u32, frame: u32, sx: u32, sy: u32, sw: u32, sh: u32, rev: u64): MediaTexKey {
    return MediaTexKey{
        kind: MediaTexKind.Kitty,
        id: image_id,
        frame: frame,
        sx: sx,
        sy: sy,
        sw: sw,
        sh: sh,
        rev: rev,
    };
}

pub fn kmQuantizeAscent(ascent_pt: f32): u32 {
    if (std.math.isNan(ascent_pt) || std.math.isInf(ascent_pt) || !(ascent_pt > 0.0)) return 0;
    const scaled: f32 = @round(ascent_pt * 16.0);
    if (!(scaled > 0.0)) return 0;
    if (scaled >= 65535.0) return 65535;
    return scaled as u32;
}

pub fn glyphTexKey(
    cp: u32, fg: TermRgb, width_px: u32, height_px: u32, ascent_pt: f32, line_size: LineSize, glyph_rev: u64
): MediaTexKey {
    return MediaTexKey{
        kind: MediaTexKind.Glyph,
        id: cp,
        frame: fg.packU32(),
        sx: line_size.toBits() as u32,
        sy: kmQuantizeAscent(ascent_pt),
        sw: width_px,
        sh: height_px,
        rev: glyph_rev,
    };
}

pub fn kmActiveFrame(img: &KittyImage): u32 {
    const total = img.frameCount();
    if (img.current_frame >= 1 && img.current_frame <= total) return img.current_frame;
    return 1;
}

pub struct KmFrameDims {
    width: u32 = 0,
    height: u32 = 0,
}

pub fn kmFrameDims(img: &KittyImage, frame_num: u32): KmFrameDims {
    if (frame_num <= 1) return KmFrameDims{ width: img.width, height: img.height };
    const fi: usize = (frame_num - 2) as usize;
    const fs = img.frames.asSlice();
    if (fi >= fs.len) return KmFrameDims{ width: 0, height: 0 };
    return KmFrameDims{ width: fs[fi].width, height: fs[fi].height };
}

pub fn kmFrameGapMs(img: &KittyImage, frame_num: u32): i32 {
    if (frame_num <= 1) return img.root_gap_ms;
    const fi: usize = (frame_num - 2) as usize;
    const fs = img.frames.asSlice();
    if (fi >= fs.len) return 0;
    return fs[fi].gap_ms;
}

pub fn kmFrameFingerprint(img: &KittyImage, frame_num: u32): u64 {
    if (frame_num <= 1) return img.root_gen;
    const fi: usize = (frame_num - 2) as usize;
    const fs = img.frames.asSlice();
    if (fi >= fs.len) return 0;
    return fs[fi].data_gen;
}

// --- Pure-CP RGBA / RGB / PNG Frame Decoding & Cropping (0-Leak RAII) ---

pub struct KmDecodedRgba {
    width: u32 = 0,
    height: u32 = 0,
    rgba: OwnedBytes,

    fn takeRgba(*_): OwnedBytes {
        const out = OwnedBytes{ alloc: _.rgba.alloc, buf: _.rgba.buf, len: _.rgba.len, items: _.rgba.items };
        _.rgba.buf = &.{};
        _.rgba.len = 0;
        _.rgba.items = &.{};
        return out;
    }

    fn deinit(*_) { _.rgba.deinit(); }

    ~init() { _.deinit(); }
}

/// Crop `[sx..sx+sw, sy..sy+sh)` from a tightly packed `img_w * img_h * 4` RGBA8 buffer.
pub fn cropRgbaRect(
    alloc: std.mem.Allocator, rgba: []const u8, img_w: u32, img_h: u32, sx: u32, sy: u32, sw: u32, sh: u32
): (OwnedBytes?) ! RaiiColError {
    if (img_w == 0 || img_h == 0 || sw == 0 || sh == 0) return null;
    const total_pixels: u64 = (img_w as u64) * (img_h as u64);
    if (total_pixels > KM_MAX_IMAGE_PIXELS) return null;
    if ((rgba.len as u64) != total_pixels * 4) return null;
    if (sx >= img_w || sy >= img_h) return null;
    const cw: usize = (if (sw < img_w - sx) sw else (img_w - sx)) as usize;
    const ch: usize = (if (sh < img_h - sy) sh else (img_h - sy)) as usize;
    if (cw == 0 || ch == 0) return null;
    if (sx == 0 && sy == 0 && cw == (img_w as usize) && ch == (img_h as usize)) {
        return OwnedBytes.fromSlice(alloc, rgba)?;
    }
    const stride: usize = (img_w as usize) * 4;
    const row_bytes: usize = cw * 4;
    const x_off: usize = (sx as usize) * 4;
    let out = OwnedBytes.init(alloc);
    out.reserve(row_bytes * ch)?;
    let y: usize = 0;
    while (y < ch) : (y += 1) {
        const start = ((sy as usize) + y) * stride + x_off;
        out.appendSlice(rgba[start .. start + row_bytes])?;
    }
    return out;
}

pub fn kmCropWithDims(
    alloc: std.mem.Allocator, rgba: []const u8, img_w: u32, img_h: u32, sx: u32, sy: u32, sw: u32, sh: u32
): (KmDecodedRgba?) ! RaiiColError {
    if (img_w == 0 || img_h == 0 || sw == 0 || sh == 0 || sx >= img_w || sy >= img_h) return null;
    const cw: u32 = if (sw < img_w - sx) sw else (img_w - sx);
    const ch: u32 = if (sh < img_h - sy) sh else (img_h - sy);
    let px = (cropRgbaRect(alloc, rgba, img_w, img_h, sx, sy, cw, ch)?) ?? return null;
    return KmDecodedRgba{ width: cw, height: ch, rgba: move px };
}

pub fn kmCropRgbToRgba(
    alloc: std.mem.Allocator, rgb: []const u8, img_w: u32, img_h: u32, sx: u32, sy: u32, sw: u32, sh: u32
): (KmDecodedRgba?) ! RaiiColError {
    if (img_w == 0 || img_h == 0 || sw == 0 || sh == 0) return null;
    const total_pixels: u64 = (img_w as u64) * (img_h as u64);
    if (total_pixels > KM_MAX_IMAGE_PIXELS || (rgb.len as u64) != total_pixels * 3) return null;
    if (sx >= img_w || sy >= img_h) return null;
    const cw: u32 = if (sw < img_w - sx) sw else (img_w - sx);
    const ch: u32 = if (sh < img_h - sy) sh else (img_h - sy);
    if (cw == 0 || ch == 0) return null;
    const cw_u: usize = cw as usize;
    const ch_u: usize = ch as usize;
    const stride: usize = (img_w as usize) * 3;
    const x_off: usize = (sx as usize) * 3;
    let out = OwnedBytes.init(alloc);
    out.reserve(cw_u * ch_u * 4)?;
    let y: usize = 0;
    while (y < ch_u) : (y += 1) {
        const row_start = ((sy as usize) + y) * stride + x_off;
        let x: usize = 0;
        while (x < cw_u) : (x += 1) {
            const s = row_start + x * 3;
            out.appendByte(rgb[s])?;
            out.appendByte(rgb[s + 1])?;
            out.appendByte(rgb[s + 2])?;
            out.appendByte(255)?;
        }
    }
    return KmDecodedRgba{ width: cw, height: ch, rgba: move out };
}

fn readU32Be(b: []const u8, off: usize): u32 {
    return ((b[off] as u32) << 24)
        | ((b[off + 1] as u32) << 16)
        | ((b[off + 2] as u32) << 8)
        | (b[off + 3] as u32);
}

/// Allocator-injected, 0-leak PNG -> straight RGBA8 decoder reusing `cap:image` `Png.parseHeader`
/// + `Png.unfilterRow` and `cap:zlib` `decompressZlib` (supports 8-bit non-interlaced RGBA, RGB,
/// Grayscale, GrayscaleAlpha, and Indexed PLTE+tRNS PNGs).
pub fn kmDecodePngBytes(alloc: std.mem.Allocator, src: []const u8): (KmDecodedRgba?) ! RaiiColError {
    const hdr = Png.parseHeader(src) catch return null;
    if (hdr.width == 0 || hdr.height == 0 || hdr.bit_depth != 8 || hdr.interlaced) return null;
    const pixels: u64 = (hdr.width as u64) * (hdr.height as u64);
    if (pixels > KM_MAX_IMAGE_PIXELS) return null;
    let idat = OwnedBytes.init(alloc);
    let palette = OwnedBytes.init(alloc);
    let trns = OwnedBytes.init(alloc);
    let off: usize = 8;
    while (off + 12 <= src.len) {
        const clen = readU32Be(src, off) as usize;
        if (off + 12 + clen > src.len) return null;
        const tag = src[off + 4 .. off + 8];
        const body = src[off + 8 .. off + 8 + clen];
        if (std.mem.eql(u8, tag, "IDAT")) {
            idat.appendSlice(body)?;
        } else if (std.mem.eql(u8, tag, "PLTE")) {
            palette.clearRetainingCapacity();
            palette.appendSlice(body)?;
        } else if (std.mem.eql(u8, tag, "tRNS")) {
            trns.clearRetainingCapacity();
            trns.appendSlice(body)?;
        } else if (std.mem.eql(u8, tag, "IEND")) {
            break;
        }
        off += 12 + clen;
    }
    if (idat.len == 0) return null;
    const bpp: usize = switch (hdr.color_type) {
        .Grayscale => 1,
        .Rgb => 3,
        .Indexed => 1,
        .GrayscaleAlpha => 2,
        .Rgba => 4,
    };
    const row_bytes: usize = (hdr.width as usize) * bpp;
    const expected_raw: usize = (hdr.height as usize) * (row_bytes + 1);
    let scratch_pool = std.heap.ArenaAllocator.init(alloc);
    defer scratch_pool.deinit();
    let opts = ZlibOptions{};
    opts.max_output_bytes = expected_raw + 1024;
    const raw_scanlines = decompressZlib(scratch_pool.allocator(), idat.asSlice(), opts) catch return null;
    if (raw_scanlines.len < expected_raw) return null;
    let prev_row = OwnedBytes.init(alloc);
    prev_row.reserve(row_bytes)?;
    prev_row.len = row_bytes;
    prev_row.items = prev_row.buf[0..row_bytes];
    @memset(prev_row.items, 0);
    let cur_row = OwnedBytes.init(alloc);
    cur_row.reserve(row_bytes)?;
    cur_row.len = row_bytes;
    cur_row.items = cur_row.buf[0..row_bytes];
    let rgba = OwnedBytes.init(alloc);
    rgba.reserve((pixels as usize) * 4)?;
    const pal_s = palette.asSlice();
    const trns_s = trns.asSlice();
    let y: usize = 0;
    while (y < (hdr.height as usize)) : (y += 1) {
        const line_off = y * (row_bytes + 1);
        const filter_type = raw_scanlines[line_off];
        if (filter_type > 4) return null;
        const filtered = raw_scanlines[line_off + 1 .. line_off + 1 + row_bytes];
        if (!Png.unfilterRow(filter_type, bpp, filtered, prev_row.asSlice(), cur_row.asMutSlice())) return null;
        const row_s = cur_row.asSlice();
        let x: usize = 0;
        while (x < (hdr.width as usize)) : (x += 1) {
            switch (hdr.color_type) {
                .Rgba => {
                    const p = x * 4;
                    rgba.appendByte(row_s[p])?;
                    rgba.appendByte(row_s[p + 1])?;
                    rgba.appendByte(row_s[p + 2])?;
                    rgba.appendByte(row_s[p + 3])?;
                },
                .Rgb => {
                    const p = x * 3;
                    rgba.appendByte(row_s[p])?;
                    rgba.appendByte(row_s[p + 1])?;
                    rgba.appendByte(row_s[p + 2])?;
                    rgba.appendByte(255)?;
                },
                .Grayscale => {
                    const g = row_s[x];
                    rgba.appendByte(g)?;
                    rgba.appendByte(g)?;
                    rgba.appendByte(g)?;
                    rgba.appendByte(255)?;
                },
                .GrayscaleAlpha => {
                    const p = x * 2;
                    const g = row_s[p];
                    rgba.appendByte(g)?;
                    rgba.appendByte(g)?;
                    rgba.appendByte(g)?;
                    rgba.appendByte(row_s[p + 1])?;
                },
                .Indexed => {
                    const idx: usize = row_s[x] as usize;
                    if (idx * 3 + 2 < pal_s.len) {
                        rgba.appendByte(pal_s[idx * 3])?;
                        rgba.appendByte(pal_s[idx * 3 + 1])?;
                        rgba.appendByte(pal_s[idx * 3 + 2])?;
                        const a: u8 = if (idx < trns_s.len) trns_s[idx] else 255;
                        rgba.appendByte(a)?;
                    } else {
                        rgba.appendByte(0)?;
                        rgba.appendByte(0)?;
                        rgba.appendByte(0)?;
                        rgba.appendByte(255)?;
                    }
                },
            }
        }
        @memcpy(prev_row.asMutSlice(), cur_row.asSlice());
    }
    return KmDecodedRgba{ width: hdr.width, height: hdr.height, rgba: move rgba };
}

pub fn kmDecodeImageData(
    alloc: std.mem.Allocator, data: &KittyImageData, w: u32, h: u32
): (KmDecodedRgba?) ! RaiiColError {
    switch (data.kind) {
        .Rgba => {
            if (w == 0 || h == 0) return null;
            const pixels: u64 = (w as u64) * (h as u64);
            if (pixels > KM_MAX_IMAGE_PIXELS) return null;
            const raw = data.bytes.asSlice();
            if ((raw.len as u64) != pixels * 4) return null;
            return KmDecodedRgba{ width: w, height: h, rgba: OwnedBytes.fromSlice(alloc, raw)? };
        },
        .Rgb => return kmCropRgbToRgba(alloc, data.bytes.asSlice(), w, h, 0, 0, w, h),
        .Png => return kmDecodePngBytes(alloc, data.bytes.asSlice()),
    }
}

/// Convert a Kitty image frame (`1` = root, `>= 2` = extra frame) into straight RGBA8.
pub fn decodeKittyFrameRgba(
    alloc: std.mem.Allocator, store: &KittyGraphicsStore, image_id: u32, frame_num: u32
): (KmDecodedRgba?) ! RaiiColError {
    if (frame_num == 0) return null;
    const idx = store.getImage(image_id) ?? return null;
    const imgs = store.images.asSlice();
    if (frame_num == 1) return kmDecodeImageData(alloc, &imgs[idx].root, imgs[idx].width, imgs[idx].height);
    const fi: usize = (frame_num - 2) as usize;
    const fs = imgs[idx].frames.asSlice();
    if (fi >= fs.len) return null;
    return kmDecodeImageData(alloc, &fs[fi].data, fs[fi].width, fs[fi].height);
}
