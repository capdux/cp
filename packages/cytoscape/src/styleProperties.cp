// Cytoscape Style Property Registry: all ~100+ style properties, types, defaults, and enum keywords
// Ported from cytoscape/src/style/properties.mjs
const std = @import("std");
import { eqlIgnoreCase, trimAscii } from "./util.cp";

pub enum StylePropType {
    Color,
    Number,
    Size,
    Opacity,
    Angle,
    Keyword,
    String,
    NumberList,
    Percent,
    Time,
}

pub enum StylePropGroup {
    Node,
    Edge,
    Core,
    Label,
    Visibility,
    Transition,
    Overlay,
}

pub struct StylePropSpec {
    pub name: []const u8,
    pub propType: StylePropType,
    pub group: StylePropGroup,
    pub defaultVal: []const u8,
    pub minVal: f64 = -std.math.inf(f64),
    pub maxVal: f64 = std.math.inf(f64),
}

pub const STYLE_PROPERTIES: [96]StylePropSpec = .{
    // Node body geometry & appearance
    .{ name: "width", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "30px", minVal: 0.0 },
    .{ name: "height", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "30px", minVal: 0.0 },
    .{ name: "shape", propType: StylePropType.Keyword, group: StylePropGroup.Node, defaultVal: "ellipse" },
    .{ name: "shape-polygon-points", propType: StylePropType.NumberList, group: StylePropGroup.Node, defaultVal: "" },
    .{ name: "background-color", propType: StylePropType.Color, group: StylePropGroup.Node, defaultVal: "#999999" },
    .{ name: "background-blacken", propType: StylePropType.Number, group: StylePropGroup.Node, defaultVal: "0", minVal: -1.0, maxVal: 1.0 },
    .{ name: "background-opacity", propType: StylePropType.Opacity, group: StylePropGroup.Node, defaultVal: "1", minVal: 0.0, maxVal: 1.0 },
    .{ name: "background-fill", propType: StylePropType.Keyword, group: StylePropGroup.Node, defaultVal: "solid" },
    .{ name: "background-gradient-direction", propType: StylePropType.Keyword, group: StylePropGroup.Node, defaultVal: "to-bottom" },
    .{ name: "border-width", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "0px", minVal: 0.0 },
    .{ name: "border-style", propType: StylePropType.Keyword, group: StylePropGroup.Node, defaultVal: "solid" },
    .{ name: "border-color", propType: StylePropType.Color, group: StylePropGroup.Node, defaultVal: "#000000" },
    .{ name: "border-opacity", propType: StylePropType.Opacity, group: StylePropGroup.Node, defaultVal: "1", minVal: 0.0, maxVal: 1.0 },
    .{ name: "border-position", propType: StylePropType.Keyword, group: StylePropGroup.Node, defaultVal: "center" },
    .{ name: "outline-width", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "0px", minVal: 0.0 },
    .{ name: "outline-style", propType: StylePropType.Keyword, group: StylePropGroup.Node, defaultVal: "solid" },
    .{ name: "outline-color", propType: StylePropType.Color, group: StylePropGroup.Node, defaultVal: "#000000" },
    .{ name: "outline-opacity", propType: StylePropType.Opacity, group: StylePropGroup.Node, defaultVal: "1", minVal: 0.0, maxVal: 1.0 },
    .{ name: "outline-offset", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "0px" },
    .{ name: "corner-radius", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "auto", minVal: 0.0 },
    .{ name: "padding", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "0px", minVal: 0.0 },
    .{ name: "padding-relative-to", propType: StylePropType.Keyword, group: StylePropGroup.Node, defaultVal: "width" },
    .{ name: "compound-sizing-wrt-labels", propType: StylePropType.Keyword, group: StylePropGroup.Node, defaultVal: "include" },
    .{ name: "min-width", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "0px", minVal: 0.0 },
    .{ name: "min-width-bias-left", propType: StylePropType.Percent, group: StylePropGroup.Node, defaultVal: "50%" },
    .{ name: "min-width-bias-right", propType: StylePropType.Percent, group: StylePropGroup.Node, defaultVal: "50%" },
    .{ name: "min-height", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "0px", minVal: 0.0 },
    .{ name: "min-height-bias-top", propType: StylePropType.Percent, group: StylePropGroup.Node, defaultVal: "50%" },
    .{ name: "min-height-bias-bottom", propType: StylePropType.Percent, group: StylePropGroup.Node, defaultVal: "50%" },
    // Ghost / shadow
    .{ name: "ghost", propType: StylePropType.Keyword, group: StylePropGroup.Node, defaultVal: "no" },
    .{ name: "ghost-offset-x", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "0px" },
    .{ name: "ghost-offset-y", propType: StylePropType.Size, group: StylePropGroup.Node, defaultVal: "0px" },
    .{ name: "ghost-opacity", propType: StylePropType.Opacity, group: StylePropGroup.Node, defaultVal: "0", minVal: 0.0, maxVal: 1.0 },
    // Edge line & curve properties
    .{ name: "curve-style", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "haystack" },
    .{ name: "line-color", propType: StylePropType.Color, group: StylePropGroup.Edge, defaultVal: "#999999" },
    .{ name: "line-style", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "solid" },
    .{ name: "line-cap", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "butt" },
    .{ name: "line-opacity", propType: StylePropType.Opacity, group: StylePropGroup.Edge, defaultVal: "1", minVal: 0.0, maxVal: 1.0 },
    .{ name: "line-dash-pattern", propType: StylePropType.NumberList, group: StylePropGroup.Edge, defaultVal: "6 3" },
    .{ name: "line-dash-offset", propType: StylePropType.Number, group: StylePropGroup.Edge, defaultVal: "0" },
    .{ name: "line-fill", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "solid" },
    .{ name: "haystack-radius", propType: StylePropType.Number, group: StylePropGroup.Edge, defaultVal: "0", minVal: 0.0, maxVal: 1.0 },
    .{ name: "control-point-step-size", propType: StylePropType.Size, group: StylePropGroup.Edge, defaultVal: "40px", minVal: 0.0 },
    .{ name: "control-point-distance", propType: StylePropType.Size, group: StylePropGroup.Edge, defaultVal: "0px" },
    .{ name: "control-point-distances", propType: StylePropType.NumberList, group: StylePropGroup.Edge, defaultVal: "" },
    .{ name: "control-point-weight", propType: StylePropType.Number, group: StylePropGroup.Edge, defaultVal: "0.5" },
    .{ name: "control-point-weights", propType: StylePropType.NumberList, group: StylePropGroup.Edge, defaultVal: "0.5" },
    .{ name: "segment-distances", propType: StylePropType.NumberList, group: StylePropGroup.Edge, defaultVal: "20" },
    .{ name: "segment-weights", propType: StylePropType.NumberList, group: StylePropGroup.Edge, defaultVal: "0.5" },
    .{ name: "taxi-direction", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "auto" },
    .{ name: "taxi-turn", propType: StylePropType.Size, group: StylePropGroup.Edge, defaultVal: "50%" },
    .{ name: "taxi-turn-min-distance", propType: StylePropType.Size, group: StylePropGroup.Edge, defaultVal: "10px", minVal: 0.0 },
    .{ name: "taxi-radius", propType: StylePropType.Size, group: StylePropGroup.Edge, defaultVal: "0px", minVal: 0.0 },
    .{ name: "loop-direction", propType: StylePropType.Angle, group: StylePropGroup.Edge, defaultVal: "-45deg" },
    .{ name: "loop-sweep", propType: StylePropType.Angle, group: StylePropGroup.Edge, defaultVal: "-90deg" },
    .{ name: "edge-distances", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "intersection" },
    .{ name: "source-endpoint", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "outside-to-node" },
    .{ name: "target-endpoint", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "outside-to-node" },
    .{ name: "source-distance-from-node", propType: StylePropType.Size, group: StylePropGroup.Edge, defaultVal: "0px", minVal: 0.0 },
    .{ name: "target-distance-from-node", propType: StylePropType.Size, group: StylePropGroup.Edge, defaultVal: "0px", minVal: 0.0 },
    // Edge arrows
    .{ name: "arrow-scale", propType: StylePropType.Number, group: StylePropGroup.Edge, defaultVal: "1", minVal: 0.01 },
    .{ name: "source-arrow-color", propType: StylePropType.Color, group: StylePropGroup.Edge, defaultVal: "#999999" },
    .{ name: "source-arrow-shape", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "none" },
    .{ name: "source-arrow-fill", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "filled" },
    .{ name: "mid-source-arrow-color", propType: StylePropType.Color, group: StylePropGroup.Edge, defaultVal: "#999999" },
    .{ name: "mid-source-arrow-shape", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "none" },
    .{ name: "mid-source-arrow-fill", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "filled" },
    .{ name: "target-arrow-color", propType: StylePropType.Color, group: StylePropGroup.Edge, defaultVal: "#999999" },
    .{ name: "target-arrow-shape", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "none" },
    .{ name: "target-arrow-fill", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "filled" },
    .{ name: "mid-target-arrow-color", propType: StylePropType.Color, group: StylePropGroup.Edge, defaultVal: "#999999" },
    .{ name: "mid-target-arrow-shape", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "none" },
    .{ name: "mid-target-arrow-fill", propType: StylePropType.Keyword, group: StylePropGroup.Edge, defaultVal: "filled" },
    // Labels & Typography
    .{ name: "label", propType: StylePropType.String, group: StylePropGroup.Label, defaultVal: "" },
    .{ name: "source-label", propType: StylePropType.String, group: StylePropGroup.Label, defaultVal: "" },
    .{ name: "target-label", propType: StylePropType.String, group: StylePropGroup.Label, defaultVal: "" },
    .{ name: "color", propType: StylePropType.Color, group: StylePropGroup.Label, defaultVal: "#000000" },
    .{ name: "text-opacity", propType: StylePropType.Opacity, group: StylePropGroup.Label, defaultVal: "1", minVal: 0.0, maxVal: 1.0 },
    .{ name: "font-family", propType: StylePropType.String, group: StylePropGroup.Label, defaultVal: "Helvetica Neue, Helvetica, sans-serif" },
    .{ name: "font-size", propType: StylePropType.Size, group: StylePropGroup.Label, defaultVal: "16px", minVal: 0.0 },
    .{ name: "font-style", propType: StylePropType.Keyword, group: StylePropGroup.Label, defaultVal: "normal" },
    .{ name: "font-weight", propType: StylePropType.Keyword, group: StylePropGroup.Label, defaultVal: "normal" },
    .{ name: "text-halign", propType: StylePropType.Keyword, group: StylePropGroup.Label, defaultVal: "center" },
    .{ name: "text-valign", propType: StylePropType.Keyword, group: StylePropGroup.Label, defaultVal: "top" },
    .{ name: "text-wrap", propType: StylePropType.Keyword, group: StylePropGroup.Label, defaultVal: "none" },
    .{ name: "text-max-width", propType: StylePropType.Size, group: StylePropGroup.Label, defaultVal: "9999px", minVal: 0.0 },
    .{ name: "text-margin-x", propType: StylePropType.Size, group: StylePropGroup.Label, defaultVal: "0px" },
    .{ name: "text-margin-y", propType: StylePropType.Size, group: StylePropGroup.Label, defaultVal: "0px" },
    .{ name: "text-rotation", propType: StylePropType.Angle, group: StylePropGroup.Label, defaultVal: "0rad" },
    // Visibility, Z-order, Events & Overlay
    .{ name: "display", propType: StylePropType.Keyword, group: StylePropGroup.Visibility, defaultVal: "element" },
    .{ name: "visibility", propType: StylePropType.Keyword, group: StylePropGroup.Visibility, defaultVal: "visible" },
    .{ name: "opacity", propType: StylePropType.Opacity, group: StylePropGroup.Visibility, defaultVal: "1", minVal: 0.0, maxVal: 1.0 },
    .{ name: "z-index", propType: StylePropType.Number, group: StylePropGroup.Visibility, defaultVal: "0" },
    .{ name: "z-compound-depth", propType: StylePropType.Keyword, group: StylePropGroup.Visibility, defaultVal: "auto" },
    .{ name: "z-index-compare", propType: StylePropType.Keyword, group: StylePropGroup.Visibility, defaultVal: "auto" },
    .{ name: "events", propType: StylePropType.Keyword, group: StylePropGroup.Visibility, defaultVal: "yes" },
};

