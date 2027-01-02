// Source: /data/dev/capsurf/vendor/parley/parley/src/shape/mod.rs
// Pure CP text itemization, font selection, and shaping engine for parley.
// 1:1 port of parley::shape::mod.rs (Itemizer, FontSelector, ShapingPlan, shapeTextRun).

import { ManagedVec } from "cap:col";
import {
    GenericFamily,
    FontStack,
    FontWeight,
    FontStyle,
    FontWidth,
    InlineBox,
} from "./style.cp";

import {
    decodeUtf8Next,
    classifyScript,
    ScriptKind,
    isEmoji,
    isWhitespace,
    resolveBidiParagraph,
    BidiParagraph,
} from "./bidi.cp";

import {
    FontContext,
    FontMetrics,
    GlyphMeasure,
    fallbackAdvanceForCodepoint,
} from "./fontique.cp";

import {
    ScriptTag,
    detectScriptForCodepoint,
    FallbackKey,
    FallbackMap,
    FontMatchCandidate,
    matchFontCandidates,
} from "./fontique_matching.cp";

import {
    CharmapIndex,
    Synthesis,
    FontAttributes,
    QueryStatus,
    FontQueryConfig,
} from "./fontique_charmap.cp";

import {
    FontFeature,
    FontVariation,
    ResolvedStyle,
    ResolveContext,
    nearlyEqF32,
} from "./resolve.cp";

import {
    Whitespace,
    ClusterInfo,
    RunMetrics,
    SpacingResolver,
    CLUSTER_FLAG_WORD_BOUNDARY,
    CLUSTER_FLAG_EMOJI,
    CLUSTER_FLAG_DEFAULT_IGNORABLE,
    CLUSTER_FLAG_HARD_LINE_BREAK,
    CLUSTER_FLAG_INLINE_BOX,
} from "./cluster.cp";

// ============================================================================
// Constants & Unicode Classification Helpers
// ============================================================================

/// If these font features are passed to the shaper, optional ligatures are not applied.
///
/// Required ligation such as is common in cursive scripts' fonts is still applied.
/// Following CSS Text 3 § 7.2 and CSS Fonts 4 § 6.4, disables common (`liga`), contextual
/// (`clig`), discretionary (`dlig`), and historical (`hlig`) ligatures when `letter-spacing`
/// is non-zero (matching Gecko and Parley).
pub const OPTIONAL_LIGATURES_OFF: [4]FontFeature = [
    FontFeature{ tag: 0x6C696761, value: 0 }, // "liga"
    FontFeature{ tag: 0x636C6967, value: 0 }, // "clig"
    FontFeature{ tag: 0x646C6967, value: 0 }, // "dlig"
    FontFeature{ tag: 0x686C6967, value: 0 }, // "hlig"
];

/// Maximum number of OpenType font features stored inline in a `ShapingPlan`.
pub const MAX_SHAPING_FEATURES: usize = 12;
/// Maximum number of OpenType font variation axes stored inline in a `ShapingPlan`.
pub const MAX_SHAPING_VARIATIONS: usize = 8;

/// Returns true if a Unicode codepoint is a combining diacritical / non-spacing mark
/// that attaches to the preceding base glyph with zero advance width.
pub fn isCombiningMark(cp: u32): bool {
    return (cp >= 0x0300 && cp <= 0x036F) || // Combining Diacritical Marks
        (cp >= 0x0483 && cp <= 0x0489) ||    // Cyrillic combining
        (cp >= 0x0591 && cp <= 0x05BD) ||    // Hebrew cantillation/points
        (cp == 0x05BF || cp == 0x05C1 || cp == 0x05C2 || cp == 0x05C4 || cp == 0x05C5 || cp == 0x05C7) ||
        (cp >= 0x0610 && cp <= 0x061A) ||    // Arabic combining
        (cp >= 0x064B && cp <= 0x065F) ||    // Arabic harakat
        (cp == 0x0670) ||
        (cp >= 0x06D6 && cp <= 0x06DC) ||
        (cp >= 0x06DF && cp <= 0x06E4) ||
        (cp >= 0x06E7 && cp <= 0x06E8) ||
        (cp >= 0x06EA && cp <= 0x06ED) ||
        (cp >= 0x0730 && cp <= 0x074A) ||    // Syriac
        (cp >= 0x0901 && cp <= 0x0902) ||    // Devanagari marks
        (cp >= 0x093C && cp <= 0x094D) ||
        (cp >= 0x0951 && cp <= 0x0957) ||
        (cp >= 0x0E31 && cp <= 0x0E3A) ||    // Thai above/below vowels
        (cp >= 0x0E47 && cp <= 0x0E4E) ||    // Thai tone marks
        (cp >= 0x1AB0 && cp <= 0x1AFF) ||    // Combining Diacritical Marks Extended
        (cp >= 0x1DC0 && cp <= 0x1DFF) ||    // Combining Diacritical Marks Supplement
        (cp >= 0x20D0 && cp <= 0x20FF) ||    // Combining Diacritical Marks for Symbols
        (cp >= 0xFE00 && cp <= 0xFE0F) ||    // Variation Selectors
        (cp >= 0xFE20 && cp <= 0xFE2F) ||    // Combining Half Marks
        (cp >= 0xE0100 && cp <= 0xE01EF);    // Variation Selectors Supplement
}

