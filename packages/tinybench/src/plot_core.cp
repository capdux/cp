// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Shared plotting primitives, color palette, coordinate transforms, tick generation,
// SVG canvas writer, PlotContext, PlotData, and the `Plotter` trait.
// Mirrors `criterion/src/plot/mod.rs`.

import { TextBuf, LargeBuf, CriterionFs, BoolResult } from "./error.cp";
import { formatFixed, short } from "./format.cp";
import { mathAbs, mathMin, mathMax, mathFloor, mathCeil, mathLn, mathExp, mathPow } from "./stats_core.cp";
import { Statistic, Estimate, Estimates } from "./estimate.cp";
import { BenchmarkId, AxisScale, PlotConfiguration } from "./benchmark.cp";
import { MeasurementData, ComparisonData, ReportContext } from "./report.cp";

const FEATURE_STD: bool = true;
const FEATURE_PLOTTERS: bool = true;
const FEATURE_GNUPLOT: bool = true;

/// Default plot width in pixels matching Criterion's standard figure size `(960, 540)`.
pub const DEFAULT_PLOT_WIDTH: u32 = 960;

/// Default plot height in pixels matching Criterion's standard figure size `(960, 540)`.
pub const DEFAULT_PLOT_HEIGHT: u32 = 540;

/// Small thumbnail plot width in pixels matching Criterion's `(450, 300)`.
pub const SMALL_PLOT_WIDTH: u32 = 450;

/// Small thumbnail plot height in pixels matching Criterion's `(450, 300)`.
pub const SMALL_PLOT_HEIGHT: u32 = 300;

/// Number of KDE grid points used for PDF plots (`criterion::plot::KDE_POINTS`).
pub const KDE_POINTS: usize = 500;

/// RGB color triplet used across both Gnuplot and Plotters backends.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RgbColor {
    pub r: u8;
    pub g: u8;
    pub b: u8;

    /// Constructs an `RgbColor`.
    pub static fn rgb(r: u8, g: u8, b: u8): RgbColor {
        return RgbColor { r: r, g: g, b: b };
    }

    /// Formats this color as `#RRGGBB` hex string.
    pub fn toHex(): TextBuf {
        const hex: [16]u8 = [48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 65, 66, 67, 68, 69, 70];
        let out = TextBuf.empty();
        out.pushByte(35); // '#'
        out.pushByte(hex[(_.r >> 4) as usize]);
        out.pushByte(hex[(_.r & 0x0F) as usize]);
        out.pushByte(hex[(_.g >> 4) as usize]);
        out.pushByte(hex[(_.g & 0x0F) as usize]);
        out.pushByte(hex[(_.b >> 4) as usize]);
        out.pushByte(hex[(_.b & 0x0F) as usize]);
        return out;
    }

    /// Formats this color as `rgb(r,g,b)` for SVG stroke/fill attributes.
    pub fn toSvgRgb(): TextBuf {
        let out = TextBuf.fromSlice("rgb(");
        out.pushU64(_.r as u64);
        out.pushByte(44);
        out.pushU64(_.g as u64);
        out.pushByte(44);
        out.pushU64(_.b as u64);
        out.pushByte(41);
        return out;
    }
}

/// Official Criterion dark blue palette color (`#1F78B4`).
pub const COLOR_DARK_BLUE: RgbColor = RgbColor { r: 31, g: 120, b: 180 };

/// Official Criterion dark orange palette color (`#FF7F00`).
pub const COLOR_DARK_ORANGE: RgbColor = RgbColor { r: 255, g: 127, b: 0 };

/// Official Criterion dark red palette color (`#E31A1C`).
pub const COLOR_DARK_RED: RgbColor = RgbColor { r: 227, g: 26, b: 28 };

/// Official Criterion dark green palette color (`#33A02C`).
pub const COLOR_DARK_GREEN: RgbColor = RgbColor { r: 51, g: 160, b: 44 };

/// Official Criterion light blue palette color (`#A6CEE3`).
pub const COLOR_LIGHT_BLUE: RgbColor = RgbColor { r: 166, g: 206, b: 227 };

/// Official Criterion light red palette color (`#FB9A99`).
pub const COLOR_LIGHT_RED: RgbColor = RgbColor { r: 251, g: 154, b: 153 };

