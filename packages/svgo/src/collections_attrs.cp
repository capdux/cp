// SVG 1.1 / 2.0 Attribute Groups, Defaults, Deprecated Attrs & W3C Color Tables
// Ported from svgo@4.1.0 plugins/_collections.js

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { findElemSpec, sliceContainsStr } from "./collections_elems.cp";

pub struct KeyVal {
    pub key: []const u8,
    pub val: []const u8,
}

pub struct AttrGroupEntry {
    pub name: []const u8,
    pub attrs: []const []const u8,
}

pub struct AttrGroupDefaultsEntry {
    pub name: []const u8,
    pub defaults: []const KeyVal,
}

pub struct AttrGroupDeprecatedEntry {
    pub name: []const u8,
    pub safe: []const []const u8,
    pub unsafe: []const []const u8,
}

pub const ATTRS_GROUP_ANIMATION_ADDITION: []const []const u8 = &[
    "additive",
    "accumulate",
];

pub const ATTRS_GROUP_ANIMATION_ATTRIBUTE_TARGET: []const []const u8 = &[
    "attributeType",
    "attributeName",
];

pub const ATTRS_GROUP_ANIMATION_EVENT: []const []const u8 = &[
    "onbegin",
    "onend",
    "onrepeat",
    "onload",
];

pub const ATTRS_GROUP_ANIMATION_TIMING: []const []const u8 = &[
    "begin",
    "dur",
    "end",
    "fill",
    "max",
    "min",
    "repeatCount",
    "repeatDur",
    "restart",
];

pub const ATTRS_GROUP_ANIMATION_VALUE: []const []const u8 = &[
    "by",
    "calcMode",
    "from",
    "keySplines",
    "keyTimes",
    "to",
    "values",
];

pub const ATTRS_GROUP_CONDITIONAL_PROCESSING: []const []const u8 = &[
    "requiredExtensions",
    "requiredFeatures",
    "systemLanguage",
];

pub const ATTRS_GROUP_CORE: []const []const u8 = &[
    "id",
    "tabindex",
    "xml:base",
    "xml:lang",
    "xml:space",
];

pub const ATTRS_GROUP_GRAPHICAL_EVENT: []const []const u8 = &[
    "onactivate",
    "onclick",
    "onfocusin",
    "onfocusout",
    "onload",
    "onmousedown",
    "onmousemove",
    "onmouseout",
    "onmouseover",
    "onmouseup",
];

pub const ATTRS_GROUP_PRESENTATION: []const []const u8 = &[
    "alignment-baseline",
    "baseline-shift",
    "clip-path",
    "clip-rule",
    "clip",
    "color-interpolation-filters",
    "color-interpolation",
    "color-profile",
    "color-rendering",
    "color",
    "cursor",
    "direction",
    "display",
    "dominant-baseline",
    "enable-background",
    "fill-opacity",
    "fill-rule",
    "fill",
    "filter",
    "flood-color",
    "flood-opacity",
    "font-family",
    "font-size-adjust",
    "font-size",
    "font-stretch",
    "font-style",
    "font-variant",
    "font-weight",
    "glyph-orientation-horizontal",
    "glyph-orientation-vertical",
    "image-rendering",
    "letter-spacing",
    "lighting-color",
    "marker-end",
    "marker-mid",
    "marker-start",
    "mask",
    "opacity",
    "overflow",
    "paint-order",
    "pointer-events",
    "shape-rendering",
    "stop-color",
    "stop-opacity",
    "stroke-dasharray",
    "stroke-dashoffset",
    "stroke-linecap",
    "stroke-linejoin",
    "stroke-miterlimit",
    "stroke-opacity",
    "stroke-width",
    "stroke",
    "text-anchor",
    "text-decoration",
    "text-overflow",
    "text-rendering",
    "transform-origin",
    "transform",
    "unicode-bidi",
    "vector-effect",
    "visibility",
    "word-spacing",
    "writing-mode",
];

pub const ATTRS_GROUP_XLINK: []const []const u8 = &[
    "xlink:actuate",
    "xlink:arcrole",
    "xlink:href",
    "xlink:role",
    "xlink:show",
    "xlink:title",
    "xlink:type",
];

