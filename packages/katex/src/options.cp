// KaTeX Options (immutable rendering state threaded through HTML/MathML builders)
// Ported from src/Options.ts
const std = @import("std");
import { Style, TEXT_STYLE, DISPLAY_STYLE } from "./style.cp";
import { FontMetrics, getGlobalMetrics } from "./fontMetrics.cp";

pub const BASE_SIZE: u8 = 6;

// Font size multipliers for sizes 1..11 (1-indexed; index 0 is unused)
pub const SIZE_MULTIPLIERS: [12]f64 = [
    0.0,
    0.5,
    0.6,
    0.7,
    0.8,
    0.9,
    1.0,
    1.2,
    1.44,
    1.728,
    2.074,
    2.488,
];

// Mapping from [size (1..11)][style.size (0=D, 1=T, 2=S, 3=SS)] -> effective size (1..11)
const SIZE_AT_STYLE: [11][4]u8 = [
    [1, 1, 1, 1],
    [2, 2, 1, 1],
    [3, 3, 1, 1],
    [4, 4, 2, 1],
    [5, 5, 2, 1],
    [6, 6, 3, 1],
    [7, 7, 4, 2],
    [8, 8, 6, 3],
    [9, 9, 7, 6],
    [10, 10, 8, 6],
    [11, 11, 10, 7],
];

pub fn sizeAtStyle(size: u8, style: Style): u8 {
    if (style.size < 2) return size;
    const clamped: usize = if (size < 1) 0 else if (size > 11) 10 else @intCast(size - 1);
    const stIdx: usize = if (style.size > 3) 3 else @intCast(style.size);
    return SIZE_AT_STYLE[clamped][stIdx];
}

pub fn getSizeMultiplier(size: u8): f64 {
    if (size >= 1 && size <= 11) return SIZE_MULTIPLIERS[size];
    return 1.0;
}

pub const SIZE_CLASS_NAMES: [12][]const u8 = [
    "",
    "size1",
    "size2",
    "size3",
    "size4",
    "size5",
    "size6",
    "size7",
    "size8",
    "size9",
    "size10",
    "size11",
];

pub const RESET_SIZE_CLASS_NAMES: [12][]const u8 = [
    "",
    "reset-size1",
    "reset-size2",
    "reset-size3",
    "reset-size4",
    "reset-size5",
    "reset-size6",
    "reset-size7",
    "reset-size8",
    "reset-size9",
    "reset-size10",
    "reset-size11",
];

pub struct Options {
    style: Style = TEXT_STYLE,
    color: ([]const u8)? = null,
    size: u8 = BASE_SIZE,
    textSize: u8 = BASE_SIZE,
    phantom: bool = false,
    font: []const u8 = "",
    fontFamily: []const u8 = "",
    fontWeight: []const u8 = "",
    fontShape: []const u8 = "",
    sizeMultiplier: f64 = 1.0,
    maxSize: f64 = 1000000.0,
    minRuleThickness: f64 = 0.04,

    pub static fn init(style: Style, maxSize: f64, minRuleThickness: f64): Options {
        return Options{
            style: style,
            size: BASE_SIZE,
            textSize: BASE_SIZE,
            sizeMultiplier: SIZE_MULTIPLIERS[BASE_SIZE],
            maxSize: maxSize,
            minRuleThickness: minRuleThickness,
        };
    }

    pub static fn forDisplay(maxSize: f64, minRuleThickness: f64): Options {
        return Options.init(DISPLAY_STYLE, maxSize, minRuleThickness);
    }

    pub static fn forText(maxSize: f64, minRuleThickness: f64): Options {
        return Options.init(TEXT_STYLE, maxSize, minRuleThickness);
    }

    fn copy(): Options {
        return Options{
            style: _.style,
            color: _.color,
            size: _.size,
            textSize: _.textSize,
            phantom: _.phantom,
            font: _.font,
            fontFamily: _.fontFamily,
            fontWeight: _.fontWeight,
            fontShape: _.fontShape,
            sizeMultiplier: _.sizeMultiplier,
            maxSize: _.maxSize,
            minRuleThickness: _.minRuleThickness,
        };
    }

    pub fn havingStyle(style: Style): Options {
        if (_.style.id == style.id) return _.copy();
        let next = _.copy();
        next.style = style;
        next.size = sizeAtStyle(_.textSize, style);
        next.sizeMultiplier = getSizeMultiplier(next.size);
        return next;
    }

    pub fn havingCrampedStyle(): Options {
        return _.havingStyle(_.style.cramp());
    }

    pub fn havingSize(size: u8): Options {
        if (_.size == size && _.textSize == size) return _.copy();
        let next = _.copy();
        next.style = _.style.text();
        next.size = size;
        next.textSize = size;
        next.sizeMultiplier = getSizeMultiplier(size);
        return next;
    }

    pub fn havingBaseStyle(style: Style): Options {
        let next = _.copy();
        next.style = style;
        const newSize = sizeAtStyle(BASE_SIZE, style);
        next.size = newSize;
        next.textSize = BASE_SIZE;
        next.sizeMultiplier = getSizeMultiplier(newSize);
        return next;
    }

    pub fn havingBaseSizing(): Options {
        const size: u8 = switch (_.style.id) {
            4, 5 => 3, // script
            6, 7 => 1, // scriptscript
            else => 6, // text/display
        };
        let next = _.copy();
        next.style = _.style.text();
        next.size = size;
        next.textSize = size;
        next.sizeMultiplier = getSizeMultiplier(size);
        return next;
    }

    pub fn withColor(color: []const u8): Options {
        let next = _.copy();
        next.color = color;
        return next;
    }

    pub fn withPhantom(): Options {
        let next = _.copy();
        next.phantom = true;
        return next;
    }

    pub fn withFont(font: []const u8): Options {
        let next = _.copy();
        next.font = font;
        return next;
    }

    pub fn withTextFontFamily(fontFamily: []const u8): Options {
        let next = _.copy();
        next.fontFamily = fontFamily;
        return next;
    }

    pub fn withTextFontWeight(fontWeight: []const u8): Options {
        let next = _.copy();
        next.fontWeight = fontWeight;
        return next;
    }

    pub fn withTextFontShape(fontShape: []const u8): Options {
        let next = _.copy();
        next.fontShape = fontShape;
        return next;
    }

    /// Returns the two sizing CSS classes ["sizing", "reset-sizeX", "sizeY"] if size changed.
    pub fn hasSizeChange(baseOptions: Options): bool {
        return baseOptions.size != _.size;
    }

    pub fn resetSizeClass(baseOptions: Options): []const u8 {
        if (baseOptions.size >= 1 && baseOptions.size <= 11) {
            return RESET_SIZE_CLASS_NAMES[baseOptions.size];
        }
        return "reset-size6";
    }

    pub fn sizeClass(): []const u8 {
        if (_.size >= 1 && _.size <= 11) {
            return SIZE_CLASS_NAMES[_.size];
        }
        return "size6";
    }

    pub fn fontMetrics(): FontMetrics {
        return getGlobalMetrics(_.size);
    }

    pub fn getColor(): ([]const u8)? {
        if (_.phantom) return "transparent";
        return _.color;
    }
}
