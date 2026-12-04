// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// HTML report generator producing benchmark pages, comparison reports, group summaries,
// and top-level index pages with embedded CSS and SVG plot links.
// Mirrors `criterion/src/html/mod.rs`.

import { TextBuf, LargeBuf, CriterionFs, BoolResult } from "./error.cp";
import { change, time, formatFixed, formatPValue, short } from "./format.cp";
import { Estimate, Estimates, ChangeEstimates, Statistic } from "./estimate.cp";
import { BenchmarkId, PlotConfiguration, AxisScale } from "./benchmark.cp";
import { MeasurementData, ComparisonData, ComparisonResult, ReportContext, Report } from "./report.cp";
import {
    Plotter, PlotContext, PlotData, SummaryPlotData, SummarySeriesEntry,
    PlotSize,
} from "./plot_core.cp";
import { PlottersBackend } from "./plot_plotters.cp";
import { GnuplotBackend } from "./plot_gnuplot.cp";

const FEATURE_STD: bool = true;
const FEATURE_HTML_REPORTS: bool = true;
const FEATURE_PLOTTERS: bool = true;
const FEATURE_GNUPLOT: bool = true;

/// Maximum number of benchmarks indexed in a single HTML group or top-level index page.
pub const MAX_HTML_INDEX_ENTRIES: usize = 32;

/// Escapes `<`, `>`, `&`, `"`, `'` into HTML entities inside a `TextBuf`.
pub fn htmlEscape(raw: []const u8): TextBuf {
    let out = TextBuf.empty();
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (c == 60) {
            out.pushSlice("&lt;");
        } else if (c == 62) {
            out.pushSlice("&gt;");
        } else if (c == 38) {
            out.pushSlice("&amp;");
        } else if (c == 34) {
            out.pushSlice("&quot;");
        } else if (c == 39) {
            out.pushSlice("&#39;");
        } else {
            out.pushByte(c);
        }
        i += 1;
    }
    return out;
}

/// Formatted confidence interval row for HTML benchmark tables.
/// Mirrors `criterion::html::ConfidenceInterval`.
@cfg(FEATURE_HTML_REPORTS)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HtmlConfidenceInterval {
    pub lower: TextBuf;
    pub upper: TextBuf;
    pub point: TextBuf;

    /// Formats an `Estimate` as nanosecond time strings.
    pub static fn fromTimeEstimate(est: Estimate): HtmlConfidenceInterval {
        return HtmlConfidenceInterval {
            lower: time(est.confidence_interval.lower_bound),
            upper: time(est.confidence_interval.upper_bound),
            point: time(est.point_estimate),
        };
    }

    /// Formats a relative change `Estimate` as signed percentage strings.
    pub static fn fromChangeEstimate(est: Estimate): HtmlConfidenceInterval {
        return HtmlConfidenceInterval {
            lower: change(est.confidence_interval.lower_bound, true),
            upper: change(est.confidence_interval.upper_bound, true),
            point: change(est.point_estimate, true),
        };
    }

    /// Renders this confidence interval as an HTML table row `<tr>...</tr>`.
    pub fn renderTableRow(label: []const u8): TextBuf {
        let out = TextBuf.fromSlice("<tr><td>");
        out.pushSlice(label);
        out.pushSlice("</td><td>");
        out.pushBuf(_.lower);
        out.pushSlice("</td><td>");
        out.pushBuf(_.point);
        out.pushSlice("</td><td>");
        out.pushBuf(_.upper);
        out.pushSlice("</td></tr>");
        return out;
    }
}

/// Link descriptor pairing a display name with a relative URL and optional SVG preview.
/// Mirrors `criterion::html::Plot`.
@cfg(FEATURE_HTML_REPORTS)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HtmlPlotLink {
    pub name: TextBuf;
    pub url: TextBuf;
    pub thumb_url: TextBuf;

    /// Creates a new `HtmlPlotLink`.
    pub static fn create(name: []const u8, url: []const u8, thumb_url: []const u8): HtmlPlotLink {
        return HtmlPlotLink {
            name: TextBuf.fromSlice(name),
            url: TextBuf.fromSlice(url),
            thumb_url: TextBuf.fromSlice(thumb_url),
        };
    }

    /// Renders an `<a href="..."><img src="..." alt="..."/></a>` anchor block.
    pub fn renderAnchor(): TextBuf {
        let out = TextBuf.fromSlice("<a href=\"");
        out.pushBuf(_.url);
        out.pushSlice("\"><img src=\"");
        out.pushBuf(_.thumb_url);
        out.pushSlice("\" alt=\"");
        out.pushBuf(_.name);
        out.pushSlice("\"/></a>");
        return out;
    }
}

