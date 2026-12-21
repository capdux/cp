// packages/inferno/src/flamegraph/flamegraph.cp
// Interactive SVG flame graph and flame chart generator,
// mirroring `inferno::flamegraph`.

const std = @import("std");
import {
    LineReader,
    trimAscii,
    formatWithCommas,
    readFileBytes,
} from "../collapse/common.cp";
import { XorShift64 } from "./rand.cp";
import { FrameAttrs, FuncFrameAttrsMap } from "./attrs.cp";
import {
    Color,
    VDGREY,
    DGREY,
    Palette,
    BackgroundColor,
    SearchColor,
    StrokeColor,
    PaletteMap,
    colorForFrame,
    colorScale,
    bgcolorFor,
} from "./color.cp";
import { TimedFrame, rfindSamples, mergeFrames } from "./merge.cp";
import {
    XPAD,
    FRAMEPAD,
    DEFAULT_IMAGE_WIDTH,
    Direction,
    TextTruncateDirection,
    Dimension,
    SvgAttr,
    StyleOptions,
    SvgRenderConfig,
    SvgWriter,
    writeHeader,
    writePrelude,
    writeStr,
} from "./svg.cp";

export {
    XPAD,
    FRAMEPAD,
    DEFAULT_IMAGE_WIDTH,
    Direction,
    TextTruncateDirection,
    Dimension,
    SvgAttr,
    StyleOptions,
    SvgRenderConfig,
    SvgWriter,
    FLAMEGRAPH_CSS,
    FLAMEGRAPH_JS,
    enquote,
} from "./svg.cp";

export {
    XorShift64,
    sampleUniform,
} from "./rand.cp";

export {
    AttrPair,
    FrameAttrs,
    FuncFrameAttrsMap,
} from "./attrs.cp";

export {
    Frame,
    TimedFrame,
    FrameTime,
    MergeResult,
    RfindSamplesResult,
    rfindSamples,
    mergeFrames,
} from "./merge.cp";

export {
    Color,
    VDGREY,
    DGREY,
    BasicPalette,
    MultiPalette,
    PaletteKind,
    Palette,
    PALETTE_VARIANTS,
    BackgroundColorKind,
    BackgroundColor,
    SearchColor,
    StrokeColor,
    parseHexColor,
    resolveJava,
    resolvePerl,
    resolvePython,
    resolveJs,
    resolveWakeup,
    resolveRust,
    resolvePalette,
    PaletteLine,
    parseRgbString,
    parsePaletteLine,
    PaletteMap,
    namehash,
    rgbComponentsForPalette,
    colorForFrame,
    colorScale,
    defaultBgColorFor,
    BgGradient,
    bgcolorFor,
} from "./color.cp";

// Default constants mirroring `inferno::flamegraph::defaults`.
pub const DEFAULT_COLORS: []const u8 = "hot";
pub const DEFAULT_SEARCH_COLOR: []const u8 = "#e600e6";
pub const DEFAULT_UI_COLOR: []const u8 = "#000000";
pub const DEFAULT_STROKE_COLOR: []const u8 = "none";
pub const DEFAULT_TITLE: []const u8 = "Flame Graph";
pub const DEFAULT_CHART_TITLE: []const u8 = "Flame Chart";
pub const DEFAULT_FRAME_HEIGHT: usize = 16;
pub const DEFAULT_MIN_WIDTH: f64 = 0.01;
pub const DEFAULT_FONT_TYPE: []const u8 = "monospace";
pub const DEFAULT_FONT_SIZE: usize = 12;
pub const DEFAULT_FONT_WIDTH: f64 = 0.59;
pub const DEFAULT_COUNT_NAME: []const u8 = "samples";
pub const DEFAULT_NAME_TYPE: []const u8 = "Function:";
pub const DEFAULT_FACTOR: f64 = 1.0;

