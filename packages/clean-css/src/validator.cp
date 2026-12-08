// clean-css/src/validator.cp — CSS value, keyword, unit, color & function validator (mirrors lib/optimizer/validator.js)
import { isSpace, isAlpha, isDigit, isAlnum, isHexDigit, strEq, eqIgnoreCase, startsWith, endsWith, trim } from "cap:ascii";
import {
    startsWithIgnoreCase,
    endsWithIgnoreCase,
    inStringListIgnoreCase,
    containsByte,
    parseFloatStrict,
    extractVendorPrefix,
    hasVendorPrefix,
    stripVendorPrefix,
} from "./utils.cp";
import { Compatibility } from "./options.cp";
const std = @import("std");

// ---------------------------------------------------------------------------
// CSS Keyword Tables (mirrors Keywords in lib/optimizer/validator.js)
// ---------------------------------------------------------------------------
pub const KW_GLOBAL: [4]string = ["inherit", "initial", "unset", "revert"];

pub const KW_STYLE: [11]string = [
    "auto", "dashed", "dotted", "double", "groove",
    "hidden", "inset", "none", "outset", "ridge", "solid",
];

pub const KW_TIMING_FUNCTION: [7]string = [
    "ease", "ease-in", "ease-in-out", "ease-out",
    "linear", "step-end", "step-start",
];

pub const KW_ANIMATION_DIRECTION: [4]string = [
    "alternate", "alternate-reverse", "normal", "reverse",
];

pub const KW_ANIMATION_FILL_MODE: [4]string = [
    "backwards", "both", "forwards", "none",
];

pub const KW_ANIMATION_ITERATION_COUNT: [1]string = ["infinite"];
pub const KW_ANIMATION_NAME: [1]string = ["none"];
pub const KW_ANIMATION_PLAY_STATE: [2]string = ["paused", "running"];

pub const KW_BACKGROUND_ATTACHMENT: [4]string = [
    "fixed", "inherit", "local", "scroll",
];

pub const KW_BACKGROUND_CLIP: [5]string = [
    "border-box", "content-box", "inherit", "padding-box", "text",
];

pub const KW_BACKGROUND_ORIGIN: [4]string = [
    "border-box", "content-box", "inherit", "padding-box",
];

pub const KW_BACKGROUND_POSITION: [5]string = [
    "bottom", "center", "left", "right", "top",
];

pub const KW_BACKGROUND_REPEAT: [7]string = [
    "no-repeat", "inherit", "repeat", "repeat-x", "repeat-y", "round", "space",
];

pub const KW_BACKGROUND_SIZE: [3]string = ["auto", "cover", "contain"];

pub const KW_BORDER_COLLAPSE: [3]string = ["collapse", "inherit", "separate"];
pub const KW_CLEAR: [4]string = ["both", "left", "none", "right"];
pub const KW_COLOR: [2]string = ["transparent", "currentcolor"];

pub const KW_CURSOR: [23]string = [
    "all-scroll", "auto", "col-resize", "crosshair", "default",
    "e-resize", "help", "move", "n-resize", "ne-resize",
    "no-drop", "not-allowed", "nw-resize", "pointer", "progress",
    "row-resize", "s-resize", "se-resize", "sw-resize", "text",
    "vertical-text", "w-resize", "wait",
];

pub const KW_DISPLAY: [21]string = [
    "block", "inline", "inline-block", "inline-table", "list-item",
    "none", "table", "table-caption", "table-cell", "table-column",
    "table-column-group", "table-footer-group", "table-header-group",
    "table-row", "table-row-group", "flex", "inline-flex", "grid",
    "inline-grid", "contents", "flow-root",
];

pub const KW_FLOAT: [3]string = ["left", "none", "right"];

pub const KW_FONT_SIZE: [9]string = [
    "xx-small", "x-small", "small", "medium", "large",
    "x-large", "xx-large", "smaller", "larger",
];

