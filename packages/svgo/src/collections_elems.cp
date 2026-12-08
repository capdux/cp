// SVG 1.1 / 2.0 Element Groups, Element Metadata & Namespaces
// Ported from svgo@4.1.0 plugins/_collections.js

const std = @import("std");

pub struct ElemKeyVal {
    pub key: []const u8,
    pub val: []const u8,
}

pub struct ElemDeprecated {
    pub safe: []const []const u8,
    pub unsafe: []const []const u8,
}

pub struct ElemSpec {
    pub name: []const u8,
    pub attrs_groups: []const []const u8,
    pub attrs: []const []const u8,
    pub defaults: []const ElemKeyVal,
    pub content_groups: []const []const u8,
    pub content: []const []const u8,
    pub deprecated_safe: []const []const u8,
    pub deprecated_unsafe: []const []const u8,
}

pub struct ElemGroupEntry {
    pub name: []const u8,
    pub elems: []const []const u8,
}

pub fn sliceContainsStr(list: []const []const u8, needle: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (std.mem.eql(u8, list[i], needle)) return true;
    }
    return false;
}

pub const ELEMS_GROUP_ANIMATION: []const []const u8 = &[
    "animate",
    "animateColor",
    "animateMotion",
    "animateTransform",
    "set",
];

pub const ELEMS_GROUP_DESCRIPTIVE: []const []const u8 = &[
    "desc",
    "metadata",
    "title",
];

pub const ELEMS_GROUP_SHAPE: []const []const u8 = &[
    "circle",
    "ellipse",
    "line",
    "path",
    "polygon",
    "polyline",
    "rect",
];

pub const ELEMS_GROUP_STRUCTURAL: []const []const u8 = &[
    "defs",
    "g",
    "svg",
    "symbol",
    "use",
];

pub const ELEMS_GROUP_PAINT_SERVER: []const []const u8 = &[
    "hatch",
    "linearGradient",
    "meshGradient",
    "pattern",
    "radialGradient",
    "solidColor",
];

pub const ELEMS_GROUP_NON_RENDERING: []const []const u8 = &[
    "clipPath",
    "filter",
    "linearGradient",
    "marker",
    "mask",
    "pattern",
    "radialGradient",
    "solidColor",
    "symbol",
];

pub const ELEMS_GROUP_CONTAINER: []const []const u8 = &[
    "a",
    "defs",
    "foreignObject",
    "g",
    "marker",
    "mask",
    "missing-glyph",
    "pattern",
    "svg",
    "switch",
    "symbol",
];

pub const ELEMS_GROUP_TEXT_CONTENT: []const []const u8 = &[
    "a",
    "altGlyph",
    "altGlyphDef",
    "altGlyphItem",
    "glyph",
    "glyphRef",
    "text",
    "textPath",
    "tref",
    "tspan",
];

pub const ELEMS_GROUP_TEXT_CONTENT_CHILD: []const []const u8 = &[
    "altGlyph",
    "textPath",
    "tref",
    "tspan",
];

pub const ELEMS_GROUP_LIGHT_SOURCE: []const []const u8 = &[
    "feDiffuseLighting",
    "feDistantLight",
    "fePointLight",
    "feSpecularLighting",
    "feSpotLight",
];

pub const ELEMS_GROUP_FILTER_PRIMITIVE: []const []const u8 = &[
    "feBlend",
    "feColorMatrix",
    "feComponentTransfer",
    "feComposite",
    "feConvolveMatrix",
    "feDiffuseLighting",
    "feDisplacementMap",
    "feDropShadow",
    "feFlood",
    "feFuncA",
    "feFuncB",
    "feFuncG",
    "feFuncR",
    "feGaussianBlur",
    "feImage",
    "feMerge",
    "feMergeNode",
    "feMorphology",
    "feOffset",
    "feSpecularLighting",
    "feTile",
    "feTurbulence",
];

pub const ELEMS_GROUPS: []const ElemGroupEntry = &[
    ElemGroupEntry{ name: "animation", elems: ELEMS_GROUP_ANIMATION },
    ElemGroupEntry{ name: "descriptive", elems: ELEMS_GROUP_DESCRIPTIVE },
    ElemGroupEntry{ name: "shape", elems: ELEMS_GROUP_SHAPE },
    ElemGroupEntry{ name: "structural", elems: ELEMS_GROUP_STRUCTURAL },
    ElemGroupEntry{ name: "paintServer", elems: ELEMS_GROUP_PAINT_SERVER },
    ElemGroupEntry{ name: "nonRendering", elems: ELEMS_GROUP_NON_RENDERING },
    ElemGroupEntry{ name: "container", elems: ELEMS_GROUP_CONTAINER },
    ElemGroupEntry{ name: "textContent", elems: ELEMS_GROUP_TEXT_CONTENT },
    ElemGroupEntry{ name: "textContentChild", elems: ELEMS_GROUP_TEXT_CONTENT_CHILD },
    ElemGroupEntry{ name: "lightSource", elems: ELEMS_GROUP_LIGHT_SOURCE },
    ElemGroupEntry{ name: "filterPrimitive", elems: ELEMS_GROUP_FILTER_PRIMITIVE },
];

