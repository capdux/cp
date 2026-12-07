// Prometheus / OpenMetrics Gauge metrics (i64, f64, u64, constant, and scoped guard).
// Mirrors `src/metrics/gauge.rs`.

const std = @import("std");
import { PrometheusError } from "./types.cp";

/// Atomic signed 64-bit integer gauge (mirrors `metrics::gauge::Gauge<i64, AtomicI64>`).
pub struct Gauge {
    value: std.atomic.Value(i64),

    /// Create a new `Gauge` initialized to 0.
    pub static fn init(): Gauge {
        return Gauge { value: std.atomic.Value(i64).init(0) };
    }

    /// Create a new `Gauge` initialized to `initial`.
    pub static fn initWithValue(initial: i64): Gauge {
        return Gauge { value: std.atomic.Value(i64).init(initial) };
    }

    /// Increase the gauge by 1, returning the previous value.
    pub fn inc(*_): i64 {
        return _.value.fetchAdd(1, .monotonic);
    }

    /// Increase the gauge by `v`, returning the previous value.
    pub fn incBy(*_, v: i64): i64 {
        return _.value.fetchAdd(v, .monotonic);
    }

    /// Decrease the gauge by 1, returning the previous value.
    pub fn dec(*_): i64 {
        return _.value.fetchSub(1, .monotonic);
    }

    /// Decrease the gauge by `v`, returning the previous value.
    pub fn decBy(*_, v: i64): i64 {
        return _.value.fetchSub(v, .monotonic);
    }

    /// Set the gauge to `v`, returning the previous value.
    pub fn set(*_, v: i64): i64 {
        return _.value.swap(v, .monotonic);
    }

    /// Get the current gauge value.
    pub fn get(): i64 {
        return _.value.load(.monotonic);
    }

    /// Track an active scope: increments immediately and returns a `GaugeGuard` whose
    /// `deinit()` decrements the gauge.
    pub fn trackInProgress(*_): GaugeGuard {
        * = _.inc();
        return GaugeGuard { gauge: _ };
    }
}

/// Scoped RAII guard for `Gauge` (increments on creation, decrements on `deinit`).
pub struct GaugeGuard {
    gauge: *Gauge,

    pub fn deinit(*_) {
        * = _.gauge.*.dec();
    }
}

/// Atomic 64-bit floating-point gauge using lock-free CAS on IEEE-754 bits
/// (mirrors `metrics::gauge::Gauge<f64, AtomicU64>`).
pub struct FloatGauge {
    bits: std.atomic.Value(u64),

    /// Create a new `FloatGauge` initialized to `0.0`.
    pub static fn init(): FloatGauge {
        return FloatGauge {
            bits: std.atomic.Value(u64).init(@bitCast(@as(f64, 0.0))),
        };
    }

    /// Create a new `FloatGauge` initialized to `initial`.
    pub static fn initWithValue(initial: f64): FloatGauge {
        return FloatGauge {
            bits: std.atomic.Value(u64).init(@bitCast(initial)),
        };
    }

    /// Increase the gauge by `1.0`, returning the previous value.
    pub fn inc(*_): f64 {
        return _.incBy(1.0);
    }

    /// Increase the gauge by `v`, returning the previous value.
    pub fn incBy(*_, v: f64): f64 {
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

    /// Decrease the gauge by `1.0`, returning the previous value.
    pub fn dec(*_): f64 {
        return _.decBy(1.0);
    }

    /// Decrease the gauge by `v`, returning the previous value.
    pub fn decBy(*_, v: f64): f64 {
        return _.incBy(-v);
    }

    /// Set the gauge to `v`, returning the previous value.
    pub fn set(*_, v: f64): f64 {
        const next_bits: u64 = @bitCast(v);
        const prev_bits = _.bits.swap(next_bits, .monotonic);
        return @bitCast(prev_bits);
    }

    /// Read the current `f64` value.
    pub fn get(): f64 {
        return @bitCast(_.bits.load(.monotonic));
    }

    /// Set the gauge to the current Unix timestamp in seconds.
    pub fn setToUnixSeconds(*_, secs: f64): f64 {
        return _.set(secs);
    }
}

/// Atomic unsigned 64-bit integer gauge (`Gauge<u64, AtomicU64>`).
pub struct UnsignedGauge {
    value: std.atomic.Value(u64),

    pub static fn init(): UnsignedGauge {
        return UnsignedGauge { value: std.atomic.Value(u64).init(0) };
    }

    pub static fn initWithValue(initial: u64): UnsignedGauge {
        return UnsignedGauge { value: std.atomic.Value(u64).init(initial) };
    }

    pub fn inc(*_): u64 {
        return _.value.fetchAdd(1, .monotonic);
    }

    pub fn incBy(*_, v: u64): u64 {
        return _.value.fetchAdd(v, .monotonic);
    }

    pub fn dec(*_): u64 {
        return _.value.fetchSub(1, .monotonic);
    }

    pub fn decBy(*_, v: u64): u64 {
        return _.value.fetchSub(v, .monotonic);
    }

    pub fn set(*_, v: u64): u64 {
        return _.value.swap(v, .monotonic);
    }

    pub fn get(): u64 {
        return _.value.load(.monotonic);
    }
}

/// Immutable snapshot integer gauge (mirrors `metrics::gauge::ConstGauge<i64>`).
pub struct ConstGauge {
    pub value: i64,

    pub static fn init(val: i64): ConstGauge {
        return ConstGauge { value: val };
    }

    pub fn get(): i64 {
        return _.value;
    }
}

/// Immutable snapshot float gauge (mirrors `metrics::gauge::ConstGauge<f64>`).
pub struct ConstFloatGauge {
    pub value: f64,

    pub static fn init(val: f64): ConstFloatGauge {
        return ConstFloatGauge { value: val };
    }

    pub fn get(): f64 {
        return _.value;
    }
}
