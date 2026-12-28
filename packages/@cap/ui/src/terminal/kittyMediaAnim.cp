// Origin: Ported from _ref/blood/pkg/ui/terminal/kitty_media.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Pure LRU GPU texture sync planner (`MediaCache`, `planMediaSync`, `commitMediaSync`,
// `planReleaseAll`), in-memory PNG full-frame cache, overflow custom-glyph alpha-span cache,
// host texture pool executor, and per-pane `KittyAnimTracker` deadline scheduler.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { ImageId } from "../gpu/abi.cp";
import {
    GlyphAlphaSpan, RasterizedGlyph, rasterizeCustomGlyph, rasterizedGlyphSpans,
} from "./glyphRaster.cp";
import {
    KM_MAX_GLYPH_SLOTS, KM_MAX_IMAGE_PIXELS, KM_MAX_KITTY_SLOTS, KM_MAX_PENDING_BYTES,
    KM_MAX_PNG_CACHE_BYTES, KM_MAX_RESIDENT_BYTES, KM_NS_PER_MS, KittyAnimState, KittyGraphicsStore,
    KittyImageData, KmDecodedRgba, KmIdxEntry, MediaGpuOp, MediaGpuOpKind, MediaSnapshot, MediaTexKey,
    MediaTexKind, MediaUploadResult, ResolvedKittyDraw, WantGlyphTex, kittyTexKey, kmActiveFrame,
    kmCropRgbToRgba, kmCropWithDims, kmDecodePngBytes, kmFrameFingerprint, kmFrameGapMs,
} from "./kittyMediaCore.cp";
import { kmIdxFindK1, kmIdxHasK1, kmIndexImages, kmSortIdx } from "./kittyMediaPlace.cp";

// --- Constants & Cache Entry Types ---

const KM_MAX_FAILED_KEYS: usize = 256;
const KM_MAX_FAILED_DECODE: usize = 2048;
const KM_MAX_FALLBACK_GLYPHS: usize = 32;
const KM_MAX_FALLBACK_SPANS: usize = 256;
const KM_MAX_GLYPH_RASTERS_PER_SYNC: u64 = 96;
const KM_MAX_PNG_DECODE_BYTES_PER_SYNC: u64 = 64 * 1024 * 1024;

struct KmSlot {
    key: MediaTexKey = MediaTexKey{},
    image_id: ImageId = ImageId.none(),
    last_used: u64 = 0,
}

struct KmPngEntry {
    image_id: u32 = 0,
    frame: u32 = 0,
    rev: u64 = 0,
    width: u32 = 0,
    height: u32 = 0,
    rgba: OwnedBytes,
    last_used: u64 = 0,

    fn deinit(*_) { _.rgba.deinit(); }

    ~init() { _.deinit(); }
}

struct KmFallbackGlyph {
    key: MediaTexKey = MediaTexKey{},
    spans: ManagedVec<GlyphAlphaSpan>,
    last_used: u64 = 0,

    fn deinit(*_) { _.spans.deinit(); }

    ~init() { _.deinit(); }
}

struct KmSyncBudget {
    kitty_slots: u64 = 0,
    glyph_slots: u64 = 0,
    planned_kitty: u64 = 0,
    planned_glyph: u64 = 0,
    resident: u64 = 0,
    pending: u64 = 0,
    now_tick: u64 = 0,
}

enum KmCropStatus: u8 {
    Hit = 0,
    Failed = 1,
    Deferred = 2,
}

struct KmCropRes {
    status: KmCropStatus = KmCropStatus.Failed,
    width: u32 = 0,
    height: u32 = 0,
    rgba: OwnedBytes,

    static fn hit(width: u32, height: u32, move rgba: OwnedBytes): KmCropRes {
        return KmCropRes{ status: KmCropStatus.Hit, width: width, height: height, rgba: move rgba };
    }

    fn takeRgba(*_): OwnedBytes {
        const out = OwnedBytes{ alloc: _.rgba.alloc, buf: _.rgba.buf, len: _.rgba.len, items: _.rgba.items };
        _.rgba.buf = &.{};
        _.rgba.len = 0;
        _.rgba.items = &.{};
        return out;
    }

    static fn failed(alloc: std.mem.Allocator): KmCropRes {
        return KmCropRes{ status: KmCropStatus.Failed, rgba: OwnedBytes.init(alloc) };
    }

    static fn deferred(alloc: std.mem.Allocator): KmCropRes {
        return KmCropRes{ status: KmCropStatus.Deferred, rgba: OwnedBytes.init(alloc) };
    }

    fn deinit(*_) { _.rgba.deinit(); }

    ~init() { _.deinit(); }
}

// --- Pure LRU `MediaCache` ---

/// Pure LRU cache of uploaded Kitty/glyph GPU texture handles, decoded PNG full frames,
/// failed upload keys (suppressed until revision changes), and memoized overflow glyph spans.
pub struct MediaCache {
    alloc: std.mem.Allocator,
    slots: ManagedVec<KmSlot>,
    png_frames: ManagedVec<KmPngEntry>,
    png_bytes: u64 = 0,
    failed_keys: ManagedVec<MediaTexKey>,
    failed_decode: ManagedVec<MediaTexKey>,
    fallback_glyphs: ManagedVec<KmFallbackGlyph>,
    fallback_rev: u64 = 0,
    tick: u64 = 0,
    last_kitty_rev: u64 = 0,
    last_kitty_count: usize = 0,
    last_glyph_rev: u64 = 0,
    last_kitty_sig: u64 = 0,
    last_draws_len: usize = 0,
    last_glyph_sig: u64 = 0,
    last_glyphs_len: usize = 0,
    last_reserved_kitty_bytes: u64 = 0,
    last_reserved_glyph_bytes: u64 = 0,
    kitty_cursor: usize = 0,
    glyph_cursor: usize = 0,
    glyph_fb_cursor: usize = 0,
    max_kitty_slots: u64 = KM_MAX_KITTY_SLOTS,
    max_glyph_slots: u64 = KM_MAX_GLYPH_SLOTS,
    max_resident_bytes: u64 = KM_MAX_RESIDENT_BYTES,
    max_pending_bytes: u64 = KM_MAX_PENDING_BYTES,
    deferred_pending: bool = false,
    deferred_from_progress: bool = false,
    replaced_kitty_keys: ManagedVec<MediaTexKey>,
    retry_on_upload_fail: bool = false,
    fb_blocked_full: bool = false,

    static fn init(alloc: std.mem.Allocator): MediaCache {
        return MediaCache.withBudget(
            alloc,
            KM_MAX_KITTY_SLOTS,
            KM_MAX_GLYPH_SLOTS,
            KM_MAX_RESIDENT_BYTES,
            KM_MAX_PENDING_BYTES,
        );
    }

    static fn withBudget(
        alloc: std.mem.Allocator, max_kitty_slots: u64, max_glyph_slots: u64, max_resident_bytes: u64,
        max_pending_bytes: u64
    ): MediaCache {
        return MediaCache{
            alloc: alloc,
            slots: ManagedVec<KmSlot>.init(alloc),
            png_frames: ManagedVec<KmPngEntry>.init(alloc),
            failed_keys: ManagedVec<MediaTexKey>.init(alloc),
            failed_decode: ManagedVec<MediaTexKey>.init(alloc),
            fallback_glyphs: ManagedVec<KmFallbackGlyph>.init(alloc),
            replaced_kitty_keys: ManagedVec<MediaTexKey>.init(alloc),
            max_kitty_slots: max_kitty_slots,
            max_glyph_slots: max_glyph_slots,
            max_resident_bytes: max_resident_bytes,
            max_pending_bytes: max_pending_bytes,
        };
    }

    fn slotCount(): usize { return _.slots.len; }
    fn residentBytes(): u64 { return kmTotalResidentBytes(_.slots.asSlice()); }
    fn hasDeferredPending(): bool { return _.deferred_pending; }
    fn hasProgressDeferred(): bool { return _.deferred_from_progress; }
    fn fallbackRevision(): u64 { return _.fallback_rev; }

    fn isGlyphRasterFailed(key: MediaTexKey): bool {
        if (_.failed_decode.len == 0) return false;
        return kmContainsKey(_.failed_decode.asSlice(), kmGlyphRasterKey(key));
    }

