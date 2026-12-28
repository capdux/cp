// Origin: Ported from _ref/blood/pkg/ui/text/measure_cache.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Bounded, lazily allocated single-line text measurement cache with open-addressed hashing,
// frame-stamped LRU compaction/eviction, deduplicated host-resolution queue, and multi-pass retry.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { nonnegF32, utf8IsLead } from "./editCore.cp";

pub const MAX_MEASURE_ENTRIES: usize = 1024;
pub const MAX_MEASURE_BYTES: usize = 65536;
pub const MAX_MEASURE_SINGLE_STR: usize = 4096;
pub const MAX_MEASURE_PENDING: usize = 256;
pub const MAX_MEASURE_PENDING_BYTES: usize = 65536;
pub const MAX_MEASURE_PASSES: u8 = 4;
pub const DEFAULT_MEASURE_FALLBACK: f32 = 7.8;

const NO_MEASURE_SLOT: u32 = std.math.maxInt(u32);
const FNV_BASIS: u64 = 0xCBF29CE484222325;
const FNV_PRIME: u64 = 0x00000100000001B3;

@[Copy, Clone, PartialEq, Debug]
pub struct HostText {
    pub handle: u64 = 0,
    pub fontset_rev: u64 = 0,
    pub fallback_adv: f32 = DEFAULT_MEASURE_FALLBACK,
    pub static fn headless(): HostText { return HostText{}; }
    pub static fn live(handle: u64, fontset_rev: u64, fallback_adv: f32): HostText {
        return HostText{ handle: handle, fontset_rev: fontset_rev, fallback_adv: nonnegF32(fallback_adv) };
    }
}

pub type MeasureTextFn = fn (user_data: usize, handle: u64, text: []const u8, size_pt: f32, face: u32): f32;

@[Copy, Clone, PartialEq, Debug]
pub struct MeasureLookup { pub width: f32 = 0.0, pub missed: bool = false }

/// Deterministic single-line fallback advance width matching Blood `HostText.headless()`.
pub fn hostFallbackWidth(fallback_adv: f32, sc: f32, text: []const u8, key: u32): f32 {
    if (text.len == 0 || !(sc > 0.0)) return 0.0;
    let scalars: u64 = 0;
    let i: usize = 0;
    while (i < text.len) : (i += 1) { if (utf8IsLead(text[i])) scalars += 1; }
    const magnitude: f32 = (((key >> 8) & 511) as f32);
    const em: f32 = (if (magnitude > 256.0) (256.0 + (magnitude - 256.0) * 3.0) else magnitude) / 4096.0;
    const tracking: f32 = if ((key & 0x40000) != 0) (-em) else em;
    return nonnegF32(nonnegF32(fallback_adv) * sc + tracking * 13.0 * sc) * (scalars as f32);
}

fn mix64(v: u64): u64 {
    let x = v;
    x ^= x >> 30;
    x *%= 0xBF58476D1CE4E5B9;
    x ^= x >> 27;
    x *%= 0x94D049BB133111EB;
    x ^= x >> 31;
    return x;
}

fn fnv1aSlice(bytes: []const u8): u64 {
    let h: u64 = FNV_BASIS;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) { h = (h ^ (bytes[i] as u64)) *% FNV_PRIME; }
    return h;
}

fn f32Bits(v: f32): u32 { return @bitCast(v); }

fn measureKeyHash(size_bits: u32, face: u32, text: []const u8): u64 {
    const meta: u64 = (size_bits as u64) | ((face as u64) << 32) | ((text.len as u64) << 51);
    return mix64(fnv1aSlice(text) ^ mix64(meta));
}

fn nextPow2From(floor: usize, need: usize): usize {
    let size = if (floor < 1) 1 else floor;
    while (size < need) { size = std.math.mul(usize, size, 2) catch return size; }
    return size;
}

@[Copy, Clone]
struct MeasureEntry { hash: u64 = 0, off: u32 = 0, len: u32 = 0, size_bits: u32 = 0, width: f32 = 0.0, last_frame: u32 = 0, face: u32 = 0 }

@[Copy, Clone]
struct MeasurePending { hash: u64 = 0, off: u32 = 0, len: u32 = 0, size_pt: f32 = 0.0, sc: f32 = 0.0, face: u32 = 0 }

fn bucketInsert(buckets: *ManagedVec<u32>, hash: u64, slot: u32) {
    const mask: usize = buckets.len - 1;
    let b: usize = (hash as usize) & mask;
    while (buckets.buf[b] != NO_MEASURE_SLOT) { b = (b + 1) & mask; }
    buckets.buf[b] = slot;
}

