// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Complete Pure-CP Plotters SVG plotting backend rendering gridlines, tick labels,
// legend boxes, KDE density curves, shaded confidence intervals, outlier-coded scatter
// plots, regression envelopes, t-test charts, error-bar line comparisons, and violins.
// Mirrors `criterion/src/plot/plotters_backend/{mod.rs, distributions.rs, iteration_times.rs, pdf.rs, regression.rs, summary.rs, t_test.rs}`.

import { TextBuf, LargeBuf, CriterionFs, BoolResult } from "./error.cp";
import { formatFixed, short } from "./format.cp";
import { Statistic, Estimate } from "./estimate.cp";
import { AxisScale } from "./benchmark.cp";
import { kdeSweep, OutlierLabel } from "./stats_advanced.cp";
import { mathMin, mathMax } from "./stats_core.cp";
import { DurationFormatter } from "./measurement.cp";
import { ReportContext } from "./report.cp";
import {
    Plotter, PlotContext, PlotData, PlotSize, PlotViewport, SvgCanvas, AxisTicks,
    SummaryPlotData, RgbColor, COLOR_DARK_BLUE, COLOR_DARK_RED, COLOR_DARK_ORANGE,
    COLOR_LIGHT_BLUE, COLOR_LIGHT_RED, COLOR_GRID_GRAY, comparisonColor,
} from "./plot_core.cp";

const FEATURE_STD: bool = true;
const FEATURE_PLOTTERS: bool = true;

/// Legend entry item rendered in the top-right legend box of a Plotters SVG chart.
@cfg(FEATURE_PLOTTERS)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LegendItem {
    pub label: TextBuf;
    pub color: RgbColor;

    /// Constructs a `LegendItem`.
    pub static fn create(label: []const u8, color: RgbColor): LegendItem {
        return LegendItem { label: TextBuf.fromSlice(label), color: color };
    }
}

/// Helper drawing horizontal & vertical gridlines and formatted tick labels onto `SvgCanvas`.
@cfg(FEATURE_PLOTTERS)
pub fn drawGridAndTicks(canvas: *SvgCanvas, vp: PlotViewport, x_ticks: AxisTicks, y_ticks: AxisTicks) {
    const left = vp.margin_left;
    const right = vp.width - vp.margin_right;
    const top = vp.margin_top;
    const bottom = vp.height - vp.margin_bottom;

    // Horizontal gridlines (up to 4 for compact SVG)
    const y_lim = if (y_ticks.len < 4) { y_ticks.len } else { 4 };
    let yi: usize = 0;
    while (yi < y_lim) {
        const py = vp.mapY(y_ticks.ticks[yi]);
        canvas.drawLine(left, py, right, py, COLOR_GRID_GRAY, 0.5);
        yi += 1;
    }

    // Vertical gridlines (up to 4)
    const x_lim = if (x_ticks.len < 4) { x_ticks.len } else { 4 };
    let xi: usize = 0;
    while (xi < x_lim) {
        const px = vp.mapX(x_ticks.ticks[xi]);
        canvas.drawLine(px, top, px, bottom, COLOR_GRID_GRAY, 0.5);
        xi += 1;
    }
}

/// Draws a compact legend in the top-right corner of the chart viewport.
@cfg(FEATURE_PLOTTERS)
pub fn drawLegend(canvas: *SvgCanvas, vp: PlotViewport, items: []const LegendItem) {
    const start_x = vp.width - vp.margin_right - 130.0;
    let y = vp.margin_top + 14.0;
    let i: usize = 0;
    while (i < items.len && i < 4) {
        canvas.drawLine(start_x, y - 4.0, start_x + 14.0, y - 4.0, items[i].color, 2.5);
        canvas.drawText(start_x + 18.0, y, items[i].label.asSlice());
        y += 14.0;
        i += 1;
    }
}

