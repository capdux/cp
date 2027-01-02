import { ManagedVec } from "cap:col";
// Source: /data/dev/capsurf/vendor/parley/parley_engine/src/shape/{shaped_text,reshape,shaper,glyph}.rs
// Copyright 2026 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// Pure CP 1:1 port of `parley_engine/src/shape/{shaped_text,reshape}.rs`.
// Data structures to store the result of shaping (`ShapedText`) and incremental
// line/edit reshaping (`EngineReshaper`, `ReshapeEdit`, `ReshapePlan`, `ReshapedText`).

import {
    FontVariation,
    FontFeature,
} from "./resolve.cp";

import {
    decodeUtf8Next,
    reorderVisualRuns,
} from "./bidi.cp";

import {
    fallbackAdvanceForCodepoint,
} from "./fontique.cp";

import {
    AtomRange,
    EngineUsizeRange,
    EngineTextRange,
    EngineWhitespace,
    EngineNormalizedCoord,
    EngineFontInstance,
    EngineCharacterFlags,
    EngineCharacter,
    ShapedClusterFlags,
    ShapedGlyphData,
    ShapedClusterData,
    EngineFontMetrics,
    ShapedRunData,
    ShapedSlice,
    ShapeCacheKey,
    EngineShapeCache,
} from "./engine_atom.cp";

// ============================================================================
// Compile-Time Feature Gates (mirroring parley_engine/src/lib.rs)
// ============================================================================

/// Compile-time feature gate mirroring `parley_engine` Cargo feature `std`.
pub const FEATURE_STD: bool = true;

/// Returns `true` when standard library support (`FEATURE_STD`) is enabled.
@cfg(FEATURE_STD)
pub fn engineHasStd(): bool {
    return true;
}

/// Returns `false` when built in `no_std` mode (`not(FEATURE_STD)`).
@cfg(not(FEATURE_STD))
pub fn engineHasStd(): bool {
    return false;
}

// ============================================================================
// Shaping Input / Output Buffer Primitives (`shape/shaped_text.rs`)
// ============================================================================

/// Per-character analysis flags passed into [`ShapedText.pushRun`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineCharInfo {
    /// Packed analysis flags.
    bits: u8 = 0;

    const GRAPHEME_START: u8 = 1 << 0;
    const WORD_BOUNDARY: u8 = 1 << 1;
    const SOFT_WRAP_OPPORTUNITY: u8 = 1 << 2;
    const DEFAULT_IGNORABLE: u8 = 1 << 3;
    const INLINE_OBJECT: u8 = 1 << 4;
    const BIDI_RESET_AT_LINE_END: u8 = 1 << 5;

    /// Constructs an `EngineCharInfo` from individual Unicode analysis properties.
    static fn new(
        grapheme_start: bool,
        word_boundary: bool,
        soft_wrap_opportunity: bool,
        default_ignorable: bool,
        inline_object: bool,
        bidi_reset_at_line_end: bool,
    ): EngineCharInfo {
        let b: u8 = (if (grapheme_start) EngineCharInfo.GRAPHEME_START else 0) |
            (if (word_boundary) EngineCharInfo.WORD_BOUNDARY else 0) |
            (if (soft_wrap_opportunity) EngineCharInfo.SOFT_WRAP_OPPORTUNITY else 0) |
            (if (default_ignorable) EngineCharInfo.DEFAULT_IGNORABLE else 0) |
            (if (inline_object) EngineCharInfo.INLINE_OBJECT else 0) |
            (if (bidi_reset_at_line_end) EngineCharInfo.BIDI_RESET_AT_LINE_END else 0);
        return EngineCharInfo{ bits: b };
    }

    /// Returns `true` if this character starts an extended grapheme cluster.
    fn isGraphemeStart(): bool {
        return (_.bits & EngineCharInfo.GRAPHEME_START) != 0;
    }

    /// Returns `true` if there is a word boundary before this character.
    fn isWordBoundary(): bool {
        return (_.bits & EngineCharInfo.WORD_BOUNDARY) != 0;
    }

    /// Returns `true` if there is a soft wrap opportunity before this character.
    fn isSoftWrapOpportunity(): bool {
        return (_.bits & EngineCharInfo.SOFT_WRAP_OPPORTUNITY) != 0;
    }

    /// Returns `true` if this character has the `Default_Ignorable_Code_Point` property.
    fn isDefaultIgnorable(): bool {
        return (_.bits & EngineCharInfo.DEFAULT_IGNORABLE) != 0;
    }

    /// Returns `true` if this character stands in for an inline object (`U+FFFC`).
    fn isInlineObject(): bool {
        return (_.bits & EngineCharInfo.INLINE_OBJECT) != 0;
    }

    /// Returns `true` if UAX #9 rule L1 resets this character's bidi level at line end.
    fn isBidiResetAtLineEnd(): bool {
        return (_.bits & EngineCharInfo.BIDI_RESET_AT_LINE_END) != 0;
    }
}

/// An itemized text segment sharing a single bidi level and script.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineSegment {
    /// Source byte and character range of this segment.
    range: EngineTextRange = EngineTextRange{};
    /// Resolved UAX #9 bidi embedding level (odd = RTL, even = LTR).
    bidi_level: u8 = 0;
    /// OpenType 4-byte script tag (e.g. `0x4C61746E` for `"Latn"`).
    script_tag: u32 = 0x4C61746E;

    /// Returns `true` if this segment has right-to-left direction.
    fn isRtl(): bool {
        return (_.bidi_level & 1) == 1;
    }
}

/// Per-run shaping options supplied to [`ShapedText.pushRun`].
@[Copy, Clone, Debug]
pub struct EngineShapeOptions {
    /// Target font size in layout pixels.
    font_size: f32 = 16.0;
    /// Point size used for optical sizing (`opsz`).
    point_size: f32 = 16.0;
    /// Optional OpenType language tag.
    language_tag: u32? = null;
    /// OpenType features active for this run.
    features: []const FontFeature = &.{};
    /// Font variation axis settings active for this run.
    variations: []const FontVariation = &.{};
}

/// Single glyph info produced by the shaper buffer (1:1 with `harfrust::GlyphInfo`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineGlyphInfo {
    /// Font glyph ID.
    glyph_id: u32 = 0;
    /// Logical character offset relative to the start of the shaped range.
    cluster: u32 = 0;
    /// Whether breaking before this glyph is unsafe without reshaping.
    unsafe_to_break: bool = false;
    /// Whether concatenating before this glyph is unsafe without reshaping.
    unsafe_to_concat: bool = false;
}

/// Single glyph positioning entry produced by the shaper buffer (1:1 with `harfrust::GlyphPosition`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineGlyphPosition {
    /// Horizontal advance in font design units.
    x_advance: i32 = 0;
    /// Vertical advance in font design units.
    y_advance: i32 = 0;
    /// Horizontal offset in font design units.
    x_offset: i32 = 0;
    /// Vertical offset in font design units (Y-up in font space).
    y_offset: i32 = 0;
}

/// Input character pushed into [`EngineGlyphBuffer`] before shaping.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineBufferInputChar {
    /// Unicode scalar value.
    codepoint: u32 = 0;
    /// Logical cluster offset relative to the shaped range start.
    cluster: u32 = 0;
}

/// Reusable shaping buffer holding input characters and output glyph infos/positions.
pub struct EngineGlyphBuffer {
    /// Queued input characters with cluster values.
    inputs: ManagedVec<EngineBufferInputChar> = ManagedVec<EngineBufferInputChar>.init(std.heap.page_allocator);
    /// Shaped glyph info entries in visual order.
    infos: ManagedVec<EngineGlyphInfo> = ManagedVec<EngineGlyphInfo>.init(std.heap.page_allocator);
    /// Shaped glyph positioning entries in visual order.
    positions: ManagedVec<EngineGlyphPosition> = ManagedVec<EngineGlyphPosition>.init(std.heap.page_allocator);
    /// Pre-context byte length recorded for contextual shaping.
    pre_context_len: usize = 0;
    /// Post-context byte length recorded for contextual shaping.
    post_context_len: usize = 0;
    /// Whether this buffer is configured for RTL shaping.
    is_rtl: bool = false;
    /// Whether unsafe-to-concat flags are requested.
    produce_safe_to_concat: bool = false;

    /// Creates an empty reusable `EngineGlyphBuffer`.
    static fn init(): EngineGlyphBuffer {
        return EngineGlyphBuffer{};
    }

    /// Releases all backing memory.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.inputs.deinit();
        _.infos.deinit();
        _.positions.deinit();
    }

    /// Clears queued inputs and shaped outputs while retaining capacity.
    fn clear(*_) {
        _.inputs.clearRetainingCapacity();
        _.infos.clearRetainingCapacity();
        _.positions.clearRetainingCapacity();
        _.pre_context_len = 0;
        _.post_context_len = 0;
    }

    /// Pushes a Unicode scalar value and its logical cluster offset into the buffer.
    fn pushChar(*_, allocator: std.mem.Allocator, cp: u32, cluster: u32): void! {
        if (_.inputs.buf.len == 0) _.inputs.alloc = allocator;
        try _.inputs.push(EngineBufferInputChar{
            codepoint: cp,
            cluster: cluster,
        });
    }

    /// Records contextual pre-text length for boundary-aware shaping.
    fn setPreContext(*_, pre_text: []const u8) {
        _.pre_context_len = pre_text.len;
    }

    /// Records contextual post-text length for boundary-aware shaping.
    fn setPostContext(*_, post_text: []const u8) {
        _.post_context_len = post_text.len;
    }

    /// Shapes the queued `inputs` into `infos` and `positions` using deterministic
    /// fallback metrics scaled to `units_per_em`, handling RTL visual reversal.
    fn shapeQueued(
        *_,
        allocator: std.mem.Allocator,
        font_size: f32,
        units_per_em: u16,
        is_rtl: bool,
        produce_safe_to_concat: bool,
    ): void! {
        _.infos.clearRetainingCapacity();
        _.positions.clearRetainingCapacity();
        _.is_rtl = is_rtl;
        _.produce_safe_to_concat = produce_safe_to_concat;

        let upem: f32 = if (units_per_em == 0) 1000.0 else (units_per_em as f32);
        let safe_font_size: f32 = if (font_size <= 0.0) 16.0 else font_size;

        let n: usize = _.inputs.items.len;
        if (n == 0) return;

        if (_.infos.buf.len == 0) _.infos.alloc = allocator;
        if (_.positions.buf.len == 0) _.positions.alloc = allocator;
        try _.infos.ensureUnusedCapacity(n);
        try _.positions.ensureUnusedCapacity(n);

        let i: usize = 0;
        while (i < n) {
            let idx: usize = if (is_rtl) (n - 1 - i) else i;
            let inp = _.inputs.items[idx];
            let px_adv: f32 = fallbackAdvanceForCodepoint(inp.codepoint, safe_font_size);
            let design_adv: i32 = ((px_adv / safe_font_size) * upem) as i32;
            let unsafe_concat: bool = !produce_safe_to_concat;
            try _.infos.push(EngineGlyphInfo{
                glyph_id: inp.codepoint,
                cluster: inp.cluster,
                unsafe_to_break: false,
                unsafe_to_concat: unsafe_concat,
            });
            try _.positions.push(EngineGlyphPosition{
                x_advance: design_adv,
                y_advance: 0,
                x_offset: 0,
                y_offset: 0,
            });
            i += 1;
        }
    }
}

/// Range pair returned by [`pushGlyphBuffer`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PushGlyphBufferResult {
    /// Range of newly appended clusters into `shaped_clusters`.
    shaped_clusters_range: AtomRange = AtomRange.empty();
    /// Range of newly appended non-inlined glyphs into `glyphs`.
    glyphs_range: EngineUsizeRange = EngineUsizeRange.empty();
}

