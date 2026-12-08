// Profiling Report, UnresolvedReport, ReportBuilder, Flamegraph, and Google pprof protobuf export.
// Reuses Profile, Sample, Location, Line, PprofFunction, Label, ValueType from packages/pprof-format.
// Mirrors crates.io/pprof src/report.rs.

const std = @import("std");
import {
    Profile,
    Sample,
    Location,
    Line,
    PprofFunction,
    Label,
    ValueType,
} from "../../pprof-format/src/index.cp";
import { Symbol, UnresolvedFrames, Frames } from "./frames.cp";
import { Entry } from "./collector.cp";
import { ReportTiming } from "./timer.cp";
import { SymbolResolver } from "./backtrace.cp";

/// A resolved sample entry associating a stack trace with its sample count.
pub struct ResolvedSample {
    pub frames: Frames;
    pub count: isize;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.frames.deinit(allocator);
    }
}

/// Top-function summary entry for quick textual/programmatic inspection.
pub struct FunctionStat {
    pub name: string;
    pub selfSamples: isize;
    pub totalSamples: isize;
}

/// Options controlling SVG flamegraph rendering.
pub struct FlamegraphOptions {
    pub title: string;
    pub imageWidth: usize;
    pub frameHeight: usize;
    pub minWidthPct: f64;
    pub includeThreadName: bool;

    pub static fn default(): FlamegraphOptions {
        return FlamegraphOptions{
            .title = "Flame Graph",
            .imageWidth = 1200,
            .frameHeight = 16,
            .minWidthPct = 0.1,
            .includeThreadName = true,
        };
    }
}

/// Unresolved profiling report holding raw IP stacks prior to symbolization.
pub struct UnresolvedReport {
    allocator: std.mem.Allocator;
    pub entries: []Entry;
    pub timing: ReportTiming;

    pub static fn init(allocator: std.mem.Allocator, entries: []Entry, timing: ReportTiming): UnresolvedReport {
        return UnresolvedReport{
            .allocator = allocator,
            .entries = entries,
            .timing = timing,
        };
    }

    pub fn deinit(*_) {
        _.allocator.free(_.entries);
    }

    pub fn totalSamples(): isize {
        let total: isize = 0;
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            total += _.entries[i].count;
        }
        return total;
    }

    /// Resolves all raw instruction pointers using `resolver` into a symbolized `Report`.
    pub fn resolve(allocator: std.mem.Allocator, resolver: *SymbolResolver): !Report {
        let report = Report.init(allocator, _.timing);
        errdefer report.deinit();
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const e = _.entries[i];
            if (e.count <= 0) {
                continue;
            }
            let frames = try resolver.resolveFrames(allocator, e.item);
            defer frames.deinit(allocator);
            try report.addSample(frames, e.count);
        }
        return report;
    }
}

/// Builder for constructing a resolved `Report` with optional frames post-processing.
pub struct ReportBuilder {
    allocator: std.mem.Allocator;
    entries: []const Entry;
    timing: ReportTiming;
    resolver: (*SymbolResolver)?;
    postProcessor: (fn (*Frames) void)?;

    pub static fn init(allocator: std.mem.Allocator, entries: []const Entry, timing: ReportTiming): ReportBuilder {
        return ReportBuilder{
            .allocator = allocator,
            .entries = entries,
            .timing = timing,
            .resolver = null,
            .postProcessor = null,
        };
    }

    pub fn withResolver(*_, resolver: *SymbolResolver): *ReportBuilder {
        _.resolver = resolver;
        return _;
    }

    pub fn framesPostProcessor(*_, func: fn (*Frames) void): *ReportBuilder {
        _.postProcessor = func;
        return _;
    }

    pub fn build(): !Report {
        let report = Report.init(_.allocator, _.timing);
        errdefer report.deinit();
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const e = _.entries[i];
            if (e.count <= 0) {
                continue;
            }
            let frames: Frames = undefined;
            if (res := _.resolver) {
                frames = try res.resolveFrames(_.allocator, e.item);
            } else {
                frames = Frames.init(e.item.threadNameStr(), e.item.threadId);
                let k: usize = 0;
                while (k < e.item.depth) : (k += 1) {
                    try frames.pushSymbol(_.allocator, Symbol.unknown(e.item.frames[k].ip));
                }
            }
            if (pp := _.postProcessor) {
                pp(&frames);
            }
            defer frames.deinit(_.allocator);
            try report.addSample(frames, e.count);
        }
        return report;
    }
}

/// Symbolized CPU profiling report supporting folded stacks, SVG flamegraphs, and Google pprof protobuf.
pub struct Report {
    allocator: std.mem.Allocator;
    pub data: std.ArrayListUnmanaged(ResolvedSample);
    pub timing: ReportTiming;

    pub static fn init(allocator: std.mem.Allocator, timing: ReportTiming): Report {
        return Report{
            .allocator = allocator,
            .data = std.ArrayListUnmanaged(ResolvedSample).empty,
            .timing = timing,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.data.items.len) : (i += 1) {
            _.data.items[i].deinit(_.allocator);
        }
        _.data.deinit(_.allocator);
    }