/// Returns true if a Unicode codepoint is default-ignorable (zero-width invisible control).
pub fn isDefaultIgnorableCodepoint(cp: u32): bool {
    return cp == 0x00AD || // Soft hyphen (invisible unless broken)
        cp == 0x034F ||    // Combining grapheme joiner
        cp == 0x061C ||    // Arabic letter mark
        (cp >= 0x200B && cp <= 0x200F) || // ZWSP, ZWNJ, ZWJ, LRM, RLM
        (cp >= 0x202A && cp <= 0x202E) || // BiDi embeddings/overrides
        (cp >= 0x2060 && cp <= 0x206F) || // Word joiner, invisible operators, isolates
        cp == 0xFEFF;      // BOM / ZWNBSP
}

fn shpIsNearlyZero(v: f32): bool {
    return v > -0.0001 && v < 0.0001;
}

fn shpIsCommonOrInheritedScript(tag: ScriptTag): bool {
    const zyyy = ScriptTag.fromStr("Zyyy");
    const zinh = ScriptTag.fromStr("Zinh");
    const zzzz = ScriptTag.fromStr("Zzzz");
    return tag.eql(zyyy) || tag.eql(zinh) || tag.eql(zzzz);
}

fn shpStackPrefersMono(stack: FontStack): bool {
    const fams = stack.slice();
    if (fams.len == 0) return false;
    return switch (fams[0]) {
        .Generic => |g| g == .Monospace,
        .Named => |n| blk: {
            if (n.len == 0) break :blk false;
            if (std.mem.indexOf(u8, n, "Mono") != null ||
                std.mem.indexOf(u8, n, "mono") != null ||
                std.mem.indexOf(u8, n, "Courier") != null ||
                std.mem.indexOf(u8, n, "Consolas") != null)
            {
                break :blk true;
            }
            break :blk false;
        },
    };
}

fn shpLocaleEq(a: string?, b: string?): bool {
    if (a == null && b == null) return true;
    if (a == null || b == null) return false;
    return std.mem.eql(u8, a.?, b.?);
}

fn shpStylesSplitShaping(a: ResolvedStyle, b: ResolvedStyle): bool {
    return !nearlyEqF32(a.font_size, b.font_size) ||
        !shpLocaleEq(a.locale, b.locale) ||
        a.font_variations_id != b.font_variations_id ||
        a.font_features_id != b.font_features_id ||
        !nearlyEqF32(a.letter_spacing, b.letter_spacing) ||
        !nearlyEqF32(a.word_spacing, b.word_spacing) ||
        !nearlyEqF32(a.font_weight.value, b.font_weight.value) ||
        !a.font_style.eql(b.font_style) ||
        !nearlyEqF32(a.font_width.ratio, b.font_width.ratio);
}

// ============================================================================
// ScriptItem & Itemizer (Script + BiDi + Style Boundary Segmentation)
// ============================================================================

/// A contiguous run of text sharing uniform script, BiDi level, and shaping style.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ScriptItem {
    /// Start byte offset in the source UTF-8 text.
    text_start: usize = 0;
    /// Exclusive end byte offset in the source UTF-8 text.
    text_end: usize = 0;
    /// Start Unicode scalar index in the paragraph.
    char_start: u32 = 0;
    /// Exclusive end Unicode scalar index in the paragraph.
    char_end: u32 = 0;
    /// Resolved ISO 15924 script tag for this item.
    script: ScriptTag = ScriptTag.fromStr("Latn");
    /// Coarse script classification used by fallback shaping heuristics.
    script_kind: ScriptKind = .Latin;
    /// Resolved UAX #9 BiDi embedding level (odd = RTL, even = LTR).
    bidi_level: u8 = 0;
    /// Style index of the item's leading character.
    style_index: u16 = 0;
    /// Whether this item consists of emoji characters.
    is_emoji: bool = false;
    /// Whether this item represents an isolated inline box placeholder (`U+FFFC`).
    has_inline_box: bool = false;

    /// Returns the byte length of this item in the source text.
    fn textLen(): usize {
        if (_.text_end <= _.text_start) return 0;
        return _.text_end - _.text_start;
    }

    /// Returns the number of Unicode scalar values in this item.
    fn charLen(): u32 {
        if (_.char_end <= _.char_start) return 0;
        return _.char_end - _.char_start;
    }

    /// Returns `true` if this item has right-to-left directionality (odd BiDi level).
    fn isRtl(): bool {
        return (_.bidi_level & 1) != 0;
    }
}

/// Splits UTF-8 text into uniform shaping items along Unicode Script, BiDi level,
/// style boundary, inline box, and explicit shaping split points.
@[Copy, Clone]
pub struct Itemizer {
    /// Source UTF-8 text of the paragraph.
    text: string;
    /// Per-character resolved BiDi embedding levels.
    bidi_levels: []const u8;
    /// Per-character index into `styles`.
    char_style_indices: []const u16;
    /// Resolved style table for the paragraph.
    styles: []const ResolvedStyle;
    /// Sorted byte offsets where shaping must split (e.g. floated boxes or explicit boundaries).
    shaping_splits: []const usize;
    /// Sorted inline boxes embedded in the paragraph.
    inline_boxes: []const InlineBox;

    /// Constructs a new `Itemizer` over `text` and its resolved BiDi/style/box metadata.
    static fn init(
        text: string,
        bidi_levels: []const u8,
        char_style_indices: []const u16,
        styles: []const ResolvedStyle,
        shaping_splits: []const usize,
        inline_boxes: []const InlineBox,
    ): Itemizer {
        return Itemizer{
            text: text,
            bidi_levels: bidi_levels,
            char_style_indices: char_style_indices,
            styles: styles,
            shaping_splits: shaping_splits,
            inline_boxes: inline_boxes,
        };
    }

