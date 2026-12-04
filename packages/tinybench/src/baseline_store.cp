// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Baseline persistence, JSON serializer/deserializer for `benchmark.json`, `estimates.json`,
// `sample.json`, `tukey.json`, `change/estimates.json`, cargo-criterion wire protocol codec,
// and benchmark directory scanner.
// Mirrors `criterion/src/fs.rs`, `criterion/src/connection.rs`, and `criterion/src/html/mod.rs`.

import { TextBuf, LargeBuf, CriterionFs, CriterionError, BoolResult, BufResult } from "./error.cp";
import { formatFixed, short, time } from "./format.cp";
import { Sample, Distribution, MAX_SAMPLE_CAP } from "./stats_core.cp";
import { TukeyFences, OutlierCounts, LabeledSample } from "./stats_advanced.cp";
import { ConfidenceInterval, Estimate, Estimates, ChangeEstimates } from "./estimate.cp";
import { Throughput, ThroughputKind } from "./measurement.cp";
import { BenchmarkId, SamplingMode } from "./benchmark.cp";
import { ComparisonData, ComparisonResult, MeasurementData, ReportContext } from "./report.cp";
import { parseF64Ascii, parseU64Ascii } from "./cli_args.cp";

const FEATURE_STD: bool = true;
const FEATURE_CARGO_BENCH_SUPPORT: bool = true;
const FEATURE_HTML_REPORTS: bool = true;

/// Metadata record persisted in `benchmark.json` for every benchmark run.
/// Mirrors `criterion::SavedBenchmarkId` / `benchmark.json` schema.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BenchmarkJsonRecord {
    pub group_id: TextBuf;
    pub function_id: TextBuf;
    pub value_str: TextBuf;
    pub throughput_kind: ThroughputKind;
    pub throughput_amount: u64;
    pub full_id: TextBuf;
    pub directory_name: TextBuf;
    pub title: TextBuf;

    /// Constructs a `BenchmarkJsonRecord` from a `BenchmarkId`, group name, and `Throughput`.
    pub static fn fromId(group_name: []const u8, id: BenchmarkId, throughput: Throughput): BenchmarkJsonRecord {
        const full = id.fullId(group_name);
        const dir = id.directoryName(group_name);
        return BenchmarkJsonRecord {
            group_id: TextBuf.fromSlice(group_name),
            function_id: id.function_name,
            value_str: id.parameter,
            throughput_kind: throughput.kind,
            throughput_amount: throughput.amount,
            full_id: full,
            directory_name: dir,
            title: full,
        };
    }

    /// Serializes this record into Criterion's `benchmark.json` wire format.
    pub fn toJson(): LargeBuf {
        let out = LargeBuf.empty();
        out.pushSlice("{\"group_id\":\"");
        out.pushText(_.group_id);
        out.pushSlice("\",\"function_id\":");
        if (_.function_id.isEmpty()) {
            out.pushSlice("null");
        } else {
            out.pushByte(34);
            out.pushText(_.function_id);
            out.pushByte(34);
        }
        out.pushSlice(",\"value_str\":");
        if (_.value_str.isEmpty()) {
            out.pushSlice("null");
        } else {
            out.pushByte(34);
            out.pushText(_.value_str);
            out.pushByte(34);
        }
        out.pushSlice(",\"throughput\":");
        match (_.throughput_kind) {
            ThroughputKind.None => out.pushSlice("null"),
            ThroughputKind.Bytes => {
                out.pushSlice("{\"Bytes\":");
                out.pushU64(_.throughput_amount);
                out.pushByte(125);
            }
            ThroughputKind.BytesDecimal => {
                out.pushSlice("{\"BytesDecimal\":");
                out.pushU64(_.throughput_amount);
                out.pushByte(125);
            }
            ThroughputKind.Elements => {
                out.pushSlice("{\"Elements\":");
                out.pushU64(_.throughput_amount);
                out.pushByte(125);
            }
            ThroughputKind.Bits => {
                out.pushSlice("{\"Bits\":");
                out.pushU64(_.throughput_amount);
                out.pushByte(125);
            }
        }
        out.pushSlice(",\"full_id\":\"");
        out.pushText(_.full_id);
        out.pushSlice("\",\"directory_name\":\"");
        out.pushText(_.directory_name);
        out.pushSlice("\",\"title\":\"");
        out.pushText(_.title);
        out.pushSlice("\"}");
        return out;
    }
}