pub const ATTRS_GROUP_DOCUMENT_EVENT: []const []const u8 = &[
    "onabort",
    "onerror",
    "onresize",
    "onscroll",
    "onunload",
    "onzoom",
];

pub const ATTRS_GROUP_DOCUMENT_ELEMENT_EVENT: []const []const u8 = &[
    "oncopy",
    "oncut",
    "onpaste",
];

pub const ATTRS_GROUP_GLOBAL_EVENT: []const []const u8 = &[
    "oncancel",
    "oncanplay",
    "oncanplaythrough",
    "onchange",
    "onclick",
    "onclose",
    "oncuechange",
    "ondblclick",
    "ondrag",
    "ondragend",
    "ondragenter",
    "ondragleave",
    "ondragover",
    "ondragstart",
    "ondrop",
    "ondurationchange",
    "onemptied",
    "onended",
    "onerror",
    "onfocus",
    "oninput",
    "oninvalid",
    "onkeydown",
    "onkeypress",
    "onkeyup",
    "onload",
    "onloadeddata",
    "onloadedmetadata",
    "onloadstart",
    "onmousedown",
    "onmouseenter",
    "onmouseleave",
    "onmousemove",
    "onmouseout",
    "onmouseover",
    "onmouseup",
    "onmousewheel",
    "onpause",
    "onplay",
    "onplaying",
    "onprogress",
    "onratechange",
    "onreset",
    "onresize",
    "onscroll",
    "onseeked",
    "onseeking",
    "onselect",
    "onshow",
    "onstalled",
    "onsubmit",
    "onsuspend",
    "ontimeupdate",
    "ontoggle",
    "onvolumechange",
    "onwaiting",
];

pub const ATTRS_GROUP_FILTER_PRIMITIVE: []const []const u8 = &[
    "x",
    "y",
    "width",
    "height",
    "result",
];

pub const ATTRS_GROUP_TRANSFER_FUNCTION: []const []const u8 = &[
    "amplitude",
    "exponent",
    "intercept",
    "offset",
    "slope",
    "tableValues",
    "type",
];

pub const ATTRS_GROUPS: []const AttrGroupEntry = &[
    AttrGroupEntry{ name: "animationAddition", attrs: ATTRS_GROUP_ANIMATION_ADDITION },
    AttrGroupEntry{ name: "animationAttributeTarget", attrs: ATTRS_GROUP_ANIMATION_ATTRIBUTE_TARGET },
    AttrGroupEntry{ name: "animationEvent", attrs: ATTRS_GROUP_ANIMATION_EVENT },
    AttrGroupEntry{ name: "animationTiming", attrs: ATTRS_GROUP_ANIMATION_TIMING },
    AttrGroupEntry{ name: "animationValue", attrs: ATTRS_GROUP_ANIMATION_VALUE },
    AttrGroupEntry{ name: "conditionalProcessing", attrs: ATTRS_GROUP_CONDITIONAL_PROCESSING },
    AttrGroupEntry{ name: "core", attrs: ATTRS_GROUP_CORE },
    AttrGroupEntry{ name: "graphicalEvent", attrs: ATTRS_GROUP_GRAPHICAL_EVENT },
    AttrGroupEntry{ name: "presentation", attrs: ATTRS_GROUP_PRESENTATION },
    AttrGroupEntry{ name: "xlink", attrs: ATTRS_GROUP_XLINK },
    AttrGroupEntry{ name: "documentEvent", attrs: ATTRS_GROUP_DOCUMENT_EVENT },
    AttrGroupEntry{ name: "documentElementEvent", attrs: ATTRS_GROUP_DOCUMENT_ELEMENT_EVENT },
    AttrGroupEntry{ name: "globalEvent", attrs: ATTRS_GROUP_GLOBAL_EVENT },
    AttrGroupEntry{ name: "filterPrimitive", attrs: ATTRS_GROUP_FILTER_PRIMITIVE },
    AttrGroupEntry{ name: "transferFunction", attrs: ATTRS_GROUP_TRANSFER_FUNCTION },
];