fn clearBuckets(buckets: *ManagedVec<u32>) {
    let i: usize = 0;
    while (i < buckets.len) : (i += 1) { buckets.buf[i] = NO_MEASURE_SLOT; }
}

fn findEntry(entries: []const MeasureEntry, buckets: []const u32, bytes: []const u8, hash: u64, size_bits: u32, face: u32, text: []const u8): usize? {
    if (buckets.len == 0) return null;
    const mask = buckets.len - 1;
    let b: usize = (hash as usize) & mask;
    while (buckets[b] != NO_MEASURE_SLOT) {
        const i: usize = buckets[b] as usize;
        const e = entries[i];
        if (e.hash == hash && e.size_bits == size_bits && e.face == face && (e.len as usize) == text.len) {
            const off: usize = e.off as usize;
            if (std.mem.eql(u8, bytes[off .. off + text.len], text)) return i;
        }
        b = (b + 1) & mask;
    }
    return null;
}

fn hasPendingKey(pending: []const MeasurePending, buckets: []const u32, bytes: []const u8, hash: u64, size_bits: u32, face: u32, text: []const u8): bool {
    if (buckets.len == 0) return false;
    const mask = buckets.len - 1;
    let b: usize = (hash as usize) & mask;
    while (buckets[b] != NO_MEASURE_SLOT) {
        const i: usize = buckets[b] as usize;
        const p = pending[i];
        if (p.hash == hash && f32Bits(p.size_pt) == size_bits && p.face == face && (p.len as usize) == text.len) {
            const off: usize = p.off as usize;
            if (std.mem.eql(u8, bytes[off .. off + text.len], text)) return true;
        }
        b = (b + 1) & mask;
    }
    return false;
}

fn ensureEntryBuckets(buckets: *ManagedVec<u32>, entries: []const MeasureEntry, want_count: usize): void ! RaiiColError {
    const need = want_count *| 2;
    if (need <= buckets.len) return;
    const size = nextPow2From(16, need);
    buckets.clearRetainingCapacity();
    buckets.reserve(size)?;
    let i: usize = 0;
    while (i < size) : (i += 1) { buckets.appendAssumeCapacity(NO_MEASURE_SLOT); }
    let j: usize = 0;
    while (j < entries.len) : (j += 1) { bucketInsert(buckets, entries[j].hash, j as u32); }
}

fn ensurePendingBuckets(buckets: *ManagedVec<u32>, pending: []const MeasurePending, want_count: usize): void ! RaiiColError {
    const need = want_count *| 2;
    if (need <= buckets.len) return;
    const size = nextPow2From(16, need);
    buckets.clearRetainingCapacity();
    buckets.reserve(size)?;
    let i: usize = 0;
    while (i < size) : (i += 1) { buckets.appendAssumeCapacity(NO_MEASURE_SLOT); }
    let j: usize = 0;
    while (j < pending.len) : (j += 1) { bucketInsert(buckets, pending[j].hash, j as u32); }
}

/// Bounded, lazily allocated single-line text measurement cache.
pub struct TextMeasureCache {
    pub handle: u64 = 0,
    pub fontset_rev: u64 = 0,
    pub fallback_adv: f32 = DEFAULT_MEASURE_FALLBACK,
    pub font_epoch: u64 = 0,
    pub fill_rev: u64 = 0,
    pub drop_rev: u64 = 0,
    pub seq: u64 = 0,
    pub frame_id: u32 = 1,
    pub max_entries: usize = MAX_MEASURE_ENTRIES,
    pub max_bytes: usize = MAX_MEASURE_BYTES,
    entries: ManagedVec<MeasureEntry>,
    buckets: ManagedVec<u32>,
    bytes: OwnedBytes,
    pending: ManagedVec<MeasurePending>,
    pending_buckets: ManagedVec<u32>,
    pending_bytes: OwnedBytes,

    pub static fn empty(alloc: std.mem.Allocator): TextMeasureCache {
        return TextMeasureCache{
            entries: ManagedVec<MeasureEntry>.init(alloc),
            buckets: ManagedVec<u32>.init(alloc),
            bytes: OwnedBytes.init(alloc),
            pending: ManagedVec<MeasurePending>.init(alloc),
            pending_buckets: ManagedVec<u32>.init(alloc),
            pending_bytes: OwnedBytes.init(alloc),
        };
    }