    fn findFallbackGlyph(key: MediaTexKey): usize? {
        const s = _.fallback_glyphs.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].key.eql(key)) return i; }
        return null;
    }

    fn fallbackSpansAt(idx: usize): []const GlyphAlphaSpan {
        const s = _.fallback_glyphs.asSlice();
        if (idx >= s.len) return &.{};
        return s[idx].spans.asSlice();
    }

    fn lookup(key: MediaTexKey): ImageId? {
        const s = _.slots.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].key.eql(key) && !s[i].image_id.isNone()) return s[i].image_id; }
        return null;
    }

    fn hasAllKitty(snap: &MediaSnapshot): bool {
        const draws = snap.draws.asSlice();
        let i: usize = 0;
        while (i < draws.len) : (i += 1) { if (_.lookup(draws[i].tex_key) == null) return false; }
        return true;
    }

    fn clearPngFrames(*_) {
        let p = _.png_frames.asMutSlice();
        let i: usize = 0;
        while (i < p.len) : (i += 1) { p[i].deinit(); }
        _.png_frames.clearRetainingCapacity();
        _.png_bytes = 0;
    }

    fn clearFallbackGlyphs(*_) {
        let f = _.fallback_glyphs.asMutSlice();
        let i: usize = 0;
        while (i < f.len) : (i += 1) { f[i].deinit(); }
        _.fallback_glyphs.clearRetainingCapacity();
    }

    fn resetCursors(*_) {
        _.last_kitty_sig = 0; _.last_draws_len = 0; _.last_glyph_sig = 0; _.last_glyphs_len = 0;
        _.last_reserved_kitty_bytes = 0; _.last_reserved_glyph_bytes = 0;
        _.kitty_cursor = 0; _.glyph_cursor = 0; _.glyph_fb_cursor = 0;
        _.deferred_pending = false; _.deferred_from_progress = false;
        _.retry_on_upload_fail = false; _.fb_blocked_full = false;
        _.replaced_kitty_keys.clearRetainingCapacity();
    }

    fn deinit(*_) {
        _.clearPngFrames();
        _.clearFallbackGlyphs();
        _.slots.deinit();
        _.png_frames.deinit();
        _.failed_keys.deinit();
        _.failed_decode.deinit();
        _.fallback_glyphs.deinit();
        _.replaced_kitty_keys.deinit();
    }

    ~init() { _.deinit(); }
}

// --- Slot, Budget, Fingerprint, & Fallback Helpers ---

@inline
fn kmSlotBytes(key: MediaTexKey): u64 { return ((key.sw as u64) *| (key.sh as u64)) *| 4; }

@inline
fn kmFnvMixU64(h: u64, v: u64): u64 { return (h ^ v) *% 1099511628211; }

@inline
fn kmMixTexKey(h: u64, k: MediaTexKey): u64 {
    const tag: u64 = if (k.kind == MediaTexKind.Kitty) 1 else 2;
    const a = kmFnvMixU64(kmFnvMixU64(h, tag), ((k.id as u64) << 32) | (k.frame as u64));
    const b = kmFnvMixU64(a, ((k.sx as u64) << 32) | (k.sy as u64));
    const c = kmFnvMixU64(b, ((k.sw as u64) << 32) | (k.sh as u64));
    return kmFnvMixU64(c, k.rev);
}

@inline
fn kmGlyphRasterKey(key: MediaTexKey): MediaTexKey {
    return MediaTexKey{
        kind: key.kind, id: key.id, frame: 0,
        sx: key.sx, sy: key.sy, sw: key.sw, sh: key.sh, rev: key.rev,
    };
}

@inline
fn kmKittyFrameKey(key: MediaTexKey): MediaTexKey {
    return MediaTexKey{ kind: key.kind, id: key.id, frame: key.frame, sx: 0, sy: 0, sw: 0, sh: 0, rev: key.rev };
}

@inline
fn kmSameKittyRect(a: MediaTexKey, b: MediaTexKey): bool {
    return a.kind == MediaTexKind.Kitty && a.id == b.id
        && a.sx == b.sx && a.sy == b.sy && a.sw == b.sw && a.sh == b.sh;
}

fn kmContainsKey(keys: []const MediaTexKey, target: MediaTexKey): bool {
    let i: usize = 0;
    while (i < keys.len) : (i += 1) { if (keys[i].eql(target)) return true; }
    return false;
}

fn kmCountSlots(slots: []const KmSlot, kind: MediaTexKind): u64 {
    let count: u64 = 0;
    let i: usize = 0;
    while (i < slots.len) : (i += 1) { if (slots[i].key.kind == kind) count += 1; }
    return count;
}

fn kmTotalResidentBytes(slots: []const KmSlot): u64 {
    let total: u64 = 0;
    let i: usize = 0;
    while (i < slots.len) : (i += 1) { total +|= kmSlotBytes(slots[i].key); }
    return total;
}

fn kmEvictableBytes(slots: []const KmSlot, now_tick: u64): u64 {
    let total: u64 = 0;
    let i: usize = 0;
    while (i < slots.len) : (i += 1) { if (slots[i].last_used != now_tick) total +|= kmSlotBytes(slots[i].key); }
    return total;
}

fn kmDrawsWantKittyRect(draws: []const ResolvedKittyDraw, slot_key: MediaTexKey): bool {
    let i: usize = 0;
    while (i < draws.len) : (i += 1) { if (kmSameKittyRect(draws[i].tex_key, slot_key)) return true; }
    return false;
}

struct KmReservedPair {
    kitty: u64 = 0,
    glyph: u64 = 0,
}

fn kmReservedBytes(slots: []const KmSlot, draws: []const ResolvedKittyDraw, now_tick: u64): KmReservedPair {
    let kitty: u64 = 0;
    let glyph: u64 = 0;
    let i: usize = 0;
    while (i < slots.len) : (i += 1) {
        const slot = slots[i];
        const sz = kmSlotBytes(slot.key);
        if (slot.key.kind == MediaTexKind.Kitty) {
            if (slot.last_used == now_tick || kmDrawsWantKittyRect(draws, slot.key)) kitty +|= sz;
        } else { if (slot.last_used == now_tick) glyph +|= sz; }
    }
    return KmReservedPair{ kitty: kitty, glyph: glyph };
}

fn kmTouchSlot(cache: *MediaCache, key: MediaTexKey, tick: u64) {
    let slots = cache.slots.asMutSlice();
    let i: usize = 0;
    while (i < slots.len) : (i += 1) {
        if (slots[i].key.eql(key)) {
            slots[i].last_used = tick;
            return;
        }
    }
}

fn kmTouchFallback(cache: *MediaCache, key: MediaTexKey, tick: u64) {
    let fbs = cache.fallback_glyphs.asMutSlice();
    let i: usize = 0;
    while (i < fbs.len) : (i += 1) {
        if (fbs[i].key.eql(key)) {
            fbs[i].last_used = tick;
            return;
        }
    }
}

fn kmFindFallbackVictim(entries: []const KmFallbackGlyph, now_tick: u64): usize? {
    let best: usize? = null;
    let best_tick: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (entries[i].last_used != now_tick) {
            if (best == null || entries[i].last_used < best_tick) {
                best = i;
                best_tick = entries[i].last_used;
            }
        }
    }
    return best;
}

fn kmHasFallbackRoom(cache: &MediaCache, now_tick: u64): bool {
    return cache.fallback_glyphs.len < KM_MAX_FALLBACK_GLYPHS
        || kmFindFallbackVictim(cache.fallback_glyphs.asSlice(), now_tick) != null;
}

fn kmInsertFallback(
    cache: *MediaCache, key: MediaTexKey, move spans: ManagedVec<GlyphAlphaSpan>, now_tick: u64
): void ! RaiiColError {
    if (ei := cache.findFallbackGlyph(key)) {
        let fbs = cache.fallback_glyphs.asMutSlice();
        fbs[ei].spans.deinit();
        fbs[ei].spans = move spans;
        fbs[ei].last_used = now_tick;
        cache.fallback_rev +%= 1;
    } else {
        if (cache.fallback_glyphs.len >= KM_MAX_FALLBACK_GLYPHS) {
            if (vi := kmFindFallbackVictim(cache.fallback_glyphs.asSlice(), now_tick)) {
                cache.fallback_glyphs.asMutSlice()[vi].deinit();
                * = cache.fallback_glyphs.orderedRemove(vi);
            } else { return; }
        }
        cache.fallback_glyphs.push(KmFallbackGlyph{ key: key, spans: move spans, last_used: now_tick })?;
        cache.fallback_rev +%= 1;
    }
}