/// Persisted Tukey fence record matching Criterion's `tukey.json`.
@[Copy, Clone, PartialEq, Debug]
pub struct TukeyJsonRecord {
    pub low_severe: f64;
    pub low_mild: f64;
    pub high_mild: f64;
    pub high_severe: f64;

    /// Constructs a `TukeyJsonRecord` from `TukeyFences`.
    pub static fn fromFences(f: TukeyFences): TukeyJsonRecord {
        return TukeyJsonRecord {
            low_severe: f.low_severe,
            low_mild: f.low_mild,
            high_mild: f.high_mild,
            high_severe: f.high_severe,
        };
    }

    /// Serializes Tukey fences as the 4-element JSON array `[low_severe, low_mild, high_mild, high_severe]`.
    pub fn toJson(): LargeBuf {
        let out = LargeBuf.empty();
        out.pushByte(91); // '['
        out.pushText(formatFixed(_.low_severe, 6));
        out.pushByte(44);
        out.pushText(formatFixed(_.low_mild, 6));
        out.pushByte(44);
        out.pushText(formatFixed(_.high_mild, 6));
        out.pushByte(44);
        out.pushText(formatFixed(_.high_severe, 6));
        out.pushByte(93); // ']'
        return out;
    }
}

// ============================================================================
// Lightweight JSON key-value scanner for reading saved baseline files
// ============================================================================

/// Result of extracting a numeric field from a JSON payload.
@[Copy, Clone, PartialEq, Debug]
pub struct JsonFieldF64 {
    pub found: bool;
    pub value: f64;
}

/// Scans a JSON byte slice for `"<key>":<number>` and parses the floating-point value.
pub fn extractJsonF64(json: []const u8, key: []const u8): JsonFieldF64 {
    let i: usize = 0;
    while (i + key.len + 3 < json.len) {
        if (json[i] == 34) {
            let matched = true;
            let k: usize = 0;
            while (k < key.len) {
                if (json[i + 1 + k] != key[k]) {
                    matched = false;
                    break;
                }
                k += 1;
            }
            if (matched && json[i + 1 + key.len] == 34) {
                let p = i + 2 + key.len;
                while (p < json.len && (json[p] == 32 || json[p] == 58)) {
                    p += 1;
                }
                let end = p;
                while (end < json.len && (
                    (json[end] >= 48 && json[end] <= 57) ||
                    json[end] == 45 || json[end] == 43 || json[end] == 46
                )) {
                    end += 1;
                }
                if (end > p) {
                    const parsed = parseF64Ascii(json[p..end]);
                    if (parsed.valid) {
                        return JsonFieldF64 { found: true, value: parsed.value };
                    }
                }
            }
        }
        i += 1;
    }
    return JsonFieldF64 { found: false, value: 0.0 };
}

/// Scans a JSON byte slice for `"<key>":"<string>"` and extracts the string value.
pub fn extractJsonString(json: []const u8, key: []const u8): TextBuf {
    let i: usize = 0;
    while (i + key.len + 4 < json.len) {
        if (json[i] == 34) {
            let matched = true;
            let k: usize = 0;
            while (k < key.len) {
                if (json[i + 1 + k] != key[k]) {
                    matched = false;
                    break;
                }
                k += 1;
            }
            if (matched && json[i + 1 + key.len] == 34) {
                let p = i + 2 + key.len;
                while (p < json.len && (json[p] == 32 || json[p] == 58)) {
                    p += 1;
                }
                if (p < json.len && json[p] == 34) {
                    p += 1;
                    let out = TextBuf.empty();
                    while (p < json.len && json[p] != 34) {
                        out.pushByte(json[p]);
                        p += 1;
                    }
                    return out;
                }
            }
        }
        i += 1;
    }
    return TextBuf.empty();
}