    /// Executes full itemization and appends resulting `ScriptItem` runs to `out_items`.
    fn itemize(allocator: std.mem.Allocator, out_items: *ManagedVec<ScriptItem>): void! {
        if (out_items.buf.len == 0) out_items.alloc = allocator;
        out_items.clearRetainingCapacity();
        if (_.text.len == 0) return;

        // Pass 1: decode characters and resolve UAX #24 Common/Inherited scripts.
        let char_offsets = ManagedVec<usize>.init(allocator);
        defer char_offsets.deinit();
        let char_ends = ManagedVec<usize>.init(allocator);
        defer char_ends.deinit();
        let char_cps = ManagedVec<u32>.init(allocator);
        defer char_cps.deinit();
        let char_scripts = ManagedVec<ScriptTag>.init(allocator);
        defer char_scripts.deinit();

        let pos: usize = 0;
        while (pos < _.text.len) {
            const dec_res = decodeUtf8Next(_.text, pos);
            const next_pos = pos + dec_res.len;
            char_offsets.push(pos)?;
            char_ends.push(next_pos)?;
            char_cps.push(dec_res.cp)?;
            char_scripts.push(detectScriptForCodepoint(dec_res.cp))?;
            pos = next_pos;
        }

        const n_chars = char_cps.items.len;
        if (n_chars == 0) return;

        // Forward-resolve leading Common/Inherited scripts to first concrete script.
        const default_latn = ScriptTag.fromStr("Latn");
        let first_concrete = default_latn;
        let fi: usize = 0;
        while (fi < n_chars) : (fi += 1) {
            if (!shpIsCommonOrInheritedScript(char_scripts.items[fi])) {
                first_concrete = char_scripts.items[fi];
                break;
            }
        }
        let prev_script = first_concrete;
        let si: usize = 0;
        while (si < n_chars) : (si += 1) {
            if (shpIsCommonOrInheritedScript(char_scripts.items[si])) {
                char_scripts.items[si] = prev_script;
            } else {
                prev_script = char_scripts.items[si];
            }
        }

        // Pass 2: segment into ScriptItems on script, BiDi level, style, split, or inline-box boundaries.
        let split_cursor: usize = 0;
        let box_cursor: usize = 0;

        let run_start_char: usize = 0;
        while (run_start_char < n_chars) {
            const start_byte = char_offsets.items[run_start_char];
            const start_cp = char_cps.items[run_start_char];
            const start_script = char_scripts.items[run_start_char];
            const start_script_kind = classifyScript(start_cp);
            const start_level: u8 = if (run_start_char < _.bidi_levels.len) _.bidi_levels[run_start_char] else 0;
            const start_style_idx: u16 = if (run_start_char < _.char_style_indices.len) _.char_style_indices[run_start_char] else 0;
            const start_emoji = isEmoji(start_cp);
            const start_is_box = (start_cp == 0xFFFC);

            // Advance split/box cursors past start_byte.
            while (split_cursor < _.shaping_splits.len && _.shaping_splits[split_cursor] <= start_byte) : (split_cursor += 1) {}
            while (box_cursor < _.inline_boxes.len && _.inline_boxes[box_cursor].index <= start_byte) : (box_cursor += 1) {}

            let cur = run_start_char + 1;
            // Inline box placeholder U+FFFC always gets its own isolated item.
            if (!start_is_box) {
                while (cur < n_chars) : (cur += 1) {
                    const byte_pos = char_offsets.items[cur];
                    const cp = char_cps.items[cur];
                    if (cp == 0xFFFC) break;

                    // Check explicit shaping splits.
                    let hit_split = false;
                    while (split_cursor < _.shaping_splits.len && _.shaping_splits[split_cursor] < byte_pos) : (split_cursor += 1) {}
                    if (split_cursor < _.shaping_splits.len && _.shaping_splits[split_cursor] == byte_pos) {
                        hit_split = true;
                    }
                    // Check inline box boundary.
                    while (box_cursor < _.inline_boxes.len && _.inline_boxes[box_cursor].index < byte_pos) : (box_cursor += 1) {}
                    if (box_cursor < _.inline_boxes.len && _.inline_boxes[box_cursor].index == byte_pos) {
                        hit_split = true;
                    }
                    if (hit_split) break;

                    const lvl: u8 = if (cur < _.bidi_levels.len) _.bidi_levels[cur] else 0;
                    if (lvl != start_level) break;

                    if (!char_scripts.items[cur].eql(start_script)) break;

                    const emoji_now = isEmoji(cp);
                    if (emoji_now != start_emoji) break;

                    const st_idx: u16 = if (cur < _.char_style_indices.len) _.char_style_indices[cur] else 0;
                    if (st_idx != start_style_idx) {
                        if ((st_idx as usize) < _.styles.len && (start_style_idx as usize) < _.styles.len) {
                            if (shpStylesSplitShaping(_.styles[start_style_idx as usize], _.styles[st_idx as usize])) {
                                break;
                            }
                        } else {
                            break;
                        }
                    }
                }
            }

            const end_byte = char_ends.items[cur - 1];
            out_items.push(ScriptItem{
                text_start: start_byte,
                text_end: end_byte,
                char_start: run_start_char as u32,
                char_end: cur as u32,
                script: start_script,
                script_kind: start_script_kind,
                bidi_level: start_level,
                style_index: start_style_idx,
                is_emoji: start_emoji,
                has_inline_box: start_is_box,
            })?;

            run_start_char = cur;
        }
    }
}

