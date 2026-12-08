// Progress units and display formatting (crates.io/prodash@31.0.1)
const std = @import("std");
import { List } from "./list.cp";
import { Duration } from "./time.cp";

pub type Step = usize;

/// Throughput sample over a measured timespan.
pub struct ThroughputDisplay {
    pub value_change_in_timespan: Step,
    pub timespan: Duration,

    pub static fn perSecond(steps: Step): ThroughputDisplay {
        return ThroughputDisplay{
            value_change_in_timespan: steps,
            timespan: Duration.fromSecs(1),
        };
    }

    pub static fn create(change: Step, span: Duration): ThroughputDisplay {
        return ThroughputDisplay{
            value_change_in_timespan: change,
            timespan: span,
        };
    }
}

/// Bitflag display mode controlling percentage and throughput visibility.
pub struct DisplayMode {
    pub bits: u8,

    pub const NONE: u8 = 0;
    pub const WITH_PERCENTAGE: u8 = 1 << 0;
    pub const WITH_THROUGHPUT: u8 = 1 << 1;

    pub static fn none(): DisplayMode {
        return DisplayMode{ bits: 0 };
    }

    pub static fn withPercentage(): DisplayMode {
        return DisplayMode{ bits: DisplayMode.WITH_PERCENTAGE };
    }

    pub static fn withThroughput(): DisplayMode {
        return DisplayMode{ bits: DisplayMode.WITH_THROUGHPUT };
    }

    pub static fn withPercentageAndThroughput(): DisplayMode {
        return DisplayMode{ bits: DisplayMode.WITH_PERCENTAGE | DisplayMode.WITH_THROUGHPUT };
    }

    pub fn hasPercentage(): bool {
        return (_.bits & DisplayMode.WITH_PERCENTAGE) != 0;
    }

    pub fn hasThroughput(): bool {
        return (_.bits & DisplayMode.WITH_THROUGHPUT) != 0;
    }

    pub fn andThroughput(): DisplayMode {
        return DisplayMode{ bits: _.bits | DisplayMode.WITH_THROUGHPUT };
    }

    pub fn andPercentage(): DisplayMode {
        return DisplayMode{ bits: _.bits | DisplayMode.WITH_PERCENTAGE };
    }
}

/// Built-in unit formatter kinds matching `prodash::unit::*`.
pub enum UnitKind {
    Label,
    Bytes,
    Duration,
    Human,
    Range,
}

/// Unit specification attached to a progress task.
pub struct Unit {
    pub kind: UnitKind,
    pub name: []const u8,
    pub mode: DisplayMode,

    pub static fn label(name: []const u8): Unit {
        return Unit{ kind: UnitKind.Label, name: name, mode: DisplayMode.none() };
    }

    pub static fn labelAndMode(name: []const u8, mode: DisplayMode): Unit {
        return Unit{ kind: UnitKind.Label, name: name, mode: mode };
    }

    pub static fn bytes(): Unit {
        return Unit{ kind: UnitKind.Bytes, name: "B", mode: DisplayMode.withPercentageAndThroughput() };
    }

    pub static fn bytesWithMode(mode: DisplayMode): Unit {
        return Unit{ kind: UnitKind.Bytes, name: "B", mode: mode };
    }

    pub static fn duration(): Unit {
        return Unit{ kind: UnitKind.Duration, name: "s", mode: DisplayMode.none() };
    }

    pub static fn human(name: []const u8): Unit {
        return Unit{ kind: UnitKind.Human, name: name, mode: DisplayMode.withPercentage() };
    }

    pub static fn humanAndMode(name: []const u8, mode: DisplayMode): Unit {
        return Unit{ kind: UnitKind.Human, name: name, mode: mode };
    }

    pub static fn range(name: []const u8): Unit {
        return Unit{ kind: UnitKind.Range, name: name, mode: DisplayMode.none() };
    }

    pub fn displayMode(): DisplayMode {
        return _.mode;
    }

