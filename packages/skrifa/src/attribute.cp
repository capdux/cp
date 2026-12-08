// Primary attributes typically used for font classification and selection.
//
// Ported from `skrifa::attribute` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    FontRef,
    Head,
    MacStyle,
    Os2,
    SelectionFlags,
    Post,
} from "../../read-fonts/src/index.cp";

// ============================================================================
// Stretch
// ============================================================================

/// Visual width of a font — a relative change from the normal aspect
/// ratio, typically in the range 0.5 to 2.0.
///
/// In variable fonts, this can be controlled with the `wdth` axis.
pub struct Stretch {
    value: f32,

    /// Width that is 50% of normal.
    pub const ULTRA_CONDENSED: Stretch = .{ .value = 0.5 };

    /// Width that is 62.5% of normal.
    pub const EXTRA_CONDENSED: Stretch = .{ .value = 0.625 };

    /// Width that is 75% of normal.
    pub const CONDENSED: Stretch = .{ .value = 0.75 };

    /// Width that is 87.5% of normal.
    pub const SEMI_CONDENSED: Stretch = .{ .value = 0.875 };

    /// Width that is 100% of normal.
    pub const NORMAL: Stretch = .{ .value = 1.0 };

    /// Width that is 112.5% of normal.
    pub const SEMI_EXPANDED: Stretch = .{ .value = 1.125 };

    /// Width that is 125% of normal.
    pub const EXPANDED: Stretch = .{ .value = 1.25 };

    /// Width that is 150% of normal.
    pub const EXTRA_EXPANDED: Stretch = .{ .value = 1.5 };

    /// Width that is 200% of normal.
    pub const ULTRA_EXPANDED: Stretch = .{ .value = 2.0 };

    /// Creates a new stretch attribute with the given ratio.
    pub static fn init(ratioVal: f32): Stretch {
        return Stretch { .value = ratioVal };
    }

    /// Default normal stretch (1.0).
    pub static fn defaultVal(): Stretch {
        return Stretch.NORMAL;
    }

    /// Creates a new stretch attribute from the `usWidthClass` field of OS/2.
    pub static fn fromWidthClass(widthClass: u16): Stretch {
        return switch (widthClass) {
            0, 1 => Stretch.ULTRA_CONDENSED,
            2 => Stretch.EXTRA_CONDENSED,
            3 => Stretch.CONDENSED,
            4 => Stretch.SEMI_CONDENSED,
            5 => Stretch.NORMAL,
            6 => Stretch.SEMI_EXPANDED,
            7 => Stretch.EXPANDED,
            8 => Stretch.EXTRA_EXPANDED,
            else => Stretch.ULTRA_EXPANDED,
        };
    }

    /// Creates a new stretch attribute from a percentage (e.g. 100.0 = normal).
    pub static fn fromPercentage(pct: f32): Stretch {
        return Stretch { .value = pct / 100.0 };
    }

    /// Returns the stretch attribute as a linear scaling ratio (1.0 = normal).
    pub fn ratio(): f32 {
        return _.value;
    }

    /// Returns the stretch attribute as a percentage value (`wdth` axis units).
    pub fn percentage(): f32 {
        return _.value * 100.0;
    }

    /// Returns true if this stretch equals `other`.
    pub fn eql(other: Stretch): bool {
        return _.value == other.value;
    }

    /// Returns true if this stretch is narrower than `other`.
    pub fn lessThan(other: Stretch): bool {
        return _.value < other.value;
    }

    /// Returns the nearest OpenType `usWidthClass` (1..=9).
    pub fn toWidthClass(): u16 {
        const r = _.value;
        if (r <= 0.5625) return 1;
        if (r <= 0.6875) return 2;
        if (r <= 0.8125) return 3;
        if (r <= 0.9375) return 4;
        if (r <= 1.0625) return 5;
        if (r <= 1.1875) return 6;
        if (r <= 1.375) return 7;
        if (r <= 1.75) return 8;
        return 9;
    }
}

// ============================================================================
// Style
// ============================================================================

/// Discriminant for `Style`.
pub enum StyleKind: u8 {
    normal,
    italic,
    oblique,
}

/// Visual style or 'slope' of a font.
///
/// In variable fonts, this can be controlled with the `ital`
/// and `slnt` axes for italic and oblique styles, respectively.
pub struct Style {
    kind: StyleKind,
    angle: f32?,

    pub const NORMAL: Style = .{ .kind = .normal, .angle = null };
    pub const ITALIC: Style = .{ .kind = .italic, .angle = null };

    /// Creates an oblique style with an optional angle in degrees,
    /// counter-clockwise from the vertical.
    pub static fn oblique(angleDeg: f32?): Style {
        return Style { .kind = .oblique, .angle = angleDeg };
    }

    /// Default upright style.
    pub static fn defaultVal(): Style {
        return Style.NORMAL;
    }

    /// Returns true if this style is upright/normal.
    pub fn isNormal(): bool {
        return _.kind == .normal;
    }

    /// Returns true if this style is italic.
    pub fn isItalic(): bool {
        return _.kind == .italic;
    }

    /// Returns true if this style is oblique.
    pub fn isOblique(): bool {
        return _.kind == .oblique;
    }

    /// Returns the oblique angle in degrees if this is an oblique style with an angle.
    pub fn obliqueAngle(): f32? {
        if (_.kind != .oblique) return null;
        return _.angle;
    }

    /// Exact structural equality.
    pub fn eql(other: Style): bool {
        if (_.kind != other.kind) return false;
        if (_.kind != .oblique) return true;
        if (a := _.angle) {
            if (b := other.angle) {
                return a == b;
            }
            return false;
        }
        return other.angle == null;
    }
}

// ============================================================================
// Weight
// ============================================================================