pub const KW_FONT_STRETCH: [9]string = [
    "condensed", "expanded", "extra-condensed", "extra-expanded",
    "normal", "semi-condensed", "semi-expanded", "ultra-condensed", "ultra-expanded",
];

pub const KW_FONT_STYLE: [3]string = ["italic", "normal", "oblique"];
pub const KW_FONT_VARIANT: [2]string = ["normal", "small-caps"];
pub const KW_FONT_WEIGHT: [4]string = ["bold", "bolder", "lighter", "normal"];

pub const KW_LIST_STYLE_POSITION: [2]string = ["inside", "outside"];

pub const KW_LIST_STYLE_TYPE: [17]string = [
    "armenian", "circle", "cjk-ideographic", "decimal", "decimal-leading-zero",
    "disc", "georgian", "hebrew", "hiragana", "hiragana-iroha",
    "katakana", "katakana-iroha", "lower-alpha", "lower-greek", "lower-latin",
    "lower-roman", "none",
];

pub const KW_LIST_STYLE_TYPE_EXTRA: [4]string = [
    "square", "upper-alpha", "upper-latin", "upper-roman",
];

pub const KW_OVERFLOW: [5]string = ["auto", "hidden", "scroll", "visible", "clip"];
pub const KW_POSITION: [5]string = ["absolute", "fixed", "relative", "static", "sticky"];
pub const KW_TEXT_ALIGN: [6]string = ["center", "justify", "left", "right", "start", "end"];
pub const KW_TEXT_DECORATION: [4]string = ["line-through", "none", "overline", "underline"];
pub const KW_TEXT_OVERFLOW: [2]string = ["clip", "ellipsis"];

pub const KW_VERTICAL_ALIGN: [8]string = [
    "baseline", "bottom", "middle", "sub", "super", "text-bottom", "text-top", "top",
];

pub const KW_VISIBILITY: [3]string = ["collapse", "hidden", "visible"];

pub const KW_WHITE_SPACE: [6]string = [
    "normal", "nowrap", "pre", "pre-line", "pre-wrap", "break-spaces",
];

pub const KW_WIDTH: [4]string = ["auto", "medium", "thick", "thin"];
pub const KW_BORDER_WIDTH: [3]string = ["medium", "thick", "thin"];

pub const CSS_LENGTH_UNITS: [16]string = [
    "%", "ch", "cm", "em", "ex", "in", "mm", "pc",
    "pt", "px", "q", "rem", "vh", "vm", "vmax", "vmin",
];

pub const CSS_EXTRA_UNITS: [6]string = [
    "vw", "dvh", "dvw", "svh", "svw", "lvh",
];

pub const CSS_TIME_UNITS: [2]string = ["ms", "s"];
pub const CSS_ANGLE_UNITS: [4]string = ["deg", "grad", "rad", "turn"];

// ---------------------------------------------------------------------------
// Validator struct (mirrors lib/optimizer/validator.js)
// ---------------------------------------------------------------------------
pub struct Validator {
    pub compatibility: Compatibility = Compatibility{},

    pub static fn init(compat: Compatibility): Validator {
        return Validator{ compatibility: compat };
    }

    pub fn isGlobal(value: string): bool {
        return inStringListIgnoreCase(value, KW_GLOBAL[0..]);
    }