/// Internal accumulator used while converting shaper glyph entries into [`ShapedClusterData`].
@[Copy, Clone, PartialEq, Debug]
struct PendingCluster {
    id: u32 = 0;
    characters_start: usize = 0;
    glyphs_start: usize = 0;
    glyphs: u32 = 0;
    inline_glyph: ShapedGlyphData? = null;
    advance: f32 = 0.0;
    safe_to_break_before: bool = true;
    safe_to_concat_before: bool = false;
}

/// Flushes a [`PendingCluster`], whose characters end at `char_end`, onto `shaped_clusters`.
fn flushPendingCluster(
    allocator: std.mem.Allocator,
    cluster: PendingCluster,
    char_end: usize,
    characters: []const EngineCharacter,
    shaped_clusters: *ManagedVec<ShapedClusterData>,
    glyphs: *ManagedVec<ShapedGlyphData>,
): void! {
    let first_character = characters[cluster.characters_start];
    let is_newline: bool = first_character.whitespace == .Newline;
    let is_inline_object: bool = first_character.flags.isInlineObject();

    let glyph_offset: u32 = cluster.glyphs_start as u32;
    let glyph_len: u8 = 0;
    let has_inline: bool = false;
    let advance: f32 = 0.0;

    if (is_newline || is_inline_object) {
        // Elide glyphs and advances of newlines and inline objects. Note that inline objects'
        // advances can be set later by the user.
        glyph_offset = cluster.glyphs_start as u32;
        glyph_len = 0;
        has_inline = false;
        advance = 0.0;
    } else if (ig := cluster.inline_glyph) {
        glyph_offset = ig.id;
        glyph_len = 1;
        has_inline = true;
        advance = cluster.advance;
    } else {
        advance = cluster.advance;
        if (cluster.glyphs <= 255) {
            glyph_len = cluster.glyphs as u8;
        } else {
            // If more than 255 glyphs were produced, we keep only the first 255, drop the rest,
            // and recompute the advance. This should only happen with artificial input, like
            // 255+ invisible characters inside a ligature, or a malformed font.
            let target_len: usize = cluster.glyphs_start + 255;
            if (target_len < glyphs.items.len) {
                glyphs.truncate(target_len);
            }
            let sum: f32 = 0.0;
            let gi: usize = cluster.glyphs_start;
            while (gi < glyphs.items.len) {
                sum += glyphs.items[gi].advance;
                gi += 1;
            }
            advance = sum;
            glyph_len = 255;
        }
        glyph_offset = cluster.glyphs_start as u32;
        has_inline = false;
    }

    let internal_soft_wrap: bool = false;
    let ci: usize = cluster.characters_start + 1;
    while (ci < char_end && ci < characters.len) {
        if (characters[ci].flags.isSoftWrapOpportunity()) {
            internal_soft_wrap = true;
            break;
        }
        ci += 1;
    }

    let flags = ShapedClusterFlags.new(glyph_len)
        .withGraphemeStart(first_character.grapheme_start)
        .withSafeToBreakBefore(cluster.safe_to_break_before)
        .withSafeToConcatBefore(cluster.safe_to_concat_before)
        .withInlineGlyph(has_inline)
        .withInlineObject(is_inline_object)
        .withInternalSoftWrapOpportunity(internal_soft_wrap)
        .withFirstChar(
            first_character.flags.isSoftWrapOpportunity(),
            first_character.whitespace,
            first_character.flags.isDefaultIgnorable(),
        );

    if (shaped_clusters.buf.len == 0) shaped_clusters.alloc = allocator;
    try shaped_clusters.push(ShapedClusterData{
        chars_range: AtomRange.new(cluster.characters_start as u32, char_end as u32),
        style_index: first_character.style_index,
        glyph_offset: glyph_offset,
        flags: flags,
        advance: advance,
    });
}

/// Processes shaped glyphs from `glyph_buffer` and converts them into [`ShapedClusterData`]
/// and [`ShapedGlyphData`].
///
/// # Parameters
///
/// ## Output Parameters (mutated by this function):
/// * `shaped_clusters` - ArrayList where new `ShapedClusterData` entries will be pushed.
/// * `glyphs` - ArrayList where new `ShapedGlyphData` entries will be pushed. Note: single-glyph
///   clusters with zero offsets are inlined directly into `ShapedClusterData`.
///
/// ## Input Parameters:
/// * `scale_factor` - Scaling factor used to convert font units to the target size.
/// * `glyph_infos` / `glyph_positions` - Shaper glyph entries in visual order.
/// * `reverse_order` - When `true` (RTL runs), iterates in reverse to process logically.
/// * `characters` - The characters that the shaped clusters' character ranges index into.
/// * `characters_range` - The range of `characters` that was shaped.
/// * `produce_safe_to_concat_flags` - Whether the shaper was asked to produce unsafe-to-concat
///   glyph flags.
fn processShapedClusters(
    allocator: std.mem.Allocator,
    shaped_clusters: *ManagedVec<ShapedClusterData>,
    glyphs: *ManagedVec<ShapedGlyphData>,
    scale_factor: f32,
    glyph_infos: []const EngineGlyphInfo,
    glyph_positions: []const EngineGlyphPosition,
    reverse_order: bool,
    characters: []const EngineCharacter,
    characters_range: EngineUsizeRange,
    produce_safe_to_concat_flags: bool,
): void! {
    let cluster = PendingCluster{
        id: 0,
        characters_start: characters_range.start,
        glyphs_start: glyphs.items.len,
        glyphs: 0,
        inline_glyph: null,
        advance: 0.0,
        safe_to_break_before: true,
        // A run without glyphs is not necessarily safe to concat: the shaper only produces flags
        // on glyphs, and a run can be glyphless conditional on the text before it.
        safe_to_concat_before: false,
    };

    let count: usize = if (glyph_infos.len < glyph_positions.len) glyph_infos.len else glyph_positions.len;
    let step: usize = 0;
    while (step < count) {
        let idx: usize = if (reverse_order) (count - 1 - step) else step;
        let glyph_info = glyph_infos[idx];
        let glyph_pos = glyph_positions[idx];

        if (glyph_info.cluster != cluster.id) {
            let char_end: usize = characters_range.start + (glyph_info.cluster as usize);
            try flushPendingCluster(allocator, cluster, char_end, characters, shaped_clusters, glyphs);

            cluster = PendingCluster{
                id: glyph_info.cluster,
                characters_start: char_end,
                glyphs_start: glyphs.items.len,
                glyphs: 0,
                inline_glyph: null,
                advance: 0.0,
                safe_to_break_before: true,
                safe_to_concat_before: false,
            };
        }

        if (cluster.glyphs == 0) {
            cluster.safe_to_break_before = !glyph_info.unsafe_to_break;
            // Without the flag being produced, we can't know whether it's safe to concat.
            cluster.safe_to_concat_before = produce_safe_to_concat_flags && !glyph_info.unsafe_to_concat;
        }

        let glyph = ShapedGlyphData{
            id: glyph_info.glyph_id,
            x: (glyph_pos.x_offset as f32) * scale_factor,
            // Convert from font space (Y-up) to layout space (Y-down).
            y: -(glyph_pos.y_offset as f32) * scale_factor,
            advance: (glyph_pos.x_advance as f32) * scale_factor,
        };
        if (cluster.glyphs == 0 && glyph.x == 0.0 && glyph.y == 0.0) {
            // Defer this potential zero-offset, single glyph cluster.
            cluster.inline_glyph = glyph;
        } else {
            if (pending := cluster.inline_glyph) {
                cluster.inline_glyph = null;
                if (glyphs.buf.len == 0) glyphs.alloc = allocator;
                try glyphs.push(pending);
            }
            if (glyphs.buf.len == 0) glyphs.alloc = allocator;
            try glyphs.push(glyph);
        }
        cluster.advance += glyph.advance;
        cluster.glyphs += 1;
        step += 1;
    }

    // Flush the final cluster.
    if (characters_range.start < characters_range.end) {
        try flushPendingCluster(allocator, cluster, characters_range.end, characters, shaped_clusters, glyphs);
    }
}

/// Append the clusters and glyphs of `glyph_buffer`.
pub fn pushGlyphBuffer(
    allocator: std.mem.Allocator,
    shaped_clusters: *ManagedVec<ShapedClusterData>,
    glyphs: *ManagedVec<ShapedGlyphData>,
    glyph_buffer: *const EngineGlyphBuffer,
    font_unit_scale: f32,
    is_rtl: bool,
    characters: []const EngineCharacter,
    characters_range: EngineUsizeRange,
    produce_safe_to_concat_flags: bool,
): PushGlyphBufferResult! {
    // The shaper returns glyphs in visual order, so we need to process them as such while
    // maintaining logical ordering of clusters.
    let shaped_clusters_start: usize = shaped_clusters.items.len;
    let glyphs_start: usize = glyphs.items.len;

    if (!is_rtl) {
        try processShapedClusters(
            allocator,
            shaped_clusters,
            glyphs,
            font_unit_scale,
            glyph_buffer.infos.items,
            glyph_buffer.positions.items,
            false,
            characters,
            characters_range,
            produce_safe_to_concat_flags,
        );
    } else {
        try processShapedClusters(
            allocator,
            shaped_clusters,
            glyphs,
            font_unit_scale,
            glyph_buffer.infos.items,
            glyph_buffer.positions.items,
            true,
            characters,
            characters_range,
            produce_safe_to_concat_flags,
        );
        // Reverse each cluster's glyphs, such that they are in paint order.
        let ci: usize = shaped_clusters_start;
        while (ci < shaped_clusters.items.len) {
            let cl = shaped_clusters.items[ci];
            let glen: usize = cl.glyphLen() as usize;
            if (!cl.hasInlineGlyph() && glen > 1) {
                let start: usize = cl.glyph_offset as usize;
                let left: usize = start;
                let right: usize = start + glen - 1;
                while (left < right && right < glyphs.items.len) {
                    let tmp = glyphs.items[left];
                    glyphs.items[left] = glyphs.items[right];
                    glyphs.items[right] = tmp;
                    left += 1;
                    right -= 1;
                }
            }
            ci += 1;
        }
    }

    return PushGlyphBufferResult{
        shaped_clusters_range: AtomRange.new(shaped_clusters_start as u32, shaped_clusters.items.len as u32),
        glyphs_range: EngineUsizeRange.new(glyphs_start, glyphs.items.len),
    };
}

// ============================================================================
// ShapedText (`shape/shaped_text.rs`)
// ============================================================================

/// The result of shaping.
///
/// After analyzing your text, shape the text writing the result into this [`ShapedText`].
/// This then holds your shaped paragraph of text.
///
/// This shaped text holds spans of the source text's characters that were shaped into
/// [`ShapedClusterData`]s. Note that the boundaries of shaped clusters and graphemes need not
/// coincide; see [`ShapedClusterData`]'s documentation for more information.
///
/// Use [`runSlice`] to get a run's [`ShapedSlice`]. From there, you can interact with slices
/// of shaped text, such as walking atoms (`ShapedSlice.atomsStart`) and graphemes
/// (`ShapedSlice.graphemesStart`).
pub struct ShapedText {
    /// Shaped runs in logical order.
    runs: ManagedVec<ShapedRunData> = ManagedVec<ShapedRunData>.init(std.heap.page_allocator);
    /// Source characters in logical order.
    characters: ManagedVec<EngineCharacter> = ManagedVec<EngineCharacter>.init(std.heap.page_allocator);
    /// Shaped clusters in logical order.
    shaped_clusters: ManagedVec<ShapedClusterData> = ManagedVec<ShapedClusterData>.init(std.heap.page_allocator);
    /// Non-inlined shaped glyphs.
    glyphs: ManagedVec<ShapedGlyphData> = ManagedVec<ShapedGlyphData>.init(std.heap.page_allocator);
    /// Deduplicated font instances referenced by `runs`.
    fonts: ManagedVec<EngineFontInstance> = ManagedVec<EngineFontInstance>.init(std.heap.page_allocator);
    /// Normalized variation coordinates sliced by `runs`.
    normalized_coords: ManagedVec<EngineNormalizedCoord> = ManagedVec<EngineNormalizedCoord>.init(std.heap.page_allocator);
    /// OpenType features sliced by `runs`.
    features: ManagedVec<FontFeature> = ManagedVec<FontFeature>.init(std.heap.page_allocator);
    /// See [`hasSafeToConcatFlags`].
    has_safe_to_concat_flags: bool = false;

