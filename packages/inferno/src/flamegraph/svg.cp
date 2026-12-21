// packages/inferno/src/flamegraph/svg.cp
// SVG XML emission, styling prelude, CSS/JS interactive runtime, and text helpers,
// mirroring `inferno::flamegraph::svg`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { escapeXmlText, escapeXmlAttr } from "cap:xml";

pub const XPAD: usize = 10;
pub const FRAMEPAD: usize = 1;
pub const DEFAULT_IMAGE_WIDTH: usize = 1200;

/// The direction the flame graph grows.
pub enum Direction {
    /// Stacks grow bottom-to-top (`all` frame at the bottom).
    Straight,
    /// Stacks grow top-to-bottom (`all` frame at the top; icicle graph).
    Inverted,
}

/// Direction to truncate frame labels when text overflows the frame box.
pub enum TextTruncateDirection {
    Left,
    Right,
}

/// X coordinate in SVG: either pixels or percentage of container width.
pub enum DimensionKind {
    Pixels,
    Percent,
}

pub struct Dimension {
    pub kind: DimensionKind,
    pub px: usize,
    pub pct: f64,

    pub static fn pixels(x: usize): Dimension {
        return Dimension { kind: DimensionKind.Pixels, px: x, pct: 0.0 };
    }

    pub static fn percent(x: f64): Dimension {
        return Dimension { kind: DimensionKind.Percent, px: 0, pct: x };
    }
}

pub struct SvgAttr {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct StyleOptions {
    pub imageheight: usize,
    pub bgcolor1: []const u8,
    pub bgcolor2: []const u8,
    pub uicolor: []const u8,
    pub strokecolor: ([]const u8)?,
}

/// Subset of flamegraph options required by the SVG header & prelude writers.
pub struct SvgRenderConfig {
    pub image_width: usize?,
    pub notes: []const u8,
    pub font_type: []const u8,
    pub font_size: usize,
    pub font_width: f64,
    pub name_type: []const u8,
    pub direction: Direction,
    pub search_color_rgb: []const u8,
    pub text_truncate_direction: TextTruncateDirection,
    pub no_javascript: bool,
    pub title: []const u8,
    pub subtitle: ([]const u8)?,
    pub ypad1: usize,
    pub ypad2: usize,
}

const GENERIC_FONT_FAMILIES: [5][]const u8 = [
    "cursive", "fantasy", "monospace", "serif", "sans-serif",
];

pub const FLAMEGRAPH_CSS: []const u8 =
    "#matched { text-anchor:end; }\n" ++
    "#search { text-anchor:end; opacity:0.1; cursor:pointer; }\n" ++
    "#search:hover, #search.show { opacity:1; }\n" ++
    "#subtitle { text-anchor:middle; font-color:rgb(160,160,160); }\n" ++
    "#unzoom { cursor:pointer; }\n" ++
    "#frames > *:hover { stroke:black; stroke-width:0.5; cursor:pointer; }\n" ++
    ".hide { display:none; }\n" ++
    ".parent { opacity:0.5; }\n";

pub const FLAMEGRAPH_JS: []const u8 =
    "\"use strict\";\n" ++
    "var details, searchbtn, unzoombtn, matchedtxt, svg, searching, frames, total_samples;\n" ++
    "function init(evt) {\n" ++
    "    details = document.getElementById(\"details\").firstChild;\n" ++
    "    searchbtn = document.getElementById(\"search\");\n" ++
    "    unzoombtn = document.getElementById(\"unzoom\");\n" ++
    "    matchedtxt = document.getElementById(\"matched\");\n" ++
    "    svg = document.getElementsByTagName(\"svg\")[0];\n" ++
    "    frames = document.getElementById(\"frames\");\n" ++
    "    total_samples = parseInt(frames.attributes.total_samples.value);\n" ++
    "    searching = 0;\n" ++
    "    if (fluiddrawing) {\n" ++
    "        svg.removeAttribute(\"width\");\n" ++
    "        svg.removeAttribute(\"viewBox\");\n" ++
    "    }\n" ++
    "}\n" ++
    "function find_group(node) {\n" ++
    "    var parent = node.parentElement;\n" ++
    "    if (!parent) return;\n" ++
    "    if (parent.id == \"frames\") return node;\n" ++
    "    return find_group(parent);\n" ++
    "}\n" ++
    "function g_to_text(e) {\n" ++
    "    var text = e.getElementsByTagName(\"title\")[0];\n" ++
    "    return text ? text.firstChild.nodeValue : \"\";\n" ++
    "}\n" ++
    "window.addEventListener(\"mouseover\", function(e) {\n" ++
    "    var target = find_group(e.target);\n" ++
    "    if (target && details) details.nodeValue = nametype + \" \" + g_to_text(target);\n" ++
    "}, false);\n" ++
    "window.addEventListener(\"mouseout\", function(e) {\n" ++
    "    var target = find_group(e.target);\n" ++
    "    if (target && details) details.nodeValue = \" \";\n" ++
    "}, false);\n";

fn isGenericFontFamily(font: []const u8): bool {
    for (gf of GENERIC_FONT_FAMILIES) {
        if (std.mem.eql(u8, gf, font)) return true;
    }
    return false;
}

/// Enquote a string with `quote`, escaping embedded quotes and backslashes.
pub fn enquote(alloc: std.mem.Allocator, quote: u8, s: []const u8): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, quote);
    for (c of s) {
        if (c == quote) {
            try out.append(alloc, '\\');
            try out.append(alloc, quote);
        } else if (c == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else {
            try out.append(alloc, c);
        }
    }
    try out.append(alloc, quote);
    return out.toOwnedSlice(alloc);
}