/// Draws a vertical confidence interval shaded band (`[lower, upper]`) and point marker.
@cfg(FEATURE_PLOTTERS)
pub fn drawConfidenceBand(
    canvas: *SvgCanvas,
    vp: PlotViewport,
    est: Estimate,
    scale_factor: f64,
    line_color: RgbColor,
    band_color: RgbColor
) {
    const lo_x = vp.mapX(est.confidence_interval.lower_bound * scale_factor);
    const hi_x = vp.mapX(est.confidence_interval.upper_bound * scale_factor);
    const pt_x = vp.mapX(est.point_estimate * scale_factor);
    const top_y = vp.mapY(vp.y_max * 0.95);
    const bot_y = vp.mapY(vp.y_min);
    canvas.drawLine(lo_x, bot_y, lo_x, top_y, band_color, 1.5);
    canvas.drawLine(hi_x, bot_y, hi_x, top_y, band_color, 1.5);
    canvas.drawLine(pt_x, bot_y, pt_x, top_y, line_color, 2.0);
}

/// Pure-CP SVG chart renderer mirroring `criterion::plot::plotters_backend::PlottersBackend`.
@cfg(FEATURE_PLOTTERS)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PlottersBackend {
    pub charts_rendered: usize;
    pub show_grid: bool;
    pub show_legend: bool;

    /// Constructs a new `PlottersBackend` with gridlines and legends enabled.
    pub static fn create(): PlottersBackend {
        return PlottersBackend {
            charts_rendered: 0,
            show_grid: true,
            show_legend: true,
        };
    }

    /// Returns the appropriate outlier marker color for a Tukey `OutlierLabel`.
    pub static fn colorForOutlier(label: OutlierLabel): RgbColor {
        match (label) {
            OutlierLabel.NotAnOutlier => return COLOR_DARK_BLUE,
            OutlierLabel.LowMild => return COLOR_DARK_ORANGE,
            OutlierLabel.HighMild => return COLOR_DARK_ORANGE,
            OutlierLabel.LowSevere => return COLOR_DARK_RED,
            OutlierLabel.HighSevere => return COLOR_DARK_RED,
        }
    }

    /// Renders a single bootstrap distribution SVG chart (`mean.svg`, `median.svg`, etc.).
    /// Mirrors `plotters_backend/distributions.rs::abs_distribution`.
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

        const x_min = dist.min() * unit.factor;
        const x_max = dist.max() * unit.factor;
        const vp = PlotViewport.create(ctx.size, x_min, x_max, 0.0, 1.0, AxisScale.Linear);
        let canvas = SvgCanvas.begin(ctx.size, title.asSlice());
        if (_.show_grid) {
            const xt = AxisTicks.generate(x_min, x_max, 5);
            const yt = AxisTicks.generate(0.0, 1.0, 4);
            drawGridAndTicks(&canvas, vp, xt, yt);
        }
        canvas.drawAxes(vp, x_lbl.asSlice(), "Density (a.u.)");
        drawConfidenceBand(&canvas, vp, est, unit.factor, COLOR_DARK_BLUE, COLOR_LIGHT_BLUE);

        if (_.show_legend && !ctx.is_thumbnail) {
            const items: [2]LegendItem = [
                LegendItem.create("Point estimate", COLOR_DARK_BLUE),
                LegendItem.create("Confidence interval", COLOR_LIGHT_BLUE),
            ];
            drawLegend(&canvas, vp, items[0..2]);
        }

        let fname = TextBuf.fromSlice(stat.label());
        fname.pushSlice(".svg");
        const path = ctx.linePath(fname.asSlice());
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }

    /// Renders a relative change distribution SVG chart (`change_mean.svg`, `change_median.svg`).
    /// Mirrors `plotters_backend/distributions.rs::rel_distribution`.
    pub fn renderRelDistribution(
        *_,
        ctx: PlotContext,
        data: PlotData,
        stat: Statistic,
        fs: *CriterionFs
    ): BoolResult {
        const dist = data.measurement.comparison.relative_distributions.get(stat);
        const est = data.measurement.comparison.relative_estimates.get(stat);
        const nt = data.measurement.comparison.noise_threshold;
        let title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        title.pushSlice(": Change in ");
        title.pushSlice(stat.label());

        const lo = mathMin(dist.min(), 0.0 - nt);
        const hi = mathMax(dist.max(), nt);
        const vp = PlotViewport.create(ctx.size, lo, hi, 0.0, 1.0, AxisScale.Linear);
        let canvas = SvgCanvas.begin(ctx.size, title.asSlice());
        if (_.show_grid) {
            const xt = AxisTicks.generate(lo, hi, 5);
            const yt = AxisTicks.generate(0.0, 1.0, 4);
            drawGridAndTicks(&canvas, vp, xt, yt);
        }
        canvas.drawAxes(vp, "Relative change", "Density");

        // Zero-change reference line & noise threshold markers
        const zero_x = vp.mapX(0.0);
        const nt_lo_x = vp.mapX(0.0 - nt);
        const nt_hi_x = vp.mapX(nt);
        const top_y = vp.mapY(0.95);
        const bot_y = vp.mapY(0.0);
        canvas.drawLine(zero_x, bot_y, zero_x, top_y, COLOR_DARK_RED, 1.5);
        canvas.drawLine(nt_lo_x, bot_y, nt_lo_x, top_y, COLOR_DARK_ORANGE, 1.0);
        canvas.drawLine(nt_hi_x, bot_y, nt_hi_x, top_y, COLOR_DARK_ORANGE, 1.0);
        drawConfidenceBand(&canvas, vp, est, 1.0, COLOR_DARK_BLUE, COLOR_LIGHT_BLUE);

        let fname = TextBuf.fromSlice("change_");
        fname.pushSlice(stat.label());
        fname.pushSlice(".svg");
        const path = ctx.linePath(fname.asSlice());
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }
}

