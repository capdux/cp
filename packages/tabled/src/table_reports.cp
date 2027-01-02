// Ready-made structured CLI report builders built on `tabled`:
// `BenchmarkReport`, `TestSummaryReport`, and `HistogramTable`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { copyStruct } from "./util.cp";
import { AlignmentHorizontal, Entity, Position } from "../../papergrid/src/index.cp";
import { Alignment } from "./alignment.cp";
import { Builder } from "./builder.cp";
import { Color } from "./color.cp";
import { displayDurationMs } from "./derive_assert_extended.cp";
import { BadgeKind, BarChartCell } from "./sparkline_bars.cp";
import { Style } from "./style.cp";
import { Table } from "./tables.cp";

/// A single benchmark entry for `BenchmarkReport`.
pub struct BenchmarkEntry {
    pub name: []const u8,
    pub ops_per_sec: f64,
    pub mean_us: f64,
    pub p99_us: f64,
}

/// Renders a formatted benchmark comparison `Table` with relative speedup vs baseline
/// and an inline bar chart of throughput.
pub struct BenchmarkReport {
    pub entries: ManagedVec<BenchmarkEntry>? = null,
    pub style: Style = Style.rounded(),
    pub bar_width: usize = 16,

    pub static fn init(): BenchmarkReport {
        return BenchmarkReport {};
    }

    fn ensureEntries(*_, alloc: std.mem.Allocator): *ManagedVec<BenchmarkEntry> {
        if (_.entries == null) {
            _.entries = ManagedVec<BenchmarkEntry>.init(alloc);
        }
        return &_.entries.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.entries != null) {
            _.entries.?.deinit();
            _.entries = null;
        }
    }

    pub fn add(*_, alloc: std.mem.Allocator, entry: BenchmarkEntry): !*BenchmarkReport {
        try _.ensureEntries(alloc).push(entry);
        return _;
    }

    pub fn withStyle(*_, s: Style): *BenchmarkReport {
        _.style = s;
        return _;
    }

    pub fn build(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const hdr: [6][]const u8 = ["Benchmark", "ops/sec", "Mean (us)", "p99 (us)", "Speedup", "Throughput"];
        * = try b.pushRecord(alloc, &hdr);

        const entry_items: []const BenchmarkEntry = if (es := _.entries) es.items else &.{};
        let max_ops: f64 = 0.0;
        for (e of entry_items) {
            if (e.ops_per_sec > max_ops) max_ops = e.ops_per_sec;
        }
        const base_ops: f64 = if (entry_items.len > 0 && entry_items[0].ops_per_sec > 0.0)
            entry_items[0].ops_per_sec
        else
            1.0;

        const bar_fmt = BarChartCell.init(_.bar_width).withPercent(false).withColor(Color.FG_CYAN);

        for (e of entry_items) {
            const s_ops = try std.fmt.allocPrint(alloc, "{d:.1}", .{ e.ops_per_sec });
            defer { unsafe { alloc.free(s_ops); } }
            const s_mean = try std.fmt.allocPrint(alloc, "{d:.2}", .{ e.mean_us });
            defer { unsafe { alloc.free(s_mean); } }
            const s_p99 = try std.fmt.allocPrint(alloc, "{d:.2}", .{ e.p99_us });
            defer { unsafe { alloc.free(s_p99); } }
            const s_spd = try std.fmt.allocPrint(alloc, "{d:.2}x", .{ e.ops_per_sec / base_ops });
            defer { unsafe { alloc.free(s_spd); } }
            const ratio = if (max_ops <= 0.0) 0.0 else e.ops_per_sec / max_ops;
            const s_bar = try bar_fmt.format(alloc, ratio);
            defer { unsafe { alloc.free(s_bar); } }

            const row: [6][]const u8 = [e.name, s_ops, s_mean, s_p99, s_spd, s_bar];
            * = try b.pushRecord(alloc, &row);
        }

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, _.style);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(1), .Right);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(2), .Right);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(3), .Right);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(4), .Right);
        try Color.BOLD.applyEntity(alloc, &tbl.cfg, Entity.row(0));
        return tbl;
    }
}

/// A single test suite result for `TestSummaryReport`.
pub struct TestSuiteResult {
    pub suite: []const u8,
    pub passed: usize,
    pub failed: usize,
    pub skipped: usize,
    pub duration_ms: u64,
}

/// Renders a test runner summary `Table` with colored `[PASS]` / `[FAIL]` badges and a totals footer row.
pub struct TestSummaryReport {
    pub suites: ManagedVec<TestSuiteResult>? = null,
    pub style: Style = Style.sharp(),

    pub static fn init(): TestSummaryReport {
        return TestSummaryReport {};
    }