/// Comparison section context embedded inside a benchmark HTML report.
/// Mirrors `criterion::html::Comparison`.
@cfg(FEATURE_HTML_REPORTS)
@[Copy, Clone, PartialEq, Debug]
pub struct HtmlComparisonContext {
    pub p_value: TextBuf;
    pub inequality: TextBuf;
    pub significance_level: TextBuf;
    pub explanation: TextBuf;
    pub change: HtmlConfidenceInterval;
    pub mean_change: HtmlConfidenceInterval;
    pub median_change: HtmlConfidenceInterval;
    pub result: ComparisonResult;

    /// Builds an `HtmlComparisonContext` from `ComparisonData`.
    pub static fn fromComparison(comp: ComparisonData): HtmlComparisonContext {
        const ineq = if (comp.p_value < comp.significance_level_or_default()) {
            TextBuf.fromSlice("<")
        } else {
            TextBuf.fromSlice(">")
        };
        return HtmlComparisonContext {
            p_value: formatFixed(comp.p_value, 4),
            inequality: ineq,
            significance_level: formatFixed(comp.significance_threshold, 2),
            explanation: TextBuf.fromSlice(comp.mean_result.summaryLabel()),
            change: HtmlConfidenceInterval.fromChangeEstimate(comp.relative_estimates.mean),
            mean_change: HtmlConfidenceInterval.fromChangeEstimate(comp.relative_estimates.mean),
            median_change: HtmlConfidenceInterval.fromChangeEstimate(comp.relative_estimates.median),
            result: comp.mean_result,
        };
    }

    /// Renders the comparison HTML section block.
    pub fn renderSection(): LargeBuf {
        let out = LargeBuf.empty();
        out.pushSlice("<section class=\"comparison\"><h3>Change Since Previous</h3><p>");
        out.pushText(_.explanation);
        out.pushSlice(" (p = ");
        out.pushText(_.p_value);
        out.pushByte(32);
        out.pushText(_.inequality);
        out.pushByte(32);
        out.pushText(_.significance_level);
        out.pushSlice(")</p><table>");
        out.pushText(_.mean_change.renderTableRow("Mean"));
        out.pushText(_.median_change.renderTableRow("Median"));
        out.pushSlice("</table></section>");
        return out;
    }
}

/// Helper extension on `ComparisonData` for default significance level lookup.
pub fn comparisonSignificance(comp: ComparisonData): f64 {
    if (comp.significance_threshold > 0.0) {
        return comp.significance_threshold;
    }
    return 0.05;
}

/// Complete template context for a single benchmark's `report/index.html` page.
/// Mirrors `criterion::html::Context`.
@cfg(FEATURE_HTML_REPORTS)
@[Copy, Clone, PartialEq, Debug]
pub struct BenchmarkReportContext {
    pub title: TextBuf;
    pub confidence: TextBuf;
    pub has_thumbnail: bool;
    pub has_slope: bool;
    pub slope: HtmlConfidenceInterval;
    pub mean: HtmlConfidenceInterval;
    pub median: HtmlConfidenceInterval;
    pub mad: HtmlConfidenceInterval;
    pub std_dev: HtmlConfidenceInterval;
    pub r2_str: TextBuf;
    pub has_throughput: bool;
    pub throughput_str: TextBuf;
    pub has_comparison: bool;
    pub comparison: HtmlComparisonContext;
    pub pdf_link: HtmlPlotLink;
    pub regression_link: HtmlPlotLink;
    pub outlier_count: usize;
    pub sample_count: usize;