    pub fn isKeyword(prop_group: string, value: string): bool {
        if (strEq(prop_group, "^")) return _.isGlobal(value);
        if (strEq(prop_group, "*-style")) return inStringListIgnoreCase(value, KW_STYLE[0..]);
        if (strEq(prop_group, "*-timing-function")) return inStringListIgnoreCase(value, KW_TIMING_FUNCTION[0..]);
        if (strEq(prop_group, "animation-direction")) return inStringListIgnoreCase(value, KW_ANIMATION_DIRECTION[0..]);
        if (strEq(prop_group, "animation-fill-mode")) return inStringListIgnoreCase(value, KW_ANIMATION_FILL_MODE[0..]);
        if (strEq(prop_group, "animation-iteration-count")) return inStringListIgnoreCase(value, KW_ANIMATION_ITERATION_COUNT[0..]);
        if (strEq(prop_group, "animation-name")) return inStringListIgnoreCase(value, KW_ANIMATION_NAME[0..]);
        if (strEq(prop_group, "animation-play-state")) return inStringListIgnoreCase(value, KW_ANIMATION_PLAY_STATE[0..]);
        if (strEq(prop_group, "background-attachment")) return inStringListIgnoreCase(value, KW_BACKGROUND_ATTACHMENT[0..]);
        if (strEq(prop_group, "background-clip")) return inStringListIgnoreCase(value, KW_BACKGROUND_CLIP[0..]);
        if (strEq(prop_group, "background-origin")) return inStringListIgnoreCase(value, KW_BACKGROUND_ORIGIN[0..]);
        if (strEq(prop_group, "background-position")) return inStringListIgnoreCase(value, KW_BACKGROUND_POSITION[0..]);
        if (strEq(prop_group, "background-repeat")) return inStringListIgnoreCase(value, KW_BACKGROUND_REPEAT[0..]);
        if (strEq(prop_group, "background-size")) return inStringListIgnoreCase(value, KW_BACKGROUND_SIZE[0..]);
        if (strEq(prop_group, "border-collapse")) return inStringListIgnoreCase(value, KW_BORDER_COLLAPSE[0..]);
        if (strEq(prop_group, "clear")) return inStringListIgnoreCase(value, KW_CLEAR[0..]);
        if (strEq(prop_group, "color")) return inStringListIgnoreCase(value, KW_COLOR[0..]);
        if (strEq(prop_group, "cursor")) return inStringListIgnoreCase(value, KW_CURSOR[0..]);
        if (strEq(prop_group, "display")) return inStringListIgnoreCase(value, KW_DISPLAY[0..]);
        if (strEq(prop_group, "float")) return inStringListIgnoreCase(value, KW_FLOAT[0..]);
        if (strEq(prop_group, "font-size")) return inStringListIgnoreCase(value, KW_FONT_SIZE[0..]);
        if (strEq(prop_group, "font-stretch")) return inStringListIgnoreCase(value, KW_FONT_STRETCH[0..]);
        if (strEq(prop_group, "font-style")) return inStringListIgnoreCase(value, KW_FONT_STYLE[0..]);
        if (strEq(prop_group, "font-variant")) return inStringListIgnoreCase(value, KW_FONT_VARIANT[0..]);
        if (strEq(prop_group, "font-weight")) return inStringListIgnoreCase(value, KW_FONT_WEIGHT[0..]);
        if (strEq(prop_group, "list-style-position")) return inStringListIgnoreCase(value, KW_LIST_STYLE_POSITION[0..]);
        if (strEq(prop_group, "list-style-type")) {
            return inStringListIgnoreCase(value, KW_LIST_STYLE_TYPE[0..])
                || inStringListIgnoreCase(value, KW_LIST_STYLE_TYPE_EXTRA[0..]);
        }
        if (strEq(prop_group, "overflow")) return inStringListIgnoreCase(value, KW_OVERFLOW[0..]);
        if (strEq(prop_group, "position")) return inStringListIgnoreCase(value, KW_POSITION[0..]);
        if (strEq(prop_group, "text-align")) return inStringListIgnoreCase(value, KW_TEXT_ALIGN[0..]);
        if (strEq(prop_group, "text-decoration")) return inStringListIgnoreCase(value, KW_TEXT_DECORATION[0..]);
        if (strEq(prop_group, "text-overflow")) return inStringListIgnoreCase(value, KW_TEXT_OVERFLOW[0..]);
        if (strEq(prop_group, "vertical-align")) return inStringListIgnoreCase(value, KW_VERTICAL_ALIGN[0..]);
        if (strEq(prop_group, "visibility")) return inStringListIgnoreCase(value, KW_VISIBILITY[0..]);
        if (strEq(prop_group, "white-space")) return inStringListIgnoreCase(value, KW_WHITE_SPACE[0..]);
        if (strEq(prop_group, "width")) return inStringListIgnoreCase(value, KW_WIDTH[0..]);
        if (strEq(prop_group, "border-width")) return inStringListIgnoreCase(value, KW_BORDER_WIDTH[0..]);
        return false;
    }