/// Configuration options for generating a flame graph SVG.
pub struct FlamegraphOptions {
    pub colors: Palette = Palette.defaultPalette(),
    pub bgcolors: BackgroundColor? = null,
    pub uicolor: Color = Color.rgb(0, 0, 0),
    pub hash: bool = false,
    pub deterministic: bool = false,
    pub palette_map: (*PaletteMap)? = null,
    pub func_frameattrs: (*const FuncFrameAttrsMap)? = null,
    pub direction: Direction = Direction.Straight,
    pub search_color: SearchColor = SearchColor.defaultColor(),
    pub stroke_color: StrokeColor = StrokeColor.none(),
    pub title: []const u8 = DEFAULT_TITLE,
    pub subtitle: ([]const u8)? = null,
    pub image_width: usize? = null,
    pub frame_height: usize = DEFAULT_FRAME_HEIGHT,
    pub min_width: f64 = DEFAULT_MIN_WIDTH,
    pub font_type: []const u8 = DEFAULT_FONT_TYPE,
    pub font_size: usize = DEFAULT_FONT_SIZE,
    pub font_width: f64 = DEFAULT_FONT_WIDTH,
    pub text_truncate_direction: TextTruncateDirection = TextTruncateDirection.Left,
    pub count_name: []const u8 = DEFAULT_COUNT_NAME,
    pub name_type: []const u8 = DEFAULT_NAME_TYPE,
    pub notes: []const u8 = "",
    pub negate_differentials: bool = false,
    pub factor: f64 = DEFAULT_FACTOR,
    pub pretty_xml: bool = false,
    pub no_sort: bool = false,
    pub reverse_stack_order: bool = false,
    pub no_javascript: bool = false,
    pub color_diffusion: bool = false,
    pub flame_chart: bool = false,
    pub base: []const []const u8 = &.{},

    pub static fn defaultOptions(): FlamegraphOptions {
        return FlamegraphOptions {};
    }

    /// Top vertical padding including title and optional subtitle.
    pub fn ypad1(): usize {
        const subtitle_height: usize = if (_.subtitle != null) _.font_size * 2 else 0;
        if (_.direction == Direction.Straight) {
            return _.font_size * 3 + subtitle_height;
        }
        return _.font_size * 4 + subtitle_height + 4;
    }

    /// Bottom vertical padding including details bar.
    pub fn ypad2(): usize {
        if (_.direction == Direction.Straight) {
            return _.font_size * 2 + 10;
        }
        return _.font_size + 10;
    }

    fn toSvgConfig(): SvgRenderConfig {
        return SvgRenderConfig {
            image_width: _.image_width,
            notes: _.notes,
            font_type: _.font_type,
            font_size: _.font_size,
            font_width: _.font_width,
            name_type: _.name_type,
            direction: _.direction,
            search_color_rgb: "",
            text_truncate_direction: _.text_truncate_direction,
            no_javascript: _.no_javascript,
            title: _.title,
            subtitle: _.subtitle,
            ypad1: _.ypad1(),
            ypad2: _.ypad2(),
        };
    }
}

struct Rectangle {
    x1_samples: u64,
    x1_pct: f64,
    y1: usize,
    x2_samples: u64,
    x2_pct: f64,
    y2: usize,

    fn widthPct(): f64 {
        return _.x2_pct - _.x1_pct;
    }

    fn height(): usize {
        return _.y2 - _.y1;
    }
}

/// Strip FlameGraph type annotations (`_[k]`, `_[w]`, `_[i]`, `_[j]`) from a function name.
pub fn deannotate(f: []const u8): []const u8 {
    if (f.len >= 4 && f[f.len - 1] == ']') {
        if (ai := std.mem.lastIndexOf(u8, f, "_[")) {
            if (f.len - ai == 4) {
                const tag = f[ai + 2];
                if (tag == 'k' || tag == 'w' || tag == 'i' || tag == 'j') {
                    return f[0..ai];
                }
            }
        }
    }
    return f;
}

fn compareSlices(_ctx: void, a: []const u8, b: []const u8): bool {
    return std.mem.order(u8, a, b) == .lt;
}