fn kmFindLruFiltered(slots: []const KmSlot, now_tick: u64, mode: u8, kind: MediaTexKind, target: MediaTexKey): usize? {
    let best: usize? = null;
    let best_tick: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    let i: usize = 0;
    while (i < slots.len) : (i += 1) {
        const s = slots[i];
        if (s.last_used == now_tick) continue;
        const ok = if (mode == 0) true
            else if (mode == 1) (s.key.kind == kind)
            else (!s.image_id.isNone() && kmSameKittyRect(s.key, target));
        if (ok && (best == null || s.last_used < best_tick)) { best = i; best_tick = s.last_used; }
    }
    return best;
}

fn kmFindLruAny(slots: []const KmSlot, now_tick: u64): usize? {
    return kmFindLruFiltered(slots, now_tick, 0, MediaTexKind.Kitty, MediaTexKey{});
}
fn kmFindLruKind(slots: []const KmSlot, kind: MediaTexKind, now_tick: u64): usize? {
    return kmFindLruFiltered(slots, now_tick, 1, kind, MediaTexKey{});
}
fn kmFindLruReplaceRect(slots: []const KmSlot, target: MediaTexKey, now_tick: u64): usize? {
    return kmFindLruFiltered(slots, now_tick, 2, MediaTexKind.Kitty, target);
}

fn kmIsGlyphKeyStale(media: &MediaSnapshot, key: MediaTexKey): bool {
    if (ei := media.findGlyph(key.id)) return media.glyph_entries.asSlice()[ei].gen != key.rev;
    return true;
}

fn kmIsKittySlotStaleIdx(store: &KittyGraphicsStore, img_idx_tbl: []const KmIdxEntry, key: MediaTexKey): bool {
    if (key.frame == 0) return true;
    const idx = kmIdxFindK1(img_idx_tbl, key.id) ?? return true;
    const img = &store.images.asSlice()[idx];
    const total = img.frameCount();
    if (key.frame > total) return true;
    return kmFrameFingerprint(img, key.frame) != key.rev;
}

fn kmRecordFailedCap(failed: *ManagedVec<MediaTexKey>, key: MediaTexKey, cap: usize): void ! RaiiColError {
    if (kmContainsKey(failed.asSlice(), key)) return;
    while (failed.len >= cap) { * = failed.orderedRemove(0); }
    failed.push(key)?;
}

fn kmPruneKittyFailed(
    store: &KittyGraphicsStore, img_idx_tbl: []const KmIdxEntry, failed: *ManagedVec<MediaTexKey>,
    clear_all: bool
): bool {
    let removed = false;
    let i: usize = failed.len;
    while (i > 0) {
        i -= 1;
        const fk = failed.asSlice()[i];
        if (fk.kind == MediaTexKind.Kitty && (clear_all || kmIsKittySlotStaleIdx(store, img_idx_tbl, fk))) {
            * = failed.orderedRemove(i);
            removed = true;
        }
    }
    return removed;
}

fn kmPruneGlyphFailed(media: &MediaSnapshot, failed: *ManagedVec<MediaTexKey>, clear_all: bool): bool {
    let removed = false;
    let i: usize = failed.len;
    while (i > 0) {
        i -= 1;
        const fk = failed.asSlice()[i];
        if (fk.kind == MediaTexKind.Glyph && (clear_all || kmIsGlyphKeyStale(media, fk))) {
            * = failed.orderedRemove(i);
            removed = true;
        }
    }
    return removed;
}

fn kmPruneStaleFallbacks(media: &MediaSnapshot, entries: *ManagedVec<KmFallbackGlyph>): bool {
    let removed = false;
    let i: usize = entries.len;
    while (i > 0) {
        i -= 1;
        if (kmIsGlyphKeyStale(media, entries.asSlice()[i].key)) {
            entries.asMutSlice()[i].deinit();
            * = entries.orderedRemove(i);
            removed = true;
        }
    }
    return removed;
}

fn kmPruneFailedKind(failed: *ManagedVec<MediaTexKey>, kind: MediaTexKind) {
    let i: usize = failed.len;
    while (i > 0) {
        i -= 1;
        if (failed.asSlice()[i].kind == kind) * = failed.orderedRemove(i);
    }
}

@inline
fn kmUsedSlots(b: KmSyncBudget, kind: MediaTexKind): u64 {
    return if (kind == MediaTexKind.Kitty) (b.kitty_slots + b.planned_kitty) else (b.glyph_slots + b.planned_glyph);
}

fn kmReleaseSlot(cache: *MediaCache, b: *KmSyncBudget, idx: usize, ops: *ManagedVec<MediaGpuOp>): u64 ! RaiiColError {
    const victim = cache.slots.asSlice()[idx];
    const sz = kmSlotBytes(victim.key);
    * = cache.slots.orderedRemove(idx);
    if (victim.key.kind == MediaTexKind.Kitty) {
        b.kitty_slots = b.kitty_slots -| 1;
    } else { b.glyph_slots = b.glyph_slots -| 1; }
    b.resident = b.resident -| sz;
    if (!victim.image_id.isNone()) ops.push(MediaGpuOp.releaseOp(cache.alloc, victim.image_id))?;
    return sz;
}

fn kmEvictBytesUntil(
    cache: *MediaCache, b: *KmSyncBudget, need_bytes: u64, ops: *ManagedVec<MediaGpuOp>
): void ! RaiiColError {
    while (b.resident > cache.max_resident_bytes || need_bytes > cache.max_resident_bytes - b.resident) {
        const vi = kmFindLruAny(cache.slots.asSlice(), b.now_tick) ?? break;
        * = kmReleaseSlot(cache, b, vi, ops)?;
    }
}

fn kmReserveUpload(
    cache: *MediaCache, b: *KmSyncBudget, kind: MediaTexKind, actual_bytes: u64, ops: *ManagedVec<MediaGpuOp>
): bool ! RaiiColError {
    const max_slots: u64 = if (kind == MediaTexKind.Kitty) cache.max_kitty_slots else cache.max_glyph_slots;
    const pin: u64 = b.resident -| kmEvictableBytes(cache.slots.asSlice(), b.now_tick);
    if (actual_bytes == 0
        || pin > cache.max_resident_bytes
        || actual_bytes > cache.max_resident_bytes - pin
        || (kmUsedSlots(b.*, kind) >= max_slots && kmFindLruKind(cache.slots.asSlice(), kind, b.now_tick) == null)) {
        return false;
    }
    while (kmUsedSlots(b.*, kind) >= max_slots) {
        const vi = kmFindLruKind(cache.slots.asSlice(), kind, b.now_tick) ?? break;
        * = kmReleaseSlot(cache, b, vi, ops)?;
    }
    kmEvictBytesUntil(cache, b, actual_bytes, ops)?;
    if (kmUsedSlots(b.*, kind) >= max_slots
        || b.resident > cache.max_resident_bytes
        || actual_bytes > cache.max_resident_bytes - b.resident) {
        return false;
    }
    if (kind == MediaTexKind.Kitty) {
        b.planned_kitty += 1;
    } else { b.planned_glyph += 1; }
    b.resident +|= actual_bytes;
    b.pending +|= actual_bytes;
    return true;
}

// --- PNG Full-Frame Cache & Kitty Crop Extraction ---

fn kmPngCacheInsert(
    cache: *MediaCache, image_id: u32, frame: u32, rev: u64, width: u32, height: u32, move rgba: OwnedBytes
): void ! RaiiColError {
    const byte_len: u64 = rgba.len as u64;
    if (byte_len > KM_MAX_PNG_CACHE_BYTES) return;
    let i: usize = cache.png_frames.len;
    while (i > 0) {
        i -= 1;
        const pf = &cache.png_frames.asSlice()[i];
        if (pf.image_id == image_id && pf.frame == frame && pf.rev == rev) {
            const old_len: u64 = pf.rgba.len as u64;
            cache.png_bytes = cache.png_bytes -| old_len;
            cache.png_frames.asMutSlice()[i].deinit();
            * = cache.png_frames.orderedRemove(i);
        }
    }
    while (cache.png_bytes > KM_MAX_PNG_CACHE_BYTES - byte_len && cache.png_frames.len > 0) {
        const pfs = cache.png_frames.asSlice();
        let vi: usize = 0;
        let best_tick: u64 = pfs[0].last_used;
        let k: usize = 1;
        while (k < pfs.len) : (k += 1) {
            if (pfs[k].last_used < best_tick) {
                best_tick = pfs[k].last_used;
                vi = k;
            }
        }
        const old_len: u64 = pfs[vi].rgba.len as u64;
        cache.png_bytes = cache.png_bytes -| old_len;
        cache.png_frames.asMutSlice()[vi].deinit();
        * = cache.png_frames.orderedRemove(vi);
    }
    cache.png_bytes += byte_len;
    cache.png_frames.push(KmPngEntry{
        image_id: image_id,
        frame: frame,
        rev: rev,
        width: width,
        height: height,
        rgba: move rgba,
        last_used: cache.tick,
    })?;
}