pub const ATTRS_GROUP_DEFAULTS_CORE: []const KeyVal = &[
    KeyVal{ key: "xml:space", val: "default" },
];

pub const ATTRS_GROUP_DEFAULTS_PRESENTATION: []const KeyVal = &[
    KeyVal{ key: "clip", val: "auto" },
    KeyVal{ key: "clip-path", val: "none" },
    KeyVal{ key: "clip-rule", val: "nonzero" },
    KeyVal{ key: "mask", val: "none" },
    KeyVal{ key: "opacity", val: "1" },
    KeyVal{ key: "stop-color", val: "#000" },
    KeyVal{ key: "stop-opacity", val: "1" },
    KeyVal{ key: "fill-opacity", val: "1" },
    KeyVal{ key: "fill-rule", val: "nonzero" },
    KeyVal{ key: "fill", val: "#000" },
    KeyVal{ key: "stroke", val: "none" },
    KeyVal{ key: "stroke-width", val: "1" },
    KeyVal{ key: "stroke-linecap", val: "butt" },
    KeyVal{ key: "stroke-linejoin", val: "miter" },
    KeyVal{ key: "stroke-miterlimit", val: "4" },
    KeyVal{ key: "stroke-dasharray", val: "none" },
    KeyVal{ key: "stroke-dashoffset", val: "0" },
    KeyVal{ key: "stroke-opacity", val: "1" },
    KeyVal{ key: "paint-order", val: "normal" },
    KeyVal{ key: "vector-effect", val: "none" },
    KeyVal{ key: "display", val: "inline" },
    KeyVal{ key: "visibility", val: "visible" },
    KeyVal{ key: "marker-start", val: "none" },
    KeyVal{ key: "marker-mid", val: "none" },
    KeyVal{ key: "marker-end", val: "none" },
    KeyVal{ key: "color-interpolation", val: "sRGB" },
    KeyVal{ key: "color-interpolation-filters", val: "linearRGB" },
    KeyVal{ key: "color-rendering", val: "auto" },
    KeyVal{ key: "shape-rendering", val: "auto" },
    KeyVal{ key: "text-rendering", val: "auto" },
    KeyVal{ key: "image-rendering", val: "auto" },
    KeyVal{ key: "font-style", val: "normal" },
    KeyVal{ key: "font-variant", val: "normal" },
    KeyVal{ key: "font-weight", val: "normal" },
    KeyVal{ key: "font-stretch", val: "normal" },
    KeyVal{ key: "font-size", val: "medium" },
    KeyVal{ key: "font-size-adjust", val: "none" },
    KeyVal{ key: "kerning", val: "auto" },
    KeyVal{ key: "letter-spacing", val: "normal" },
    KeyVal{ key: "word-spacing", val: "normal" },
    KeyVal{ key: "text-decoration", val: "none" },
    KeyVal{ key: "text-anchor", val: "start" },
    KeyVal{ key: "text-overflow", val: "clip" },
    KeyVal{ key: "writing-mode", val: "lr-tb" },
    KeyVal{ key: "glyph-orientation-vertical", val: "auto" },
    KeyVal{ key: "glyph-orientation-horizontal", val: "0deg" },
    KeyVal{ key: "direction", val: "ltr" },
    KeyVal{ key: "unicode-bidi", val: "normal" },
    KeyVal{ key: "dominant-baseline", val: "auto" },
    KeyVal{ key: "alignment-baseline", val: "baseline" },
    KeyVal{ key: "baseline-shift", val: "baseline" },
];

pub const ATTRS_GROUP_DEFAULTS_TRANSFER_FUNCTION: []const KeyVal = &[
    KeyVal{ key: "slope", val: "1" },
    KeyVal{ key: "intercept", val: "0" },
    KeyVal{ key: "amplitude", val: "1" },
    KeyVal{ key: "exponent", val: "1" },
    KeyVal{ key: "offset", val: "0" },
];

