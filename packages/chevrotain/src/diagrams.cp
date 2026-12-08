// Chevrotain Syntax Diagrams: HTML railroad diagram page generator (`createSyntaxDiagramsCode`),
// standalone pure-CP SVG railroad diagram renderer, and EBNF / ASCII diagram formatters.
import { strEq } from "cap:ascii";
import { VERSION } from "./tokens.cp";
import {
    ISerializedGast,
    GrammarModel,
    serializeGrammar,
    serializeGrammarToJson,
} from "./gast.cp";
const std = @import("std");

/// Options for `createSyntaxDiagramsCode` matching upstream `diagrams/render_public.ts`.
pub struct ISyntaxDiagramsOptions {
    resourceBase: string = "",
    css: string = "",
}

/// Generates the full HTML document for Chevrotain's interactive syntax railroad diagrams.
pub fn createSyntaxDiagramsCode(
    allocator: std.mem.Allocator,
    grammar: []const ISerializedGast,
    opts: ISyntaxDiagramsOptions,
): string! {
    const default_base = try std.fmt.allocPrint(allocator, "https://unpkg.com/chevrotain@{s}/diagrams/", .{VERSION});
    defer allocator.free(default_base);
    const default_css = try std.fmt.allocPrint(allocator, "https://unpkg.com/chevrotain@{s}/diagrams/diagrams.css", .{VERSION});
    defer allocator.free(default_css);

    const res_base = if (opts.resourceBase.len > 0) opts.resourceBase else default_base;
    const css_url = if (opts.css.len > 0) opts.css else default_css;

    const json_grammar = try serializeGrammarToJson(allocator, grammar);
    defer allocator.free(json_grammar);

    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    try buf.appendSlice(allocator, "\n<!-- This is a generated file -->\n");
    try buf.appendSlice(allocator, "<!DOCTYPE html>\n");
    try buf.appendSlice(allocator, "<meta charset=\"utf-8\">\n");
    try buf.appendSlice(allocator, "<style>\n  body {\n    background-color: hsl(30, 20%, 95%)\n  }\n</style>\n\n");

    const css_html = try std.fmt.allocPrint(allocator, "<link rel='stylesheet' href='{s}'>\n", .{css_url});
    defer allocator.free(css_html);
    try buf.appendSlice(allocator, css_html);

    const scripts = try std.fmt.allocPrint(
        allocator,
        "<script src='{s}vendor/railroad-diagrams.js'></script>\n" ++
            "<script src='{s}src/diagrams_builder.js'></script>\n" ++
            "<script src='{s}src/diagrams_behavior.js'></script>\n" ++
            "<script src='{s}src/main.js'></script>\n",
        .{ res_base, res_base, res_base, res_base },
    );
    defer allocator.free(scripts);
    try buf.appendSlice(allocator, scripts);

    try buf.appendSlice(allocator, "<div id=\"diagrams\" align=\"center\"></div>\n");
    try buf.appendSlice(allocator, "<script>\n    window.serializedGrammar = ");
    try buf.appendSlice(allocator, json_grammar);
    try buf.appendSlice(allocator, ";\n</script>\n");
    try buf.appendSlice(
        allocator,
        "<script>\n" ++
            "    var diagramsDiv = document.getElementById(\"diagrams\");\n" ++
            "    main.drawDiagramsFromSerializedGrammar(serializedGrammar, diagramsDiv);\n" ++
            "</script>\n",
    );

    return try buf.toOwnedSlice(allocator);
}

// ============================================================================
// Standalone Pure-CP SVG Railroad Diagram Renderer
// ============================================================================

/// Layout metrics for a rendered railroad diagram element.
pub struct SvgBox {
    width: usize = 0,
    height: usize = 0,
    entry_y: usize = 0,
}

const CHAR_WIDTH_PX: usize = 8;
const BOX_PAD_X: usize = 16;
const BOX_HEIGHT_PX: usize = 28;
const H_GAP_PX: usize = 16;
const V_GAP_PX: usize = 14;
const ARC_RADIUS: usize = 10;