fn kmGetPngCrop(
    cache: *MediaCache, key: MediaTexKey, png_bytes: []const u8, frame_w: u32, frame_h: u32,
    transient: *KmPngEntry, has_transient: *bool, png_decode_bytes: *u64
): KmCropRes ! RaiiColError {
    let pfs = cache.png_frames.asMutSlice();
    let i: usize = 0;
    while (i < pfs.len) : (i += 1) {
        if (pfs[i].image_id == key.id && pfs[i].frame == key.frame && pfs[i].rev == key.rev) {
            pfs[i].last_used = cache.tick;
            let h = (kmCropWithDims(cache.alloc, pfs[i].rgba.asSlice(), pfs[i].width, pfs[i].height, key.sx, key.sy, key.sw, key.sh)?)
                ?? return KmCropRes.failed(cache.alloc);
            return KmCropRes.hit(h.width, h.height, h.takeRgba());
        }
    }
    if (has_transient.* && transient.image_id == key.id && transient.frame == key.frame && transient.rev == key.rev) {
        let h = (kmCropWithDims(cache.alloc, transient.rgba.asSlice(), transient.width, transient.height, key.sx, key.sy, key.sw, key.sh)?)
            ?? return KmCropRes.failed(cache.alloc);
        return KmCropRes.hit(h.width, h.height, h.takeRgba());
    }
    const est_bytes: u64 = ((frame_w as u64) *| (frame_h as u64)) *| 4;
    if (png_decode_bytes.* > 0
        && (png_decode_bytes.* >= KM_MAX_PNG_DECODE_BYTES_PER_SYNC
            || est_bytes > KM_MAX_PNG_DECODE_BYTES_PER_SYNC - png_decode_bytes.*)) {
        return KmCropRes.deferred(cache.alloc);
    }
    const dec_opt = kmDecodePngBytes(cache.alloc, png_bytes)?;
    if (dec_opt != null) {
        let d = dec_opt.?;
        const dw = d.width;
        const dh = d.height;
        const dlen: u64 = d.rgba.len as u64;
        png_decode_bytes.* +|= dlen;
        const c_opt = kmCropWithDims(cache.alloc, d.rgba.asSlice(), dw, dh, key.sx, key.sy, key.sw, key.sh)?;
        if (dlen <= KM_MAX_PNG_CACHE_BYTES) {
            kmPngCacheInsert(cache, key.id, key.frame, key.rev, dw, dh, d.takeRgba())?;
        } else {
            transient.deinit();
            transient.* = KmPngEntry{
                image_id: key.id,
                frame: key.frame,
                rev: key.rev,
                width: dw,
                height: dh,
                rgba: d.takeRgba(),
                last_used: cache.tick,
            };
            has_transient.* = true;
        }
        if (c_opt != null) {
            let hc = c_opt.?;
            return KmCropRes.hit(hc.width, hc.height, hc.takeRgba());
        }
        return KmCropRes.failed(cache.alloc);
    }
    kmRecordFailedCap(*cache.failed_decode, kmKittyFrameKey(key), KM_MAX_FAILED_DECODE)?;
    return KmCropRes.failed(cache.alloc);
}

fn kmDecodeDataCrop(
    cache: *MediaCache, key: MediaTexKey, data: &KittyImageData, w: u32, h: u32, transient: *KmPngEntry,
    has_transient: *bool, png_decode_bytes: *u64
): KmCropRes ! RaiiColError {
    switch (data.kind) {
        .Rgba => {
            let h_own = (kmCropWithDims(cache.alloc, data.bytes.asSlice(), w, h, key.sx, key.sy, key.sw, key.sh)?)
                ?? return KmCropRes.failed(cache.alloc);
            return KmCropRes.hit(h_own.width, h_own.height, h_own.takeRgba());
        },
        .Rgb => {
            let h_own = (kmCropRgbToRgba(cache.alloc, data.bytes.asSlice(), w, h, key.sx, key.sy, key.sw, key.sh)?)
                ?? return KmCropRes.failed(cache.alloc);
            return KmCropRes.hit(h_own.width, h_own.height, h_own.takeRgba());
        },
        .Png => {
            return kmGetPngCrop(cache, key, data.bytes.asSlice(), w, h, transient, has_transient, png_decode_bytes);
        },
    }
}

fn kmGetKittyCrop(
    cache: *MediaCache, store: &KittyGraphicsStore, img_idx_tbl: []const KmIdxEntry, key: MediaTexKey,
    transient: *KmPngEntry, has_transient: *bool, png_decode_bytes: *u64
): KmCropRes ! RaiiColError {
    if (key.frame == 0) return KmCropRes.failed(cache.alloc);
    const idx = kmIdxFindK1(img_idx_tbl, key.id) ?? return KmCropRes.failed(cache.alloc);
    const imgs = store.images.asSlice();
    if (key.frame == 1) {
        if (imgs[idx].root_gen != key.rev) return KmCropRes.failed(cache.alloc);
        return kmDecodeDataCrop(cache, key, &imgs[idx].root, imgs[idx].width, imgs[idx].height, transient, has_transient, png_decode_bytes);
    }
    const fi: usize = (key.frame - 2) as usize;
    const fs = imgs[idx].frames.asSlice();
    if (fi >= fs.len || fs[fi].data_gen != key.rev) return KmCropRes.failed(cache.alloc);
    return kmDecodeDataCrop(cache, key, &fs[fi].data, fs[fi].width, fs[fi].height, transient, has_transient, png_decode_bytes);
}

// --- `planMediaSync`, `commitMediaSync`, `planReleaseAll`, & `MediaTexturePool` ---