    /// Create a reusable [`ShapedText`].
    static fn init(): ShapedText {
        return ShapedText{};
    }

    /// Release all backing memory owned by this [`ShapedText`].
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.runs.deinit();
        _.characters.deinit();
        _.shaped_clusters.deinit();
        _.glyphs.deinit();
        _.fonts.deinit();
        _.normalized_coords.deinit();
        _.features.deinit();
    }

    /// Reserve capacity for at least `additional_chars` more characters.
    ///
    /// This speculatively reserves capacity for `additional_chars` more clusters and glyphs.
    fn reserve(*_, allocator: std.mem.Allocator, additional_chars: usize): void! {
        if (_.characters.buf.len == 0) _.characters.alloc = allocator;
        if (_.shaped_clusters.buf.len == 0) _.shaped_clusters.alloc = allocator;
        if (_.glyphs.buf.len == 0) _.glyphs.alloc = allocator;
        try _.characters.ensureUnusedCapacity(additional_chars);
        try _.shaped_clusters.ensureUnusedCapacity(additional_chars);
        try _.glyphs.ensureUnusedCapacity(additional_chars);
    }

    /// Clear the result while retaining capacity.
    fn clear(*_) {
        _.runs.clearRetainingCapacity();
        _.characters.clearRetainingCapacity();
        _.shaped_clusters.clearRetainingCapacity();
        _.glyphs.clearRetainingCapacity();
        _.fonts.clearRetainingCapacity();
        _.normalized_coords.clearRetainingCapacity();
        _.features.clearRetainingCapacity();
        _.has_safe_to_concat_flags = false;
    }

    /// Whether this text was shaped with production of `ShapedClusterData.isSafeToConcatBefore`
    /// flags.
    fn hasSafeToConcatFlags(): bool {
        return _.has_safe_to_concat_flags;
    }

    /// Get a [`ShapedSlice`] of the run at `run_index`.
    fn runSlice(run_index: u32): ShapedSlice {
        let run = _.runs.items[run_index as usize];
        return ShapedSlice{
            characters: _.characters.items,
            shaped_clusters: _.shaped_clusters.items,
            glyphs: _.glyphs.items,
            clusters: run.shaped_clusters_range,
        };
    }

    /// Get a [`ShapedSlice`] covering an arbitrary cluster range across this shaped text.
    fn sliceRange(clusters_range: AtomRange): ShapedSlice {
        return ShapedSlice{
            characters: _.characters.items,
            shaped_clusters: _.shaped_clusters.items,
            glyphs: _.glyphs.items,
            clusters: clusters_range,
        };
    }

    /// The shaped runs.
    ///
    /// Each run contains glyphs that can be rendered with a single font.
    fn runsSlice(): []const ShapedRunData {
        return _.runs.items;
    }

    /// Set the advance of the inline object whose shaped cluster is at `cluster_index`, which
    /// indexes into [`shapedClustersSlice`].
    ///
    /// An inline object's shaped cluster consists of just its U+FFFC character, so it can be found
    /// by searching on `ShapedClusterData.charsRange`.
    ///
    /// Its advance is initially zero; see `ShapedClusterData.isInlineObject`.
    fn setInlineObjectAdvance(*_, cluster_index: u32, advance: f32): bool {
        if ((cluster_index as usize) >= _.shaped_clusters.items.len) return false;
        if (!_.shaped_clusters.items[cluster_index as usize].isInlineObject()) return false;
        _.shaped_clusters.items[cluster_index as usize].advance = advance;
        return true;
    }

    /// Remap style indices across all characters and shaped clusters.
    fn remapStyles(*_, remap: []const u16) {
        let ci: usize = 0;
        while (ci < _.characters.items.len) {
            let si: usize = _.characters.items[ci].style_index as usize;
            if (si < remap.len) {
                _.characters.items[ci].style_index = remap[si];
            }
            ci += 1;
        }
        let sci: usize = 0;
        while (sci < _.shaped_clusters.items.len) {
            let si: usize = _.shaped_clusters.items[sci].style_index as usize;
            if (si < remap.len) {
                _.shaped_clusters.items[sci].style_index = remap[si];
            }
            sci += 1;
        }
    }

    /// The character data of the text, in logical order.
    ///
    /// `ShapedRunData.characters_range` indexes into this. The nth [`EngineCharacter`] corresponds
    /// exactly to the nth character of the source text (in the Unicode scalar value sense).
    fn charactersSlice(): []const EngineCharacter {
        return _.characters.items;
    }

    /// The shaped clusters.
    ///
    /// `ShapedRunData.shaped_clusters_range` indexes into this.
    fn shapedClustersSlice(): []const ShapedClusterData {
        return _.shaped_clusters.items;
    }

    /// The shaped glyphs.
    ///
    /// `ShapedRunData.glyphs_range` indexes into this.
    fn glyphsSlice(): []const ShapedGlyphData {
        return _.glyphs.items;
    }

    /// The fonts.
    ///
    /// `ShapedRunData.font_index` indexes into this.
    fn fontsSlice(): []const EngineFontInstance {
        return _.fonts.items;
    }

    /// The normalized font coordinates used by runs in this shaped text.
    ///
    /// `ShapedRunData.normalized_coords_range` splits this into per-run slices.
    fn normalizedCoordsSlice(): []const EngineNormalizedCoord {
        return _.normalized_coords.items;
    }

    /// The font features used by runs in this shaped text.
    ///
    /// `ShapedRunData.features_range` splits this into per-run slices.
    fn featuresSlice(): []const FontFeature {
        return _.features.items;
    }

    /// Finds the logical run index containing `char_idx`, or `null` if out of bounds.
    fn findRunForChar(char_idx: u32): u32? {
        let items = _.runs.items;
        if (items.len == 0) return null;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            let mid: usize = lo + (hi - lo) / 2;
            if (items[mid].characters_range.end <= char_idx) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo < items.len && items[lo].characters_range.contains(char_idx)) {
            return lo as u32;
        }
        return null;
    }

    /// Finds the shaped cluster index containing `char_idx`, or `null` if out of bounds.
    fn findClusterForChar(char_idx: u32): u32? {
        let items = _.shaped_clusters.items;
        if (items.len == 0) return null;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            let mid: usize = lo + (hi - lo) / 2;
            if (items[mid].chars_range.start <= char_idx) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo == 0) return null;
        let idx: usize = lo - 1;
        if (items[idx].chars_range.end <= char_idx) return null;
        return idx as u32;
    }

    /// Computes visual display order of all runs in `runs_range` using UAX #9 L2 bidi reordering.
    fn visualRunOrder(
        allocator: std.mem.Allocator,
        runs_range: AtomRange,
        out_visual_indices: *ManagedVec<u32>,
    ): void! {
        if (out_visual_indices.buf.len == 0) out_visual_indices.alloc = allocator;
        out_visual_indices.clearRetainingCapacity();
        if (runs_range.isEmpty()) return;
        let count: usize = runs_range.len() as usize;
        let levels = ManagedVec<u8>.init(allocator);
        defer levels.deinit();
        try levels.reserve(count);
        let i: usize = 0;
        while (i < count) {
            let r_idx: usize = (runs_range.start as usize) + i;
            let lvl: u8 = if (r_idx < _.runs.items.len) _.runs.items[r_idx].bidi_level else 0;
            try levels.push(lvl);
            i += 1;
        }
        let reordered = try reorderVisualRuns(allocator, levels.items);
        defer { unsafe { allocator.free(reordered); } }
        try out_visual_indices.reserve(reordered.len);
        let j: usize = 0;
        while (j < reordered.len) {
            try out_visual_indices.push(runs_range.start + (reordered[j] as u32));
            j += 1;
        }
    }

    /// Appends a shaped run and its characters, clusters, glyphs, normalized coordinates,
    /// and OpenType features into this [`ShapedText`].
    fn pushRun(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        range: EngineTextRange,
        segment: EngineSegment,
        is_item_start: bool,
        options: EngineShapeOptions,
        char_info: []const EngineCharInfo,
        char_style_indices: []const u16,
        font: EngineFontInstance,
        normalized_coords: []const EngineNormalizedCoord,
        font_metrics: EngineFontMetrics,
        glyph_buffer: *const EngineGlyphBuffer,
    ): void! {
        let coords_start: usize = _.normalized_coords.items.len;
        let ci_coord: usize = 0;
        while (ci_coord < normalized_coords.len) {
            if (_.normalized_coords.buf.len == 0) _.normalized_coords.alloc = allocator;
            try _.normalized_coords.push(normalized_coords[ci_coord]);
            ci_coord += 1;
        }
        let normalized_coords_range = EngineUsizeRange.new(coords_start, _.normalized_coords.items.len);

        let features_start: usize = _.features.items.len;
        let fi: usize = 0;
        while (fi < options.features.len) {
            if (_.features.buf.len == 0) _.features.alloc = allocator;
            try _.features.push(options.features[fi]);
            fi += 1;
        }
        let features_range = EngineUsizeRange.new(features_start, _.features.items.len);

        let font_index: usize = _.fonts.items.len;
        let found_font: bool = false;
        let f_scan: usize = 0;
        while (f_scan < _.fonts.items.len) {
            if (_.fonts.items[f_scan].eql(font)) {
                font_index = f_scan;
                found_font = true;
                break;
            }
            f_scan += 1;
        }
        if (!found_font) {
            if (_.fonts.buf.len == 0) _.fonts.alloc = allocator;
            try _.fonts.push(font);
        }

        let upem: f32 = if (font.units_per_em == 0) 1000.0 else (font.units_per_em as f32);
        let scale_factor: f32 = options.font_size / upem;

        // Push all characters in `range.byte_range`.
        let characters_start: usize = _.characters.items.len;
        let byte_pos: usize = range.byte_range.start;
        let char_cursor: usize = range.char_range.start;
        while (byte_pos < range.byte_range.end && byte_pos < text.len && char_cursor < range.char_range.end) {
            let decoded = decodeUtf8Next(text, byte_pos);
            let ch: u32 = decoded.cp;
            let step_len: usize = if (decoded.len == 0) 1 else decoded.len;
            let info: EngineCharInfo = if (char_cursor < char_info.len)
                char_info[char_cursor]
            else
                EngineCharInfo.new(true, false, false, false, false, false);
            let style_idx: u16 = if (char_cursor < char_style_indices.len)
                char_style_indices[char_cursor]
            else
                0;

            let cflags = EngineCharacterFlags.new(
                ch,
                info.isWordBoundary(),
                info.isSoftWrapOpportunity(),
                info.isDefaultIgnorable(),
            )
                .withInlineObject(info.isInlineObject())
                .withBidiResetAtLineEnd(info.isBidiResetAtLineEnd());

            if (_.characters.buf.len == 0) _.characters.alloc = allocator;
            try _.characters.push(EngineCharacter{
                text_byte_start: byte_pos as u32,
                style_index: style_idx,
                whitespace: EngineWhitespace.fromChar(ch),
                flags: cflags,
                grapheme_start: info.isGraphemeStart(),
            });

            byte_pos += step_len;
            char_cursor += 1;
        }

        // Force a grapheme break at the start of an item, as itemization could have split
        // a grapheme into two.
        if (is_item_start &&
            range.char_range.start == segment.range.char_range.start &&
            characters_start < _.characters.items.len) {
            _.characters.items[characters_start].grapheme_start = true;
        }

        let push_res = try pushGlyphBuffer(
            allocator,
            &_.shaped_clusters,
            &_.glyphs,
            glyph_buffer,
            scale_factor,
            segment.isRtl(),
            _.characters.items,
            EngineUsizeRange.new(characters_start, _.characters.items.len),
            _.has_safe_to_concat_flags,
        );

        if (_.runs.buf.len == 0) _.runs.alloc = allocator;
        try _.runs.push(ShapedRunData{
            range: range,
            font_size: options.font_size,
            font_index: font_index,
            characters_range: AtomRange.new(characters_start as u32, _.characters.items.len as u32),
            shaped_clusters_range: push_res.shaped_clusters_range,
            glyphs_range: push_res.glyphs_range,
            normalized_coords_range: normalized_coords_range,
            features_range: features_range,
            bidi_level: segment.bidi_level,
            script_tag: segment.script_tag,
            language_tag: options.language_tag,
            font_metrics: font_metrics,
        });
    }

    /// Incrementally replaces the cluster slice `[replace_cluster_start, replace_cluster_end)`
    /// with `replacement_clusters` and `replacement_glyphs`, preserving unchanged prefix and
    /// suffix clusters and rebasing glyph offsets cleanly.
    fn replaceClusterRangeIncremental(
        *_,
        allocator: std.mem.Allocator,
        replace_cluster_start: u32,
        replace_cluster_end: u32,
        replacement_clusters: []const ShapedClusterData,
        replacement_glyphs: []const ShapedGlyphData,
    ): void! {
        let old_clusters_len: usize = _.shaped_clusters.items.len;
        let start_u: usize = if ((replace_cluster_start as usize) <= old_clusters_len)
            (replace_cluster_start as usize)
        else
            old_clusters_len;
        let end_u: usize = if ((replace_cluster_end as usize) <= old_clusters_len)
            (replace_cluster_end as usize)
        else
            old_clusters_len;
        if (end_u < start_u) return;

        let new_glyphs_base: u32 = _.glyphs.items.len as u32;
        let gi: usize = 0;
        while (gi < replacement_glyphs.len) {
            if (_.glyphs.buf.len == 0) _.glyphs.alloc = allocator;
            try _.glyphs.push(replacement_glyphs[gi]);
            gi += 1;
        }

        let rebuilt = ManagedVec<ShapedClusterData>.init(allocator);
        let new_total: usize = start_u + replacement_clusters.len + (old_clusters_len - end_u);
        try rebuilt.reserve(new_total);

        let pi: usize = 0;
        while (pi < start_u) {
            try rebuilt.push(_.shaped_clusters.items[pi]);
            pi += 1;
        }
        let ri: usize = 0;
        while (ri < replacement_clusters.len) {
            let cl = replacement_clusters[ri];
            if (!cl.hasInlineGlyph()) {
                cl.glyph_offset += new_glyphs_base;
            }
            try rebuilt.push(cl);
            ri += 1;
        }
        let si: usize = end_u;
        while (si < old_clusters_len) {
            try rebuilt.push(_.shaped_clusters.items[si]);
            si += 1;
        }

        _.shaped_clusters.deinit();
        _.shaped_clusters = rebuilt;
    }
}

