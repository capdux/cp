// Typed CSS declaration classifiers, validators, and formatters for renderkid@3.0.0
// (port of declarationBlock/{Display,Color,Background,Width,Height,Margin,Padding,Bullet,Arbitrary}.js)
const std = @import("std");
import { eqIgnoreCase, strEq } from "cap:ascii";
import { isValidColorName } from "./ansi_painter.cp";
import { parseLength, expandBoxShorthand, BoxValues } from "./declarations.cp";

pub enum DeclarationKind {
    Display,
    Color,
    Background,
    Width,
    Height,
    Margin,
    MarginTop,
    MarginRight,
    MarginBottom,
    MarginLeft,
    Padding,
    PaddingTop,
    PaddingRight,
    PaddingBottom,
    PaddingLeft,
    Bullet,
    Arbitrary,
}

/// Classify a CSS property name into its RenderKid declaration handler kind.
pub fn classifyProperty(prop: []const u8): DeclarationKind {
    if (eqIgnoreCase(prop, "display")) return .Display;
    if (eqIgnoreCase(prop, "color")) return .Color;
    if (eqIgnoreCase(prop, "background")) return .Background;
    if (eqIgnoreCase(prop, "width")) return .Width;
    if (eqIgnoreCase(prop, "height")) return .Height;
    if (eqIgnoreCase(prop, "margin")) return .Margin;
    if (eqIgnoreCase(prop, "marginTop") or eqIgnoreCase(prop, "margin-top")) return .MarginTop;
    if (eqIgnoreCase(prop, "marginRight") or eqIgnoreCase(prop, "margin-right")) return .MarginRight;
    if (eqIgnoreCase(prop, "marginBottom") or eqIgnoreCase(prop, "margin-bottom")) return .MarginBottom;
    if (eqIgnoreCase(prop, "marginLeft") or eqIgnoreCase(prop, "margin-left")) return .MarginLeft;
    if (eqIgnoreCase(prop, "padding")) return .Padding;
    if (eqIgnoreCase(prop, "paddingTop") or eqIgnoreCase(prop, "padding-top")) return .PaddingTop;
    if (eqIgnoreCase(prop, "paddingRight") or eqIgnoreCase(prop, "padding-right")) return .PaddingRight;
    if (eqIgnoreCase(prop, "paddingBottom") or eqIgnoreCase(prop, "padding-bottom")) return .PaddingBottom;
    if (eqIgnoreCase(prop, "paddingLeft") or eqIgnoreCase(prop, "padding-left")) return .PaddingLeft;
    if (eqIgnoreCase(prop, "bullet")) return .Bullet;
    return .Arbitrary;
}

/// Canonical camelCase property name for a DeclarationKind.
pub fn canonicalPropertyName(kind: DeclarationKind): []const u8 {
    switch (kind) {
        .Display => return "display",
        .Color => return "color",
        .Background => return "background",
        .Width => return "width",
        .Height => return "height",
        .Margin => return "margin",
        .MarginTop => return "marginTop",
        .MarginRight => return "marginRight",
        .MarginBottom => return "marginBottom",
        .MarginLeft => return "marginLeft",
        .Padding => return "padding",
        .PaddingTop => return "paddingTop",
        .PaddingRight => return "paddingRight",
        .PaddingBottom => return "paddingBottom",
        .PaddingLeft => return "paddingLeft",
        .Bullet => return "bullet",
        .Arbitrary => return "arbitrary",
    }
}

/// Validate whether `val` is a legal RenderKid `display` value (`inline`, `block`, `none`).
pub fn isValidDisplayValue(val: []const u8): bool {
    const s = std.mem.trim(u8, val, " \t\r\n");
    return eqIgnoreCase(s, "inline") or eqIgnoreCase(s, "block") or eqIgnoreCase(s, "none");
}

/// Validate whether `val` is a legal RenderKid color/background value (`none`, `inherit`, or named ANSI color).
pub fn isValidColorValue(val: []const u8): bool {
    const s = std.mem.trim(u8, val, " \t\r\n");
    if (eqIgnoreCase(s, "none") or eqIgnoreCase(s, "inherit")) return true;
    return isValidColorName(s);
}

/// Validate whether `val` is a legal RenderKid length value (`none`, `auto`, non-negative integer, or `<N>px`).
pub fn isValidLengthValue(val: []const u8): bool {
    const s = std.mem.trim(u8, val, " \t\r\n");
    if (eqIgnoreCase(s, "none") or eqIgnoreCase(s, "auto")) return true;
    return parseLength(s) != null;
}

