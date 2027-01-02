// Cytoscape StyleSheet, StyleRule, ComputedStyle, Cascading Specificity, and Default Stylesheet
// Ported from cytoscape/src/style/{index.mjs, apply.mjs, bypass.mjs, stylesheet.mjs}
const std = @import("std");
import { ManagedVec } from "cap:col";
import { Selector, parseSelector } from "./selector.cp";
import { StyleDecl, ParsedStyleValue, parseStyleValue, parseCssStylesheet } from "./styleParser.cp";
import { RgbaColor, parseColor } from "./colors.cp";
import { PropertyMap, eqlIgnoreCase, camelToDash } from "./util.cp";

pub struct StyleRule {
    pub selector: Selector,
    pub declarations: ManagedVec<StyleDecl> = ManagedVec<StyleDecl>.init(std.heap.page_allocator),
    pub order: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.selector.deinit(allocator);
        let i: usize = 0;
        while (i < _.declarations.items.len) {
            _.declarations.items[i].deinit(allocator);
            i += 1;
        }
        _.declarations.deinit();
    }

    pub fn specificity(): u32 {
        return _.selector.specificity();
    }

    pub fn setProp(*_, allocator: std.mem.Allocator, name: []const u8, valStr: []const u8): !void {
        const canon = try camelToDash(allocator, name);
        defer { unsafe { allocator.free(canon); } }
        const parsed = try parseStyleValue(allocator, valStr);
        let i: usize = 0;
        while (i < _.declarations.items.len) {
            if (eqlIgnoreCase(_.declarations.items[i].name, canon)) {
                _.declarations.items[i].value.deinit(allocator);
                _.declarations.items[i].value = parsed;
                return;
            }
            i += 1;
        }
        const nameCopy = try unsafe { allocator.dupe(u8, canon) };
        if (_.declarations.capacity() == 0 && _.declarations.length() == 0) _.declarations.alloc = allocator;
        try _.declarations.push(StyleDecl{ name: nameCopy, value: parsed });
    }
}