    /// Format `value` (with optional `upper_bound` and `throughput`) into `out`.
    pub fn formatValue(out: *List<u8>, value: Step, upper_bound: Step?, throughput: ThroughputDisplay?) {
        if (_.kind == UnitKind.Bytes) {
            formatBytesValue(out, value, upper_bound);
        } else if (_.kind == UnitKind.Duration) {
            formatDurationSecs(out, value);
            if (ub := upper_bound) {
                appendSlice(out, "/");
                formatDurationSecs(out, ub);
            }
        } else if (_.kind == UnitKind.Human) {
            formatHumanNumber(out, value);
            if (ub := upper_bound) {
                appendSlice(out, "/");
                formatHumanNumber(out, ub);
            }
            if (_.name.len > 0) {
                appendSlice(out, " ");
                appendSlice(out, _.name);
            }
        } else if (_.kind == UnitKind.Range) {
            formatRangeValue(out, value, upper_bound, _.name);
        } else {
            appendUint(out, value);
            if (ub := upper_bound) {
                appendSlice(out, "/");
                appendUint(out, ub);
            }
            if (_.name.len > 0) {
                appendSlice(out, " ");
                appendSlice(out, _.name);
            }
        }

        if (_.mode.hasPercentage()) {
            if (ub := upper_bound) {
                if (ub > 0) {
                    appendSlice(out, " [");
                    formatPercentage(out, value, ub);
                    appendSlice(out, "]");
                }
            }
        }

        if (_.mode.hasThroughput()) {
            if (tp := throughput) {
                appendSlice(out, " (");
                _.formatThroughput(out, tp);
                appendSlice(out, ")");
            }
        }
    }

    /// Format a throughput rate for this unit.
    pub fn formatThroughput(out: *List<u8>, tp: ThroughputDisplay) {
        const secs = tp.timespan.asSecsF64();
        const per_sec: Step = if (secs > 0.0)
            @intFromFloat(@as(f64, @floatFromInt(tp.value_change_in_timespan)) / secs)
        else
            tp.value_change_in_timespan;

        if (_.kind == UnitKind.Bytes) {
            formatBytesSingle(out, per_sec);
            appendSlice(out, "/s");
        } else if (_.kind == UnitKind.Human) {
            formatHumanNumber(out, per_sec);
            if (_.name.len > 0) {
                appendSlice(out, " ");
                appendSlice(out, _.name);
            }
            appendSlice(out, "/s");
        } else {
            appendUint(out, per_sec);
            if (_.name.len > 0) {
                appendSlice(out, " ");
                appendSlice(out, _.name);
            }
            appendSlice(out, "/s");
        }
    }
}

pub fn appendSlice(out: *List<u8>, s: []const u8) {
    for (i of 0..s.len) {
        out.push(s[i]);
    }
}

pub fn appendUint(out: *List<u8>, val: usize) {
    let buf: [32]u8 = @splat(0);
    const rendered = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return;
    appendSlice(out, rendered);
}

pub fn appendFloat1(out: *List<u8>, val: f64) {
    const scaled: u64 = @intFromFloat(val * 10.0 + 0.5);
    const whole = scaled / 10;
    const frac = scaled % 10;
    let buf: [32]u8 = @splat(0);
    const rendered = std.fmt.bufPrint(&buf, "{d}.{d}", .{ whole, frac }) catch return;
    appendSlice(out, rendered);
}

pub fn appendFloat2(out: *List<u8>, val: f64) {
    const scaled: u64 = @intFromFloat(val * 100.0 + 0.5);
    const whole = scaled / 100;
    const frac = scaled % 100;
    let buf: [32]u8 = @splat(0);
    const rendered = std.fmt.bufPrint(&buf, "{d}.{d:0>2}", .{ whole, frac }) catch return;
    appendSlice(out, rendered);
}

/// Format a single byte count using binary IEC units (B, KiB, MiB, GiB, TiB).
pub fn formatBytesSingle(out: *List<u8>, bytes: Step) {
    const KIB: f64 = 1024.0;
    const MIB: f64 = 1024.0 * 1024.0;
    const GIB: f64 = 1024.0 * 1024.0 * 1024.0;
    const TIB: f64 = 1024.0 * 1024.0 * 1024.0 * 1024.0;
    const bf: f64 = @floatFromInt(bytes);
    if (bytes < 1024) {
        appendUint(out, bytes);
        appendSlice(out, " B");
    } else if (bf < MIB) {
        appendFloat2(out, bf / KIB);
        appendSlice(out, " KiB");
    } else if (bf < GIB) {
        appendFloat2(out, bf / MIB);
        appendSlice(out, " MiB");
    } else if (bf < TIB) {
        appendFloat2(out, bf / GIB);
        appendSlice(out, " GiB");
    } else {
        appendFloat2(out, bf / TIB);
        appendSlice(out, " TiB");
    }
}

