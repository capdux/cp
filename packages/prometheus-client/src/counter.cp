// Prometheus / OpenMetrics Counter metrics (integer, float, constant, and exemplar-enabled).
// Mirrors `src/metrics/counter.rs` and `CounterWithExemplar` in `src/metrics/exemplar.rs`.

const std = @import("std");
import { Exemplar } from "./exemplar.cp";
import { LabelPair, PrometheusError, Timestamp } from "./types.cp";

/// Atomic monotonically increasing `u64` counter (mirrors `metrics::counter::Counter<u64>`).
pub struct Counter {
    value: std.atomic.Value(u64),
    created: Timestamp?,

    /// Create a new `Counter` initialized to 0.
    pub static fn init(): Counter {
        return Counter {
            value: std.atomic.Value(u64).init(0),
            created: null,
        };
    }

    /// Create a new `Counter` initialized to 0 with an explicit creation timestamp.
    pub static fn initWithCreated(ts: Timestamp): Counter {
        return Counter {
            value: std.atomic.Value(u64).init(0),
            created: ts,
        };
    }

    /// Create a new `Counter` initialized to a starting value `initial`.
    pub static fn initWithValue(initial: u64): Counter {
        return Counter {
            value: std.atomic.Value(u64).init(initial),
            created: null,
        };
    }

    /// Increase the counter by 1, returning the previous value.
    pub fn inc(*_): u64 {
        return _.value.fetchAdd(1, .monotonic);
    }

    /// Increase the counter by `v`, returning the previous value.
    pub fn incBy(*_, v: u64): u64 {
        return _.value.fetchAdd(v, .monotonic);
    }

    /// Read the current counter value.
    pub fn get(): u64 {
        return _.value.load(.monotonic);
    }

    /// Read the optional OpenMetrics `_created` timestamp.
    pub fn createdTimestamp(): Timestamp? {
        return _.created;
    }

    /// Set the optional OpenMetrics `_created` timestamp.
    pub fn setCreated(*_, ts: Timestamp) {
        _.created = ts;
    }

    /// Reset the counter to 0 (useful in tests or controlled restarts).
    pub fn reset(*_) {
        _.value.store(0, .monotonic);
    }
}

/// Atomic monotonically increasing `f64` counter using lock-free CAS on IEEE-754 bits
/// (mirrors `metrics::counter::Counter<f64, AtomicU64>`).
pub struct FloatCounter {
    bits: std.atomic.Value(u64),
    created: Timestamp?,

    /// Create a new `FloatCounter` initialized to `0.0`.
    pub static fn init(): FloatCounter {
        return FloatCounter {
            bits: std.atomic.Value(u64).init(@bitCast(@as(f64, 0.0))),
            created: null,
        };
    }

    /// Create a new `FloatCounter` with an explicit creation timestamp.
    pub static fn initWithCreated(ts: Timestamp): FloatCounter {
        return FloatCounter {
            bits: std.atomic.Value(u64).init(@bitCast(@as(f64, 0.0))),
            created: ts,
        };
    }

    /// Create a new `FloatCounter` initialized to `initial`.
    pub static fn initWithValue(initial: f64): FloatCounter {
        return FloatCounter {
            bits: std.atomic.Value(u64).init(@bitCast(initial)),
            created: null,
        };
    }

    /// Increase the counter by `1.0`, returning the previous value.
    pub fn inc(*_): f64 {
        return _.incBy(1.0) catch _.get();
    }

    /// Increase the counter by `v` (must be >= 0.0 and not NaN), returning the previous value.
    pub fn incBy(*_, v: f64): f64 ! PrometheusError {
        if (std.math.isNan(v) || v < 0.0) {
            return PrometheusError.NegativeIncrement;
        }
        let cur_bits = _.bits.load(.monotonic);
        while (true) {
            const cur_val: f64 = @bitCast(cur_bits);
            const next_val: f64 = cur_val + v;
            const next_bits: u64 = @bitCast(next_val);
            if (prev := _.bits.cmpxchgWeak(cur_bits, next_bits, .monotonic, .monotonic)) {
                cur_bits = prev;
            } else {
                return cur_val;
            }
        }
    }

    /// Read the current `f64` counter value.
    pub fn get(): f64 {
        return @bitCast(_.bits.load(.monotonic));
    }

    /// Read the optional OpenMetrics `_created` timestamp.
    pub fn createdTimestamp(): Timestamp? {
        return _.created;
    }

    /// Set the optional OpenMetrics `_created` timestamp.
    pub fn setCreated(*_, ts: Timestamp) {
        _.created = ts;
    }

    /// Reset the counter to `0.0`.
    pub fn reset(*_) {
        _.bits.store(@bitCast(@as(f64, 0.0)), .monotonic);
    }
}

/// Immutable snapshot counter (mirrors `metrics::counter::ConstCounter<u64>`).
pub struct ConstCounter {
    pub value: u64,
    pub created: Timestamp?,

    pub static fn init(val: u64): ConstCounter {
        return ConstCounter { value: val, created: null };
    }

    pub static fn initWithCreated(val: u64, ts: Timestamp): ConstCounter {
        return ConstCounter { value: val, created: ts };
    }

    pub fn get(): u64 {
        return _.value;
    }
}

/// Immutable snapshot float counter (mirrors `metrics::counter::ConstCounter<f64>`).
pub struct ConstFloatCounter {
    pub value: f64,
    pub created: Timestamp?,

    pub static fn init(val: f64): ConstFloatCounter {
        return ConstFloatCounter { value: val, created: null };
    }

    pub fn get(): f64 {
        return _.value;
    }
}

/// Counter paired with an optional latest OpenMetrics `Exemplar`
/// (mirrors `metrics::exemplar::CounterWithExemplar`).
pub struct CounterWithExemplar {
    counter: Counter,
    exemplar: Exemplar?,

    pub static fn init(): CounterWithExemplar {
        return CounterWithExemplar {
            counter: Counter.init(),
            exemplar: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ex := _.exemplar) {
            let owned = ex;
            owned.deinit(alloc);
            _.exemplar = null;
        }
    }

    /// Increment by 1, optionally attaching an exemplar with `labels`.
    pub fn inc(
        *_,
        alloc: std.mem.Allocator,
        labels: ([]const LabelPair)?,
    ): u64 ! PrometheusError {
        return _.incBy(alloc, 1, labels, null);
    }

    /// Increment by `v`, optionally attaching an exemplar with `labels` and `ts`.
    pub fn incBy(
        *_,
        alloc: std.mem.Allocator,
        v: u64,
        labels: ([]const LabelPair)?,
        ts: Timestamp?,
    ): u64 ! PrometheusError {
        const prev = _.counter.incBy(v);
        if (lbls := labels) {
            const new_ex = try Exemplar.init(alloc, lbls, @floatFromInt(v), ts);
            if (old := _.exemplar) {
                let owned = old;
                owned.deinit(alloc);
            }
            _.exemplar = new_ex;
        }
        return prev;
    }

    /// Return the current counter value.
    pub fn get(): u64 {
        return _.counter.get();
    }

    /// Return the latest exemplar if present.
    pub fn getExemplar(*_): (*const Exemplar)? {
        if (_.exemplar != null) {
            return &_.exemplar.?;
        }
        return null;
    }

    /// Return the optional creation timestamp.
    pub fn createdTimestamp(): Timestamp? {
        return _.counter.createdTimestamp();
    }
}
