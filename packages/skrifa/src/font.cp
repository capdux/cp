// `MetadataProvider` high-level facade over `FontRef`.
//
// Ported from `skrifa::provider` and `skrifa::font` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { FontRef } from "../../read-fonts/src/index.cp";
import { Attributes } from "./attribute.cp";
import { Size, LocationRef } from "./instance.cp";
import { StringId, LocalizedStrings } from "./string.cp";
import { AxisCollection, NamedInstanceCollection } from "./variation.cp";
import { Charmap, MappingIndex } from "./charmap.cp";
import { GlyphNames } from "./glyph_name.cp";
import { Metrics, GlyphMetrics } from "./metrics.cp";
import { BitmapStrikes, BitmapFormat } from "./bitmap.cp";

// ============================================================================
// MetadataProvider
// ============================================================================

/// High-level metadata provider facade wrapping a `FontRef`.
///
/// Mirrors the `skrifa::MetadataProvider` trait, exposing ergonomic accessors
/// for attributes, localized strings, variation axes, named instances, charmap,
/// glyph names, global & per-glyph metrics, and bitmap strikes.
pub struct MetadataProvider {
    font: FontRef,

    /// Wraps a `FontRef` in a `MetadataProvider`.
    pub static fn new(font: FontRef): MetadataProvider {
        return MetadataProvider { .font = font };
    }

    /// Returns the underlying `FontRef`.
    pub fn fontRef(): FontRef {
        return _.font;
    }

    /// Returns the primary attributes (stretch, style, weight) for the font.
    pub fn attributes(): Attributes {
        return Attributes.fromFont(_.font);
    }

    /// Returns an iterator over localized strings for `id`.
    pub fn localizedStrings(id: StringId): LocalizedStrings {
        return LocalizedStrings.new(_.font, id);
    }

    /// Returns the collection of variation axes in the font.
    pub fn axes(): AxisCollection {
        return AxisCollection.new(_.font);
    }

    /// Returns the collection of named variation instances in the font.
    pub fn namedInstances(): NamedInstanceCollection {
        return NamedInstanceCollection.new(_.font);
    }

    /// Returns the `Charmap` for mapping Unicode codepoints to glyph IDs.
    pub fn charmap(): Charmap {
        return Charmap.new(_.font);
    }

    /// Returns a precomputed `MappingIndex` for fast `Charmap` instantiation.
    pub fn mappingIndex(): MappingIndex {
        return MappingIndex.new(_.font);
    }

    /// Returns the `GlyphNames` lookup table for the font.
    pub fn glyphNames(): GlyphNames {
        return GlyphNames.new(_.font);
    }

    /// Returns global font metrics at `size` and `location`.
    pub fn metrics(size: Size, location: LocationRef): Metrics {
        return Metrics.new(_.font, size, location);
    }

    /// Returns per-glyph metrics at `size` and `location`.
    pub fn glyphMetrics(size: Size, location: LocationRef): GlyphMetrics {
        return GlyphMetrics.new(_.font, size, location);
    }

    /// Returns the collection of bitmap strikes in the font.
    pub fn bitmapStrikes(): BitmapStrikes {
        return BitmapStrikes.new(_.font);
    }

    /// Returns bitmap strikes for a specific `BitmapFormat`, if present.
    pub fn bitmapStrikesWithFormat(fmt: BitmapFormat): BitmapStrikes? {
        return BitmapStrikes.withFormat(_.font, fmt);
    }

    /// Returns the number of glyphs in the font (`maxp.numGlyphs`).
    pub fn glyphCount(): u16 {
        return _.font.glyphCount();
    }

    /// Returns the units per em (`head.unitsPerEm`).
    pub fn unitsPerEm(): u16 {
        return _.font.unitsPerEm();
    }
}