/// Resolved computed style for a single element (after cascading rules + bypasses + data mappers).
pub struct ComputedStyle {
    pub width: f64 = 30.0,
    pub height: f64 = 30.0,
    pub shape: []const u8 = "ellipse",
    pub backgroundColor: RgbaColor = RgbaColor{ r: 153, g: 153, b: 153, a: 1.0 },
    pub backgroundOpacity: f64 = 1.0,
    pub borderWidth: f64 = 0.0,
    pub borderColor: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 1.0 },
    pub borderOpacity: f64 = 1.0,
    pub padding: f64 = 0.0,
    pub cornerRadius: f64 = -1.0, // < 0 means "auto"
    // Edge
    pub curveStyle: []const u8 = "haystack",
    pub lineColor: RgbaColor = RgbaColor{ r: 153, g: 153, b: 153, a: 1.0 },
    pub lineStyle: []const u8 = "solid",
    pub lineOpacity: f64 = 1.0,
    pub lineWidth: f64 = 3.0,
    pub arrowScale: f64 = 1.0,
    pub sourceArrowShape: []const u8 = "none",
    pub targetArrowShape: []const u8 = "none",
    pub midSourceArrowShape: []const u8 = "none",
    pub midTargetArrowShape: []const u8 = "none",
    pub sourceArrowColor: RgbaColor = RgbaColor{ r: 153, g: 153, b: 153, a: 1.0 },
    pub targetArrowColor: RgbaColor = RgbaColor{ r: 153, g: 153, b: 153, a: 1.0 },
    pub controlPointStepSize: f64 = 40.0,
    pub controlPointDistance: f64 = 0.0,
    pub controlPointWeight: f64 = 0.5,
    pub haystackRadius: f64 = 0.0,
    pub taxiDirection: []const u8 = "auto",
    pub taxiTurn: f64 = 0.5,
    pub loopDirection: f64 = -0.7853981633974483, // -45deg
    pub loopSweep: f64 = -1.5707963267948966,     // -90deg
    // Label
    pub label: []u8 = "",
    pub color: RgbaColor = RgbaColor{ r: 0, g: 0, b: 0, a: 1.0 },
    pub textOpacity: f64 = 1.0,
    pub fontSize: f64 = 16.0,
    pub fontFamily: []const u8 = "Helvetica Neue, Helvetica, sans-serif",
    pub textHalign: []const u8 = "center",
    pub textValign: []const u8 = "top",
    pub textMarginX: f64 = 0.0,
    pub textMarginY: f64 = 0.0,
    // Visibility & z-order
    pub display: []const u8 = "element",
    pub visibility: []const u8 = "visible",
    pub opacity: f64 = 1.0,
    pub zIndex: i32 = 0,
    pub events: bool = true,

    pub static fn defaultNode(): ComputedStyle {
        return ComputedStyle{
            width: 30.0,
            height: 30.0,
            shape: "ellipse",
            lineWidth: 3.0,
        };
    }

    pub static fn defaultEdge(): ComputedStyle {
        return ComputedStyle{
            width: 3.0,
            height: 3.0,
            lineWidth: 3.0,
            curveStyle: "haystack",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.label.len > 0) unsafe { allocator.free(_.label); }
        _.label = "";
    }

    pub fn isDisplayed(): bool {
        return !eqlIgnoreCase(_.display, "none");
    }

    pub fn isVisible(): bool {
        return _.isDisplayed() && !eqlIgnoreCase(_.visibility, "hidden") && _.opacity > 0.0;
    }

    pub fn applyDecl(*_, allocator: std.mem.Allocator, decl: StyleDecl, data: PropertyMap, isEdge: bool): !void {
        const name = decl.name;
        const val = decl.value;
        if (eqlIgnoreCase(name, "width")) {
            const v = val.evalNumber(data, if (isEdge) 3.0 else 30.0);
            _.width = v;
            if (isEdge) _.lineWidth = v;
        } else if (eqlIgnoreCase(name, "height")) {
            _.height = val.evalNumber(data, 30.0);
        } else if (eqlIgnoreCase(name, "shape")) {
            _.shape = val.raw;
        } else if (eqlIgnoreCase(name, "background-color")) {
            _.backgroundColor = val.evalColor(allocator, data, _.backgroundColor);
        } else if (eqlIgnoreCase(name, "background-opacity")) {
            _.backgroundOpacity = val.evalNumber(data, 1.0);
        } else if (eqlIgnoreCase(name, "border-width")) {
            _.borderWidth = val.evalNumber(data, 0.0);
        } else if (eqlIgnoreCase(name, "border-color")) {
            _.borderColor = val.evalColor(allocator, data, _.borderColor);
        } else if (eqlIgnoreCase(name, "border-opacity")) {
            _.borderOpacity = val.evalNumber(data, 1.0);
        } else if (eqlIgnoreCase(name, "padding")) {
            _.padding = val.evalNumber(data, 0.0);
        } else if (eqlIgnoreCase(name, "corner-radius")) {
            if (eqlIgnoreCase(val.raw, "auto")) {
                _.cornerRadius = -1.0;
            } else {
                _.cornerRadius = val.evalNumber(data, -1.0);
            }
        } else if (eqlIgnoreCase(name, "curve-style")) {
            _.curveStyle = val.raw;
        } else if (eqlIgnoreCase(name, "line-color")) {
            _.lineColor = val.evalColor(allocator, data, _.lineColor);
        } else if (eqlIgnoreCase(name, "line-style")) {
            _.lineStyle = val.raw;
        } else if (eqlIgnoreCase(name, "line-opacity")) {
            _.lineOpacity = val.evalNumber(data, 1.0);
        } else if (eqlIgnoreCase(name, "arrow-scale")) {
            _.arrowScale = val.evalNumber(data, 1.0);
        } else if (eqlIgnoreCase(name, "source-arrow-shape")) {
            _.sourceArrowShape = val.raw;
        } else if (eqlIgnoreCase(name, "target-arrow-shape")) {
            _.targetArrowShape = val.raw;
        } else if (eqlIgnoreCase(name, "mid-source-arrow-shape")) {
            _.midSourceArrowShape = val.raw;
        } else if (eqlIgnoreCase(name, "mid-target-arrow-shape")) {
            _.midTargetArrowShape = val.raw;
        } else if (eqlIgnoreCase(name, "source-arrow-color")) {
            _.sourceArrowColor = val.evalColor(allocator, data, _.sourceArrowColor);
        } else if (eqlIgnoreCase(name, "target-arrow-color")) {
            _.targetArrowColor = val.evalColor(allocator, data, _.targetArrowColor);
        } else if (eqlIgnoreCase(name, "control-point-step-size")) {
            _.controlPointStepSize = val.evalNumber(data, 40.0);
        } else if (eqlIgnoreCase(name, "control-point-distance")) {
            _.controlPointDistance = val.evalNumber(data, 0.0);
        } else if (eqlIgnoreCase(name, "control-point-weight")) {
            _.controlPointWeight = val.evalNumber(data, 0.5);
        } else if (eqlIgnoreCase(name, "haystack-radius")) {
            _.haystackRadius = val.evalNumber(data, 0.0);
        } else if (eqlIgnoreCase(name, "taxi-direction")) {
            _.taxiDirection = val.raw;
        } else if (eqlIgnoreCase(name, "taxi-turn")) {
            _.taxiTurn = val.evalNumber(data, 0.5);
        } else if (eqlIgnoreCase(name, "loop-direction")) {
            _.loopDirection = val.evalNumber(data, -0.7853981633974483);
        } else if (eqlIgnoreCase(name, "loop-sweep")) {
            _.loopSweep = val.evalNumber(data, -1.5707963267948966);
        } else if (eqlIgnoreCase(name, "label") || eqlIgnoreCase(name, "content")) {
            if (_.label.len > 0) unsafe { allocator.free(_.label); }
            _.label = try val.evalString(allocator, data);
        } else if (eqlIgnoreCase(name, "color")) {
            _.color = val.evalColor(allocator, data, _.color);
        } else if (eqlIgnoreCase(name, "text-opacity")) {
            _.textOpacity = val.evalNumber(data, 1.0);
        } else if (eqlIgnoreCase(name, "font-size")) {
            _.fontSize = val.evalNumber(data, 16.0);
        } else if (eqlIgnoreCase(name, "font-family")) {
            _.fontFamily = val.raw;
        } else if (eqlIgnoreCase(name, "text-halign")) {
            _.textHalign = val.raw;
        } else if (eqlIgnoreCase(name, "text-valign")) {
            _.textValign = val.raw;
        } else if (eqlIgnoreCase(name, "text-margin-x")) {
            _.textMarginX = val.evalNumber(data, 0.0);
        } else if (eqlIgnoreCase(name, "text-margin-y")) {
            _.textMarginY = val.evalNumber(data, 0.0);
        } else if (eqlIgnoreCase(name, "display")) {
            _.display = val.raw;
        } else if (eqlIgnoreCase(name, "visibility")) {
            _.visibility = val.raw;
        } else if (eqlIgnoreCase(name, "opacity")) {
            _.opacity = val.evalNumber(data, 1.0);
        } else if (eqlIgnoreCase(name, "z-index")) {
            _.zIndex = @as(i32, @intFromFloat(@round(val.evalNumber(data, 0.0))));
        } else if (eqlIgnoreCase(name, "events")) {
            _.events = !eqlIgnoreCase(val.raw, "no");
        }
    }
}

