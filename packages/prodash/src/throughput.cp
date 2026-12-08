// Sliding-window throughput estimator (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration } from "./time.cp";
import { Key } from "./key.cp";
import { Step, ThroughputDisplay } from "./unit.cp";
import { ProgressValue, ProgressTask } from "./progress.cp";

pub const THROTTLE_INTERVAL_NANOS: u64 = 1_000_000_000;
pub const WINDOW_NANOS: u64 = 1_000_000_000;

/// Single (elapsed, step_delta) observation in a sliding window.
pub struct ThroughputSample {
    pub elapsed: Duration,
    pub delta: Step,
}

/// Per-key throughput tracking state with a 1-second sliding window.
pub struct ThroughputState {
    pub observed: Duration,
    pub last_value: Step,
    pub samples: List<ThroughputSample>,
    pub last_update_duration: Duration,
    pub precomputed: Step?,

    pub static fn new(value: Step, elapsed: Duration): ThroughputState {
        let samples = List<ThroughputSample>.new();
        samples.push(ThroughputSample{ elapsed: elapsed, delta: value });
        return ThroughputState{
            observed: elapsed,
            last_value: value,
            samples: samples,
            last_update_duration: elapsed,
            precomputed: null,
        };
    }

    pub fn deinit(*_) {
        _.samples.deinit();
    }

    pub fn computeThroughput(*_): Step {
        let total_ns: u64 = 0;
        for (i of 0.._.samples.len) {
            total_ns +|= _.samples.ptr[i].elapsed.nanos;
        }
        // Trim oldest samples beyond 1 second window
        let drop_count: usize = 0;
        while (drop_count < _.samples.len && total_ns > WINDOW_NANOS) {
            const cand = _.samples.ptr[drop_count].elapsed.nanos;
            if (total_ns -| cand <= WINDOW_NANOS) break;
            total_ns -|= cand;
            drop_count += 1;
        }
        if (drop_count > 0) {
            const remaining = _.samples.len - drop_count;
            let i: usize = 0;
            while (i < remaining) {
                _.samples.ptr[i] = _.samples.ptr[i + drop_count];
                i += 1;
            }
            _.samples.len = remaining;
        }
        let sum_delta: Step = 0;
        for (i of 0.._.samples.len) {
            sum_delta +|= _.samples.ptr[i].delta;
        }
        if (total_ns == 0) return 0;
        const secs = Duration.fromNanos(total_ns).asSecsF64();
        if (secs <= 0.0) return 0;
        const rate = @as(f64, @floatFromInt(sum_delta)) / secs;
        return @intFromFloat(rate);
    }

    pub fn update(*_, value: Step, elapsed: Duration): ThroughputDisplay? {
        _.observed = _.observed.saturatingAdd(elapsed);
        const delta: Step = if (value >= _.last_value) value - _.last_value else 0;
        _.samples.push(ThroughputSample{ elapsed: elapsed, delta: delta });
        _.last_value = value;
        const since_last = _.observed.saturatingSub(_.last_update_duration);
        if (since_last.nanos >= THROTTLE_INTERVAL_NANOS) {
            _.precomputed = _.computeThroughput();
            _.last_update_duration = _.observed;
        }
        return _.current();
    }

    pub fn current(): ThroughputDisplay? {
        if (tp := _.precomputed) {
            return ThroughputDisplay.perSecond(tp);
        }
        return null;
    }
}

/// Entry associating a hierarchical `Key` with its `ThroughputState`.
pub struct ThroughputEntry {
    pub key: Key,
    pub state: ThroughputState,
}

/// Computes and reconciles per-task throughput across a sorted progress snapshot.
pub struct Throughput {
    pub entries: List<ThroughputEntry>,
    pub last_timestamp_ns: u64?,
    pub elapsed: Duration?,

    pub static fn new(): Throughput {
        return Throughput{
            entries: List<ThroughputEntry>.new(),
            last_timestamp_ns: null,
            elapsed: null,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.len) {
            _.entries.ptr[i].state.deinit();
        }
        _.entries.deinit();
    }

    /// Record a new frame timestamp (in monotonic nanoseconds) and compute elapsed delta.
    pub fn updateElapsedAt(*_, now_ns: u64) {
        if (prev := _.last_timestamp_ns) {
            if (now_ns >= prev) {
                _.elapsed = Duration.fromNanos(now_ns - prev);
            } else {
                _.elapsed = Duration.zero();
            }
        } else {
            _.elapsed = null;
        }
        _.last_timestamp_ns = now_ns;
    }

    /// Set the elapsed frame duration directly (useful in deterministic tests and render loops).
    pub fn setElapsed(*_, elapsed: Duration) {
        _.elapsed = elapsed;
    }

    /// Lookup or insert state for `key`, update with `progress`, and return computed throughput.
    pub fn updateAndGet(*_, key: Key, progress: ProgressValue?): ThroughputDisplay? {
        const pv = progress ?? return null;
        const el = _.elapsed ?? return null;
        for (i of 0.._.entries.len) {
            if (_.entries.ptr[i].key.eql(key)) {
                return _.entries.ptr[i].state.update(pv.step, el);
            }
        }
        let st = ThroughputState.new(pv.step, el);
        const tp = st.current();
        _.entries.push(ThroughputEntry{ key: key, state: st });
        return tp;
    }

    /// Remove tracked entries whose keys are no longer present in `active_keys`.
    pub fn reconcileKeys(*_, active_keys: []const Key) {
        let write_idx: usize = 0;
        for (i of 0.._.entries.len) {
            let found = false;
            for (j of 0..active_keys.len) {
                if (_.entries.ptr[i].key.eql(active_keys[j])) {
                    found = true;
                    break;
                }
            }
            if (found) {
                if (write_idx != i) {
                    _.entries.ptr[write_idx] = _.entries.ptr[i];
                }
                write_idx += 1;
            } else {
                _.entries.ptr[i].state.deinit();
            }
        }
        _.entries.len = write_idx;
    }

    pub fn trackedCount(): usize {
        return _.entries.len;
    }
}
