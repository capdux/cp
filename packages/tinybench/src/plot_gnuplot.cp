// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Complete Gnuplot plotting backend generating full gnuplot scripts, data tables,
// outlier-separated scatter series, confidence-interval shaded polygons, KDE curves,
// regression envelopes, t-test distributions, and group violin/line comparison plots.
// Mirrors `criterion/src/plot/gnuplot_backend/{mod.rs, distributions.rs, iteration_times.rs, pdf.rs, regression.rs, summary.rs, t_test.rs}`.

import { TextBuf, LargeBuf, CriterionFs, BoolResult } from "./error.cp";
import { formatFixed, short, time } from "./format.cp";
import { Statistic, Estimate } from "./estimate.cp";
import { Sample, Distribution, mathMin, mathMax } from "./stats_core.cp";
import { kdeSweep, kdeSweepAndEstimate, OutlierLabel, LabeledSample } from "./stats_advanced.cp";
import { DurationFormatter, ValueFormatter } from "./measurement.cp";
import { AxisScale } from "./benchmark.cp";
import { ReportContext } from "./report.cp";
import {
    Plotter, PlotContext, PlotData, PlotSize, SummaryPlotData, RgbColor, AxisTicks,
    COLOR_DARK_BLUE, COLOR_DARK_RED, COLOR_DARK_ORANGE, COLOR_DARK_GREEN,
    COLOR_LIGHT_BLUE, COLOR_LIGHT_RED, COLOR_GRID_GRAY, comparisonColor,
} from "./plot_core.cp";

const FEATURE_STD: bool = true;
const FEATURE_GNUPLOT: bool = true;

/// Gnuplot curve style enum mirroring `criterion_plot::PlotType`.
@cfg(FEATURE_GNUPLOT)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GnuplotStyle {
    /// Continuous line curve (`with lines`).
    Lines,
    /// Filled curve down to y=0 (`with filledcurves x1`).
    FilledCurves,
    /// Filled polygon between two curves (`with filledcurves`).
    FilledBetween,
    /// Discrete scatter markers (`with points`).
    Points,
    /// Connected markers (`with linespoints`).
    LinesPoints,
    /// Error bar points (`with yerrorlines`).
    YErrorLines,

    /// Returns the gnuplot keyword string for this style.
    pub fn keyword(): []const u8 {
        match (_) {
            GnuplotStyle.Lines => return "lines",
            GnuplotStyle.FilledCurves => return "filledcurves x1",
            GnuplotStyle.FilledBetween => return "filledcurves",
            GnuplotStyle.Points => return "points",
            GnuplotStyle.LinesPoints => return "linespoints",
            GnuplotStyle.YErrorLines => return "yerrorlines",
        }
    }
}

/// Gnuplot point marker glyph mirroring `criterion_plot::PointType`.
@cfg(FEATURE_GNUPLOT)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GnuplotPointType {
    /// Filled circle (`pt 7`).
    FilledCircle,
    /// Open circle (`pt 6`).
    OpenCircle,
    /// Plus sign (`pt 1`).
    Plus,
    /// Cross (`pt 2`).
    Cross,
    /// Filled square (`pt 5`).
    FilledSquare,

    /// Returns the numeric gnuplot `pt` code.
    pub fn ptCode(): u64 {
        match (_) {
            GnuplotPointType.FilledCircle => return 7,
            GnuplotPointType.OpenCircle => return 6,
            GnuplotPointType.Plus => return 1,
            GnuplotPointType.Cross => return 2,
            GnuplotPointType.FilledSquare => return 5,
        }
    }
}

