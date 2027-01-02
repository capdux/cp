// Cytoscape Element Texture Cache & Layered Texture Cache
// Faithfully ported from cytoscape/src/extensions/renderer/canvas/{ele-texture-cache, ele-texture-cache-lookup, layered-texture-cache, texture-cache-defs}.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";
import { BoundingBox, Point } from "./math.cp";
import { hashInt, hashF64 } from "./hash.cp";
import { clampF64 } from "./util.cp";

pub const MAX_TEXTURE_LEVELS: usize = 8;
pub const DEFAULT_MIN_ZOOM_LEVEL: i32 = -4;
pub const DEFAULT_MAX_ZOOM_LEVEL: i32 = 4;

/// Discrete zoom bucket (power-of-two mip level) matching Cytoscape's texture cache level math.
pub fn zoomToCacheLevel(zoom: f64): i32 {
    if (zoom <= 1e-6) return DEFAULT_MIN_ZOOM_LEVEL;
    const raw = @as(i32, @intFromFloat(@ceil(std.math.log2(zoom))));
    if (raw < DEFAULT_MIN_ZOOM_LEVEL) return DEFAULT_MIN_ZOOM_LEVEL;
    if (raw > DEFAULT_MAX_ZOOM_LEVEL) return DEFAULT_MAX_ZOOM_LEVEL;
    return raw;
}

/// Effective scale factor for a given discrete cache level.
pub fn cacheLevelToScale(level: i32): f64 {
    return std.math.pow(f64, 2.0, @as(f64, @floatFromInt(level)));
}

pub struct TextureCacheKey {
    pub elemIdx: usize,
    pub styleHash: u32,
    pub level: i32,

    pub fn eql(other: TextureCacheKey): bool {
        return _.elemIdx == other.elemIdx && _.styleHash == other.styleHash && _.level == other.level;
    }

    pub fn hash(): u32 {
        let h = hashInt(@as(u32, @truncate(_.elemIdx)), 0);
        h = hashInt(_.styleHash, h);
        return hashInt(@as(u32, @bitCast(_.level)), h);
    }
}

pub struct TextureCacheEntry {
    pub key: TextureCacheKey,
    pub widthPx: u32 = 0,
    pub heightPx: u32 = 0,
    pub modelBox: BoundingBox = BoundingBox.empty(),
    pub lastUsedTick: u64 = 0,
    pub hitCount: u64 = 0,
    pub dirty: bool = false,
    pub byteSize: usize = 0,
}

pub struct TextureCacheStats {
    pub entries: usize = 0,
    pub hits: u64 = 0,
    pub misses: u64 = 0,
    pub evictions: u64 = 0,
    pub totalBytes: usize = 0,
    pub maxBytes: usize = 0,
}

/// LRU-managed per-element texture cache with zoom-level bucketing and memory budget enforcement.
pub struct ElementTextureCache {
    pub entries: ManagedVec<TextureCacheEntry> = ManagedVec<TextureCacheEntry>.init(std.heap.page_allocator),
    pub maxBytes: usize = 64 * 1024 * 1024, // 64 MB default budget
    pub currentBytes: usize = 0,
    pub tick: u64 = 1,
    pub hits: u64 = 0,
    pub misses: u64 = 0,
    pub evictions: u64 = 0,
    pub enabled: bool = true,