/// Append XML-escaped text content to `out`.
pub fn appendEscapedText(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8)! {
    const cap_needed = text.len * 6 + 16;
    const tmp = try unsafe { alloc.alloc(u8, cap_needed) };
    defer { unsafe { alloc.free(tmp); } }
    const escaped = escapeXmlText(text, tmp) orelse text;
    try out.appendSlice(alloc, escaped);
}

/// Append XML-escaped attribute value to `out`.
pub fn appendEscapedAttr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: []const u8)! {
    const cap_needed = val.len * 6 + 16;
    const tmp = try unsafe { alloc.alloc(u8, cap_needed) };
    defer { unsafe { alloc.free(tmp); } }
    const escaped = escapeXmlAttr(val, tmp) orelse val;
    try out.appendSlice(alloc, escaped);
}

/// Lightweight streaming SVG XML writer backed by `std.ArrayListUnmanaged(u8)`.
pub struct SvgWriter {
    pub alloc: std.mem.Allocator,
    pub out: *std.ArrayListUnmanaged(u8),
    pub pretty: bool,
    pub depth: usize,

    pub static fn init(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), pretty: bool): SvgWriter {
        return SvgWriter {
            alloc: alloc,
            out: out,
            pretty: pretty,
            depth: 0,
        };
    }

    fn writeIndent(*_)! {
        if (!_.pretty) return;
        if (_.out.items.len > 0) {
            try _.out.append(_.alloc, '\n');
        }
        let i: usize = 0;
        while (i < _.depth * 4) : (i += 1) {
            try _.out.append(_.alloc, ' ');
        }
    }

    pub fn writeDecl(*_)! {
        try _.out.appendSlice(_.alloc, "<?xml version=\"1.0\" standalone=\"no\"?>");
    }

    pub fn writeDocType(*_, doctype: []const u8)! {
        try _.writeIndent();
        try _.out.appendSlice(_.alloc, "<!DOCTYPE ");
        try _.out.appendSlice(_.alloc, doctype);
        try _.out.append(_.alloc, '>');
    }

    pub fn writeComment(*_, text: []const u8)! {
        try _.writeIndent();
        try _.out.appendSlice(_.alloc, "<!--");
        try _.out.appendSlice(_.alloc, text);
        try _.out.appendSlice(_.alloc, "-->");
    }

    pub fn writeStartTag(*_, tag: []const u8, attrs: []const SvgAttr)! {
        try _.writeIndent();
        try _.out.append(_.alloc, '<');
        try _.out.appendSlice(_.alloc, tag);
        for (a of attrs) {
            try _.out.append(_.alloc, ' ');
            try _.out.appendSlice(_.alloc, a.key);
            try _.out.appendSlice(_.alloc, "=\"");
            try appendEscapedAttr(_.alloc, _.out, a.value);
            try _.out.append(_.alloc, '"');
        }
        try _.out.append(_.alloc, '>');
        _.depth += 1;
    }

    pub fn writeEmptyTag(*_, tag: []const u8, attrs: []const SvgAttr)! {
        try _.writeIndent();
        try _.out.append(_.alloc, '<');
        try _.out.appendSlice(_.alloc, tag);
        for (a of attrs) {
            try _.out.append(_.alloc, ' ');
            try _.out.appendSlice(_.alloc, a.key);
            try _.out.appendSlice(_.alloc, "=\"");
            try appendEscapedAttr(_.alloc, _.out, a.value);
            try _.out.append(_.alloc, '"');
        }
        try _.out.appendSlice(_.alloc, "/>");
    }

    pub fn writeEndTag(*_, tag: []const u8)! {
        if (_.depth > 0) _.depth -= 1;
        try _.out.appendSlice(_.alloc, "</");
        try _.out.appendSlice(_.alloc, tag);
        try _.out.append(_.alloc, '>');
    }

    pub fn writeText(*_, text: []const u8)! {
        try appendEscapedText(_.alloc, _.out, text);
    }

    pub fn writeRaw(*_, raw: []const u8)! {
        try _.out.appendSlice(_.alloc, raw);
    }

    pub fn writeCData(*_, data: []const u8)! {
        try _.out.appendSlice(_.alloc, "<![CDATA[");
        try _.out.appendSlice(_.alloc, data);
        try _.out.appendSlice(_.alloc, "]]>");
    }
}