/// Parses a single `Estimate` JSON object containing `confidence_level`, `lower_bound`,
/// `upper_bound`, `point_estimate`, and `standard_error`.
pub fn parseEstimateJson(json: []const u8): Estimate {
    const cl = extractJsonF64(json, "confidence_level");
    const lo = extractJsonF64(json, "lower_bound");
    const hi = extractJsonF64(json, "upper_bound");
    const pt = extractJsonF64(json, "point_estimate");
    const se = extractJsonF64(json, "standard_error");
    return Estimate {
        confidence_interval: ConfidenceInterval {
            confidence_level: if (cl.found) { cl.value } else { 0.95 },
            lower_bound: lo.value,
            upper_bound: hi.value,
        },
        point_estimate: pt.value,
        standard_error: se.value,
    };
}

// ============================================================================
// Baseline Directory Persistence (`fs.rs` parity)
// ============================================================================

/// Complete set of baseline artifact files stored under `<out>/<bench>/<baseline>/`.
@cfg(FEATURE_STD)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BaselineArtifactPaths {
    pub dir: TextBuf;
    pub benchmark_json: TextBuf;
    pub estimates_json: TextBuf;
    pub sample_json: TextBuf;
    pub tukey_json: TextBuf;
    pub raw_csv: TextBuf;

    /// Computes all standard Criterion baseline file paths for `(group, id, baseline_name)`.
    pub static fn resolve(
        output_dir: []const u8,
        group_name: []const u8,
        id: BenchmarkId,
        baseline_name: []const u8
    ): BaselineArtifactPaths {
        let base = TextBuf.fromSlice(output_dir);
        base.pushPath(id.directoryName(group_name).asSlice());
        base.pushPath(baseline_name);

        let bj = base;
        bj.pushPath("benchmark.json");
        let ej = base;
        ej.pushPath("estimates.json");
        let sj = base;
        sj.pushPath("sample.json");
        let tj = base;
        tj.pushPath("tukey.json");
        let rc = base;
        rc.pushPath("raw.csv");

        return BaselineArtifactPaths {
            dir: base,
            benchmark_json: bj,
            estimates_json: ej,
            sample_json: sj,
            tukey_json: tj,
            raw_csv: rc,
        };
    }
}

/// Persists all standard Criterion baseline JSON files (`benchmark.json`, `estimates.json`,
/// `tukey.json`) into `CriterionFs`.
@cfg(FEATURE_STD)
pub fn saveFullBaseline(
    fs: *CriterionFs,
    output_dir: []const u8,
    baseline_name: []const u8,
    data: MeasurementData
): BoolResult {
    const paths = BaselineArtifactPaths.resolve(
        output_dir,
        data.group_name.asSlice(),
        data.id,
        baseline_name
    );
    const mk = fs.mkdirp(paths.dir.asSlice());
    if (!mk.ok) { return mk; }

    const b_rec = BenchmarkJsonRecord.fromId(data.group_name.asSlice(), data.id, data.throughput);
    const r1 = fs.save(b_rec.toJson(), paths.benchmark_json.asSlice());
    if (!r1.ok) { return r1; }

    const r2 = fs.save(data.absolute_estimates.toJsonDocument(), paths.estimates_json.asSlice());
    if (!r2.ok) { return r2; }

    const t_rec = TukeyJsonRecord.fromFences(data.avg_times.fences);
    const r3 = fs.save(t_rec.toJson(), paths.tukey_json.asSlice());
    if (!r3.ok) { return r3; }

    if (data.has_comparison) {
        let ch_dir = TextBuf.fromSlice(output_dir);
        ch_dir.pushPath(data.id.directoryName(data.group_name.asSlice()).asSlice());
        ch_dir.pushPath("change");
        * = fs.mkdirp(ch_dir.asSlice());
        ch_dir.pushPath("estimates.json");
        return fs.save(data.comparison.relative_estimates.toJsonDocument(), ch_dir.asSlice());
    }
    return r3;
}