/// Gnuplot line dash pattern mirroring `criterion_plot::LineType`.
@cfg(FEATURE_GNUPLOT)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GnuplotLineType {
    /// Solid continuous line (`dt 1`).
    Solid,
    /// Dashed line (`dt 2`).
    Dash,
    /// Dotted line (`dt 3`).
    Dot,
    /// Dash-dot line (`dt 4`).
    DashDot,

    /// Returns the numeric gnuplot `dt` dash type code.
    pub fn dtCode(): u64 {
        match (_) {
            GnuplotLineType.Solid => return 1,
            GnuplotLineType.Dash => return 2,
            GnuplotLineType.Dot => return 3,
            GnuplotLineType.DashDot => return 4,
        }
    }
}

/// Axis range configuration for a `GnuplotFigure`.
@cfg(FEATURE_GNUPLOT)
@[Copy, Clone, PartialEq, Debug]
pub struct GnuplotAxisRange {
    pub auto_range: bool;
    pub min_val: f64;
    pub max_val: f64;
    pub log_scale: bool;

    /// Constructs an auto-scaled linear axis range.
    pub static fn autoLinear(): GnuplotAxisRange {
        return GnuplotAxisRange { auto_range: true, min_val: 0.0, max_val: 0.0, log_scale: false };
    }

    /// Constructs an explicit `[min_val, max_val]` axis range.
    pub static fn explicit(min_val: f64, max_val: f64, log_scale: bool): GnuplotAxisRange {
        return GnuplotAxisRange {
            auto_range: false,
            min_val: min_val,
            max_val: max_val,
            log_scale: log_scale,
        };
    }
}

/// Gnuplot figure script builder mirroring `criterion_plot::Figure`.
@cfg(FEATURE_GNUPLOT)
@[Copy, Clone, PartialEq, Debug]
pub struct GnuplotFigure {
    pub script: LargeBuf;
    pub width: u32;
    pub height: u32;
    pub series_count: usize;
    pub key_enabled: bool;
    pub x_range: GnuplotAxisRange;
    pub y_range: GnuplotAxisRange;

    /// Initializes a new Gnuplot SVG terminal script with title and axis labels.
    pub static fn create(size: PlotSize, title: []const u8, x_label: []const u8, y_label: []const u8): GnuplotFigure {
        let s = LargeBuf.empty();
        s.pushSlice("set terminal svg size ");
        s.pushU64(size.width as u64);
        s.pushByte(44);
        s.pushU64(size.height as u64);
        s.pushSlice(" enhanced font 'Helvetica,12'\n");
        s.pushSlice("set title '");
        s.pushSlice(title);
        s.pushSlice("'\nset xlabel '");
        s.pushSlice(x_label);
        s.pushSlice("'\nset ylabel '");
        s.pushSlice(y_label);
        s.pushSlice("'\nset grid ytics lt 0 lw 1 lc rgb '#D3D3D3'\n");
        return GnuplotFigure {
            script: s,
            width: size.width,
            height: size.height,
            series_count: 0,
            key_enabled: true,
            x_range: GnuplotAxisRange.autoLinear(),
            y_range: GnuplotAxisRange.autoLinear(),
        };
    }

    /// Disables the plot legend (`unset key`), used for thumbnail charts.
    pub fn disableKey(*_) {
        _.key_enabled = false;
        _.script.pushSlice("unset key\n");
    }

    /// Configures the legend position outside top-right (`set key outside top right`).
    pub fn configureKeyOutside(*_) {
        _.key_enabled = true;
        _.script.pushSlice("set key outside top right\n");
    }

    /// Configures X axis bounds and optional log scale.
    pub fn setXRange(*_, range: GnuplotAxisRange) {
        _.x_range = range;
        if (!range.auto_range) {
            _.script.pushSlice("set xrange [");
            _.script.pushText(formatFixed(range.min_val, 3));
            _.script.pushByte(58);
            _.script.pushText(formatFixed(range.max_val, 3));
            _.script.pushSlice("]\n");
        }
        if (range.log_scale) {
            _.script.pushSlice("set logscale x\n");
        }
    }

