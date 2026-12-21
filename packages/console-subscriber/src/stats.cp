// Runtime task, resource, async-op statistics & duration histograms (src/stats.rs).

const std = @import("std");
import {
    Timestamp, Duration, PollStats, TaskStats, ResourceStats, AsyncOpStats,
    DurationHistogram, Id,
} from "../../console-api/src/index.cp";
import { Attributes, AttributeUpdate } from "./attribute.cp";

/// Wake operation recorded on a task's waker.
pub enum WakeOp: u8 {
    Wake,
    WakeByRef,
    Clone,
    Drop,

    pub fn isWake(): bool {
        return _ == .Wake || _ == .WakeByRef;
    }
}

/// Anchors monotonic nanosecond timestamps to wall-clock `Timestamp`.
pub struct TimeAnchor {
    mono_ns: u64 = 0,
    sys_ts: Timestamp = Timestamp.zero(),

    pub static fn init(mono_ns: u64, sys_ts: Timestamp): TimeAnchor {
        return TimeAnchor{ mono_ns: mono_ns, sys_ts: sys_ts };
    }

    pub fn toTimestamp(instant_ns: u64): Timestamp {
        const base_ns = _.sys_ts.toNanos();
        const delta: i128 = @as(i128, instant_ns) - @as(i128, _.mono_ns);
        return Timestamp.fromNanos(base_ns + delta);
    }

    pub fn elapsedNanos(start_ns: u64, end_ns: u64): u64 {
        if (end_ns <= start_ns) return 0;
        return end_ns - start_ns;
    }
}

/// Compact HDR-style logarithmic bucket histogram for poll & scheduled durations.
pub const HIST_BUCKETS: usize = 64;

pub struct Histogram {
    counts: [HIST_BUCKETS]u64 = std.mem.zeroes([HIST_BUCKETS]u64),
    max_value: u64 = 1_000_000_000,
    total_samples: u64 = 0,
    sum_ns: u128 = 0,
    min_ns: u64 = 0,
    max_observed_ns: u64 = 0,
    high_outliers: u64 = 0,
    highest_outlier: u64? = null,

    pub static fn init(max_value_ns: u64): Histogram {
        return Histogram{
            max_value: if (max_value_ns == 0) 1 else max_value_ns,
        };
    }

    pub fn recordDuration(*_, duration_ns: u64) {
        _.total_samples += 1;
        _.sum_ns += @as(u128, duration_ns);
        if (_.total_samples == 1 || duration_ns < _.min_ns) {
            _.min_ns = duration_ns;
        }
        if (duration_ns > _.max_observed_ns) {
            _.max_observed_ns = duration_ns;
        }

        if (duration_ns > _.max_value) {
            _.high_outliers += 1;
            if (ho := _.highest_outlier) {
                if (duration_ns > ho) _.highest_outlier = duration_ns;
            } else {
                _.highest_outlier = duration_ns;
            }
            _.counts[HIST_BUCKETS - 1] += 1;
            return;
        }

        const bucket = bucketIndex(duration_ns);
        _.counts[bucket] += 1;
    }

    pub fn meanNanos(): u64 {
        if (_.total_samples == 0) return 0;
        return @intCast(_.sum_ns / @as(u128, _.total_samples));
    }

    /// Approximate percentile (0.0 ..= 100.0) from logarithmic bucket boundaries.
    pub fn percentileNanos(pct: f64): u64 {
        if (_.total_samples == 0) return 0;
        const clamped = if (pct < 0.0) 0.0 else if (pct > 100.0) 100.0 else pct;
        const target: u64 = @intFromFloat(@ceil(@as(f64, @floatFromInt(_.total_samples)) * (clamped / 100.0)));
        let acc: u64 = 0;
        for (i of 0..HIST_BUCKETS) {
            acc += _.counts[i];
            if (acc >= target) {
                const upper = bucketUpperBound(i);
                return if (upper > _.max_observed_ns) _.max_observed_ns else upper;
            }
        }
        return _.max_observed_ns;
    }

    pub fn toProto(alloc: std.mem.Allocator): DurationHistogram! {
        // Encode compact raw histogram header + non-zero buckets
        let raw: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer raw.deinit(alloc);
        const hdr = std.fmt.allocPrint(alloc, "HDR1:n={d}:min={d}:max={d}", .{
            _.total_samples, _.min_ns, _.max_observed_ns,
        })?;
        defer { unsafe { alloc.free(hdr); } }
        raw.appendSlice(alloc, hdr)?;
        return DurationHistogram{
            raw_histogram: raw.toOwnedSlice(alloc)?,
            max_value: _.max_value,
            high_outliers: _.high_outliers,
            highest_outlier: _.highest_outlier,
        };
    }
}

fn bucketIndex(v: u64): usize {
    if (v == 0) return 0;
    const lz: usize = @clz(v);
    const bit_pos: usize = 63 - lz;
    if (bit_pos >= HIST_BUCKETS) return HIST_BUCKETS - 1;
    return bit_pos;
}

fn bucketUpperBound(idx: usize): u64 {
    if (idx == 0) return 1;
    if (idx >= 63) return 0xFFFF_FFFF_FFFF_FFFF;
    return @as(u64, 1) << @intCast(idx + 1);
}

