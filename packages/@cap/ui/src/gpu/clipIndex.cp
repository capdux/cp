// Origin: Ported from _ref/blood/pkg/ui/gpu/clip_index.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// The frame's clip interner: an open-addressed generation-stamped index from a `ClipRect`'s exact
// bit pattern to its first slot in `FrameBuffers.clips`, so `encodeGpu` dedupes thousands of
// rounded clips in O(1) each instead of rescanning the table.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";

/// Sentinel clip-buffer index (`0xFFFFFFFF`) leaving a glyph, stroke or triangle unclipped.
pub const NO_CLIP: u32 = 0xFFFFFFFF;

/// Slots in the GPU clip buffer (`MAX_CLIPS` in `metal_mac.m`, `wgpu_linux.c`, `d3d12_win.c`,
/// and `UI_CLIP_CAP` in `ui_clips.h`).
pub const MAX_CLIPS: usize = 16384;

/// Index slots: a power of two at least twice `MAX_CLIPS`, so a full clip table still probes short.
pub const CLIP_INDEX_SLOTS: usize = 32768;

/// One slot of the GPU clip buffer: `rect` (`x, y, w, h` in points) and per-corner radii
/// `[tl, tr, br, bl]` in points. 32 bytes, 16-aligned, no padding. An all-zero `rect` clips
/// nothing; `max(radii) <= 0.01` keeps the exact axis-aligned rectangle fast path.
pub @c struct ClipRect {
    rect: [4]f32 align(16),
    radii: [4]f32 align(16),
}

/// Result of probing `ClipIndex` for a `ClipRect`: the final table bucket `slot` and an optional
/// existing index in `FrameBuffers.clips`.
pub struct ClipProbeResult {
    slot: usize = 0,
    found: u32? = null,
}

/// Bit-exact equality for 4-lane `f32` arrays (preserves `-0.0` vs `+0.0` and `NaN` bit patterns).
pub fn sameF32x4Bits(a: [4]f32, b: [4]f32): bool {
    const a0: u32 = @bitCast(a[0]);
    const b0: u32 = @bitCast(b[0]);
    const a1: u32 = @bitCast(a[1]);
    const b1: u32 = @bitCast(b[1]);
    const a2: u32 = @bitCast(a[2]);
    const b2: u32 = @bitCast(b[2]);
    const a3: u32 = @bitCast(a[3]);
    const b3: u32 = @bitCast(b[3]);
    return a0 == b0 && a1 == b1 && a2 == b2 && a3 == b3;
}

/// Bit-exact equality for two `ClipRect` instances.
pub fn sameClipBits(a: ClipRect, b: ClipRect): bool {
    return sameF32x4Bits(a.rect, b.rect) && sameF32x4Bits(a.radii, b.radii);
}

/// Wrapping splitmix-inspired hash over all 8 `f32` bit lanes of a `ClipRect`.
pub fn clipHash(c: ClipRect): u64 {
    let h: u64 = 0x9E37_79B9_7F4A_7C15;
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        const rb: u32 = @bitCast(c.rect[i]);
        const qb: u32 = @bitCast(c.radii[i]);
        h = (h ^ (rb as u64)) *% 0xBF58_476D_1CE4_E5B9;
        h = (h ^ (qb as u64)) *% 0x94D0_49BB_1331_11EB;
    }
    return h ^ (h >> 31);
}

/// Generation-stamped open-addressed clip interner: each slot stores `(gen << 32) | clip_slot`.
/// A slot carrying any other generation reads as empty, so resetting between frames costs one
/// increment without sweeping 256 KiB.
pub struct ClipIndex {
    slots: ManagedVec<u64>,
    gen: u32 = 0,

    /// Creates an empty unsized index (falls back to linear scan until `ensure()` is called).
    static fn empty(alloc: std.mem.Allocator): ClipIndex {
        return ClipIndex{
            slots: ManagedVec<u64>.init(alloc),
            gen: 0,
        };
    }

    /// Creates a pre-sized empty index (`CLIP_INDEX_SLOTS` slots, 256 KiB).
    static fn init(alloc: std.mem.Allocator): ClipIndex ! RaiiColError {
        let ix = ClipIndex.empty(alloc);
        ix.ensure()?;
        return ix;
    }

