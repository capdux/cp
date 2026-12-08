// clean-css/src/configuration.cp — CSS shorthand/longhand property descriptors & compatibility rules
// Mirrors lib/optimizer/configuration.js and lib/optimizer/configuration/properties/understandable.js
import { strEq, eqIgnoreCase, startsWith } from "cap:ascii";
import { inStringList, extractVendorPrefix, stripVendorPrefix } from "./utils.cp";
import { Validator } from "./validator.cp";
const std = @import("std");

// ---------------------------------------------------------------------------
// BreakUp / Restore / CanOverride strategy tags
// ---------------------------------------------------------------------------
pub enum BreakUpStrategy {
    None,
    Animation,
    Background,
    Border,
    BorderRadius,
    FourValues,
    Font,
    ListStyle,
    Multiplex,
    Outline,
    Transition,
    TwoValues,
}

pub enum RestoreStrategy {
    None,
    Animation,
    Background,
    BorderRadius,
    FourValues,
    Font,
    Multiplex,
    WithoutDefaults,
    TwoValues,
}

pub enum OverrideStrategy {
    Always,
    Color,
    Image,
    Property,
    SameFunctionOrValue,
    SameValue,
    Style,
    TextShadow,
    Time,
    Unit,
    UnitOrKeyword,
    Unused,
    ZIndex,
    AnimationDirection,
    AnimationFillMode,
    AnimationIterationCount,
    AnimationName,
    AnimationPlayState,
    TimingFunction,
    BackgroundAttachment,
    BackgroundClip,
    BackgroundOrigin,
    BackgroundPosition,
    BackgroundRepeat,
    BackgroundSize,
    FontStretch,
    FontStyle,
    FontVariant,
    FontWeight,
    LineHeight,
    ListStylePosition,
    ListStyleType,
    OutlineColor,
}

// ---------------------------------------------------------------------------
// PropertyDescriptor — metadata for each CSS shorthand / longhand property
// ---------------------------------------------------------------------------
pub struct PropertyDescriptor {
    pub name: string = "",
    pub components: []const string = [],
    pub default_value: string = "",
    pub can_override: OverrideStrategy = OverrideStrategy.Always,
    pub break_up: BreakUpStrategy = BreakUpStrategy.None,
    pub restore: RestoreStrategy = RestoreStrategy.None,
    pub shorthand: bool = false,
    pub double_values: bool = false,
    pub shortest_value: string = "",
    pub keep_unless_default: string = "",
    pub vendor_prefixes: []const string = [],
}

// ---------------------------------------------------------------------------
// Static component lists for CSS shorthands
// ---------------------------------------------------------------------------
pub const COMP_ANIMATION: [8]string = [
    "animation-name",
    "animation-duration",
    "animation-timing-function",
    "animation-delay",
    "animation-iteration-count",
    "animation-direction",
    "animation-fill-mode",
    "animation-play-state",
];

pub const COMP_BACKGROUND: [8]string = [
    "background-image",
    "background-position",
    "background-size",
    "background-repeat",
    "background-attachment",
    "background-origin",
    "background-clip",
    "background-color",
];

pub const COMP_BORDER: [3]string = [
    "border-width",
    "border-style",
    "border-color",
];

pub const COMP_BORDER_TOP: [3]string = [
    "border-top-width",
    "border-top-style",
    "border-top-color",
];

pub const COMP_BORDER_RIGHT: [3]string = [
    "border-right-width",
    "border-right-style",
    "border-right-color",
];

pub const COMP_BORDER_BOTTOM: [3]string = [
    "border-bottom-width",
    "border-bottom-style",
    "border-bottom-color",
];

pub const COMP_BORDER_LEFT: [3]string = [
    "border-left-width",
    "border-left-style",
    "border-left-color",
];

pub const COMP_BORDER_COLOR: [4]string = [
    "border-top-color",
    "border-right-color",
    "border-bottom-color",
    "border-left-color",
];