fn writeFilledRectangle(svg: *SvgWriter, rect: Rectangle, color: Color)! {
    let x_buf: [32]u8 = undefined;
    let y_buf: [32]u8 = undefined;
    let w_buf: [32]u8 = undefined;
    let h_buf: [32]u8 = undefined;
    let c_buf: [32]u8 = undefined;
    let xs_buf: [32]u8 = undefined;
    let ws_buf: [32]u8 = undefined;

    const x_str = std.fmt.bufPrint(&x_buf, "{d:.4}%", .{rect.x1_pct}) catch unreachable;
    const y_str = std.fmt.bufPrint(&y_buf, "{d}", .{rect.y1}) catch unreachable;
    const w_str = std.fmt.bufPrint(&w_buf, "{d:.4}%", .{rect.widthPct()}) catch unreachable;
    const h_str = std.fmt.bufPrint(&h_buf, "{d}", .{rect.height()}) catch unreachable;
    const c_str = color.formatRgb(&c_buf);
    const xs_str = std.fmt.bufPrint(&xs_buf, "{d}", .{rect.x1_samples}) catch unreachable;
    const ws_str = std.fmt.bufPrint(&ws_buf, "{d}", .{rect.x2_samples - rect.x1_samples}) catch unreachable;

    const attrs: [7]SvgAttr = [
        SvgAttr { key: "x", value: x_str },
        SvgAttr { key: "y", value: y_str },
        SvgAttr { key: "width", value: w_str },
        SvgAttr { key: "height", value: h_str },
        SvgAttr { key: "fill", value: c_str },
        SvgAttr { key: "fg:x", value: xs_str },
        SvgAttr { key: "fg:w", value: ws_str },
    ];
    try svg.writeEmptyTag("rect", &attrs);
}

fn matchesBaseSymbol(base: []const []const u8, symbol: []const u8): bool {
    for (b of base) {
        if (std.mem.eql(u8, b, symbol)) return true;
    }
    return false;
}