// ============================================================================
// Reshaping Storage, Edits, Plan & EngineReshaper (`shape/reshape.rs`)
// ============================================================================

/// A mark created by [`ReshapedText.mark`] that [`ReshapedText`] can be
/// truncated (`ReshapedText.truncate`) back to.
///
/// A default-initialized `ReshapedTextMark` is the empty start of a [`ReshapedText`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReshapedTextMark {
    runs_len: u32 = 0;
    shaped_clusters_len: u32 = 0;
    glyphs_len: u32 = 0;
}

/// One run of reshaped text, belonging to a [`ReshapedText`].
@[Copy, Clone, PartialEq, Debug]
pub struct ReshapedRun {
    /// The reshaped run metadata and ranges.
    run: ShapedRunData = ShapedRunData{};
    /// The source run index into `ShapedText.runs`.
    source_run: u32 = 0;

    /// The reshaped run.
    ///
    /// Its `shaped_clusters_range` and `glyphs_range` index into [`ReshapedText`]; use
    /// [`ReshapedText.runSlice`] to access them. Its other indices index the source [`ShapedText`].
    fn shapedRun(): ShapedRunData {
        return _.run;
    }

    /// The source run this run was reshaped from, as an index into `ShapedText.runs`.
    fn sourceRun(): u32 {
        return _.source_run;
    }
}

/// Storage for reshaped runs.
///
/// See [`EngineReshaper.pushLine`].
///
/// If you're implementing a line breaker that revises lines already pushed to this storage, you can
/// use [`mark`] and [`truncate`] to trim.
pub struct ReshapedText {
    /// Reshaped runs appended in line order.
    runs: ManagedVec<ReshapedRun> = ManagedVec<ReshapedRun>.init(std.heap.page_allocator);
    /// Shaped clusters belonging to `runs`.
    shaped_clusters: ManagedVec<ShapedClusterData> = ManagedVec<ShapedClusterData>.init(std.heap.page_allocator);
    /// Non-inlined glyphs belonging to `runs`.
    glyphs: ManagedVec<ShapedGlyphData> = ManagedVec<ShapedGlyphData>.init(std.heap.page_allocator);

    /// Create an empty [`ReshapedText`].
    static fn init(): ReshapedText {
        return ReshapedText{};
    }

    /// Release all backing memory.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.runs.deinit();
        _.shaped_clusters.deinit();
        _.glyphs.deinit();
    }

    /// Drop all reshaped runs while retaining capacity.
    fn clear(*_) {
        _.runs.clearRetainingCapacity();
        _.shaped_clusters.clearRetainingCapacity();
        _.glyphs.clearRetainingCapacity();
    }

    /// Mark the current state, which you can truncate back to using [`truncate`].
    fn mark(): ReshapedTextMark {
        return ReshapedTextMark{
            runs_len: _.runs.items.len as u32,
            shaped_clusters_len: _.shaped_clusters.items.len as u32,
            glyphs_len: _.glyphs.items.len as u32,
        };
    }

    /// Truncate back to a mark created by [`mark`].
    ///
    /// This drops everything reshaped since the mark was taken. [`ReshapedLine`]s and marks created
    /// after it must not be used anymore.
    fn truncate(*_, saved: ReshapedTextMark) {
        if ((saved.runs_len as usize) <= _.runs.items.len) {
            _.runs.truncate(saved.runs_len as usize);
        }
        if ((saved.shaped_clusters_len as usize) <= _.shaped_clusters.items.len) {
            _.shaped_clusters.truncate(saved.shaped_clusters_len as usize);
        }
        if ((saved.glyphs_len as usize) <= _.glyphs.items.len) {
            _.glyphs.truncate(saved.glyphs_len as usize);
        }
    }

    /// Get the reshaped run at the given index.
    fn runAt(reshaped_run_idx: u32): ReshapedRun {
        return _.runs.items[reshaped_run_idx as usize];
    }

    /// Get a [`ShapedSlice`] of the reshaped run at the given index.
    ///
    /// `source` must be the [`ShapedText`] the run was reshaped from.
    fn runSlice(source: *const ShapedText, reshaped_run_idx: u32): ShapedSlice {
        let run = _.runs.items[reshaped_run_idx as usize].run;
        return ShapedSlice{
            characters: source.characters.items,
            shaped_clusters: _.shaped_clusters.items,
            glyphs: _.glyphs.items,
            clusters: run.shaped_clusters_range,
        };
    }

    /// Append copies of `other`'s runs, returning the index of the first.
    fn extendFrom(*_, allocator: std.mem.Allocator, other: *const ReshapedText): u32! {
        let first_run: u32 = _.runs.items.len as u32;
        let clusters_start: u32 = _.shaped_clusters.items.len as u32;
        let glyphs_start: usize = _.glyphs.items.len;

        let ri: usize = 0;
        while (ri < other.runs.items.len) {
            let rr = other.runs.items[ri];
            rr.run.shaped_clusters_range.start += clusters_start;
            rr.run.shaped_clusters_range.end += clusters_start;
            rr.run.glyphs_range.start += glyphs_start;
            rr.run.glyphs_range.end += glyphs_start;
            if (_.runs.buf.len == 0) _.runs.alloc = allocator;
            try _.runs.push(rr);
            ri += 1;
        }
        let ci: usize = 0;
        while (ci < other.shaped_clusters.items.len) {
            let cl = other.shaped_clusters.items[ci];
            if (!cl.hasInlineGlyph()) {
                cl.glyph_offset += glyphs_start as u32;
            }
            if (_.shaped_clusters.buf.len == 0) _.shaped_clusters.alloc = allocator;
            try _.shaped_clusters.push(cl);
            ci += 1;
        }
        let gi: usize = 0;
        while (gi < other.glyphs.items.len) {
            if (_.glyphs.buf.len == 0) _.glyphs.alloc = allocator;
            try _.glyphs.push(other.glyphs.items[gi]);
            gi += 1;
        }
        return first_run;
    }
}

/// An edit made to one edge of a line.
///
/// This replaces the characters at that edge by other text.
///
/// - In Dutch, "skiën" written with hyphenation can become "ski-en". The first line ends with
///   `ReshapeEdit.new(0, "-")`, and the second line starts with `ReshapeEdit.new(1, "e")`.
/// - In Norwegian, "bussjåfør" can become "buss-sjåfør". The first line ends with
///   `ReshapeEdit.new(0, "-")`, and the second line starts with `ReshapeEdit.new(0, "s")`.
///
/// Note that inserted text is shaped with the font of the [`ShapedRunData`] at that edge, without
/// font fallback. The glyphs of the inserted text belong to the logically first replaced character,
/// or, if no characters are replaced, to the character at the line's edge.
@[Copy, Clone, Debug]
pub struct ReshapeEdit {
    /// The number of source characters dropped and replaced by [`inserted`].
    ///
    /// This number can be zero if no source text is dropped or substituted, so in particular this
    /// is also zero if characters were only inserted.
    replaced_chars: u32 = 0;

    /// The inserted text.
    ///
    /// Inserted text takes the character index of the logically-first replaced character. If there
    /// are no replaced characters, it attaches to the character at the edge. For a line spanning
    /// character indices `[p, q)` this is `p` for the start, and `q - max(replaced_chars, 1)` for
    /// the end.
    inserted: []const u8 = &.{};

    /// Replace the `replaced_chars` source characters at the line's edge by `inserted`.
    ///
    /// The replaced characters must lie in the [`ShapedRunData`] at that edge of the line.
    ///
    /// For an edit at the line's logical start, the replaced characters are the line's first
    /// characters. For an edit at a line's logical end, these are the line's last characters.
    /// `replaced_chars` may be zero, in which case `inserted` is only inserted. With an empty
    /// `inserted`, the characters are only dropped.
    static fn new(replaced_chars: u32, inserted: []const u8): ReshapeEdit {
        return ReshapeEdit{
            replaced_chars: replaced_chars,
            inserted: inserted,
        };
    }

    /// The number of characters replaced by this [`ReshapeEdit`].
    fn replacedChars(): u32 {
        return _.replaced_chars;
    }

    /// The characters inserted by this [`ReshapeEdit`].
    fn insertedText(): []const u8 {
        return _.inserted;
    }

    /// Returns `true` if this edit replaces 0 characters and inserts empty text.
    fn isEmpty(): bool {
        return _.replaced_chars == 0 && _.inserted.len == 0;
    }

    /// Returns `true` if two edits have identical replaced count and inserted bytes.
    fn eql(other: ReshapeEdit): bool {
        if (_.replaced_chars != other.replaced_chars) return false;
        return std.mem.eql(u8, _.inserted, other.inserted);
    }
}