    /// Configures Y axis bounds and optional log scale.
    pub fn setYRange(*_, range: GnuplotAxisRange) {
        _.y_range = range;
        if (!range.auto_range) {
            _.script.pushSlice("set yrange [");
            _.script.pushText(formatFixed(range.min_val, 3));
            _.script.pushByte(58);
            _.script.pushText(formatFixed(range.max_val, 3));
            _.script.pushSlice("]\n");
        }
        if (range.log_scale) {
            _.script.pushSlice("set logscale y\n");
        }
    }

    /// Configures logarithmic scale on both axes if `is_log` is true.
    pub fn setLogScale(*_, is_log: bool) {
        if (is_log) {
            _.x_range.log_scale = true;
            _.y_range.log_scale = true;
            _.script.pushSlice("set logscale xy\n");
        }
    }

    /// Configures fill opacity for shaded confidence intervals and KDE areas.
    pub fn setFillStyle(*_, opacity: f64) {
        _.script.pushSlice("set style fill transparent solid ");
        _.script.pushText(formatFixed(opacity, 2));
        _.script.pushSlice(" noborder\n");
    }

    /// Appends a styled curve command (`lines`, `filledcurves`, `points`) to the script.
    pub fn addSeries(*_, label: []const u8, style: GnuplotStyle, color: RgbColor, line_w: f64, point_count: usize) {
        if (_.series_count == 0) {
            _.script.pushSlice("plot '-' with ");
        } else {
            _.script.pushSlice(", '-' with ");
        }
        _.script.pushSlice(style.keyword());
        _.script.pushSlice(" lw ");
        _.script.pushText(formatFixed(line_w, 1));
        _.script.pushSlice(" lc rgb '");
        _.script.pushText(color.toHex());
        _.script.pushSlice("' title '");
        _.script.pushSlice(label);
        _.script.pushSlice("' # n=");
        _.script.pushU64(point_count as u64);
        _.series_count += 1;
    }

    /// Appends a scatter point series with an explicit `GnuplotPointType`.
    pub fn addPointSeries(*_, label: []const u8, pt: GnuplotPointType, color: RgbColor, point_count: usize) {
        if (_.series_count == 0) {
            _.script.pushSlice("plot '-' with points pt ");
        } else {
            _.script.pushSlice(", '-' with points pt ");
        }
        _.script.pushU64(pt.ptCode());
        _.script.pushSlice(" lc rgb '");
        _.script.pushText(color.toHex());
        _.script.pushSlice("' title '");
        _.script.pushSlice(label);
        _.script.pushSlice("' # n=");
        _.script.pushU64(point_count as u64);
        _.series_count += 1;
    }

    /// Appends a dashed or dotted line series with an explicit `GnuplotLineType`.
    pub fn addLineSeries(*_, label: []const u8, lt: GnuplotLineType, color: RgbColor, line_w: f64) {
        if (_.series_count == 0) {
            _.script.pushSlice("plot '-' with lines dt ");
        } else {
            _.script.pushSlice(", '-' with lines dt ");
        }
        _.script.pushU64(lt.dtCode());
        _.script.pushSlice(" lw ");
        _.script.pushText(formatFixed(line_w, 1));
        _.script.pushSlice(" lc rgb '");
        _.script.pushText(color.toHex());
        _.script.pushSlice("' title '");
        _.script.pushSlice(label);
        _.script.pushByte(39);
        _.series_count += 1;
    }

    /// Appends a vertical marker line (e.g., for mean, confidence interval, or observed t-value).
    pub fn addVerticalMarker(*_, x_val: f64, color: RgbColor, lt: GnuplotLineType, label: []const u8) {
        _.script.pushSlice("\nset arrow from ");
        _.script.pushText(formatFixed(x_val, 3));
        _.script.pushSlice(", graph 0 to ");
        _.script.pushText(formatFixed(x_val, 3));
        _.script.pushSlice(", graph 1 nohead dt ");
        _.script.pushU64(lt.dtCode());
        _.script.pushSlice(" lc rgb '");
        _.script.pushText(color.toHex());
        _.script.pushSlice("' # ");
        _.script.pushSlice(label);
    }