/// Diff `cache` against `media.draws` and `want_glyphs`, appending `Release`, `Replace`, and
/// `Upload` GPU ops to `ops`. Enforces slot, resident-byte, pending-byte, and PNG decode budgets.
pub fn planMediaSync(
    cache: *MediaCache, store: &KittyGraphicsStore, media: &MediaSnapshot, want_glyphs: []const WantGlyphTex,
    ops: *ManagedVec<MediaGpuOp>
): void ! RaiiColError {
    const cur_term_rev = store.currentRevision();
    const kitty_rev_changed = cache.last_kitty_rev != cur_term_rev || cache.last_kitty_rev != media.kitty_rev;
    cache.tick +%= 1;
    if (cache.tick == 0) {
        let sl = cache.slots.asMutSlice();
        let ri: usize = 0;
        while (ri < sl.len) : (ri += 1) { sl[ri].last_used = 0; }
        let pf = cache.png_frames.asMutSlice();
        let pi: usize = 0;
        while (pi < pf.len) : (pi += 1) { pf[pi].last_used = 0; }
        let fb = cache.fallback_glyphs.asMutSlice();
        let fbi: usize = 0;
        while (fbi < fb.len) : (fbi += 1) { fb[fbi].last_used = 0; }
        cache.tick = 1;
    }
    const cur_kitty_count = store.imageCount();
    const glyph_rev_changed = cache.last_glyph_rev != media.glyph_rev;
    cache.deferred_pending = false;
    cache.deferred_from_progress = false;
    cache.retry_on_upload_fail = false;
    cache.replaced_kitty_keys.clearRetainingCapacity();
    cache.fb_blocked_full = false;
    const draws = media.draws.asSlice();
    if (draws.len == 0 && want_glyphs.len == 0 && cache.slots.len == 0 && cache.png_frames.len == 0
        && cache.failed_keys.len == 0 && cache.failed_decode.len == 0 && cache.fallback_glyphs.len == 0) {
        cache.last_kitty_rev = cur_term_rev;
        cache.last_kitty_count = cur_kitty_count;
        cache.last_glyph_rev = media.glyph_rev;
        cache.resetCursors();
        return;
    }
    let img_idx_tbl = ManagedVec<KmIdxEntry>.init(cache.alloc);
    if (cur_kitty_count > 0) img_idx_tbl = kmIndexImages(cache.alloc, store.images.asSlice())?;
    const img_tbl_s = img_idx_tbl.asSlice();
    const now_tick = cache.tick;
    let released_any_slot = false;

    // 1. Prune Kitty slots whose image ID was deleted, and glyph slots whose entry/gen changed.
    let si: usize = cache.slots.len;
    while (si > 0) {
        si -= 1;
        const slot = cache.slots.asSlice()[si];
        const drop_it = if (slot.key.kind == MediaTexKind.Kitty)
            (kmIdxFindK1(img_tbl_s, slot.key.id) == null)
        else
            kmIsGlyphKeyStale(media, slot.key);
        if (drop_it) {
            * = cache.slots.orderedRemove(si);
            if (!slot.image_id.isNone()) {
                ops.push(MediaGpuOp.releaseOp(cache.alloc, slot.image_id))?;
                released_any_slot = true;
            }
        }
    }

    // Prune PNG cache entries whose image ID was deleted.
    let pni: usize = cache.png_frames.len;
    while (pni > 0) {
        pni -= 1;
        if (kmIdxFindK1(img_tbl_s, cache.png_frames.asSlice()[pni].image_id) == null) {
            const sz: u64 = cache.png_frames.asSlice()[pni].rgba.len as u64;
            cache.png_bytes = cache.png_bytes -| sz;
            cache.png_frames.asMutSlice()[pni].deinit();
            * = cache.png_frames.orderedRemove(pni);
        }
    }

    // 2. Touch active cache hits and fingerprint requested key lists.
    let kitty_sig: u64 = 14695981039346656037;
    let di: usize = 0;
    while (di < draws.len) : (di += 1) {
        const key = draws[di].tex_key;
        kitty_sig = kmMixTexKey(kitty_sig, key);
        if (key.kind == MediaTexKind.Kitty) kmTouchSlot(cache, key, now_tick);
    }
    let glyph_sig: u64 = 14695981039346656037;
    let gi: usize = 0;
    while (gi < want_glyphs.len) : (gi += 1) {
        const key = want_glyphs[gi].tex_key;
        glyph_sig = kmMixTexKey(glyph_sig, key);
        if (key.kind == MediaTexKind.Glyph) {
            kmTouchSlot(cache, key, now_tick);
            kmTouchFallback(cache, key, now_tick);
        }
    }

    // 3. Release stale untouched Kitty slots that no draw can reuse via Replace.
    if (kitty_rev_changed) {
        let ci: usize = cache.slots.len;
        while (ci > 0) {
            ci -= 1;
            const slot = cache.slots.asSlice()[ci];
            if (slot.key.kind == MediaTexKind.Kitty && slot.last_used != now_tick) {
                if (!kmDrawsWantKittyRect(draws, slot.key) && kmIsKittySlotStaleIdx(store, img_tbl_s, slot.key)) {
                    * = cache.slots.orderedRemove(ci);
                    if (!slot.image_id.isNone()) {
                        ops.push(MediaGpuOp.releaseOp(cache.alloc, slot.image_id))?;
                        released_any_slot = true;
                    }
                }
            }
        }
    }

    // 3b. Prune stale decode/upload failures.
    const kitty_headroom_freed = released_any_slot || cur_kitty_count < cache.last_kitty_count;
    let pruned_kitty_upload = false;
    let pruned_glyph_upload = false;
    if (kitty_rev_changed) {
        * = kmPruneKittyFailed(store, img_tbl_s, *cache.failed_decode, false);
        pruned_kitty_upload = kmPruneKittyFailed(store, img_tbl_s, *cache.failed_keys, kitty_headroom_freed);
    } else if (released_any_slot) {
        kmPruneFailedKind(*cache.failed_keys, MediaTexKind.Kitty);
    }
    if (glyph_rev_changed) {
        * = kmPruneGlyphFailed(media, *cache.failed_decode, false);
        pruned_glyph_upload = kmPruneGlyphFailed(media, *cache.failed_keys, released_any_slot);
        if (kmPruneStaleFallbacks(media, *cache.fallback_glyphs)) cache.fallback_rev +%= 1;
        cache.last_glyph_rev = media.glyph_rev;
    } else if (released_any_slot) {
        kmPruneFailedKind(*cache.failed_keys, MediaTexKind.Glyph);
    }
    const res_bytes = kmReservedBytes(cache.slots.asSlice(), draws, now_tick);
    const kitty_unpinned = res_bytes.kitty < cache.last_reserved_kitty_bytes;
    const glyph_unpinned = res_bytes.glyph < cache.last_reserved_glyph_bytes;
    cache.last_reserved_kitty_bytes = res_bytes.kitty;
    cache.last_reserved_glyph_bytes = res_bytes.glyph;
    const kitty_want_changed = kitty_sig != cache.last_kitty_sig || draws.len != cache.last_draws_len;
    if (kitty_want_changed || kitty_headroom_freed || cur_kitty_count != cache.last_kitty_count
        || pruned_kitty_upload || kitty_unpinned || glyph_unpinned) {
        cache.kitty_cursor = 0;
        cache.last_kitty_sig = kitty_sig;
        cache.last_draws_len = draws.len;
    }
    if (cache.kitty_cursor > draws.len) cache.kitty_cursor = draws.len;
    const glyph_want_changed = glyph_sig != cache.last_glyph_sig || want_glyphs.len != cache.last_glyphs_len;
    if (glyph_want_changed || released_any_slot || glyph_rev_changed
        || pruned_glyph_upload || kitty_unpinned || glyph_unpinned) {
        cache.glyph_cursor = 0;
        cache.glyph_fb_cursor = 0;
        cache.last_glyph_sig = glyph_sig;
        cache.last_glyphs_len = want_glyphs.len;
    }
    if (cache.glyph_cursor > want_glyphs.len) cache.glyph_cursor = want_glyphs.len;
    if (cache.glyph_fb_cursor > cache.glyph_cursor) cache.glyph_fb_cursor = cache.glyph_cursor;
    const old_kitty_cursor = cache.kitty_cursor;
    let old_glyph_cursor = cache.glyph_cursor;
    let old_glyph_fb_cursor = cache.glyph_fb_cursor;

    // 4. Plan Replace / Upload for missing Kitty draws.
    let planned_keys = ManagedVec<MediaTexKey>.init(cache.alloc);
    let b = KmSyncBudget{
        kitty_slots: kmCountSlots(cache.slots.asSlice(), MediaTexKind.Kitty),
        glyph_slots: kmCountSlots(cache.slots.asSlice(), MediaTexKind.Glyph),
        resident: kmTotalResidentBytes(cache.slots.asSlice()),
        now_tick: now_tick,
    };
    let transient_png = KmPngEntry{ rgba: OwnedBytes.init(cache.alloc) };
    let has_transient = false;
    let png_decode_bytes: u64 = 0;
    let first_deferred_kitty: usize? = null;
    di = old_kitty_cursor;
    while (di < draws.len) : (di += 1) {
        const key = draws[di].tex_key;
        const fkey = kmKittyFrameKey(key);
        if (key.kind == MediaTexKind.Kitty
            && cache.lookup(key) == null
            && !kmContainsKey(planned_keys.asSlice(), key)
            && !kmContainsKey(cache.failed_keys.asSlice(), key)
            && !kmContainsKey(cache.failed_decode.asSlice(), key)
            && !kmContainsKey(cache.failed_decode.asSlice(), fkey)) {
            const need_bytes = kmSlotBytes(key);
            const rep_idx = kmFindLruReplaceRect(cache.slots.asSlice(), key, now_tick);
            const slot_ok: bool = if (cache.max_kitty_slots == 0)
                false
            else if (rep_idx != null)
                (b.kitty_slots + b.planned_kitty <= cache.max_kitty_slots
                    || kmFindLruKind(cache.slots.asSlice(), MediaTexKind.Kitty, now_tick) != null)
            else if (b.kitty_slots + b.planned_kitty < cache.max_kitty_slots)
                true
            else
                (kmFindLruKind(cache.slots.asSlice(), MediaTexKind.Kitty, now_tick) != null);
            const single_fits = need_bytes > 0
                && need_bytes <= cache.max_resident_bytes
                && need_bytes <= cache.max_pending_bytes;
            const evictable = kmEvictableBytes(cache.slots.asSlice(), now_tick);
            const pinned = b.resident -| evictable;
            const resident_ok = pinned <= cache.max_resident_bytes && need_bytes <= cache.max_resident_bytes - pinned;
            const pending_ok = b.pending <= cache.max_pending_bytes && need_bytes <= cache.max_pending_bytes - b.pending;
            if (single_fits) {
                if (slot_ok && resident_ok && !pending_ok && b.pending > 0) {
                    if (first_deferred_kitty == null) first_deferred_kitty = di;
                    cache.deferred_pending = true;
                } else if ((!slot_ok && b.planned_kitty > 0) || (!resident_ok && b.pending > 0)) {
                    if (first_deferred_kitty == null) first_deferred_kitty = di;
                    cache.retry_on_upload_fail = true;
                }
            }
            if (slot_ok && single_fits && resident_ok && pending_ok) {
                let crop_res = kmGetKittyCrop(
                    cache, store, img_tbl_s, key, *transient_png, *has_transient, *png_decode_bytes,
                )?;
                switch (crop_res.status) {
                    .Hit => {
                        const actual_bytes: u64 = crop_res.rgba.len as u64;
                        if (r_idx := rep_idx) {
                            const old_id = cache.slots.asSlice()[r_idx].image_id;
                            const old_bytes = kmSlotBytes(cache.slots.asSlice()[r_idx].key);
                            * = cache.slots.orderedRemove(r_idx);
                            b.kitty_slots = b.kitty_slots -| 1;
                            b.resident = b.resident -| old_bytes;
                            kmEvictBytesUntil(cache, *b, actual_bytes, ops)?;
                            b.planned_kitty += 1;
                            b.resident +|= actual_bytes;
                            b.pending +|= actual_bytes;
                            cache.replaced_kitty_keys.push(key)?;
                            ops.push(MediaGpuOp.replace(key, old_id, crop_res.width, crop_res.height, crop_res.takeRgba()))?;
                            planned_keys.push(key)?;
                        } else if (kmReserveUpload(cache, *b, MediaTexKind.Kitty, actual_bytes, ops)?) {
                            ops.push(MediaGpuOp.upload(key, crop_res.width, crop_res.height, crop_res.takeRgba()))?;
                            planned_keys.push(key)?;
                        }
                    },
                    .Failed => {
                        if (!kmContainsKey(cache.failed_decode.asSlice(), fkey)) {
                            kmRecordFailedCap(*cache.failed_decode, key, KM_MAX_FAILED_DECODE)?;
                        }
                    },
                    .Deferred => {
                        if (first_deferred_kitty == null) first_deferred_kitty = di;
                        cache.deferred_pending = true;
                        cache.deferred_from_progress = true;
                    },
                }
            }
        }
    }
    cache.kitty_cursor = first_deferred_kitty ?? draws.len;

    // 5. Release remaining stale untouched Kitty slots and stale cached PNG frames.
    let released_in_step5 = false;
    if (kitty_rev_changed) {
        let ri: usize = cache.slots.len;
        while (ri > 0) {
            ri -= 1;
            const slot = cache.slots.asSlice()[ri];
            if (slot.key.kind == MediaTexKind.Kitty && slot.last_used != now_tick) {
                if (kmIsKittySlotStaleIdx(store, img_tbl_s, slot.key)) {
                    const sz = kmReleaseSlot(cache, *b, ri, ops)?;
                    cache.last_reserved_kitty_bytes = cache.last_reserved_kitty_bytes -| sz;
                    released_in_step5 = true;
                }
            }
        }
        let pi: usize = cache.png_frames.len;
        while (pi > 0) {
            pi -= 1;
            const pf = &cache.png_frames.asSlice()[pi];
            const pkey = kittyTexKey(pf.image_id, pf.frame, 0, 0, 1, 1, pf.rev);
            if (kmIsKittySlotStaleIdx(store, img_tbl_s, pkey)) {
                const sz: u64 = pf.rgba.len as u64;
                cache.png_bytes = cache.png_bytes -| sz;
                cache.png_frames.asMutSlice()[pi].deinit();
                * = cache.png_frames.orderedRemove(pi);
            }
        }
    }
    if (released_in_step5) {
        kmPruneFailedKind(*cache.failed_keys, MediaTexKind.Kitty);
        kmPruneFailedKind(*cache.failed_keys, MediaTexKind.Glyph);
        cache.glyph_cursor = 0;
        cache.glyph_fb_cursor = 0;
        old_glyph_cursor = 0;
        old_glyph_fb_cursor = 0;
        if (draws.len > 0 && cache.kitty_cursor > 0) {
            cache.kitty_cursor = 0;
            cache.deferred_pending = true;
            cache.deferred_from_progress = true;
        }
    }

    // 6. Plan Upload / fallback span memoization for missing custom glyphs.
    let fb_checked: usize = 0;
    let raster_count: u64 = 0;
    let fgi: usize = old_glyph_fb_cursor;
    while (fgi < old_glyph_cursor && fgi < want_glyphs.len) : (fgi += 1) {
        const wg = want_glyphs[fgi];
        const key = wg.tex_key;
        const rkey = kmGlyphRasterKey(key);
        if (key.kind == MediaTexKind.Glyph
            && cache.lookup(key) == null
            && !kmContainsKey(planned_keys.asSlice(), key)
            && !kmContainsKey(cache.failed_decode.asSlice(), rkey)
            && cache.findFallbackGlyph(key) == null) {
            if (fb_checked >= KM_MAX_FALLBACK_GLYPHS || !kmHasFallbackRoom(cache, now_tick)) {
                cache.fb_blocked_full = true;
                break;
            }
            if (raster_count >= KM_MAX_GLYPH_RASTERS_PER_SYNC) {
                cache.deferred_pending = true;
                cache.deferred_from_progress = true;
                break;
            }
            if (ei := media.findGlyph(wg.cp)) {
                raster_count += 1;
                const rg_opt = rasterizeCustomGlyph(
                    cache.alloc, &media.glyph_entries.asSlice()[ei], wg.fg,
                    wg.box_w_pt, wg.box_h_pt, wg.ascent_pt, wg.scale_factor, wg.line_size,
                )?;
                if (rg_opt != null) {
                    let rg_own = rg_opt.?;
                    const spans = rasterizedGlyphSpans(cache.alloc, &rg_own, wg.box_w_pt, wg.box_h_pt, KM_MAX_FALLBACK_SPANS)?;
                    kmInsertFallback(cache, key, move spans, now_tick)?;
                    fb_checked += 1;
                } else { kmRecordFailedCap(*cache.failed_decode, rkey, KM_MAX_FAILED_DECODE)?; }
            }
        }
    }
    cache.glyph_fb_cursor = if (fgi > want_glyphs.len) want_glyphs.len else fgi;
    let first_deferred_glyph: usize? = null;
    gi = old_glyph_cursor;
    while (gi < want_glyphs.len) : (gi += 1) {
        const wg = want_glyphs[gi];
        const key = wg.tex_key;
        const rkey = kmGlyphRasterKey(key);
        if (key.kind == MediaTexKind.Glyph
            && cache.lookup(key) == null
            && !kmContainsKey(planned_keys.asSlice(), key)
            && !kmContainsKey(cache.failed_decode.asSlice(), rkey)) {
            const upload_allowed = !kmContainsKey(cache.failed_keys.asSlice(), key);
            const need_bytes = kmSlotBytes(key);
            const slot_ok = cache.max_glyph_slots > 0
                && (b.glyph_slots + b.planned_glyph < cache.max_glyph_slots
                    || kmFindLruKind(cache.slots.asSlice(), MediaTexKind.Glyph, now_tick) != null);
            const evictable = kmEvictableBytes(cache.slots.asSlice(), now_tick);
            const pinned = b.resident -| evictable;
            const single_fits = need_bytes > 0
                && need_bytes <= cache.max_resident_bytes
                && need_bytes <= cache.max_pending_bytes;
            const resident_ok = pinned <= cache.max_resident_bytes && need_bytes <= cache.max_resident_bytes - pinned;
            const pending_ok = b.pending <= cache.max_pending_bytes && need_bytes <= cache.max_pending_bytes - b.pending;
            if (upload_allowed && single_fits) {
                if (slot_ok && resident_ok && !pending_ok && b.pending > 0) {
                    if (first_deferred_glyph == null) first_deferred_glyph = gi;
                    cache.deferred_pending = true;
                } else if ((!slot_ok && b.planned_glyph > 0) || (!resident_ok && b.pending > 0)) {
                    if (first_deferred_glyph == null) first_deferred_glyph = gi;
                    cache.retry_on_upload_fail = true;
                }
            }
            const can_upload = upload_allowed && slot_ok && single_fits && resident_ok && pending_ok;
            const missing_fb = cache.findFallbackGlyph(key) == null;
            const has_fb_cap = fb_checked < KM_MAX_FALLBACK_GLYPHS && kmHasFallbackRoom(cache, now_tick);
            const fb_room = missing_fb && has_fb_cap;
            const want_fallback = !can_upload && fb_room;
            if (!can_upload && missing_fb && !has_fb_cap) cache.fb_blocked_full = true;
            if ((can_upload || want_fallback) && raster_count >= KM_MAX_GLYPH_RASTERS_PER_SYNC) {
                if (first_deferred_glyph == null) first_deferred_glyph = gi;
                cache.deferred_pending = true;
                cache.deferred_from_progress = true;
                break;
            }
            if (can_upload || want_fallback) {
                if (ei := media.findGlyph(wg.cp)) {
                    raster_count += 1;
                    const rast_opt = rasterizeCustomGlyph(
                        cache.alloc, &media.glyph_entries.asSlice()[ei], wg.fg,
                        wg.box_w_pt, wg.box_h_pt, wg.ascent_pt, wg.scale_factor, wg.line_size,
                    )?;
                    if (rast_opt != null) {
                        let rg = rast_opt.?;
                        const px_count: u64 = (rg.width as u64) * (rg.height as u64);
                        const nbytes: u64 = rg.rgba.len as u64;
                        let do_upload = false;
                        if (can_upload && rg.width > 0 && rg.height > 0 && px_count <= KM_MAX_IMAGE_PIXELS && nbytes == px_count * 4) {
                            do_upload = kmReserveUpload(cache, *b, MediaTexKind.Glyph, nbytes, ops)?;
                        }
                        if (do_upload) {
                            ops.push(MediaGpuOp.upload(key, rg.width, rg.height, rg.takeRgba()))?;
                            planned_keys.push(key)?;
                        } else if (fb_room) {
                            const spans = rasterizedGlyphSpans(cache.alloc, &rg, wg.box_w_pt, wg.box_h_pt, KM_MAX_FALLBACK_SPANS)?;
                            kmInsertFallback(cache, key, move spans, now_tick)?;
                            fb_checked += 1;
                        }
                    } else { kmRecordFailedCap(*cache.failed_decode, rkey, KM_MAX_FAILED_DECODE)?; }
                }
            }
        }
    }
    cache.glyph_cursor = first_deferred_glyph ?? want_glyphs.len;
    const cursor_advanced = cache.kitty_cursor > old_kitty_cursor
        || cache.glyph_cursor > old_glyph_cursor
        || cache.glyph_fb_cursor > old_glyph_fb_cursor;
    if (!cursor_advanced && !released_in_step5) {
        cache.deferred_pending = false;
        cache.deferred_from_progress = false;
        cache.retry_on_upload_fail = false;
        cache.replaced_kitty_keys.clearRetainingCapacity();
    }
    cache.last_kitty_rev = cur_term_rev;
    cache.last_kitty_count = cur_kitty_count;
}