fn appendXmlEscaped(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    s: string,
)! {
    for (ch of s) {
        switch (ch) {
            '&' => try buf.appendSlice(allocator, "&amp;"),
            '<' => try buf.appendSlice(allocator, "&lt;"),
            '>' => try buf.appendSlice(allocator, "&gt;"),
            '"' => try buf.appendSlice(allocator, "&quot;"),
            '\'' => try buf.appendSlice(allocator, "&#39;"),
            else => try buf.append(allocator, ch),
        }
    }
}

fn displayTextForGast(node: *const ISerializedGast): string {
    if (node.label.len > 0) return node.label;
    if (node.name.len > 0) return node.name;
    return node.type_name;
}

/// Computes the bounding box and track centerline for a serialized GAST node.
pub fn measureGastSvg(node: *const ISerializedGast): SvgBox {
    if (strEq(node.type_name, "Terminal") || strEq(node.type_name, "NonTerminal")) {
        const text = displayTextForGast(node);
        const w = text.len * CHAR_WIDTH_PX + BOX_PAD_X * 2;
        return SvgBox{
            width: if (w < 44) 44 else w,
            height: BOX_HEIGHT_PX,
            entry_y: BOX_HEIGHT_PX / 2,
        };
    }

    if (strEq(node.type_name, "Alternation")) {
        if (node.definition.items.len == 0) {
            return SvgBox{ width: 32, height: BOX_HEIGHT_PX, entry_y: BOX_HEIGHT_PX / 2 };
        }
        let max_w: usize = 0;
        let total_h: usize = 0;
        let first_entry: usize = BOX_HEIGHT_PX / 2;
        let i: usize = 0;
        while (i < node.definition.items.len) : (i += 1) {
            const sub = measureGastSvg(&node.definition.items[i]);
            if (sub.width > max_w) max_w = sub.width;
            if (i == 0) first_entry = sub.entry_y;
            total_h += sub.height;
            if (i + 1 < node.definition.items.len) total_h += V_GAP_PX;
        }
        return SvgBox{
            width: max_w + ARC_RADIUS * 4,
            height: total_h,
            entry_y: first_entry,
        };
    }

    if (strEq(node.type_name, "Option")) {
        const inner = measureSequenceSvg(node.definition.items);
        return SvgBox{
            width: inner.width + ARC_RADIUS * 4,
            height: inner.height + V_GAP_PX + 12,
            entry_y: inner.entry_y + V_GAP_PX + 12,
        };
    }

    if (strEq(node.type_name, "Repetition") ||
        strEq(node.type_name, "RepetitionMandatory") ||
        strEq(node.type_name, "RepetitionWithSeparator") ||
        strEq(node.type_name, "RepetitionMandatoryWithSeparator"))
    {
        const inner = measureSequenceSvg(node.definition.items);
        let loop_h: usize = 18;
        if (node.separator_label.len > 0 || node.separator_name.len > 0) {
            loop_h = BOX_HEIGHT_PX + 8;
        }
        const extra_top: usize = if (strEq(node.type_name, "Repetition") || strEq(node.type_name, "RepetitionWithSeparator"))
            18
        else
            0;
        return SvgBox{
            width: inner.width + ARC_RADIUS * 4,
            height: inner.height + loop_h + extra_top,
            entry_y: inner.entry_y + extra_top,
        };
    }

    // Rule, Alternative, or generic sequence
    return measureSequenceSvg(node.definition.items);
}

fn measureSequenceSvg(items: []const ISerializedGast): SvgBox {
    if (items.len == 0) {
        return SvgBox{ width: 24, height: BOX_HEIGHT_PX, entry_y: BOX_HEIGHT_PX / 2 };
    }
    let total_w: usize = 0;
    let max_above: usize = 0;
    let max_below: usize = 0;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const b = measureGastSvg(&items[i]);
        total_w += b.width;
        if (i + 1 < items.len) total_w += H_GAP_PX;
        if (b.entry_y > max_above) max_above = b.entry_y;
        const below = if (b.height > b.entry_y) b.height - b.entry_y else 0;
        if (below > max_below) max_below = below;
    }
    return SvgBox{
        width: total_w,
        height: max_above + max_below,
        entry_y: max_above,
    };
}