/// Mutable poll timestamps for tracking busy time and poll count.
pub struct PollStatsRecorder {
    polls: u64 = 0,
    current_polls: u64 = 0,
    first_poll_ns: u64? = null,
    last_poll_started_ns: u64? = null,
    last_poll_ended_ns: u64? = null,
    busy_time_ns: u64 = 0,
    dirty: bool = true,

    pub static fn init(): PollStatsRecorder {
        return PollStatsRecorder{};
    }

    pub fn startPoll(*_, at_ns: u64) {
        if (_.current_polls == 0) {
            if (_.first_poll_ns == null) {
                _.first_poll_ns = at_ns;
            }
            _.last_poll_started_ns = at_ns;
            _.polls += 1;
        }
        _.current_polls += 1;
        _.dirty = true;
    }

    /// End a poll and return the elapsed poll duration in nanoseconds (if the
    /// outermost poll just ended).
    pub fn endPoll(*_, at_ns: u64): u64? {
        if (_.current_polls == 0) return null;
        _.current_polls -= 1;
        if (_.current_polls == 0) {
            _.last_poll_ended_ns = at_ns;
            if (started := _.last_poll_started_ns) {
                const elapsed = if (at_ns > started) at_ns - started else 0;
                _.busy_time_ns += elapsed;
                _.dirty = true;
                return elapsed;
            }
        }
        return null;
    }

    pub fn isCurrentlyPolled(): bool {
        return _.current_polls > 0;
    }

    pub fn toProto(anchor: TimeAnchor): PollStats {
        let first_ts: Timestamp? = null;
        if (fp := _.first_poll_ns) first_ts = anchor.toTimestamp(fp);
        let started_ts: Timestamp? = null;
        if (ls := _.last_poll_started_ns) started_ts = anchor.toTimestamp(ls);
        let ended_ts: Timestamp? = null;
        if (le := _.last_poll_ended_ns) ended_ts = anchor.toTimestamp(le);
        return PollStats{
            polls: _.polls,
            first_poll: first_ts,
            last_poll_started: started_ts,
            last_poll_ended: ended_ts,
            busy_time: Duration.fromNanos(_.busy_time_ns),
        };
    }
}

/// Per-task runtime statistics recorder (src/stats.rs `TaskStats`).
pub struct TaskStatsRecorder {
    created_at_ns: u64 = 0,
    dropped_at_ns: u64? = null,
    wakes: u64 = 0,
    self_wakes: u64 = 0,
    waker_clones: u64 = 1,
    waker_drops: u64 = 0,
    last_wake_ns: u64? = null,
    scheduled_time_ns: u64 = 0,
    poll_stats: PollStatsRecorder = PollStatsRecorder.init(),
    poll_histogram: Histogram = Histogram.init(1_000_000_000),
    scheduled_histogram: Histogram = Histogram.init(1_000_000_000),
    dirty: bool = true,

    pub static fn init(created_at_ns: u64, poll_max_ns: u64, scheduled_max_ns: u64): TaskStatsRecorder {
        return TaskStatsRecorder{
            created_at_ns: created_at_ns,
            poll_histogram: Histogram.init(poll_max_ns),
            scheduled_histogram: Histogram.init(scheduled_max_ns),
            dirty: true,
        };
    }

    pub fn recordWakeOp(*_, op: WakeOp, at_ns: u64, is_self_wake: bool) {
        switch (op) {
            .Wake => {
                _.wakes += 1;
                _.waker_drops += 1;
                if (is_self_wake) _.self_wakes += 1;
                _.last_wake_ns = at_ns;
            },
            .WakeByRef => {
                _.wakes += 1;
                if (is_self_wake) _.self_wakes += 1;
                _.last_wake_ns = at_ns;
            },
            .Clone => {
                _.waker_clones += 1;
            },
            .Drop => {
                _.waker_drops += 1;
            },
        }
        _.dirty = true;
    }

    pub fn startPoll(*_, at_ns: u64) {
        if (lw := _.last_wake_ns) {
            if (!_.poll_stats.isCurrentlyPolled() && at_ns >= lw) {
                const sched_dur = at_ns - lw;
                _.scheduled_time_ns += sched_dur;
                _.scheduled_histogram.recordDuration(sched_dur);
            }
        }
        _.poll_stats.startPoll(at_ns);
        _.dirty = true;
    }

    pub fn endPoll(*_, at_ns: u64) {
        if (elapsed := _.poll_stats.endPoll(at_ns)) {
            _.poll_histogram.recordDuration(elapsed);
        }
        _.dirty = true;
    }

    pub fn dropTask(*_, at_ns: u64) {
        _.dropped_at_ns = at_ns;
        _.dirty = true;
    }

    pub fn droppedAt(): u64? {
        return _.dropped_at_ns;
    }

    pub fn isUnsent(): bool {
        return _.dirty;
    }

    pub fn takeUnsent(*_): bool {
        const was = _.dirty;
        _.dirty = false;
        return was;
    }