/// Apply upload/replace results returned by the host texture pool into `cache`.
pub fn commitMediaSync(cache: *MediaCache, results: []const MediaUploadResult): void ! RaiiColError {
    const n = results.len;
    let has_failed_replace = false;
    let last_failed_replace_idx: usize = 0;
    if (cache.replaced_kitty_keys.len > 0) {
        let ri: usize = 0;
        while (ri < n) : (ri += 1) {
            if (results[ri].image_id.isNone()
                && kmContainsKey(cache.replaced_kitty_keys.asSlice(), results[ri].slot_key)) {
                has_failed_replace = true;
                last_failed_replace_idx = ri;
            }
        }
    }
    if (has_failed_replace) {
        cache.failed_keys.clearRetainingCapacity();
        cache.kitty_cursor = 0;
        cache.glyph_cursor = 0;
        cache.glyph_fb_cursor = 0;
    }
    let any_failed = false;
    let want_glyph_fallback = false;
    let any_fallback_freed = false;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const res = results[i];
        let j: usize = cache.slots.len;
        while (j > 0) {
            j -= 1;
            const s = cache.slots.asSlice()[j];
            const same_key = s.key.eql(res.slot_key);
            const same_id = !res.image_id.isNone() && s.image_id.eql(res.image_id);
            if (same_key || same_id) * = cache.slots.orderedRemove(j);
        }
        if (!res.image_id.isNone()) {
            cache.slots.push(KmSlot{ key: res.slot_key, image_id: res.image_id, last_used: cache.tick })?;
            if (res.slot_key.kind == MediaTexKind.Glyph) {
                if (fi := cache.findFallbackGlyph(res.slot_key)) {
                    cache.fallback_glyphs.asMutSlice()[fi].deinit();
                    * = cache.fallback_glyphs.orderedRemove(fi);
                    cache.fallback_rev +%= 1;
                    any_fallback_freed = true;
                }
            }
        } else {
            any_failed = true;
            const is_replace = kmContainsKey(cache.replaced_kitty_keys.asSlice(), res.slot_key);
            const retry_before_replace_free = !is_replace && has_failed_replace && i < last_failed_replace_idx;
            if (!retry_before_replace_free) {
                kmRecordFailedCap(*cache.failed_keys, res.slot_key, KM_MAX_FAILED_KEYS)?;
                if (res.slot_key.kind == MediaTexKind.Glyph && cache.findFallbackGlyph(res.slot_key) == null) {
                    want_glyph_fallback = true;
                }
            }
        }
    }
    cache.replaced_kitty_keys.clearRetainingCapacity();
    if ((any_failed && cache.retry_on_upload_fail) || has_failed_replace) cache.deferred_pending = true;
    const resume_fb_freed = any_fallback_freed && cache.fb_blocked_full;
    const resume_fb_new = want_glyph_fallback && cache.glyph_fb_cursor < cache.glyph_cursor;
    if ((resume_fb_freed || resume_fb_new) && kmHasFallbackRoom(cache, cache.tick)) cache.deferred_pending = true;
}