/// Official Criterion grid gray color (`#D3D3D3`).
pub const COLOR_GRID_GRAY: RgbColor = RgbColor { r: 211, g: 211, b: 211 };

/// Official Criterion comparison palette (8 distinct colors for multi-series line charts).
pub fn comparisonColor(index: usize): RgbColor {
    const idx = index % 8;
    if (idx == 0) { return RgbColor.rgb(178, 34, 34); }
    if (idx == 1) { return RgbColor.rgb(46, 139, 87); }
    if (idx == 2) { return RgbColor.rgb(0, 139, 139); }
    if (idx == 3) { return RgbColor.rgb(255, 215, 0); }
    if (idx == 4) { return RgbColor.rgb(0, 0, 139); }
    if (idx == 5) { return RgbColor.rgb(220, 20, 60); }
    if (idx == 6) { return RgbColor.rgb(139, 0, 139); }
    return RgbColor.rgb(0, 255, 127);
}

/// Dimensions `(width, height)` for a rendered plot figure.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PlotSize {
    pub width: u32;
    pub height: u32;

    /// Standard full-size plot `(960, 540)`.
    pub static fn standard(): PlotSize {
        return PlotSize { width: DEFAULT_PLOT_WIDTH, height: DEFAULT_PLOT_HEIGHT };
    }

    /// Thumbnail plot `(450, 300)`.
    pub static fn small(): PlotSize {
        return PlotSize { width: SMALL_PLOT_WIDTH, height: SMALL_PLOT_HEIGHT };
    }
}

/// Context passed to every `Plotter` rendering method.
/// Mirrors `criterion::plot::PlotContext`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PlotContext {
    pub group_name: TextBuf;
    pub id: BenchmarkId;
    pub report_ctx: ReportContext;
    pub size: PlotSize;
    pub is_thumbnail: bool;

    /// Constructs a `PlotContext` for a full-size plot.
    pub static fn create(group_name: []const u8, id: BenchmarkId, report_ctx: ReportContext): PlotContext {
        return PlotContext {
            group_name: TextBuf.fromSlice(group_name),
            id: id,
            report_ctx: report_ctx,
            size: PlotSize.standard(),
            is_thumbnail: false,
        };
    }

    /// Returns a copy configured for thumbnail rendering (`450x300`).
    pub fn thumbnail(): PlotContext {
        return PlotContext {
            group_name: _.group_name,
            id: _.id,
            report_ctx: _.report_ctx,
            size: PlotSize.small(),
            is_thumbnail: true,
        };
    }

    /// Resolves the output path for a plot file (e.g. `pdf.svg`, `regression.svg`).
    pub fn linePath(filename: []const u8): TextBuf {
        return _.report_ctx.reportPath(_.group_name.asSlice(), _.id, filename);
    }
}

/// Comparison mode selector for `PlotData`.
/// Mirrors `criterion::plot::LineComparison`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LineComparison {
    /// Comparing two runs (base vs new).
    BaseAndNew,
    /// Single run only (no baseline).
    Single,
}

/// Data bundle passed to `Plotter` methods.
/// Mirrors `criterion::plot::PlotData`.
@[Copy, Clone, PartialEq, Debug]
pub struct PlotData {
    pub measurement: MeasurementData;
    pub mode: LineComparison;

    /// Constructs `PlotData` from `MeasurementData`.
    pub static fn fromMeasurement(m: MeasurementData): PlotData {
        const mode = if (m.has_comparison) { LineComparison.BaseAndNew } else { LineComparison.Single };
        return PlotData { measurement: m, mode: mode };
    }
}

/// Single series point for summary violin and line comparison plots.
@[Copy, Clone, PartialEq, Debug]
pub struct SummarySeriesEntry {
    pub name: TextBuf;
    pub input_value: f64;
    pub typical_ns: f64;
    pub lower_ns: f64;
    pub upper_ns: f64;

    /// Constructs a `SummarySeriesEntry`.
    pub static fn create(name: []const u8, input_value: f64, est: Estimate): SummarySeriesEntry {
        return SummarySeriesEntry {
            name: TextBuf.fromSlice(name),
            input_value: input_value,
            typical_ns: est.point_estimate,
            lower_ns: est.confidence_interval.lower_bound,
            upper_ns: est.confidence_interval.upper_bound,
        };
    }
}