// ============================================================================
// ShapingPlan, ShapedGlyph, ShapedCluster, ShapedRun, ShapedTextBuffer
// ============================================================================

/// Fully resolved shaping plan for a single `ScriptItem`.
///
/// Mirrors `parley_engine::ShapeOptions` constructed by `FontSelector::shape_options`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ShapingPlan {
    /// Selected font face ID in `FontContext`, or `null` if using fallback metrics.
    font_id: u32? = null;
    /// Faux bold / oblique synthesis hints for the selected face.
    synthesis: Synthesis = Synthesis.default();
    /// Scaled font size in layout units.
    font_size: f32 = 16.0;
    /// Unscaled logical point size (`font_size / scale`) for optical size (`opsz`) resolution.
    point_size: f32 = 16.0;
    /// Resolved script tag for shaping.
    script: ScriptTag = ScriptTag.fromStr("Latn");
    /// Resolved BiDi embedding level for the run.
    bidi_level: u8 = 0;
    /// Whether the font stack prefers monospace fallback metrics.
    is_mono: bool = false;
    /// Whether optional ligatures were disabled due to non-zero `letter-spacing`.
    disable_optional_ligatures: bool = false;
    /// Additional letter spacing in layout units.
    letter_spacing: f32 = 0.0;
    /// Additional word spacing in layout units.
    word_spacing: f32 = 0.0;
    /// Fixed-capacity buffer of active OpenType feature settings.
    features: [MAX_SHAPING_FEATURES]FontFeature = [
        FontFeature{}, FontFeature{}, FontFeature{}, FontFeature{},
        FontFeature{}, FontFeature{}, FontFeature{}, FontFeature{},
        FontFeature{}, FontFeature{}, FontFeature{}, FontFeature{},
    ];
    /// Number of valid entries in `features`.
    feature_len: usize = 0;
    /// Fixed-capacity buffer of active OpenType variation axis settings.
    variations: [MAX_SHAPING_VARIATIONS]FontVariation = [
        FontVariation{}, FontVariation{}, FontVariation{}, FontVariation{},
        FontVariation{}, FontVariation{}, FontVariation{}, FontVariation{},
    ];
    /// Number of valid entries in `variations`.
    variation_len: usize = 0;

    /// Builds a `ShapingPlan` for `item` and `style`, merging ligature suppression
    /// features (when `letter_spacing != 0`) ahead of user-specified OpenType features.
    static fn build(
        item: ScriptItem,
        style: ResolvedStyle,
        rcx: *const ResolveContext,
        font_id: u32?,
        synthesis: Synthesis,
        scale: f32,
    ): ShapingPlan {
        const eff_scale: f32 = if (scale > 0.0) scale else 1.0;
        const disable_ligs = !shpIsNearlyZero(style.letter_spacing);
        let plan = ShapingPlan{
            font_id: font_id,
            synthesis: synthesis,
            font_size: style.font_size,
            point_size: style.font_size / eff_scale,
            script: item.script,
            bidi_level: item.bidi_level,
            is_mono: shpStackPrefersMono(style.font_stack),
            disable_optional_ligatures: disable_ligs,
            letter_spacing: style.letter_spacing,
            word_spacing: style.word_spacing,
        };

        // Merge OPTIONAL_LIGATURES_OFF when letter-spacing is non-zero, then user features
        // so that later user values override earlier defaults.
        let fi: usize = 0;
        if (disable_ligs) {
            let li: usize = 0;
            while (li < OPTIONAL_LIGATURES_OFF.len && fi < MAX_SHAPING_FEATURES) : (li += 1) {
                plan.features[fi] = OPTIONAL_LIGATURES_OFF[li];
                fi += 1;
            }
        }
        if (user_feats := rcx.getFeatures(style.font_features_id)) {
            let ui: usize = 0;
            while (ui < user_feats.len && fi < MAX_SHAPING_FEATURES) : (ui += 1) {
                plan.features[fi] = user_feats[ui];
                fi += 1;
            }
        }
        plan.feature_len = fi;

        let vi: usize = 0;
        if (user_vars := rcx.getVariations(style.font_variations_id)) {
            while (vi < user_vars.len && vi < MAX_SHAPING_VARIATIONS) : (vi += 1) {
                plan.variations[vi] = user_vars[vi];
            }
        }
        plan.variation_len = vi;
        return plan;
    }

    /// Returns a slice of the active OpenType `FontFeature` settings in this plan.
    fn featureSlice(): []const FontFeature {
        return _.features[0.._.feature_len];
    }

    /// Returns a slice of the active OpenType `FontVariation` settings in this plan.
    fn variationSlice(): []const FontVariation {
        return _.variations[0.._.variation_len];
    }

    /// Returns a `SpacingResolver` configured with this plan's word and letter spacing.
    fn spacingResolver(): SpacingResolver {
        return SpacingResolver.new(_.word_spacing, _.letter_spacing);
    }
}