/// Write the XML declaration, SVG DOCTYPE, root `<svg>` element, and header comments.
pub fn writeHeader(svg: *SvgWriter, imageheight: usize, cfg: SvgRenderConfig)! {
    try svg.writeDecl();
    try svg.writeDocType("svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\" \"http://www.w3.org/Graphics/SVG/1.1/DTD/svg11.dtd\"");

    const imagewidth = cfg.image_width ?? DEFAULT_IMAGE_WIDTH;
    let w_buf: [32]u8 = undefined;
    let h_buf: [32]u8 = undefined;
    let vb_buf: [64]u8 = undefined;
    const w_str = std.fmt.bufPrint(&w_buf, "{d}", .{imagewidth}) catch unreachable;
    const h_str = std.fmt.bufPrint(&h_buf, "{d}", .{imageheight}) catch unreachable;
    const vb_str = std.fmt.bufPrint(&vb_buf, "0 0 {d} {d}", .{ imagewidth, imageheight }) catch unreachable;

    const svg_attrs: [8]SvgAttr = [
        SvgAttr { key: "version", value: "1.1" },
        SvgAttr { key: "width", value: w_str },
        SvgAttr { key: "height", value: h_str },
        SvgAttr { key: "onload", value: "init(evt)" },
        SvgAttr { key: "viewBox", value: vb_str },
        SvgAttr { key: "xmlns", value: "http://www.w3.org/2000/svg" },
        SvgAttr { key: "xmlns:xlink", value: "http://www.w3.org/1999/xlink" },
        SvgAttr { key: "xmlns:fg", value: "http://github.com/jonhoo/inferno" },
    ];
    try svg.writeStartTag("svg", &svg_attrs);

    try svg.writeComment("Flame graph stack visualization. See https://github.com/brendangregg/FlameGraph for latest version, and http://www.brendangregg.com/flamegraphs.html for examples.");

    const notes_comment = try std.fmt.allocPrint(svg.alloc, "NOTES: {s}", .{cfg.notes});
    defer { unsafe { svg.alloc.free(notes_comment); } }
    try svg.writeComment(notes_comment);
}