/// Plan `Release` ops for every uploaded GPU texture in `cache` and reset it.
pub fn planReleaseAll(cache: *MediaCache, ops: *ManagedVec<MediaGpuOp>): void ! RaiiColError {
    const slots = cache.slots.asSlice();
    let i: usize = 0;
    while (i < slots.len) : (i += 1) {
        const id = slots[i].image_id;
        if (!id.isNone()) ops.push(MediaGpuOp.releaseOp(cache.alloc, id))?;
    }
    cache.slots.clearRetainingCapacity();
    cache.clearPngFrames();
    if (cache.fallback_glyphs.len > 0) cache.fallback_rev +%= 1;
    cache.failed_keys.clearRetainingCapacity();
    cache.failed_decode.clearRetainingCapacity();
    cache.clearFallbackGlyphs();
    cache.resetCursors();
}

/// Pure-CP host texture pool implementing Upload / Replace / Release for GPU execution & tests.
pub struct MediaTexturePool {
    next_id: u32 = 1,
    max_live: usize = 256,
    live_ids: ManagedVec<u32>,
    upload_count: u64 = 0,
    replace_count: u64 = 0,
    release_count: u64 = 0,

    static fn init(alloc: std.mem.Allocator, max_live: usize): MediaTexturePool {
        return MediaTexturePool{
            next_id: 1,
            max_live: if (max_live > 0) max_live else 256,
            live_ids: ManagedVec<u32>.init(alloc),
        };
    }

    fn liveCount(): usize { return _.live_ids.len; }

    fn uploadImage(*_, width: u32, height: u32): ImageId ! RaiiColError {
        if (width == 0 || height == 0 || _.live_ids.len >= _.max_live) return ImageId.none();
        const raw_id = _.next_id;
        _.next_id +%= 1;
        if (_.next_id == 0 || (_.next_id & 0x8000_0000) != 0) _.next_id = 1;
        _.live_ids.push(raw_id)?;
        _.upload_count += 1;
        return ImageId.uploaded(raw_id);
    }