/// Copies a completed `"new"` baseline directory to `"base"` (Criterion's baseline rotation).
/// Mirrors `criterion/src/fs.rs` copy steps after analysis completes.
@cfg(FEATURE_STD)
pub fn promoteNewToBase(
    fs: *CriterionFs,
    output_dir: []const u8,
    group_name: []const u8,
    id: BenchmarkId
): BoolResult {
    const src = BaselineArtifactPaths.resolve(output_dir, group_name, id, "new");
    const dst = BaselineArtifactPaths.resolve(output_dir, group_name, id, "base");
    const mk = fs.mkdirp(dst.dir.asSlice());
    if (!mk.ok) { return mk; }
    * = fs.cp(src.benchmark_json.asSlice(), dst.benchmark_json.asSlice());
    * = fs.cp(src.estimates_json.asSlice(), dst.estimates_json.asSlice());
    return fs.cp(src.tukey_json.asSlice(), dst.tukey_json.asSlice());
}

/// Directory listing entry returned by `listExistingBenchmarks`.
/// Mirrors `criterion::fs::list_existing_benchmarks`.
@cfg(FEATURE_STD)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DiscoveredBenchmarkList {
    pub paths: [32]TextBuf;
    pub count: usize;

    /// Creates an empty `DiscoveredBenchmarkList`.
    pub static fn empty(): DiscoveredBenchmarkList {
        const arr: [32]TextBuf = [TextBuf.empty(); 32];
        return DiscoveredBenchmarkList { paths: arr, count: 0 };
    }

    /// Scans `CriterionFs` for all saved `benchmark.json` entries under `root_dir`.
    pub static fn scan(fs: CriterionFs, root_dir: []const u8): DiscoveredBenchmarkList {
        let out = DiscoveredBenchmarkList.empty();
        let i: usize = 0;
        while (i < fs.count && out.count < 32) {
            if (fs.entries[i].occupied && !fs.entries[i].is_dir) {
                if (fs.entries[i].path.startsWith(root_dir) &&
                    fs.entries[i].path.containsSlice("benchmark.json")) {
                    out.paths[out.count] = fs.entries[i].path;
                    out.count += 1;
                }
            }
            i += 1;
        }
        return out;
    }
}

// ============================================================================
// cargo-criterion JSON/CBOR Wire Protocol Envelope (`connection.rs` parity)
// ============================================================================

/// Structured `MeasurementComplete` IPC message payload sent to `cargo-criterion`.
/// Mirrors `criterion::connection::OutgoingMessage::MeasurementComplete`.
@cfg(FEATURE_CARGO_BENCH_SUPPORT)
@[Copy, Clone, PartialEq, Debug]
pub struct WireMeasurementComplete {
    pub id: TextBuf;
    pub typical_point: f64;
    pub typical_lower: f64;
    pub typical_upper: f64;
    pub mean_point: f64;
    pub median_point: f64;
    pub sample_count: usize;
    pub has_change: bool;
    pub change_mean_point: f64;
    pub change_p_value: f64;

    /// Builds a `WireMeasurementComplete` message from `MeasurementData`.
    pub static fn fromMeasurement(data: MeasurementData): WireMeasurementComplete {
        const typ = data.absolute_estimates.typical();
        return WireMeasurementComplete {
            id: data.id.fullId(data.group_name.asSlice()),
            typical_point: typ.point_estimate,
            typical_lower: typ.confidence_interval.lower_bound,
            typical_upper: typ.confidence_interval.upper_bound,
            mean_point: data.absolute_estimates.mean.point_estimate,
            median_point: data.absolute_estimates.median.point_estimate,
            sample_count: data.avg_times.len(),
            has_change: data.has_comparison,
            change_mean_point: data.comparison.relative_estimates.mean.point_estimate,
            change_p_value: data.comparison.p_value,
        };
    }