/// Produce a flame graph SVG from a slice of folded stack lines, appending SVG bytes to `out`.
pub fn fromLines(
    alloc: std.mem.Allocator,
    opt: *FlamegraphOptions,
    raw_lines: []const []const u8,
    out: *std.ArrayListUnmanaged(u8),
)! {
    // Filter out empty lines and `# ` comment lines.
    let filtered: std.ArrayListUnmanaged([]const u8) = .empty;
    defer filtered.deinit(alloc);
    for (rl of raw_lines) {
        const line = trimAscii(rl);
        if (line.len == 0 || std.mem.startsWith(u8, line, "# ")) continue;
        try filtered.append(alloc, line);
    }

    let reversed_owned: std.ArrayListUnmanaged([]u8) = .empty;
    defer {
        for (s of reversed_owned.items) {
            unsafe { alloc.free(s); }
        }
        reversed_owned.deinit(alloc);
    }

    let lines_for_merge: std.ArrayListUnmanaged([]const u8) = .empty;
    defer lines_for_merge.deinit(alloc);

    let suppress_sort_check = false;

    if (opt.reverse_stack_order) {
        for (line of filtered.items) {
            let samples_idx: usize = line.len;
            if (r1 := rfindSamples(line)) {
                samples_idx = r1.samples_idx;
            }
            if (samples_idx > 1) {
                if (r2 := rfindSamples(line[0 .. samples_idx - 1])) {
                    samples_idx = r2.samples_idx;
                }
            }

            // Collect frames and reverse them.
            const stack_part = trimAscii(line[0..samples_idx]);
            let parts: std.ArrayListUnmanaged([]const u8) = .empty;
            defer parts.deinit(alloc);
            let pit = std.mem.splitScalar(u8, stack_part, ';');
            while (p := pit.next()) {
                try parts.append(alloc, p);
            }

            let buf: std.ArrayListUnmanaged(u8) = .empty;
            errdefer buf.deinit(alloc);
            let idx = parts.items.len;
            let first = true;
            while (idx > 0) {
                idx -= 1;
                if (!first) try buf.append(alloc, ';');
                first = false;
                try buf.appendSlice(alloc, parts.items[idx]);
            }
            try buf.append(alloc, ' ');
            try buf.appendSlice(alloc, line[samples_idx..]);
            const trimmed_owned = try unsafe { alloc.dupe(u8, trimAscii(buf.items)) };
            buf.deinit(alloc);
            try reversed_owned.append(alloc, trimmed_owned);
            try lines_for_merge.append(alloc, trimmed_owned);
        }
        std.mem.sort([]const u8, lines_for_merge.items, {}, compareSlices);
    } else if (opt.flame_chart) {
        let idx = filtered.items.len;
        while (idx > 0) {
            idx -= 1;
            try lines_for_merge.append(alloc, filtered.items[idx]);
        }
        suppress_sort_check = true;
    } else if (opt.no_sort) {
        for (line of filtered.items) {
            try lines_for_merge.append(alloc, line);
        }
    } else {
        if (opt.base.len == 0) {
            for (line of filtered.items) {
                try lines_for_merge.append(alloc, line);
            }
        } else {
            for (line of filtered.items) {
                // Find the rightmost frame matching any base symbol.
                let cursor: usize = line.len;
                let found_base = false;
                let it = std.mem.splitBackwardsScalar(u8, line, ';');
                while (symbol := it.next()) {
                    cursor -= symbol.len;
                    if (matchesBaseSymbol(opt.base, symbol)) {
                        found_base = true;
                        break;
                    }
                    if (cursor > 0) cursor -= 1;
                }
                if (found_base && cursor > 0) {
                    try lines_for_merge.append(alloc, line[cursor..]);
                }
            }
        }
        std.mem.sort([]const u8, lines_for_merge.items, {}, compareSlices);
    }

    let merged = try mergeFrames(alloc, lines_for_merge.items, suppress_sort_check);
    defer merged.deinit(alloc);

    let svg = SvgWriter.init(alloc, out, opt.pretty_xml);
    let search_buf: [32]u8 = undefined;
    let svg_cfg = opt.toSvgConfig();
    svg_cfg.search_color_rgb = opt.search_color.formatRgb(&search_buf);

    if (merged.time == 0) {
        const err_height = opt.font_size * 5;
        try writeHeader(&svg, err_height, svg_cfg);
        try writeStr(
            &svg,
            Dimension.percent(50.0),
            @as(f64, @floatFromInt(opt.font_size * 2)),
            "ERROR: No valid input provided to flamegraph",
            &.{},
        );
        try svg.writeEndTag("svg");
        return error.InvalidData;
    }

    const image_width_f: f64 = @floatFromInt(opt.image_width ?? DEFAULT_IMAGE_WIDTH);
    const timemax = merged.time;
    const widthpertime_pct: f64 = 100.0 / @as(f64, @floatFromInt(timemax));
    const minwidth_time: f64 = opt.min_width / widthpertime_pct;

    // Prune blocks narrower than `min_width` and compute `depthmax`.
    let kept_frames: std.ArrayListUnmanaged(TimedFrame) = .empty;
    defer kept_frames.deinit(alloc);
    let depthmax: usize = 0;

    for (frame of merged.frames.items) {
        const span: f64 = @floatFromInt(frame.end_time - frame.start_time);
        if (span >= minwidth_time) {
            if (frame.location.depth > depthmax) {
                depthmax = frame.location.depth;
            }
            try kept_frames.append(alloc, frame);
        }
    }

    const imageheight = ((depthmax + 1) * opt.frame_height) + opt.ypad1() + opt.ypad2();
    try writeHeader(&svg, imageheight, svg_cfg);

    let bg = try bgcolorFor(alloc, opt.bgcolors, opt.colors);
    defer bg.deinit(alloc);

    let ui_buf: [32]u8 = undefined;
    const ui_str = opt.uicolor.formatRgb(&ui_buf);

    let stroke_buf: [32]u8 = undefined;
    const stroke_opt: ([]const u8)? = if (opt.stroke_color.has_color)
        opt.stroke_color.color.formatRgb(&stroke_buf)
    else
        null;

    const style_opts = StyleOptions {
        imageheight: imageheight,
        bgcolor1: bg.color1,
        bgcolor2: bg.color2,
        uicolor: ui_str,
        strokecolor: stroke_opt,
    };
    try writePrelude(&svg, style_opts, svg_cfg);

    // Frames container `<svg id="frames" ...>`
    let cx_buf: [32]u8 = undefined;
    let cw_buf: [32]u8 = undefined;
    let ts_buf: [32]u8 = undefined;
    const cx_str = std.fmt.bufPrint(&cx_buf, "{d}", .{XPAD}) catch unreachable;
    const cw_str = std.fmt.bufPrint(&cw_buf, "{d}", .{@as(usize, @intFromFloat(image_width_f)) - XPAD - XPAD}) catch unreachable;
    const ts_str = std.fmt.bufPrint(&ts_buf, "{d}", .{timemax}) catch unreachable;

    const container_attrs: [4]SvgAttr = [
        SvgAttr { key: "id", value: "frames" },
        SvgAttr { key: "x", value: cx_str },
        SvgAttr { key: "width", value: cw_str },
        SvgAttr { key: "total_samples", value: ts_str },
    ];
    try svg.writeStartTag("svg", &container_attrs);

    let rng = XorShift64.init(1234);

    for (frame of kept_frames.items) {
        const x1_pct = @as(f64, @floatFromInt(frame.start_time)) * widthpertime_pct;
        const x2_pct = @as(f64, @floatFromInt(frame.end_time)) * widthpertime_pct;

        let y1: usize = 0;
        let y2: usize = 0;
        if (opt.direction == Direction.Straight) {
            y1 = imageheight - opt.ypad2() - (frame.location.depth + 1) * opt.frame_height + FRAMEPAD;
            y2 = imageheight - opt.ypad2() - frame.location.depth * opt.frame_height;
        } else {
            y1 = opt.ypad1() + frame.location.depth * opt.frame_height;
            y2 = opt.ypad1() + (frame.location.depth + 1) * opt.frame_height - FRAMEPAD;
        }

        const rect = Rectangle {
            x1_samples: frame.start_time,
            x1_pct: x1_pct,
            y1: y1,
            x2_samples: frame.end_time,
            x2_pct: x2_pct,
            y2: y2,
        };

        const scaled_samples = @round(@as(f64, @floatFromInt(frame.end_time - frame.start_time)) * opt.factor);
        const samples: u64 = if (scaled_samples < 0.0) 0 else @as(u64, @intFromFloat(scaled_samples));
        let comma_buf: [48]u8 = undefined;
        const samples_txt = formatWithCommas(&comma_buf, samples);

        // Build tooltip info string
        let info_owned: []u8 = "";
        if (frame.location.function.len == 0 && frame.location.depth == 0) {
            info_owned = try std.fmt.allocPrint(alloc, "all ({s} {s}, 100%)", .{ samples_txt, opt.count_name });
        } else {
            const pct = 100.0 * @as(f64, @floatFromInt(samples)) / (@as(f64, @floatFromInt(timemax)) * opt.factor);
            const func_clean = deannotate(frame.location.function);
            if (delta_raw := frame.delta) {
                if (delta_raw == 0) {
                    info_owned = try std.fmt.allocPrint(
                        alloc,
                        "{s} ({s} {s}, {d:.2}%; 0.00%)",
                        .{ func_clean, samples_txt, opt.count_name, pct },
                    );
                } else {
                    const delta = if (opt.negate_differentials) -delta_raw else delta_raw;
                    const delta_pct = 100.0 * @as(f64, @floatFromInt(delta)) / (@as(f64, @floatFromInt(timemax)) * opt.factor);
                    if (delta_pct >= 0.0) {
                        info_owned = try std.fmt.allocPrint(
                            alloc,
                            "{s} ({s} {s}, {d:.2}%; +{d:.2}%)",
                            .{ func_clean, samples_txt, opt.count_name, pct, delta_pct },
                        );
                    } else {
                        info_owned = try std.fmt.allocPrint(
                            alloc,
                            "{s} ({s} {s}, {d:.2}%; {d:.2}%)",
                            .{ func_clean, samples_txt, opt.count_name, pct, delta_pct },
                        );
                    }
                }
            } else {
                info_owned = try std.fmt.allocPrint(
                    alloc,
                    "{s} ({s} {s}, {d:.2}%)",
                    .{ func_clean, samples_txt, opt.count_name, pct },
                );
            }
        }
        defer { unsafe { alloc.free(info_owned); } }

        // Container element (`<g>` or `<a>` if custom `xlink:href` attribute present).
        let has_href = false;
        let title_str: []const u8 = info_owned;
        if (attrs_map := opt.func_frameattrs) {
            if (fa := attrs_map.frameattrsForFunc(frame.location.function)) {
                let extra_attrs: std.ArrayListUnmanaged(SvgAttr) = .empty;
                defer extra_attrs.deinit(alloc);
                for (pair of fa.attrs.items) {
                    try extra_attrs.append(alloc, SvgAttr { key: pair.name, value: pair.value });
                }
                if (fa.containsAttr("xlink:href")) {
                    has_href = true;
                    try svg.writeStartTag("a", extra_attrs.items);
                } else {
                    try svg.writeStartTag("g", extra_attrs.items);
                }
                if (custom_title := fa.title) {
                    title_str = custom_title;
                }
            } else {
                try svg.writeStartTag("g", &.{});
            }
        } else {
            try svg.writeStartTag("g", &.{});
        }

        try svg.writeStartTag("title", &.{});
        try svg.writeText(title_str);
        try svg.writeEndTag("title");

        // Select frame color
        let color = VDGREY;
        if (std.mem.eql(u8, frame.location.function, "--")) {
            color = VDGREY;
        } else if (std.mem.eql(u8, frame.location.function, "-")) {
            color = DGREY;
        } else if (opt.color_diffusion) {
            const ratio = (x2_pct - x1_pct) / 100.0;
            const scaled = @sqrt(if (ratio < 0.0) 0.0 else ratio) * 2000.0;
            color = colorScale(@as(isize, @intFromFloat(scaled)), 2000);
        } else if (delta_raw := frame.delta) {
            const delta = if (opt.negate_differentials) -delta_raw else delta_raw;
            color = colorScale(delta, merged.delta_max);
        } else if (pm := opt.palette_map) {
            if (existing := pm.get(frame.location.function)) {
                color = existing;
            } else {
                color = colorForFrame(opt.colors, opt.hash, opt.deterministic, frame.location.function, &rng);
                * = try pm.insert(frame.location.function, color);
            }
        } else {
            color = colorForFrame(opt.colors, opt.hash, opt.deterministic, frame.location.function, &rng);
        }

        try writeFilledRectangle(&svg, rect, color);

        // Compute truncated frame label text
        const char_width_pct = 100.0 * @as(f64, @floatFromInt(opt.font_size)) * opt.font_width / image_width_f;
        const fitchars_f = @trunc(rect.widthPct() / char_width_pct);
        const fitchars: usize = if (fitchars_f < 0.0) 0 else @as(usize, @intFromFloat(fitchars_f));

        let label_owned: ([]u8)? = null;
        defer {
            if (lo := label_owned) {
                unsafe { alloc.free(lo); }
            }
        }
        let label_text: []const u8 = "";

        if (fitchars >= 3) {
            const f = deannotate(frame.location.function);
            if (f.len < fitchars) {
                label_text = f;
            } else {
                // Take up to `fitchars - 2` UTF-8 codepoints plus `".."`.
                let byte_end: usize = 0;
                let cp_count: usize = 0;
                const max_cps = fitchars - 2;
                while (byte_end < f.len && cp_count < max_cps) {
                    const seq = std.unicode.utf8ByteSequenceLength(f[byte_end]) catch 1;
                    byte_end = @min(byte_end + seq, f.len);
                    cp_count += 1;
                }
                const trunc = try std.fmt.allocPrint(alloc, "{s}..", .{f[0..byte_end]});
                label_owned = trunc;
                label_text = trunc;
            }
        }

        try writeStr(
            &svg,
            Dimension.percent(rect.x1_pct + 100.0 * 3.0 / image_width_f),
            3.0 + @as(f64, @floatFromInt(rect.y1 + rect.y2)) / 2.0,
            label_text,
            &.{},
        );

        if (has_href) {
            try svg.writeEndTag("a");
        } else {
            try svg.writeEndTag("g");
        }
    }

    try svg.writeEndTag("svg");
    try svg.writeEndTag("svg");
}