    /// Merges a resolved stack sample into the report (cloning `frames` if new).
    pub fn addSample(*_, frames: Frames, count: isize): !void {
        if (count <= 0) {
            return;
        }
        let i: usize = 0;
        while (i < _.data.items.len) : (i += 1) {
            if (_.data.items[i].frames.eql(frames)) {
                _.data.items[i].count += count;
                return;
            }
        }
        const cloned = try frames.clone(_.allocator);
        try _.data.append(_.allocator, ResolvedSample{
            .frames = cloned,
            .count = count,
        });
    }

    pub fn uniqueStacks(): usize {
        return _.data.items.len;
    }

    pub fn totalSamples(): isize {
        let total: isize = 0;
        let i: usize = 0;
        while (i < _.data.items.len) : (i += 1) {
            total += _.data.items[i].count;
        }
        return total;
    }

    /// Exports this report into a Google pprof `Profile` protobuf object (from `packages/pprof-format`).
    pub fn pprof(allocator: std.mem.Allocator): !Profile {
        let profile = try Profile.init(allocator);
        errdefer profile.deinit();

        const samplesIdx = try profile.string_table.dedup("samples");
        const countIdx = try profile.string_table.dedup("count");
        const cpuIdx = try profile.string_table.dedup("cpu");
        const nanosIdx = try profile.string_table.dedup("nanoseconds");
        const threadKeyIdx = try profile.string_table.dedup("thread_name");

        try profile.sample_type.append(allocator, ValueType.init(samplesIdx, countIdx));
        try profile.sample_type.append(allocator, ValueType.init(cpuIdx, nanosIdx));

        profile.time_nanos = _.timing.startTimeNanos;
        profile.duration_nanos = _.timing.durationNanos;
        profile.period_type = ValueType.init(cpuIdx, nanosIdx);
        profile.period = _.timing.periodNanos();

        const periodNs = if (_.timing.periodNanos() > 0) _.timing.periodNanos() else 10000000;

        let nextFuncId: u64 = 1;
        let nextLocId: u64 = 1;

        let i: usize = 0;
        while (i < _.data.items.len) : (i += 1) {
            const entry = _.data.items[i];
            let sample = Sample.init();
            errdefer sample.deinit(allocator);

            let j: usize = 0;
            while (j < entry.frames.symbols.items.len) : (j += 1) {
                const sym = entry.frames.symbols.items[j];
                const nameIdx = try profile.string_table.dedup(sym.displayName());
                const fileIdx: i64 = if (fnm := sym.filename) try profile.string_table.dedup(fnm) else 0;

                // Find or insert PprofFunction
                let funcId: u64 = 0;
                let fi: usize = 0;
                while (fi < profile.function.items.len) : (fi += 1) {
                    const pf = profile.function.items[fi];
                    if (pf.name == nameIdx and pf.filename == fileIdx) {
                        funcId = pf.id;
                        break;
                    }
                }
                if (funcId == 0) {
                    funcId = nextFuncId;
                    nextFuncId += 1;
                    try profile.function.append(allocator, PprofFunction{
                        .id = funcId,
                        .name = nameIdx,
                        .system_name = nameIdx,
                        .filename = fileIdx,
                        .start_line = if (ln := sym.lineno) @as(i64, ln) else 0,
                    });
                }

                // Find or insert Location by address + function_id
                let locId: u64 = 0;
                let li: usize = 0;
                while (li < profile.location.items.len) : (li += 1) {
                    const pl = profile.location.items[li];
                    if (pl.address == @as(u64, sym.addr) and pl.line.items.len > 0 and pl.line.items[0].function_id == funcId) {
                        locId = pl.id;
                        break;
                    }
                }
                if (locId == 0) {
                    locId = nextLocId;
                    nextLocId += 1;
                    let loc = Location.init(locId, 0, @as(u64, sym.addr));
                    errdefer loc.deinit(allocator);
                    try loc.line.append(allocator, Line.init(funcId, if (ln := sym.lineno) @as(i64, ln) else 0, 0));
                    try profile.location.append(allocator, loc);
                }
                try sample.location_id.append(allocator, locId);
            }

            try sample.value.append(allocator, @as(i64, entry.count));
            try sample.value.append(allocator, @as(i64, entry.count) * periodNs);

            const tname = entry.frames.threadNameStr();
            if (tname.len > 0) {
                const tvalIdx = try profile.string_table.dedup(tname);
                try sample.label.append(allocator, Label.strLabel(threadKeyIdx, tvalIdx));
            }
            try profile.sample.append(allocator, sample);
        }

        return profile;
    }

    /// Encodes this report directly to Google pprof protobuf binary bytes.
    pub fn encodeProtobufAlloc(allocator: std.mem.Allocator): ![]u8 {
        let profile = try _.pprof(allocator);
        defer profile.deinit();
        return profile.encode(allocator);
    }

