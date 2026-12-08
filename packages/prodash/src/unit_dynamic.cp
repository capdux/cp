// Dynamic unit formatting, ETA estimation, and progress bar styles (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration } from "./time.cp";
import { Step, DisplayMode, ThroughputDisplay, appendSlice, appendUint, appendFloat1, formatDuration } from "./unit.cp";

/// Custom formatting callback signature mirroring `prodash::unit::DisplayValue`.
pub type CustomValueFormatter = fn(out: *List<u8>, value: Step, upper_bound: Step?);

/// Dynamic unit that delegates value formatting to a user-provided callback.
pub struct DynamicUnit {
    pub formatter: CustomValueFormatter,
    pub mode: DisplayMode,
    pub label: []const u8,

    pub static fn create(formatter: CustomValueFormatter, label: []const u8): DynamicUnit {
        return DynamicUnit{
            formatter: formatter,
            mode: DisplayMode.none(),
            label: label,
        };
    }

    pub static fn withMode(formatter: CustomValueFormatter, label: []const u8, mode: DisplayMode): DynamicUnit {
        return DynamicUnit{
            formatter: formatter,
            mode: mode,
            label: label,
        };
    }

    pub fn format(out: *List<u8>, value: Step, upper_bound: Step?, tp: ThroughputDisplay?) {
        _.formatter(out, value, upper_bound);
        if (_.label.len > 0) {
            appendSlice(out, " ");
            appendSlice(out, _.label);
        }
        if (_.mode.hasPercentage()) {
            if (ub := upper_bound) {
                if (ub > 0) {
                    const pct: usize = (if (value > ub) ub else value) * 100 / ub;
                    appendSlice(out, " [");
                    appendUint(out, pct);
                    appendSlice(out, "%]");
                }
            }
        }
        if (_.mode.hasThroughput()) {
            if (t := tp) {
                const secs = t.timespan.asSecsF64();
                if (secs > 0.0) {
                    const per_sec: usize = @intFromFloat(@as(f64, @floatFromInt(t.value_change_in_timespan)) / secs);
                    appendSlice(out, " (");
                    appendUint(out, per_sec);
                    appendSlice(out, "/s)");
                }
            }
        }
    }
}

/// Exponentially smoothed ETA calculator for progress bars.
pub struct EtaEstimator {
    pub alpha: f64,
    pub smoothed_rate: f64,
    pub has_sample: bool,

    pub static fn new(alpha: f64): EtaEstimator {
        const clamped = if (alpha <= 0.0) 0.1 else if (alpha > 1.0) 1.0 else alpha;
        return EtaEstimator{
            alpha: clamped,
            smoothed_rate: 0.0,
            has_sample: false,
        };
    }

    pub static fn default(): EtaEstimator {
        return EtaEstimator.new(0.3);
    }

    /// Observe `delta_steps` completed over `elapsed` and update the smoothed rate (steps/sec).
    pub fn observe(*_, delta_steps: Step, elapsed: Duration) {
        const secs = elapsed.asSecsF64();
        if (secs <= 0.0) return;
        const instant_rate = @as(f64, @floatFromInt(delta_steps)) / secs;
        if (!_.has_sample) {
            _.smoothed_rate = instant_rate;
            _.has_sample = true;
        } else {
            _.smoothed_rate = _.alpha * instant_rate + (1.0 - _.alpha) * _.smoothed_rate;
        }
    }

    /// Estimate remaining `Duration` for `remaining_steps`, or null if rate is zero/unknown.
    pub fn estimate(remaining_steps: Step): Duration? {
        if (!_.has_sample || _.smoothed_rate <= 0.0) return null;
        if (remaining_steps == 0) return Duration.zero();
        const secs = @as(f64, @floatFromInt(remaining_steps)) / _.smoothed_rate;
        return Duration.fromSecsF64(secs);
    }

    /// Format the estimated remaining duration into `out` (or `"--"` if unavailable).
    pub fn formatEta(remaining_steps: Step, out: *List<u8>) {
        if (d := _.estimate(remaining_steps)) {
            formatDuration(out, d);
        } else {
            appendSlice(out, "--");
        }
    }

    pub fn currentRate(): f64 {
        return _.smoothed_rate;
    }

    pub fn reset(*_) {
        _.smoothed_rate = 0.0;
        _.has_sample = false;
    }
}

/// Customizable glyph set for progress bar rendering.
pub struct BarStyle {
    pub left_cap: u8,
    pub right_cap: u8,
    pub filled: u8,
    pub head: u8,
    pub empty: u8,

    pub static fn ascii(): BarStyle {
        return BarStyle{ left_cap: '[', right_cap: ']', filled: '#', head: '>', empty: '-' };
    }

    pub static fn equals(): BarStyle {
        return BarStyle{ left_cap: '[', right_cap: ']', filled: '=', head: '>', empty: ' ' };
    }

    pub static fn dots(): BarStyle {
        return BarStyle{ left_cap: '(', right_cap: ')', filled: '*', head: 'o', empty: '.' };
    }

    pub fn render(out: *List<u8>, fraction: f32, width: usize) {
        const clamped: f32 = if (fraction < 0.0) 0.0 else if (fraction > 1.0) 1.0 else fraction;
        const fill_n: usize = @intFromFloat(clamped * @as(f32, @floatFromInt(width)));
        out.push(_.left_cap);
        for (i of 0..width) {
            if (i < fill_n) {
                out.push(_.filled);
            } else if (i == fill_n && fill_n < width) {
                out.push(_.head);
            } else {
                out.push(_.empty);
            }
        }
        out.push(_.right_cap);
    }
}

/// Format a percentage with 1 decimal place (e.g. `42.5%`).
pub fn formatPrecisePercentage(out: *List<u8>, value: Step, upper_bound: Step) {
    if (upper_bound == 0) {
        appendSlice(out, "0.0%");
        return;
    }
    const clamped = if (value > upper_bound) upper_bound else value;
    const pct = (@as(f64, @floatFromInt(clamped)) * 100.0) / @as(f64, @floatFromInt(upper_bound));
    appendFloat1(out, pct);
    out.push('%');
}