/// Renders a single serialized GAST node into SVG elements positioned at `(x, y)`.
pub fn renderProductionToSvg(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    node: *const ISerializedGast,
    x: usize,
    y: usize,
)! {
    const box = measureGastSvg(node);

    if (strEq(node.type_name, "Terminal")) {
        const text = displayTextForGast(node);
        const rect = try std.fmt.allocPrint(
            allocator,
            "<g class=\"terminal\"><rect x=\"{d}\" y=\"{d}\" width=\"{d}\" height=\"{d}\" rx=\"10\" ry=\"10\" />",
            .{ x, y, box.width, box.height },
        );
        defer allocator.free(rect);
        try buf.appendSlice(allocator, rect);

        const tx = x + box.width / 2;
        const ty = y + box.height / 2 + 4;
        const txt_open = try std.fmt.allocPrint(
            allocator,
            "<text x=\"{d}\" y=\"{d}\" text-anchor=\"middle\">",
            .{ tx, ty },
        );
        defer allocator.free(txt_open);
        try buf.appendSlice(allocator, txt_open);
        try appendXmlEscaped(allocator, buf, text);
        try buf.appendSlice(allocator, "</text></g>\n");
        return;
    }

    if (strEq(node.type_name, "NonTerminal")) {
        const text = displayTextForGast(node);
        const rect = try std.fmt.allocPrint(
            allocator,
            "<g class=\"non-terminal\"><rect x=\"{d}\" y=\"{d}\" width=\"{d}\" height=\"{d}\" />",
            .{ x, y, box.width, box.height },
        );
        defer allocator.free(rect);
        try buf.appendSlice(allocator, rect);

        const tx = x + box.width / 2;
        const ty = y + box.height / 2 + 4;
        const txt_open = try std.fmt.allocPrint(
            allocator,
            "<text x=\"{d}\" y=\"{d}\" text-anchor=\"middle\">",
            .{ tx, ty },
        );
        defer allocator.free(txt_open);
        try buf.appendSlice(allocator, txt_open);
        try appendXmlEscaped(allocator, buf, text);
        try buf.appendSlice(allocator, "</text></g>\n");
        return;
    }

    if (strEq(node.type_name, "Alternation")) {
        const track_y = y + box.entry_y;
        const inner_x = x + ARC_RADIUS * 2;
        const right_x = x + box.width;
        let cur_y = y;

        let i: usize = 0;
        while (i < node.definition.items.len) : (i += 1) {
            const sub = &node.definition.items[i];
            const sub_box = measureGastSvg(sub);
            const sub_track_y = cur_y + sub_box.entry_y;

            // Left branch connector
            const left_path = try std.fmt.allocPrint(
                allocator,
                "<path d=\"M {d} {d} L {d} {d} L {d} {d}\" class=\"track\" />\n",
                .{ x, track_y, x + ARC_RADIUS, sub_track_y, inner_x, sub_track_y },
            );
            defer allocator.free(left_path);
            try buf.appendSlice(allocator, left_path);

            try renderProductionToSvg(allocator, buf, sub, inner_x, cur_y);

            // Right branch connector
            const right_path = try std.fmt.allocPrint(
                allocator,
                "<path d=\"M {d} {d} L {d} {d} L {d} {d}\" class=\"track\" />\n",
                .{ inner_x + sub_box.width, sub_track_y, right_x - ARC_RADIUS, sub_track_y, right_x, track_y },
            );
            defer allocator.free(right_path);
            try buf.appendSlice(allocator, right_path);

            cur_y += sub_box.height + V_GAP_PX;
        }
        return;
    }

    if (strEq(node.type_name, "Option")) {
        const inner = measureSequenceSvg(node.definition.items);
        const inner_x = x + ARC_RADIUS * 2;
        const inner_y = y + V_GAP_PX + 12;
        const track_y = y + box.entry_y;
        const bypass_y = y + 6;
        const right_x = x + box.width;

        // Bypass track over top
        const bypass = try std.fmt.allocPrint(
            allocator,
            "<path d=\"M {d} {d} L {d} {d} L {d} {d} L {d} {d}\" class=\"track\" />\n",
            .{ x, track_y, x + ARC_RADIUS, bypass_y, right_x - ARC_RADIUS, bypass_y, right_x, track_y },
        );
        defer allocator.free(bypass);
        try buf.appendSlice(allocator, bypass);

        // Straight track into inner
        const lead = try std.fmt.allocPrint(
            allocator,
            "<path d=\"M {d} {d} L {d} {d} M {d} {d} L {d} {d}\" class=\"track\" />\n",
            .{ x, track_y, inner_x, track_y, inner_x + inner.width, track_y, right_x, track_y },
        );
        defer allocator.free(lead);
        try buf.appendSlice(allocator, lead);

        try renderSequenceSvg(allocator, buf, node.definition.items, inner_x, inner_y, inner.entry_y);
        return;
    }

    if (strEq(node.type_name, "Repetition") ||
        strEq(node.type_name, "RepetitionMandatory") ||
        strEq(node.type_name, "RepetitionWithSeparator") ||
        strEq(node.type_name, "RepetitionMandatoryWithSeparator"))
    {
        const is_zero_or_more = strEq(node.type_name, "Repetition") || strEq(node.type_name, "RepetitionWithSeparator");
        const extra_top: usize = if (is_zero_or_more) 18 else 0;
        const inner = measureSequenceSvg(node.definition.items);
        const inner_x = x + ARC_RADIUS * 2;
        const inner_y = y + extra_top;
        const track_y = y + box.entry_y;
        const right_x = x + box.width;
        const loop_y = inner_y + inner.height + 12;

        // Main entry/exit horizontal connectors
        const lead = try std.fmt.allocPrint(
            allocator,
            "<path d=\"M {d} {d} L {d} {d} M {d} {d} L {d} {d}\" class=\"track\" />\n",
            .{ x, track_y, inner_x, track_y, inner_x + inner.width, track_y, right_x, track_y },
        );
        defer allocator.free(lead);
        try buf.appendSlice(allocator, lead);

        // Optional top bypass for 0+ repetitions
        if (is_zero_or_more) {
            const bypass = try std.fmt.allocPrint(
                allocator,
                "<path d=\"M {d} {d} L {d} {d} L {d} {d} L {d} {d}\" class=\"track\" />\n",
                .{ x, track_y, x + ARC_RADIUS, y + 6, right_x - ARC_RADIUS, y + 6, right_x, track_y },
            );
            defer allocator.free(bypass);
            try buf.appendSlice(allocator, bypass);
        }

        // Bottom loop-back track
        const loopback = try std.fmt.allocPrint(
            allocator,
            "<path d=\"M {d} {d} L {d} {d} L {d} {d} L {d} {d}\" class=\"track\" />\n",
            .{ inner_x + inner.width, track_y, inner_x + inner.width + ARC_RADIUS, loop_y, inner_x - ARC_RADIUS, loop_y, inner_x, track_y },
        );
        defer allocator.free(loopback);
        try buf.appendSlice(allocator, loopback);

        // Separator label on return track if present
        const sep_text = if (node.separator_label.len > 0) node.separator_label else node.separator_name;
        if (sep_text.len > 0) {
            const sx = x + box.width / 2;
            const sep_svg = try std.fmt.allocPrint(
                allocator,
                "<text x=\"{d}\" y=\"{d}\" text-anchor=\"middle\" class=\"separator\">",
                .{ sx, loop_y + 12 },
            );
            defer allocator.free(sep_svg);
            try buf.appendSlice(allocator, sep_svg);
            try appendXmlEscaped(allocator, buf, sep_text);
            try buf.appendSlice(allocator, "</text>\n");
        }

        try renderSequenceSvg(allocator, buf, node.definition.items, inner_x, inner_y, inner.entry_y);
        return;
    }

    // Rule / Alternative / sequence
    try renderSequenceSvg(allocator, buf, node.definition.items, x, y, box.entry_y);
}