    fn replaceImage(*_, id: ImageId, width: u32, height: u32): ImageId {
        if (id.isNone() || width == 0 || height == 0) return ImageId.none();
        const s = _.live_ids.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i] == id.raw) {
                _.replace_count += 1;
                return id;
            }
        }
        return ImageId.none();
    }

    fn releaseImage(*_, id: ImageId) {
        if (id.isNone()) return;
        let i: usize = _.live_ids.len;
        while (i > 0) {
            i -= 1;
            if (_.live_ids.asSlice()[i] == id.raw) {
                * = _.live_ids.orderedRemove(i);
                _.release_count += 1;
                return;
            }
        }
    }

    fn executeOps(*_, ops: *ManagedVec<MediaGpuOp>, results: *ManagedVec<MediaUploadResult>): void ! RaiiColError {
        const s = ops.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            const op = &s[i];
            switch (op.kind) {
                .Upload => {
                    const id = _.uploadImage(op.width, op.height)?;
                    results.push(MediaUploadResult{ slot_key: op.slot_key, image_id: id })?;
                },
                .Replace => {
                    const id = _.replaceImage(op.image_id, op.width, op.height);
                    if (id.isNone() && !op.image_id.isNone()) _.releaseImage(op.image_id);
                    results.push(MediaUploadResult{ slot_key: op.slot_key, image_id: id })?;
                },
                .Release => { _.releaseImage(op.image_id); },
            }
        }
    }

    fn deinit(*_) { _.live_ids.deinit(); }

    ~init() { _.deinit(); }
}

// --- Per-Pane Kitty Animation Frame Deadline Scheduler (`KittyAnimTracker`) ---

struct KmAnimEntry {
    image_id: u32 = 0,
    anim_gen: u64 = 0,
    frame: u32 = 1,
    frame_count: u32 = 1,
    gap_ms: i32 = 0,
    is_loading: bool = false,
    parked: bool = false,
    deadline_ns: u64 = 0,
}

pub struct KittyAnimStepResult {
    changed: bool = false,
    next_deadline_ns: u64? = null,
}

fn kmAnimDeadline(now_ns: u64, gap_ms: i32): u64 {
    if (gap_ms > 0) return now_ns +| ((gap_ms as u64) *| KM_NS_PER_MS);
    return now_ns;
}

fn kmImageIsAnimating(store: &KittyGraphicsStore, img_idx_tbl: []const KmIdxEntry, image_id: u32): bool {
    if (idx := kmIdxFindK1(img_idx_tbl, image_id)) {
        const img = &store.images.asSlice()[idx];
        return img.anim_state != KittyAnimState.Stopped && img.frames.len > 0;
    }
    return false;
}

/// Per-pane Kitty animation frame deadline tracker (zero heap allocations when idle).
pub struct KittyAnimTracker {
    alloc: std.mem.Allocator,
    entries: ManagedVec<KmAnimEntry>,
    next_ns: u64? = null,

    static fn init(alloc: std.mem.Allocator): KittyAnimTracker {
        return KittyAnimTracker{ alloc: alloc, entries: ManagedVec<KmAnimEntry>.init(alloc), next_ns: null };
    }

    fn nextDeadlineNs(): u64? { return _.next_ns; }

    fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.next_ns = null;
    }

    fn step(*_, store: *KittyGraphicsStore, now_ns: u64): KittyAnimStepResult ! RaiiColError {
        let empty_vec = ManagedVec<ResolvedKittyDraw>.init(_.alloc);
        return _.stepInner(store, false, empty_vec.asSlice(), now_ns);
    }

    fn stepVisible(
        *_, store: *KittyGraphicsStore, draws: []const ResolvedKittyDraw, now_ns: u64
    ): KittyAnimStepResult ! RaiiColError {
        if (draws.len == 0) {
            _.clear();
            return KittyAnimStepResult{ changed: false, next_deadline_ns: null };
        }
        return _.stepInner(store, true, draws, now_ns);
    }

    fn stepInner(
        *_, store: *KittyGraphicsStore, filter_visible: bool, draws: []const ResolvedKittyDraw, now_ns: u64
    ): KittyAnimStepResult ! RaiiColError {
        const n_imgs = store.imageCount();
        if (n_imgs == 0) {
            _.clear();
            return KittyAnimStepResult{};
        }
        let any_active = false;
        const imgs_scan = store.images.asSlice();
        let si: usize = 0;
        while (si < n_imgs) : (si += 1) {
            if (imgs_scan[si].anim_state != KittyAnimState.Stopped && imgs_scan[si].frames.len > 0) {
                any_active = true;
                break;
            }
        }
        if (!any_active) {
            _.clear();
            return KittyAnimStepResult{};
        }
        const img_idx_tbl = kmIndexImages(_.alloc, store.images.asSlice())?;
        let entry_idx_tbl = ManagedVec<KmIdxEntry>.init(_.alloc);
        entry_idx_tbl.reserve(_.entries.len)?;
        let ei_init: usize = 0;
        while (ei_init < _.entries.len) : (ei_init += 1) {
            entry_idx_tbl.push(KmIdxEntry{ k1: _.entries.asSlice()[ei_init].image_id, k2: 0, idx: ei_init })?;
        }
        kmSortIdx(*entry_idx_tbl);
        let vis_ids = ManagedVec<KmIdxEntry>.init(_.alloc);
        if (filter_visible) {
            vis_ids.reserve(draws.len)?;
            let di: usize = 0;
            while (di < draws.len) : (di += 1) {
                vis_ids.push(KmIdxEntry{ k1: draws[di].key_a, k2: 0, idx: 0 })?;
            }
            kmSortIdx(*vis_ids);
        }
        const vis_s = vis_ids.asSlice();
        const ent_tbl_s = entry_idx_tbl.asSlice();
        let changed = false;
        let earliest: u64? = null;
        let i: usize = 0;
        while (i < store.images.len) : (i += 1) {
            const img = &store.images.asSlice()[i];
            const id = img.id;
            const is_vis = !filter_visible || kmIdxHasK1(vis_s, id);
            if (is_vis && img.anim_state != KittyAnimState.Stopped && img.frames.len > 0) {
                const is_loading = img.anim_state == KittyAnimState.Loading;
                const total = img.frameCount();
                const cur_gen = img.anim_gen;
                const cur = kmActiveFrame(&store.images.asSlice()[i]);
                const gap_ms = kmFrameGapMs(&store.images.asSlice()[i], cur);
                const existing = kmIdxFindK1(ent_tbl_s, id);
                let entry = KmAnimEntry{
                    image_id: id,
                    anim_gen: cur_gen,
                    frame: cur,
                    frame_count: total,
                    gap_ms: gap_ms,
                    is_loading: is_loading,
                    parked: false,
                    deadline_ns: kmAnimDeadline(now_ns, gap_ms),
                };
                if (ei := existing) {
                    const prev = _.entries.asSlice()[ei];
                    if (prev.anim_gen == cur_gen && prev.frame == cur && prev.frame_count == total
                        && prev.gap_ms == gap_ms && prev.is_loading == is_loading) {
                        entry = prev;
                    }
                }
                if (!entry.parked && now_ns >= entry.deadline_ns) {
                    if (nf := store.advanceFrameAt(i)) {
                        changed = true;
                        entry.frame = nf;
                        const total_now = store.images.asSlice()[i].frameCount();
                        const next_gap: i32 = if (nf >= 1 && nf <= total_now)
                            kmFrameGapMs(&store.images.asSlice()[i], nf)
                        else
                            0;
                        entry.gap_ms = next_gap;
                        if (next_gap > 0) {
                            entry.deadline_ns = kmAnimDeadline(now_ns, next_gap);
                            entry.parked = false;
                        } else { entry.parked = true; }
                    } else { entry.parked = true; }
                }
                if (ei := existing) {
                    _.entries.asMutSlice()[ei] = entry;
                } else { _.entries.push(entry)?; }
                const img_after = &store.images.asSlice()[i];
                if (!entry.parked && img_after.anim_state != KittyAnimState.Stopped && img_after.frames.len > 0) {
                    if (prev_dl := earliest) {
                        if (entry.deadline_ns < prev_dl) earliest = entry.deadline_ns;
                    } else { earliest = entry.deadline_ns; }
                }
            }
        }

        // Compact surviving entries in one O(N) pass.
        let ents = _.entries.asMutSlice();
        let read_i: usize = 0;
        let write_i: usize = 0;
        while (read_i < ents.len) : (read_i += 1) {
            const ent = ents[read_i];
            const keep = (!filter_visible || kmIdxHasK1(vis_s, ent.image_id))
                && kmImageIsAnimating(store, img_idx_tbl.asSlice(), ent.image_id);
            if (keep) {
                if (write_i != read_i) ents[write_i] = ent;
                write_i += 1;
            }
        }
        _.entries.truncate(write_i);
        _.next_ns = earliest;
        return KittyAnimStepResult{ changed: changed, next_deadline_ns: earliest };
    }

    fn deinit(*_) { _.entries.deinit(); }

    ~init() { _.deinit(); }
}