pub const ATTRS_GROUPS_DEFAULTS: []const AttrGroupDefaultsEntry = &[
    AttrGroupDefaultsEntry{ name: "core", defaults: ATTRS_GROUP_DEFAULTS_CORE },
    AttrGroupDefaultsEntry{ name: "presentation", defaults: ATTRS_GROUP_DEFAULTS_PRESENTATION },
    AttrGroupDefaultsEntry{ name: "transferFunction", defaults: ATTRS_GROUP_DEFAULTS_TRANSFER_FUNCTION },
];

pub const ATTRS_GROUPS_DEPRECATED: []const AttrGroupDeprecatedEntry = &[
    AttrGroupDeprecatedEntry{
        name: "animationAttributeTarget",
        safe: &.{},
        unsafe: &[ "attributeType" ],
    },
    AttrGroupDeprecatedEntry{
        name: "conditionalProcessing",
        safe: &.{},
        unsafe: &[ "requiredFeatures" ],
    },
    AttrGroupDeprecatedEntry{
        name: "core",
        safe: &.{},
        unsafe: &[ "xml:base", "xml:lang", "xml:space" ],
    },
    AttrGroupDeprecatedEntry{
        name: "presentation",
        safe: &.{},
        unsafe: &[ "clip", "color-profile", "enable-background", "glyph-orientation-horizontal", "glyph-orientation-vertical", "kerning" ],
    },
];

pub const REFERENCES_PROPS: []const []const u8 = &[
    "clip-path",
    "color-profile",
    "fill",
    "filter",
    "marker-end",
    "marker-mid",
    "marker-start",
    "mask",
    "stroke",
    "style",
];

pub const INHERITABLE_ATTRS: []const []const u8 = &[
    "clip-rule",
    "color-interpolation-filters",
    "color-interpolation",
    "color-profile",
    "color-rendering",
    "color",
    "cursor",
    "direction",
    "dominant-baseline",
    "fill-opacity",
    "fill-rule",
    "fill",
    "font-family",
    "font-size-adjust",
    "font-size",
    "font-stretch",
    "font-style",
    "font-variant",
    "font-weight",
    "font",
    "glyph-orientation-horizontal",
    "glyph-orientation-vertical",
    "image-rendering",
    "letter-spacing",
    "marker-end",
    "marker-mid",
    "marker-start",
    "marker",
    "paint-order",
    "pointer-events",
    "shape-rendering",
    "stroke-dasharray",
    "stroke-dashoffset",
    "stroke-linecap",
    "stroke-linejoin",
    "stroke-miterlimit",
    "stroke-opacity",
    "stroke-width",
    "stroke",
    "text-anchor",
    "text-rendering",
    "transform",
    "visibility",
    "word-spacing",
    "writing-mode",
];

pub const PRESENTATION_NON_INHERITABLE_GROUP_ATTRS: []const []const u8 = &[
    "clip-path",
    "display",
    "filter",
    "mask",
    "opacity",
    "text-decoration",
    "transform",
    "unicode-bidi",
];

