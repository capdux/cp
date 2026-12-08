// Cytoscape Style Transitions, CSS Serializer (`toCssString`), and Style Diff Engine
// Ported from cytoscape/src/style/{json.mjs, string-sheet.mjs, get-for-ele.mjs} & collection/animation.mjs
const std = @import("std");
import { StyleSheet, StyleRule, ComputedStyle } from "./styleSheet.cp";
import { RgbaColor, lerpColor } from "./colors.cp";
import { EasingSpec, easeScalar, easeColor } from "./easings.cp";
import { clampF64, absF64 } from "./util.cp";

pub struct TransitionSpec {
    pub durationMs: f64 = 300.0,
    pub delayMs: f64 = 0.0,
    pub easing: EasingSpec = EasingSpec.linear(),
}

pub struct StyleTransitionState {
    pub elemIdx: usize = 0,
    pub fromStyle: ComputedStyle = ComputedStyle.defaultNode(),
    pub toStyle: ComputedStyle = ComputedStyle.defaultNode(),
    pub spec: TransitionSpec = TransitionSpec{},
    pub elapsedMs: f64 = 0.0,
    pub completed: bool = false,

    pub static fn init(elemIdx: usize, fromStyle: ComputedStyle, toStyle: ComputedStyle, spec: TransitionSpec): StyleTransitionState {
        return StyleTransitionState{
            elemIdx: elemIdx,
            fromStyle: fromStyle,
            toStyle: toStyle,
            spec: spec,
            elapsedMs: 0.0,
            completed: false,
        };
    }

    /// Advance transition by `deltaMs` and return the interpolated `ComputedStyle`.
    pub fn step(*_, deltaMs: f64): ComputedStyle {
        _.elapsedMs += deltaMs;
        if (_.elapsedMs <= _.spec.delayMs) {
            return _.fromStyle;
        }
        const activeTime = _.elapsedMs - _.spec.delayMs;
        const p = if (_.spec.durationMs > 0.0) clampF64(activeTime / _.spec.durationMs, 0.0, 1.0) else 1.0;
        if (p >= 1.0) {
            _.completed = true;
            return _.toStyle;
        }
        return interpolateComputedStyle(_.fromStyle, _.toStyle, p, _.spec.easing);
    }
}

/// Interpolate all animatable numeric and color properties between two `ComputedStyle` snapshots.
pub fn interpolateComputedStyle(a: ComputedStyle, b: ComputedStyle, percent: f64, easing: EasingSpec): ComputedStyle {
    let out = if (percent < 0.5) a else b;
    out.width = easeScalar(a.width, b.width, percent, easing);
    out.height = easeScalar(a.height, b.height, percent, easing);
    out.backgroundColor = easeColor(a.backgroundColor, b.backgroundColor, percent, easing);
    out.backgroundOpacity = easeScalar(a.backgroundOpacity, b.backgroundOpacity, percent, easing);
    out.borderWidth = easeScalar(a.borderWidth, b.borderWidth, percent, easing);
    out.borderColor = easeColor(a.borderColor, b.borderColor, percent, easing);
    out.borderOpacity = easeScalar(a.borderOpacity, b.borderOpacity, percent, easing);
    out.padding = easeScalar(a.padding, b.padding, percent, easing);
    out.lineColor = easeColor(a.lineColor, b.lineColor, percent, easing);
    out.lineOpacity = easeScalar(a.lineOpacity, b.lineOpacity, percent, easing);
    out.lineWidth = easeScalar(a.lineWidth, b.lineWidth, percent, easing);
    out.arrowScale = easeScalar(a.arrowScale, b.arrowScale, percent, easing);
    out.sourceArrowColor = easeColor(a.sourceArrowColor, b.sourceArrowColor, percent, easing);
    out.targetArrowColor = easeColor(a.targetArrowColor, b.targetArrowColor, percent, easing);
    out.color = easeColor(a.color, b.color, percent, easing);
    out.textOpacity = easeScalar(a.textOpacity, b.textOpacity, percent, easing);
    out.fontSize = easeScalar(a.fontSize, b.fontSize, percent, easing);
    out.opacity = easeScalar(a.opacity, b.opacity, percent, easing);
    return out;
}

/// Serialize a `StyleSheet` back into canonical Cytoscape CSS text.
pub fn styleSheetToCss(allocator: std.mem.Allocator, sheet: *const StyleSheet): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    for (rule of sheet.rules.items) {
        try out.appendSlice(allocator, rule.selector.text());
        try out.appendSlice(allocator, " {\n");
        for (decl of rule.declarations.items) {
            try out.appendSlice(allocator, "  ");
            try out.appendSlice(allocator, decl.name);
            try out.appendSlice(allocator, ": ");
            try out.appendSlice(allocator, decl.value.raw);
            try out.appendSlice(allocator, ";\n");
        }
        try out.appendSlice(allocator, "}\n");
    }
    return try out.toOwnedSlice(allocator);
}

/// Detect whether two `ComputedStyle` snapshots differ in visual appearance (for texture cache invalidation).
pub fn computedStyleChanged(a: ComputedStyle, b: ComputedStyle): bool {
    if (absF64(a.width - b.width) > 1e-4) return true;
    if (absF64(a.height - b.height) > 1e-4) return true;
    if (!a.backgroundColor.eql(b.backgroundColor)) return true;
    if (absF64(a.backgroundOpacity - b.backgroundOpacity) > 1e-4) return true;
    if (absF64(a.borderWidth - b.borderWidth) > 1e-4) return true;
    if (!a.borderColor.eql(b.borderColor)) return true;
    if (!a.lineColor.eql(b.lineColor)) return true;
    if (absF64(a.lineWidth - b.lineWidth) > 1e-4) return true;
    if (absF64(a.opacity - b.opacity) > 1e-4) return true;
    if (a.zIndex != b.zIndex) return true;
    if (!std.mem.eql(u8, a.shape, b.shape)) return true;
    if (!std.mem.eql(u8, a.curveStyle, b.curveStyle)) return true;
    if (!std.mem.eql(u8, a.display, b.display)) return true;
    if (!std.mem.eql(u8, a.visibility, b.visibility)) return true;
    return false;
}