fn renderSequenceSvg(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    items: []const ISerializedGast,
    start_x: usize,
    start_y: usize,
    seq_entry_y: usize,
)! {
    const track_y = start_y + seq_entry_y;
    if (items.len == 0) {
        const line = try std.fmt.allocPrint(
            allocator,
            "<path d=\"M {d} {d} L {d} {d}\" class=\"track\" />\n",
            .{ start_x, track_y, start_x + 24, track_y },
        );
        defer allocator.free(line);
        try buf.appendSlice(allocator, line);
        return;
    }

    let cur_x = start_x;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const sub = &items[i];
        const sub_box = measureGastSvg(sub);
        const sub_y = track_y - sub_box.entry_y;
        try renderProductionToSvg(allocator, buf, sub, cur_x, sub_y);
        cur_x += sub_box.width;

        if (i + 1 < items.len) {
            const conn = try std.fmt.allocPrint(
                allocator,
                "<path d=\"M {d} {d} L {d} {d}\" class=\"track\" />\n",
                .{ cur_x, track_y, cur_x + H_GAP_PX, track_y },
            );
            defer allocator.free(conn);
            try buf.appendSlice(allocator, conn);
            cur_x += H_GAP_PX;
        }
    }
}

/// Renders a single grammar rule into a complete standalone `<svg>` element.
pub fn renderRuleToSvg(
    allocator: std.mem.Allocator,
    rule: *const ISerializedGast,
): string! {
    const box = measureGastSvg(rule);
    const pad: usize = 24;
    const header_h: usize = 28;
    const svg_w = box.width + pad * 2 + 20;
    const svg_h = box.height + header_h + pad * 2;
    const start_x = pad + 10;
    const start_y = header_h + pad;
    const track_y = start_y + box.entry_y;

    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    const open_tag = try std.fmt.allocPrint(
        allocator,
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{d}\" height=\"{d}\" viewBox=\"0 0 {d} {d}\">\n" ++
            "<style>\n" ++
            "  .track {{ fill: none; stroke: #333; stroke-width: 2; }}\n" ++
            "  .terminal rect {{ fill: #e8f4fd; stroke: #2b6cb0; stroke-width: 2; }}\n" ++
            "  .non-terminal rect {{ fill: #fefcbf; stroke: #b7791f; stroke-width: 2; }}\n" ++
            "  text {{ font-family: monospace; font-size: 13px; fill: #1a202c; }}\n" ++
            "  .rule-title {{ font-weight: bold; font-size: 15px; }}\n" ++
            "</style>\n",
        .{ svg_w, svg_h, svg_w, svg_h },
    );
    defer allocator.free(open_tag);
    try buf.appendSlice(allocator, open_tag);

    const title_open = try std.fmt.allocPrint(allocator, "<text x=\"{d}\" y=\"22\" class=\"rule-title\">", .{pad});
    defer allocator.free(title_open);
    try buf.appendSlice(allocator, title_open);
    try appendXmlEscaped(allocator, *buf, rule.name);
    try buf.appendSlice(allocator, "</text>\n");

    // Start/End caps
    const caps = try std.fmt.allocPrint(
        allocator,
        "<circle cx=\"{d}\" cy=\"{d}\" r=\"4\" fill=\"#333\" />\n" ++
            "<path d=\"M {d} {d} L {d} {d}\" class=\"track\" />\n" ++
            "<path d=\"M {d} {d} L {d} {d}\" class=\"track\" />\n" ++
            "<circle cx=\"{d}\" cy=\"{d}\" r=\"4\" fill=\"#333\" />\n",
        .{
            pad, track_y,
            pad + 4, track_y, start_x, track_y,
            start_x + box.width, track_y, start_x + box.width + 10, track_y,
            start_x + box.width + 10, track_y,
        },
    );
    defer allocator.free(caps);
    try buf.appendSlice(allocator, caps);

    try renderProductionToSvg(allocator, *buf, rule, start_x, start_y);
    try buf.appendSlice(allocator, "</svg>\n");
    return try buf.toOwnedSlice(allocator);
}