pub const COMP_BORDER_STYLE: [4]string = [
    "border-top-style",
    "border-right-style",
    "border-bottom-style",
    "border-left-style",
];

pub const COMP_BORDER_WIDTH: [4]string = [
    "border-top-width",
    "border-right-width",
    "border-bottom-width",
    "border-left-width",
];

pub const COMP_BORDER_RADIUS: [4]string = [
    "border-top-left-radius",
    "border-top-right-radius",
    "border-bottom-right-radius",
    "border-bottom-left-radius",
];

pub const COMP_FONT: [7]string = [
    "font-style",
    "font-variant",
    "font-weight",
    "font-stretch",
    "font-size",
    "line-height",
    "font-family",
];

pub const COMP_LIST_STYLE: [3]string = [
    "list-style-type",
    "list-style-position",
    "list-style-image",
];

pub const COMP_MARGIN: [4]string = [
    "margin-top",
    "margin-right",
    "margin-bottom",
    "margin-left",
];

pub const COMP_PADDING: [4]string = [
    "padding-top",
    "padding-right",
    "padding-bottom",
    "padding-left",
];

pub const COMP_OUTLINE: [3]string = [
    "outline-color",
    "outline-style",
    "outline-width",
];

pub const COMP_OVERFLOW: [2]string = [
    "overflow-x",
    "overflow-y",
];

pub const COMP_GAP: [2]string = [
    "row-gap",
    "column-gap",
];

pub const COMP_INSET: [4]string = [
    "top",
    "right",
    "bottom",
    "left",
];

pub const COMP_TRANSITION: [4]string = [
    "transition-property",
    "transition-duration",
    "transition-timing-function",
    "transition-delay",
];

pub const COMP_BORDER_ALL_SIDES: [4]string = [
    "border-top",
    "border-right",
    "border-bottom",
    "border-left",
];

pub const COMP_FLEX_FLOW: [2]string = [
    "flex-direction",
    "flex-wrap",
];

pub const COMP_PLACE_CONTENT: [2]string = [
    "align-content",
    "justify-content",
];

pub const COMP_PLACE_ITEMS: [2]string = [
    "align-items",
    "justify-items",
];

pub const COMP_PLACE_SELF: [2]string = [
    "align-self",
    "justify-self",
];

pub const PREFIX_ANIMATION: [3]string = ["-moz-", "-o-", "-webkit-"];
pub const PREFIX_BORDER_RADIUS: [2]string = ["-moz-", "-webkit-"];
pub const PREFIX_TRANSITION: [3]string = ["-moz-", "-o-", "-webkit-"];

