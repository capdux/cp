// packages/emath/src/history.cp — Rolling time-windowed event/sample history (emath::History)
const std = @import("std");

/// Timestamped entry stored inside `History(T)`.
pub fn HistoryEntry(comptime T: type): type {
    return struct {
        pub time: f64,
        pub value: T,
    };
}

/// Rolling history of timestamped values, bounded by `[min_len, max_len]` and `max_age` seconds.
/// Used for frame-time tracking, pointer velocity estimation, and smoothing.
pub fn History(comptime T: type): type {
    return struct {
        const Self = @This();
        pub const Entry = HistoryEntry(T);

        allocator: std.mem.Allocator,
        values: std.ArrayListUnmanaged(Entry) = .empty,
        min_len: usize,
        max_len: usize,
        max_age: f32,
        total_count: u64 = 0,

        pub static fn init(
            allocator: std.mem.Allocator,
            min_len: usize,
            max_len: usize,
            max_age: f32,
        ): Self {
            return Self{
                .allocator = allocator,
                .values = .empty,
                .min_len = min_len,
                .max_len = max_len,
                .max_age = max_age,
                .total_count = 0,
            };
        }

        pub fn deinit(*_) {
            _.values.deinit(_.allocator);
        }

        pub fn clear(*_) {
            _.values.clearRetainingCapacity();
        }

        pub fn len(): usize {
            return _.values.items.len;
        }

        pub fn isEmpty(): bool {
            return _.values.items.len == 0;
        }

        pub fn maxLen(): usize {
            return _.max_len;
        }

        pub fn maxAge(): f32 {
            return _.max_age;
        }

        pub fn totalCount(): u64 {
            return _.total_count;
        }

        /// Add a new sample at `now` and evict stale/excess entries.
        pub fn add(*_, now: f64, value: T) {
            if (_.values.items.len > 0) {
                const last_time = _.values.items[_.values.items.len - 1].time;
                if (now < last_time) {
                    _.clear();
                }
            }
            _.total_count += 1;
            _.values.append(_.allocator, Entry{ .time = now, .value = value }) catch {};
            _.flush(now);
        }

        /// Remove entries exceeding `max_len` or older than `now - max_age` (while respecting `min_len`).
        pub fn flush(*_, now: f64) {
            while (_.values.items.len > _.max_len) {
                * = _.values.orderedRemove(0);
            }
            const max_age_f64: f64 = @floatCast(_.max_age);
            const cutoff = now - max_age_f64;
            while (_.values.items.len > _.min_len and _.values.items[0].time < cutoff) {
                * = _.values.orderedRemove(0);
            }
        }

        pub fn latest(): T? {
            if (_.values.items.len == 0) return null;
            return _.values.items[_.values.items.len - 1].value;
        }

        pub fn latestTime(): f64? {
            if (_.values.items.len == 0) return null;
            return _.values.items[_.values.items.len - 1].time;
        }

        pub fn oldest(): T? {
            if (_.values.items.len == 0) return null;
            return _.values.items[0].value;
        }

        pub fn oldestTime(): f64? {
            if (_.values.items.len == 0) return null;
            return _.values.items[0].time;
        }

        /// Duration covered by the current buffer (`latest_time - oldest_time`).
        pub fn duration(): f32 {
            if (_.values.items.len < 2) return 0.0;
            const d = _.values.items[_.values.items.len - 1].time - _.values.items[0].time;
            return @floatCast(d);
        }

        /// Events per second across the buffered window.
        pub fn rate(): f32 {
            const d = _.duration();
            if (d <= 0.0 or _.values.items.len < 2) return 0.0;
            return @as(f32, @floatFromInt(_.values.items.len - 1)) / d;
        }

        /// Arithmetic mean of values (for numeric `f32`/`f64` histories).
        pub fn average(): f64? {
            if (_.values.items.len == 0) return null;
            let total_sum: f64 = 0.0;
            let i: usize = 0;
            while (i < _.values.items.len) {
                const v: f64 = @floatCast(_.values.items[i].value);
                total_sum += v;
                i += 1;
            }
            return total_sum / @as(f64, @floatFromInt(_.values.items.len));
        }

        /// Total sum of buffered values (for numeric `f32`/`f64` histories).
        pub fn sum(): f64 {
            let total: f64 = 0.0;
            let i: usize = 0;
            while (i < _.values.items.len) {
                const v: f64 = @floatCast(_.values.items[i].value);
                total += v;
                i += 1;
            }
            return total;
        }

        /// Access entry by index.
        pub fn at(idx: usize): Entry? {
            if (idx >= _.values.items.len) return null;
            return _.values.items[idx];
        }

        /// Upstream alias for `init`.
        pub static fn new(
            allocator: std.mem.Allocator,
            min_len: usize,
            max_len: usize,
            max_age: f32,
        ): Self {
            return Self.init(allocator, min_len, max_len, max_age);
        }

        /// Read-only slice of all buffered `(time, value)` entries.
        pub fn entries(): []const Entry {
            return _.values.items;
        }

        /// Mutable pointer to the latest value (`History::latest_mut`).
        pub fn latestMut(*_): *T? {
            if (_.values.items.len == 0) return null;
            return &_.values.items[_.values.items.len - 1].value;
        }

        /// Mutable pointer to the oldest value.
        pub fn oldestMut(*_): *T? {
            if (_.values.items.len == 0) return null;
            return &_.values.items[0].value;
        }

        /// Mean time interval between consecutive buffered entries (`History::mean_time_interval`).
        pub fn meanTimeInterval(): f32? {
            const n = _.values.items.len;
            if (n < 2) return null;
            const first_t = _.values.items[0].time;
            const last_t = _.values.items[n - 1].time;
            const dt_f32: f32 = @floatCast(last_t - first_t);
            return dt_f32 / @as(f32, @floatFromInt(n - 1));
        }

        /// Estimated bandwidth: `average * rate` (e.g. bytes/sec for numeric histories, `History::bandwidth`).
        pub fn bandwidth(): f64? {
            const avg = _.average() orelse return null;
            const interval = _.meanTimeInterval() orelse return null;
            if (interval <= 0.0) return null;
            const interval_f64: f64 = @floatCast(interval);
            return avg * (1.0 / interval_f64);
        }

        /// Smooth velocity `(last - first) / dt` over the entire buffered time span (`History::velocity`).
        pub fn velocity(): f64? {
            const n = _.values.items.len;
            if (n < 2) return null;
            const dt = _.values.items[n - 1].time - _.values.items[0].time;
            if (dt <= 0.0) return null;
            const first_v: f64 = @floatCast(_.values.items[0].value);
            const last_v: f64 = @floatCast(_.values.items[n - 1].value);
            return (last_v - first_v) / dt;
        }

        /// Minimum value across buffered numeric entries.
        pub fn minValue(): f64? {
            if (_.values.items.len == 0) return null;
            let best: f64 = @floatCast(_.values.items[0].value);
            let i: usize = 1;
            while (i < _.values.items.len) {
                const v: f64 = @floatCast(_.values.items[i].value);
                if (v < best) best = v;
                i += 1;
            }
            return best;
        }

        /// Maximum value across buffered numeric entries.
        pub fn maxValue(): f64? {
            if (_.values.items.len == 0) return null;
            let best: f64 = @floatCast(_.values.items[0].value);
            let i: usize = 1;
            while (i < _.values.items.len) {
                const v: f64 = @floatCast(_.values.items[i].value);
                if (v > best) best = v;
                i += 1;
            }
            return best;
        }

        /// Population variance of buffered numeric entries.
        pub fn variance(): f64? {
            const avg = _.average() orelse return null;
            let acc: f64 = 0.0;
            let i: usize = 0;
            while (i < _.values.items.len) {
                const val_f64: f64 = @floatCast(_.values.items[i].value);
                const diff: f64 = val_f64 - avg;
                acc += diff * diff;
                i += 1;
            }
            return acc / @as(f64, @floatFromInt(_.values.items.len));
        }

        /// Population standard deviation of buffered numeric entries.
        pub fn stdDev(): f64? {
            const v = _.variance() orelse return null;
            return @sqrt(v);
        }

        /// Copy all buffered values into `out`, returning the number of items copied.
        pub fn copyValues(out: []T): usize {
            const count = if (out.len < _.values.items.len) out.len else _.values.items.len;
            let i: usize = 0;
            while (i < count) {
                out[i] = _.values.items[i].value;
                i += 1;
            }
            return count;
        }

        /// Update maximum buffer length (takes effect on next `flush` / `add`).
        pub fn setMaxLen(*_, new_max_len: usize) {
            _.max_len = new_max_len;
        }

        /// Update maximum entry age in seconds (takes effect on next `flush` / `add`).
        pub fn setMaxAge(*_, new_max_age: f32) {
            _.max_age = new_max_age;
        }
    };
}