/// Format byte value and optional upper bound.
pub fn formatBytesValue(out: *List<u8>, value: Step, upper_bound: Step?) {
    formatBytesSingle(out, value);
    if (ub := upper_bound) {
        appendSlice(out, "/");
        formatBytesSingle(out, ub);
    }
}

/// Format a count of seconds into human-readable duration (e.g. `45s`, `2m15s`, `1h05m`).
pub fn formatDurationSecs(out: *List<u8>, total_secs: Step) {
    if (total_secs < 60) {
        appendUint(out, total_secs);
        appendSlice(out, "s");
        return;
    }
    if (total_secs < 3600) {
        const mins = total_secs / 60;
        const secs = total_secs % 60;
        appendUint(out, mins);
        appendSlice(out, "m");
        if (secs < 10) appendSlice(out, "0");
        appendUint(out, secs);
        appendSlice(out, "s");
        return;
    }
    if (total_secs < 86400) {
        const hours = total_secs / 3600;
        const mins = (total_secs % 3600) / 60;
        appendUint(out, hours);
        appendSlice(out, "h");
        if (mins < 10) appendSlice(out, "0");
        appendUint(out, mins);
        appendSlice(out, "m");
        return;
    }
    const days = total_secs / 86400;
    const hours = (total_secs % 86400) / 3600;
    appendUint(out, days);
    appendSlice(out, "d");
    appendUint(out, hours);
    appendSlice(out, "h");
}

/// Format a `Duration` cleanly (ns, us, ms, or seconds+).
pub fn formatDuration(out: *List<u8>, d: Duration) {
    if (d.nanos < 1_000) {
        appendUint(out, @intCast(d.nanos));
        appendSlice(out, "ns");
    } else if (d.nanos < 1_000_000) {
        appendUint(out, @intCast(d.asMicros()));
        appendSlice(out, "us");
    } else if (d.nanos < 1_000_000_000) {
        appendUint(out, @intCast(d.asMillis()));
        appendSlice(out, "ms");
    } else {
        formatDurationSecs(out, @intCast(d.asSecs()));
    }
}

/// Format a number with SI human-readable suffixes (k, M, G, T).
pub fn formatHumanNumber(out: *List<u8>, value: Step) {
    const vf: f64 = @floatFromInt(value);
    if (value < 1_000) {
        appendUint(out, value);
    } else if (value < 1_000_000) {
        appendFloat1(out, vf / 1_000.0);
        appendSlice(out, "k");
    } else if (value < 1_000_000_000) {
        appendFloat1(out, vf / 1_000_000.0);
        appendSlice(out, "M");
    } else if (vf < 1_000_000_000_000.0) {
        appendFloat1(out, vf / 1_000_000_000.0);
        appendSlice(out, "G");
    } else {
        appendFloat1(out, vf / 1_000_000_000_000.0);
        appendSlice(out, "T");
    }
}

/// Format a range value like `3/10 items`.
pub fn formatRangeValue(out: *List<u8>, value: Step, upper_bound: Step?, name: []const u8) {
    appendUint(out, value);
    if (ub := upper_bound) {
        appendSlice(out, "/");
        appendUint(out, ub);
    }
    if (name.len > 0) {
        appendSlice(out, " ");
        appendSlice(out, name);
    }
}

/// Format `value / upper_bound` as a percentage (e.g. `42%`).
pub fn formatPercentage(out: *List<u8>, value: Step, upper_bound: Step) {
    if (upper_bound == 0) {
        appendSlice(out, "0%");
        return;
    }
    const clamped = if (value > upper_bound) upper_bound else value;
    const pct: usize = (clamped * 100) / upper_bound;
    appendUint(out, pct);
    appendSlice(out, "%");
}