pub const COLORS_NAMES: []const KeyVal = &[
    KeyVal{ key: "aliceblue", val: "#f0f8ff" },
    KeyVal{ key: "antiquewhite", val: "#faebd7" },
    KeyVal{ key: "aqua", val: "#0ff" },
    KeyVal{ key: "aquamarine", val: "#7fffd4" },
    KeyVal{ key: "azure", val: "#f0ffff" },
    KeyVal{ key: "beige", val: "#f5f5dc" },
    KeyVal{ key: "bisque", val: "#ffe4c4" },
    KeyVal{ key: "black", val: "#000" },
    KeyVal{ key: "blanchedalmond", val: "#ffebcd" },
    KeyVal{ key: "blue", val: "#00f" },
    KeyVal{ key: "blueviolet", val: "#8a2be2" },
    KeyVal{ key: "brown", val: "#a52a2a" },
    KeyVal{ key: "burlywood", val: "#deb887" },
    KeyVal{ key: "cadetblue", val: "#5f9ea0" },
    KeyVal{ key: "chartreuse", val: "#7fff00" },
    KeyVal{ key: "chocolate", val: "#d2691e" },
    KeyVal{ key: "coral", val: "#ff7f50" },
    KeyVal{ key: "cornflowerblue", val: "#6495ed" },
    KeyVal{ key: "cornsilk", val: "#fff8dc" },
    KeyVal{ key: "crimson", val: "#dc143c" },
    KeyVal{ key: "cyan", val: "#0ff" },
    KeyVal{ key: "darkblue", val: "#00008b" },
    KeyVal{ key: "darkcyan", val: "#008b8b" },
    KeyVal{ key: "darkgoldenrod", val: "#b8860b" },
    KeyVal{ key: "darkgray", val: "#a9a9a9" },
    KeyVal{ key: "darkgreen", val: "#006400" },
    KeyVal{ key: "darkgrey", val: "#a9a9a9" },
    KeyVal{ key: "darkkhaki", val: "#bdb76b" },
    KeyVal{ key: "darkmagenta", val: "#8b008b" },
    KeyVal{ key: "darkolivegreen", val: "#556b2f" },
    KeyVal{ key: "darkorange", val: "#ff8c00" },
    KeyVal{ key: "darkorchid", val: "#9932cc" },
    KeyVal{ key: "darkred", val: "#8b0000" },
    KeyVal{ key: "darksalmon", val: "#e9967a" },
    KeyVal{ key: "darkseagreen", val: "#8fbc8f" },
    KeyVal{ key: "darkslateblue", val: "#483d8b" },
    KeyVal{ key: "darkslategray", val: "#2f4f4f" },
    KeyVal{ key: "darkslategrey", val: "#2f4f4f" },
    KeyVal{ key: "darkturquoise", val: "#00ced1" },
    KeyVal{ key: "darkviolet", val: "#9400d3" },
    KeyVal{ key: "deeppink", val: "#ff1493" },
    KeyVal{ key: "deepskyblue", val: "#00bfff" },
    KeyVal{ key: "dimgray", val: "#696969" },
    KeyVal{ key: "dimgrey", val: "#696969" },
    KeyVal{ key: "dodgerblue", val: "#1e90ff" },
    KeyVal{ key: "firebrick", val: "#b22222" },
    KeyVal{ key: "floralwhite", val: "#fffaf0" },
    KeyVal{ key: "forestgreen", val: "#228b22" },
    KeyVal{ key: "fuchsia", val: "#f0f" },
    KeyVal{ key: "gainsboro", val: "#dcdcdc" },
    KeyVal{ key: "ghostwhite", val: "#f8f8ff" },
    KeyVal{ key: "gold", val: "#ffd700" },
    KeyVal{ key: "goldenrod", val: "#daa520" },
    KeyVal{ key: "gray", val: "#808080" },
    KeyVal{ key: "green", val: "#008000" },
    KeyVal{ key: "greenyellow", val: "#adff2f" },
    KeyVal{ key: "grey", val: "#808080" },
    KeyVal{ key: "honeydew", val: "#f0fff0" },
    KeyVal{ key: "hotpink", val: "#ff69b4" },
    KeyVal{ key: "indianred", val: "#cd5c5c" },
    KeyVal{ key: "indigo", val: "#4b0082" },
    KeyVal{ key: "ivory", val: "#fffff0" },
    KeyVal{ key: "khaki", val: "#f0e68c" },
    KeyVal{ key: "lavender", val: "#e6e6fa" },
    KeyVal{ key: "lavenderblush", val: "#fff0f5" },
    KeyVal{ key: "lawngreen", val: "#7cfc00" },
    KeyVal{ key: "lemonchiffon", val: "#fffacd" },
    KeyVal{ key: "lightblue", val: "#add8e6" },
    KeyVal{ key: "lightcoral", val: "#f08080" },
    KeyVal{ key: "lightcyan", val: "#e0ffff" },
    KeyVal{ key: "lightgoldenrodyellow", val: "#fafad2" },
    KeyVal{ key: "lightgray", val: "#d3d3d3" },
    KeyVal{ key: "lightgreen", val: "#90ee90" },
    KeyVal{ key: "lightgrey", val: "#d3d3d3" },
    KeyVal{ key: "lightpink", val: "#ffb6c1" },
    KeyVal{ key: "lightsalmon", val: "#ffa07a" },
    KeyVal{ key: "lightseagreen", val: "#20b2aa" },
    KeyVal{ key: "lightskyblue", val: "#87cefa" },
    KeyVal{ key: "lightslategray", val: "#789" },
    KeyVal{ key: "lightslategrey", val: "#789" },
    KeyVal{ key: "lightsteelblue", val: "#b0c4de" },
    KeyVal{ key: "lightyellow", val: "#ffffe0" },
    KeyVal{ key: "lime", val: "#0f0" },
    KeyVal{ key: "limegreen", val: "#32cd32" },
    KeyVal{ key: "linen", val: "#faf0e6" },
    KeyVal{ key: "magenta", val: "#f0f" },
    KeyVal{ key: "maroon", val: "#800000" },
    KeyVal{ key: "mediumaquamarine", val: "#66cdaa" },
    KeyVal{ key: "mediumblue", val: "#0000cd" },
    KeyVal{ key: "mediumorchid", val: "#ba55d3" },
    KeyVal{ key: "mediumpurple", val: "#9370db" },
    KeyVal{ key: "mediumseagreen", val: "#3cb371" },
    KeyVal{ key: "mediumslateblue", val: "#7b68ee" },
    KeyVal{ key: "mediumspringgreen", val: "#00fa9a" },
    KeyVal{ key: "mediumturquoise", val: "#48d1cc" },
    KeyVal{ key: "mediumvioletred", val: "#c71585" },
    KeyVal{ key: "midnightblue", val: "#191970" },
    KeyVal{ key: "mintcream", val: "#f5fffa" },
    KeyVal{ key: "mistyrose", val: "#ffe4e1" },
    KeyVal{ key: "moccasin", val: "#ffe4b5" },
    KeyVal{ key: "navajowhite", val: "#ffdead" },
    KeyVal{ key: "navy", val: "#000080" },
    KeyVal{ key: "oldlace", val: "#fdf5e6" },
    KeyVal{ key: "olive", val: "#808000" },
    KeyVal{ key: "olivedrab", val: "#6b8e23" },
    KeyVal{ key: "orange", val: "#ffa500" },
    KeyVal{ key: "orangered", val: "#ff4500" },
    KeyVal{ key: "orchid", val: "#da70d6" },
    KeyVal{ key: "palegoldenrod", val: "#eee8aa" },
    KeyVal{ key: "palegreen", val: "#98fb98" },
    KeyVal{ key: "paleturquoise", val: "#afeeee" },
    KeyVal{ key: "palevioletred", val: "#db7093" },
    KeyVal{ key: "papayawhip", val: "#ffefd5" },
    KeyVal{ key: "peachpuff", val: "#ffdab9" },
    KeyVal{ key: "peru", val: "#cd853f" },
    KeyVal{ key: "pink", val: "#ffc0cb" },
    KeyVal{ key: "plum", val: "#dda0dd" },
    KeyVal{ key: "powderblue", val: "#b0e0e6" },
    KeyVal{ key: "purple", val: "#800080" },
    KeyVal{ key: "rebeccapurple", val: "#639" },
    KeyVal{ key: "red", val: "#f00" },
    KeyVal{ key: "rosybrown", val: "#bc8f8f" },
    KeyVal{ key: "royalblue", val: "#4169e1" },
    KeyVal{ key: "saddlebrown", val: "#8b4513" },
    KeyVal{ key: "salmon", val: "#fa8072" },
    KeyVal{ key: "sandybrown", val: "#f4a460" },
    KeyVal{ key: "seagreen", val: "#2e8b57" },
    KeyVal{ key: "seashell", val: "#fff5ee" },
    KeyVal{ key: "sienna", val: "#a0522d" },
    KeyVal{ key: "silver", val: "#c0c0c0" },
    KeyVal{ key: "skyblue", val: "#87ceeb" },
    KeyVal{ key: "slateblue", val: "#6a5acd" },
    KeyVal{ key: "slategray", val: "#708090" },
    KeyVal{ key: "slategrey", val: "#708090" },
    KeyVal{ key: "snow", val: "#fffafa" },
    KeyVal{ key: "springgreen", val: "#00ff7f" },
    KeyVal{ key: "steelblue", val: "#4682b4" },
    KeyVal{ key: "tan", val: "#d2b48c" },
    KeyVal{ key: "teal", val: "#008080" },
    KeyVal{ key: "thistle", val: "#d8bfd8" },
    KeyVal{ key: "tomato", val: "#ff6347" },
    KeyVal{ key: "turquoise", val: "#40e0d0" },
    KeyVal{ key: "violet", val: "#ee82ee" },
    KeyVal{ key: "wheat", val: "#f5deb3" },
    KeyVal{ key: "white", val: "#fff" },
    KeyVal{ key: "whitesmoke", val: "#f5f5f5" },
    KeyVal{ key: "yellow", val: "#ff0" },
    KeyVal{ key: "yellowgreen", val: "#9acd32" },
];