/// A single positioned glyph produced by `shapeTextRun`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ShapedGlyph {
    /// Font-specific glyph identifier (`0` denotes `.notdef` or zero-width control).
    glyph_id: u16 = 0;
    /// Index of the owning `ShapedCluster` in `ShapedTextBuffer.clusters`.
    cluster_index: u32 = 0;
    /// Horizontal advance of the glyph in layout units.
    x_advance: f32 = 0.0;
    /// Vertical advance of the glyph in layout units.
    y_advance: f32 = 0.0;
    /// Horizontal positioning offset from the pen origin.
    x_offset: f32 = 0.0;
    /// Vertical positioning offset from the pen origin.
    y_offset: f32 = 0.0;
    /// Whether this glyph was measured using fallback advance heuristics.
    is_fallback: bool = false;
    /// Whether this glyph is a non-spacing combining mark attached to a base glyph.
    is_combining_mark: bool = false;
}

/// A shaped grapheme/cluster unit linking source bytes, characters, and shaped glyphs.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ShapedCluster {
    /// Start byte offset in the source UTF-8 text.
    text_start: usize = 0;
    /// Exclusive end byte offset in the source UTF-8 text.
    text_end: usize = 0;
    /// Start character index in the paragraph.
    char_start: u32 = 0;
    /// Exclusive end character index in the paragraph.
    char_end: u32 = 0;
    /// Start glyph index in `ShapedTextBuffer.glyphs`.
    glyph_start: u32 = 0;
    /// Exclusive end glyph index in `ShapedTextBuffer.glyphs`.
    glyph_end: u32 = 0;
    /// Total shaped horizontal advance of this cluster (including kerning).
    advance: f32 = 0.0;
    /// Style index of the cluster's leading character.
    style_index: u16 = 0;
    /// Leading Unicode scalar value of the cluster.
    codepoint: u32 = 0;
    /// Whitespace and character classification flags.
    info: ClusterInfo = ClusterInfo.empty();
    /// Whether this cluster starts a UAX #29 extended grapheme cluster.
    is_grapheme_start: bool = true;
    /// Whether a UAX #14 soft line-break opportunity precedes this cluster.
    is_soft_wrap_before: bool = false;
    /// Whether this cluster represents a mandatory/hard line break.
    is_hard_break: bool = false;
    /// Whether breaking before this cluster requires reshaping (HarfBuzz `UNSAFE_TO_BREAK`).
    is_unsafe_to_break: bool = false;
    /// Whether the selected font had complete cmap coverage for this cluster.
    coverage_complete: bool = true;

    /// Returns the number of Unicode scalar values in this cluster.
    fn charLen(): u32 {
        if (_.char_end <= _.char_start) return 0;
        return _.char_end - _.char_start;
    }

    /// Returns the number of shaped glyphs belonging to this cluster.
    fn glyphLen(): u32 {
        if (_.glyph_end <= _.glyph_start) return 0;
        return _.glyph_end - _.glyph_start;
    }

    /// Returns `true` if this cluster is any kind of whitespace.
    fn isWhitespace(): bool {
        return _.info.isWhitespace();
    }

    /// Returns `true` if this cluster is a mandatory newline / hard line break.
    fn isNewline(): bool {
        return _.info.whitespace == .Newline || _.is_hard_break;
    }

    /// Returns `true` if this cluster is an inline box placeholder (`U+FFFC`).
    fn isInlineBox(): bool {
        return (_.info.flags & CLUSTER_FLAG_INLINE_BOX) != 0;
    }

    /// Returns `true` if this cluster starts with a default-ignorable codepoint.
    fn isDefaultIgnorable(): bool {
        return (_.info.flags & CLUSTER_FLAG_DEFAULT_IGNORABLE) != 0;
    }

    /// Returns `true` if this cluster is a word separator (space or NBSP).
    fn isWordSeparator(): bool {
        return _.info.whitespace.isWordSeparator();
    }
}

/// A fully shaped run corresponding to one `ScriptItem`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ShapedRun {
    /// Source `ScriptItem` that produced this run.
    item: ScriptItem = ScriptItem{},
    /// Resolved `ShapingPlan` (font, synthesis, features, variations, spacing).
    plan: ShapingPlan = ShapingPlan{},
    /// Scaled font metrics for this run.
    metrics: RunMetrics = RunMetrics.fallback(16.0),
    /// Start cluster index in `ShapedTextBuffer.clusters`.
    cluster_start: u32 = 0;
    /// Exclusive end cluster index in `ShapedTextBuffer.clusters`.
    cluster_end: u32 = 0;
    /// Start glyph index in `ShapedTextBuffer.glyphs`.
    glyph_start: u32 = 0;
    /// Exclusive end glyph index in `ShapedTextBuffer.glyphs`.
    glyph_end: u32 = 0;
    /// Total horizontal advance of all clusters in this run.
    advance: f32 = 0.0;

    /// Returns the number of shaped clusters in this run.
    fn clusterCount(): u32 {
        if (_.cluster_end <= _.cluster_start) return 0;
        return _.cluster_end - _.cluster_start;
    }

    /// Returns the number of shaped glyphs in this run.
    fn glyphCount(): u32 {
        if (_.glyph_end <= _.glyph_start) return 0;
        return _.glyph_end - _.glyph_start;
    }

    /// Returns `true` if this run has right-to-left directionality.
    fn isRtl(): bool {
        return _.item.isRtl();
    }
}

