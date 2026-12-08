// packages/epaint/src/text/font_tweak.cp — FontTweak, HintingTarget, SmoothHinting, VariationCoords (epaint::text::font_tweak)
const std = @import("std");
import { canonicalF32Bits } from "../../../emath/src/index.cp";

/// Four-byte OpenType tag (e.g. `wght`, `wdth`, `ital`, `opsz`).
pub struct Tag {
    bytes: [4]u8 = [0, 0, 0, 0],

    pub static fn fromBytes(b: [4]u8): Tag {
        return Tag{ bytes: b };
    }

    pub static fn new(s: []const u8): Tag {
        let b: [4]u8 = [' ', ' ', ' ', ' '];
        const n = @min(s.len, 4);
        for (i of 0..n) {
            b[i] = s[i];
        }
        return Tag{ bytes: b };
    }

    pub const WGHT: Tag = Tag{ bytes: ['w', 'g', 'h', 't'] };
    pub const WDTH: Tag = Tag{ bytes: ['w', 'd', 't', 'h'] };
    pub const ITAL: Tag = Tag{ bytes: ['i', 't', 'a', 'l'] };
    pub const SLNT: Tag = Tag{ bytes: ['s', 'l', 'n', 't'] };
    pub const OPSZ: Tag = Tag{ bytes: ['o', 'p', 's', 'z'] };

    pub fn eq(other: Tag): bool {
        return _.bytes[0] == other.bytes[0]
            && _.bytes[1] == other.bytes[1]
            && _.bytes[2] == other.bytes[2]
            && _.bytes[3] == other.bytes[3];
    }

    pub fn toU32(): u32 {
        return (u32(_.bytes[0]) << 24)
            | (u32(_.bytes[1]) << 16)
            | (u32(_.bytes[2]) << 8)
            | u32(_.bytes[3]);
    }
}

/// A single axis variation coordinate `(tag, value)`.
pub struct VariationSetting {
    tag: Tag,
    value: f32,

    pub static fn new(tag: Tag, value: f32): VariationSetting {
        return VariationSetting{ tag: tag, value: value };
    }

    pub fn eq(other: VariationSetting): bool {
        return _.tag.eq(other.tag) && _.value == other.value;
    }
}

/// Fixed-capacity inline list of OpenType variation coordinates (up to 8 axes, zero heap allocation).
pub struct VariationCoords {
    items: [8]VariationSetting = undefined,
    len: usize = 0,

    pub static fn default(): VariationCoords {
        return VariationCoords{
            items: undefined,
            len: 0,
        };
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn slice(): []const VariationSetting {
        return _.items[0.._.len];
    }

    /// Set or add a variation coordinate for `tag`.
    pub fn set(*_, tag: Tag, value: f32) {
        for (i of 0.._.len) {
            if (_.items[i].tag.eq(tag)) {
                _.items[i].value = value;
                return;
            }
        }
        if (_.len < 8) {
            _.items[_.len] = VariationSetting{ tag: tag, value: value };
            _.len += 1;
        }
    }

    /// Lookup value for `tag`.
    pub fn get(tag: Tag): f32? {
        for (i of 0.._.len) {
            if (_.items[i].tag.eq(tag)) {
                return _.items[i].value;
            }
        }
        return null;
    }

    pub fn eq(other: VariationCoords): bool {
        if (_.len != other.len) return false;
        for (i of 0.._.len) {
            if (!_.items[i].eq(other.items[i])) return false;
        }
        return true;
    }

    pub fn hash(): u64 {
        if (_.len == 0) return 0;
        let h: u64 = 14695981039346656037;
        for (i of 0.._.len) {
            h ^= u64(_.items[i].tag.toU32());
            h *%= 1099511628211;
            h ^= u64(canonicalF32Bits(_.items[i].value));
            h *%= 1099511628211;
        }
        return h;
    }
}

/// Tuning for `HintingTarget.Smooth`.
pub struct SmoothHinting {
    /// Hint only lightly (snap stems vertically, leave horizontal shapes alone).
    light: bool = false,
    /// Render a glyph the same way regardless of sub-pixel position.
    symmetric_rendering: bool = true,
    /// Keep advance widths independent of hinting.
    preserve_linear_metrics: bool = true,

    pub static fn default(): SmoothHinting {
        return SmoothHinting{
            light: false,
            symmetric_rendering: true,
            preserve_linear_metrics: true,
        };
    }

    pub fn eq(other: SmoothHinting): bool {
        return _.light == other.light
            && _.symmetric_rendering == other.symmetric_rendering
            && _.preserve_linear_metrics == other.preserve_linear_metrics;
    }
}

/// How to hint glyph outlines before rasterizing.
pub enum HintingTarget {
    /// Strongest hinting designed for 1-bit rendering.
    Mono,
    /// Hinting tuned for anti-aliased rendering (default).
    Smooth(SmoothHinting),

    pub static fn default(): HintingTarget {
        return HintingTarget{ Smooth: SmoothHinting.default() };
    }

    pub fn eq(other: HintingTarget): bool {
        switch (_) {
            .Mono => {
                switch (other) {
                    .Mono => return true,
                    else => return false,
                }
            },
            .Smooth a => {
                switch (other) {
                    .Smooth b => return a.eq(b),
                    else => return false,
                }
            },
        }
    }
}

/// Tweaks to how one font face is laid out and rendered.
pub struct FontTweak {
    /// Scale the whole font face by this factor (default 1.0).
    scale: f32 = 1.0,
    /// Shift glyphs downwards by this fraction of the font size (visual only).
    y_offset_factor: f32 = 0.0,
    /// Shift glyphs downwards by this amount of logical points (visual only).
    y_offset: f32 = 0.0,
    /// Override global font hinting for this face.
    hinting: bool? = null,
    /// Grid-fitting target when hinting is enabled.
    hinting_target: HintingTarget = HintingTarget{ Smooth: SmoothHinting{ light: false, symmetric_rendering: true, preserve_linear_metrics: true } },
    /// Override global subpixel binning for this face.
    subpixel_binning: bool? = null,
    /// Override variation coordinates for variable font axes.
    coords: VariationCoords = VariationCoords{ items: undefined, len: 0 },
    /// Width of thin space as fraction of normal space (default 0.5).
    thin_space_width: f32 = 0.5,
    /// Width of tab character in number of space widths (default 4.0).
    tab_size: f32 = 4.0,

    pub static fn default(): FontTweak {
        return FontTweak{
            scale: 1.0,
            y_offset_factor: 0.0,
            y_offset: 0.0,
            hinting: null,
            hinting_target: HintingTarget.default(),
            subpixel_binning: null,
            coords: VariationCoords.default(),
            thin_space_width: 0.5,
            tab_size: 4.0,
        };
    }

    pub fn eq(other: FontTweak): bool {
        const hint_eq = if (_.hinting != null && other.hinting != null)
            _.hinting.? == other.hinting.?
        else
            (_.hinting == null && other.hinting == null);
        const sub_eq = if (_.subpixel_binning != null && other.subpixel_binning != null)
            _.subpixel_binning.? == other.subpixel_binning.?
        else
            (_.subpixel_binning == null && other.subpixel_binning == null);
        return _.scale == other.scale
            && _.y_offset_factor == other.y_offset_factor
            && _.y_offset == other.y_offset
            && hint_eq
            && _.hinting_target.eq(other.hinting_target)
            && sub_eq
            && _.coords.eq(other.coords)
            && _.thin_space_width == other.thin_space_width
            && _.tab_size == other.tab_size;
    }
}