pub const COLORS_SHORT_NAMES: []const KeyVal = &[
    KeyVal{ key: "#f0ffff", val: "azure" },
    KeyVal{ key: "#f5f5dc", val: "beige" },
    KeyVal{ key: "#ffe4c4", val: "bisque" },
    KeyVal{ key: "#a52a2a", val: "brown" },
    KeyVal{ key: "#ff7f50", val: "coral" },
    KeyVal{ key: "#ffd700", val: "gold" },
    KeyVal{ key: "#808080", val: "gray" },
    KeyVal{ key: "#008000", val: "green" },
    KeyVal{ key: "#4b0082", val: "indigo" },
    KeyVal{ key: "#fffff0", val: "ivory" },
    KeyVal{ key: "#f0e68c", val: "khaki" },
    KeyVal{ key: "#faf0e6", val: "linen" },
    KeyVal{ key: "#800000", val: "maroon" },
    KeyVal{ key: "#000080", val: "navy" },
    KeyVal{ key: "#808000", val: "olive" },
    KeyVal{ key: "#ffa500", val: "orange" },
    KeyVal{ key: "#da70d6", val: "orchid" },
    KeyVal{ key: "#cd853f", val: "peru" },
    KeyVal{ key: "#ffc0cb", val: "pink" },
    KeyVal{ key: "#dda0dd", val: "plum" },
    KeyVal{ key: "#800080", val: "purple" },
    KeyVal{ key: "#f00", val: "red" },
    KeyVal{ key: "#ff0000", val: "red" },
    KeyVal{ key: "#fa8072", val: "salmon" },
    KeyVal{ key: "#a0522d", val: "sienna" },
    KeyVal{ key: "#c0c0c0", val: "silver" },
    KeyVal{ key: "#fffafa", val: "snow" },
    KeyVal{ key: "#d2b48c", val: "tan" },
    KeyVal{ key: "#008080", val: "teal" },
    KeyVal{ key: "#ff6347", val: "tomato" },
    KeyVal{ key: "#ee82ee", val: "violet" },
    KeyVal{ key: "#f5deb3", val: "wheat" },
];

