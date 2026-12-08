// packages/inferno/src/collapse/guess.cp
// Auto-detecting collapser that probes input against all built-in profilers,
// mirroring `inferno::collapse::guess`.

const std = @import("std");
import { DEFAULT_NTHREADS, LineReader } from "./common.cp";
import { DtraceFolder, DtraceOptions } from "./dtrace.cp";
import { PerfFolder, PerfOptions } from "./perf.cp";
import { SampleFolder } from "./sample.cp";
import { VtuneFolder } from "./vtune.cp";
import { VsprofFolder } from "./vsprof.cp";
import { GhcprofFolder } from "./ghcprof.cp";
import { XctraceFolder } from "./xctrace.cp";

const LINES_PER_ITERATION: usize = 10;

/// Detected profiler format returned by `GuessFolder.detectFormat`.
pub enum DetectedFormat {
    Perf,
    Dtrace,
    Sample,
    Vtune,
    Vsprof,
    Ghcprof,
    Xctrace,
    Unknown,
}

/// `guess` folder configuration options.
pub struct GuessOptions {
    pub nthreads: usize = DEFAULT_NTHREADS,

    pub static fn defaultOptions(): GuessOptions {
        return GuessOptions {};
    }
}

/// A collapser that automatically detects the input profiler format and delegates to it.
pub struct GuessFolder {
    pub alloc: std.mem.Allocator,
    pub opt: GuessOptions,

    pub static fn init(alloc: std.mem.Allocator): GuessFolder {
        return GuessFolder.fromOptions(alloc, GuessOptions.defaultOptions());
    }

    pub static fn fromOptions(alloc: std.mem.Allocator, opt: GuessOptions): GuessFolder {
        return GuessFolder {
            alloc: alloc,
            opt: opt,
        };
    }

    /// Detect which profiler format `input` corresponds to.
    pub fn detectFormat(input: []const u8): DetectedFormat {
        let perf = PerfFolder.fromOptions(_.alloc, PerfOptions { nthreads: _.opt.nthreads });
        defer perf.deinit();
        let dtrace = DtraceFolder.fromOptions(_.alloc, DtraceOptions { nthreads: _.opt.nthreads });
        defer dtrace.deinit();
        let sample = SampleFolder.init(_.alloc);
        defer sample.deinit();
        let vtune = VtuneFolder.init(_.alloc);
        defer vtune.deinit();
        let vsprof = VsprofFolder.init(_.alloc);
        defer vsprof.deinit();
        let ghcprof = GhcprofFolder.init(_.alloc);
        defer ghcprof.deinit();
        let xctrace = XctraceFolder.init(_.alloc);
        defer xctrace.deinit();

        let not_applicable: [7]bool = [false, false, false, false, false, false, false];
        let reader = LineReader.init(input);
        let prefix_len: usize = 0;

        while (true) {
            let eof = false;
            let k: usize = 0;
            while (k < LINES_PER_ITERATION) : (k += 1) {
                if (line := reader.readLineWithNewline()) {
                    prefix_len += line.len;
                } else {
                    eof = true;
                    break;
                }
            }

            const sample_slice = input[0..prefix_len];

            if (!not_applicable[0]) {
                if (res := perf.isApplicable(sample_slice)) {
                    if (res) return DetectedFormat.Perf;
                    not_applicable[0] = true;
                }
            }
            if (!not_applicable[1]) {
                if (res := dtrace.isApplicable(sample_slice)) {
                    if (res) return DetectedFormat.Dtrace;
                    not_applicable[1] = true;
                }
            }
            if (!not_applicable[2]) {
                if (res := sample.isApplicable(sample_slice)) {
                    if (res) return DetectedFormat.Sample;
                    not_applicable[2] = true;
                }
            }
            if (!not_applicable[3]) {
                if (res := vtune.isApplicable(sample_slice)) {
                    if (res) return DetectedFormat.Vtune;
                    not_applicable[3] = true;
                }
            }
            if (!not_applicable[4]) {
                if (res := vsprof.isApplicable(sample_slice)) {
                    if (res) return DetectedFormat.Vsprof;
                    not_applicable[4] = true;
                }
            }
            if (!not_applicable[5]) {
                if (res := ghcprof.isApplicable(sample_slice)) {
                    if (res) return DetectedFormat.Ghcprof;
                    not_applicable[5] = true;
                }
            }
            if (!not_applicable[6]) {
                if (res := xctrace.isApplicable(sample_slice)) {
                    if (res) return DetectedFormat.Xctrace;
                    not_applicable[6] = true;
                }
            }

            if (eof) break;
        }

        return DetectedFormat.Unknown;
    }

    /// Auto-detect format and collapse `input` into folded stacks appended to `out`.
    pub fn collapse(*_, input: []const u8, out: *std.ArrayListUnmanaged(u8))! {
        const fmt = _.detectFormat(input);
        if (fmt == DetectedFormat.Perf) {
            let folder = PerfFolder.fromOptions(_.alloc, PerfOptions { nthreads: _.opt.nthreads });
            defer folder.deinit();
            try folder.collapse(input, out);
        } else if (fmt == DetectedFormat.Dtrace) {
            let folder = DtraceFolder.fromOptions(_.alloc, DtraceOptions { nthreads: _.opt.nthreads });
            defer folder.deinit();
            try folder.collapse(input, out);
        } else if (fmt == DetectedFormat.Sample) {
            let folder = SampleFolder.init(_.alloc);
            defer folder.deinit();
            try folder.collapse(input, out);
        } else if (fmt == DetectedFormat.Vtune) {
            let folder = VtuneFolder.init(_.alloc);
            defer folder.deinit();
            try folder.collapse(input, out);
        } else if (fmt == DetectedFormat.Vsprof) {
            let folder = VsprofFolder.init(_.alloc);
            defer folder.deinit();
            try folder.collapse(input, out);
        } else if (fmt == DetectedFormat.Ghcprof) {
            let folder = GhcprofFolder.init(_.alloc);
            defer folder.deinit();
            try folder.collapse(input, out);
        } else if (fmt == DetectedFormat.Xctrace) {
            let folder = XctraceFolder.init(_.alloc);
            defer folder.deinit();
            try folder.collapse(input, out);
        }
    }
}