    pub fn isUrl(value: string): bool {
        let t = trim(value);
        return startsWithIgnoreCase(t, "url(") && t.len >= 5 && t[t.len - 1] == ')';
    }

    pub fn isVariable(value: string): bool {
        let t = trim(value);
        return startsWithIgnoreCase(t, "var(--") && t.len >= 8 && t[t.len - 1] == ')';
    }

    pub fn isDynamicUnit(value: string): bool {
        let t = trim(value);
        if (t.len < 6 || t[t.len - 1] != ')') return false;
        return startsWithIgnoreCase(t, "calc(")
            || startsWithIgnoreCase(t, "-webkit-calc(")
            || startsWithIgnoreCase(t, "-moz-calc(")
            || startsWithIgnoreCase(t, "min(")
            || startsWithIgnoreCase(t, "max(")
            || startsWithIgnoreCase(t, "clamp(");
    }

    pub fn isFunction(value: string): bool {
        let t = trim(value);
        if (t.len < 3 || t[t.len - 1] != ')') return false;
        let i: usize = 0;
        while (i < t.len && t[i] != '(') {
            let ch = t[i];
            if (!isAlnum(ch) && ch != '-' && ch != '_') return false;
            i += 1;
        }
        return i > 0 && i < t.len && t[i] == '(';
    }

    pub fn isPrefixed(value: string): bool {
        return hasVendorPrefix(value);
    }

    pub fn isIdentifier(value: string): bool {
        if (value.len == 0) return false;
        let i: usize = 0;
        if (value[0] == '-') {
            if (value.len < 2) return false;
            i = 1;
        }
        if (!isAlpha(value[i]) && value[i] != '_' && value[i] != '-') return false;
        i += 1;
        while (i < value.len) {
            let ch = value[i];
            if (!isAlnum(ch) && ch != '-' && ch != '_') return false;
            i += 1;
        }
        return true;
    }

    pub fn isQuotedText(value: string): bool {
        if (value.len < 2) return false;
        return (value[0] == '"' && value[value.len - 1] == '"')
            || (value[0] == '\'' && value[value.len - 1] == '\'');
    }

    pub fn isHexColor(value: string): bool {
        if (value.len != 4 && value.len != 5 && value.len != 7 && value.len != 9) return false;
        if (value[0] != '#') return false;
        if ((value.len == 5 || value.len == 9) && !_.compatibility.colors.hex_alpha) {
            // Still valid CSS4 hex alpha; return true for parsing, gated when optimizing
        }
        let i: usize = 1;
        while (i < value.len) {
            if (!isHexDigit(value[i])) return false;
            i += 1;
        }
        return true;
    }

    pub fn isRgbColor(value: string): bool {
        let t = trim(value);
        if (t.len < 9 || t[t.len - 1] != ')') return false;
        return startsWithIgnoreCase(t, "rgb(") || startsWithIgnoreCase(t, "rgba(");
    }

    pub fn isHslColor(value: string): bool {
        let t = trim(value);
        if (t.len < 9 || t[t.len - 1] != ')') return false;
        return startsWithIgnoreCase(t, "hsl(") || startsWithIgnoreCase(t, "hsla(");
    }

    pub fn isColorFunction(value: string): bool {
        return _.isRgbColor(value) || _.isHslColor(value);
    }

