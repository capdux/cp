// Time and duration formatting utilities (crates.io/prodash@31.0.1)
const std = @import("std");

pub const NANOS_PER_MICRO: u64 = 1_000;
pub const NANOS_PER_MILLI: u64 = 1_000_000;
pub const NANOS_PER_SEC: u64 = 1_000_000_000;
pub const SECS_PER_MINUTE: u64 = 60;
pub const SECS_PER_HOUR: u64 = 3600;
pub const SECS_PER_DAY: u64 = 86400;

/// High-precision duration value in nanoseconds (portable, no OS clock requirement).
pub struct Duration {
    pub nanos: u64,

    pub static fn zero(): Duration {
        return Duration{ nanos: 0 };
    }

    pub static fn fromNanos(ns: u64): Duration {
        return Duration{ nanos: ns };
    }

    pub static fn fromMicros(us: u64): Duration {
        return Duration{ nanos: us *| NANOS_PER_MICRO };
    }

    pub static fn fromMillis(ms: u64): Duration {
        return Duration{ nanos: ms *| NANOS_PER_MILLI };
    }

    pub static fn fromSecs(secs: u64): Duration {
        return Duration{ nanos: secs *| NANOS_PER_SEC };
    }

    pub static fn fromSecsF64(secs: f64): Duration {
        if (secs <= 0.0) return Duration.zero();
        const ns_f = secs * 1_000_000_000.0;
        return Duration{ nanos: @intFromFloat(ns_f) };
    }

    pub fn asNanos(): u64 {
        return _.nanos;
    }

    pub fn asMicros(): u64 {
        return _.nanos / NANOS_PER_MICRO;
    }

    pub fn asMillis(): u64 {
        return _.nanos / NANOS_PER_MILLI;
    }

    pub fn asSecs(): u64 {
        return _.nanos / NANOS_PER_SEC;
    }

    pub fn subsecNanos(): u32 {
        return @intCast(_.nanos % NANOS_PER_SEC);
    }

    pub fn asSecsF64(): f64 {
        const nf: f64 = @floatFromInt(_.nanos);
        return nf / 1_000_000_000.0;
    }

    pub fn isZero(): bool {
        return _.nanos == 0;
    }

    pub fn saturatingAdd(other: Duration): Duration {
        return Duration{ nanos: _.nanos +| other.nanos };
    }

    pub fn saturatingSub(other: Duration): Duration {
        return Duration{ nanos: _.nanos -| other.nanos };
    }

    pub fn checkedSub(other: Duration): Duration? {
        if (_.nanos < other.nanos) return null;
        return Duration{ nanos: _.nanos - other.nanos };
    }

    pub fn cmp(other: Duration): i8 {
        if (_.nanos < other.nanos) return -1;
        if (_.nanos > other.nanos) return 1;
        return 0;
    }

    pub fn eql(other: Duration): bool {
        return _.nanos == other.nanos;
    }
}

/// Civil UTC breakdown for formatting timestamps in message panes.
pub struct DateTimeParts {
    pub year: i32,
    pub month: u8,
    pub day: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,

    pub static fn fromUnixSeconds(unix_secs: i64): DateTimeParts {
        const secs_per_day: i64 = 86400;
        let z: i64 = @divFloor(unix_secs, secs_per_day);
        let rem: i64 = @mod(unix_secs, secs_per_day);
        if (rem < 0) {
            rem += secs_per_day;
            z -= 1;
        }
        const hour: u8 = @intCast(@divTrunc(rem, 3600));
        const minute: u8 = @intCast(@divTrunc(@rem(rem, 3600), 60));
        const second: u8 = @intCast(@rem(rem, 60));

        // Howard Hinnant's civil-from-days algorithm
        const z2: i64 = z + 719468;
        const era: i64 = @divFloor(if (z2 >= 0) z2 else z2 - 146096, 146097);
        const doe: i64 = z2 - era * 146097;
        const yoe: i64 = @divTrunc(doe - @divTrunc(doe, 1460) + @divTrunc(doe, 36524) - @divTrunc(doe, 146096), 365);
        let y: i64 = yoe + era * 400;
        const doy: i64 = doe - (365 * yoe + @divTrunc(yoe, 4) - @divTrunc(yoe, 100));
        const mp: i64 = @divTrunc(5 * doy + 2, 153);
        const d: i64 = doy - @divTrunc(153 * mp + 2, 5) + 1;
        const m: i64 = if (mp < 10) mp + 3 else mp - 9;
        if (m <= 2) y += 1;

        return DateTimeParts{
            year: @intCast(y),
            month: @intCast(m),
            day: @intCast(d),
            hour: hour,
            minute: minute,
            second: second,
        };
    }
}

fn write2Digits(buf: []u8, pos: usize, val: u8) {
    buf[pos] = '0' + (val / 10);
    buf[pos + 1] = '0' + (val % 10);
}

/// Format unix milliseconds as `HH:MM:SS` for message log timestamps into a caller buffer (>= 8 bytes).
pub fn formatTimeForMessages(unix_ms: i64, buf: []u8): []const u8 {
    if (buf.len < 8) return "";
    const secs = @divFloor(unix_ms, 1000);
    const dt = DateTimeParts.fromUnixSeconds(secs);
    write2Digits(buf, 0, dt.hour);
    buf[2] = ':';
    write2Digits(buf, 3, dt.minute);
    buf[5] = ':';
    write2Digits(buf, 6, dt.second);
    return buf[0..8];
}

/// Format unix seconds as `YYYY-MM-DD HH:MM:SS` into a caller buffer (>= 19 bytes).
pub fn formatDatetimeSeconds(unix_secs: i64, buf: []u8): []const u8 {
    if (buf.len < 19) return "";
    const dt = DateTimeParts.fromUnixSeconds(unix_secs);
    const y: u32 = if (dt.year >= 0) @intCast(dt.year) else 0;
    buf[0] = '0' + @as(u8, @intCast((y / 1000) % 10));
    buf[1] = '0' + @as(u8, @intCast((y / 100) % 10));
    buf[2] = '0' + @as(u8, @intCast((y / 10) % 10));
    buf[3] = '0' + @as(u8, @intCast(y % 10));
    buf[4] = '-';
    write2Digits(buf, 5, dt.month);
    buf[7] = '-';
    write2Digits(buf, 8, dt.day);
    buf[10] = ' ';
    write2Digits(buf, 11, dt.hour);
    buf[13] = ':';
    write2Digits(buf, 14, dt.minute);
    buf[16] = ':';
    write2Digits(buf, 17, dt.second);
    return buf[0..19];
}