    /// Sizes an unsized index before the zero-allocation encoder runs.
    fn ensure(*_): void ! RaiiColError {
        if (_.slots.len >= CLIP_INDEX_SLOTS) return;
        _.slots.clearRetainingCapacity();
        _.slots.reserve(CLIP_INDEX_SLOTS)?;
        let i: usize = 0;
        while (i < CLIP_INDEX_SLOTS) : (i += 1) {
            _.slots.appendAssumeCapacity(0);
        }
        _.gen = 1;
    }

    /// Returns whether the hash index table has been allocated.
    fn isSized(): bool {
        return _.slots.len >= CLIP_INDEX_SLOTS;
    }

    /// Returns current frame generation counter.
    fn generation(): u32 {
        return _.gen;
    }

    /// Starts a new frame: every slot of the previous generation reads as empty.
    fn reset(*_) {
        if (_.gen == 0xFFFF_FFFF) {
            let slice = _.slots.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) : (i += 1) {
                slice[i] = 0;
            }
            _.gen = 1;
        } else {
            _.gen += 1;
        }
    }

    /// Probes where `c` ends up: `(slot, existing_index)` when this frame already holds `c`,
    /// otherwise the empty table slot to claim.
    fn probe(clips: []const ClipRect, c: ClipRect): ClipProbeResult {
        const n = _.slots.len;
        if (n == 0) {
            return ClipProbeResult{ slot: 0, found: null };
        }
        const mask: usize = n - 1;
        const tag: u64 = (_.gen as u64) << 32;
        const slot_slice = _.slots.asSlice();
        let p: usize = (clipHash(c) as usize) & mask;
        let steps: usize = 0;
        while (true) {
            const v = slot_slice[p];
            if ((v & 0xFFFF_FFFF_0000_0000) != tag || steps > mask) {
                return ClipProbeResult{ slot: p, found: null };
            }
            const at: usize = (v & 0xFFFF_FFFF) as usize;
            if (at < clips.len && sameClipBits(clips[at], c)) {
                return ClipProbeResult{ slot: p, found: at as u32 };
            }
            p = (p + 1) & mask;
            steps += 1;
        }
    }

    /// Records `clips[at]` as the first slot holding its bits, unless an earlier slot already does.
    fn seed(*_, clips: []const ClipRect, at: usize) {
        if (_.slots.len == 0 || at >= clips.len) return;
        const res = _.probe(clips, clips[at]);
        if (res.found == null) {
            let slice = _.slots.asMutSlice();
            slice[res.slot] = ((_.gen as u64) << 32) | (at as u64);
        }
    }

    /// Returns the slot of `c` in `clips`, appending on first sight; returns `MAX_CLIPS as u32`
    /// when the table is full (fail closed). An unsized index falls back to linear scan with the
    /// exact same results.
    fn intern(*_, clips: *ManagedVec<ClipRect>, c: ClipRect): u32 {
        if (_.slots.len == 0) {
            const slice = clips.asSlice();
            let i: usize = 0;
            while (i < slice.len) : (i += 1) {
                if (sameClipBits(slice[i], c)) {
                    return i as u32;
                }
            }
            if (clips.len >= MAX_CLIPS) {
                return MAX_CLIPS as u32;
            }
            clips.push(c) catch return MAX_CLIPS as u32;
            return (clips.len - 1) as u32;
        }
        const res = _.probe(clips.asSlice(), c);
        if (at := res.found) {
            return at;
        }
        if (clips.len >= MAX_CLIPS) {
            return MAX_CLIPS as u32;
        }
        const at = clips.len;
        clips.push(c) catch return MAX_CLIPS as u32;
        let slice = _.slots.asMutSlice();
        slice[res.slot] = ((_.gen as u64) << 32) | (at as u64);
        return at as u32;
    }

    /// Explicitly releases the backing slot buffer (also called automatically by `~init()`).
    fn deinit(*_) {
        _.slots.deinit();
        _.gen = 0;
    }

    ~init() {
        _.slots.deinit();
        _.gen = 0;
    }
}