/// How to determine the boundary at which to splice a reshaped line edge to the line's source
/// glyphs.
///
/// Reshaping a line edge reshapes a fragment of the original line. The glyphs beyond the reshaped
/// fragment are the glyphs from the original [`ShapedText`] (or the reshaped glyphs from the other
/// end of the line). This splice mode trades speed for exactness in where that boundary may be.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ReshapeSpliceMode {
    /// Splice at the nearest cluster that is marked `ShapedClusterData.isSafeToBreakBefore`.
    Fast,

    /// Splice at the nearest cluster that is marked `ShapedClusterData.isSafeToConcatBefore` in
    /// both the source and the reshaped fragment.
    Exact,

    /// Returns `true` if `cluster` is a valid splice boundary under this mode.
    fn isSafeToSpliceBefore(cluster: ShapedClusterData): bool {
        if (!cluster.isGraphemeStart()) {
            // We do not add new shaped run boundaries inside graphemes. The reason is that users
            // may want to assume grapheme and shaped run boundaries line up, for simplicity.
            return false;
        }
        return switch (_) {
            .Fast => cluster.isSafeToBreakBefore(),
            .Exact => cluster.isSafeToConcatBefore(),
        };
    }
}

/// The source characters a reshaped fragment of a line covers.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReshapeFragment {
    /// The source run the characters are in, as an index into `ShapedText.runs`.
    run: u32 = 0;
    /// Inclusive start character index covered, including those replaced by a [`ReshapeEdit`].
    chars_start: u32 = 0;
    /// Exclusive end character index covered, including those replaced by a [`ReshapeEdit`].
    chars_end: u32 = 0;

    /// Returns the character range covered by this fragment.
    fn charsRange(): AtomRange {
        return AtomRange.new(_.chars_start, _.chars_end);
    }

    /// Returns `true` if two fragments cover the same character span.
    fn sameChars(other: ReshapeFragment): bool {
        return _.chars_start == other.chars_start && _.chars_end == other.chars_end;
    }
}

/// The start of a line, measured by [`EngineReshaper.measureStart`].
@[Copy, Clone, Debug]
pub struct ReshapeLineStart {
    line_start_char: u32 = 0;
    start_edit: ReshapeEdit? = null;
    /// The reshaped fragment starting the line, if the start needed reshaping.
    start_fragment: ReshapeFragment? = null;
    /// The start of the range of shaped clusters this reshaped line takes from the paragraph-wide
    /// shaped text.
    source_clusters_start: u32 = 0;
    /// The change in advance between the reshaped line's start and the original glyphs.
    ///
    /// Source clusters' advances are counted on the line that contains its first character.
    advance_delta: f32 = 0.0;

    /// How much reshaping the line's start changed the advance.
    fn advanceDelta(): f32 {
        return _.advance_delta;
    }
}

/// Result returned by [`EngineReshaper.measureStart`].
@[Copy, Clone, Debug]
pub struct MeasureStartResult {
    /// Measured line start state.
    line_start: ReshapeLineStart = ReshapeLineStart{};
    /// Reshaped clusters starting the line, or `null` if no reshaping was needed.
    slice: ShapedSlice? = null;
}

/// The end of a line, measured by [`EngineReshaper.measureEnd`].
@[Copy, Clone, Debug]
pub struct ReshapeLineEnd {
    line_end_char: u32 = 0;
    end_edit: ReshapeEdit? = null;
    /// The reshaped fragment ending the line, if the end needed reshaping.
    end_fragment: ReshapeFragment? = null;
    /// The end of the range of shaped clusters this reshaped line takes from the paragraph-wide
    /// shaped text.
    source_clusters_end: u32 = 0;
    /// The change in advance between the reshaped line's end and the original glyphs.
    ///
    /// Source clusters' advances are counted on the line that contains its first character.
    advance_delta: f32 = 0.0;

    /// How much reshaping the line's end changed the advance.
    fn advanceDelta(): f32 {
        return _.advance_delta;
    }
}

/// A line from a [`ReshapeLineStart`] to a [`ReshapeLineEnd`].
///
/// The line's reshaped runs are not stored until you hand this to [`EngineReshaper.pushLine`].
@[Copy, Clone, Debug]
pub struct ReshapePendingLine {
    /// Line start measurement.
    start: ReshapeLineStart = ReshapeLineStart{};
    /// Line end measurement.
    end: ReshapeLineEnd = ReshapeLineEnd{};

    /// How much reshaping the line changed the advance.
    ///
    /// This is the line's advance minus its source advance.
    fn advanceDelta(): f32 {
        return _.start.advance_delta + _.end.advance_delta;
    }
}

/// A reshaped line stored in a [`ReshapedText`].
///
/// In logical order, the line consists of [`startRun`], shaped clusters taken from the
/// source [`ShapedText`] in [`sourceShapedClustersRange`], and [`endRun`].
///
/// Note that this is not necessarily the visual order. A reshaped run belongs to one source run
/// (`ReshapedRun.sourceRun`) and has that run's bidi level.
@[Copy, Clone, PartialEq, Debug]
pub struct ReshapedLine {
    /// The index into `ReshapedText.runs` that starts this line, if the start needed reshaping.
    reshaped_start_run: u32? = null;
    /// Start of the range of shaped clusters this reshaped line takes from the source shaped text.
    source_clusters_start: u32 = 0;
    /// End of the range of shaped clusters this reshaped line takes from the source shaped text.
    source_clusters_end: u32 = 0;
    /// The index into `ReshapedText.runs` that ends this line, if the end needed reshaping.
    reshaped_end_run: u32? = null;
    /// The change in advance between the reshaped line and the original glyphs.
    ///
    /// Source clusters' advances are counted on the line that contains its first character.
    advance_delta: f32 = 0.0;

    /// The reshaped run the line starts with, as an index into `ReshapedText.runAt`.
    ///
    /// `null` if the line's start was not reshaped.
    fn startRun(): u32? {
        return _.reshaped_start_run;
    }

    /// The shaped clusters this line keeps from the source [`ShapedText`], as a range into
    /// `ShapedText.shapedClustersSlice`.
    fn sourceShapedClustersRange(): AtomRange {
        return AtomRange.new(_.source_clusters_start, _.source_clusters_end);
    }

    /// The reshaped run ending this line, as an index into `ReshapedText.runAt`.
    ///
    /// `null` if the line ends with source clusters or with [`startRun`].
    fn endRun(): u32? {
        return _.reshaped_end_run;
    }

    /// How much reshaping the line changed the advance.
    ///
    /// This is the line's advance minus its source advance.
    fn advanceDelta(): f32 {
        return _.advance_delta;
    }
}

/// Incremental reshape plan computed for an edit or sub-range within a [`ShapedText`].
///
/// Identifies the minimal dirty atom/cluster range expanded out to safe context splice
/// boundaries, while keeping untouched prefix and suffix clusters for zero-copy reuse.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReshapePlan {
    /// First affected run index in `ShapedText.runs`.
    affected_run_start: u32 = 0;
    /// Exclusive end affected run index in `ShapedText.runs`.
    affected_run_end: u32 = 0;
    /// Unchanged source prefix cluster range `[0, prefix_clusters_end)` reused verbatim.
    prefix_clusters_end: u32 = 0;
    /// Unchanged source suffix cluster range `[suffix_clusters_start, total)` reused verbatim.
    suffix_clusters_start: u32 = 0;
    /// Dirty source character range `[dirty_chars_start, dirty_chars_end)` that must be reshaped.
    dirty_chars_start: u32 = 0;
    /// Exclusive end of dirty source character range.
    dirty_chars_end: u32 = 0;
    /// Splice safety mode used to compute boundaries.
    splice_mode: ReshapeSpliceMode = .Fast;
    /// Whether any reshaping is required at all.
    requires_reshape: bool = false;

    /// Returns the dirty character range that needs reshaping.
    fn dirtyCharsRange(): AtomRange {
        return AtomRange.new(_.dirty_chars_start, _.dirty_chars_end);
    }

    /// Returns the dirty cluster range `[prefix_clusters_end, suffix_clusters_start)`.
    fn dirtyClustersRange(): AtomRange {
        return AtomRange.new(_.prefix_clusters_end, _.suffix_clusters_start);
    }

    /// Returns the number of source prefix clusters reused without reshaping.
    fn reusedPrefixCount(): u32 {
        return _.prefix_clusters_end;
    }

    /// Returns the number of source suffix clusters reused without reshaping.
    fn reusedSuffixCount(total_source_clusters: u32): u32 {
        if (_.suffix_clusters_start >= total_source_clusters) return 0;
        return total_source_clusters - _.suffix_clusters_start;
    }
}

/// Stored edit signature in a [`ReshapeCachedFragment`] slot.
pub struct CachedEditSignature {
    /// Replaced character count, or `null` if no edit was applied at this edge.
    replaced_chars: u32? = null;
    /// Owned copy of the inserted UTF-8 text.
    inserted: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator);

    /// Releases owned inserted text memory.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.inserted.deinit();
    }

    /// Updates this signature to match `edit`.
    fn setFromEdit(*_, allocator: std.mem.Allocator, edit: ReshapeEdit?): void! {
        _.inserted.clearRetainingCapacity();
        if (e := edit) {
            _.replaced_chars = e.replaced_chars;
            if (e.inserted.len > 0) {
                if (_.inserted.buf.len == 0) _.inserted.alloc = allocator;
                try _.inserted.appendSlice(e.inserted);
            }
        } else {
            _.replaced_chars = null;
        }
    }

    /// Returns `true` if this stored signature equals `edit`.
    fn matchesEdit(edit: ReshapeEdit?): bool {
        if (e := edit) {
            if (rc := _.replaced_chars) {
                if (rc != e.replaced_chars) return false;
            } else {
                return false;
            }
            return std.mem.eql(u8, _.inserted.items, e.inserted);
        }
        return _.replaced_chars == null && _.inserted.items.len == 0;
    }
}

/// One slot in [`ReshapeFragmentCache`].
pub struct ReshapeCachedFragment {
    /// Whether this slot currently holds a valid cached fragment.
    valid: bool = false;
    /// Inclusive start char of the cached fragment.
    chars_start: u32 = 0;
    /// Exclusive end char of the cached fragment.
    chars_end: u32 = 0;
    /// Start and end edit signatures the fragment was shaped with.
    edits: [2]CachedEditSignature = [CachedEditSignature{}, CachedEditSignature{}];
    /// The reshaped fragment, stored as a single run.
    fragment: ReshapedText = ReshapedText{},

    /// Releases memory owned by this cache slot.
    fn deinit(*_, allocator: std.mem.Allocator) {
        _.edits[0].deinit(allocator);
        _.edits[1].deinit(allocator);
        _.fragment.deinit(allocator);
    }
}

/// 4-slot 2-pair LRU cache for recently reshaped line start and end fragments.
///
/// Slots 0 and 1 hold fragments starting lines, slots 2 and 3 fragments ending lines, including
/// whole lines.
///
/// Eviction of these pairs' cache entries is done separately to have a relatively good chance
/// of a cache hit under common patterns of line breakers.
pub struct ReshapeFragmentCache {
    /// Slot pair index for line-start fragments.
    const STARTS: usize = 0;
    /// Slot pair index for line-end and whole-line fragments.
    const ENDS: usize = 1;

    /// Four cache slots: `[0, 1]` for starts, `[2, 3]` for ends.
    slots: [4]ReshapeCachedFragment = [
        ReshapeCachedFragment{},
        ReshapeCachedFragment{},
        ReshapeCachedFragment{},
        ReshapeCachedFragment{},
    ];
    /// For each of the two pairs, which of its two slots was used last (`0` or `1`).
    recent: [2]usize = [0, 0];

    /// Releases all backing memory across all 4 slots.
    fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < 4) {
            _.slots[i].deinit(allocator);
            i += 1;
        }
    }

    /// Marks all cache slots invalid while retaining allocated buffers.
    fn clear(*_) {
        let i: usize = 0;
        while (i < 4) {
            _.slots[i].valid = false;
            i += 1;
        }
    }

    /// Returns the slot holding the fragment shaped from `[chars_start, chars_end)` with
    /// `(start_edit, end_edit)`, if any.
    fn find(
        chars_start: u32,
        chars_end: u32,
        start_edit: ReshapeEdit?,
        end_edit: ReshapeEdit?,
    ): usize? {
        let i: usize = 0;
        while (i < 4) {
            let slot = _.slots[i];
            if (slot.valid &&
                slot.chars_start == chars_start &&
                slot.chars_end == chars_end &&
                slot.edits[0].matchesEdit(start_edit) &&
                slot.edits[1].matchesEdit(end_edit)) {
                return i;
            }
            i += 1;
        }
        return null;
    }
}