/// Renders all rules in a serialized grammar into an HTML container of standalone SVGs.
pub fn renderGrammarToSvg(
    allocator: std.mem.Allocator,
    grammar: []const ISerializedGast,
): string! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    try buf.appendSlice(allocator, "<div class=\"chevrotain-svg-diagrams\">\n");
    for (rule of grammar) {
        const svg = try renderRuleToSvg(allocator, &rule);
        defer allocator.free(svg);
        try buf.appendSlice(allocator, svg);
    }
    try buf.appendSlice(allocator, "</div>\n");
    return try buf.toOwnedSlice(allocator);
}

// ============================================================================
// Text / EBNF Railroad Diagram Renderer
// ============================================================================

/// Renders a serialized GAST production into concise EBNF text notation.
pub fn renderProductionToEbnf(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    node: *const ISerializedGast,
)! {
    if (strEq(node.type_name, "Terminal")) {
        try buf.append(allocator, '\'');
        try buf.appendSlice(allocator, displayTextForGast(node));
        try buf.append(allocator, '\'');
        return;
    }
    if (strEq(node.type_name, "NonTerminal")) {
        try buf.appendSlice(allocator, node.name);
        return;
    }
    if (strEq(node.type_name, "Option")) {
        try buf.appendSlice(allocator, "[ ");
        try renderSequenceEbnf(allocator, buf, node.definition.items);
        try buf.appendSlice(allocator, " ]");
        return;
    }
    if (strEq(node.type_name, "Repetition")) {
        try buf.appendSlice(allocator, "{ ");
        try renderSequenceEbnf(allocator, buf, node.definition.items);
        try buf.appendSlice(allocator, " }*");
        return;
    }
    if (strEq(node.type_name, "RepetitionMandatory")) {
        try buf.appendSlice(allocator, "( ");
        try renderSequenceEbnf(allocator, buf, node.definition.items);
        try buf.appendSlice(allocator, " )+");
        return;
    }
    if (strEq(node.type_name, "RepetitionWithSeparator")) {
        const sep = if (node.separator_label.len > 0) node.separator_label else node.separator_name;
        try buf.appendSlice(allocator, "{ ");
        try renderSequenceEbnf(allocator, buf, node.definition.items);
        const tail = try std.fmt.allocPrint(allocator, " }}*(sep='{s}')", .{sep});
        defer allocator.free(tail);
        try buf.appendSlice(allocator, tail);
        return;
    }
    if (strEq(node.type_name, "RepetitionMandatoryWithSeparator")) {
        const sep = if (node.separator_label.len > 0) node.separator_label else node.separator_name;
        try buf.appendSlice(allocator, "( ");
        try renderSequenceEbnf(allocator, buf, node.definition.items);
        const tail = try std.fmt.allocPrint(allocator, " )+(sep='{s}')", .{sep});
        defer allocator.free(tail);
        try buf.appendSlice(allocator, tail);
        return;
    }
    if (strEq(node.type_name, "Alternation")) {
        try buf.appendSlice(allocator, "( ");
        let i: usize = 0;
        while (i < node.definition.items.len) : (i += 1) {
            if (i > 0) try buf.appendSlice(allocator, " | ");
            try renderProductionToEbnf(allocator, buf, &node.definition.items[i]);
        }
        try buf.appendSlice(allocator, " )");
        return;
    }
    // Rule or Alternative
    try renderSequenceEbnf(allocator, buf, node.definition.items);
}