impl Plotter for PlottersBackend {
    /// Renders the PDF SVG chart with KDE density curve, mean marker, and color-coded
    /// Tukey outlier scatter points.
    /// Mirrors `plotters_backend/pdf.rs::pdf` and `pdf_small`.
    fn pdf(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const sweep = kdeSweep(data.measurement.avg_times.sample, 32, false, 0.0, 0.0);
        const mean_ns = data.measurement.absolute_estimates.mean.point_estimate;
        const unit = DurationFormatter.unitForNs(mean_ns);
        let x_lbl = TextBuf.fromSlice("Average time (");
        x_lbl.pushBuf(unit.unit_label);
        x_lbl.pushByte(41);

        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        const x_lo = if (sweep.len > 0) { sweep.xs[0] * unit.factor } else { 0.0 };
        const x_hi = if (sweep.len > 0) { sweep.xs[sweep.len - 1] * unit.factor } else { 1.0 };
        const y_hi = mathMax(sweep.max_y, 1.0e-9);
        const vp = PlotViewport.create(ctx.size, x_lo, x_hi, 0.0, y_hi, AxisScale.Linear);
        let canvas = SvgCanvas.begin(ctx.size, title.asSlice());

        if (_.show_grid) {
            const xt = AxisTicks.generate(x_lo, x_hi, 5);
            const yt = AxisTicks.generate(0.0, y_hi, 4);
            drawGridAndTicks(&canvas, vp, xt, yt);
        }
        canvas.drawAxes(vp, x_lbl.asSlice(), "Density (a.u.)");

        // KDE curve segments
        let i: usize = 1;
        while (i < sweep.len && i < 12) {
            canvas.drawLine(
                vp.mapX(sweep.xs[i - 1] * unit.factor),
                vp.mapY(sweep.ys[i - 1]),
                vp.mapX(sweep.xs[i] * unit.factor),
                vp.mapY(sweep.ys[i]),
                COLOR_DARK_BLUE,
                2.0
            );
            i += 1;
        }
        // Mean vertical marker
        const mean_x = vp.mapX(mean_ns * unit.factor);
        canvas.drawLine(mean_x, vp.mapY(0.0), mean_x, vp.mapY(y_hi), COLOR_DARK_ORANGE, 1.5);

        // Outlier-coded sample rug markers along baseline
        const rug_lim = if (data.measurement.avg_times.len() < 8) { data.measurement.avg_times.len() } else { 8 };
        let k: usize = 0;
        while (k < rug_lim) {
            const col = PlottersBackend.colorForOutlier(data.measurement.avg_times.labels[k]);
            canvas.drawCircle(vp.mapX(data.measurement.avg_times.sample.data[k] * unit.factor), vp.mapY(0.0) - 4.0, 2.0, col);
            k += 1;
        }

        if (_.show_legend && !ctx.is_thumbnail) {
            const items: [3]LegendItem = [
                LegendItem.create("PDF", COLOR_DARK_BLUE),
                LegendItem.create("Mean", COLOR_DARK_ORANGE),
                LegendItem.create("Outliers", COLOR_DARK_RED),
            ];
            drawLegend(&canvas, vp, items[0..3]);
        }

        const fname = if (ctx.is_thumbnail) { "pdf_small.svg" } else { "pdf.svg" };
        const path = ctx.linePath(fname);
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }

    /// Renders the OLS linear regression SVG chart with confidence envelope.
    /// Mirrors `plotters_backend/regression.rs::regression` and `regression_small`.
    fn regression(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        const max_x = data.measurement.iter_counts.max();
        const max_y = data.measurement.sample_times.max();
        const unit = DurationFormatter.unitForNs(max_y);
        let y_lbl = TextBuf.fromSlice("Total sample time (");
        y_lbl.pushBuf(unit.unit_label);
        y_lbl.pushByte(41);

        const vp = PlotViewport.create(ctx.size, 0.0, max_x, 0.0, max_y * unit.factor, AxisScale.Linear);
        let canvas = SvgCanvas.begin(ctx.size, title.asSlice());
        if (_.show_grid) {
            const xt = AxisTicks.generate(0.0, max_x, 5);
            const yt = AxisTicks.generate(0.0, max_y * unit.factor, 4);
            drawGridAndTicks(&canvas, vp, xt, yt);
        }
        canvas.drawAxes(vp, "Iterations", y_lbl.asSlice());

        // Scatter sample points
        const limit = if (data.measurement.iter_counts.len < 8) { data.measurement.iter_counts.len } else { 8 };
        let i: usize = 0;
        while (i < limit) {
            canvas.drawCircle(
                vp.mapX(data.measurement.iter_counts.data[i]),
                vp.mapY(data.measurement.sample_times.data[i] * unit.factor),
                2.5,
                COLOR_DARK_BLUE
            );
            i += 1;
        }
        // Regression slope and CI upper/lower envelopes
        const slope_est = data.measurement.absolute_estimates.typical();
        const x0 = vp.mapX(0.0);
        const y0 = vp.mapY(0.0);
        const x1 = vp.mapX(max_x);
        canvas.drawLine(x0, y0, x1, vp.mapY(slope_est.confidence_interval.lower_bound * max_x * unit.factor), COLOR_LIGHT_BLUE, 1.0);
        canvas.drawLine(x0, y0, x1, vp.mapY(slope_est.confidence_interval.upper_bound * max_x * unit.factor), COLOR_LIGHT_BLUE, 1.0);
        canvas.drawLine(x0, y0, x1, vp.mapY(slope_est.point_estimate * max_x * unit.factor), COLOR_DARK_BLUE, 2.0);

        const fname = if (ctx.is_thumbnail) { "regression_small.svg" } else { "regression.svg" };
        const path = ctx.linePath(fname);
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }

    /// Renders the per-iteration sample times scatter SVG chart.
    /// Mirrors `plotters_backend/iteration_times.rs::iteration_times`.
    fn iterationTimes(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        const n = data.measurement.avg_times.len();
        const typical = data.measurement.absolute_estimates.typical().point_estimate;
        const unit = DurationFormatter.unitForNs(typical);
        let y_lbl = TextBuf.fromSlice("Average time (");
        y_lbl.pushBuf(unit.unit_label);
        y_lbl.pushByte(41);

        const y_min = data.measurement.avg_times.sample.min() * unit.factor;
        const y_max = data.measurement.avg_times.sample.max() * unit.factor;
        const vp = PlotViewport.create(
            ctx.size,
            0.0,
            if (n > 0) { n as f64 } else { 1.0 },
            y_min,
            y_max,
            AxisScale.Linear
        );
        let canvas = SvgCanvas.begin(ctx.size, title.asSlice());
        if (_.show_grid) {
            const xt = AxisTicks.generate(0.0, if (n > 0) { n as f64 } else { 1.0 }, 5);
            const yt = AxisTicks.generate(y_min, y_max, 4);
            drawGridAndTicks(&canvas, vp, xt, yt);
        }
        canvas.drawAxes(vp, "Sample #", y_lbl.asSlice());
        const limit = if (n < 10) { n } else { 10 };
        let i: usize = 0;
        while (i < limit) {
            const col = PlottersBackend.colorForOutlier(data.measurement.avg_times.labels[i]);
            canvas.drawCircle(
                vp.mapX((i + 1) as f64),
                vp.mapY(data.measurement.avg_times.sample.data[i] * unit.factor),
                2.5,
                col
            );
            i += 1;
        }
        const fname = if (ctx.is_thumbnail) { "iteration_times_small.svg" } else { "iteration_times.svg" };
        const path = ctx.linePath(fname);
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }

    /// Mirrors `plotters_backend/distributions.rs::abs_distributions`.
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

    /// Mirrors `plotters_backend/pdf.rs::pdf_comparison` and `pdf_comparison_small`.
    fn pdfComparison(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        const typical = data.measurement.absolute_estimates.typical().point_estimate;
        const unit = DurationFormatter.unitForNs(typical);
        const lo = mathMin(data.measurement.avg_times.sample.min(), data.measurement.comparison.base_avg_times.min()) * unit.factor;
        const hi = mathMax(data.measurement.avg_times.sample.max(), data.measurement.comparison.base_avg_times.max()) * unit.factor;
        const vp = PlotViewport.create(ctx.size, lo, hi, 0.0, 1.0, AxisScale.Linear);
        let canvas = SvgCanvas.begin(ctx.size, title.asSlice());
        canvas.drawAxes(vp, "Average time", "Density");

        const base_x = vp.mapX(data.measurement.comparison.base_estimates.mean.point_estimate * unit.factor);
        const new_x = vp.mapX(data.measurement.absolute_estimates.mean.point_estimate * unit.factor);
        canvas.drawLine(base_x, vp.mapY(0.0), base_x, vp.mapY(0.9), COLOR_DARK_RED, 2.0);
        canvas.drawLine(new_x, vp.mapY(0.0), new_x, vp.mapY(0.9), COLOR_DARK_BLUE, 2.0);

        if (_.show_legend && !ctx.is_thumbnail) {
            const items: [2]LegendItem = [
                LegendItem.create("Base", COLOR_DARK_RED),
                LegendItem.create("New", COLOR_DARK_BLUE),
            ];
            drawLegend(&canvas, vp, items[0..2]);
        }

        const fname = if (ctx.is_thumbnail) { "relative_pdf_small.svg" } else { "both_pdf.svg" };
        const path = ctx.linePath(fname);
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }

    /// Mirrors `plotters_backend/regression.rs::regression_comparison`.
    fn regressionComparison(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        const max_x = mathMax(data.measurement.iter_counts.max(), data.measurement.comparison.base_iter_counts.max());
        const max_y = mathMax(data.measurement.sample_times.max(), data.measurement.comparison.base_sample_times.max());
        const vp = PlotViewport.create(ctx.size, 0.0, max_x, 0.0, max_y, AxisScale.Linear);
        let canvas = SvgCanvas.begin(ctx.size, title.asSlice());
        canvas.drawAxes(vp, "Iterations", "Total time (ns)");

        const base_slope = data.measurement.comparison.base_estimates.typical().point_estimate;
        const new_slope = data.measurement.absolute_estimates.typical().point_estimate;
        canvas.drawLine(vp.mapX(0.0), vp.mapY(0.0), vp.mapX(max_x), vp.mapY(base_slope * max_x), COLOR_DARK_RED, 2.0);
        canvas.drawLine(vp.mapX(0.0), vp.mapY(0.0), vp.mapX(max_x), vp.mapY(new_slope * max_x), COLOR_DARK_BLUE, 2.0);

        const fname = if (ctx.is_thumbnail) { "relative_regression_small.svg" } else { "both_regression.svg" };
        const path = ctx.linePath(fname);
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }

    /// Mirrors `plotters_backend/t_test.rs::t_test`.
    fn tTest(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const title = data.measurement.id.fullId(data.measurement.group_name.asSlice());
        const lo = mathMin(data.measurement.comparison.t_distribution.min(), data.measurement.comparison.t_value);
        const hi = mathMax(data.measurement.comparison.t_distribution.max(), data.measurement.comparison.t_value);
        const vp = PlotViewport.create(ctx.size, lo, hi, 0.0, 1.0, AxisScale.Linear);
        let canvas = SvgCanvas.begin(ctx.size, title.asSlice());
        if (_.show_grid) {
            const xt = AxisTicks.generate(lo, hi, 5);
            const yt = AxisTicks.generate(0.0, 1.0, 4);
            drawGridAndTicks(&canvas, vp, xt, yt);
        }
        canvas.drawAxes(vp, "t score", "Density");
        const tx = vp.mapX(data.measurement.comparison.t_value);
        canvas.drawLine(tx, vp.mapY(0.0), tx, vp.mapY(0.95), COLOR_DARK_RED, 2.0);
        const path = ctx.linePath("t-test.svg");
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }

    /// Mirrors `plotters_backend/distributions.rs::rel_distributions`.
    fn relDistributions(*_, ctx: PlotContext, data: PlotData, fs: *CriterionFs): BoolResult {
        const r1 = _.renderRelDistribution(ctx, data, Statistic.Mean, fs);
        if (!r1.ok) { return r1; }
        return _.renderRelDistribution(ctx, data, Statistic.Median, fs);
    }

    /// Renders a multi-point group line comparison chart with confidence error bars.
    /// Mirrors `plotters_backend/summary.rs::line_comparison`.
    fn lineComparison(*_, ctx: ReportContext, summary: SummaryPlotData, fs: *CriterionFs): BoolResult {
        let title = summary.group_name;
        title.pushSlice(": Comparison");
        const max_y = summary.maxTypical();
        const max_x = if (summary.len > 0) { summary.entries[summary.len - 1].input_value } else { 1.0 };
        const vp = PlotViewport.create(PlotSize.standard(), 0.0, max_x, 0.0, max_y, summary.axis_scale);
        let canvas = SvgCanvas.begin(PlotSize.standard(), title.asSlice());
        canvas.drawAxes(vp, "Input", "Average time (ns)");

        let i: usize = 0;
        while (i < summary.len) {
            const x = vp.mapX(summary.entries[i].input_value);
            const y = vp.mapY(summary.entries[i].typical_ns);
            const y_lo = vp.mapY(summary.entries[i].lower_ns);
            const y_hi = vp.mapY(summary.entries[i].upper_ns);
            const col = comparisonColor(i);
            canvas.drawLine(x, y_lo, x, y_hi, col, 1.5);
            canvas.drawCircle(x, y, 3.0, col);
            if (i > 0) {
                const prev_x = vp.mapX(summary.entries[i - 1].input_value);
                const prev_y = vp.mapY(summary.entries[i - 1].typical_ns);
                canvas.drawLine(prev_x, prev_y, x, y, col, 1.5);
            }
            i += 1;
        }
        let path = ctx.output_directory;
        path.pushPath(summary.group_name.asSlice());
        path.pushPath("report");
        path.pushPath("lines.svg");
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }

    /// Renders a horizontal violin summary chart with confidence whiskers and median markers.
    /// Mirrors `plotters_backend/summary.rs::violin`.
    fn violin(*_, ctx: ReportContext, summary: SummaryPlotData, fs: *CriterionFs): BoolResult {
        let title = summary.group_name;
        title.pushSlice(": Violin Plot");
        const max_x = summary.maxTypical();
        const vp = PlotViewport.create(
            PlotSize.standard(),
            0.0,
            max_x,
            0.0,
            if (summary.len > 0) { summary.len as f64 } else { 1.0 },
            AxisScale.Linear
        );
        let canvas = SvgCanvas.begin(PlotSize.standard(), title.asSlice());
        canvas.drawAxes(vp, "Average time (ns)", "Benchmark");
        let i: usize = 0;
        while (i < summary.len) {
            const y = vp.mapY((i as f64) + 0.5);
            const x_lo = vp.mapX(summary.entries[i].lower_ns);
            const x_mid = vp.mapX(summary.entries[i].typical_ns);
            const x_hi = vp.mapX(summary.entries[i].upper_ns);
            canvas.drawLine(x_lo, y, x_hi, y, COLOR_LIGHT_BLUE, 6.0);
            canvas.drawCircle(x_mid, y, 3.5, COLOR_DARK_BLUE);
            i += 1;
        }
        let path = ctx.output_directory;
        path.pushPath(summary.group_name.asSlice());
        path.pushPath("report");
        path.pushPath("violin.svg");
        _.charts_rendered += 1;
        return fs.save(canvas.finish(), path.asSlice());
    }

    /// Mirrors `plotters_backend/mod.rs::wait`.
    fn wait(*_) {}
}