pub const TEXT_ELEMS: []const []const u8 = &[
    "a",
    "altGlyph",
    "altGlyphDef",
    "altGlyphItem",
    "glyph",
    "glyphRef",
    "text",
    "textPath",
    "tref",
    "tspan",
    "pre",
    "title",
];

pub const PATH_ELEMS: []const []const u8 = &[
    "glyph",
    "missing-glyph",
    "path",
];

pub const EDITOR_NAMESPACES: []const []const u8 = &[
    "http://creativecommons.org/ns#",
    "http://inkscape.sourceforge.net/DTD/sodipodi-0.dtd",
    "http://krita.org/namespaces/svg/krita",
    "http://ns.adobe.com/AdobeIllustrator/10.0/",
    "http://ns.adobe.com/AdobeSVGViewerExtensions/3.0/",
    "http://ns.adobe.com/Extensibility/1.0/",
    "http://ns.adobe.com/Flows/1.0/",
    "http://ns.adobe.com/GenericCustomNamespace/1.0/",
    "http://ns.adobe.com/Graphs/1.0/",
    "http://ns.adobe.com/ImageReplacement/1.0/",
    "http://ns.adobe.com/SaveForWeb/1.0/",
    "http://ns.adobe.com/Variables/1.0/",
    "http://ns.adobe.com/XPath/1.0/",
    "http://purl.org/dc/elements/1.1/",
    "http://schemas.microsoft.com/visio/2003/SVGExtensions/",
    "http://sodipodi.sourceforge.net/DTD/sodipodi-0.dtd",
    "http://taptrix.com/vectorillustrator/svg_extensions",
    "http://www.bohemiancoding.com/sketch/ns",
    "http://www.figma.com/figma/ns",
    "http://www.inkscape.org/namespaces/inkscape",
    "http://www.serif.com/",
    "http://www.vector.evaxdesign.sk",
    "http://www.w3.org/1999/02/22-rdf-syntax-ns#",
    "https://boxy-svg.com",
];

pub const PSEUDO_CLASS_DISPLAY_STATE: []const []const u8 = &[
    "fullscreen",
    "modal",
    "picture-in-picture",
];

pub const PSEUDO_CLASS_INPUT: []const []const u8 = &[
    "autofill",
    "blank",
    "checked",
    "default",
    "disabled",
    "enabled",
    "in-range",
    "indeterminate",
    "invalid",
    "optional",
    "out-of-range",
    "placeholder-shown",
    "read-only",
    "read-write",
    "required",
    "user-invalid",
    "valid",
];

pub const PSEUDO_CLASS_LINGUISTIC: []const []const u8 = &[
    "dir",
    "lang",
];

pub const PSEUDO_CLASS_LOCATION: []const []const u8 = &[
    "any-link",
    "link",
    "local-link",
    "scope",
    "target-within",
    "target",
    "visited",
];

pub const PSEUDO_CLASS_RESOURCE_STATE: []const []const u8 = &[
    "playing",
    "paused",
];

pub const PSEUDO_CLASS_TIME_DIMENSIONAL: []const []const u8 = &[
    "current",
    "past",
    "future",
];

pub const PSEUDO_CLASS_TREE_STRUCTURAL: []const []const u8 = &[
    "empty",
    "first-child",
    "first-of-type",
    "last-child",
    "last-of-type",
    "nth-child",
    "nth-last-child",
    "nth-last-of-type",
    "nth-of-type",
    "only-child",
    "only-of-type",
    "root",
];

pub const PSEUDO_CLASS_USER_ACTION: []const []const u8 = &[
    "active",
    "focus-visible",
    "focus-within",
    "focus",
    "hover",
];

pub const PSEUDO_CLASS_FUNCTIONAL: []const []const u8 = &[
    "is",
    "not",
    "where",
    "has",
];

pub const PSEUDO_CLASSES: []const ElemGroupEntry = &[
    ElemGroupEntry{ name: "displayState", elems: PSEUDO_CLASS_DISPLAY_STATE },
    ElemGroupEntry{ name: "input", elems: PSEUDO_CLASS_INPUT },
    ElemGroupEntry{ name: "linguistic", elems: PSEUDO_CLASS_LINGUISTIC },
    ElemGroupEntry{ name: "location", elems: PSEUDO_CLASS_LOCATION },
    ElemGroupEntry{ name: "resourceState", elems: PSEUDO_CLASS_RESOURCE_STATE },
    ElemGroupEntry{ name: "timeDimensional", elems: PSEUDO_CLASS_TIME_DIMENSIONAL },
    ElemGroupEntry{ name: "treeStructural", elems: PSEUDO_CLASS_TREE_STRUCTURAL },
    ElemGroupEntry{ name: "userAction", elems: PSEUDO_CLASS_USER_ACTION },
    ElemGroupEntry{ name: "functional", elems: PSEUDO_CLASS_FUNCTIONAL },
];