/// Arena-backed container holding all shaped runs, clusters, and glyphs for a paragraph.
pub struct ShapedTextBuffer {
    /// Shaped runs in logical order.
    runs: ManagedVec<ShapedRun> = ManagedVec<ShapedRun>.init(std.heap.page_allocator);
    /// Shaped clusters across all runs.
    clusters: ManagedVec<ShapedCluster> = ManagedVec<ShapedCluster>.init(std.heap.page_allocator);
    /// Positioned glyphs across all clusters.
    glyphs: ManagedVec<ShapedGlyph> = ManagedVec<ShapedGlyph>.init(std.heap.page_allocator);
    /// Resolved paragraph base BiDi embedding level (`0` = LTR, `1` = RTL).
    base_level: u8 = 0;

    /// Initializes an empty `ShapedTextBuffer`.
    static fn init(): ShapedTextBuffer {
        return ShapedTextBuffer{};
    }

    /// Releases all heap-allocated buffers owned by this `ShapedTextBuffer`.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.runs.deinit();
        _.clusters.deinit();
        _.glyphs.deinit();
    }

    /// Clears all runs, clusters, and glyphs while retaining allocated capacities.
    fn clear(*_) {
        _.runs.clearRetainingCapacity();
        _.clusters.clearRetainingCapacity();
        _.glyphs.clearRetainingCapacity();
        _.base_level = 0;
    }
}

// ============================================================================
// Font Selection & Last-Resort Fallback (parley::shape::FontSelector)
// ============================================================================

/// Result of selecting a font face for a run or cluster.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectedFont {
    /// Matched font face ID in `FontContext`, or `null` if no face is registered.
    font_id: u32? = null;
    /// Computed faux bold / oblique synthesis hints for the chosen face.
    synthesis: Synthesis = Synthesis.default();
    /// Whether the chosen font face has a non-zero cmap glyph for the sample codepoint.
    has_glyph: bool = false;
}

/// Evaluates whether a font face in `FontContext` maps a codepoint using `CharmapIndex`.
pub fn fontCoversCodepoint(fcx: *const FontContext, font_id: u32, cp: u32): bool {
    if (face := fcx.getFace(font_id)) {
        if (cm := CharmapIndex.scanFont(face.ttf_bytes)) {
            if (gid := cm.mapCodepoint(face.ttf_bytes, cp)) {
                return gid != 0;
            }
        }
    }
    return false;
}

/// Computes faux bold / oblique synthesis hints between a requested style and chosen face.
pub fn computeFontSynthesis(fcx: *const FontContext, font_id: u32, style: ResolvedStyle): Synthesis {
    let syn = Synthesis.default();
    if (face := fcx.getFace(font_id)) {
        if (style.font_weight.value >= 600.0 && face.weight.value < 550.0) {
            syn.embolden = true;
        }
        if (style.font_style.isSlanted() && !face.style.isSlanted()) {
            syn.skew = 14.0;
        }
    }
    return syn;
}

/// Selects the best font face for a codepoint/run following Parley's priority:
/// 1) Requested `FontStack` with cmap coverage check;
/// 2) Emoji generic family fallback for emoji clusters;
/// 3) `FallbackMap` script+locale fallback family lookup;
/// 4) Last-resort generic fallback (SansSerif -> Serif -> Monospace -> any registered face).
pub fn selectFontForRun(
    fcx: *const FontContext,
    fallback_map: *const FallbackMap,
    style: ResolvedStyle,
    script: ScriptTag,
    sample_cp: u32,
    is_emoji_run: bool,
): SelectedFont {
    if (fcx.faceCount() == 0) {
        return SelectedFont{ font_id: null, synthesis: Synthesis.default(), has_glyph: false };
    }

    // 1. Primary FontStack resolution.
    if (fid := fcx.resolveFont(style.font_stack, style.font_weight, style.font_style, sample_cp)) {
        const covered = sample_cp == 0 || fontCoversCodepoint(fcx, fid, sample_cp);
        if (covered) {
            return SelectedFont{
                font_id: fid,
                synthesis: computeFontSynthesis(fcx, fid, style),
                has_glyph: true,
            };
        }
    }

    // 2. Emoji generic fallback.
    if (is_emoji_run) {
        let emoji_stack = FontStack.default();
        emoji_stack.pushGeneric(.Emoji);
        if (efid := fcx.resolveFont(emoji_stack, style.font_weight, style.font_style, sample_cp)) {
            const covered = sample_cp == 0 || fontCoversCodepoint(fcx, efid, sample_cp);
            if (covered) {
                return SelectedFont{
                    font_id: efid,
                    synthesis: computeFontSynthesis(fcx, efid, style),
                    has_glyph: true,
                };
            }
        }
    }

    // 3. Script/locale FallbackMap candidates.
    const fb_key = FallbackKey.fromScript(script);
    if (fb_ids := fallback_map.get(fb_key)) {
        for (raw_id of fb_ids) {
            const fid = raw_id as u32;
            if (fid < (fcx.faceCount() as u32)) {
                if (sample_cp == 0 || fontCoversCodepoint(fcx, fid, sample_cp)) {
                    return SelectedFont{
                        font_id: fid,
                        synthesis: computeFontSynthesis(fcx, fid, style),
                        has_glyph: true,
                    };
                }
            }
        }
    }

    // 4. Last-resort fallback: SansSerif -> Serif -> Monospace -> face 0.
    let lr_stack = FontStack.default();
    lr_stack.pushGeneric(.SansSerif);
    lr_stack.pushGeneric(.Serif);
    lr_stack.pushGeneric(.Monospace);
    if (lrfid := fcx.resolveFont(lr_stack, style.font_weight, style.font_style, sample_cp)) {
        const covered = sample_cp == 0 || fontCoversCodepoint(fcx, lrfid, sample_cp);
        return SelectedFont{
            font_id: lrfid,
            synthesis: computeFontSynthesis(fcx, lrfid, style),
            has_glyph: covered,
        };
    }

    // Absolute last resort: first registered face.
    const any_fid: u32 = 0;
    const any_cov = sample_cp == 0 || fontCoversCodepoint(fcx, any_fid, sample_cp);
    return SelectedFont{
        font_id: any_fid,
        synthesis: computeFontSynthesis(fcx, any_fid, style),
        has_glyph: any_cov,
    };
}