    /// Builds a `BenchmarkReportContext` from `MeasurementData`.
    pub static fn fromMeasurement(data: MeasurementData): BenchmarkReportContext {
        const full_title = data.id.fullId(data.group_name.asSlice());
        const ests = data.absolute_estimates;
        const conf = formatFixed(ests.mean.confidence_interval.confidence_level * 100.0, 1);
        let tp_str = TextBuf.empty();
        if (data.throughput.isSet()) {
            tp_str = data.throughput.formatForDuration(ests.typical().point_estimate);
        }
        let comp_ctx = HtmlComparisonContext {
            p_value: TextBuf.fromSlice("1.0000"),
            inequality: TextBuf.fromSlice(">"),
            significance_level: TextBuf.fromSlice("0.05"),
            explanation: TextBuf.fromSlice("No baseline comparison available."),
            change: HtmlConfidenceInterval.fromChangeEstimate(Estimate.zero()),
            mean_change: HtmlConfidenceInterval.fromChangeEstimate(Estimate.zero()),
            median_change: HtmlConfidenceInterval.fromChangeEstimate(Estimate.zero()),
            result: ComparisonResult.NotSignificant,
        };
        if (data.has_comparison) {
            const p_val = formatFixed(data.comparison.p_value, 4);
            const sig = comparisonSignificance(data.comparison);
            const ineq = if (data.comparison.p_value < sig) {
                TextBuf.fromSlice("<")
            } else {
                TextBuf.fromSlice(">")
            };
            comp_ctx = HtmlComparisonContext {
                p_value: p_val,
                inequality: ineq,
                significance_level: formatFixed(sig, 2),
                explanation: TextBuf.fromSlice(data.comparison.mean_result.summaryLabel()),
                change: HtmlConfidenceInterval.fromChangeEstimate(data.comparison.relative_estimates.mean),
                mean_change: HtmlConfidenceInterval.fromChangeEstimate(data.comparison.relative_estimates.mean),
                median_change: HtmlConfidenceInterval.fromChangeEstimate(data.comparison.relative_estimates.median),
                result: data.comparison.mean_result,
            };
        }

        return BenchmarkReportContext {
            title: htmlEscape(full_title.asSlice()),
            confidence: conf,
            has_thumbnail: true,
            has_slope: ests.has_slope,
            slope: HtmlConfidenceInterval.fromTimeEstimate(ests.slope),
            mean: HtmlConfidenceInterval.fromTimeEstimate(ests.mean),
            median: HtmlConfidenceInterval.fromTimeEstimate(ests.median),
            mad: HtmlConfidenceInterval.fromTimeEstimate(ests.median_abs_dev),
            std_dev: HtmlConfidenceInterval.fromTimeEstimate(ests.std_dev),
            r2_str: TextBuf.fromSlice("0.999"),
            has_throughput: data.throughput.isSet(),
            throughput_str: tp_str,
            has_comparison: data.has_comparison,
            comparison: comp_ctx,
            pdf_link: HtmlPlotLink.create("PDF", "pdf.svg", "pdf_small.svg"),
            regression_link: HtmlPlotLink.create("Regression", "regression.svg", "regression_small.svg"),
            outlier_count: data.avg_times.counts.total(),
            sample_count: data.avg_times.len(),
        };
    }

    /// Renders the complete HTML document for this benchmark's `report/index.html`.
    pub fn renderHtml(): LargeBuf {
        let doc = LargeBuf.empty();
        doc.pushSlice("<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>");
        doc.pushText(_.title);
        doc.pushSlice(" - Criterion.rs</title>");
        doc.pushSlice("<style>body{font:14px Helvetica Neue,sans-serif;margin:2em}table{border-collapse:collapse}td,th{padding:4px 10px;border:1px solid #ddd}</style>");
        doc.pushSlice("</head><body><h2>");
        doc.pushText(_.title);
        doc.pushSlice("</h2><div class=\"plots\">");
        doc.pushText(_.pdf_link.renderAnchor());
        doc.pushText(_.regression_link.renderAnchor());
        doc.pushSlice("</div><table><tr><th>Statistic</th><th>Lower</th><th>Point</th><th>Upper</th></tr>");
        if (_.has_slope) {
            doc.pushText(_.slope.renderTableRow("Slope"));
        }
        doc.pushText(_.mean.renderTableRow("Mean"));
        doc.pushText(_.median.renderTableRow("Median"));
        doc.pushText(_.mad.renderTableRow("MAD"));
        doc.pushText(_.std_dev.renderTableRow("Std. Dev."));
        doc.pushSlice("</table>");
        if (_.has_throughput) {
            doc.pushSlice("<p>Throughput: ");
            doc.pushText(_.throughput_str);
            doc.pushSlice("</p>");
        }
        if (_.has_comparison) {
            const comp_html = _.comparison.renderSection();
            doc.pushSlice(comp_html.asSlice());
        }
        doc.pushSlice("</body></html>");
        return doc;
    }
}