// ---------------------------------------------------------------------------
// Complete Property Configuration Lookup Table
// ---------------------------------------------------------------------------
pub fn lookupPropertyConfig(raw_name: string): PropertyDescriptor? {
    let name = stripVendorPrefix(raw_name);

    // --- Shorthands ---
    if (strEq(name, "animation")) {
        return PropertyDescriptor{
            name: "animation",
            components: COMP_ANIMATION[0..],
            default_value: "none",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Animation,
            restore: RestoreStrategy.Animation,
            shorthand: true,
            vendor_prefixes: PREFIX_ANIMATION[0..],
        };
    }
    if (strEq(name, "background")) {
        return PropertyDescriptor{
            name: "background",
            components: COMP_BACKGROUND[0..],
            default_value: "0 0",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Background,
            restore: RestoreStrategy.Background,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "border")) {
        return PropertyDescriptor{
            name: "border",
            components: COMP_BORDER[0..],
            default_value: "none",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Border,
            restore: RestoreStrategy.WithoutDefaults,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "border-top")) {
        return PropertyDescriptor{
            name: "border-top",
            components: COMP_BORDER_TOP[0..],
            default_value: "none",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Border,
            restore: RestoreStrategy.WithoutDefaults,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "border-right")) {
        return PropertyDescriptor{
            name: "border-right",
            components: COMP_BORDER_RIGHT[0..],
            default_value: "none",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Border,
            restore: RestoreStrategy.WithoutDefaults,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "border-bottom")) {
        return PropertyDescriptor{
            name: "border-bottom",
            components: COMP_BORDER_BOTTOM[0..],
            default_value: "none",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Border,
            restore: RestoreStrategy.WithoutDefaults,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "border-left")) {
        return PropertyDescriptor{
            name: "border-left",
            components: COMP_BORDER_LEFT[0..],
            default_value: "none",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Border,
            restore: RestoreStrategy.WithoutDefaults,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "border-color")) {
        return PropertyDescriptor{
            name: "border-color",
            components: COMP_BORDER_COLOR[0..],
            default_value: "none",
            can_override: OverrideStrategy.Color,
            break_up: BreakUpStrategy.FourValues,
            restore: RestoreStrategy.FourValues,
            shorthand: true,
        };
    }
    if (strEq(name, "border-style")) {
        return PropertyDescriptor{
            name: "border-style",
            components: COMP_BORDER_STYLE[0..],
            default_value: "none",
            can_override: OverrideStrategy.Style,
            break_up: BreakUpStrategy.FourValues,
            restore: RestoreStrategy.FourValues,
            shorthand: true,
        };
    }
    if (strEq(name, "border-width")) {
        return PropertyDescriptor{
            name: "border-width",
            components: COMP_BORDER_WIDTH[0..],
            default_value: "medium",
            can_override: OverrideStrategy.Unit,
            break_up: BreakUpStrategy.FourValues,
            restore: RestoreStrategy.FourValues,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "border-radius")) {
        return PropertyDescriptor{
            name: "border-radius",
            components: COMP_BORDER_RADIUS[0..],
            default_value: "0",
            can_override: OverrideStrategy.Unit,
            break_up: BreakUpStrategy.BorderRadius,
            restore: RestoreStrategy.BorderRadius,
            shorthand: true,
            vendor_prefixes: PREFIX_BORDER_RADIUS[0..],
        };
    }
    if (strEq(name, "font")) {
        return PropertyDescriptor{
            name: "font",
            components: COMP_FONT[0..],
            default_value: "",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Font,
            restore: RestoreStrategy.Font,
            shorthand: true,
        };
    }
    if (strEq(name, "list-style")) {
        return PropertyDescriptor{
            name: "list-style",
            components: COMP_LIST_STYLE[0..],
            default_value: "outside",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.ListStyle,
            restore: RestoreStrategy.WithoutDefaults,
            shorthand: true,
            shortest_value: "none",
        };
    }
    if (strEq(name, "margin")) {
        return PropertyDescriptor{
            name: "margin",
            components: COMP_MARGIN[0..],
            default_value: "0",
            can_override: OverrideStrategy.Unit,
            break_up: BreakUpStrategy.FourValues,
            restore: RestoreStrategy.FourValues,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "padding")) {
        return PropertyDescriptor{
            name: "padding",
            components: COMP_PADDING[0..],
            default_value: "0",
            can_override: OverrideStrategy.Unit,
            break_up: BreakUpStrategy.FourValues,
            restore: RestoreStrategy.FourValues,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "outline")) {
        return PropertyDescriptor{
            name: "outline",
            components: COMP_OUTLINE[0..],
            default_value: "0",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Outline,
            restore: RestoreStrategy.WithoutDefaults,
            shorthand: true,
            shortest_value: "0",
        };
    }
    if (strEq(name, "overflow")) {
        return PropertyDescriptor{
            name: "overflow",
            components: COMP_OVERFLOW[0..],
            default_value: "visible",
            can_override: OverrideStrategy.Always,
            break_up: BreakUpStrategy.TwoValues,
            restore: RestoreStrategy.TwoValues,
            shorthand: true,
        };
    }
    if (strEq(name, "gap")) {
        return PropertyDescriptor{
            name: "gap",
            components: COMP_GAP[0..],
            default_value: "normal",
            can_override: OverrideStrategy.Unit,
            break_up: BreakUpStrategy.TwoValues,
            restore: RestoreStrategy.TwoValues,
            shorthand: true,
        };
    }
    if (strEq(name, "inset")) {
        return PropertyDescriptor{
            name: "inset",
            components: COMP_INSET[0..],
            default_value: "auto",
            can_override: OverrideStrategy.Unit,
            break_up: BreakUpStrategy.FourValues,
            restore: RestoreStrategy.FourValues,
            shorthand: true,
        };
    }
    if (strEq(name, "transition")) {
        return PropertyDescriptor{
            name: "transition",
            components: COMP_TRANSITION[0..],
            default_value: "none",
            can_override: OverrideStrategy.Property,
            break_up: BreakUpStrategy.Transition,
            restore: RestoreStrategy.WithoutDefaults,
            shorthand: true,
            vendor_prefixes: PREFIX_TRANSITION[0..],
        };
    }
    if (strEq(name, "flex-flow")) {
        return PropertyDescriptor{
            name: "flex-flow",
            components: COMP_FLEX_FLOW[0..],
            default_value: "row nowrap",
            can_override: OverrideStrategy.Always,
            break_up: BreakUpStrategy.TwoValues,
            restore: RestoreStrategy.TwoValues,
            shorthand: true,
        };
    }
    if (strEq(name, "place-content")) {
        return PropertyDescriptor{
            name: "place-content",
            components: COMP_PLACE_CONTENT[0..],
            default_value: "normal",
            can_override: OverrideStrategy.Always,
            break_up: BreakUpStrategy.TwoValues,
            restore: RestoreStrategy.TwoValues,
            shorthand: true,
        };
    }
    if (strEq(name, "place-items")) {
        return PropertyDescriptor{
            name: "place-items",
            components: COMP_PLACE_ITEMS[0..],
            default_value: "normal",
            can_override: OverrideStrategy.Always,
            break_up: BreakUpStrategy.TwoValues,
            restore: RestoreStrategy.TwoValues,
            shorthand: true,
        };
    }
    if (strEq(name, "place-self")) {
        return PropertyDescriptor{
            name: "place-self",
            components: COMP_PLACE_SELF[0..],
            default_value: "auto",
            can_override: OverrideStrategy.Always,
            break_up: BreakUpStrategy.TwoValues,
            restore: RestoreStrategy.TwoValues,
            shorthand: true,
        };
    }

    // --- Animation longhands ---
    if (strEq(name, "animation-delay")) {
        return PropertyDescriptor{ name: "animation-delay", default_value: "0s", can_override: OverrideStrategy.Time };
    }
    if (strEq(name, "animation-direction")) {
        return PropertyDescriptor{ name: "animation-direction", default_value: "normal", can_override: OverrideStrategy.AnimationDirection };
    }
    if (strEq(name, "animation-duration")) {
        return PropertyDescriptor{ name: "animation-duration", default_value: "0s", can_override: OverrideStrategy.Time };
    }
    if (strEq(name, "animation-fill-mode")) {
        return PropertyDescriptor{ name: "animation-fill-mode", default_value: "none", can_override: OverrideStrategy.AnimationFillMode };
    }
    if (strEq(name, "animation-iteration-count")) {
        return PropertyDescriptor{ name: "animation-iteration-count", default_value: "1", can_override: OverrideStrategy.AnimationIterationCount };
    }
    if (strEq(name, "animation-name")) {
        return PropertyDescriptor{ name: "animation-name", default_value: "none", can_override: OverrideStrategy.AnimationName };
    }
    if (strEq(name, "animation-play-state")) {
        return PropertyDescriptor{ name: "animation-play-state", default_value: "running", can_override: OverrideStrategy.AnimationPlayState };
    }
    if (strEq(name, "animation-timing-function")) {
        return PropertyDescriptor{ name: "animation-timing-function", default_value: "ease", can_override: OverrideStrategy.TimingFunction };
    }

    // --- Background longhands ---
    if (strEq(name, "background-attachment")) {
        return PropertyDescriptor{ name: "background-attachment", default_value: "scroll", can_override: OverrideStrategy.BackgroundAttachment };
    }
    if (strEq(name, "background-clip")) {
        return PropertyDescriptor{ name: "background-clip", default_value: "border-box", can_override: OverrideStrategy.BackgroundClip };
    }
    if (strEq(name, "background-color")) {
        return PropertyDescriptor{ name: "background-color", default_value: "transparent", can_override: OverrideStrategy.Color };
    }
    if (strEq(name, "background-image")) {
        return PropertyDescriptor{ name: "background-image", default_value: "none", can_override: OverrideStrategy.Image };
    }
    if (strEq(name, "background-origin")) {
        return PropertyDescriptor{ name: "background-origin", default_value: "padding-box", can_override: OverrideStrategy.BackgroundOrigin };
    }
    if (strEq(name, "background-position")) {
        return PropertyDescriptor{ name: "background-position", default_value: "0 0", can_override: OverrideStrategy.BackgroundPosition, double_values: true, shortest_value: "0" };
    }
    if (strEq(name, "background-repeat")) {
        return PropertyDescriptor{ name: "background-repeat", default_value: "repeat", can_override: OverrideStrategy.BackgroundRepeat, double_values: true };
    }
    if (strEq(name, "background-size")) {
        return PropertyDescriptor{ name: "background-size", default_value: "auto", can_override: OverrideStrategy.BackgroundSize, double_values: true };
    }

    // --- Border longhands ---
    if (strEq(name, "border-top-color") || strEq(name, "border-right-color")
        || strEq(name, "border-bottom-color") || strEq(name, "border-left-color"))
    {
        return PropertyDescriptor{ name: name, default_value: "none", can_override: OverrideStrategy.Color };
    }
    if (strEq(name, "border-top-style") || strEq(name, "border-right-style")
        || strEq(name, "border-bottom-style") || strEq(name, "border-left-style"))
    {
        return PropertyDescriptor{ name: name, default_value: "none", can_override: OverrideStrategy.Style };
    }
    if (strEq(name, "border-top-width") || strEq(name, "border-right-width")
        || strEq(name, "border-bottom-width") || strEq(name, "border-left-width"))
    {
        return PropertyDescriptor{ name: name, default_value: "medium", can_override: OverrideStrategy.Unit, shortest_value: "0" };
    }
    if (strEq(name, "border-top-left-radius") || strEq(name, "border-top-right-radius")
        || strEq(name, "border-bottom-right-radius") || strEq(name, "border-bottom-left-radius"))
    {
        return PropertyDescriptor{ name: name, default_value: "0", can_override: OverrideStrategy.Unit, double_values: true };
    }

    // --- Font longhands ---
    if (strEq(name, "font-family")) {
        return PropertyDescriptor{ name: "font-family", default_value: "", can_override: OverrideStrategy.Always };
    }
    if (strEq(name, "font-size")) {
        return PropertyDescriptor{ name: "font-size", default_value: "medium", can_override: OverrideStrategy.UnitOrKeyword };
    }
    if (strEq(name, "font-stretch")) {
        return PropertyDescriptor{ name: "font-stretch", default_value: "normal", can_override: OverrideStrategy.FontStretch };
    }
    if (strEq(name, "font-style")) {
        return PropertyDescriptor{ name: "font-style", default_value: "normal", can_override: OverrideStrategy.FontStyle };
    }
    if (strEq(name, "font-variant")) {
        return PropertyDescriptor{ name: "font-variant", default_value: "normal", can_override: OverrideStrategy.FontVariant };
    }
    if (strEq(name, "font-weight")) {
        return PropertyDescriptor{ name: "font-weight", default_value: "normal", can_override: OverrideStrategy.FontWeight };
    }
    if (strEq(name, "line-height")) {
        return PropertyDescriptor{ name: "line-height", default_value: "normal", can_override: OverrideStrategy.LineHeight };
    }

    // --- List-style longhands ---
    if (strEq(name, "list-style-image")) {
        return PropertyDescriptor{ name: "list-style-image", default_value: "none", can_override: OverrideStrategy.Image };
    }
    if (strEq(name, "list-style-position")) {
        return PropertyDescriptor{ name: "list-style-position", default_value: "outside", can_override: OverrideStrategy.ListStylePosition };
    }
    if (strEq(name, "list-style-type")) {
        return PropertyDescriptor{ name: "list-style-type", default_value: "disc", can_override: OverrideStrategy.ListStyleType };
    }

    // --- Margin / Padding / Box longhands ---
    if (strEq(name, "margin-top") || strEq(name, "margin-right")
        || strEq(name, "margin-bottom") || strEq(name, "margin-left"))
    {
        return PropertyDescriptor{ name: name, default_value: "0", can_override: OverrideStrategy.Unit };
    }
    if (strEq(name, "padding-top") || strEq(name, "padding-right")
        || strEq(name, "padding-bottom") || strEq(name, "padding-left"))
    {
        return PropertyDescriptor{ name: name, default_value: "0", can_override: OverrideStrategy.Unit };
    }
    if (strEq(name, "top") || strEq(name, "right") || strEq(name, "bottom") || strEq(name, "left")) {
        return PropertyDescriptor{ name: name, default_value: "auto", can_override: OverrideStrategy.Unit };
    }
    if (strEq(name, "width") || strEq(name, "height") || strEq(name, "min-width")
        || strEq(name, "min-height") || strEq(name, "max-width") || strEq(name, "max-height"))
    {
        return PropertyDescriptor{ name: name, default_value: "auto", can_override: OverrideStrategy.Unit };
    }

    // --- Outline longhands ---
    if (strEq(name, "outline-color")) {
        return PropertyDescriptor{ name: "outline-color", default_value: "invert", can_override: OverrideStrategy.OutlineColor };
    }
    if (strEq(name, "outline-style")) {
        return PropertyDescriptor{ name: "outline-style", default_value: "none", can_override: OverrideStrategy.Style };
    }
    if (strEq(name, "outline-width")) {
        return PropertyDescriptor{ name: "outline-width", default_value: "medium", can_override: OverrideStrategy.Unit, shortest_value: "0" };
    }

    // --- Transition longhands ---
    if (strEq(name, "transition-delay")) {
        return PropertyDescriptor{ name: "transition-delay", default_value: "0s", can_override: OverrideStrategy.Time };
    }
    if (strEq(name, "transition-duration")) {
        return PropertyDescriptor{ name: "transition-duration", default_value: "0s", can_override: OverrideStrategy.Time };
    }
    if (strEq(name, "transition-property")) {
        return PropertyDescriptor{ name: "transition-property", default_value: "all", can_override: OverrideStrategy.Always };
    }
    if (strEq(name, "transition-timing-function")) {
        return PropertyDescriptor{ name: "transition-timing-function", default_value: "ease", can_override: OverrideStrategy.TimingFunction };
    }

    // --- Misc standard properties ---
    if (strEq(name, "color")) {
        return PropertyDescriptor{ name: "color", default_value: "", can_override: OverrideStrategy.Color };
    }
    if (strEq(name, "display") || strEq(name, "float") || strEq(name, "clear")
        || strEq(name, "position") || strEq(name, "visibility") || strEq(name, "cursor")
        || strEq(name, "text-align") || strEq(name, "text-decoration") || strEq(name, "text-overflow")
        || strEq(name, "white-space") || strEq(name, "vertical-align") || strEq(name, "border-collapse")
        || strEq(name, "overflow-x") || strEq(name, "overflow-y"))
    {
        return PropertyDescriptor{ name: name, default_value: "", can_override: OverrideStrategy.SameValue };
    }
    if (strEq(name, "z-index")) {
        return PropertyDescriptor{ name: "z-index", default_value: "auto", can_override: OverrideStrategy.ZIndex };
    }
    if (strEq(name, "box-shadow") || strEq(name, "text-shadow")) {
        return PropertyDescriptor{ name: name, default_value: "none", can_override: OverrideStrategy.TextShadow };
    }
    if (strEq(name, "letter-spacing") || strEq(name, "text-indent") || strEq(name, "row-gap")
        || strEq(name, "column-gap") || strEq(name, "stroke-width"))
    {
        return PropertyDescriptor{ name: name, default_value: "0", can_override: OverrideStrategy.Unit };
    }

    return null;
}