    fn ensureSuites(*_, alloc: std.mem.Allocator): *ManagedVec<TestSuiteResult> {
        if (_.suites == null) {
            _.suites = ManagedVec<TestSuiteResult>.init(alloc);
        }
        return &_.suites.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.suites != null) {
            _.suites.?.deinit();
            _.suites = null;
        }
    }

    pub fn add(*_, alloc: std.mem.Allocator, res: TestSuiteResult): !*TestSummaryReport {
        try _.ensureSuites(alloc).push(res);
        return _;
    }

    pub fn withStyle(*_, s: Style): *TestSummaryReport {
        _.style = s;
        return _;
    }

    pub fn build(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const hdr: [6][]const u8 = ["Suite", "Status", "Passed", "Failed", "Skipped", "Duration"];
        * = try b.pushRecord(alloc, &hdr);

        let tot_pass: usize = 0;
        let tot_fail: usize = 0;
        let tot_skip: usize = 0;
        let tot_ms: u64 = 0;

        const suite_items: []const TestSuiteResult = if (ss := _.suites) ss.items else &.{};
        for (s of suite_items) {
            tot_pass += s.passed;
            tot_fail += s.failed;
            tot_skip += s.skipped;
            tot_ms += s.duration_ms;

            const badge = if (s.failed == 0)
                try BadgeKind.Ok.format(alloc, "PASS")
            else
                try BadgeKind.Error.format(alloc, "FAIL");
            defer { unsafe { alloc.free(badge); } }

            const sp = try std.fmt.allocPrint(alloc, "{d}", .{ s.passed });
            defer { unsafe { alloc.free(sp); } }
            const sf = try std.fmt.allocPrint(alloc, "{d}", .{ s.failed });
            defer { unsafe { alloc.free(sf); } }
            const sk = try std.fmt.allocPrint(alloc, "{d}", .{ s.skipped });
            defer { unsafe { alloc.free(sk); } }
            const sd = try displayDurationMs(alloc, s.duration_ms);
            defer { unsafe { alloc.free(sd); } }

            const row: [6][]const u8 = [s.suite, badge, sp, sf, sk, sd];
            * = try b.pushRecord(alloc, &row);
        }

        // Totals row
        const tot_badge = if (tot_fail == 0)
            try BadgeKind.Ok.format(alloc, "ALL PASS")
        else
            try BadgeKind.Error.format(alloc, "FAILED");
        defer { unsafe { alloc.free(tot_badge); } }
        const tp = try std.fmt.allocPrint(alloc, "{d}", .{ tot_pass });
        defer { unsafe { alloc.free(tp); } }
        const tf = try std.fmt.allocPrint(alloc, "{d}", .{ tot_fail });
        defer { unsafe { alloc.free(tf); } }
        const tk = try std.fmt.allocPrint(alloc, "{d}", .{ tot_skip });
        defer { unsafe { alloc.free(tk); } }
        const td = try displayDurationMs(alloc, tot_ms);
        defer { unsafe { alloc.free(td); } }

        const tot_row: [6][]const u8 = ["TOTAL", tot_badge, tp, tf, tk, td];
        * = try b.pushRecord(alloc, &tot_row);

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, _.style);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(2), .Right);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(3), .Right);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(4), .Right);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(5), .Right);
        return tbl;
    }
}

/// Buckets a slice of numeric samples into `num_bins` equal-width histogram bins and renders a `Table`.
pub struct HistogramTable {
    pub num_bins: usize = 8,
    pub bar_width: usize = 20,
    pub style: Style = Style.modern(),

    pub static fn init(num_bins: usize): HistogramTable {
        return HistogramTable {
            .num_bins = if (num_bins == 0) 1 else num_bins,
        };
    }

    pub fn withBarWidth(w: usize): HistogramTable {
        let copy = copyStruct(HistogramTable, _);
        copy.bar_width = if (w == 0) 1 else w;
        return copy;
    }

    pub fn withStyle(s: Style): HistogramTable {
        let copy = copyStruct(HistogramTable, _);
        copy.style = s;
        return copy;
    }

    pub fn build(alloc: std.mem.Allocator, samples: []const f64): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const hdr: [4][]const u8 = ["Range", "Count", "Share", "Distribution"];
        * = try b.pushRecord(alloc, &hdr);

        if (samples.len == 0) {
            let tbl = try b.build(alloc);
            errdefer tbl.deinit(alloc);
            * = try tbl.withStyle(alloc, _.style);
            return tbl;
        }

        let lo: f64 = samples[0];
        let hi: f64 = samples[0];
        for (v of samples[1..]) {
            if (v < lo) lo = v;
            if (v > hi) hi = v;
        }
        const span = if (hi > lo) hi - lo else 1.0;
        const bin_w = span / @as(f64, @floatFromInt(_.num_bins));

        let counts = try unsafe { alloc.alloc(usize, _.num_bins) };
        defer { unsafe { alloc.free(counts); } }
        @memset(counts, 0);

        for (v of samples) {
            let idx: usize = @intFromFloat(@floor((v - lo) / bin_w));
            if (idx >= _.num_bins) idx = _.num_bins - 1;
            counts[idx] += 1;
        }

        let max_cnt: usize = 1;
        for (c of counts) {
            if (c > max_cnt) max_cnt = c;
        }

        const bar_fmt = BarChartCell.init(_.bar_width).withPercent(false);
        let i: usize = 0;
        while (i < _.num_bins) {
            defer i += 1;
            const b_lo = lo + @as(f64, @floatFromInt(i)) * bin_w;
            const b_hi = b_lo + bin_w;
            const s_rng = try std.fmt.allocPrint(alloc, "[{d:.2}, {d:.2})", .{ b_lo, b_hi });
            defer { unsafe { alloc.free(s_rng); } }
            const s_cnt = try std.fmt.allocPrint(alloc, "{d}", .{ counts[i] });
            defer { unsafe { alloc.free(s_cnt); } }
            const share = (@as(f64, @floatFromInt(counts[i])) / @as(f64, @floatFromInt(samples.len))) * 100.0;
            const s_sh = try std.fmt.allocPrint(alloc, "{d:.1}%", .{ share });
            defer { unsafe { alloc.free(s_sh); } }
            const ratio = @as(f64, @floatFromInt(counts[i])) / @as(f64, @floatFromInt(max_cnt));
            const s_bar = try bar_fmt.format(alloc, ratio);
            defer { unsafe { alloc.free(s_bar); } }

            const row: [4][]const u8 = [s_rng, s_cnt, s_sh, s_bar];
            * = try b.pushRecord(alloc, &row);
        }

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, _.style);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(1), .Right);
        try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(2), .Right);
        return tbl;
    }
}