    pub static fn init(maxBytes: usize): ElementTextureCache {
        return ElementTextureCache{
            maxBytes: if (maxBytes > 0) maxBytes else 64 * 1024 * 1024,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.currentBytes = 0;
    }

    /// Look up cached texture entry for `(elemIdx, styleHash, zoom)`. Updates LRU tick on hit.
    pub fn lookup(*_, elemIdx: usize, styleHash: u32, zoom: f64): (*TextureCacheEntry)? {
        if (!_.enabled) return null;
        const level = zoomToCacheLevel(zoom);
        const target = TextureCacheKey{ elemIdx: elemIdx, styleHash: styleHash, level: level };
        _.tick += 1;

        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.eql(target) && !_.entries.items[i].dirty) {
                _.entries.items[i].lastUsedTick = _.tick;
                _.entries.items[i].hitCount += 1;
                _.hits += 1;
                return &_.entries.items[i];
            }
            i += 1;
        }
        _.misses += 1;
        return null;
    }

    /// Insert or update a texture cache entry, evicting least-recently-used entries if over budget.
    pub fn put(
        *_,
        allocator: std.mem.Allocator,
        elemIdx: usize,
        styleHash: u32,
        zoom: f64,
        modelBox: BoundingBox,
    ): !void {
        if (!_.enabled || modelBox.isEmpty()) return;
        const level = zoomToCacheLevel(zoom);
        const scale = cacheLevelToScale(level);
        const wPx: u32 = @max(@as(u32, @intFromFloat(@ceil(modelBox.w * scale))), @as(u32, 1));
        const hPx: u32 = @max(@as(u32, @intFromFloat(@ceil(modelBox.h * scale))), @as(u32, 1));
        const bytes: usize = @as(usize, wPx) * @as(usize, hPx) * 4;

        const key = TextureCacheKey{ elemIdx: elemIdx, styleHash: styleHash, level: level };
        _.tick += 1;

        // Update existing entry if present
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.eql(key)) {
                if (_.currentBytes >= _.entries.items[i].byteSize) {
                    _.currentBytes -= _.entries.items[i].byteSize;
                }
                _.entries.items[i].widthPx = wPx;
                _.entries.items[i].heightPx = hPx;
                _.entries.items[i].modelBox = modelBox;
                _.entries.items[i].lastUsedTick = _.tick;
                _.entries.items[i].dirty = false;
                _.entries.items[i].byteSize = bytes;
                _.currentBytes += bytes;
                _.evictUntilWithinBudget();
                return;
            }
            i += 1;
        }

        if (_.entries.capacity() == 0 && _.entries.length() == 0) _.entries.alloc = allocator;
        try _.entries.push(TextureCacheEntry{
            key: key,
            widthPx: wPx,
            heightPx: hPx,
            modelBox: modelBox,
            lastUsedTick: _.tick,
            hitCount: 0,
            dirty: false,
            byteSize: bytes,
        });
        _.currentBytes += bytes;
        _.evictUntilWithinBudget();
    }

    /// Mark all cached textures for `elemIdx` as dirty (invalidated on style/position change).
    pub fn invalidateElement(*_, elemIdx: usize) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.elemIdx == elemIdx) {
                _.entries.items[i].dirty = true;
            }
            i += 1;
        }
    }

    /// Purge all dirty entries and reclaim memory.
    pub fn purgeDirty(*_): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].dirty) {
                if (_.currentBytes >= _.entries.items[i].byteSize) {
                    _.currentBytes -= _.entries.items[i].byteSize;
                }
                * = _.entries.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    fn evictUntilWithinBudget(*_) {
        while (_.currentBytes > _.maxBytes && _.entries.items.len > 1) {
            let lruIdx: usize = 0;
            let lruTick = _.entries.items[0].lastUsedTick;
            let i: usize = 1;
            while (i < _.entries.items.len) {
                if (_.entries.items[i].lastUsedTick < lruTick) {
                    lruTick = _.entries.items[i].lastUsedTick;
                    lruIdx = i;
                }
                i += 1;
            }
            if (_.currentBytes >= _.entries.items[lruIdx].byteSize) {
                _.currentBytes -= _.entries.items[lruIdx].byteSize;
            }
            * = _.entries.orderedRemove(lruIdx);
            _.evictions += 1;
        }
    }

    pub fn stats(): TextureCacheStats {
        return TextureCacheStats{
            entries: _.entries.items.len,
            hits: _.hits,
            misses: _.misses,
            evictions: _.evictions,
            totalBytes: _.currentBytes,
            maxBytes: _.maxBytes,
        };
    }
}

// ---------------------------------------------------------------------------
// Layered Texture Cache (z-ordered layer partitioning & dirty-rect invalidation)
// ---------------------------------------------------------------------------