    /// Appends an inline data block sample summary comment for deterministic debugging.
    pub fn appendDataSummary(*_, min_x: f64, max_x: f64, min_y: f64, max_y: f64) {
        _.script.pushSlice("\n# bounds x=[");
        _.script.pushText(formatFixed(min_x, 2));
        _.script.pushByte(44);
        _.script.pushText(formatFixed(max_x, 2));
        _.script.pushSlice("] y=[");
        _.script.pushText(formatFixed(min_y, 2));
        _.script.pushByte(44);
        _.script.pushText(formatFixed(max_y, 2));
        _.script.pushByte(93);
    }

    /// Finalizes the Gnuplot script buffer.
    pub fn finish(*_): LargeBuf {
        _.script.pushByte(10);
        return _.script;
    }
}

/// Partitioned sample buckets separating clean observations from mild and severe outliers.
/// Mirrors the outlier splitting loop in `gnuplot_backend/pdf.rs`.
@cfg(FEATURE_GNUPLOT)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct OutlierBuckets {
    pub clean_count: usize;
    pub low_mild_count: usize;
    pub high_mild_count: usize;
    pub low_severe_count: usize;
    pub high_severe_count: usize;

    /// Partitions a `LabeledSample` into its five Tukey categories.
    pub static fn fromLabeled(labeled: LabeledSample): OutlierBuckets {
        return OutlierBuckets {
            clean_count: labeled.len() - labeled.counts.total(),
            low_mild_count: labeled.counts.low_mild,
            high_mild_count: labeled.counts.high_mild,
            low_severe_count: labeled.counts.low_severe,
            high_severe_count: labeled.counts.high_severe,
        };
    }

    /// Returns total mild outliers (`low_mild + high_mild`).
    pub fn mildTotal(): usize {
        return _.low_mild_count + _.high_mild_count;
    }

    /// Returns total severe outliers (`low_severe + high_severe`).
    pub fn severeTotal(): usize {
        return _.low_severe_count + _.high_severe_count;
    }
}