// ============================================================================
// Core Shaping Engine: shapeTextRun & shapeText
// ============================================================================

/// Shapes a single `ScriptItem` into `ShapedCluster` and `ShapedGlyph` entries
/// appended to `out_buf`, returning the created `ShapedRun`.
///
/// Features:
/// - Charmap glyph lookup via `CharmapIndex` + `FontContext.measureGlyph`
/// - Pairwise kerning adjustment via `FontContext.measureKerning` (disabled across combining marks)
/// - Combining diacritical marks attached with zero advance to the preceding cluster
/// - Default-ignorable codepoints (ZWSP/ZWNJ/ZWJ/BOM/BiDi controls) zero-width handling
/// - Missing glyph per-cluster fallback font resolution
pub fn shapeTextRun(
    allocator: std.mem.Allocator,
    text: string,
    item: ScriptItem,
    style: ResolvedStyle,
    rcx: *const ResolveContext,
    fcx: *const FontContext,
    fallback_map: *const FallbackMap,
    scale: f32,
    out_buf: *ShapedTextBuffer,
): ShapedRun! {
    // Pick representative non-whitespace codepoint for run font selection.
    let sample_cp: u32 = 0;
    let scan_pos = item.text_start;
    while (scan_pos < item.text_end && scan_pos < text.len) {
        const d = decodeUtf8Next(text, scan_pos);
        if (d.cp != ' ' && d.cp != '\t' && d.cp != '\n' && d.cp != '\r' && d.cp != 0xFFFC) {
            sample_cp = d.cp;
            break;
        }
        scan_pos += d.len;
    }

    const selected = selectFontForRun(fcx, fallback_map, style, item.script, sample_cp, item.is_emoji);
    const plan = ShapingPlan.build(item, style, rcx, selected.font_id, selected.synthesis, scale);

    const fm = fcx.scaledMetrics(plan.font_id, plan.font_size);
    const run_metrics = RunMetrics.fromFontMetrics(fm.ascent, fm.descent, fm.leading, plan.font_size);

    const cluster_start = out_buf.clusters.items.len as u32;
    const glyph_start = out_buf.glyphs.items.len as u32;

    let run_advance: f32 = 0.0;
    let prev_gid: u16 = 0;
    let prev_font_id: u32? = null;
    let byte_pos = item.text_start;
    let cur_char = item.char_start;

    while (byte_pos < item.text_end && byte_pos < text.len) {
        const dec_res = decodeUtf8Next(text, byte_pos);
        const next_byte = byte_pos + dec_res.len;
        const cp = dec_res.cp;

        // Handle CRLF as a single newline cluster.
        let cluster_end_byte = next_byte;
        let cluster_char_count: u32 = 1;
        if (cp == '\r' && next_byte < item.text_end && next_byte < text.len && text[next_byte] == '\n') {
            cluster_end_byte = next_byte + 1;
            cluster_char_count = 2;
        }

        const combining = isCombiningMark(cp);
        const ignorable = isDefaultIgnorableCodepoint(cp);
        const is_box = (cp == 0xFFFC);
        const is_newline = (cp == '\n' || cp == '\r' || cp == 0x2028 || cp == 0x2029);

        // Attach combining marks to the preceding cluster when possible (zero advance).
        if (combining && out_buf.clusters.items.len > (cluster_start as usize)) {
            const last_idx = out_buf.clusters.items.len - 1;
            const mark_glyph_idx = out_buf.glyphs.items.len as u32;
            const gm = fcx.measureGlyph(plan.font_id, plan.font_size, cp, plan.is_mono);
            out_buf.glyphs.push(ShapedGlyph{
                glyph_id: gm.glyph_id,
                cluster_index: last_idx as u32,
                x_advance: 0.0,
                y_advance: 0.0,
                x_offset: 0.0,
                y_offset: 0.0,
                is_fallback: gm.is_fallback,
                is_combining_mark: true,
            })?;
            out_buf.clusters.items[last_idx].text_end = cluster_end_byte;
            out_buf.clusters.items[last_idx].char_end = cur_char + cluster_char_count;
            out_buf.clusters.items[last_idx].glyph_end = mark_glyph_idx + 1;
            byte_pos = cluster_end_byte;
            cur_char += cluster_char_count;
            continue;
        }

        const c_glyph_start = out_buf.glyphs.items.len as u32;
        let c_advance: f32 = 0.0;
        let c_gid: u16 = 0;
        let c_fallback = false;
        let c_font_id = plan.font_id;

        if (is_newline || ignorable || is_box) {
            c_advance = 0.0;
            c_gid = 0;
            prev_gid = 0;
            prev_font_id = null;
        } else {
            // Check if primary font covers this codepoint; if not, try per-cluster fallback.
            if (c_font_id != null && !fontCoversCodepoint(fcx, c_font_id.?, cp)) {
                const fb = selectFontForRun(fcx, fallback_map, style, item.script, cp, isEmoji(cp));
                if (fb.has_glyph && fb.font_id != null) {
                    c_font_id = fb.font_id;
                }
            }

            const gm = fcx.measureGlyph(c_font_id, plan.font_size, cp, plan.is_mono);
            c_gid = gm.glyph_id;
            c_advance = gm.advance;
            c_fallback = gm.is_fallback;

            // Apply pairwise kerning if same font face and non-zero gids.
            if (prev_gid != 0 && c_gid != 0 && prev_font_id != null && c_font_id != null && prev_font_id.? == c_font_id.?) {
                const kern = fcx.measureKerning(c_font_id, plan.font_size, prev_gid, c_gid);
                if (!shpIsNearlyZero(kern)) {
                    // Apply kerning to the previous glyph/cluster advance.
                    if (out_buf.clusters.items.len > (cluster_start as usize)) {
                        const prev_c_idx = out_buf.clusters.items.len - 1;
                        out_buf.clusters.items[prev_c_idx].advance += kern;
                        run_advance += kern;
                    }
                    if (out_buf.glyphs.items.len > (glyph_start as usize)) {
                        out_buf.glyphs.items[out_buf.glyphs.items.len - 1].x_advance += kern;
                    }
                }
            }

            // Faux bold slightly widens glyph advance when emboldened.
            if (plan.synthesis.embolden && c_advance > 0.0) {
                c_advance += plan.font_size * 0.02;
            }

            const cluster_idx = out_buf.clusters.items.len as u32;
            out_buf.glyphs.push(ShapedGlyph{
                glyph_id: c_gid,
                cluster_index: cluster_idx,
                x_advance: c_advance,
                y_advance: 0.0,
                x_offset: 0.0,
                y_offset: 0.0,
                is_fallback: c_fallback,
                is_combining_mark: false,
            })?;

            prev_gid = c_gid;
            prev_font_id = c_font_id;
        }

        const c_glyph_end = out_buf.glyphs.items.len as u32;
        const cp21: u21 = if (cp <= 0x10FFFF) cp as u21 else 0xFFFD;
        let info = ClusterInfo.fromCodepoint(cp21, isWhitespace(cp));
        if (ignorable) {
            info.flags |= CLUSTER_FLAG_DEFAULT_IGNORABLE;
        }
        if (is_box) {
            info.flags |= CLUSTER_FLAG_INLINE_BOX;
        }
        if (is_newline) {
            info.whitespace = .Newline;
            info.flags |= CLUSTER_FLAG_HARD_LINE_BREAK;
        }

        out_buf.clusters.push(ShapedCluster{
            text_start: byte_pos,
            text_end: cluster_end_byte,
            char_start: cur_char,
            char_end: cur_char + cluster_char_count,
            glyph_start: c_glyph_start,
            glyph_end: c_glyph_end,
            advance: c_advance,
            style_index: item.style_index,
            codepoint: cp,
            info: info,
            is_grapheme_start: true,
            is_soft_wrap_before: false,
            is_hard_break: is_newline,
            is_unsafe_to_break: false,
            coverage_complete: !c_fallback,
        })?;

        run_advance += c_advance;
        byte_pos = cluster_end_byte;
        cur_char += cluster_char_count;
    }

    const cluster_end = out_buf.clusters.items.len as u32;
    const glyph_end = out_buf.glyphs.items.len as u32;

    const shaped_run = ShapedRun{
        item: item,
        plan: plan,
        metrics: run_metrics,
        cluster_start: cluster_start,
        cluster_end: cluster_end,
        glyph_start: glyph_start,
        glyph_end: glyph_end,
        advance: run_advance,
    };
    out_buf.runs.push(shaped_run)?;
    return shaped_run;
}