fn renderSequenceEbnf(
    allocator: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    items: []const ISerializedGast,
)! {
    if (items.len == 0) {
        try buf.appendSlice(allocator, "/* empty */");
        return;
    }
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (i > 0) try buf.append(allocator, ' ');
        try renderProductionToEbnf(allocator, buf, &items[i]);
    }
}

/// Renders a single serialized rule as an EBNF grammar line (`ruleName ::= ... ;`).
pub fn renderRuleToEbnf(
    allocator: std.mem.Allocator,
    rule: *const ISerializedGast,
): string! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    try buf.appendSlice(allocator, rule.name);
    try buf.appendSlice(allocator, " ::= ");
    try renderSequenceEbnf(allocator, *buf, rule.definition.items);
    try buf.appendSlice(allocator, " ;");
    return try buf.toOwnedSlice(allocator);
}

/// Renders an entire grammar into multi-line EBNF text.
pub fn renderGrammarToEbnf(
    allocator: std.mem.Allocator,
    grammar: []const ISerializedGast,
): string! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    let i: usize = 0;
    while (i < grammar.len) : (i += 1) {
        const line = try renderRuleToEbnf(allocator, &grammar[i]);
        defer allocator.free(line);
        try buf.appendSlice(allocator, line);
        if (i + 1 < grammar.len) try buf.append(allocator, '\n');
    }
    return try buf.toOwnedSlice(allocator);
}