pub const COLORS_PROPS: []const []const u8 = &[
    "color",
    "fill",
    "flood-color",
    "lighting-color",
    "stop-color",
    "stroke",
];

pub fn getAttrGroup(group_name: []const u8): ([]const []const u8)? {
    let i: usize = 0;
    while (i < ATTRS_GROUPS.len) : (i += 1) {
        if (std.mem.eql(u8, ATTRS_GROUPS[i].name, group_name)) return ATTRS_GROUPS[i].attrs;
    }
    return null;
}

pub fn getAttrGroupDefault(group_name: []const u8, attr_name: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < ATTRS_GROUPS_DEFAULTS.len) : (i += 1) {
        if (std.mem.eql(u8, ATTRS_GROUPS_DEFAULTS[i].name, group_name)) {
            const defs = ATTRS_GROUPS_DEFAULTS[i].defaults;
            let j: usize = 0;
            while (j < defs.len) : (j += 1) {
                if (std.mem.eql(u8, defs[j].key, attr_name)) return defs[j].val;
            }
            return null;
        }
    }
    return null;
}

pub fn isElemAllowedAttr(elem_name: []const u8, attr_name: []const u8): bool {
    if (spec := findElemSpec(elem_name)) {
        if (sliceContainsStr(spec.attrs, attr_name)) return true;
        let i: usize = 0;
        while (i < spec.attrs_groups.len) : (i += 1) {
            if (grp := getAttrGroup(spec.attrs_groups[i])) {
                if (sliceContainsStr(grp, attr_name)) return true;
            }
        }
        return false;
    }
    return true;
}