/// Top-level shaping entry point: runs BiDi resolution, itemization, and per-run shaping.
pub fn shapeText(
    allocator: std.mem.Allocator,
    text: string,
    styles: []const ResolvedStyle,
    char_style_indices: []const u16,
    shaping_splits: []const usize,
    inline_boxes: []const InlineBox,
    rcx: *const ResolveContext,
    fcx: *const FontContext,
    fallback_map: *const FallbackMap,
    base_rtl: bool?,
    scale: f32,
    out_buf: *ShapedTextBuffer,
): void! {
    out_buf.clear();
    if (out_buf.runs.buf.len == 0) out_buf.runs.alloc = allocator;
    if (out_buf.clusters.buf.len == 0) out_buf.clusters.alloc = allocator;
    if (out_buf.glyphs.buf.len == 0) out_buf.glyphs.alloc = allocator;
    if (text.len == 0 || styles.len == 0) return;

    let bidi = resolveBidiParagraph(allocator, text, base_rtl)?;
    defer bidi.deinit();
    out_buf.base_level = bidi.base_level;

    let items = ManagedVec<ScriptItem>.init(allocator);
    defer items.deinit();

    const itemizer = Itemizer.init(
        text,
        bidi.levels,
        char_style_indices,
        styles,
        shaping_splits,
        inline_boxes,
    );
    itemizer.itemize(allocator, &items)?;

    for (item of items.items) {
        const st_idx = item.style_index as usize;
        const style = if (st_idx < styles.len) styles[st_idx] else styles[0];
        * = shapeTextRun(
            allocator,
            text,
            item,
            style,
            rcx,
            fcx,
            fallback_map,
            scale,
            out_buf,
        )?;
    }
}
