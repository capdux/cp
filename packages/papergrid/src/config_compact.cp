// Configuration for `CompactGrid`.
// Ported from `papergrid/src/config/compact/mod.rs`.

const std = @import("std");
import { ANSIStr } from "./ansi.cp";
import {
    AlignmentHorizontal,
    BordersAnsiStr,
    BordersChar,
    Indent,
    SidesAnsiStr,
    SidesIndent,
} from "./config_types.cp";

/// Compact grid configuration (copyable, stack-allocated, no dynamic maps).
/// Mirrors `papergrid::config::compact::CompactConfig`.
pub struct CompactConfig {
    pub borders: BordersChar = BordersChar.empty(),
    pub border_colors: BordersAnsiStr = BordersAnsiStr.empty(),
    pub margin: SidesIndent = SidesIndent.zero(),
    pub margin_color: SidesAnsiStr = SidesAnsiStr.empty(),
    pub padding: SidesIndent = SidesIndent.init(
        Indent.spaced(1),
        Indent.spaced(1),
        Indent.zero(),
        Indent.zero(),
    ),
    pub padding_color: SidesAnsiStr = SidesAnsiStr.empty(),
    pub halignment: AlignmentHorizontal = AlignmentHorizontal.Left,

    /// Constructs a standard `CompactConfig` with 1-space left/right padding and left alignment.
    pub static fn init(): CompactConfig {
        return CompactConfig {};
    }

    /// Alias for `init()`, matching `CompactConfig::default()`.
    pub static fn default(): CompactConfig {
        return CompactConfig {};
    }

    /// Sets grid margins (builder style, returns updated copy).
    pub fn setMargin(margin: SidesIndent): CompactConfig {
        return CompactConfig {
            borders: _.borders,
            border_colors: _.border_colors,
            margin: margin,
            margin_color: _.margin_color,
            padding: _.padding,
            padding_color: _.padding_color,
            halignment: _.halignment,
        };
    }

    /// Sets grid margins in place.
    pub fn setMarginMut(*_, margin: SidesIndent) {
        _.margin = margin;
    }

    /// Returns the grid margin settings.
    pub fn getMargin(): SidesIndent {
        return _.margin;
    }

    /// Sets the grid borders (builder style).
    pub fn setBorders(borders: BordersChar): CompactConfig {
        return CompactConfig {
            borders: borders,
            border_colors: _.border_colors,
            margin: _.margin,
            margin_color: _.margin_color,
            padding: _.padding,
            padding_color: _.padding_color,
            halignment: _.halignment,
        };
    }

    /// Sets the grid borders in place.
    pub fn setBordersMut(*_, borders: BordersChar) {
        _.borders = borders;
    }

    /// Returns the current borders structure.
    pub fn getBorders(): BordersChar {
        return _.borders;
    }

    /// Sets the border colors (builder style).
    pub fn setBordersColor(borders: BordersAnsiStr): CompactConfig {
        return CompactConfig {
            borders: _.borders,
            border_colors: borders,
            margin: _.margin,
            margin_color: _.margin_color,
            padding: _.padding,
            padding_color: _.padding_color,
            halignment: _.halignment,
        };
    }

    /// Sets the border colors in place.
    pub fn setBordersColorMut(*_, borders: BordersAnsiStr) {
        _.border_colors = borders;
    }

    /// Returns the current border colors structure.
    pub fn getBordersColor(): BordersAnsiStr {
        return _.border_colors;
    }

    /// Sets cell padding (builder style).
    pub fn setPadding(padding: SidesIndent): CompactConfig {
        return CompactConfig {
            borders: _.borders,
            border_colors: _.border_colors,
            margin: _.margin,
            margin_color: _.margin_color,
            padding: padding,
            padding_color: _.padding_color,
            halignment: _.halignment,
        };
    }

    /// Sets cell padding in place.
    pub fn setPaddingMut(*_, padding: SidesIndent) {
        _.padding = padding;
    }

    /// Returns cell padding settings.
    pub fn getPadding(): SidesIndent {
        return _.padding;
    }

    /// Sets horizontal alignment (builder style).
    pub fn setAlignmentHorizontal(alignment: AlignmentHorizontal): CompactConfig {
        return CompactConfig {
            borders: _.borders,
            border_colors: _.border_colors,
            margin: _.margin,
            margin_color: _.margin_color,
            padding: _.padding,
            padding_color: _.padding_color,
            halignment: alignment,
        };
    }