    pub static fn withLimits(alloc: std.mem.Allocator, max_entries: usize, max_bytes: usize): TextMeasureCache {
        let c = TextMeasureCache.empty(alloc);
        c.max_entries = if (max_entries == 0) 1 else if (max_entries > MAX_MEASURE_ENTRIES) MAX_MEASURE_ENTRIES else max_entries;
        c.max_bytes = if (max_bytes == 0) 1 else if (max_bytes > MAX_MEASURE_BYTES) MAX_MEASURE_BYTES else max_bytes;
        return c;
    }

    fn bumpSeq(*_) { const next = _.seq +% 1; _.seq = if (next == 0) 1 else next; }
    pub fn entryCount(): usize { return _.entries.len; }
    pub fn byteCount(): usize { return _.bytes.len; }
    pub fn pendingLen(): usize { return _.pending.len; }
    pub fn hasPending(): bool { return _.pending.len > 0; }

    fn resetPendingBuffers(*_) {
        if (_.pending.len == 0 && _.pending_bytes.len == 0) return;
        _.pending.clearRetainingCapacity();
        _.pending_bytes.clearRetainingCapacity();
        clearBuckets(*_.pending_buckets);
    }

    pub fn clearPending(*_) {
        if (_.pending.len == 0 && _.pending_bytes.len == 0) return;
        if (_.pending.len > 0) { _.drop_rev +%= 1; _.bumpSeq(); }
        _.resetPendingBuffers();
    }

    fn clearEntries(*_) {
        if (_.entries.len == 0 && _.bytes.len == 0) return;
        _.entries.clearRetainingCapacity();
        _.bytes.clearRetainingCapacity();
        clearBuckets(*_.buckets);
    }

    pub fn hostDiffers(text: HostText): bool {
        return _.handle != text.handle || _.fontset_rev != text.fontset_rev ||
            f32Bits(_.fallback_adv) != f32Bits(nonnegF32(text.fallback_adv));
    }

    pub fn syncHost(*_, text: HostText) {
        const adv = nonnegF32(text.fallback_adv);
        if (_.handle == text.handle && _.fontset_rev == text.fontset_rev && f32Bits(_.fallback_adv) == f32Bits(adv)) return;
        _.handle = text.handle;
        _.fontset_rev = text.fontset_rev;
        _.fallback_adv = adv;
        _.clearEntries();
        _.clearPending();
        _.font_epoch +%= 1;
        _.bumpSeq();
    }

    pub fn advanceFrame(*_) {
        if (_.entries.len == 0 && _.pending.len == 0) return;
        const next = _.frame_id +% 1;
        if (next == 0) {
            let i: usize = 0;
            while (i < _.entries.len) : (i += 1) { _.entries.buf[i].last_frame = 0; }
            _.frame_id = 1;
        } else {
            _.frame_id = next;
        }
    }