pub fn isShorthandProperty(name: string): bool {
    if (desc := lookupPropertyConfig(name)) {
        return desc.shorthand;
    }
    return false;
}

pub fn findParentShorthand(component_name: string): string? {
    let base = stripVendorPrefix(component_name);
    if (inStringList(base, COMP_MARGIN[0..])) return "margin";
    if (inStringList(base, COMP_PADDING[0..])) return "padding";
    if (inStringList(base, COMP_BORDER_COLOR[0..])) return "border-color";
    if (inStringList(base, COMP_BORDER_STYLE[0..])) return "border-style";
    if (inStringList(base, COMP_BORDER_WIDTH[0..])) return "border-width";
    if (inStringList(base, COMP_BORDER_RADIUS[0..])) return "border-radius";
    if (inStringList(base, COMP_BORDER_TOP[0..])) return "border-top";
    if (inStringList(base, COMP_BORDER_RIGHT[0..])) return "border-right";
    if (inStringList(base, COMP_BORDER_BOTTOM[0..])) return "border-bottom";
    if (inStringList(base, COMP_BORDER_LEFT[0..])) return "border-left";
    if (inStringList(base, COMP_BORDER[0..])) return "border";
    if (inStringList(base, COMP_BACKGROUND[0..])) return "background";
    if (inStringList(base, COMP_OUTLINE[0..])) return "outline";
    if (inStringList(base, COMP_LIST_STYLE[0..])) return "list-style";
    if (inStringList(base, COMP_FONT[0..])) return "font";
    if (inStringList(base, COMP_ANIMATION[0..])) return "animation";
    if (inStringList(base, COMP_TRANSITION[0..])) return "transition";
    if (inStringList(base, COMP_OVERFLOW[0..])) return "overflow";
    if (inStringList(base, COMP_GAP[0..])) return "gap";
    if (inStringList(base, COMP_INSET[0..])) return "inset";
    if (inStringList(base, COMP_FLEX_FLOW[0..])) return "flex-flow";
    if (inStringList(base, COMP_PLACE_CONTENT[0..])) return "place-content";
    if (inStringList(base, COMP_PLACE_ITEMS[0..])) return "place-items";
    if (inStringList(base, COMP_PLACE_SELF[0..])) return "place-self";
    return null;
}

// Mirrors lib/optimizer/configuration/properties/understandable.js
pub fn isUnderstandable(
    validator: Validator,
    val1: string,
    val2: string,
    index: usize,
    is_shorthand: bool,
): bool {
    * = index;
    if (validator.isVariable(val1) || validator.isVariable(val2)) {
        return false;
    }
    if (validator.isFunction(val1) != validator.isFunction(val2)) {
        if (!is_shorthand) return false;
    }
    if (validator.isPrefixed(val1) || validator.isPrefixed(val2)) {
        return strEq(extractVendorPrefix(val1), extractVendorPrefix(val2));
    }
    return true;
}
