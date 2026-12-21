// High-level glyph outline cache, text run measurement, and TTC/OTC font
// collection matcher (`GlyphOutlineCache`, `TextMetrics`, `FontCollectionMatcher`).

const std = @import("std");
import { GlyphId, BoundingBoxF32 } from "../../../font-types/src/index.cp";
import { FontRef, FileRef, CollectionRef } from "../../../read-fonts/src/index.cp";
import { Size, LocationRef } from "../instance.cp";
import { Attributes } from "../attribute.cp";
import { Charmap } from "../charmap.cp";
import { Metrics, GlyphMetrics } from "../metrics.cp";
import { OutlinePen, AdjustedMetrics, DrawSettings } from "../outline/path.cp";
import { OutlineGlyphCollection } from "../outline/mod.cp";

// ============================================================================
// TextRunMetrics — UTF-8 String Measurement Using Charmap + GlyphMetrics
// ============================================================================

/// Summary of horizontal metrics for a UTF-8 text run measured against a font.
pub struct TextRunMetrics {
    /// Total horizontal advance width (in pixels if scaled, or font units).
    totalAdvance: f32,
    /// Number of Unicode scalar values decoded from the UTF-8 string.
    codepointCount: usize,
    /// Number of codepoints that mapped to a non-`.notdef` glyph.
    mappedCount: usize,
    /// Number of codepoints that fell back to `.notdef` (gid 0).
    missingCount: usize,
    /// Line ascent from global `Metrics`.
    ascent: f32,
    /// Line descent from global `Metrics`.
    descent: f32,
    /// Line height (`ascent - descent + leading`).
    lineHeight: f32,

    /// Measures a UTF-8 string `text` using `font` at `size` and `location`.
    pub static fn measureUtf8(
        font: FontRef,
        text: []const u8,
        size: Size,
        location: LocationRef,
    ): TextRunMetrics {
        const globalM = Metrics.new(font, size, location);
        const glyphM = GlyphMetrics.new(font, size, location);
        const cmap = Charmap.new(font);

        let res = TextRunMetrics {
            .totalAdvance = 0.0,
            .codepointCount = 0,
            .mappedCount = 0,
            .missingCount = 0,
            .ascent = globalM.ascent,
            .descent = globalM.descent,
            .lineHeight = globalM.lineHeight(),
        };

        let i: usize = 0;
        while (i < text.len) {
            const seqLen = std.unicode.utf8ByteSequenceLength(text[i]) catch {
                i += 1;
                continue;
            };
            if (i + seqLen > text.len) break;
            const cp = std.unicode.utf8Decode(text[i .. i + seqLen]) catch {
                i += 1;
                continue;
            };
            i += seqLen;
            res.codepointCount += 1;

            const gidOpt = cmap.map(@as(u32, cp));
            const gid = gidOpt orelse GlyphId.NOTDEF;
            if (gid.toU32() == 0) {
                res.missingCount += 1;
            } else {
                res.mappedCount += 1;
            }
            if (adv := glyphM.advanceWidth(gid)) {
                res.totalAdvance += adv;
            }
        }
        return res;
    }
}

// ============================================================================
// GlyphOutlineCache — Ring Cache for Scaled Glyph Outlines
// ============================================================================

/// Cache key for a scaled glyph outline.
pub struct OutlineCacheKey {
    glyphId: u32,
    ppemBits: u32,
    isHinted: bool,

    pub static fn make(gid: GlyphId, size: Size, isHinted: bool): OutlineCacheKey {
        const p: f32 = size.ppem() orelse 0.0;
        return OutlineCacheKey {
            .glyphId = gid.toU32(),
            .ppemBits = @bitCast(p),
            .isHinted = isHinted,
        };
    }

    pub fn eql(other: OutlineCacheKey): bool {
        return _.glyphId == other.glyphId and
            _.ppemBits == other.ppemBits and
            _.isHinted == other.isHinted;
    }
}

/// Entry stored inside `GlyphOutlineCache`.
pub struct CachedOutline {
    key: OutlineCacheKey,
    pen: OutlinePen,
    metrics: AdjustedMetrics,
    occupied: bool,
}

/// Fixed-slot ring cache of scaled `OutlinePen`s to avoid redundant glyph
/// decoding/hinting during repeated rendering of common characters.
pub struct GlyphOutlineCache {
    allocator: std.mem.Allocator,
    slots: []CachedOutline,
    nextEvict: usize,
    hits: usize,
    misses: usize,

    pub static fn init(allocator: std.mem.Allocator, capacity: usize): GlyphOutlineCache! {
        const cap = @max(capacity, 8);
        let slots = try unsafe { allocator.alloc(CachedOutline, cap) };
        let i: usize = 0;
        while (i < cap) : (i += 1) {
            slots[i] = CachedOutline {
                .key = OutlineCacheKey { .glyphId = 0, .ppemBits = 0, .isHinted = false },
                .pen = OutlinePen.init(allocator),
                .metrics = AdjustedMetrics.defaultVal(),
                .occupied = false,
            };
        }
        return GlyphOutlineCache {
            .allocator = allocator,
            .slots = slots,
            .nextEvict = 0,
            .hits = 0,
            .misses = 0,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) : (i += 1) {
            _.slots[i].pen.deinit();
        }
        unsafe { _.allocator.free(_.slots); }
    }

    /// Looks up `(gid, settings)` in the cache, or draws & caches it on miss.
    pub fn getOrDraw(
        *_,
        outlines: OutlineGlyphCollection,
        gid: GlyphId,
        settings: DrawSettings,
    ): (*const CachedOutline)! {
        const key = OutlineCacheKey.make(gid, settings.size, settings.hinting.isHinted());
        let i: usize = 0;
        while (i < _.slots.len) : (i += 1) {
            if (_.slots[i].occupied and _.slots[i].key.eql(key)) {
                _.hits += 1;
                return &_.slots[i];
            }
        }

        _.misses += 1;
        const slotIdx = _.nextEvict;
        _.nextEvict = (_.nextEvict + 1) % _.slots.len;

        let slot = &_.slots[slotIdx];
        slot.pen.clear();
        const glyph = outlines.get(gid) orelse return error.GlyphNotFound;
        slot.metrics = try glyph.draw(_.allocator, settings, &slot.pen);
        slot.key = key;
        slot.occupied = true;
        return slot;
    }
}

// ============================================================================
// FontCollectionMatcher — Best-Face Selection Across TTC/OTC Collections
// ============================================================================

/// Selects the face index inside a `FileRef` (single font or TTC/OTC collection)
/// whose `Attributes` best match `target` using `Attributes.matchDistance`.
pub fn matchBestFaceInFile(fileRef: FileRef, target: Attributes): u32? {
    const faceCount = fileRef.numFonts();
    if (faceCount == 0) return null;

    let bestIdx: u32 = 0;
    let bestDist: f32 = std.math.inf(f32);

    let i: u32 = 0;
    while (i < faceCount) : (i += 1) {
        const font = fileRef.font(i) catch continue;
        const attrs = Attributes.fromFont(font);
        const d = attrs.matchDistance(target);
        if (d < bestDist) {
            bestDist = d;
            bestIdx = i;
        }
    }
    return bestIdx;
}