/// Validate a CSS `(prop, val)` declaration against RenderKid's strict property rules.
pub fn validateDeclaration(prop: []const u8, raw_val: []const u8): bool {
    let val = std.mem.trim(u8, raw_val, " \t\r\n");
    if (val.len >= 10 and eqIgnoreCase(val[val.len - 10 ..], "!important")) {
        val = std.mem.trimEnd(u8, val[0 .. val.len - 10], " \t");
    }
    const kind = classifyProperty(prop);
    switch (kind) {
        .Display => return isValidDisplayValue(val),
        .Color => return isValidColorValue(val),
        .Background => return isValidColorValue(val),
        .Width => return isValidLengthValue(val),
        .Height => return isValidLengthValue(val),
        .MarginTop => return isValidLengthValue(val),
        .MarginRight => return isValidLengthValue(val),
        .MarginBottom => return isValidLengthValue(val),
        .MarginLeft => return isValidLengthValue(val),
        .PaddingTop => return isValidLengthValue(val),
        .PaddingRight => return isValidLengthValue(val),
        .PaddingBottom => return isValidLengthValue(val),
        .PaddingLeft => return isValidLengthValue(val),
        .Margin => {
            const box: BoxValues = expandBoxShorthand(val);
            return isValidLengthValue(box.top) and isValidLengthValue(box.right) and
                isValidLengthValue(box.bottom) and isValidLengthValue(box.left);
        },
        .Padding => {
            const box: BoxValues = expandBoxShorthand(val);
            return isValidLengthValue(box.top) and isValidLengthValue(box.right) and
                isValidLengthValue(box.bottom) and isValidLengthValue(box.left);
        },
        .Bullet => return true,
        .Arbitrary => return true,
    }
}

/// Normalize hyphenated CSS property names (e.g. `margin-left`) to RenderKid's camelCase (`marginLeft`).
pub fn normalizePropertyName(prop: []const u8): []const u8 {
    if (eqIgnoreCase(prop, "display")) return "display";
    if (eqIgnoreCase(prop, "color")) return "color";
    if (eqIgnoreCase(prop, "background")) return "background";
    if (eqIgnoreCase(prop, "width")) return "width";
    if (eqIgnoreCase(prop, "height")) return "height";
    if (eqIgnoreCase(prop, "margin")) return "margin";
    if (eqIgnoreCase(prop, "marginTop") or eqIgnoreCase(prop, "margin-top")) return "marginTop";
    if (eqIgnoreCase(prop, "marginRight") or eqIgnoreCase(prop, "margin-right")) return "marginRight";
    if (eqIgnoreCase(prop, "marginBottom") or eqIgnoreCase(prop, "margin-bottom")) return "marginBottom";
    if (eqIgnoreCase(prop, "marginLeft") or eqIgnoreCase(prop, "margin-left")) return "marginLeft";
    if (eqIgnoreCase(prop, "padding")) return "padding";
    if (eqIgnoreCase(prop, "paddingTop") or eqIgnoreCase(prop, "padding-top")) return "paddingTop";
    if (eqIgnoreCase(prop, "paddingRight") or eqIgnoreCase(prop, "padding-right")) return "paddingRight";
    if (eqIgnoreCase(prop, "paddingBottom") or eqIgnoreCase(prop, "padding-bottom")) return "paddingBottom";
    if (eqIgnoreCase(prop, "paddingLeft") or eqIgnoreCase(prop, "padding-left")) return "paddingLeft";
    if (eqIgnoreCase(prop, "bullet")) return "bullet";
    return prop;
}

/// Format a declaration back into CSS syntax (`prop: val;` or `prop: val !important;`).
pub fn formatDeclarationCss(
    alloc: std.mem.Allocator,
    prop: []const u8,
    val: []const u8,
    important: bool,
): ![]u8 {
    if (important) {
        return std.fmt.allocPrint(alloc, "{s}: {s} !important;", .{ prop, val });
    }
    return std.fmt.allocPrint(alloc, "{s}: {s};", .{ prop, val });
}

/// Check if a property participates in box-model spacing (margin/padding).
pub fn isBoxSpacingProperty(prop: []const u8): bool {
    const kind = classifyProperty(prop);
    switch (kind) {
        .Margin, .MarginTop, .MarginRight, .MarginBottom, .MarginLeft,
        .Padding, .PaddingTop, .PaddingRight, .PaddingBottom, .PaddingLeft => return true,
        else => return false,
    }
}

/// Check if a property affects ANSI color/background painting.
pub fn isVisualStyleProperty(prop: []const u8): bool {
    const kind = classifyProperty(prop);
    return kind == .Color or kind == .Background or kind == .Bullet;
}