pub fn getDefaultAttrValue(elem_name: []const u8, attr_name: []const u8): ([]const u8)? {
    if (spec := findElemSpec(elem_name)) {
        let i: usize = 0;
        while (i < spec.defaults.len) : (i += 1) {
            if (std.mem.eql(u8, spec.defaults[i].key, attr_name)) return spec.defaults[i].val;
        }
        let g: usize = 0;
        while (g < spec.attrs_groups.len) : (g += 1) {
            if (val := getAttrGroupDefault(spec.attrs_groups[g], attr_name)) {
                return val;
            }
        }
    }
    return null;
}

pub fn isAttrDeprecated(elem_name: []const u8, attr_name: []const u8, include_unsafe: bool): bool {
    if (spec := findElemSpec(elem_name)) {
        if (sliceContainsStr(spec.deprecated_safe, attr_name)) return true;
        if (include_unsafe && sliceContainsStr(spec.deprecated_unsafe, attr_name)) return true;
        let g: usize = 0;
        while (g < spec.attrs_groups.len) : (g += 1) {
            const gname = spec.attrs_groups[g];
            let k: usize = 0;
            while (k < ATTRS_GROUPS_DEPRECATED.len) : (k += 1) {
                if (std.mem.eql(u8, ATTRS_GROUPS_DEPRECATED[k].name, gname)) {
                    if (sliceContainsStr(ATTRS_GROUPS_DEPRECATED[k].safe, attr_name)) return true;
                    if (include_unsafe && sliceContainsStr(ATTRS_GROUPS_DEPRECATED[k].unsafe, attr_name)) return true;
                }
            }
        }
    }
    return false;
}

pub fn isInheritableAttr(attr_name: []const u8): bool {
    return sliceContainsStr(INHERITABLE_ATTRS, attr_name);
}

pub fn isPresentationAttr(attr_name: []const u8): bool {
    return sliceContainsStr(ATTRS_GROUP_PRESENTATION, attr_name);
}

pub fn isPresentationNonInheritableGroupAttr(attr_name: []const u8): bool {
    return sliceContainsStr(PRESENTATION_NON_INHERITABLE_GROUP_ATTRS, attr_name);
}

pub fn isReferencesProp(attr_name: []const u8): bool {
    return sliceContainsStr(REFERENCES_PROPS, attr_name);
}

pub fn isColorProp(attr_name: []const u8): bool {
    return sliceContainsStr(COLORS_PROPS, attr_name);
}

pub fn isEventAttr(attr_name: []const u8): bool {
    return sliceContainsStr(ATTRS_GROUP_ANIMATION_EVENT, attr_name) ||
        sliceContainsStr(ATTRS_GROUP_DOCUMENT_EVENT, attr_name) ||
        sliceContainsStr(ATTRS_GROUP_DOCUMENT_ELEMENT_EVENT, attr_name) ||
        sliceContainsStr(ATTRS_GROUP_GLOBAL_EVENT, attr_name) ||
        sliceContainsStr(ATTRS_GROUP_GRAPHICAL_EVENT, attr_name);
}

pub fn lookupColorNameToHex(name: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < COLORS_NAMES.len) : (i += 1) {
        if (eqIgnoreCase(COLORS_NAMES[i].key, name)) return COLORS_NAMES[i].val;
    }
    return null;
}

pub fn lookupHexToShortColorName(hex: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < COLORS_SHORT_NAMES.len) : (i += 1) {
        if (eqIgnoreCase(COLORS_SHORT_NAMES[i].key, hex)) return COLORS_SHORT_NAMES[i].val;
    }
    return null;
}