/// Collection of summary entries for group-level violin and line comparison charts.
@[Copy, Clone, PartialEq, Debug]
pub struct SummaryPlotData {
    pub group_name: TextBuf;
    pub axis_scale: AxisScale;
    pub entries: [16]SummarySeriesEntry;
    pub len: usize = 0;

    /// Creates an empty `SummaryPlotData`.
    pub static fn empty(group_name: []const u8, scale: AxisScale): SummaryPlotData {
        const zero_entry = SummarySeriesEntry {
            name: TextBuf.empty(),
            input_value: 0.0,
            typical_ns: 0.0,
            lower_ns: 0.0,
            upper_ns: 0.0,
        };
        const arr: [16]SummarySeriesEntry = [zero_entry; 16];
        return SummaryPlotData {
            group_name: TextBuf.fromSlice(group_name),
            axis_scale: scale,
            entries: arr,
            len: 0,
        };
    }

    /// Appends a benchmark entry to the summary dataset.
    pub fn push(*_, entry: SummarySeriesEntry) {
        if (_.len < 16) {
            _.entries[_.len] = entry;
            _.len += 1;
        }
    }

    /// Returns the maximum typical value across all entries.
    pub fn maxTypical(): f64 {
        let m: f64 = 0.0;
        let i: usize = 0;
        while (i < _.len) {
            if (_.entries[i].upper_ns > m) { m = _.entries[i].upper_ns; }
            i += 1;
        }
        return m;
    }

    /// Returns the minimum typical value across all entries.
    pub fn minTypical(): f64 {
        if (_.len == 0) { return 0.0; }
        let m = _.entries[0].lower_ns;
        let i: usize = 1;
        while (i < _.len) {
            if (_.entries[i].lower_ns < m) { m = _.entries[i].lower_ns; }
            i += 1;
        }
        return m;
    }
}

// ============================================================================
// Axis range, nice tick generation, and 2D viewport coordinate projection
// ============================================================================

/// Computed axis tick marks (`ticks[0..len]`).
@[Copy, Clone, PartialEq, Debug]
pub struct AxisTicks {
    pub ticks: [16]f64;
    pub len: usize = 0;
    pub min_val: f64 = 0.0;
    pub max_val: f64 = 1.0;
    pub step: f64 = 0.2;

    /// Computes "nice" human-readable axis ticks covering `[data_min, data_max]`.
    pub static fn generate(data_min: f64, data_max: f64, max_ticks: usize): AxisTicks {
        let lo = data_min;
        let hi = data_max;
        if (hi <= lo) {
            hi = lo + 1.0;
        }
        const range = hi - lo;
        const target = if (max_ticks < 2) { 2 } else if (max_ticks > 12) { 12 } else { max_ticks };
        const rough_step = range / ((target - 1) as f64);
        const exp = mathFloor(mathLn(rough_step) / 2.302585092994046);
        const mag = mathPow(10.0, exp);
        const norm = rough_step / mag;
        let nice_norm: f64 = 1.0;
        if (norm <= 1.0) { nice_norm = 1.0; }
        else if (norm <= 2.0) { nice_norm = 2.0; }
        else if (norm <= 5.0) { nice_norm = 5.0; }
        else { nice_norm = 10.0; }
        const step = nice_norm * mag;
        const nice_min = mathFloor(lo / step) * step;
        const nice_max = mathCeil(hi / step) * step;

        let ticks: [16]f64 = [0.0; 16];
        let count: usize = 0;
        let cur = nice_min;
        while (cur <= nice_max + step * 0.5 && count < 16) {
            ticks[count] = cur;
            count += 1;
            cur += step;
        }
        return AxisTicks {
            ticks: ticks,
            len: count,
            min_val: nice_min,
            max_val: nice_max,
            step: step,
        };
    }
}

/// 2D plotting viewport transforming data coordinates `(x, y)` to SVG pixel coordinates.
@[Copy, Clone, PartialEq, Debug]
pub struct PlotViewport {
    pub width: f64;
    pub height: f64;
    pub margin_left: f64;
    pub margin_right: f64;
    pub margin_top: f64;
    pub margin_bottom: f64;
    pub x_min: f64;
    pub x_max: f64;
    pub y_min: f64;
    pub y_max: f64;
    pub log_x: bool;
    pub log_y: bool;