    /// Encodes this message as a length-prefixed JSON wire frame.
    pub fn encodeFrame(): LargeBuf {
        let out = LargeBuf.empty();
        out.pushSlice("{\"reason\":\"benchmark-complete\",\"id\":\"");
        out.pushText(_.id);
        out.pushSlice("\",\"typical\":{\"estimate\":");
        out.pushText(formatFixed(_.typical_point, 4));
        out.pushSlice(",\"lower_bound\":");
        out.pushText(formatFixed(_.typical_lower, 4));
        out.pushSlice(",\"upper_bound\":");
        out.pushText(formatFixed(_.typical_upper, 4));
        out.pushSlice(",\"unit\":\"ns\"},\"mean\":");
        out.pushText(formatFixed(_.mean_point, 4));
        out.pushSlice(",\"median\":");
        out.pushText(formatFixed(_.median_point, 4));
        out.pushSlice(",\"samples\":");
        out.pushU64(_.sample_count as u64);
        if (_.has_change) {
            out.pushSlice(",\"change\":{\"mean\":");
            out.pushText(formatFixed(_.change_mean_point, 6));
            out.pushSlice(",\"p_value\":");
            out.pushText(formatFixed(_.change_p_value, 4));
            out.pushByte(125);
        }
        out.pushByte(125);
        return out;
    }
}

// ============================================================================
// Shared HTML Report Stylesheet & Navigation Breadcrumb Builders (`html/mod.rs`)
// ============================================================================

/// Generates Criterion's official embedded CSS stylesheet for HTML benchmark reports.
@cfg(FEATURE_HTML_REPORTS)
pub fn criterionReportCss(): LargeBuf {
    let css = LargeBuf.empty();
    css.pushSlice("body{font:14px Helvetica Neue,Helvetica,Arial,sans-serif;text-rendering:optimizelegibility;margin:0;padding:0}");
    css.pushSlice(".body{width:960px;margin:auto;padding:16px}");
    css.pushSlice("h2{font-size:36px;font-weight:300;margin:0 0 12px 0}");
    css.pushSlice("h3{font-size:24px;font-weight:300}");
    css.pushSlice("table{border-collapse:collapse;margin:12px 0}");
    css.pushSlice("th,td{padding:4px 10px;text-align:right;border-bottom:1px solid #ddd}");
    css.pushSlice("th:first-child,td:first-child{text-align:left}");
    css.pushSlice(".ci-bound{opacity:0.65}.improved{color:#2E8B57}.regressed{color:#B22222}");
    css.pushSlice("#footer{height:40px;background:#888;color:#fff;font-size:smaller;padding:10px}");
    return css;
}

/// Renders an HTML navigation breadcrumb bar (`Index / Group / Benchmark`).
@cfg(FEATURE_HTML_REPORTS)
pub fn renderBreadcrumb(group_name: []const u8, bench_name: []const u8): TextBuf {
    let out = TextBuf.fromSlice("<nav><a href=\"../../report/index.html\">Index</a> / <a href=\"../report/index.html\">");
    out.pushSlice(group_name);
    out.pushSlice("</a> / <span>");
    out.pushSlice(bench_name);
    out.pushSlice("</span></nav>");
    return out;
}

/// Renders a formatted HTML footer with the Criterion version credit.
@cfg(FEATURE_HTML_REPORTS)
pub fn renderReportFooter(version: []const u8): TextBuf {
    let out = TextBuf.fromSlice("<div id=\"footer\"><p>This report was generated by Criterion.rs ");
    out.pushSlice(version);
    out.pushSlice(".</p></div>");
    return out;
}