pub struct CacheLayer {
    pub layerId: usize = 0,
    pub zStart: usize = 0,
    pub zEnd: usize = 0,
    pub boundingBox: BoundingBox = BoundingBox.empty(),
    pub dirty: bool = true,
    pub renderCount: usize = 0,
    pub elementIds: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.elementIds.deinit();
    }
}

pub struct LayeredTextureCache {
    pub layers: ManagedVec<CacheLayer> = ManagedVec<CacheLayer>.init(std.heap.page_allocator),
    pub maxElementsPerLayer: usize = 64,
    pub invalidationCount: usize = 0,

    pub static fn init(maxElementsPerLayer: usize): LayeredTextureCache {
        return LayeredTextureCache{
            maxElementsPerLayer: if (maxElementsPerLayer > 0) maxElementsPerLayer else 64,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.layers.items.len) {
            _.layers.items[i].deinit(allocator);
            i += 1;
        }
        _.layers.deinit();
    }

    /// Partition z-ordered element list into cache layers of at most `maxElementsPerLayer`.
    pub fn rebuildLayers(
        *_,
        allocator: std.mem.Allocator,
        zOrderedIds: []const usize,
        boxes: []const BoundingBox,
    ): !void {
        let i: usize = 0;
        while (i < _.layers.items.len) {
            _.layers.items[i].deinit(allocator);
            i += 1;
        }
        _.layers.clearRetainingCapacity();
        if (_.layers.capacity() == 0 && _.layers.length() == 0) _.layers.alloc = allocator;

        if (zOrderedIds.len == 0) return;

        let offset: usize = 0;
        let lid: usize = 0;
        while (offset < zOrderedIds.len) {
            const end = @min(offset + _.maxElementsPerLayer, zOrderedIds.len);
            let layer = CacheLayer{
                layerId: lid,
                zStart: offset,
                zEnd: end,
                boundingBox: BoundingBox.empty(),
                dirty: true,
                renderCount: 0,
                elementIds: ManagedVec<usize>.init(allocator),
            };
            errdefer layer.deinit(allocator);

            let k = offset;
            while (k < end) {
                const elemId = zOrderedIds[k];
                try layer.elementIds.push(elemId);
                if (k < boxes.len) {
                    layer.boundingBox.includeBox(boxes[k]);
                }
                k += 1;
            }
            try _.layers.push(layer);
            offset = end;
            lid += 1;
        }
    }

    /// Invalidate every layer containing `elemId` or intersecting `dirtyRect`.
    pub fn invalidateRegion(*_, dirtyRect: BoundingBox) {
        let i: usize = 0;
        while (i < _.layers.items.len) {
            if (_.layers.items[i].boundingBox.intersects(dirtyRect)) {
                _.layers.items[i].dirty = true;
                _.invalidationCount += 1;
            }
            i += 1;
        }
    }

    pub fn invalidateElement(*_, elemId: usize) {
        let i: usize = 0;
        while (i < _.layers.items.len) {
            for (id of _.layers.items[i].elementIds.items) {
                if (id == elemId) {
                    _.layers.items[i].dirty = true;
                    _.invalidationCount += 1;
                    break;
                }
            }
            i += 1;
        }
    }

    /// Mark all dirty layers intersecting `viewportBox` as rendered and return count refreshed.
    pub fn refreshVisibleLayers(*_, viewportBox: BoundingBox): usize {
        let refreshed: usize = 0;
        let i: usize = 0;
        while (i < _.layers.items.len) {
            if (_.layers.items[i].dirty && _.layers.items[i].boundingBox.intersects(viewportBox)) {
                _.layers.items[i].dirty = false;
                _.layers.items[i].renderCount += 1;
                refreshed += 1;
            }
            i += 1;
        }
        return refreshed;
    }

    pub fn dirtyLayerCount(): usize {
        let c: usize = 0;
        for (l of _.layers.items) {
            if (l.dirty) c += 1;
        }
        return c;
    }
}