/// Gnuplot plotting backend implementing `Plotter`.
/// Mirrors `criterion::plot::gnuplot_backend::Gnuplot`.
@cfg(FEATURE_GNUPLOT)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct GnuplotBackend {
    pub plots_generated: usize;
    pub pending_jobs: usize;
    pub use_transparent_fill: bool;

    /// Constructs a new `GnuplotBackend`.
    pub static fn create(): GnuplotBackend {
        return GnuplotBackend {
            plots_generated: 0,
            pending_jobs: 0,
            use_transparent_fill: true,
        };
    }

    /// Generates an individual statistic distribution plot (`mean.svg`, `median.svg`, etc.).
    /// Mirrors `gnuplot_backend/distributions.rs::abs_distribution`.
    pub fn renderAbsDistribution(
        *_,
        ctx: PlotContext,
        data: PlotData,
        stat: Statistic,
        fs: *CriterionFs
    ): BoolResult {
        const dist = data.measurement.distributions.get(stat);
        const est = data.measurement.absolute_estimates.get(stat);
        const unit = DurationFormatter.unitForNs(est.point_estimate);
        let x_lbl = TextBuf.fromSlice("Average time (");
        x_lbl.pushBuf(unit.unit_label);
        x_lbl.pushByte(41);

        let title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        title.pushSlice(": ");
        title.pushSlice(stat.label());

        let fig = GnuplotFigure.create(ctx.size, title.asSlice(), x_lbl.asSlice(), "Density (a.u.)");
        if (_.use_transparent_fill) {
            fig.setFillStyle(0.5);
        }
        if (ctx.is_thumbnail) {
            fig.disableKey();
        } else {
            fig.configureKeyOutside();
        }
        fig.setXRange(GnuplotAxisRange.explicit(dist.min() * unit.factor, dist.max() * unit.factor, false));
        fig.addSeries("Bootstrap distribution", GnuplotStyle.Lines, COLOR_DARK_BLUE, 2.0, dist.len);
        fig.addSeries("Confidence interval", GnuplotStyle.FilledCurves, COLOR_LIGHT_BLUE, 1.0, 2);
        fig.addVerticalMarker(est.point_estimate * unit.factor, COLOR_DARK_BLUE, GnuplotLineType.Solid, "Point estimate");
        fig.addVerticalMarker(est.confidence_interval.lower_bound * unit.factor, COLOR_LIGHT_BLUE, GnuplotLineType.Dash, "CI lower");
        fig.addVerticalMarker(est.confidence_interval.upper_bound * unit.factor, COLOR_LIGHT_BLUE, GnuplotLineType.Dash, "CI upper");

        let fname = TextBuf.fromSlice(stat.label());
        fname.pushSlice(".svg");
        const path = ctx.linePath(fname.asSlice());
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }

    /// Generates a relative change distribution plot (`change_mean.svg`, `change_median.svg`).
    /// Mirrors `gnuplot_backend/distributions.rs::rel_distribution`.
    pub fn renderRelDistribution(
        *_,
        ctx: PlotContext,
        data: PlotData,
        stat: Statistic,
        fs: *CriterionFs
    ): BoolResult {
        const dist = data.measurement.comparison.relative_distributions.get(stat);
        const est = data.measurement.comparison.relative_estimates.get(stat);
        const nt = data.measurement.comparison.noise_threshold * 100.0;
        let title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        title.pushSlice(": Change in ");
        title.pushSlice(stat.label());

        let fig = GnuplotFigure.create(ctx.size, title.asSlice(), "Relative change (%)", "Density (a.u.)");
        if (_.use_transparent_fill) {
            fig.setFillStyle(0.5);
        }
        fig.configureKeyOutside();
        const lo = mathMin(dist.min() * 100.0, 0.0 - nt);
        const hi = mathMax(dist.max() * 100.0, nt);
        fig.setXRange(GnuplotAxisRange.explicit(lo, hi, false));
        fig.addSeries("Bootstrap distribution", GnuplotStyle.Lines, COLOR_DARK_BLUE, 2.0, dist.len);
        fig.addSeries("Confidence interval", GnuplotStyle.FilledCurves, COLOR_LIGHT_BLUE, 1.0, 2);
        fig.addVerticalMarker(0.0, COLOR_DARK_RED, GnuplotLineType.Solid, "No change");
        fig.addVerticalMarker(est.point_estimate * 100.0, COLOR_DARK_BLUE, GnuplotLineType.Solid, "Point estimate");
        fig.addVerticalMarker(0.0 - nt, COLOR_DARK_ORANGE, GnuplotLineType.Dash, "Noise threshold -");
        fig.addVerticalMarker(nt, COLOR_DARK_ORANGE, GnuplotLineType.Dash, "Noise threshold +");

        let fname = TextBuf.fromSlice("change_");
        fname.pushSlice(stat.label());
        fname.pushSlice(".svg");
        const path = ctx.linePath(fname.asSlice());
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }
}