/// Cytoscape StyleSheet holding ordered rules, builder API (`selector().style()`), and CSS string import.
pub struct StyleSheet {
    pub rules: ManagedVec<StyleRule> = ManagedVec<StyleRule>.init(std.heap.page_allocator),

    pub static fn init(): StyleSheet {
        return StyleSheet{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            _.rules.items[i].deinit(allocator);
            i += 1;
        }
        _.rules.deinit();
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            _.rules.items[i].deinit(allocator);
            i += 1;
        }
        _.rules.clearRetainingCapacity();
    }

    pub fn ruleCount(): usize {
        return _.rules.items.len;
    }

    /// Add a new selector rule and return its index for chaining `.addProp(...)`.
    pub fn addRule(*_, allocator: std.mem.Allocator, selectorStr: []const u8): !usize {
        const sel = try parseSelector(allocator, selectorStr);
        if (_.rules.capacity() == 0 && _.rules.length() == 0) _.rules.alloc = allocator;
        const idx = _.rules.items.len;
        try _.rules.push(StyleRule{
            selector: sel,
            declarations: ManagedVec<StyleDecl>.init(allocator),
            order: idx,
        });
        return idx;
    }

    /// Add a style property to the most recently added rule (or rule at `ruleIdx`).
    pub fn addPropToRule(*_, allocator: std.mem.Allocator, ruleIdx: usize, name: []const u8, valStr: []const u8): !void {
        if (ruleIdx >= _.rules.items.len) return error.InvalidRuleIndex;
        try _.rules.items[ruleIdx].setProp(allocator, name, valStr);
    }

    /// Parse and append rules from a CSS stylesheet string.
    pub fn fromString(*_, allocator: std.mem.Allocator, css: []const u8): !void {
        let blocks = try parseCssStylesheet(allocator, css);
        defer {
            let k: usize = 0;
            while (k < blocks.items.len) {
                blocks.items[k].deinit(allocator);
                k += 1;
            }
            blocks.deinit();
        }
        for (block of blocks.items) {
            const ruleIdx = try _.addRule(allocator, block.selectorText);
            for (decl of block.declarations.items) {
                const cloned = try decl.clone(allocator);
                try _.rules.items[ruleIdx].declarations.push(cloned);
            }
        }
    }

    /// Reset to Cytoscape's built-in default stylesheet.
    pub fn resetToDefault(*_, allocator: std.mem.Allocator): !void {
        _.clear(allocator);
        try _.fromString(allocator,
            "node { width: 30px; height: 30px; shape: ellipse; background-color: #999999; border-width: 0px; }" ++
            " node:parent { padding: 10px; background-color: #eeeeee; border-width: 1px; border-color: #cccccc; }" ++
            " edge { width: 3px; curve-style: haystack; line-color: #999999; target-arrow-color: #999999; source-arrow-color: #999999; }" ++
            " :selected { background-color: #0169D9; line-color: #0169D9; target-arrow-color: #0169D9; source-arrow-color: #0169D9; }"
        );
    }
}