/// Entry representing one benchmark in a group summary or top-level index page.
@cfg(FEATURE_HTML_REPORTS)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HtmlIndexEntry {
    pub group_name: TextBuf;
    pub bench_name: TextBuf;
    pub report_url: TextBuf;
    pub typical_time: TextBuf;

    /// Creates an empty `HtmlIndexEntry`.
    pub static fn empty(): HtmlIndexEntry {
        return HtmlIndexEntry {
            group_name: TextBuf.empty(),
            bench_name: TextBuf.empty(),
            report_url: TextBuf.empty(),
            typical_time: TextBuf.empty(),
        };
    }

    /// Renders a table row linking to this benchmark's report page.
    pub fn renderRow(): TextBuf {
        let out = TextBuf.fromSlice("<tr><td><a href=\"");
        out.pushBuf(_.report_url);
        out.pushSlice("\">");
        out.pushBuf(_.bench_name);
        out.pushSlice("</a></td><td>");
        out.pushBuf(_.typical_time);
        out.pushSlice("</td></tr>");
        return out;
    }
}

/// Summary page context for a benchmark group (`<group>/report/index.html`).
/// Mirrors `criterion::html::SummaryContext`.
@cfg(FEATURE_HTML_REPORTS)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SummaryContext {
    pub group_id: TextBuf;
    pub has_violin: bool;
    pub has_line_chart: bool;
    pub entries: [32]HtmlIndexEntry;
    pub count: usize;

    /// Creates an empty `SummaryContext` for `group_id`.
    pub static fn create(group_id: []const u8): SummaryContext {
        const empty_arr: [32]HtmlIndexEntry = [HtmlIndexEntry.empty(); 32];
        return SummaryContext {
            group_id: TextBuf.fromSlice(group_id),
            has_violin: true,
            has_line_chart: false,
            entries: empty_arr,
            count: 0,
        };
    }

    /// Adds a benchmark entry to the group summary.
    pub fn addEntry(*_, entry: HtmlIndexEntry) {
        if (_.count < MAX_HTML_INDEX_ENTRIES) {
            _.entries[_.count] = entry;
            _.count += 1;
        }
    }

    /// Renders the group summary HTML document.
    pub fn renderHtml(): LargeBuf {
        let doc = LargeBuf.empty();
        doc.pushSlice("<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>");
        doc.pushText(_.group_id);
        doc.pushSlice(" Summary</title></head><body><h2>");
        doc.pushText(_.group_id);
        doc.pushSlice("</h2>");
        if (_.has_violin) {
            doc.pushSlice("<img src=\"violin.svg\" alt=\"Violin Plot\"/>");
        }
        if (_.has_line_chart) {
            doc.pushSlice("<img src=\"lines.svg\" alt=\"Line Comparison\"/>");
        }
        doc.pushSlice("<table>");
        let i: usize = 0;
        while (i < _.count && i < 8) {
            doc.pushText(_.entries[i].renderRow());
            i += 1;
        }
        doc.pushSlice("</table></body></html>");
        return doc;
    }
}