    pub fn isNamedColor(value: string): bool {
        if (value.len < 3 || value.len > 20) return false;
        let i: usize = 0;
        while (i < value.len) {
            if (!isAlpha(value[i])) return false;
            i += 1;
        }
        return isKnownNamedColor(value);
    }

    pub fn isColor(value: string): bool {
        return !eqIgnoreCase(value, "auto")
            && (eqIgnoreCase(value, "transparent")
                || eqIgnoreCase(value, "currentcolor")
                || _.isHexColor(value)
                || _.isColorFunction(value)
                || _.isNamedColor(value));
    }

    pub fn isImage(value: string): bool {
        return eqIgnoreCase(value, "none")
            || _.isUrl(value)
            || startsWithIgnoreCase(value, "linear-gradient(")
            || startsWithIgnoreCase(value, "radial-gradient(")
            || startsWithIgnoreCase(value, "repeating-linear-gradient(")
            || startsWithIgnoreCase(value, "repeating-radial-gradient(")
            || startsWithIgnoreCase(value, "conic-gradient(")
            || startsWithIgnoreCase(value, "-webkit-linear-gradient(")
            || startsWithIgnoreCase(value, "-moz-linear-gradient(")
            || startsWithIgnoreCase(value, "-o-linear-gradient(")
            || startsWithIgnoreCase(value, "image-set(");
    }

    pub fn isNumber(value: string): bool {
        return parseNumericPart(value).is_pure_number;
    }

    pub fn isPositiveNumber(value: string): bool {
        let p = parseNumericPart(value);
        if (!p.is_pure_number) return false;
        if (v := parseFloatStrict(value)) {
            return v >= 0.0;
        }
        return false;
    }

    pub fn isInteger(value: string): bool {
        if (value.len == 0) return false;
        let i: usize = 0;
        if (value[0] == '+' || value[0] == '-') {
            if (value.len == 1) return false;
            i = 1;
        }
        while (i < value.len) {
            if (!isDigit(value[i])) return false;
            i += 1;
        }
        return true;
    }

    pub fn isZero(value: string): bool {
        let p = parseNumericPart(value);
        if (!p.valid) return false;
        if (v := parseFloatStrict(p.num_str)) {
            return v == 0.0;
        }
        return false;
    }

    pub fn isUnit(value: string): bool {
        if (_.isDynamicUnit(value)) return true;
        let p = parseNumericPart(value);
        if (!p.valid) return false;
        if (p.unit_str.len == 0) {
            return _.isZero(value);
        }
        if (inStringListIgnoreCase(p.unit_str, CSS_LENGTH_UNITS[0..])
            || inStringListIgnoreCase(p.unit_str, CSS_EXTRA_UNITS[0..]))
        {
            return _.compatibility.isUnitSupported(p.unit_str);
        }
        if (eqIgnoreCase(p.unit_str, "rpx") && _.compatibility.custom_units.rpx) {
            return true;
        }
        return false;
    }

    pub fn isUnitWithoutGlobal(value: string): bool {
        return !_.isGlobal(value) && _.isUnit(value);
    }

    pub fn isTime(value: string): bool {
        let p = parseNumericPart(value);
        if (!p.valid || p.unit_str.len == 0) return false;
        return inStringListIgnoreCase(p.unit_str, CSS_TIME_UNITS[0..]);
    }

    pub fn isAngle(value: string): bool {
        let p = parseNumericPart(value);
        if (!p.valid || p.unit_str.len == 0) return false;
        return inStringListIgnoreCase(p.unit_str, CSS_ANGLE_UNITS[0..]);
    }

    pub fn isTimingFunction(value: string): bool {
        return _.isKeyword("*-timing-function", value)
            || startsWithIgnoreCase(value, "cubic-bezier(")
            || startsWithIgnoreCase(value, "steps(");
    }

    pub fn isWidth(value: string): bool {
        return _.isUnit(value) || _.isKeyword("width", value);
    }

    pub fn isBorderWidth(value: string): bool {
        return _.isUnit(value) || _.isKeyword("border-width", value);
    }