/// Write a `<text>` element at `(x, y)` with optional extra attributes.
pub fn writeStr(
    svg: *SvgWriter,
    x: Dimension,
    y: f64,
    text: []const u8,
    extra: []const SvgAttr,
)! {
    let x_buf: [48]u8 = undefined;
    let y_buf: [48]u8 = undefined;
    const x_str = if (x.kind == DimensionKind.Pixels)
        (std.fmt.bufPrint(&x_buf, "{d}.00", .{x.px}) catch unreachable)
    else
        (std.fmt.bufPrint(&x_buf, "{d:.4}%", .{x.pct}) catch unreachable);
    const y_str = std.fmt.bufPrint(&y_buf, "{d:.2}", .{y}) catch unreachable;

    let attrs = ManagedVec<SvgAttr>.init(svg.alloc);
    for (e of extra) {
        try attrs.push(e);
    }
    try attrs.push(SvgAttr { key: "x", value: x_str });
    try attrs.push(SvgAttr { key: "y", value: y_str });

    try svg.writeStartTag("text", attrs.items);
    try svg.writeText(text);
    try svg.writeEndTag("text");
}

/// Write `<defs>`, `<style>`, `<script>`, background `<rect>`, title, subtitle, and UI controls.
pub fn writePrelude(svg: *SvgWriter, style: StyleOptions, cfg: SvgRenderConfig)! {
    // <defs><linearGradient id="background" ...>
    try svg.writeStartTag("defs", &.{});
    const grad_attrs: [5]SvgAttr = [
        SvgAttr { key: "id", value: "background" },
        SvgAttr { key: "y1", value: "0" },
        SvgAttr { key: "y2", value: "1" },
        SvgAttr { key: "x1", value: "0" },
        SvgAttr { key: "x2", value: "0" },
    ];
    try svg.writeStartTag("linearGradient", &grad_attrs);
    const stop1: [2]SvgAttr = [
        SvgAttr { key: "stop-color", value: style.bgcolor1 },
        SvgAttr { key: "offset", value: "5%" },
    ];
    try svg.writeEmptyTag("stop", &stop1);
    const stop2: [2]SvgAttr = [
        SvgAttr { key: "stop-color", value: style.bgcolor2 },
        SvgAttr { key: "offset", value: "95%" },
    ];
    try svg.writeEmptyTag("stop", &stop2);
    try svg.writeEndTag("linearGradient");
    try svg.writeEndTag("defs");

    // <style type="text/css">
    const style_attrs: [1]SvgAttr = [SvgAttr { key: "type", value: "text/css" }];
    try svg.writeStartTag("style", &style_attrs);

    const font_owned = if (isGenericFontFamily(cfg.font_type))
        try unsafe { svg.alloc.dupe(u8, cfg.font_type) }
    else
        try enquote(svg.alloc, '"', cfg.font_type);
    defer { unsafe { svg.alloc.free(font_owned); } }

    const titlesize = cfg.font_size + 5;
    const css_header = try std.fmt.allocPrint(
        svg.alloc,
        "\ntext {{ font-family:{s}; font-size:{d}px }}\n#title {{ text-anchor:middle; font-size:{d}px; }}\n",
        .{ font_owned, cfg.font_size, titlesize },
    );
    defer { unsafe { svg.alloc.free(css_header); } }
    try svg.writeRaw(css_header);

    if (sc := style.strokecolor) {
        const stroke_css = try std.fmt.allocPrint(
            svg.alloc,
            "#frames > g > rect {{ stroke:{s}; stroke-width:1; }}\n",
            .{sc},
        );
        defer { unsafe { svg.alloc.free(stroke_css); } }
        try svg.writeRaw(stroke_css);
    }
    try svg.writeRaw(FLAMEGRAPH_CSS);
    try svg.writeEndTag("style");

    // <script type="text/ecmascript">
    const script_attrs: [1]SvgAttr = [SvgAttr { key: "type", value: "text/ecmascript" }];
    try svg.writeStartTag("script", &script_attrs);

    const nametype_q = try enquote(svg.alloc, '\'', cfg.name_type);
    defer { unsafe { svg.alloc.free(nametype_q); } }

    const inverted_str: []const u8 = if (cfg.direction == Direction.Inverted) "true" else "false";
    const fluid_str: []const u8 = if (cfg.image_width == null) "true" else "false";
    const trunc_right_str: []const u8 = if (cfg.text_truncate_direction == TextTruncateDirection.Right) "true" else "false";

    const js_vars = try std.fmt.allocPrint(
        svg.alloc,
        "\n        var nametype = {s};\n        var fontsize = {d};\n        var fontwidth = {d};\n        var xpad = {d};\n        var inverted = {s};\n        var searchcolor = '{s}';\n        var fluiddrawing = {s};\n        var truncate_text_right = {s};\n    ",
        .{
            nametype_q,
            cfg.font_size,
            cfg.font_width,
            XPAD,
            inverted_str,
            cfg.search_color_rgb,
            fluid_str,
            trunc_right_str,
        },
    );
    defer { unsafe { svg.alloc.free(js_vars); } }
    try svg.writeCData(js_vars);

    if (!cfg.no_javascript) {
        try svg.writeCData(FLAMEGRAPH_JS);
    }
    try svg.writeEndTag("script");

    // Background <rect>
    let ih_buf: [32]u8 = undefined;
    const ih_str = std.fmt.bufPrint(&ih_buf, "{d}", .{style.imageheight}) catch unreachable;
    const bg_rect: [5]SvgAttr = [
        SvgAttr { key: "x", value: "0" },
        SvgAttr { key: "y", value: "0" },
        SvgAttr { key: "width", value: "100%" },
        SvgAttr { key: "height", value: ih_str },
        SvgAttr { key: "fill", value: "url(#background)" },
    ];
    try svg.writeEmptyTag("rect", &bg_rect);

    // Title
    const title_extra: [2]SvgAttr = [
        SvgAttr { key: "id", value: "title" },
        SvgAttr { key: "fill", value: style.uicolor },
    ];
    try writeStr(svg, Dimension.percent(50.0), @as(f64, @floatFromInt(cfg.font_size * 2)), cfg.title, &title_extra);

    // Optional subtitle
    if (sub := cfg.subtitle) {
        const sub_extra: [1]SvgAttr = [SvgAttr { key: "id", value: "subtitle" }];
        try writeStr(svg, Dimension.percent(50.0), @as(f64, @floatFromInt(cfg.font_size * 4)), sub, &sub_extra);
    }

    const image_width = cfg.image_width ?? DEFAULT_IMAGE_WIDTH;

    // Details text
    const details_y: usize = if (cfg.direction == Direction.Straight)
        style.imageheight - (cfg.ypad2 / 2)
    else
        cfg.ypad1 - cfg.font_size;
    const details_extra: [2]SvgAttr = [
        SvgAttr { key: "id", value: "details" },
        SvgAttr { key: "fill", value: style.uicolor },
    ];
    try writeStr(svg, Dimension.pixels(XPAD), @as(f64, @floatFromInt(details_y)), " ", &details_extra);

    // Reset Zoom button
    const unzoom_extra: [3]SvgAttr = [
        SvgAttr { key: "id", value: "unzoom" },
        SvgAttr { key: "class", value: "hide" },
        SvgAttr { key: "fill", value: style.uicolor },
    ];
    try writeStr(svg, Dimension.pixels(XPAD), @as(f64, @floatFromInt(cfg.font_size * 2)), "Reset Zoom", &unzoom_extra);

    // Search button
    const search_extra: [2]SvgAttr = [
        SvgAttr { key: "id", value: "search" },
        SvgAttr { key: "fill", value: style.uicolor },
    ];
    try writeStr(svg, Dimension.pixels(image_width - XPAD), @as(f64, @floatFromInt(cfg.font_size * 2)), "Search", &search_extra);

    // Matched text
    const matched_extra: [2]SvgAttr = [
        SvgAttr { key: "id", value: "matched" },
        SvgAttr { key: "fill", value: style.uicolor },
    ];
    try writeStr(svg, Dimension.pixels(image_width - XPAD), @as(f64, @floatFromInt(style.imageheight - (cfg.ypad2 / 2))), " ", &matched_extra);
}