    /// Constructs a `PlotViewport` for the given `PlotSize` and data bounds.
    pub static fn create(
        size: PlotSize,
        x_min: f64,
        x_max: f64,
        y_min: f64,
        y_max: f64,
        scale: AxisScale
    ): PlotViewport {
        const is_log = match (scale) {
            AxisScale.Logarithmic => true,
            AxisScale.Linear => false,
        };
        return PlotViewport {
            width: size.width as f64,
            height: size.height as f64,
            margin_left: 72.0,
            margin_right: 24.0,
            margin_top: 40.0,
            margin_bottom: 52.0,
            x_min: x_min,
            x_max: if (x_max > x_min) { x_max } else { x_min + 1.0 },
            y_min: y_min,
            y_max: if (y_max > y_min) { y_max } else { y_min + 1.0 },
            log_x: is_log,
            log_y: is_log,
        };
    }

    /// Maps a data X coordinate into SVG pixel X coordinate.
    pub fn mapX(x: f64): f64 {
        const plot_w = _.width - _.margin_left - _.margin_right;
        let t: f64 = 0.0;
        if (_.log_x && x > 0.0 && _.x_min > 0.0 && _.x_max > _.x_min) {
            t = (mathLn(x) - mathLn(_.x_min)) / (mathLn(_.x_max) - mathLn(_.x_min));
        } else {
            t = (x - _.x_min) / (_.x_max - _.x_min);
        }
        if (t < 0.0) { t = 0.0; }
        if (t > 1.0) { t = 1.0; }
        return _.margin_left + t * plot_w;
    }

    /// Maps a data Y coordinate into SVG pixel Y coordinate (inverted Y axis).
    pub fn mapY(y: f64): f64 {
        const plot_h = _.height - _.margin_top - _.margin_bottom;
        let t: f64 = 0.0;
        if (_.log_y && y > 0.0 && _.y_min > 0.0 && _.y_max > _.y_min) {
            t = (mathLn(y) - mathLn(_.y_min)) / (mathLn(_.y_max) - mathLn(_.y_min));
        } else {
            t = (y - _.y_min) / (_.y_max - _.y_min);
        }
        if (t < 0.0) { t = 0.0; }
        if (t > 1.0) { t = 1.0; }
        return _.margin_top + (1.0 - t) * plot_h;
    }
}

// ============================================================================
// Pure-CP SVG Canvas Builder
// ============================================================================

/// Lightweight deterministic SVG document builder used by both `PlottersBackend`
/// and fallback vector rendering.
@[Copy, Clone, PartialEq, Debug]
pub struct SvgCanvas {
    pub buf: LargeBuf;
    pub width: u32;
    pub height: u32;
    pub element_count: usize;

    /// Begins a new SVG document with the given dimensions and white background.
    pub static fn begin(size: PlotSize, title: []const u8): SvgCanvas {
        let b = LargeBuf.empty();
        b.pushSlice("<svg width=\"");
        b.pushU64(size.width as u64);
        b.pushSlice("\" height=\"");
        b.pushU64(size.height as u64);
        b.pushSlice("\" viewBox=\"0 0 ");
        b.pushU64(size.width as u64);
        b.pushByte(32);
        b.pushU64(size.height as u64);
        b.pushSlice("\" xmlns=\"http://www.w3.org/2000/svg\"><title>");
        b.pushSlice(title);
        b.pushSlice("</title><rect width=\"100%\" height=\"100%\" fill=\"#FFFFFF\"/>");
        return SvgCanvas {
            buf: b,
            width: size.width,
            height: size.height,
            element_count: 1,
        };
    }