pub const ELEM_SPECS: []const ElemSpec = &[
    ElemSpec{
        name: "a",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation", "xlink" ],
        attrs: &[ "class", "externalResourcesRequired", "style", "target", "transform" ],
        defaults: &[
            ElemKeyVal{ key: "target", val: "_self" },
        ],
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view", "tspan" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "altGlyph",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation", "xlink" ],
        attrs: &[ "class", "dx", "dy", "externalResourcesRequired", "format", "glyphRef", "rotate", "style", "x", "y" ],
        defaults: &.{},
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "altGlyphDef",
        attrs_groups: &[ "core" ],
        attrs: &.{},
        defaults: &.{},
        content_groups: &.{},
        content: &[ "glyphRef" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "altGlyphItem",
        attrs_groups: &[ "core" ],
        attrs: &.{},
        defaults: &.{},
        content_groups: &.{},
        content: &[ "glyphRef", "altGlyphItem" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "animate",
        attrs_groups: &[ "animationAddition", "animationAttributeTarget", "animationEvent", "animationTiming", "animationValue", "conditionalProcessing", "core", "presentation", "xlink" ],
        attrs: &[ "externalResourcesRequired" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "animateColor",
        attrs_groups: &[ "animationAddition", "animationAttributeTarget", "animationEvent", "animationTiming", "animationValue", "conditionalProcessing", "core", "presentation", "xlink" ],
        attrs: &[ "externalResourcesRequired" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "animateMotion",
        attrs_groups: &[ "animationAddition", "animationEvent", "animationTiming", "animationValue", "conditionalProcessing", "core", "xlink" ],
        attrs: &[ "externalResourcesRequired", "keyPoints", "origin", "path", "rotate" ],
        defaults: &[
            ElemKeyVal{ key: "rotate", val: "0" },
        ],
        content_groups: &[ "descriptive" ],
        content: &[ "mpath" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "animateTransform",
        attrs_groups: &[ "animationAddition", "animationAttributeTarget", "animationEvent", "animationTiming", "animationValue", "conditionalProcessing", "core", "xlink" ],
        attrs: &[ "externalResourcesRequired", "type" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "circle",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "cx", "cy", "externalResourcesRequired", "r", "style", "transform" ],
        defaults: &[
            ElemKeyVal{ key: "cx", val: "0" },
            ElemKeyVal{ key: "cy", val: "0" },
        ],
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "clipPath",
        attrs_groups: &[ "conditionalProcessing", "core", "presentation" ],
        attrs: &[ "class", "clipPathUnits", "externalResourcesRequired", "style", "transform" ],
        defaults: &[
            ElemKeyVal{ key: "clipPathUnits", val: "userSpaceOnUse" },
        ],
        content_groups: &[ "animation", "descriptive", "shape" ],
        content: &[ "text", "use" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "color-profile",
        attrs_groups: &[ "core", "xlink" ],
        attrs: &[ "local", "name", "rendering-intent" ],
        defaults: &[
            ElemKeyVal{ key: "name", val: "sRGB" },
            ElemKeyVal{ key: "rendering-intent", val: "auto" },
        ],
        content_groups: &[ "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "name" ],
    },
    ElemSpec{
        name: "cursor",
        attrs_groups: &[ "core", "conditionalProcessing", "xlink" ],
        attrs: &[ "externalResourcesRequired", "x", "y" ],
        defaults: &[
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
        ],
        content_groups: &[ "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "defs",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "style", "transform" ],
        defaults: &.{},
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "desc",
        attrs_groups: &[ "core" ],
        attrs: &[ "class", "style" ],
        defaults: &.{},
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "ellipse",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "cx", "cy", "externalResourcesRequired", "rx", "ry", "style", "transform" ],
        defaults: &[
            ElemKeyVal{ key: "cx", val: "0" },
            ElemKeyVal{ key: "cy", val: "0" },
        ],
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feBlend",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "style", "in", "in2", "mode" ],
        defaults: &[
            ElemKeyVal{ key: "mode", val: "normal" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feColorMatrix",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "style", "in", "type", "values" ],
        defaults: &[
            ElemKeyVal{ key: "type", val: "matrix" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feComponentTransfer",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "style", "in" ],
        defaults: &.{},
        content_groups: &.{},
        content: &[ "feFuncA", "feFuncB", "feFuncG", "feFuncR" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feComposite",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "in", "in2", "k1", "k2", "k3", "k4", "operator", "style" ],
        defaults: &[
            ElemKeyVal{ key: "operator", val: "over" },
            ElemKeyVal{ key: "k1", val: "0" },
            ElemKeyVal{ key: "k2", val: "0" },
            ElemKeyVal{ key: "k3", val: "0" },
            ElemKeyVal{ key: "k4", val: "0" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feConvolveMatrix",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "in", "kernelMatrix", "order", "style", "bias", "divisor", "edgeMode", "targetX", "targetY", "kernelUnitLength", "preserveAlpha" ],
        defaults: &[
            ElemKeyVal{ key: "order", val: "3" },
            ElemKeyVal{ key: "bias", val: "0" },
            ElemKeyVal{ key: "edgeMode", val: "duplicate" },
            ElemKeyVal{ key: "preserveAlpha", val: "false" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feDiffuseLighting",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "diffuseConstant", "in", "kernelUnitLength", "style", "surfaceScale" ],
        defaults: &[
            ElemKeyVal{ key: "surfaceScale", val: "1" },
            ElemKeyVal{ key: "diffuseConstant", val: "1" },
        ],
        content_groups: &[ "descriptive" ],
        content: &[ "feDistantLight", "fePointLight", "feSpotLight" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feDisplacementMap",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "in", "in2", "scale", "style", "xChannelSelector", "yChannelSelector" ],
        defaults: &[
            ElemKeyVal{ key: "scale", val: "0" },
            ElemKeyVal{ key: "xChannelSelector", val: "A" },
            ElemKeyVal{ key: "yChannelSelector", val: "A" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feDistantLight",
        attrs_groups: &[ "core" ],
        attrs: &[ "azimuth", "elevation" ],
        defaults: &[
            ElemKeyVal{ key: "azimuth", val: "0" },
            ElemKeyVal{ key: "elevation", val: "0" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feFlood",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "style" ],
        defaults: &.{},
        content_groups: &.{},
        content: &[ "animate", "animateColor", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feFuncA",
        attrs_groups: &[ "core", "transferFunction" ],
        attrs: &.{},
        defaults: &.{},
        content_groups: &.{},
        content: &[ "set", "animate" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feFuncB",
        attrs_groups: &[ "core", "transferFunction" ],
        attrs: &.{},
        defaults: &.{},
        content_groups: &.{},
        content: &[ "set", "animate" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feFuncG",
        attrs_groups: &[ "core", "transferFunction" ],
        attrs: &.{},
        defaults: &.{},
        content_groups: &.{},
        content: &[ "set", "animate" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feFuncR",
        attrs_groups: &[ "core", "transferFunction" ],
        attrs: &.{},
        defaults: &.{},
        content_groups: &.{},
        content: &[ "set", "animate" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feGaussianBlur",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "style", "in", "stdDeviation" ],
        defaults: &[
            ElemKeyVal{ key: "stdDeviation", val: "0" },
        ],
        content_groups: &.{},
        content: &[ "set", "animate" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feImage",
        attrs_groups: &[ "core", "presentation", "filterPrimitive", "xlink" ],
        attrs: &[ "class", "externalResourcesRequired", "href", "preserveAspectRatio", "style", "xlink:href" ],
        defaults: &[
            ElemKeyVal{ key: "preserveAspectRatio", val: "xMidYMid meet" },
        ],
        content_groups: &.{},
        content: &[ "animate", "animateTransform", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feMerge",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "style" ],
        defaults: &.{},
        content_groups: &.{},
        content: &[ "feMergeNode" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feMergeNode",
        attrs_groups: &[ "core" ],
        attrs: &[ "in" ],
        defaults: &.{},
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feMorphology",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "style", "in", "operator", "radius" ],
        defaults: &[
            ElemKeyVal{ key: "operator", val: "erode" },
            ElemKeyVal{ key: "radius", val: "0" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feOffset",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "style", "in", "dx", "dy" ],
        defaults: &[
            ElemKeyVal{ key: "dx", val: "0" },
            ElemKeyVal{ key: "dy", val: "0" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "fePointLight",
        attrs_groups: &[ "core" ],
        attrs: &[ "x", "y", "z" ],
        defaults: &[
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
            ElemKeyVal{ key: "z", val: "0" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feSpecularLighting",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "in", "kernelUnitLength", "specularConstant", "specularExponent", "style", "surfaceScale" ],
        defaults: &[
            ElemKeyVal{ key: "surfaceScale", val: "1" },
            ElemKeyVal{ key: "specularConstant", val: "1" },
            ElemKeyVal{ key: "specularExponent", val: "1" },
        ],
        content_groups: &[ "descriptive", "lightSource" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feSpotLight",
        attrs_groups: &[ "core" ],
        attrs: &[ "limitingConeAngle", "pointsAtX", "pointsAtY", "pointsAtZ", "specularExponent", "x", "y", "z" ],
        defaults: &[
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
            ElemKeyVal{ key: "z", val: "0" },
            ElemKeyVal{ key: "pointsAtX", val: "0" },
            ElemKeyVal{ key: "pointsAtY", val: "0" },
            ElemKeyVal{ key: "pointsAtZ", val: "0" },
            ElemKeyVal{ key: "specularExponent", val: "1" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feTile",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "class", "style", "in" ],
        defaults: &.{},
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "feTurbulence",
        attrs_groups: &[ "core", "presentation", "filterPrimitive" ],
        attrs: &[ "baseFrequency", "class", "numOctaves", "seed", "stitchTiles", "style", "type" ],
        defaults: &[
            ElemKeyVal{ key: "baseFrequency", val: "0" },
            ElemKeyVal{ key: "numOctaves", val: "1" },
            ElemKeyVal{ key: "seed", val: "0" },
            ElemKeyVal{ key: "stitchTiles", val: "noStitch" },
            ElemKeyVal{ key: "type", val: "turbulence" },
        ],
        content_groups: &.{},
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "filter",
        attrs_groups: &[ "core", "presentation", "xlink" ],
        attrs: &[ "class", "externalResourcesRequired", "filterRes", "filterUnits", "height", "href", "primitiveUnits", "style", "width", "x", "xlink:href", "y" ],
        defaults: &[
            ElemKeyVal{ key: "primitiveUnits", val: "userSpaceOnUse" },
            ElemKeyVal{ key: "x", val: "-10%" },
            ElemKeyVal{ key: "y", val: "-10%" },
            ElemKeyVal{ key: "width", val: "120%" },
            ElemKeyVal{ key: "height", val: "120%" },
        ],
        content_groups: &[ "descriptive", "filterPrimitive" ],
        content: &[ "animate", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "filterRes" ],
    },
    ElemSpec{
        name: "font",
        attrs_groups: &[ "core", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "horiz-adv-x", "horiz-origin-x", "horiz-origin-y", "style", "vert-adv-y", "vert-origin-x", "vert-origin-y" ],
        defaults: &[
            ElemKeyVal{ key: "horiz-origin-x", val: "0" },
            ElemKeyVal{ key: "horiz-origin-y", val: "0" },
        ],
        content_groups: &[ "descriptive" ],
        content: &[ "font-face", "glyph", "hkern", "missing-glyph", "vkern" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "horiz-origin-x", "horiz-origin-y", "vert-adv-y", "vert-origin-x", "vert-origin-y" ],
    },
    ElemSpec{
        name: "font-face",
        attrs_groups: &[ "core" ],
        attrs: &[ "font-family", "font-style", "font-variant", "font-weight", "font-stretch", "font-size", "unicode-range", "units-per-em", "panose-1", "stemv", "stemh", "slope", "cap-height", "x-height", "accent-height", "ascent", "descent", "widths", "bbox", "ideographic", "alphabetic", "mathematical", "hanging", "v-ideographic", "v-alphabetic", "v-mathematical", "v-hanging", "underline-position", "underline-thickness", "strikethrough-position", "strikethrough-thickness", "overline-position", "overline-thickness" ],
        defaults: &[
            ElemKeyVal{ key: "font-style", val: "all" },
            ElemKeyVal{ key: "font-variant", val: "normal" },
            ElemKeyVal{ key: "font-weight", val: "all" },
            ElemKeyVal{ key: "font-stretch", val: "normal" },
            ElemKeyVal{ key: "unicode-range", val: "U+0-10FFFF" },
            ElemKeyVal{ key: "units-per-em", val: "1000" },
            ElemKeyVal{ key: "panose-1", val: "0 0 0 0 0 0 0 0 0 0" },
            ElemKeyVal{ key: "slope", val: "0" },
        ],
        content_groups: &[ "descriptive" ],
        content: &[ "font-face-src" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "accent-height", "alphabetic", "ascent", "bbox", "cap-height", "descent", "hanging", "ideographic", "mathematical", "panose-1", "slope", "stemh", "stemv", "unicode-range", "units-per-em", "v-alphabetic", "v-hanging", "v-ideographic", "v-mathematical", "widths", "x-height" ],
    },
    ElemSpec{
        name: "font-face-format",
        attrs_groups: &[ "core" ],
        attrs: &[ "string" ],
        defaults: &.{},
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "string" ],
    },
    ElemSpec{
        name: "font-face-name",
        attrs_groups: &[ "core" ],
        attrs: &[ "name" ],
        defaults: &.{},
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "name" ],
    },
    ElemSpec{
        name: "font-face-src",
        attrs_groups: &[ "core" ],
        attrs: &.{},
        defaults: &.{},
        content_groups: &.{},
        content: &[ "font-face-name", "font-face-uri" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "font-face-uri",
        attrs_groups: &[ "core", "xlink" ],
        attrs: &[ "href", "xlink:href" ],
        defaults: &.{},
        content_groups: &.{},
        content: &[ "font-face-format" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "foreignObject",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "height", "style", "transform", "width", "x", "y" ],
        defaults: &[
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
        ],
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "g",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "style", "transform" ],
        defaults: &.{},
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "glyph",
        attrs_groups: &[ "core", "presentation" ],
        attrs: &[ "arabic-form", "class", "d", "glyph-name", "horiz-adv-x", "lang", "orientation", "style", "unicode", "vert-adv-y", "vert-origin-x", "vert-origin-y" ],
        defaults: &[
            ElemKeyVal{ key: "arabic-form", val: "initial" },
        ],
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "arabic-form", "glyph-name", "horiz-adv-x", "orientation", "unicode", "vert-adv-y", "vert-origin-x", "vert-origin-y" ],
    },
    ElemSpec{
        name: "glyphRef",
        attrs_groups: &[ "core", "presentation" ],
        attrs: &[ "class", "d", "horiz-adv-x", "style", "vert-adv-y", "vert-origin-x", "vert-origin-y" ],
        defaults: &.{},
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "horiz-adv-x", "vert-adv-y", "vert-origin-x", "vert-origin-y" ],
    },
    ElemSpec{
        name: "hatch",
        attrs_groups: &[ "core", "presentation", "xlink" ],
        attrs: &[ "class", "hatchContentUnits", "hatchUnits", "pitch", "rotate", "style", "transform", "x", "y" ],
        defaults: &[
            ElemKeyVal{ key: "hatchUnits", val: "objectBoundingBox" },
            ElemKeyVal{ key: "hatchContentUnits", val: "userSpaceOnUse" },
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
            ElemKeyVal{ key: "pitch", val: "0" },
            ElemKeyVal{ key: "rotate", val: "0" },
        ],
        content_groups: &[ "animation", "descriptive" ],
        content: &[ "hatchPath" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "hatchPath",
        attrs_groups: &[ "core", "presentation", "xlink" ],
        attrs: &[ "class", "style", "d", "offset" ],
        defaults: &[
            ElemKeyVal{ key: "offset", val: "0" },
        ],
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "hkern",
        attrs_groups: &[ "core" ],
        attrs: &[ "u1", "g1", "u2", "g2", "k" ],
        defaults: &.{},
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "g1", "g2", "k", "u1", "u2" ],
    },
    ElemSpec{
        name: "image",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation", "xlink" ],
        attrs: &[ "class", "externalResourcesRequired", "height", "href", "preserveAspectRatio", "style", "transform", "width", "x", "xlink:href", "y" ],
        defaults: &[
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
            ElemKeyVal{ key: "preserveAspectRatio", val: "xMidYMid meet" },
        ],
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "line",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "style", "transform", "x1", "x2", "y1", "y2" ],
        defaults: &[
            ElemKeyVal{ key: "x1", val: "0" },
            ElemKeyVal{ key: "y1", val: "0" },
            ElemKeyVal{ key: "x2", val: "0" },
            ElemKeyVal{ key: "y2", val: "0" },
        ],
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "linearGradient",
        attrs_groups: &[ "core", "presentation", "xlink" ],
        attrs: &[ "class", "externalResourcesRequired", "gradientTransform", "gradientUnits", "href", "spreadMethod", "style", "x1", "x2", "xlink:href", "y1", "y2" ],
        defaults: &[
            ElemKeyVal{ key: "x1", val: "0" },
            ElemKeyVal{ key: "y1", val: "0" },
            ElemKeyVal{ key: "x2", val: "100%" },
            ElemKeyVal{ key: "y2", val: "0" },
            ElemKeyVal{ key: "spreadMethod", val: "pad" },
        ],
        content_groups: &[ "descriptive" ],
        content: &[ "animate", "animateTransform", "set", "stop" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "marker",
        attrs_groups: &[ "core", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "markerHeight", "markerUnits", "markerWidth", "orient", "preserveAspectRatio", "refX", "refY", "style", "viewBox" ],
        defaults: &[
            ElemKeyVal{ key: "markerUnits", val: "strokeWidth" },
            ElemKeyVal{ key: "refX", val: "0" },
            ElemKeyVal{ key: "refY", val: "0" },
            ElemKeyVal{ key: "markerWidth", val: "3" },
            ElemKeyVal{ key: "markerHeight", val: "3" },
        ],
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "mask",
        attrs_groups: &[ "conditionalProcessing", "core", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "height", "mask-type", "maskContentUnits", "maskUnits", "style", "width", "x", "y" ],
        defaults: &[
            ElemKeyVal{ key: "maskUnits", val: "objectBoundingBox" },
            ElemKeyVal{ key: "maskContentUnits", val: "userSpaceOnUse" },
            ElemKeyVal{ key: "x", val: "-10%" },
            ElemKeyVal{ key: "y", val: "-10%" },
            ElemKeyVal{ key: "width", val: "120%" },
            ElemKeyVal{ key: "height", val: "120%" },
        ],
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "metadata",
        attrs_groups: &[ "core" ],
        attrs: &.{},
        defaults: &.{},
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "missing-glyph",
        attrs_groups: &[ "core", "presentation" ],
        attrs: &[ "class", "d", "horiz-adv-x", "style", "vert-adv-y", "vert-origin-x", "vert-origin-y" ],
        defaults: &.{},
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "horiz-adv-x", "vert-adv-y", "vert-origin-x", "vert-origin-y" ],
    },
    ElemSpec{
        name: "mpath",
        attrs_groups: &[ "core", "xlink" ],
        attrs: &[ "externalResourcesRequired", "href", "xlink:href" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "path",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "d", "externalResourcesRequired", "pathLength", "style", "transform" ],
        defaults: &.{},
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "pattern",
        attrs_groups: &[ "conditionalProcessing", "core", "presentation", "xlink" ],
        attrs: &[ "class", "externalResourcesRequired", "height", "href", "patternContentUnits", "patternTransform", "patternUnits", "preserveAspectRatio", "style", "viewBox", "width", "x", "xlink:href", "y" ],
        defaults: &[
            ElemKeyVal{ key: "patternUnits", val: "objectBoundingBox" },
            ElemKeyVal{ key: "patternContentUnits", val: "userSpaceOnUse" },
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
            ElemKeyVal{ key: "width", val: "0" },
            ElemKeyVal{ key: "height", val: "0" },
            ElemKeyVal{ key: "preserveAspectRatio", val: "xMidYMid meet" },
        ],
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "polygon",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "points", "style", "transform" ],
        defaults: &.{},
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "polyline",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "points", "style", "transform" ],
        defaults: &.{},
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "radialGradient",
        attrs_groups: &[ "core", "presentation", "xlink" ],
        attrs: &[ "class", "cx", "cy", "externalResourcesRequired", "fr", "fx", "fy", "gradientTransform", "gradientUnits", "href", "r", "spreadMethod", "style", "xlink:href" ],
        defaults: &[
            ElemKeyVal{ key: "gradientUnits", val: "objectBoundingBox" },
            ElemKeyVal{ key: "cx", val: "50%" },
            ElemKeyVal{ key: "cy", val: "50%" },
            ElemKeyVal{ key: "r", val: "50%" },
        ],
        content_groups: &[ "descriptive" ],
        content: &[ "animate", "animateTransform", "set", "stop" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "meshGradient",
        attrs_groups: &[ "core", "presentation", "xlink" ],
        attrs: &[ "class", "style", "x", "y", "gradientUnits", "transform" ],
        defaults: &.{},
        content_groups: &[ "descriptive", "paintServer", "animation" ],
        content: &[ "meshRow" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "meshRow",
        attrs_groups: &[ "core", "presentation" ],
        attrs: &[ "class", "style" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &[ "meshPatch" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "meshPatch",
        attrs_groups: &[ "core", "presentation" ],
        attrs: &[ "class", "style" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &[ "stop" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "rect",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "height", "rx", "ry", "style", "transform", "width", "x", "y" ],
        defaults: &[
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
        ],
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "script",
        attrs_groups: &[ "core", "xlink" ],
        attrs: &[ "externalResourcesRequired", "type", "href", "xlink:href" ],
        defaults: &.{},
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "set",
        attrs_groups: &[ "animation", "animationAttributeTarget", "animationTiming", "conditionalProcessing", "core", "xlink" ],
        attrs: &[ "externalResourcesRequired", "to" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "solidColor",
        attrs_groups: &[ "core", "presentation" ],
        attrs: &[ "class", "style" ],
        defaults: &.{},
        content_groups: &[ "paintServer" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "stop",
        attrs_groups: &[ "core", "presentation" ],
        attrs: &[ "class", "style", "offset", "path" ],
        defaults: &.{},
        content_groups: &.{},
        content: &[ "animate", "animateColor", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "style",
        attrs_groups: &[ "core" ],
        attrs: &[ "type", "media", "title" ],
        defaults: &[
            ElemKeyVal{ key: "type", val: "text/css" },
        ],
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "svg",
        attrs_groups: &[ "conditionalProcessing", "core", "documentEvent", "graphicalEvent", "presentation" ],
        attrs: &[ "baseProfile", "class", "contentScriptType", "contentStyleType", "height", "preserveAspectRatio", "style", "version", "viewBox", "width", "x", "y", "zoomAndPan" ],
        defaults: &[
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
            ElemKeyVal{ key: "width", val: "100%" },
            ElemKeyVal{ key: "height", val: "100%" },
            ElemKeyVal{ key: "preserveAspectRatio", val: "xMidYMid meet" },
            ElemKeyVal{ key: "zoomAndPan", val: "magnify" },
            ElemKeyVal{ key: "version", val: "1.1" },
            ElemKeyVal{ key: "baseProfile", val: "none" },
            ElemKeyVal{ key: "contentScriptType", val: "application/ecmascript" },
            ElemKeyVal{ key: "contentStyleType", val: "text/css" },
        ],
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &[ "version" ],
        deprecated_unsafe: &[ "baseProfile", "contentScriptType", "contentStyleType", "zoomAndPan" ],
    },
    ElemSpec{
        name: "switch",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "style", "transform" ],
        defaults: &.{},
        content_groups: &[ "animation", "descriptive", "shape" ],
        content: &[ "a", "foreignObject", "g", "image", "svg", "switch", "text", "use" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "symbol",
        attrs_groups: &[ "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "externalResourcesRequired", "preserveAspectRatio", "refX", "refY", "style", "viewBox" ],
        defaults: &[
            ElemKeyVal{ key: "refX", val: "0" },
            ElemKeyVal{ key: "refY", val: "0" },
        ],
        content_groups: &[ "animation", "descriptive", "paintServer", "shape", "structural" ],
        content: &[ "a", "altGlyphDef", "clipPath", "color-profile", "cursor", "filter", "font-face", "font", "foreignObject", "image", "marker", "mask", "pattern", "script", "style", "switch", "text", "view" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "text",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "dx", "dy", "externalResourcesRequired", "lengthAdjust", "rotate", "style", "textLength", "transform", "x", "y" ],
        defaults: &[
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
            ElemKeyVal{ key: "lengthAdjust", val: "spacing" },
        ],
        content_groups: &[ "animation", "descriptive", "textContentChild" ],
        content: &[ "a" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "textPath",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation", "xlink" ],
        attrs: &[ "class", "d", "externalResourcesRequired", "href", "method", "spacing", "startOffset", "style", "xlink:href" ],
        defaults: &[
            ElemKeyVal{ key: "startOffset", val: "0" },
            ElemKeyVal{ key: "method", val: "align" },
            ElemKeyVal{ key: "spacing", val: "exact" },
        ],
        content_groups: &[ "descriptive" ],
        content: &[ "a", "altGlyph", "animate", "animateColor", "set", "tref", "tspan" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "title",
        attrs_groups: &[ "core" ],
        attrs: &[ "class", "style" ],
        defaults: &.{},
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "tref",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation", "xlink" ],
        attrs: &[ "class", "externalResourcesRequired", "href", "style", "xlink:href" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &[ "animate", "animateColor", "set" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "tspan",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation" ],
        attrs: &[ "class", "dx", "dy", "externalResourcesRequired", "lengthAdjust", "rotate", "style", "textLength", "x", "y" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &[ "a", "altGlyph", "animate", "animateColor", "set", "tref", "tspan" ],
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "use",
        attrs_groups: &[ "conditionalProcessing", "core", "graphicalEvent", "presentation", "xlink" ],
        attrs: &[ "class", "externalResourcesRequired", "height", "href", "style", "transform", "width", "x", "xlink:href", "y" ],
        defaults: &[
            ElemKeyVal{ key: "x", val: "0" },
            ElemKeyVal{ key: "y", val: "0" },
        ],
        content_groups: &[ "animation", "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &.{},
    },
    ElemSpec{
        name: "view",
        attrs_groups: &[ "core" ],
        attrs: &[ "externalResourcesRequired", "preserveAspectRatio", "viewBox", "viewTarget", "zoomAndPan" ],
        defaults: &.{},
        content_groups: &[ "descriptive" ],
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "viewTarget", "zoomAndPan" ],
    },
    ElemSpec{
        name: "vkern",
        attrs_groups: &[ "core" ],
        attrs: &[ "u1", "g1", "u2", "g2", "k" ],
        defaults: &.{},
        content_groups: &.{},
        content: &.{},
        deprecated_safe: &.{},
        deprecated_unsafe: &[ "g1", "g2", "k", "u1", "u2" ],
    },
];

pub fn findElemSpec(name: []const u8): ElemSpec? {
    let i: usize = 0;
    while (i < ELEM_SPECS.len) : (i += 1) {
        if (std.mem.eql(u8, ELEM_SPECS[i].name, name)) return ELEM_SPECS[i];
    }
    return null;
}

pub fn isKnownElem(name: []const u8): bool {
    return findElemSpec(name) != null;
}

pub fn isTextElem(name: []const u8): bool {
    return sliceContainsStr(TEXT_ELEMS, name);
}

pub fn isPathElem(name: []const u8): bool {
    return sliceContainsStr(PATH_ELEMS, name);
}

pub fn isShapeElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_SHAPE, name);
}

pub fn isContainerElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_CONTAINER, name);
}

pub fn isNonRenderingElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_NON_RENDERING, name);
}

pub fn isAnimationElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_ANIMATION, name);
}

pub fn isDescriptiveElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_DESCRIPTIVE, name);
}

pub fn isStructuralElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_STRUCTURAL, name);
}

pub fn isPaintServerElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_PAINT_SERVER, name);
}

pub fn isTextContentElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_TEXT_CONTENT, name);
}

pub fn isTextContentChildElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_TEXT_CONTENT_CHILD, name);
}

pub fn isFilterPrimitiveElem(name: []const u8): bool {
    return sliceContainsStr(ELEMS_GROUP_FILTER_PRIMITIVE, name);
}

pub fn isEditorNamespace(uri: []const u8): bool {
    return sliceContainsStr(EDITOR_NAMESPACES, uri);
}

pub fn getElemGroup(group_name: []const u8): ([]const []const u8)? {
    let i: usize = 0;
    while (i < ELEMS_GROUPS.len) : (i += 1) {
        if (std.mem.eql(u8, ELEMS_GROUPS[i].name, group_name)) return ELEMS_GROUPS[i].elems;
    }
    return null;
}

pub fn isElemAllowedChild(parent_name: []const u8, child_name: []const u8): bool {
    const spec_opt = findElemSpec(parent_name);
    if (spec := spec_opt) {
        if (spec.content.len == 0 && spec.content_groups.len == 0) return true;
        if (sliceContainsStr(spec.content, child_name)) return true;
        let i: usize = 0;
        while (i < spec.content_groups.len) : (i += 1) {
            if (grp := getElemGroup(spec.content_groups[i])) {
                if (sliceContainsStr(grp, child_name)) return true;
            }
        }
        return false;
    }
    return true;
}

pub fn findElemDefaultAttr(elem_name: []const u8, attr_name: []const u8): ([]const u8)? {
    if (spec := findElemSpec(elem_name)) {
        let i: usize = 0;
        while (i < spec.defaults.len) : (i += 1) {
            if (std.mem.eql(u8, spec.defaults[i].key, attr_name)) return spec.defaults[i].val;
        }
    }
    return null;
}

pub fn isElemDeprecatedSafeAttr(elem_name: []const u8, attr_name: []const u8): bool {
    if (spec := findElemSpec(elem_name)) {
        return sliceContainsStr(spec.deprecated_safe, attr_name);
    }
    return false;
}

pub fn isElemDeprecatedUnsafeAttr(elem_name: []const u8, attr_name: []const u8): bool {
    if (spec := findElemSpec(elem_name)) {
        return sliceContainsStr(spec.deprecated_unsafe, attr_name);
    }
    return false;
}

pub fn isDynamicPseudoClass(name: []const u8): bool {
    return sliceContainsStr(PSEUDO_CLASS_DISPLAY_STATE, name) ||
        sliceContainsStr(PSEUDO_CLASS_INPUT, name) ||
        sliceContainsStr(PSEUDO_CLASS_RESOURCE_STATE, name) ||
        sliceContainsStr(PSEUDO_CLASS_TIME_DIMENSIONAL, name) ||
        sliceContainsStr(PSEUDO_CLASS_USER_ACTION, name);
}