    pub fn isStyle(value: string): bool {
        return _.isKeyword("*-style", value);
    }

    pub fn isZIndex(value: string): bool {
        return eqIgnoreCase(value, "auto") || _.isInteger(value);
    }

    pub fn isBackgroundAttachment(value: string): bool {
        return _.isKeyword("background-attachment", value);
    }

    pub fn isBackgroundClip(value: string): bool {
        return _.isKeyword("background-clip", value);
    }

    pub fn isBackgroundOrigin(value: string): bool {
        return _.isKeyword("background-origin", value);
    }

    pub fn isBackgroundPosition(value: string): bool {
        return _.isKeyword("background-position", value) || _.isUnit(value);
    }

    pub fn isBackgroundRepeat(value: string): bool {
        return _.isKeyword("background-repeat", value);
    }

    pub fn isBackgroundSize(value: string): bool {
        return _.isKeyword("background-size", value) || _.isUnit(value);
    }

    pub fn isFontSize(value: string): bool {
        return _.isUnit(value) || _.isKeyword("font-size", value);
    }

    pub fn isFontStretch(value: string): bool {
        return _.isKeyword("font-stretch", value);
    }

    pub fn isFontStyle(value: string): bool {
        return _.isKeyword("font-style", value);
    }

    pub fn isFontVariant(value: string): bool {
        return _.isKeyword("font-variant", value);
    }

    pub fn isFontWeight(value: string): bool {
        if (_.isKeyword("font-weight", value)) return true;
        if (strEq(value, "100") || strEq(value, "200") || strEq(value, "300")
            || strEq(value, "400") || strEq(value, "500") || strEq(value, "600")
            || strEq(value, "700") || strEq(value, "800") || strEq(value, "900"))
        {
            return true;
        }
        return false;
    }

    pub fn isLineHeight(value: string): bool {
        return eqIgnoreCase(value, "normal") || _.isNumber(value) || _.isUnit(value);
    }

    pub fn isListStylePosition(value: string): bool {
        return _.isKeyword("list-style-position", value);
    }

    pub fn isListStyleType(value: string): bool {
        return _.isKeyword("list-style-type", value);
    }

    pub fn isAnimationDirection(value: string): bool {
        return _.isKeyword("animation-direction", value);
    }

    pub fn isAnimationFillMode(value: string): bool {
        return _.isKeyword("animation-fill-mode", value);
    }

    pub fn isAnimationIterationCount(value: string): bool {
        return _.isKeyword("animation-iteration-count", value) || _.isPositiveNumber(value);
    }

    pub fn isAnimationPlayState(value: string): bool {
        return _.isKeyword("animation-play-state", value);
    }

    pub fn isAnimationName(value: string): bool {
        return _.isKeyword("animation-name", value) || _.isIdentifier(value);
    }

    pub fn isTransitionProperty(value: string): bool {
        return eqIgnoreCase(value, "all") || eqIgnoreCase(value, "none") || _.isIdentifier(value);
    }

    pub fn isOutlineColor(value: string): bool {
        return eqIgnoreCase(value, "invert") || _.isColor(value);
    }

    pub fn isUnusedPercentage(value: string): bool {
        return strEq(value, "0%");
    }

    pub fn isHack(value: string): bool {
        if (value.len == 0) return false;
        if (endsWith(value, "\\9") || endsWith(value, "\\0")) return true;
        if (endsWithIgnoreCase(value, "!ie")) return true;
        return false;
    }

    pub fn areSameFunction(a: string, b: string): bool {
        if (!_.isFunction(a) || !_.isFunction(b)) return false;
        let pa: usize = 0;
        while (pa < a.len && a[pa] != '(') pa += 1;
        let pb: usize = 0;
        while (pb < b.len && b[pb] != '(') pb += 1;
        return eqIgnoreCase(a[0..pa], b[0..pb]);
    }
}

