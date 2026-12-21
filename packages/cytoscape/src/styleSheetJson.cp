// Cytoscape StyleSheet JSON Importer/Exporter, Built-in Theme Presets, and Style Diagnostics Validator
// Ported from cytoscape/src/style/{json.mjs, stylesheet.mjs}
const std = @import("std");
import { StyleSheet } from "./styleSheet.cp";
import { lookupStyleProperty, isValidNodeShapeName, isValidArrowShapeName, isValidCurveStyleName } from "./styleProperties.cp";
import { parseJson } from "./coreJsonImport.cp";
import { Value, ValueTag, appendJsonEscapedString, eqlIgnoreCase } from "./util.cp";

pub struct StyleValidationIssue {
    pub ruleIndex: usize,
    pub propertyName: []u8,
    pub message: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.propertyName); }
        unsafe { allocator.free(_.message); }
    }
}

pub struct StyleValidationReport {
    pub issues: std.ArrayListUnmanaged(StyleValidationIssue) = std.ArrayListUnmanaged(StyleValidationIssue).empty,

    pub static fn init(): StyleValidationReport {
        return StyleValidationReport{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.issues.items.len) {
            _.issues.items[i].deinit(allocator);
            i += 1;
        }
        _.issues.deinit(allocator);
    }

    pub fn isValid(): bool {
        return _.issues.items.len == 0;
    }
}

/// Export a `StyleSheet` to Cytoscape JSON array format: `[{ "selector": "...", "style": { ... } }, ...]`.
pub fn styleSheetToJson(allocator: std.mem.Allocator, sheet: *const StyleSheet): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.append(allocator, '[');
    let ri: usize = 0;
    while (ri < sheet.rules.items.len) {
        if (ri > 0) try out.append(allocator, ',');
        const rule = &sheet.rules.items[ri];
        try out.appendSlice(allocator, "{\"selector\":");
        try appendJsonEscapedString(allocator, &out, rule.selector.text());
        try out.appendSlice(allocator, ",\"style\":{");
        let di: usize = 0;
        while (di < rule.declarations.items.len) {
            if (di > 0) try out.append(allocator, ',');
            const decl = &rule.declarations.items[di];
            try appendJsonEscapedString(allocator, &out, decl.name);
            try out.append(allocator, ':');
            try appendJsonEscapedString(allocator, &out, decl.value.raw);
            di += 1;
        }
        try out.appendSlice(allocator, "}}");
        ri += 1;
    }
    try out.append(allocator, ']');
    return try out.toOwnedSlice(allocator);
}

/// Import a Cytoscape JSON stylesheet array (`[{ selector, style }, ...]`) into `sheet`.
pub fn styleSheetFromJson(allocator: std.mem.Allocator, sheet: *StyleSheet, jsonStr: []const u8): !usize {
    let root = try parseJson(allocator, jsonStr);
    defer root.deinit(allocator);
    if (root.tag != ValueTag.List) return error.ExpectedStyleArray;

    let addedRules: usize = 0;
    for (item of root.listVal.items) {
        if (item.tag != ValueTag.Map) continue;
        const selVal = item.mapGet("selector") orelse continue;
        const selStr = selVal.asStr() orelse continue;
        const styleObj = item.mapGet("style") orelse (item.mapGet("css") orelse continue);
        if (styleObj.tag != ValueTag.Map) continue;

        const rIdx = try sheet.addRule(allocator, selStr);
        for (entry of styleObj.mapVal.items) {
            const valStr = try entry.value.toString(allocator);
            defer { unsafe { allocator.free(valStr); } }
            try sheet.addPropToRule(allocator, rIdx, entry.key, valStr);
        }
        addedRules += 1;
    }
    return addedRules;
}

/// Validate all rules and declarations in a `StyleSheet`.
pub fn validateStyleSheet(allocator: std.mem.Allocator, sheet: *const StyleSheet): !StyleValidationReport {
    let report = StyleValidationReport.init();
    errdefer report.deinit(allocator);

    let ri: usize = 0;
    while (ri < sheet.rules.items.len) {
        const rule = &sheet.rules.items[ri];
        for (decl of rule.declarations.items) {
            if (lookupStyleProperty(decl.name) == null) {
                try report.issues.append(allocator, StyleValidationIssue{
                    ruleIndex: ri,
                    propertyName: try unsafe { allocator.dupe(u8, decl.name) },
                    message: try unsafe { allocator.dupe(u8, "unknown style property") },
                });
                continue;
            }
            if (eqlIgnoreCase(decl.name, "shape") && !isValidNodeShapeName(decl.value.raw)) {
                try report.issues.append(allocator, StyleValidationIssue{
                    ruleIndex: ri,
                    propertyName: try unsafe { allocator.dupe(u8, decl.name) },
                    message: try unsafe { allocator.dupe(u8, "unrecognized node shape name") },
                });
            } else if ((eqlIgnoreCase(decl.name, "target-arrow-shape") || eqlIgnoreCase(decl.name, "source-arrow-shape")) &&
                !isValidArrowShapeName(decl.value.raw)) {
                try report.issues.append(allocator, StyleValidationIssue{
                    ruleIndex: ri,
                    propertyName: try unsafe { allocator.dupe(u8, decl.name) },
                    message: try unsafe { allocator.dupe(u8, "unrecognized arrow shape name") },
                });
            } else if (eqlIgnoreCase(decl.name, "curve-style") && !isValidCurveStyleName(decl.value.raw)) {
                try report.issues.append(allocator, StyleValidationIssue{
                    ruleIndex: ri,
                    propertyName: try unsafe { allocator.dupe(u8, decl.name) },
                    message: try unsafe { allocator.dupe(u8, "unrecognized edge curve-style") },
                });
            }
        }
        ri += 1;
    }
    return report;
}

/// Built-in Cytoscape stylesheet theme presets.
pub enum StyleTheme {
    Default,
    Dark,
    Blueprint,
    Publication,
}

pub fn applyThemePreset(allocator: std.mem.Allocator, sheet: *StyleSheet, theme: StyleTheme): !void {
    sheet.clear(allocator);
    switch (theme) {
        StyleTheme.Default => try sheet.resetToDefault(allocator),
        StyleTheme.Dark => try sheet.fromString(allocator,
            "node { width: 32px; height: 32px; shape: ellipse; background-color: #38bdf8; border-width: 2px; border-color: #0284c7; color: #f8fafc; font-size: 13px; }" ++
            " edge { width: 2px; curve-style: bezier; line-color: #64748b; target-arrow-shape: triangle; target-arrow-color: #64748b; }" ++
            " :selected { background-color: #f59e0b; border-color: #fef3c7; line-color: #f59e0b; }"
        ),
        StyleTheme.Blueprint => try sheet.fromString(allocator,
            "node { width: 36px; height: 24px; shape: round-rectangle; background-color: #1e3a8a; border-width: 1.5px; border-color: #93c5fd; color: #eff6ff; font-size: 12px; }" ++
            " edge { width: 1.5px; curve-style: taxi; line-color: #93c5fd; target-arrow-shape: vee; target-arrow-color: #93c5fd; }"
        ),
        StyleTheme.Publication => try sheet.fromString(allocator,
            "node { width: 28px; height: 28px; shape: ellipse; background-color: #ffffff; border-width: 2px; border-color: #111111; color: #111111; font-size: 11px; }" ++
            " edge { width: 1.5px; curve-style: straight; line-color: #333333; target-arrow-shape: triangle; target-arrow-color: #333333; }"
        ),
    }
}