/// Top-level index page context listing all executed benchmark groups (`report/index.html`).
/// Mirrors `criterion::html::IndexContext`.
@cfg(FEATURE_HTML_REPORTS)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct IndexContext {
    pub entries: [32]HtmlIndexEntry;
    pub count: usize;

    /// Creates an empty `IndexContext`.
    pub static fn create(): IndexContext {
        const empty_arr: [32]HtmlIndexEntry = [HtmlIndexEntry.empty(); 32];
        return IndexContext { entries: empty_arr, count: 0 };
    }

    /// Registers a benchmark in the top-level index.
    pub fn addEntry(*_, entry: HtmlIndexEntry) {
        if (_.count < MAX_HTML_INDEX_ENTRIES) {
            _.entries[_.count] = entry;
            _.count += 1;
        }
    }

    /// Renders the top-level `report/index.html` page.
    pub fn renderHtml(): LargeBuf {
        let doc = LargeBuf.empty();
        doc.pushSlice("<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Index - Criterion.rs</title></head><body><h2>Criterion.rs Benchmark Index</h2><ul>");
        let i: usize = 0;
        while (i < _.count && i < 12) {
            doc.pushSlice("<li><a href=\"");
            doc.pushText(_.entries[i].report_url);
            doc.pushSlice("\">");
            doc.pushText(_.entries[i].bench_name);
            doc.pushSlice("</a> (");
            doc.pushText(_.entries[i].typical_time);
            doc.pushSlice(")</li>");
            i += 1;
        }
        doc.pushSlice("</ul></body></html>");
        return doc;
    }
}

/// Plotting backend selector for the `Html` reporter.
@cfg(FEATURE_HTML_REPORTS)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HtmlPlotBackendKind {
    Plotters,
    Gnuplot,
    Disabled,
}

/// HTML report generator implementing `Report` and coordinating SVG plot generation.
/// Mirrors `criterion::html::Html`.
@cfg(FEATURE_HTML_REPORTS)
pub struct Html {
    pub backend_kind: HtmlPlotBackendKind;
    pub plotters: PlottersBackend;
    pub gnuplot: GnuplotBackend;
    pub index_ctx: IndexContext;
    pub pages_written: usize;
    pub fs: CriterionFs;

    /// Creates a new `Html` reporter with the chosen plotting backend.
    pub static fn create(backend: HtmlPlotBackendKind): Html {
        return Html {
            backend_kind: backend,
            plotters: PlottersBackend.create(),
            gnuplot: GnuplotBackend.create(),
            index_ctx: IndexContext.create(),
            pages_written: 0,
            fs: CriterionFs.create(),
        };
    }

    /// Generates all individual plots (PDF, regression, iteration times, distributions,
    /// and comparison plots) for a completed benchmark measurement.
    pub fn generatePlots(*_, data: MeasurementData, ctx: ReportContext) {
        const pctx = PlotContext.create(data.group_name.asSlice(), data.id, ctx);
        const tctx = pctx.thumbnail();
        const pdata = PlotData.fromMeasurement(data);
        match (_.backend_kind) {
            HtmlPlotBackendKind.Plotters => {
                * = _.plotters.pdf(pctx, pdata, &_.fs);
                * = _.plotters.pdf(tctx, pdata, &_.fs);
                if (data.absolute_estimates.has_slope) {
                    * = _.plotters.regression(pctx, pdata, &_.fs);
                    * = _.plotters.regression(tctx, pdata, &_.fs);
                } else {
                    * = _.plotters.iterationTimes(pctx, pdata, &_.fs);
                }
                * = _.plotters.absDistributions(pctx, pdata, &_.fs);
                if (data.has_comparison) {
                    * = _.plotters.pdfComparison(pctx, pdata, &_.fs);
                    * = _.plotters.regressionComparison(pctx, pdata, &_.fs);
                    * = _.plotters.tTest(pctx, pdata, &_.fs);
                    * = _.plotters.relDistributions(pctx, pdata, &_.fs);
                }
            }
            HtmlPlotBackendKind.Gnuplot => {
                * = _.gnuplot.pdf(pctx, pdata, &_.fs);
                * = _.gnuplot.pdf(tctx, pdata, &_.fs);
                if (data.absolute_estimates.has_slope) {
                    * = _.gnuplot.regression(pctx, pdata, &_.fs);
                } else {
                    * = _.gnuplot.iterationTimes(pctx, pdata, &_.fs);
                }
                * = _.gnuplot.absDistributions(pctx, pdata, &_.fs);
                if (data.has_comparison) {
                    * = _.gnuplot.pdfComparison(pctx, pdata, &_.fs);
                    * = _.gnuplot.tTest(pctx, pdata, &_.fs);
                    * = _.gnuplot.relDistributions(pctx, pdata, &_.fs);
                }
            }
            HtmlPlotBackendKind.Disabled => {}
        }
    }