    /// Sets horizontal alignment in place.
    pub fn setAlignmentHorizontalMut(*_, alignment: AlignmentHorizontal) {
        _.halignment = alignment;
    }

    /// Returns horizontal alignment.
    pub fn getAlignmentHorizontal(): AlignmentHorizontal {
        return _.halignment;
    }

    /// Sets margin colors (builder style).
    pub fn setMarginColor(color: SidesAnsiStr): CompactConfig {
        return CompactConfig {
            borders: _.borders,
            border_colors: _.border_colors,
            margin: _.margin,
            margin_color: color,
            padding: _.padding,
            padding_color: _.padding_color,
            halignment: _.halignment,
        };
    }

    /// Sets margin colors in place.
    pub fn setMarginColorMut(*_, color: SidesAnsiStr) {
        _.margin_color = color;
    }

    /// Returns margin colors.
    pub fn getMarginColor(): SidesAnsiStr {
        return _.margin_color;
    }

    /// Sets padding colors (builder style).
    pub fn setPaddingColor(color: SidesAnsiStr): CompactConfig {
        return CompactConfig {
            borders: _.borders,
            border_colors: _.border_colors,
            margin: _.margin,
            margin_color: _.margin_color,
            padding: _.padding,
            padding_color: color,
            halignment: _.halignment,
        };
    }

    /// Sets padding colors in place.
    pub fn setPaddingColorMut(*_, color: SidesAnsiStr) {
        _.padding_color = color;
    }

    /// Returns padding colors.
    pub fn getPaddingColor(): SidesAnsiStr {
        return _.padding_color;
    }

    /// Equality comparison between two `CompactConfig` values.
    pub fn eql(other: CompactConfig): bool {
        return _.halignment == other.halignment &&
            _.margin.eql(other.margin) &&
            _.padding.eql(other.padding) &&
            _.margin_color.eql(other.margin_color) &&
            _.padding_color.eql(other.padding_color) &&
            bordersCharEql(_.borders, other.borders) &&
            bordersAnsiStrEql(_.border_colors, other.border_colors);
    }
}

fn optCharEql(a: u21?, b: u21?): bool {
    if (av := a) {
        if (bv := b) {
            return av == bv;
        }
        return false;
    }
    return b == null;
}

fn optAnsiStrEql(a: ANSIStr?, b: ANSIStr?): bool {
    if (av := a) {
        if (bv := b) {
            return av.eql(bv);
        }
        return false;
    }
    return b == null;
}

fn bordersCharEql(a: BordersChar, b: BordersChar): bool {
    return optCharEql(a.top, b.top) &&
        optCharEql(a.top_left, b.top_left) &&
        optCharEql(a.top_right, b.top_right) &&
        optCharEql(a.top_intersection, b.top_intersection) &&
        optCharEql(a.bottom, b.bottom) &&
        optCharEql(a.bottom_left, b.bottom_left) &&
        optCharEql(a.bottom_right, b.bottom_right) &&
        optCharEql(a.bottom_intersection, b.bottom_intersection) &&
        optCharEql(a.horizontal, b.horizontal) &&
        optCharEql(a.vertical, b.vertical) &&
        optCharEql(a.intersection, b.intersection) &&
        optCharEql(a.left, b.left) &&
        optCharEql(a.left_intersection, b.left_intersection) &&
        optCharEql(a.right, b.right) &&
        optCharEql(a.right_intersection, b.right_intersection);
}

fn bordersAnsiStrEql(a: BordersAnsiStr, b: BordersAnsiStr): bool {
    return optAnsiStrEql(a.top, b.top) &&
        optAnsiStrEql(a.top_left, b.top_left) &&
        optAnsiStrEql(a.top_right, b.top_right) &&
        optAnsiStrEql(a.top_intersection, b.top_intersection) &&
        optAnsiStrEql(a.bottom, b.bottom) &&
        optAnsiStrEql(a.bottom_left, b.bottom_left) &&
        optAnsiStrEql(a.bottom_right, b.bottom_right) &&
        optAnsiStrEql(a.bottom_intersection, b.bottom_intersection) &&
        optAnsiStrEql(a.horizontal, b.horizontal) &&
        optAnsiStrEql(a.vertical, b.vertical) &&
        optAnsiStrEql(a.intersection, b.intersection) &&
        optAnsiStrEql(a.left, b.left) &&
        optAnsiStrEql(a.left_intersection, b.left_intersection) &&
        optAnsiStrEql(a.right, b.right) &&
        optAnsiStrEql(a.right_intersection, b.right_intersection);
}