pub fn lookupStyleProperty(name: []const u8): StylePropSpec? {
    const trimmed = trimAscii(name);
    // Alias: "content" -> "label"
    const canonical = if (eqlIgnoreCase(trimmed, "content")) "label" else trimmed;
    for (spec of STYLE_PROPERTIES) {
        if (eqlIgnoreCase(spec.name, canonical)) return spec;
    }
    return null;
}

pub fn isValidNodeShapeName(name: []const u8): bool {
    const shapes: [25][]const u8 = .{
        "ellipse", "triangle", "round-triangle", "rectangle", "round-rectangle",
        "bottom-round-rectangle", "cut-rectangle", "barrel", "rhomboid", "diamond",
        "round-diamond", "pentagon", "round-pentagon", "hexagon", "round-hexagon",
        "concave-hexagon", "heptagon", "round-heptagon", "octagon", "round-octagon",
        "star", "tag", "round-tag", "vee", "polygon",
    };
    for (s of shapes) {
        if (eqlIgnoreCase(s, name)) return true;
    }
    return false;
}

pub fn isValidArrowShapeName(name: []const u8): bool {
    const shapes: [12][]const u8 = .{
        "none", "triangle", "triangle-tee", "circle-triangle", "triangle-cross",
        "triangle-backcurve", "vee", "tee", "square", "circle", "diamond", "chevron",
    };
    for (s of shapes) {
        if (eqlIgnoreCase(s, name)) return true;
    }
    return false;
}

pub fn isValidCurveStyleName(name: []const u8): bool {
    const styles: [7][]const u8 = .{
        "haystack", "straight", "bezier", "unbundled-bezier", "segments", "taxi", "straight-triangle",
    };
    for (s of styles) {
        if (eqlIgnoreCase(s, name)) return true;
    }
    return false;
}