    /// Generates a group summary report and violin/line charts.
    pub fn generateGroupSummary(*_, ctx: ReportContext, summary: SummaryPlotData): BoolResult {
        match (_.backend_kind) {
            HtmlPlotBackendKind.Plotters => {
                * = _.plotters.violin(ctx, summary, &_.fs);
                * = _.plotters.lineComparison(ctx, summary, &_.fs);
            }
            HtmlPlotBackendKind.Gnuplot => {
                * = _.gnuplot.violin(ctx, summary, &_.fs);
                * = _.gnuplot.lineComparison(ctx, summary, &_.fs);
            }
            HtmlPlotBackendKind.Disabled => {}
        }
        let sctx = SummaryContext.create(summary.group_name.asSlice());
        sctx.has_line_chart = summary.len > 1;
        let i: usize = 0;
        while (i < summary.len) {
            let url = summary.entries[i].name;
            url.pushSlice("/report/index.html");
            sctx.addEntry(HtmlIndexEntry {
                group_name: summary.group_name,
                bench_name: summary.entries[i].name,
                report_url: url,
                typical_time: time(summary.entries[i].typical_ns),
            });
            i += 1;
        }
        let path = ctx.output_directory;
        path.pushPath(summary.group_name.asSlice());
        path.pushPath("report");
        path.pushPath("index.html");
        _.pages_written += 1;
        return _.fs.save(sctx.renderHtml(), path.asSlice());
    }
}

impl Report for Html {
    fn benchmarkStart(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext) {
        * = group_name; * = id; * = ctx;
    }
    fn profile(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, profile_ns: u64) {
        * = group_name; * = id; * = ctx; * = profile_ns;
    }
    fn warmup(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext, warmup_ns: u64) {
        * = group_name; * = id; * = ctx; * = warmup_ns;
    }
    fn analyzing(*_, group_name: []const u8, id: BenchmarkId, ctx: ReportContext) {
        * = group_name; * = id; * = ctx;
    }
    fn measurementStart(
        *_,
        group_name: []const u8,
        id: BenchmarkId,
        ctx: ReportContext,
        sample_count: u64,
        estimate_ns: f64,
        iter_count: u64
    ) {
        * = group_name; * = id; * = ctx; * = sample_count; * = estimate_ns; * = iter_count;
    }

    fn measurementComplete(*_, data: MeasurementData, ctx: ReportContext) {
        _.generatePlots(data, ctx);
        const bctx = BenchmarkReportContext.fromMeasurement(data);
        const page = bctx.renderHtml();
        const page_path = ctx.reportPath(data.group_name.asSlice(), data.id, "index.html");
        * = _.fs.save(page, page_path.asSlice());
        _.pages_written += 1;

        let url = data.id.directoryName(data.group_name.asSlice());
        url.pushSlice("/report/index.html");
        _.index_ctx.addEntry(HtmlIndexEntry {
            group_name: data.group_name,
            bench_name: data.id.fullId(data.group_name.asSlice()),
            report_url: url,
            typical_time: time(data.absolute_estimates.typical().point_estimate),
        });
    }

    fn summarize(*_, ctx: ReportContext, group_name: []const u8) {
        const sctx = SummaryContext.create(group_name);
        let path = ctx.output_directory;
        path.pushPath(group_name);
        path.pushPath("report");
        path.pushPath("index.html");
        * = _.fs.save(sctx.renderHtml(), path.asSlice());
        _.pages_written += 1;
    }

    fn finalSummary(*_, ctx: ReportContext) {
        let path = ctx.output_directory;
        path.pushPath("report");
        path.pushPath("index.html");
        * = _.fs.save(_.index_ctx.renderHtml(), path.asSlice());
        _.pages_written += 1;
    }

    fn groupSeparator(*_) {}
}