    /// Renders folded stack lines (`thread;fn_root;...;fn_leaf count\n`) for flamegraph tools.
    pub fn flamegraphFoldedAlloc(allocator: std.mem.Allocator, includeThread: bool): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let numBuf: [64]u8 = undefined;
        let i: usize = 0;
        while (i < _.data.items.len) : (i += 1) {
            const entry = _.data.items[i];
            const stack = try entry.frames.formatFoldedAlloc(allocator, includeThread);
            defer allocator.free(stack);
            try out.appendSlice(allocator, stack);
            const suffix = std.fmt.bufPrint(&numBuf, " {d}\n", .{entry.count}) catch " 1\n";
            try out.appendSlice(allocator, suffix);
        }
        return out.toOwnedSlice(allocator);
    }

    /// Renders a standalone SVG flamegraph representing the collected stacks.
    pub fn flamegraphSvgAlloc(allocator: std.mem.Allocator, opts: FlamegraphOptions): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        const total = _.totalSamples();
        let maxDepth: usize = 1;
        let i: usize = 0;
        while (i < _.data.items.len) : (i += 1) {
            const d = _.data.items[i].frames.depth() + (if (opts.includeThreadName) @as(usize, 1) else @as(usize, 0));
            if (d > maxDepth) {
                maxDepth = d;
            }
        }
        const height = (maxDepth + 3) * opts.frameHeight + 40;
        let hdrBuf: [512]u8 = undefined;
        const header = std.fmt.bufPrint(
            &hdrBuf,
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{d}\" height=\"{d}\" viewBox=\"0 0 {d} {d}\">\n<rect width=\"100%\" height=\"100%\" fill=\"#fafafa\"/>\n<text x=\"20\" y=\"24\" font-family=\"monospace\" font-size=\"16\" font-weight=\"bold\">{s} ({d} samples)</text>\n",
            .{ opts.imageWidth, height, opts.imageWidth, height, opts.title, total },
        ) catch "<svg>\n";
        try out.appendSlice(allocator, header);

        if (total > 0) {
            const usableW: f64 = @as(f64, @floatFromInt(opts.imageWidth)) - 20.0;
            let curX: f64 = 10.0;
            let si: usize = 0;
            while (si < _.data.items.len) : (si += 1) {
                const entry = _.data.items[si];
                const frac: f64 = @as(f64, @floatFromInt(entry.count)) / @as(f64, @floatFromInt(total));
                const rectW = frac * usableW;
                if (frac * 100.0 >= opts.minWidthPct) {
                    const depth = entry.frames.symbols.items.len;
                    let level: usize = 0;
                    while (level < depth) : (level += 1) {
                        const sym = entry.frames.symbols.items[depth - 1 - level];
                        const y = height - 20 - (level + 1) * opts.frameHeight;
                        let rbuf: [512]u8 = undefined;
                        const rectStr = std.fmt.bufPrint(
                            &rbuf,
                            "<g><title>{s} ({d} samples)</title><rect x=\"{d:.1}\" y=\"{d}\" width=\"{d:.1}\" height=\"{d}\" fill=\"#e87d3e\" stroke=\"#fff\"/><text x=\"{d:.1}\" y=\"{d}\" font-family=\"monospace\" font-size=\"11\">{s}</text></g>\n",
                            .{ sym.displayName(), entry.count, curX, y, rectW, opts.frameHeight - 1, curX + 3.0, y + opts.frameHeight - 4, sym.displayName() },
                        ) catch "";
                        try out.appendSlice(allocator, rectStr);
                    }
                }
                curX += rectW;
            }
        }
        try out.appendSlice(allocator, "</svg>\n");
        return out.toOwnedSlice(allocator);
    }

    /// Computes per-function self and total sample counts sorted by selfSamples descending.
    pub fn topFunctionsAlloc(allocator: std.mem.Allocator): ![]FunctionStat {
        let stats = std.ArrayListUnmanaged(FunctionStat).empty;
        errdefer stats.deinit(allocator);

        let i: usize = 0;
        while (i < _.data.items.len) : (i += 1) {
            const entry = _.data.items[i];
            let j: usize = 0;
            while (j < entry.frames.symbols.items.len) : (j += 1) {
                const name = entry.frames.symbols.items[j].displayName();
                const isSelf = (j == 0);
                let found = false;
                let k: usize = 0;
                while (k < stats.items.len) : (k += 1) {
                    if (std.mem.eql(u8, stats.items[k].name, name)) {
                        if (isSelf) {
                            stats.items[k].selfSamples += entry.count;
                        }
                        stats.items[k].totalSamples += entry.count;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    try stats.append(allocator, FunctionStat{
                        .name = name,
                        .selfSamples = if (isSelf) entry.count else 0,
                        .totalSamples = entry.count,
                    });
                }
            }
        }

        // Sort descending by selfSamples, then totalSamples
        let a: usize = 1;
        while (a < stats.items.len) : (a += 1) {
            const key = stats.items[a];
            let b = a;
            while (b > 0 and (stats.items[b - 1].selfSamples < key.selfSamples or
                (stats.items[b - 1].selfSamples == key.selfSamples and stats.items[b - 1].totalSamples < key.totalSamples)))
            {
                stats.items[b] = stats.items[b - 1];
                b -= 1;
            }
            stats.items[b] = key;
        }
        return stats.toOwnedSlice(allocator);
    }
}