/// Produce a flame graph SVG from an in-memory folded stack byte slice.
pub fn fromSlice(
    alloc: std.mem.Allocator,
    opt: *FlamegraphOptions,
    input: []const u8,
    out: *std.ArrayListUnmanaged(u8),
)! {
    let lines: std.ArrayListUnmanaged([]const u8) = .empty;
    defer lines.deinit(alloc);

    let reader = LineReader.init(input);
    while (line := reader.readLine()) {
        try lines.append(alloc, line);
    }
    try fromLines(alloc, opt, lines.items, out);
}

/// Produce a flame graph SVG from one or more folded stack file paths on disk.
pub fn fromFiles(
    alloc: std.mem.Allocator,
    opt: *FlamegraphOptions,
    files: []const []const u8,
    out: *std.ArrayListUnmanaged(u8),
)! {
    let combined: std.ArrayListUnmanaged(u8) = .empty;
    defer combined.deinit(alloc);

    for (path of files) {
        const bytes = try readFileBytes(alloc, path, 256 * 1024 * 1024);
        defer { unsafe { alloc.free(bytes); } }
        try combined.appendSlice(alloc, bytes);
        if (bytes.len > 0 && bytes[bytes.len - 1] != '\n') {
            try combined.append(alloc, '\n');
        }
    }
    try fromSlice(alloc, opt, combined.items, out);
}