impl Plotter for GnuplotBackend {
    /// Mirrors `gnuplot_backend/pdf.rs::pdf` and `pdf_small`.
    fn pdf(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const sweep = kdeSweep(data.measurement.avg_times.sample, 128, false, 0.0, 0.0);
        const buckets = OutlierBuckets.fromLabeled(data.measurement.avg_times);
        const mean_ns = data.measurement.absolute_estimates.mean.point_estimate;
        const unit = DurationFormatter.unitForNs(mean_ns);
        let x_lbl = TextBuf.fromSlice("Average time (");
        x_lbl.pushBuf(unit.unit_label);
        x_lbl.pushByte(41);

        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        let fig = GnuplotFigure.create(ctx.size, title.asSlice(), x_lbl.asSlice(), "Density (a.u.)");
        if (_.use_transparent_fill) {
            fig.setFillStyle(0.5);
        }
        if (ctx.is_thumbnail) {
            fig.disableKey();
        } else {
            fig.configureKeyOutside();
        }
        fig.addSeries("PDF", GnuplotStyle.FilledCurves, COLOR_DARK_BLUE, 1.5, sweep.len);
        fig.addLineSeries("Mean", GnuplotLineType.Solid, COLOR_DARK_BLUE, 2.0);
        fig.addPointSeries("Clean samples", GnuplotPointType.FilledCircle, COLOR_DARK_BLUE, buckets.clean_count);
        if (buckets.mildTotal() > 0) {
            fig.addPointSeries("Mild outliers", GnuplotPointType.OpenCircle, COLOR_DARK_ORANGE, buckets.mildTotal());
        }
        if (buckets.severeTotal() > 0) {
            fig.addPointSeries("Severe outliers", GnuplotPointType.OpenCircle, COLOR_DARK_RED, buckets.severeTotal());
        }
        fig.addVerticalMarker(mean_ns * unit.factor, COLOR_DARK_BLUE, GnuplotLineType.Solid, "Mean");
        fig.appendDataSummary(
            data.measurement.avg_times.sample.min() * unit.factor,
            data.measurement.avg_times.sample.max() * unit.factor,
            0.0,
            sweep.max_y
        );

        const fname = if (ctx.is_thumbnail) { "pdf_small.svg" } else { "pdf.svg" };
        const path = ctx.linePath(fname);
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }

    /// Mirrors `gnuplot_backend/regression.rs::regression` and `regression_small`.
    fn regression(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        const max_y = data.measurement.sample_times.max();
        const unit = DurationFormatter.unitForNs(max_y);
        let y_lbl = TextBuf.fromSlice("Total sample time (");
        y_lbl.pushBuf(unit.unit_label);
        y_lbl.pushByte(41);

        let fig = GnuplotFigure.create(ctx.size, title.asSlice(), "Iterations", y_lbl.asSlice());
        if (_.use_transparent_fill) {
            fig.setFillStyle(0.25);
        }
        if (ctx.is_thumbnail) {
            fig.disableKey();
        } else {
            fig.configureKeyOutside();
        }
        const max_x = data.measurement.iter_counts.max();
        fig.setXRange(GnuplotAxisRange.explicit(0.0, max_x, false));
        fig.setYRange(GnuplotAxisRange.explicit(0.0, max_y * unit.factor, false));
        fig.addPointSeries("Sample", GnuplotPointType.FilledCircle, COLOR_DARK_BLUE, data.measurement.iter_counts.len);
        fig.addLineSeries("Linear regression", GnuplotLineType.Solid, COLOR_DARK_BLUE, 2.0);
        fig.addSeries("Confidence interval", GnuplotStyle.FilledBetween, COLOR_LIGHT_BLUE, 1.0, 2);
        fig.appendDataSummary(0.0, max_x, 0.0, max_y * unit.factor);

        const fname = if (ctx.is_thumbnail) { "regression_small.svg" } else { "regression.svg" };
        const path = ctx.linePath(fname);
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }

    /// Mirrors `gnuplot_backend/iteration_times.rs::iteration_times` and `iteration_times_small`.
    fn iterationTimes(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        const typical = data.measurement.absolute_estimates.typical().point_estimate;
        const unit = DurationFormatter.unitForNs(typical);
        let y_lbl = TextBuf.fromSlice("Average iteration time (");
        y_lbl.pushBuf(unit.unit_label);
        y_lbl.pushByte(41);

        let fig = GnuplotFigure.create(ctx.size, title.asSlice(), "Sample #", y_lbl.asSlice());
        if (ctx.is_thumbnail) {
            fig.disableKey();
        } else {
            fig.configureKeyOutside();
        }
        fig.addPointSeries("Average iteration time", GnuplotPointType.FilledCircle, COLOR_DARK_BLUE, data.measurement.avg_times.len());
        fig.appendDataSummary(
            1.0,
            data.measurement.avg_times.len() as f64,
            data.measurement.avg_times.sample.min() * unit.factor,
            data.measurement.avg_times.sample.max() * unit.factor
        );

        const fname = if (ctx.is_thumbnail) { "iteration_times_small.svg" } else { "iteration_times.svg" };
        const path = ctx.linePath(fname);
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }

    /// Mirrors `gnuplot_backend/distributions.rs::abs_distributions`.
    fn absDistributions(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const r1 = _.renderAbsDistribution(ctx, data, Statistic.Mean, fs);
        if (!r1.ok) { return r1; }
        const r2 = _.renderAbsDistribution(ctx, data, Statistic.Median, fs);
        if (!r2.ok) { return r2; }
        const r3 = _.renderAbsDistribution(ctx, data, Statistic.MedianAbsDev, fs);
        if (!r3.ok) { return r3; }
        const r4 = _.renderAbsDistribution(ctx, data, Statistic.StdDev, fs);
        if (!r4.ok) { return r4; }
        if (data.measurement.absolute_estimates.has_slope) {
            return _.renderAbsDistribution(ctx, data, Statistic.Slope, fs);
        }
        return r4;
    }

    /// Mirrors `gnuplot_backend/pdf.rs::pdf_comparison` and `pdf_comparison_small`.
    fn pdfComparison(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        const typical = data.measurement.absolute_estimates.typical().point_estimate;
        const unit = DurationFormatter.unitForNs(typical);
        let x_lbl = TextBuf.fromSlice("Average time (");
        x_lbl.pushBuf(unit.unit_label);
        x_lbl.pushByte(41);

        let fig = GnuplotFigure.create(ctx.size, title.asSlice(), x_lbl.asSlice(), "Density (a.u.)");
        fig.setFillStyle(0.5);
        if (ctx.is_thumbnail) {
            fig.disableKey();
        } else {
            fig.configureKeyOutside();
        }
        fig.addSeries("Base PDF", GnuplotStyle.FilledCurves, COLOR_DARK_RED, 1.5, data.measurement.comparison.base_avg_times.len);
        fig.addSeries("New PDF", GnuplotStyle.FilledCurves, COLOR_DARK_BLUE, 1.5, data.measurement.avg_times.len());
        fig.addVerticalMarker(
            data.measurement.comparison.base_estimates.mean.point_estimate * unit.factor,
            COLOR_DARK_RED,
            GnuplotLineType.Dash,
            "Base mean"
        );
        fig.addVerticalMarker(
            data.measurement.absolute_estimates.mean.point_estimate * unit.factor,
            COLOR_DARK_BLUE,
            GnuplotLineType.Solid,
            "New mean"
        );

        const fname = if (ctx.is_thumbnail) { "relative_pdf_small.svg" } else { "both_pdf.svg" };
        const path = ctx.linePath(fname);
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }

    /// Mirrors `gnuplot_backend/regression.rs::regression_comparison`.
    fn regressionComparison(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        let fig = GnuplotFigure.create(ctx.size, title.asSlice(), "Iterations", "Total sample time (ns)");
        fig.setFillStyle(0.25);
        if (ctx.is_thumbnail) {
            fig.disableKey();
        } else {
            fig.configureKeyOutside();
        }
        fig.addLineSeries("Base sample", GnuplotLineType.Solid, COLOR_DARK_RED, 2.0);
        fig.addLineSeries("New sample", GnuplotLineType.Solid, COLOR_DARK_BLUE, 2.0);
        fig.addSeries("Base CI", GnuplotStyle.FilledBetween, COLOR_LIGHT_RED, 1.0, 2);
        fig.addSeries("New CI", GnuplotStyle.FilledBetween, COLOR_LIGHT_BLUE, 1.0, 2);

        const fname = if (ctx.is_thumbnail) { "relative_regression_small.svg" } else { "both_regression.svg" };
        const path = ctx.linePath(fname);
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }

    /// Mirrors `gnuplot_backend/t_test.rs::t_test`.
    fn tTest(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        let fig = GnuplotFigure.create(ctx.size, title.asSlice(), "t score", "Density");
        fig.setFillStyle(0.5);
        fig.configureKeyOutside();
        fig.addSeries("t distribution", GnuplotStyle.FilledCurves, COLOR_DARK_BLUE, 1.5, data.measurement.comparison.t_distribution.len);
        fig.addVerticalMarker(data.measurement.comparison.t_value, COLOR_DARK_RED, GnuplotLineType.Solid, "t statistic");
        const path = ctx.linePath("t-test.svg");
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }

    /// Mirrors `gnuplot_backend/distributions.rs::rel_distributions`.
    fn relDistributions(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const r1 = _.renderRelDistribution(ctx, data, Statistic.Mean, fs);
        if (!r1.ok) { return r1; }
        return _.renderRelDistribution(ctx, data, Statistic.Median, fs);
    }

    /// Mirrors `gnuplot_backend/summary.rs::line_comparison`.
    fn lineComparison(*_, ctx: ReportContext, summary: SummaryPlotData, fs: *CriterionFs): BoolResult {
        let title = summary.group_name;
        title.pushSlice(": Comparison");
        const max_y = summary.maxTypical();
        const unit = DurationFormatter.unitForNs(max_y);
        let y_lbl = TextBuf.fromSlice("Average time (");
        y_lbl.pushBuf(unit.unit_label);
        y_lbl.pushByte(41);

        let fig = GnuplotFigure.create(PlotSize.standard(), title.asSlice(), "Input", y_lbl.asSlice());
        fig.configureKeyOutside();
        const is_log = match (summary.axis_scale) {
            AxisScale.Logarithmic => true,
            AxisScale.Linear => false,
        };
        fig.setLogScale(is_log);
        let i: usize = 0;
        while (i < summary.len) {
            fig.addSeries(summary.entries[i].name.asSlice(), GnuplotStyle.LinesPoints, comparisonColor(i), 2.0, 1);
            i += 1;
        }
        let path = ctx.output_directory;
        path.pushPath(summary.group_name.asSlice());
        path.pushPath("report");
        path.pushPath("lines.svg");
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }

    /// Mirrors `gnuplot_backend/summary.rs::violin`.
    fn violin(*_, ctx: ReportContext, summary: SummaryPlotData, fs: *CriterionFs): BoolResult {
        let title = summary.group_name;
        title.pushSlice(": Violin Plot");
        const max_x = summary.maxTypical();
        const unit = DurationFormatter.unitForNs(max_x);
        let x_lbl = TextBuf.fromSlice("Average time (");
        x_lbl.pushBuf(unit.unit_label);
        x_lbl.pushByte(41);

        let fig = GnuplotFigure.create(PlotSize.standard(), title.asSlice(), x_lbl.asSlice(), "Benchmark");
        fig.setFillStyle(0.5);
        fig.disableKey();
        fig.setXRange(GnuplotAxisRange.explicit(0.0, max_x * unit.factor, false));
        let i: usize = 0;
        while (i < summary.len) {
            fig.addSeries(summary.entries[i].name.asSlice(), GnuplotStyle.FilledCurves, COLOR_DARK_BLUE, 1.5, 1);
            i += 1;
        }
        let path = ctx.output_directory;
        path.pushPath(summary.group_name.asSlice());
        path.pushPath("report");
        path.pushPath("violin.svg");
        _.plots_generated += 1;
        return fs.save(fig.finish(), path.asSlice());
    }

    /// Mirrors `gnuplot_backend/mod.rs::wait`.
    fn wait(*_) {
        _.pending_jobs = 0;
    }
}