    /// Evicts entries with `last_frame != frame_id`, compacting UTF-8 bytes & rebuilding buckets in place.
    pub fn compactStaleEntries(*_) {
        const keep = _.frame_id;
        let write_e: usize = 0;
        let write_b: usize = 0;
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const e = _.entries.buf[i];
            if (e.last_frame != keep) continue;
            const elen: usize = e.len as usize;
            const eoff: usize = e.off as usize;
            if (write_b != eoff && elen > 0) {
                let k: usize = 0;
                while (k < elen) : (k += 1) { _.bytes.buf[write_b + k] = _.bytes.buf[eoff + k]; }
            }
            _.entries.buf[write_e] = MeasureEntry{
                hash: e.hash, off: write_b as u32, len: e.len,
                size_bits: e.size_bits, width: e.width, last_frame: e.last_frame, face: e.face,
            };
            write_e += 1;
            write_b += elen;
        }
        if (write_e == _.entries.len) return;
        _.entries.truncate(write_e);
        _.bytes.truncate(write_b);
        clearBuckets(*_.buckets);
        let j: usize = 0;
        while (j < write_e) : (j += 1) { bucketInsert(*_.buckets, _.entries.buf[j].hash, j as u32); }
    }

    pub fn lookupOrQueue(*_, text: []const u8, size_pt: f32, sc: f32, slot: u8, features: u32): MeasureLookup ! RaiiColError {
        const face: u32 = (slot as u32) | (features << 8);
        const n = text.len;
        if (_.handle == 0 || n == 0 || n > MAX_MEASURE_SINGLE_STR || !(size_pt > 0.0) || !(sc > 0.0)) {
            return MeasureLookup{ width: hostFallbackWidth(_.fallback_adv, sc, text, face), missed: false };
        }
        const size_bits = f32Bits(size_pt);
        const hash = measureKeyHash(size_bits, face, text);
        if (idx := findEntry(_.entries.asSlice(), _.buckets.asSlice(), _.bytes.asSlice(), hash, size_bits, face, text)) {
            _.entries.buf[idx].last_frame = _.frame_id;
            return MeasureLookup{ width: _.entries.buf[idx].width, missed: false };
        }
        const fb = hostFallbackWidth(_.fallback_adv, sc, text, face);
        if (_.pending.len < MAX_MEASURE_PENDING && _.pending_bytes.len + n <= MAX_MEASURE_PENDING_BYTES &&
            !hasPendingKey(_.pending.asSlice(), _.pending_buckets.asSlice(), _.pending_bytes.asSlice(), hash, size_bits, face, text))
        {
            const pslot = _.pending.len;
            ensurePendingBuckets(*_.pending_buckets, _.pending.asSlice(), pslot + 1)?;
            const off: u32 = _.pending_bytes.len as u32;
            _.pending_bytes.appendSlice(text)?;
            _.pending.push(MeasurePending{ hash: hash, off: off, len: n as u32, size_pt: size_pt, sc: sc, face: face })?;
            bucketInsert(*_.pending_buckets, hash, pslot as u32);
            _.bumpSeq();
        }
        return MeasureLookup{ width: fb, missed: true };
    }

    fn insertResolved(*_, hash: u64, size_bits: u32, face: u32, frame_id: u32, width: f32, text: []const u8): bool ! RaiiColError {
        if (findEntry(_.entries.asSlice(), _.buckets.asSlice(), _.bytes.asSlice(), hash, size_bits, face, text) != null) return false;
        const eslot = _.entries.len;
        ensureEntryBuckets(*_.buckets, _.entries.asSlice(), eslot + 1)?;
        const off: u32 = _.bytes.len as u32;
        _.bytes.appendSlice(text)?;
        _.entries.push(MeasureEntry{ hash: hash, off: off, len: text.len as u32, size_bits: size_bits, width: width, last_frame: frame_id, face: face })?;
        bucketInsert(*_.buckets, hash, eslot as u32);
        return true;
    }

    pub fn resolvePending(*_, measure_fn: MeasureTextFn, user_data: usize): u64 ! RaiiColError {
        const pn = _.pending.len;
        if (pn == 0) return 0;
        const h = _.handle;
        if (h == 0) { _.clearPending(); return 0; }
        let inserted: u64 = 0;
        let compacted = false;
        let skipped = false;
        let i: usize = 0;
        while (i < pn) : (i += 1) {
            const p = _.pending.buf[i];
            const plen: usize = p.len as usize;
            if (_.entries.len >= _.max_entries || _.bytes.len + plen > _.max_bytes) {
                if (!compacted) { _.compactStaleEntries(); compacted = true; }
                if (_.entries.len >= _.max_entries || _.bytes.len + plen > _.max_bytes) { skipped = true; continue; }
            }
            const lo: usize = p.off as usize;
            const sub = _.pending_bytes.asSlice()[lo .. lo + plen];
            const raw = measure_fn(user_data, h, sub, p.size_pt, p.face);
            const w: f32 = if (std.math.isFinite(raw) && raw > 0.0) nonnegF32(raw) else hostFallbackWidth(_.fallback_adv, p.sc, sub, p.face);
            if (_.insertResolved(p.hash, f32Bits(p.size_pt), p.face, _.frame_id, w, sub)?) inserted += 1;
        }
        _.resetPendingBuffers();
        if (inserted > 0) { _.fill_rev +%= 1; _.bumpSeq(); }
        if (skipped) { _.drop_rev +%= 1; _.bumpSeq(); }
        return inserted;
    }

    pub fn finishOrRetryPass(*_, pass: u8, measure_fn: MeasureTextFn, user_data: usize): bool ! RaiiColError {
        if (!_.hasPending()) return false;
        if (pass + 1 >= MAX_MEASURE_PASSES) { _.clearPending(); return false; }
        return (_.resolvePending(measure_fn, user_data)?) > 0;
    }

    pub fn deinit(*_) { _.~init(); }
    ~init() {
        _.entries.~init(); _.buckets.~init(); _.bytes.~init();
        _.pending.~init(); _.pending_buckets.~init(); _.pending_bytes.~init();
    }
}
