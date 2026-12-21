// ProfilerGuardBuilder, ProfilerGuard, and Criterion PProfProfiler integration.
// Mirrors crates.io/pprof src/profiler.rs and src/criterion.rs.

const std = @import("std");
import { UnresolvedFrames, Frames } from "./frames.cp";
import { Collector, DEFAULT_BUCKETS } from "./collector.cp";
import { Timer, DEFAULT_FREQUENCY_HZ, ReportTiming } from "./timer.cp";
import { SymbolResolver, FramePointerUnwinder, UnwindConfig } from "./backtrace.cp";
import { AddressValidator } from "./addr_validate.cp";
import { Report, UnresolvedReport, ReportBuilder, FlamegraphOptions } from "./report.cp";

/// Builder for configuring and starting a CPU `ProfilerGuard`.
pub struct ProfilerGuardBuilder {
    allocator: std.mem.Allocator;
    pub freq: i32;
    pub bucketCount: usize;
    blocklist: std.ArrayListUnmanaged(string);

    pub static fn init(allocator: std.mem.Allocator): ProfilerGuardBuilder {
        return ProfilerGuardBuilder{
            .allocator = allocator,
            .freq = DEFAULT_FREQUENCY_HZ,
            .bucketCount = DEFAULT_BUCKETS,
            .blocklist = std.ArrayListUnmanaged(string).empty,
        };
    }

    pub fn deinit(*_) {
        _.blocklist.deinit(_.allocator);
    }

    /// Sets sampling frequency in Hz (default 99 Hz).
    pub fn frequency(*_, freq: i32): *ProfilerGuardBuilder {
        _.freq = freq;
        return _;
    }

    /// Sets hash table bucket count for the internal Collector.
    pub fn buckets(*_, count: usize): *ProfilerGuardBuilder {
        _.bucketCount = count;
        return _;
    }

    /// Adds library/symbol prefixes to exclude during profiling.
    pub fn addBlocklist(*_, prefix: string): !*ProfilerGuardBuilder {
        try _.blocklist.append(_.allocator, prefix);
        return _;
    }

    pub fn blocklistSlice(): []const string {
        return _.blocklist.items;
    }

    /// Starts profiling and returns an active `ProfilerGuard`.
    pub fn build(startTimeNanos: i64): !ProfilerGuard {
        let timer = try Timer.init(_.freq);
        timer.start(startTimeNanos);
        let collector = try Collector.initWithBuckets(_.allocator, _.bucketCount);
        errdefer collector.deinit();
        return ProfilerGuard{
            .allocator = _.allocator,
            .collector = collector,
            .timer = timer,
            .unwinder = FramePointerUnwinder.init(UnwindConfig.default()),
            .active = true,
        };
    }
}

/// Active CPU profiling session guard that collects samples and produces Reports.
pub struct ProfilerGuard {
    allocator: std.mem.Allocator;
    pub collector: Collector;
    pub timer: Timer;
    pub unwinder: FramePointerUnwinder;
    pub active: bool;

    /// Convenience constructor matching `pprof::ProfilerGuard::new(frequency)`.
    pub static fn start(allocator: std.mem.Allocator, frequency: i32, startTimeNanos: i64): !ProfilerGuard {
        let b = ProfilerGuardBuilder.init(allocator);
        defer b.deinit();
        * = b.frequency(frequency);
        return b.build(startTimeNanos);
    }

    pub fn deinit(*_) {
        _.active = false;
        _.collector.deinit();
    }

    pub fn isActive(): bool {
        return _.active;
    }

    pub fn stop(*_, nowNanos: i64) {
        if (_.active) {
            _.timer.stop(nowNanos);
            _.active = false;
        }
    }

    /// Records a raw UnresolvedFrames sample with `count`.
    pub fn recordSample(*_, frames: UnresolvedFrames, count: isize): !void {
        if (!_.active) {
            return error.ProfilerNotRunning;
        }
        try _.collector.add(frames, count);
    }

    /// Captures and records a slice of instruction pointers using the configured unwinder.
    pub fn recordIps(
        *_,
        ips: []const usize,
        threadName: string,
        threadId: u64,
        validator: (*AddressValidator)?,
        count: isize,
    ): !void {
        if (!_.active) {
            return error.ProfilerNotRunning;
        }
        const uf = _.unwinder.captureIps(ips, threadName, threadId, validator);
        try _.collector.add(uf, count);
    }

    pub fn sampleCount(): isize {
        return _.collector.totalSamples();
    }

    /// Produces an `UnresolvedReport` snapshot at `nowNanos`.
    pub fn reportUnresolved(nowNanos: i64): !UnresolvedReport {
        const merged = try _.collector.mergeAll(_.allocator);
        return UnresolvedReport.init(_.allocator, merged, _.timer.timing(nowNanos));
    }

    /// Produces a resolved `Report` snapshot at `nowNanos` using `resolver`.
    pub fn report(nowNanos: i64, resolver: (*SymbolResolver)?): !Report {
        const merged = try _.collector.mergeAll(_.allocator);
        defer { unsafe { _.allocator.free(merged); } }
        let rb = ReportBuilder.init(_.allocator, merged, _.timer.timing(nowNanos));
        if (r := resolver) {
            * = rb.withResolver(r);
        }
        return rb.build();
    }
}

/// Output format for Criterion benchmark profiler integration (`src/criterion.rs`).
pub enum CriterionOutput {
    Flamegraph,
    Protobuf,
    Folded,
}

/// Criterion-compatible profiler wrapper managing benchmark start/stop lifecycle.
pub struct PProfProfiler {
    allocator: std.mem.Allocator;
    pub frequency: i32;
    pub output: CriterionOutput;
    pub flamegraphOptions: FlamegraphOptions;
    pub activeGuard: ProfilerGuard?;

    pub static fn init(allocator: std.mem.Allocator, frequency: i32, output: CriterionOutput): PProfProfiler {
        return PProfProfiler{
            .allocator = allocator,
            .frequency = frequency,
            .output = output,
            .flamegraphOptions = FlamegraphOptions.default(),
            .activeGuard = null,
        };
    }

    pub fn deinit(*_) {
        if (_.activeGuard != null) {
            _.activeGuard.?.deinit();
            _.activeGuard = null;
        }
    }

    pub fn startProfiling(*_, benchmarkId: string, startTimeNanos: i64): !void {
        * = benchmarkId;
        if (_.activeGuard != null) {
            return error.ProfilerRunning;
        }
        _.activeGuard = try ProfilerGuard.start(_.allocator, _.frequency, startTimeNanos);
    }

    pub fn stopProfiling(*_, nowNanos: i64, resolver: (*SymbolResolver)?): ![]u8 {
        if (_.activeGuard == null) {
            return error.ProfilerNotRunning;
        }
        defer {
            _.activeGuard.?.deinit();
            _.activeGuard = null;
        }
        _.activeGuard.?.stop(nowNanos);
        let rep = try _.activeGuard.?.report(nowNanos, resolver);
        defer rep.deinit();
        return switch (_.output) {
            .Flamegraph => rep.flamegraphSvgAlloc(_.allocator, _.flamegraphOptions),
            .Protobuf => rep.encodeProtobufAlloc(_.allocator),
            .Folded => rep.flamegraphFoldedAlloc(_.allocator, true),
        };
    }
}