// ---------------------------------------------------------------------------
// Numeric + Unit splitter helper
// ---------------------------------------------------------------------------
pub struct NumericParts {
    pub valid: bool = false,
    pub is_pure_number: bool = false,
    pub num_str: string = "",
    pub unit_str: string = "",
}

pub fn parseNumericPart(value: string): NumericParts {
    let t = trim(value);
    if (t.len == 0) return NumericParts{};

    let i: usize = 0;
    if (t[i] == '+' || t[i] == '-') {
        i += 1;
    }
    let has_digit = false;
    let has_dot = false;
    while (i < t.len) {
        let ch = t[i];
        if (isDigit(ch)) {
            has_digit = true;
            i += 1;
        } else if (ch == '.' && !has_dot) {
            has_dot = true;
            i += 1;
        } else {
            break;
        }
    }
    if (!has_digit) return NumericParts{};

    let num_str = t[0..i];
    let unit_str = t[i..];
    return NumericParts{
        valid: true,
        is_pure_number: unit_str.len == 0,
        num_str: num_str,
        unit_str: unit_str,
    };
}

// ---------------------------------------------------------------------------
// Standard CSS Named Colors Table (148 W3C CSS4 named colors)
// ---------------------------------------------------------------------------
pub const NAMED_COLORS: [148]string = [
    "aliceblue", "antiquewhite", "aqua", "aquamarine", "azure",
    "beige", "bisque", "black", "blanchedalmond", "blue",
    "blueviolet", "brown", "burlywood", "cadetblue", "chartreuse",
    "chocolate", "coral", "cornflowerblue", "cornsilk", "crimson",
    "cyan", "darkblue", "darkcyan", "darkgoldenrod", "darkgray",
    "darkgreen", "darkgrey", "darkkhaki", "darkmagenta", "darkolivegreen",
    "darkorange", "darkorchid", "darkred", "darksalmon", "darkseagreen",
    "darkslateblue", "darkslategray", "darkslategrey", "darkturquoise", "darkviolet",
    "deeppink", "deepskyblue", "dimgray", "dimgrey", "dodgerblue",
    "firebrick", "floralwhite", "forestgreen", "fuchsia", "gainsboro",
    "ghostwhite", "gold", "goldenrod", "gray", "green",
    "greenyellow", "grey", "honeydew", "hotpink", "indianred",
    "indigo", "ivory", "khaki", "lavender", "lavenderblush",
    "lawngreen", "lemonchiffon", "lightblue", "lightcoral", "lightcyan",
    "lightgoldenrodyellow", "lightgray", "lightgreen", "lightgrey", "lightpink",
    "lightsalmon", "lightseagreen", "lightskyblue", "lightslategray", "lightslategrey",
    "lightsteelblue", "lightyellow", "lime", "limegreen", "linen",
    "magenta", "maroon", "mediumaquamarine", "mediumblue", "mediumorchid",
    "mediumpurple", "mediumseagreen", "mediumslateblue", "mediumspringgreen", "mediumturquoise",
    "mediumvioletred", "midnightblue", "mintcream", "mistyrose", "moccasin",
    "navajowhite", "navy", "oldlace", "olive", "olivedrab",
    "orange", "orangered", "orchid", "palegoldenrod", "palegreen",
    "paleturquoise", "palevioletred", "papayawhip", "peachpuff", "peru",
    "pink", "plum", "powderblue", "purple", "rebeccapurple",
    "red", "rosybrown", "royalblue", "saddlebrown", "salmon",
    "sandybrown", "seagreen", "seashell", "sienna", "silver",
    "skyblue", "slateblue", "slategray", "slategrey", "snow",
    "springgreen", "steelblue", "tan", "teal", "thistle",
    "tomato", "turquoise", "violet", "wheat", "white",
    "whitesmoke", "yellow", "yellowgreen",
];

pub fn isKnownNamedColor(name: string): bool {
    return inStringListIgnoreCase(name, NAMED_COLORS[0..]);
}
