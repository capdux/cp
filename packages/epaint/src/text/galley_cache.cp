// packages/epaint/src/text/galley_cache.cp — Per-frame GalleyCache, ViewportKey, MissingGlyphPolicy (epaint::text::galley_cache)
const std = @import("std");
import { LayoutJob } from "./layout_job.cp";
import { Galley } from "./galley.cp";
import { OwnedList } from "../util.cp";

/// Identifies an independently rendered viewport's text-layout cache.
pub struct ViewportKey {
    value: u64 = 0,

    pub const DEFAULT: ViewportKey = ViewportKey{ value: 0 };

    pub static fn new(value: u64): ViewportKey {
        return ViewportKey{ value: value };
    }

    pub fn eq(other: ViewportKey): bool {
        return _.value == other.value;
    }
}

/// What to do with characters that no installed font or rasterizer can draw.
pub enum MissingGlyphPolicy {
    /// Draw a replacement box ("tofu").
    Tofu,
    /// Return an error / panic when a glyph is missing (useful in tests).
    Panic,

    pub static fn default(): MissingGlyphPolicy {
        return .Tofu;
    }

    pub fn eq(other: MissingGlyphPolicy): bool {
        return _ == other;
    }
}

struct CachedGalley {
    hash: u64,
    generation: u32,
    galley: Galley,
}

/// Caches laid-out `Galley` instances between consecutive UI passes,
/// evicting entries not accessed in the previous pass.
pub struct GalleyCache {
    generation: u32 = 0,
    entries: OwnedList<CachedGalley> = OwnedList<CachedGalley>.init(),

    pub static fn default(): GalleyCache {
        return GalleyCache{
            generation: 0,
            entries: OwnedList<CachedGalley>.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.galley.deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    /// Look up a cached `Galley` matching `job` and refresh its generation.
    pub fn get(*_, job: *const LayoutJob): (*const Galley)? {
        const h = job.hash();
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hash == h && _.entries.items[i].galley.job.eq(job)) {
                _.entries.items[i].generation = _.generation;
                return &_.entries.items[i].galley;
            }
        }
        return null;
    }

    /// Insert a newly laid-out `Galley` into the cache and return a pointer to it.
    pub fn insert(*_, alloc: std.mem.Allocator, galley: Galley): (*const Galley)! {
        const h = galley.job.hash();
        _.entries.append(alloc, CachedGalley{
            hash: h,
            generation: _.generation,
            galley: galley,
        })?;
        return &_.entries.items[_.entries.items.len - 1].galley;
    }

    /// Evict entries not used in the last pass and advance the generation counter.
    pub fn flushCache(*_, alloc: std.mem.Allocator) {
        const current_gen = _.generation;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].generation != current_gen) {
                _.entries.items[i].galley.deinit(alloc);
                * = _.entries.swapRemove(i);
            } else {
                i += 1;
            }
        }
        _.generation +%= 1;
    }

    /// Clear all cached galleys immediately.
    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.galley.deinit(alloc);
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn numGalleys(): usize {
        return _.entries.items.len;
    }
}