    pub fn toProto(anchor: TimeAnchor): TaskStats {
        let dropped_ts: Timestamp? = null;
        if (da := _.dropped_at_ns) dropped_ts = anchor.toTimestamp(da);
        let wake_ts: Timestamp? = null;
        if (lw := _.last_wake_ns) wake_ts = anchor.toTimestamp(lw);
        return TaskStats{
            created_at: anchor.toTimestamp(_.created_at_ns),
            dropped_at: dropped_ts,
            wakes: _.wakes,
            waker_clones: _.waker_clones,
            waker_drops: _.waker_drops,
            last_wake: wake_ts,
            poll_stats: _.poll_stats.toProto(anchor),
            self_wakes: _.self_wakes,
            scheduled_time: Duration.fromNanos(_.scheduled_time_ns),
        };
    }

    pub fn pollDurationHistogram(alloc: std.mem.Allocator): DurationHistogram! {
        return _.poll_histogram.toProto(alloc);
    }

    pub fn scheduledDurationHistogram(alloc: std.mem.Allocator): DurationHistogram! {
        return _.scheduled_histogram.toProto(alloc);
    }
}

/// Per-resource runtime statistics recorder (src/stats.rs `ResourceStats`).
pub struct ResourceStatsRecorder {
    created_at_ns: u64 = 0,
    dropped_at_ns: u64? = null,
    attributes: Attributes = Attributes.init(),
    inherit_child_attributes: bool = false,
    parent_id: u64? = null,
    dirty: bool = true,

    pub static fn init(created_at_ns: u64, inherit_child_attributes: bool, parent_id: u64?): ResourceStatsRecorder {
        return ResourceStatsRecorder{
            created_at_ns: created_at_ns,
            inherit_child_attributes: inherit_child_attributes,
            parent_id: parent_id,
            dirty: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.attributes.deinit(alloc);
    }

    pub fn updateAttribute(*_, alloc: std.mem.Allocator, upd: AttributeUpdate): !void {
        _.attributes.update(alloc, upd)?;
        _.dirty = true;
    }

    pub fn dropResource(*_, at_ns: u64) {
        _.dropped_at_ns = at_ns;
        _.dirty = true;
    }

    pub fn droppedAt(): u64? {
        return _.dropped_at_ns;
    }

    pub fn isUnsent(): bool {
        return _.dirty;
    }

    pub fn takeUnsent(*_): bool {
        const was = _.dirty;
        _.dirty = false;
        return was;
    }

    pub fn toProto(alloc: std.mem.Allocator, anchor: TimeAnchor): ResourceStats! {
        let dropped_ts: Timestamp? = null;
        if (da := _.dropped_at_ns) dropped_ts = anchor.toTimestamp(da);
        return ResourceStats{
            created_at: anchor.toTimestamp(_.created_at_ns),
            dropped_at: dropped_ts,
            attributes: _.attributes.toProtoList(alloc)?,
        };
    }
}

/// Per-async-op runtime statistics recorder (src/stats.rs `AsyncOpStats`).
pub struct AsyncOpStatsRecorder {
    created_at_ns: u64 = 0,
    dropped_at_ns: u64? = null,
    task_id: u64? = null,
    poll_stats: PollStatsRecorder = PollStatsRecorder.init(),
    attributes: Attributes = Attributes.init(),
    dirty: bool = true,

    pub static fn init(created_at_ns: u64): AsyncOpStatsRecorder {
        return AsyncOpStatsRecorder{
            created_at_ns: created_at_ns,
            dirty: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.attributes.deinit(alloc);
    }

    pub fn setTaskId(*_, task_id: u64) {
        _.task_id = task_id;
        _.dirty = true;
    }

    pub fn startPoll(*_, at_ns: u64) {
        _.poll_stats.startPoll(at_ns);
        _.dirty = true;
    }

    pub fn endPoll(*_, at_ns: u64) {
        * = _.poll_stats.endPoll(at_ns);
        _.dirty = true;
    }

    pub fn updateAttribute(*_, alloc: std.mem.Allocator, upd: AttributeUpdate): !void {
        _.attributes.update(alloc, upd)?;
        _.dirty = true;
    }

    pub fn dropAsyncOp(*_, at_ns: u64) {
        _.dropped_at_ns = at_ns;
        _.dirty = true;
    }

    pub fn droppedAt(): u64? {
        return _.dropped_at_ns;
    }

    pub fn isUnsent(): bool {
        return _.dirty;
    }

    pub fn takeUnsent(*_): bool {
        const was = _.dirty;
        _.dirty = false;
        return was;
    }

    pub fn toProto(alloc: std.mem.Allocator, anchor: TimeAnchor): AsyncOpStats! {
        let dropped_ts: Timestamp? = null;
        if (da := _.dropped_at_ns) dropped_ts = anchor.toTimestamp(da);
        let tid: Id? = null;
        if (t := _.task_id) tid = Id.fromU64(t);
        return AsyncOpStats{
            created_at: anchor.toTimestamp(_.created_at_ns),
            dropped_at: dropped_ts,
            task_id: tid,
            poll_stats: _.poll_stats.toProto(anchor),
            attributes: _.attributes.toProtoList(alloc)?,
        };
    }
}