    /// Draws a line segment between `(x1, y1)` and `(x2, y2)`.
    pub fn drawLine(*_, x1: f64, y1: f64, x2: f64, y2: f64, color: RgbColor, stroke_w: f64) {
        _.buf.pushSlice("<line x1=\"");
        _.buf.pushText(formatFixed(x1, 1));
        _.buf.pushSlice("\" y1=\"");
        _.buf.pushText(formatFixed(y1, 1));
        _.buf.pushSlice("\" x2=\"");
        _.buf.pushText(formatFixed(x2, 1));
        _.buf.pushSlice("\" y2=\"");
        _.buf.pushText(formatFixed(y2, 1));
        _.buf.pushSlice("\" stroke=\"");
        _.buf.pushText(color.toHex());
        _.buf.pushSlice("\" stroke-width=\"");
        _.buf.pushText(formatFixed(stroke_w, 1));
        _.buf.pushSlice("\"/>");
        _.element_count += 1;
    }

    /// Draws a filled circle marker at `(cx, cy)` with radius `r`.
    pub fn drawCircle(*_, cx: f64, cy: f64, r: f64, color: RgbColor) {
        _.buf.pushSlice("<circle cx=\"");
        _.buf.pushText(formatFixed(cx, 1));
        _.buf.pushSlice("\" cy=\"");
        _.buf.pushText(formatFixed(cy, 1));
        _.buf.pushSlice("\" r=\"");
        _.buf.pushText(formatFixed(r, 1));
        _.buf.pushSlice("\" fill=\"");
        _.buf.pushText(color.toHex());
        _.buf.pushSlice("\"/>");
        _.element_count += 1;
    }

    /// Draws a text label at `(x, y)`.
    pub fn drawText(*_, x: f64, y: f64, text: []const u8) {
        _.buf.pushSlice("<text x=\"");
        _.buf.pushText(formatFixed(x, 1));
        _.buf.pushSlice("\" y=\"");
        _.buf.pushText(formatFixed(y, 1));
        _.buf.pushSlice("\" font-family=\"sans-serif\" font-size=\"12\">");
        _.buf.pushSlice(text);
        _.buf.pushSlice("</text>");
        _.element_count += 1;
    }

    /// Draws axis frame and gridlines for `vp`.
    pub fn drawAxes(*_, vp: PlotViewport, x_label: []const u8, y_label: []const u8) {
        const left = vp.margin_left;
        const right = vp.width - vp.margin_right;
        const top = vp.margin_top;
        const bottom = vp.height - vp.margin_bottom;
        _.drawLine(left, bottom, right, bottom, RgbColor.rgb(0, 0, 0), 1.0);
        _.drawLine(left, top, left, bottom, RgbColor.rgb(0, 0, 0), 1.0);
        _.drawText((left + right) * 0.5, vp.height - 12.0, x_label);
        _.drawText(10.0, (top + bottom) * 0.5, y_label);
    }

    /// Finalizes the SVG document with `</svg>` and returns the rendered buffer.
    pub fn finish(*_): LargeBuf {
        _.buf.pushSlice("</svg>");
        return _.buf;
    }
}

// ============================================================================
// `plot/mod.rs` — `pub trait Plotter`
// ============================================================================

/// Backend plotting trait implemented by both `Gnuplot` and `PlottersBackend`.
/// Mirrors `criterion::plot::Plotter`.
pub trait Plotter {
    /// Generates the probability density function (PDF) plot for a benchmark.
    fn pdf(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult;
    /// Generates the OLS regression plot (`iters` vs `elapsed time`).
    fn regression(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult;
    /// Generates the per-iteration times scatter plot (for flat sampling).
    fn iterationTimes(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult;
    /// Generates the bootstrap distribution plots for mean, median, slope, std_dev, and MAD.
    fn absDistributions(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult;
    /// Generates the comparison PDF plot overlaying baseline and candidate runs.
    fn pdfComparison(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult;
    /// Generates the comparison regression plot overlaying baseline and candidate runs.
    fn regressionComparison(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult;
    /// Generates the Student's t-test null distribution plot with observed t-statistic.
    fn tTest(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult;
    /// Generates the relative change bootstrap distribution plots (mean & median).
    fn relDistributions(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult;
    /// Generates the group-level line comparison chart.
    fn lineComparison(*_, ctx: ReportContext, summary: SummaryPlotData, fs: *CriterionFs): BoolResult;
    /// Generates the group-level violin summary chart.
    fn violin(*_, ctx: ReportContext, summary: SummaryPlotData, fs: *CriterionFs): BoolResult;
    /// Flushes any pending plotting jobs.
    fn wait(*_);
}