/// Visual weight class of a font, typically on a scale from 1.0 to 1000.0.
///
/// In variable fonts, this can be controlled with the `wght` axis.
pub struct Weight {
    raw: f32,

    /// Weight value of 100.
    pub const THIN: Weight = .{ .raw = 100.0 };

    /// Weight value of 200.
    pub const EXTRA_LIGHT: Weight = .{ .raw = 200.0 };

    /// Weight value of 300.
    pub const LIGHT: Weight = .{ .raw = 300.0 };

    /// Weight value of 350.
    pub const SEMI_LIGHT: Weight = .{ .raw = 350.0 };

    /// Weight value of 400.
    pub const NORMAL: Weight = .{ .raw = 400.0 };

    /// Weight value of 500.
    pub const MEDIUM: Weight = .{ .raw = 500.0 };

    /// Weight value of 600.
    pub const SEMI_BOLD: Weight = .{ .raw = 600.0 };

    /// Weight value of 700.
    pub const BOLD: Weight = .{ .raw = 700.0 };

    /// Weight value of 800.
    pub const EXTRA_BOLD: Weight = .{ .raw = 800.0 };

    /// Weight value of 900.
    pub const BLACK: Weight = .{ .raw = 900.0 };

    /// Weight value of 950.
    pub const EXTRA_BLACK: Weight = .{ .raw = 950.0 };

    /// Creates a new weight attribute with the given value.
    pub static fn init(weightVal: f32): Weight {
        return Weight { .raw = weightVal };
    }

    /// Default normal weight (400.0).
    pub static fn defaultVal(): Weight {
        return Weight.NORMAL;
    }

    /// Returns the underlying weight value.
    pub fn value(): f32 {
        return _.raw;
    }

    /// Returns true if this weight equals `other`.
    pub fn eql(other: Weight): bool {
        return _.raw == other.raw;
    }

    /// Returns true if this weight is lighter than `other`.
    pub fn lessThan(other: Weight): bool {
        return _.raw < other.raw;
    }

    /// Returns true if weight is considered bold (>= 600.0).
    pub fn isBold(): bool {
        return _.raw >= 600.0;
    }
}

// ============================================================================
// Attributes
// ============================================================================

/// Stretch, style and weight attributes of a font.
///
/// Variable fonts may contain axes that modify these attributes. The
/// `fromFont` method on this type returns values for the default instance.
///
/// Derived from `OS/2` (and `post` for oblique angle) if available;
/// otherwise retrieved from the `head` table's `macStyle` field.
pub struct Attributes {
    stretch: Stretch,
    style: Style,
    weight: Weight,

    /// Default attributes (normal stretch, normal style, normal weight).
    pub static fn defaultVal(): Attributes {
        return Attributes {
            .stretch = Stretch.NORMAL,
            .style = Style.NORMAL,
            .weight = Weight.NORMAL,
        };
    }

    /// Extracts stretch, style and weight attributes for the default instance of `font`.
    pub static fn fromFont(font: FontRef): Attributes {
        const os2Opt: Os2? = font.os2() catch null;
        if (os2 := os2Opt) {
            const postOpt: Post? = font.post() catch null;
            return Attributes.fromOs2Post(os2, postOpt);
        }
        const headOpt: Head? = font.head() catch null;
        if (head := headOpt) {
            return Attributes.fromHead(head);
        }
        return Attributes.defaultVal();
    }

    /// Extracts attributes from `OS/2` and optional `post` tables.
    pub static fn fromOs2Post(os2: Os2, postOpt: Post?): Attributes {
        const stretch = Stretch.fromWidthClass(os2.usWidthClass());
        const fsSelection = os2.fsSelection();
        let style = Style.NORMAL;
        if (fsSelection.contains(SelectionFlags.ITALIC)) {
            style = Style.ITALIC;
        } else if (fsSelection.contains(SelectionFlags.OBLIQUE)) {
            let angle: f32? = null;
            if (post := postOpt) {
                const aF32: f32 = @floatCast(post.italicAngle().toF64());
                angle = aF32;
            }
            style = Style.oblique(angle);
        }
        const weight = Weight.init(@as(f32, @floatFromInt(os2.usWeightClass())));
        return Attributes {
            .stretch = stretch,
            .style = style,
            .weight = weight,
        };
    }

    /// Extracts attributes from the `head` table's `macStyle` flags.
    pub static fn fromHead(head: Head): Attributes {
        const macStyle = head.macStyle();
        const style = if (macStyle.contains(MacStyle.ITALIC)) Style.ITALIC else Style.NORMAL;
        const weight = if (macStyle.contains(MacStyle.BOLD)) Weight.BOLD else Weight.NORMAL;
        return Attributes {
            .stretch = Stretch.NORMAL,
            .style = style,
            .weight = weight,
        };
    }

    /// Returns true if both attribute sets match exactly.
    pub fn eql(other: Attributes): bool {
        return _.stretch.eql(other.stretch) and _.style.eql(other.style) and _.weight.eql(other.weight);
    }

    /// Computes a CSS-style perceptual distance score against a target `Attributes`.
    /// Lower values indicate a closer match.
    pub fn matchDistance(target: Attributes): f32 {
        const stretchDiff = @abs(_.stretch.percentage() - target.stretch.percentage());
        const weightDiff = @abs(_.weight.value() - target.weight.value()) / 100.0;
        let styleDiff: f32 = 0.0;
        if (_.style.kind != target.style.kind) {
            if ((_.style.isItalic() and target.style.isOblique()) or
                (_.style.isOblique() and target.style.isItalic()))
            {
                styleDiff = 1.0;
            } else {
                styleDiff = 10.0;
            }
        }
        return stretchDiff * 0.5 + weightDiff * 2.0 + styleDiff * 5.0;
    }
}