/// Result pair returned by internal fragment shaping.
@[Copy, Clone, PartialEq, Debug]
struct ShapedSlotResult {
    slot: usize = 0;
    advance: f32 = 0.0;
}

/// Binary-search partition point over `clusters`: first index where
/// `cluster.chars_range.start >= target_char` (i.e. predicate `start < target_char`).
fn partitionClustersStartLt(clusters: []const ShapedClusterData, target_char: u32): usize {
    let lo: usize = 0;
    let hi: usize = clusters.len;
    while (lo < hi) {
        let mid: usize = lo + (hi - lo) / 2;
        if (clusters[mid].chars_range.start < target_char) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Binary-search partition point over `clusters`: first index where
/// `cluster.chars_range.start > target_char` (i.e. predicate `start <= target_char`).
fn partitionClustersStartLe(clusters: []const ShapedClusterData, target_char: u32): usize {
    let lo: usize = 0;
    let hi: usize = clusters.len;
    while (lo < hi) {
        let mid: usize = lo + (hi - lo) / 2;
        if (clusters[mid].chars_range.start <= target_char) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Binary-search partition point over `runs`: first index where `run.characters_range.end > target_char`.
fn partitionRunsEndLe(runs: []const ShapedRunData, target_char: u32): usize {
    let lo: usize = 0;
    let hi: usize = runs.len;
    while (lo < hi) {
        let mid: usize = lo + (hi - lo) / 2;
        if (runs[mid].characters_range.end <= target_char) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Binary-search partition point over `runs`: first index where `run.characters_range.end >= target_char`.
fn partitionRunsEndLt(runs: []const ShapedRunData, target_char: u32): usize {
    let lo: usize = 0;
    let hi: usize = runs.len;
    while (lo < hi) {
        let mid: usize = lo + (hi - lo) / 2;
        if (runs[mid].characters_range.end < target_char) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Reshapes lines and incremental edit ranges of a [`ShapedText`].
///
/// Breaking shaped text into lines can require its glyphs to change. For example, a font may shape
/// the Latin character sequence "ffi" into a ligature, and breaking somewhere in that ligature
/// breaks it up. Furthermore, you may want to insert hyphens or perform replacements near the edge:
/// e.g., the Dutch word "skiën" once broken could be written as "ski-en" (see [`ReshapeEdit`]).
///
/// You can use this as follows:
///
/// 1. Measure the effect of breaking at candidate line edges using [`measureStart`] and
///    [`measureEnd`].
/// 2. Create a line from a start and end using [`line`].
/// 3. Optionally upgrade to exact splicing with [`makeExact`].
/// 4. Store the line using [`pushLine`].
///
/// Line edges can be at any character boundary, including inside a grapheme. [`EngineReshaper`]
/// itself does not introduce new boundaries inside graphemes.
///
/// The text passed to [`EngineReshaper`]'s methods must be the text [`ShapedText`] was shaped from,
/// and [`clear`] must be called when reusing the [`EngineReshaper`] on a different [`ShapedText`]
/// (including the same [`ShapedText`] if it was shaped again).
pub struct EngineReshaper {
    /// Bounded LRU cache for reusing shaped fragment results across calls.
    shape_cache: EngineShapeCache = EngineShapeCache.init(16);
    /// Reusable shaping buffer.
    buffer: EngineGlyphBuffer = EngineGlyphBuffer{},
    /// Scratch buffer for run features.
    features: ManagedVec<FontFeature> = ManagedVec<FontFeature>.init(std.heap.page_allocator);
    /// 4-slot 2-pair fragment cache for line starts and ends.
    cache: ReshapeFragmentCache = ReshapeFragmentCache{},

    /// Creates a new `EngineReshaper` with default cache capacity (16 entries).
    static fn init(): EngineReshaper {
        return EngineReshaper{
            shape_cache: EngineShapeCache.init(16),
            buffer: EngineGlyphBuffer.init(),
            features: ManagedVec<FontFeature>.init(std.heap.page_allocator),
            cache: ReshapeFragmentCache{},
        };
    }

    /// Releases all backing memory owned by this reshaper.
    fn deinit(*_, allocator: std.mem.Allocator) {
        _.shape_cache.deinit(allocator);
        _.buffer.deinit(allocator);
        _.features.deinit();
        _.cache.deinit(allocator);
    }

    /// Clear the reshaper's cache.
    ///
    /// You must call this after having reshaped parts of a [`ShapedText`] before starting work on a
    /// new [`ShapedText`] (including the same [`ShapedText`] if it was shaped again).
    fn clear(*_) {
        _.cache.clear();
    }

    /// Computes an incremental [`ReshapePlan`] for an edit affecting character range
    /// `[edit_char_start, edit_char_end)` in `shaped`.
    ///
    /// Expands outward to the nearest safe atom/cluster boundaries under `splice_mode` so that
    /// unchanged prefix and suffix clusters can be reused zero-copy while only the minimal dirty
    /// range is reshaped.
    fn planEditReshape(
        shaped: *const ShapedText,
        edit_char_start: u32,
        edit_char_end: u32,
        splice_mode: ReshapeSpliceMode,
    ): ReshapePlan {
        let total_clusters: usize = shaped.shaped_clusters.items.len;
        let total_runs: usize = shaped.runs.items.len;
        if (total_clusters == 0 || total_runs == 0) {
            return ReshapePlan{
                splice_mode: splice_mode,
                requires_reshape: false,
            };
        }

        let clamped_start: u32 = edit_char_start;
        let clamped_end: u32 = if (edit_char_end < edit_char_start) edit_char_start else edit_char_end;

        let run_start: usize = partitionRunsEndLe(shaped.runs.items, clamped_start);
        if (run_start >= total_runs) {
            run_start = total_runs - 1;
        }
        let run_end_incl: usize = if (clamped_end == 0)
            0
        else
            partitionRunsEndLt(shaped.runs.items, clamped_end);
        if (run_end_incl >= total_runs) {
            run_end_incl = total_runs - 1;
        }

        let first_run = shaped.runs.items[run_start];
        let last_run = shaped.runs.items[run_end_incl];
        let first_run_start_cl: usize = first_run.shaped_clusters_range.start as usize;
        let last_run_end_cl: usize = last_run.shaped_clusters_range.end as usize;

        // Locate initial cluster bounds covering [clamped_start, clamped_end).
        let left_cl: usize = partitionClustersStartLt(shaped.shaped_clusters.items, clamped_start);
        if (left_cl > first_run_start_cl && left_cl <= total_clusters) {
            if (left_cl == total_clusters || shaped.shaped_clusters.items[left_cl].chars_range.start > clamped_start) {
                left_cl -= 1;
            }
        }
        if (left_cl < first_run_start_cl) {
            left_cl = first_run_start_cl;
        }

        // Expand left until a safe splice boundary (or run start).
        while (left_cl > first_run_start_cl &&
            !splice_mode.isSafeToSpliceBefore(shaped.shaped_clusters.items[left_cl])) {
            left_cl -= 1;
        }

        let right_cl: usize = partitionClustersStartLe(shaped.shaped_clusters.items, clamped_end);
        if (right_cl < left_cl) {
            right_cl = left_cl;
        }
        if (right_cl > last_run_end_cl) {
            right_cl = last_run_end_cl;
        }

        // Expand right until a safe splice boundary (or run end).
        while (right_cl < last_run_end_cl &&
            !splice_mode.isSafeToSpliceBefore(shaped.shaped_clusters.items[right_cl])) {
            right_cl += 1;
        }

        let dirty_start_char: u32 = if (left_cl < total_clusters)
            shaped.shaped_clusters.items[left_cl].chars_range.start
        else
            shaped.characters.items.len as u32;
        let dirty_end_char: u32 = if (right_cl < total_clusters)
            shaped.shaped_clusters.items[right_cl].chars_range.start
        else
            shaped.characters.items.len as u32;

        return ReshapePlan{
            affected_run_start: run_start as u32,
            affected_run_end: (run_end_incl + 1) as u32,
            prefix_clusters_end: left_cl as u32,
            suffix_clusters_start: right_cl as u32,
            dirty_chars_start: dirty_start_char,
            dirty_chars_end: dirty_end_char,
            splice_mode: splice_mode,
            requires_reshape: left_cl < right_cl || edit_char_start != edit_char_end,
        };
    }

    /// Measure the effect of starting a line at character index `line_start_char` with the given
    /// `edit`.
    ///
    /// This also returns the reshaped clusters starting the line, or `null` if the line's start
    /// needed no reshaping. Note this slice's shaped cluster indices index only into this slice
    /// itself (and in particular, they don't index into `shaped`).
    fn measureStart(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        line_start_char: u32,
        edit: ReshapeEdit?,
    ): MeasureStartResult! {
        let maybe_start = try _.reshapeLineStart(
            allocator,
            text,
            shaped,
            line_start_char,
            edit,
            .Fast,
            null,
        );
        let start = maybe_start ?? ReshapeLineStart{ line_start_char: line_start_char };
        let slice_out: ShapedSlice? = null;
        if (frag := start.start_fragment) {
            if (slot := _.cache.find(frag.chars_start, frag.chars_end, edit, null)) {
                slice_out = _.cache.slots[slot].fragment.runSlice(shaped, 0);
            }
        }
        return MeasureStartResult{
            line_start: start,
            slice: slice_out,
        };
    }

    /// Measure the effect of ending a line at character index `line_end_char` with the given
    /// `edit`.
    fn measureEnd(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        line_end_char: u32,
        edit: ReshapeEdit?,
    ): ReshapeLineEnd! {
        let maybe_end = try _.reshapeLineEnd(
            allocator,
            text,
            shaped,
            line_end_char,
            edit,
            .Fast,
            null,
        );
        return maybe_end ?? ReshapeLineEnd{ line_end_char: line_end_char };
    }

    /// Create the line from `start` to `end`.
    ///
    /// Store the resulting line using [`pushLine`].
    ///
    /// `end` must not be before `start`. If the line is so short that its reshaped start and end
    /// overlap, the whole line is reshaped as one piece. An empty line drops the edits, as it has
    /// no characters for inserted text to attach to.
    ///
    /// The line is not necessarily exact; see [`makeExact`].
    fn line(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        start: ReshapeLineStart,
        end: ReshapeLineEnd,
    ): ReshapePendingLine! {
        if (end.line_end_char == start.line_start_char) {
            let source_clusters: u32 = partitionClustersStartLt(
                shaped.shaped_clusters.items,
                end.line_end_char,
            ) as u32;
            return ReshapePendingLine{
                start: ReshapeLineStart{
                    line_start_char: start.line_start_char,
                    start_edit: start.start_edit,
                    start_fragment: null,
                    source_clusters_start: source_clusters,
                    advance_delta: 0.0,
                },
                end: ReshapeLineEnd{
                    line_end_char: end.line_end_char,
                    end_edit: end.end_edit,
                    end_fragment: null,
                    source_clusters_end: source_clusters,
                    advance_delta: 0.0,
                },
            };
        }
        if (end.source_clusters_end < start.source_clusters_start) {
            // The reshaped start and end would overlap, so reshape the whole line as one piece.
            return try _.reshapeWholeLine(allocator, text, shaped, start, end);
        }
        return ReshapePendingLine{
            start: start,
            end: end,
        };
    }

    /// Make `pending` identical to reshaping the whole line.
    ///
    /// This splices the line's reshaped fragments to the source glyphs at the nearest cluster that
    /// is marked `ShapedClusterData.isSafeToConcatBefore` in both the source and the reshaped
    /// fragment, extending the fragments until such a splice point is found, or reshaping the whole
    /// line if they would overlap.
    fn makeExact(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        pending: ReshapePendingLine,
    ): ReshapePendingLine! {
        let out_line = ReshapePendingLine {
            start: pending.start,
            end: pending.end,
        };
        let start = pending.start;
        let end = pending.end;
        if (end.end_fragment == null && start.source_clusters_start == end.source_clusters_end) {
            // The line is empty, or reshaped as one piece.
            return out_line;
        }

        if (end.end_fragment != null) {
            let exact_end = try _.reshapeLineEnd(
                allocator,
                text,
                shaped,
                end.line_end_char,
                end.end_edit,
                .Exact,
                start,
            );
            if (e := exact_end) {
                out_line.end = e;
            } else {
                // The reshaped start and end would overlap, so reshape the whole line as one piece.
                return try _.reshapeWholeLine(allocator, text, shaped, start, end);
            }
        }
        if (start.start_fragment != null) {
            let exact_start = try _.reshapeLineStart(
                allocator,
                text,
                shaped,
                start.line_start_char,
                start.start_edit,
                .Exact,
                out_line.end,
            );
            if (s := exact_start) {
                out_line.start = s;
            } else {
                // The reshaped start and end would overlap, so reshape the whole line as one piece.
                return try _.reshapeWholeLine(allocator, text, shaped, start, end);
            }
        }
        return out_line;
    }

    /// Store `pending` in `reshaped`.
    ///
    /// Note that [`EngineReshaper`] caches the fragments it reshaped most recently (separately for
    /// the starts and ends), and copies `pending`'s fragments from there if they're still in the
    /// cache. Otherwise, the line is reshaped again.
    fn pushLine(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        pending: ReshapePendingLine,
        reshaped: *ReshapedText,
    ): ReshapedLine! {
        let start_run_idx: u32? = null;
        if (frag := pending.start.start_fragment) {
            start_run_idx = try _.pushFragment(allocator, text, shaped, pending, frag, reshaped);
        }
        let end_run_idx: u32? = null;
        if (frag := pending.end.end_fragment) {
            end_run_idx = try _.pushFragment(allocator, text, shaped, pending, frag, reshaped);
        }
        return ReshapedLine{
            reshaped_start_run: start_run_idx,
            source_clusters_start: pending.start.source_clusters_start,
            source_clusters_end: pending.end.source_clusters_end,
            reshaped_end_run: end_run_idx,
            advance_delta: pending.advanceDelta(),
        };
    }

    /// Reshape the start of a line at `line_start_char` with the given `edit`.
    ///
    /// With a `line_end`, returns `null` if the reshaped start and end would overlap.
    fn reshapeLineStart(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        line_start_char: u32,
        edit: ReshapeEdit?,
        splice: ReshapeSpliceMode,
        line_end: ReshapeLineEnd?,
    ): ReshapeLineStart?! {
        let init_source_start: u32 = partitionClustersStartLt(
            shaped.shaped_clusters.items,
            line_start_char,
        ) as u32;
        let line_start = ReshapeLineStart{
            line_start_char: line_start_char,
            start_edit: edit,
            start_fragment: null,
            source_clusters_start: init_source_start,
            advance_delta: 0.0,
        };

        if ((line_start_char as usize) >= shaped.characters.items.len || shaped.runs.items.len == 0) {
            // Be graceful about a caller trying to shape the empty line at the end of text.
            return line_start;
        }

        let run_index: usize = partitionRunsEndLe(shaped.runs.items, line_start_char);
        if (run_index >= shaped.runs.items.len) {
            return line_start;
        }
        let run = shaped.runs.items[run_index];

        let run_start_cluster: usize = run.shaped_clusters_range.start as usize;
        let run_end_cluster: usize = run.shaped_clusters_range.end as usize;
        let run_clusters = shaped.shaped_clusters.items[run_start_cluster..run_end_cluster];

        let max_splice_cluster: usize = if (le := line_end)
            (le.source_clusters_end as usize)
        else
            std.math.maxInt(usize);

        let splice_cluster: usize = run_start_cluster;
        if (e := edit) {
            // The edit may kern or join with the neighboring unchanged character, so at the
            // very least that neighbor is included in the reshaped fragment.
            splice_cluster += partitionClustersStartLe(run_clusters, line_start_char + e.replaced_chars);
        } else {
            splice_cluster += partitionClustersStartLt(run_clusters, line_start_char);
        }

        let first_char_of_splice: u32 = if (splice_cluster == run_end_cluster)
            run.characters_range.end
        else
            shaped.shaped_clusters.items[splice_cluster].chars_range.start;

        let can_fast_splice: bool = splice_cluster == run_start_cluster ||
            splice_cluster == run_end_cluster ||
            ReshapeSpliceMode.Fast.isSafeToSpliceBefore(shaped.shaped_clusters.items[splice_cluster]);

        // With no `edit`, no reshaping is necessary when at a cluster that is safe to break before.
        if (edit == null && first_char_of_splice == line_start_char && can_fast_splice) {
            return line_start;
        }

        while (splice_cluster < run_end_cluster &&
            !(splice_cluster == run_start_cluster ||
                splice.isSafeToSpliceBefore(shaped.shaped_clusters.items[splice_cluster]))) {
            splice_cluster += 1;
        }

        let advance: f32 = 0.0;
        while (true) {
            if (splice == .Fast || splice_cluster == run_end_cluster) {
                if (splice_cluster > max_splice_cluster) {
                    return null;
                }
                let end_char: u32 = if (splice_cluster == run_end_cluster)
                    run.characters_range.end
                else
                    shaped.shaped_clusters.items[splice_cluster].chars_range.start;
                let frag = ReshapeFragment{
                    run: run_index as u32,
                    chars_start: line_start_char,
                    chars_end: end_char,
                };
                line_start.start_fragment = frag;
                let res = try _.shapeCachedFragment(
                    allocator,
                    text,
                    shaped,
                    ReshapeFragmentCache.STARTS,
                    frag,
                    edit,
                    null,
                );
                advance = res.advance;
                break;
            }

            let next_splice_cluster: usize = splice_cluster + 1;
            while (next_splice_cluster < run_end_cluster &&
                !splice.isSafeToSpliceBefore(shaped.shaped_clusters.items[next_splice_cluster])) {
                next_splice_cluster += 1;
            }
            if (next_splice_cluster > max_splice_cluster) {
                return null;
            }
            let next_end_char: u32 = if (next_splice_cluster == run_end_cluster)
                run.characters_range.end
            else
                shaped.shaped_clusters.items[next_splice_cluster].chars_range.start;
            let frag = ReshapeFragment{
                run: run_index as u32,
                chars_start: line_start_char,
                chars_end: next_end_char,
            };
            let res = try _.shapeCachedFragment(
                allocator,
                text,
                shaped,
                ReshapeFragmentCache.STARTS,
                frag,
                edit,
                null,
            );
            let frag_clusters = _.cache.slots[res.slot].fragment.runSlice(shaped, 0).shapedClustersSlice();
            let target_char: u32 = if (splice_cluster == run_end_cluster)
                run.characters_range.end
            else
                shaped.shaped_clusters.items[splice_cluster].chars_range.start;

            let is_whole_to_unreshaped_end: bool = false;
            if (le := line_end) {
                is_whole_to_unreshaped_end = (le.end_fragment == null && next_splice_cluster == max_splice_cluster);
            }
            let frag_safe: bool = false;
            let f_idx: usize = partitionClustersStartLt(frag_clusters, target_char);
            if (f_idx < frag_clusters.len && frag_clusters[f_idx].chars_range.start == target_char) {
                frag_safe = frag_clusters[f_idx].isSafeToConcatBefore();
            }

            let is_safe: bool = (next_splice_cluster == run_end_cluster) ||
                is_whole_to_unreshaped_end ||
                frag_safe;
            splice_cluster = next_splice_cluster;
            if (is_safe) {
                line_start.start_fragment = frag;
                advance = res.advance;
                break;
            }
            // Let the next attempt take this slot.
            _.cache.recent[res.slot / 2] = 1 - (res.slot % 2);
        }

        let line_start_cluster: usize = line_start.source_clusters_start as usize;
        let source_advance: f32 = 0.0;
        let sci: usize = line_start_cluster;
        while (sci < splice_cluster && sci < shaped.shaped_clusters.items.len) {
            source_advance += shaped.shaped_clusters.items[sci].advance;
            sci += 1;
        }
        line_start.source_clusters_start = splice_cluster as u32;
        line_start.advance_delta = advance - source_advance;
        return line_start;
    }

    /// Reshape the end of a line at `line_end_char` with the given `edit`.
    ///
    /// With a `line_start`, returns `null` if the reshaped start and end would overlap.
    fn reshapeLineEnd(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        line_end_char: u32,
        edit: ReshapeEdit?,
        splice: ReshapeSpliceMode,
        line_start: ReshapeLineStart?,
    ): ReshapeLineEnd?! {
        let source_clusters_end: u32 = partitionClustersStartLt(
            shaped.shaped_clusters.items,
            line_end_char,
        ) as u32;
        let line_end = ReshapeLineEnd{
            line_end_char: line_end_char,
            end_edit: edit,
            end_fragment: null,
            source_clusters_end: source_clusters_end,
            advance_delta: 0.0,
        };

        if (line_end_char == 0 || shaped.runs.items.len == 0) {
            // Be graceful about a caller trying to shape the empty line at the start of text.
            return line_end;
        }

        let run_index: usize = partitionRunsEndLt(shaped.runs.items, line_end_char);
        if (run_index >= shaped.runs.items.len) {
            return line_end;
        }
        let run = shaped.runs.items[run_index];

        let run_start_cluster: usize = run.shaped_clusters_range.start as usize;
        let run_end_cluster: usize = run.shaped_clusters_range.end as usize;
        let run_clusters = shaped.shaped_clusters.items[run_start_cluster..run_end_cluster];

        let min_splice_cluster: usize = if (ls := line_start)
            (ls.source_clusters_start as usize)
        else
            0;

        let splice_cluster: usize = run_start_cluster;
        if (e := edit) {
            // The edit may kern or join with the neighboring unchanged character, so at the
            // very least that neighbor is included in the reshaped fragment.
            let target_end: u32 = if (line_end_char > e.replaced_chars)
                (line_end_char - e.replaced_chars)
            else
                0;
            let p: usize = partitionClustersStartLt(run_clusters, target_end);
            splice_cluster += if (p > 0) (p - 1) else 0;
        } else if (line_end_char == run.characters_range.end) {
            splice_cluster += run_clusters.len;
        } else {
            let p: usize = partitionClustersStartLe(run_clusters, line_end_char);
            splice_cluster += if (p > 0) (p - 1) else 0;
        }

        let first_char_of_splice: u32 = if (splice_cluster == run_end_cluster)
            run.characters_range.end
        else
            shaped.shaped_clusters.items[splice_cluster].chars_range.start;

        let can_fast_splice: bool = splice_cluster == run_start_cluster ||
            splice_cluster == run_end_cluster ||
            ReshapeSpliceMode.Fast.isSafeToSpliceBefore(shaped.shaped_clusters.items[splice_cluster]);

        // With no `edit`, the line end needs no reshaping when at a cluster that is safe to break
        // before.
        if (edit == null && first_char_of_splice == line_end_char && can_fast_splice) {
            return line_end;
        }

        while (splice_cluster > run_start_cluster &&
            !(splice_cluster == run_end_cluster ||
                splice.isSafeToSpliceBefore(shaped.shaped_clusters.items[splice_cluster]))) {
            splice_cluster -= 1;
        }

        let advance: f32 = 0.0;
        while (true) {
            if (splice_cluster < min_splice_cluster) {
                // The reshaped start and end would overlap.
                return null;
            }

            let start_char: u32 = if (splice_cluster == run_end_cluster)
                run.characters_range.end
            else
                shaped.shaped_clusters.items[splice_cluster].chars_range.start;

            let frag = ReshapeFragment{
                run: run_index as u32,
                chars_start: start_char,
                chars_end: line_end_char,
            };
            let res = try _.shapeCachedFragment(
                allocator,
                text,
                shaped,
                ReshapeFragmentCache.ENDS,
                frag,
                null,
                edit,
            );

            let at_line_start: bool = false;
            if (ls := line_start) {
                at_line_start = (start_char == ls.line_start_char);
            }

            let first_cl_safe: bool = false;
            if (_.cache.slots[res.slot].fragment.runs.items.len > 0) {
                let first_cluster_idx: usize = _.cache.slots[res.slot].fragment.runs.items[0].run.shaped_clusters_range.start as usize;
                if (first_cluster_idx < _.cache.slots[res.slot].fragment.shaped_clusters.items.len) {
                    first_cl_safe = _.cache.slots[res.slot].fragment.shaped_clusters.items[first_cluster_idx].isSafeToConcatBefore();
                }
            }

            if (splice == .Fast ||
                splice_cluster == run_start_cluster ||
                at_line_start ||
                first_cl_safe) {
                line_end.end_fragment = frag;
                advance = res.advance;
                break;
            }
            // Let the next attempt take this slot.
            _.cache.recent[res.slot / 2] = 1 - (res.slot % 2);
            if (splice_cluster == 0) {
                return null;
            }
            splice_cluster -= 1;
            while (splice_cluster > run_start_cluster &&
                !splice.isSafeToSpliceBefore(shaped.shaped_clusters.items[splice_cluster])) {
                splice_cluster -= 1;
            }
        }

        let source_advance: f32 = 0.0;
        let sci: usize = splice_cluster;
        let end_u: usize = source_clusters_end as usize;
        while (sci < end_u && sci < shaped.shaped_clusters.items.len) {
            source_advance += shaped.shaped_clusters.items[sci].advance;
            sci += 1;
        }
        line_end.source_clusters_end = splice_cluster as u32;
        line_end.advance_delta = advance - source_advance;
        return line_end;
    }

    /// Reshape the whole line from `start` to `end` as one piece.
    fn reshapeWholeLine(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        start: ReshapeLineStart,
        end: ReshapeLineEnd,
    ): ReshapePendingLine! {
        let line_start_cluster: usize = partitionClustersStartLt(
            shaped.shaped_clusters.items,
            start.line_start_char,
        );
        let source_clusters_end: u32 = partitionClustersStartLt(
            shaped.shaped_clusters.items,
            end.line_end_char,
        ) as u32;
        let run_idx: u32 = partitionRunsEndLe(shaped.runs.items, start.line_start_char) as u32;
        let frag = ReshapeFragment{
            run: run_idx,
            chars_start: start.line_start_char,
            chars_end: end.line_end_char,
        };
        let res = try _.shapeCachedFragment(
            allocator,
            text,
            shaped,
            ReshapeFragmentCache.ENDS,
            frag,
            start.start_edit,
            end.end_edit,
        );
        let source_advance: f32 = 0.0;
        let sci: usize = line_start_cluster;
        let end_u: usize = source_clusters_end as usize;
        while (sci < end_u && sci < shaped.shaped_clusters.items.len) {
            source_advance += shaped.shaped_clusters.items[sci].advance;
            sci += 1;
        }
        return ReshapePendingLine{
            start: ReshapeLineStart{
                line_start_char: start.line_start_char,
                start_edit: start.start_edit,
                start_fragment: frag,
                source_clusters_start: source_clusters_end,
                advance_delta: res.advance - source_advance,
            },
            end: ReshapeLineEnd{
                line_end_char: end.line_end_char,
                end_edit: end.end_edit,
                end_fragment: null,
                source_clusters_end: source_clusters_end,
                advance_delta: 0.0,
            },
        };
    }

    /// Copy `fragment` of `pending` to `reshaped` from the cache if present; if not present, it's
    /// reshaped again.
    fn pushFragment(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        pending: ReshapePendingLine,
        fragment: ReshapeFragment,
        reshaped: *ReshapedText,
    ): u32! {
        // A fragment is shaped with the edits of the line's edges it touches.
        let eff_start_edit: ReshapeEdit? = if (fragment.chars_start == pending.start.line_start_char)
            pending.start.start_edit
        else
            null;
        let eff_end_edit: ReshapeEdit? = if (fragment.chars_end == pending.end.line_end_char)
            pending.end.end_edit
        else
            null;

        if (slot := _.cache.find(fragment.chars_start, fragment.chars_end, eff_start_edit, eff_end_edit)) {
            return try reshaped.extendFrom(allocator, &_.cache.slots[slot].fragment);
        }
        return try _.reshapeRunSlice(
            allocator,
            text,
            shaped,
            fragment.run,
            fragment.charsRange(),
            eff_start_edit,
            eff_end_edit,
            reshaped,
        );
    }

    /// Reshape `fragment` with `(start_edit, end_edit)` into one of the cache slots of `pair`,
    /// unless the cache already holds it.
    ///
    /// Returns the slot and the fragment's advance.
    fn shapeCachedFragment(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        pair: usize,
        fragment: ReshapeFragment,
        start_edit: ReshapeEdit?,
        end_edit: ReshapeEdit?,
    ): ShapedSlotResult! {
        let slot: usize = 0;
        if (found := _.cache.find(fragment.chars_start, fragment.chars_end, start_edit, end_edit)) {
            slot = found;
        } else {
            // Take the slot of the pair that wasn't used last.
            slot = 2 * pair + 1 - _.cache.recent[pair];
            _.cache.slots[slot].fragment.clear();
            * = try _.reshapeRunSlice(
                allocator,
                text,
                shaped,
                fragment.run,
                fragment.charsRange(),
                start_edit,
                end_edit,
                &_.cache.slots[slot].fragment,
            );
            _.cache.slots[slot].valid = true;
            _.cache.slots[slot].chars_start = fragment.chars_start;
            _.cache.slots[slot].chars_end = fragment.chars_end;
            try _.cache.slots[slot].edits[0].setFromEdit(allocator, start_edit);
            try _.cache.slots[slot].edits[1].setFromEdit(allocator, end_edit);
        }
        _.cache.recent[slot / 2] = slot % 2;
        let clusters = _.cache.slots[slot].fragment.shaped_clusters.items;
        let adv: f32 = 0.0;
        let ci: usize = 0;
        while (ci < clusters.len) {
            adv += clusters[ci].advance;
            ci += 1;
        }
        return ShapedSlotResult{
            slot: slot,
            advance: adv,
        };
    }

    /// Shape the characters `chars` of the run `run_index` again.
    ///
    /// Returns the new run's index in `ReshapedText.runs`.
    ///
    /// `start_edit` and `end_edit` edit the first and last characters of `chars`.
    fn reshapeRunSlice(
        *_,
        allocator: std.mem.Allocator,
        text: []const u8,
        shaped: *const ShapedText,
        run_index: u32,
        chars: AtomRange,
        start_edit: ReshapeEdit?,
        end_edit: ReshapeEdit?,
        reshaped: *ReshapedText,
    ): u32! {
        let run = shaped.runs.items[run_index as usize];
        let char_count: u32 = chars.len();

        let start_num_chars_replaced: u32 = if (se := start_edit) se.replaced_chars else 0;
        let end_num_chars_replaced: u32 = if (ee := end_edit) ee.replaced_chars else 0;

        let characters = shaped.characters.items;
        let byte_start: usize = if (char_count > 0 && (chars.start as usize) < characters.len)
            (characters[chars.start as usize].text_byte_start as usize)
        else
            0;
        let byte_end: usize = if (char_count > 0 && (chars.end as usize) <= characters.len)
            characters[(chars.end as usize) - 1].textByteRange().end
        else
            byte_start;

        _.buffer.clear();

        // Fill the characters into the shaper buffer with the start and end edits applied.
        if (se := start_edit) {
            let bp: usize = 0;
            while (bp < se.inserted.len) {
                let decoded = decodeUtf8Next(se.inserted, bp);
                let step: usize = if (decoded.len == 0) 1 else decoded.len;
                try _.buffer.pushChar(allocator, decoded.cp, 0);
                bp += step;
            }
        }

        let keep_end: u32 = if (char_count > end_num_chars_replaced)
            (char_count - end_num_chars_replaced)
        else
            0;
        let src_bp: usize = byte_start;
        let cluster_value: u32 = 0;
        while (src_bp < byte_end && src_bp < text.len && cluster_value < keep_end) {
            let decoded = decodeUtf8Next(text, src_bp);
            let step: usize = if (decoded.len == 0) 1 else decoded.len;
            if (cluster_value >= start_num_chars_replaced) {
                try _.buffer.pushChar(allocator, decoded.cp, cluster_value);
            }
            src_bp += step;
            cluster_value += 1;
        }

        if (ee := end_edit) {
            let end_rep: u32 = if (end_num_chars_replaced > 1) end_num_chars_replaced else 1;
            let end_cluster_value: u32 = if (char_count > end_rep) (char_count - end_rep) else 0;
            let bp: usize = 0;
            while (bp < ee.inserted.len) {
                let decoded = decodeUtf8Next(ee.inserted, bp);
                let step: usize = if (decoded.len == 0) 1 else decoded.len;
                try _.buffer.pushChar(allocator, decoded.cp, end_cluster_value);
                bp += step;
            }
        }

        let pre_slice: []const u8 = if (byte_start <= text.len) text[0..byte_start] else &.{};
        let post_slice: []const u8 = if (byte_end <= text.len) text[byte_end..text.len] else &.{};
        _.buffer.setPreContext(pre_slice);
        _.buffer.setPostContext(post_slice);

        let font_unit_scale: f32 = try _.shapeLikeRun(allocator, shaped, run);
        let push_res = try pushGlyphBuffer(
            allocator,
            &reshaped.shaped_clusters,
            &reshaped.glyphs,
            &_.buffer,
            font_unit_scale,
            run.isRtl(),
            characters,
            EngineUsizeRange.new(chars.start as usize, chars.end as usize),
            shaped.has_safe_to_concat_flags,
        );

        let new_run = run;
        new_run.range = EngineTextRange.new(
            EngineUsizeRange.new(byte_start, byte_end),
            EngineUsizeRange.new(chars.start as usize, chars.end as usize),
        );
        new_run.characters_range = chars;
        new_run.shaped_clusters_range = push_res.shaped_clusters_range;
        new_run.glyphs_range = push_res.glyphs_range;

        if (reshaped.runs.buf.len == 0) reshaped.runs.alloc = allocator;
        try reshaped.runs.push(ReshapedRun{
            run: new_run,
            source_run: run_index,
        });

        return (reshaped.runs.items.len as u32) - 1;
    }

    /// Shape `buffer` in-place with the font, normalized coordinates, direction, script,
    /// language, features and font size that `run` of `shaped` was shaped with.
    ///
    /// The buffer's characters and pre/post context must already be set.
    ///
    /// Returns the font unit scale.
    fn shapeLikeRun(
        *_,
        allocator: std.mem.Allocator,
        shaped: *const ShapedText,
        run: ShapedRunData,
    ): f32! {
        let font: EngineFontInstance = if (run.font_index < shaped.fonts.items.len)
            shaped.fonts.items[run.font_index]
        else
            EngineFontInstance{};

        _.features.clearRetainingCapacity();
        if (run.features_range.start < run.features_range.end &&
            run.features_range.end <= shaped.features.items.len) {
            let fi: usize = run.features_range.start;
            while (fi < run.features_range.end) {
                if (_.features.buf.len == 0) _.features.alloc = allocator;
                try _.features.push(shaped.features.items[fi]);
                fi += 1;
            }
        }

        let upem: u16 = if (font.units_per_em == 0) 1000 else font.units_per_em;
        try _.buffer.shapeQueued(
            allocator,
            run.font_size,
            upem,
            run.isRtl(),
            shaped.has_safe_to_concat_flags,
        );

        // Record lookup in `shape_cache` for telemetry/reuse tracking.
        let cache_key = ShapeCacheKey.compute(
            &.{},
            font.font_blob_id,
            font.font_index,
            run.font_size,
            run.bidi_level,
            run.script_tag,
            _.features.items,
            &.{},
        );
        * = _.shape_cache.lookup(cache_key);

        return run.font_size / (upem as f32);
    }
}
