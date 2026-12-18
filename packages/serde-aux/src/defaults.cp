// packages/serde-aux/src/defaults.cp — Field default helpers & UTC timestamp representation
const std = @import("std");

/// Allows a `bool` field to be defaulted to `true` rather than `false`.
pub fn boolTrue(): bool {
    return true;
}

/// Allows a `bool` field to be defaulted to `false`.
pub fn boolFalse(): bool {
    return false;
}

/// Compact comptime default value generators matching `serde_aux::field_attributes::default_*`.
pub fn defaultU8(comptime V: u8): u8 { return V; }
pub fn defaultU16(comptime V: u16): u16 { return V; }
pub fn defaultU32(comptime V: u32): u32 { return V; }
pub fn defaultU64(comptime V: u64): u64 { return V; }
pub fn defaultUsize(comptime V: usize): usize { return V; }
pub fn defaultI8(comptime V: i8): i8 { return V; }
pub fn defaultI16(comptime V: i16): i16 { return V; }
pub fn defaultI32(comptime V: i32): i32 { return V; }
pub fn defaultI64(comptime V: i64): i64 { return V; }
pub fn defaultIsize(comptime V: isize): isize { return V; }
pub fn defaultF32(comptime V: f32): f32 { return V; }
pub fn defaultF64(comptime V: f64): f64 { return V; }
pub fn defaultBool(comptime V: bool): bool { return V; }
pub fn defaultStr(comptime V: []const u8): []const u8 { return V; }

/// UTC timestamp (seconds + nanoseconds since Unix epoch 1970-01-01T00:00:00Z).
/// Mirrors `chrono::DateTime<Utc>` produced by `deserialize_datetime_utc_from_seconds`
/// and `deserialize_datetime_utc_from_milliseconds`.
pub struct TimestampUtc {
    pub secs: i64 = 0,
    pub nanos: u32 = 0,

    pub static fn fromTimestamp(secs: i64, nanos: u32): TimestampUtc {
        let s = secs;
        let n = nanos;
        if (n >= 1_000_000_000) {
            s += @as(i64, @intCast(n / 1_000_000_000));
            n = n % 1_000_000_000;
        }
        return TimestampUtc{ .secs = s, .nanos = n };
    }

    /// Construct from Unix timestamp in seconds (fractional part converted to nanoseconds).
    pub static fn fromSecondsF64(seconds: f64): TimestampUtc {
        const floored = @floor(seconds);
        const s: i64 = @intFromFloat(floored);
        const frac = seconds - floored;
        let n_f = @round(frac * 1_000_000_000.0);
        if (n_f < 0.0) n_f = 0.0;
        let n: u32 = @intFromFloat(n_f);
        if (n >= 1_000_000_000) {
            return TimestampUtc{ .secs = s + 1, .nanos = n - 1_000_000_000 };
        }
        return TimestampUtc{ .secs = s, .nanos = n };
    }

    /// Construct from Unix timestamp in milliseconds.
    pub static fn fromMillisI64(ms: i64): TimestampUtc {
        const s = @divFloor(ms, 1000);
        const rem_ms = @mod(ms, 1000);
        return TimestampUtc{
            .secs = s,
            .nanos = @as(u32, @intCast(rem_ms)) * 1_000_000,
        };
    }

    /// Construct from Unix timestamp in milliseconds (floating point).
    pub static fn fromMillisF64(ms: f64): TimestampUtc {
        return TimestampUtc.fromSecondsF64(ms / 1000.0);
    }

    /// Whole seconds since Unix epoch.
    pub fn timestamp(): i64 {
        return _.secs;
    }

    /// Whole milliseconds since Unix epoch.
    pub fn timestampMillis(): i64 {
        return _.secs * 1000 + @as(i64, @intCast(_.nanos / 1_000_000));
    }

    /// Whole microseconds since Unix epoch.
    pub fn timestampMicros(): i64 {
        return _.secs * 1_000_000 + @as(i64, @intCast(_.nanos / 1_000));
    }

    /// Sub-second milliseconds (`0..=999`).
    pub fn subsecMillis(): u32 {
        return _.nanos / 1_000_000;
    }

    /// Sub-second nanoseconds (`0..=999_999_999`).
    pub fn subsecNanos(): u32 {
        return _.nanos;
    }

    pub fn eq(other: TimestampUtc): bool {
        return _.secs == other.secs and _.nanos == other.nanos;
    }

    /// Format into `YYYY-MM-DDTHH:MM:SSZ` (or with `.mmmZ` if nanos != 0).
    pub fn formatRfc3339(buf: *[32]u8): []const u8 {
        const days = @divFloor(_.secs, 86400);
        const day_secs: u64 = @intCast(@mod(_.secs, 86400));
        const hour: u64 = day_secs / 3600;
        const minute: u64 = (day_secs % 3600) / 60;
        const second: u64 = day_secs % 60;

        // Civil-from-days algorithm (Howard Hinnant)
        const z = days + 719468;
        const era = @divFloor(if (z >= 0) z else z - 146096, 146097);
        const doe: u64 = @intCast(z - era * 146097);
        const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
        const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
        const mp: u64 = (5 * doy + 2) / 153;
        const d: u64 = doy - (153 * mp + 2) / 5 + 1;
        const m: u64 = if (mp < 10) mp + 3 else mp - 9;
        if (m <= 2) y += 1;

        const yr: u64 = if (y < 0) 0 else @intCast(y);
        if (_.nanos == 0) {
            return std.fmt.bufPrint(
                buf[0..32],
                "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}Z",
                .{ yr, m, d, hour, minute, second },
            ) catch "";
        }
        const ms: u64 = @intCast(_.nanos / 1_000_000);
        return std.fmt.bufPrint(
            buf[0..32],
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z",
            .{ yr, m, d, hour, minute, second, ms },
        ) catch "";
    }
}

/// Owned byte string helper returned when formatting numbers to strings or lossy conversion.
pub struct OwnedString {
    pub allocator: std.mem.Allocator?,
    pub data: []const u8 = "",
    pub owned_buf: std.ArrayListUnmanaged(u8) = .empty,

    pub static fn borrowed(s: []const u8): OwnedString {
        return OwnedString{
            .allocator = null,
            .data = s,
            .owned_buf = .empty,
        };
    }

    pub static fn fromOwned(allocator: std.mem.Allocator, buf: std.ArrayListUnmanaged(u8)): OwnedString {
        return OwnedString{
            .allocator = allocator,
            .data = buf.items,
            .owned_buf = buf,
        };
    }

    pub fn deinit(*_) {
        if (alloc := _.allocator) {
            _.owned_buf.deinit(alloc);
        }
        _.data = "";
    }

    pub fn asSlice(): []const u8 {
        if (_.allocator != null) return _.owned_buf.items;
        return _.data;
    }

    pub fn len(): usize {
        return _.asSlice().len;
    }
}
