// Date, Time, NaiveDateTime, DateTimeUtc, OffsetDateTime, and Jiff/Time civil adapters.
// 1:1 port of crates.io/postgres-types@0.2.15 `chrono_04.rs`, `time_02.rs`, `time_03.rs`,
// `jiff_01.rs`, `jiff_02.rs`, and `jiff_1.rs`.
const std = @import("std");
import {
    IsNull,
    ByteBuf,
    dateToSql,
    dateFromSql,
    timeToSql,
    timeFromSql,
    timestampToSql,
    timestampFromSql,
} from "../../postgres-protocol/src/index.cp";
import { Type } from "./type_gen.cp";
import {
    PG_EPOCH_UNIX_SECS,
    PG_EPOCH_UNIX_DAYS,
    MICROS_PER_SEC,
    MICROS_PER_DAY,
} from "./core.cp";

/// Returns `true` if `year` is a proleptic Gregorian leap year.
pub fn isLeapYear(year: i32): bool {
    return (@mod(year, 4) == 0 and @mod(year, 100) != 0) or @mod(year, 400) == 0;
}

/// Returns the number of days in `(year, month)` (1-indexed month 1..12).
pub fn daysInMonth(year: i32, month: u8): u8 {
    return switch (month) {
        1, 3, 5, 7, 8, 10, 12 => 31,
        4, 6, 9, 11 => 30,
        2 => if (isLeapYear(year)) 29 else 28,
        else => 0,
    };
}

/// Howard Hinnant's exact civil-date to days-since-Unix-epoch (1970-01-01) conversion.
pub fn daysFromCivil(year_in: i32, month: u8, day: u8): i64 {
    const y: i64 = @as(i64, year_in) - (if (month <= 2) @as(i64, 1) else @as(i64, 0));
    const era: i64 = @divFloor(if (y >= 0) y else y - 399, 400);
    const yoe: i64 = y - era * 400; // [0, 399]
    const m: i64 = @as(i64, month);
    const d: i64 = @as(i64, day);
    const doy: i64 = @divTrunc(153 * (m + (if (m > 2) @as(i64, -3) else @as(i64, 9))) + 2, 5) + d - 1;
    const doe: i64 = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

/// Proleptic Gregorian calendar date `(year, month, day)`, mirroring `chrono::NaiveDate`,
/// `time::Date`, and `jiff::civil::Date`.
pub struct NaiveDate {
    pub year: i32,
    pub month: u8,
    pub day: u8,

    /// Validates and constructs a `NaiveDate`.
    pub static fn fromYmd(year: i32, month: u8, day: u8): !NaiveDate {
        if (month < 1 or month > 12) return error.InvalidDate;
        const max_d = daysInMonth(year, month);
        if (day < 1 or day > max_d) return error.InvalidDate;
        return NaiveDate { year: year, month: month, day: day };
    }

    /// Converts days since Unix epoch (`1970-01-01`) into a `NaiveDate`.
    pub static fn fromUnixDays(z_in: i64): NaiveDate {
        const z: i64 = z_in + 719468;
        const era: i64 = @divFloor(if (z >= 0) z else z - 146096, 146097);
        const doe: i64 = z - era * 146097; // [0, 146096]
        const yoe: i64 = @divTrunc(doe - @divTrunc(doe, 1460) + @divTrunc(doe, 36524) - @divTrunc(doe, 146096), 365);
        const y: i64 = yoe + era * 400;
        const doy: i64 = doe - (365 * yoe + @divTrunc(yoe, 4) - @divTrunc(yoe, 100));
        const mp: i64 = @divTrunc(5 * doy + 2, 153);
        const d: i64 = doy - @divTrunc(153 * mp + 2, 5) + 1;
        const m: i64 = mp + (if (mp < 10) @as(i64, 3) else @as(i64, -9));
        const final_y: i64 = y + (if (m <= 2) @as(i64, 1) else @as(i64, 0));
        return NaiveDate {
            year: @intCast(final_y),
            month: @intCast(m),
            day: @intCast(d),
        };
    }

    /// Converts PostgreSQL days (since `2000-01-01`) into a `NaiveDate`.
    pub static fn fromPgDays(pg_days: i32): NaiveDate {
        return NaiveDate.fromUnixDays(@as(i64, pg_days) + @as(i64, PG_EPOCH_UNIX_DAYS));
    }

    /// Converts this date into days since `2000-01-01` (PostgreSQL `DATE` wire representation).
    pub fn toPgDays(): !i32 {
        const unix_days = daysFromCivil(_.year, _.month, _.day);
        const pg_days = unix_days - @as(i64, PG_EPOCH_UNIX_DAYS);
        if (pg_days < @as(i64, std.math.minInt(i32)) or pg_days > @as(i64, std.math.maxInt(i32))) {
            return error.DateOutOfRange;
        }
        return @intCast(pg_days);
    }

    /// Formats as ISO-8601 `"YYYY-MM-DD"`.
    pub fn formatIsoAlloc(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{d:0>4}-{d:0>2}-{d:0>2}", .{ _.year, _.month, _.day });
    }

    pub fn eql(other: NaiveDate): bool {
        return _.year == other.year and _.month == other.month and _.day == other.day;
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.DATE);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !NaiveDate {
        if (!NaiveDate.accepts(ty)) return error.WrongType;
        const pg_days = try dateFromSql(raw);
        if (pg_days == std.math.maxInt(i32) or pg_days == std.math.minInt(i32)) {
            return error.InfinityDate;
        }
        return NaiveDate.fromPgDays(pg_days);
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!NaiveDate.accepts(ty)) return error.WrongType;
        const pg_days = try _.toPgDays();
        try dateToSql(pg_days, out);
        return IsNull.No;
    }
}

/// Time of day without timezone, mirroring `chrono::NaiveTime`, `time::Time`, `jiff::civil::Time`.
pub struct NaiveTime {
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
    pub microsecond: u32,

    pub static fn fromHmsMicro(hour: u8, minute: u8, second: u8, micro: u32): !NaiveTime {
        if (hour > 23 or minute > 59 or second > 59 or micro >= 1_000_000) {
            return error.InvalidTime;
        }
        return NaiveTime {
            hour: hour,
            minute: minute,
            second: second,
            microsecond: micro,
        };
    }

    pub static fn fromPgMicros(micros: i64): !NaiveTime {
        if (micros < 0 or micros >= MICROS_PER_DAY) {
            return error.InvalidTime;
        }
        const total_secs = @divTrunc(micros, MICROS_PER_SEC);
        const rem_micro: u32 = @intCast(@rem(micros, MICROS_PER_SEC));
        const h: u8 = @intCast(@divTrunc(total_secs, 3600));
        const rem_s = @rem(total_secs, 3600);
        const m: u8 = @intCast(@divTrunc(rem_s, 60));
        const s: u8 = @intCast(@rem(rem_s, 60));
        return NaiveTime {
            hour: h,
            minute: m,
            second: s,
            microsecond: rem_micro,
        };
    }

    pub fn toPgMicros(): i64 {
        const secs: i64 = @as(i64, _.hour) * 3600 + @as(i64, _.minute) * 60 + @as(i64, _.second);
        return secs * MICROS_PER_SEC + @as(i64, _.microsecond);
    }

    pub fn formatIsoAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (_.microsecond == 0) {
            return std.fmt.allocPrint(alloc, "{d:0>2}:{d:0>2}:{d:0>2}", .{ _.hour, _.minute, _.second });
        }
        return std.fmt.allocPrint(alloc, "{d:0>2}:{d:0>2}:{d:0>2}.{d:0>6}", .{ _.hour, _.minute, _.second, _.microsecond });
    }

    pub fn eql(other: NaiveTime): bool {
        return _.hour == other.hour and _.minute == other.minute and
            _.second == other.second and _.microsecond == other.microsecond;
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.TIME);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !NaiveTime {
        if (!NaiveTime.accepts(ty)) return error.WrongType;
        const micros = try timeFromSql(raw);
        return NaiveTime.fromPgMicros(micros);
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!NaiveTime.accepts(ty)) return error.WrongType;
        try timeToSql(_.toPgMicros(), out);
        return IsNull.No;
    }
}

/// Date + Time without timezone, mirroring `chrono::NaiveDateTime`, `time::PrimitiveDateTime`,
/// and `jiff::civil::DateTime`.
pub struct NaiveDateTime {
    pub date: NaiveDate,
    pub time: NaiveTime,

    pub static fn new(date: NaiveDate, time: NaiveTime): NaiveDateTime {
        return NaiveDateTime { date: date, time: time };
    }

    pub static fn fromPgMicros(pg_micros: i64): !NaiveDateTime {
        if (pg_micros == std.math.maxInt(i64) or pg_micros == std.math.minInt(i64)) {
            return error.InfinityTimestamp;
        }
        let days = @divFloor(pg_micros, MICROS_PER_DAY);
        let rem = @mod(pg_micros, MICROS_PER_DAY);
        if (rem < 0) {
            rem += MICROS_PER_DAY;
            days -= 1;
        }
        const d = NaiveDate.fromUnixDays(days + @as(i64, PG_EPOCH_UNIX_DAYS));
        const t = try NaiveTime.fromPgMicros(rem);
        return NaiveDateTime { date: d, time: t };
    }

    pub fn toPgMicros(): !i64 {
        const pg_days: i64 = @as(i64, try _.date.toPgDays());
        return pg_days * MICROS_PER_DAY + _.time.toPgMicros();
    }

    pub fn eql(other: NaiveDateTime): bool {
        return _.date.eql(other.date) and _.time.eql(other.time);
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.TIMESTAMP);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !NaiveDateTime {
        if (!NaiveDateTime.accepts(ty)) return error.WrongType;
        const pg_micros = try timestampFromSql(raw);
        return NaiveDateTime.fromPgMicros(pg_micros);
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!NaiveDateTime.accepts(ty)) return error.WrongType;
        try timestampToSql(try _.toPgMicros(), out);
        return IsNull.No;
    }
}

/// Timezone-aware UTC timestamp mirroring `chrono::DateTime<Utc>`, `time::OffsetDateTime`,
/// and `jiff::Timestamp`.
pub struct DateTimeUtc {
    pub unix_secs: i64,
    pub subsec_micros: u32,

    pub static fn fromUnix(secs: i64, micros: u32): !DateTimeUtc {
        if (micros >= 1_000_000) return error.InvalidTimestamp;
        return DateTimeUtc { unix_secs: secs, subsec_micros: micros };
    }

    pub static fn fromPgMicros(pg_micros: i64): !DateTimeUtc {
        if (pg_micros == std.math.maxInt(i64) or pg_micros == std.math.minInt(i64)) {
            return error.InfinityTimestamp;
        }
        let secs = @divFloor(pg_micros, MICROS_PER_SEC);
        let rem = @mod(pg_micros, MICROS_PER_SEC);
        if (rem < 0) {
            rem += MICROS_PER_SEC;
            secs -= 1;
        }
        return DateTimeUtc {
            unix_secs: secs + PG_EPOCH_UNIX_SECS,
            subsec_micros: @intCast(rem),
        };
    }

    pub fn toPgMicros(): i64 {
        return (_.unix_secs - PG_EPOCH_UNIX_SECS) * MICROS_PER_SEC + @as(i64, _.subsec_micros);
    }

    pub fn toNaiveDateTime(): !NaiveDateTime {
        return NaiveDateTime.fromPgMicros(_.toPgMicros());
    }

    pub fn eql(other: DateTimeUtc): bool {
        return _.unix_secs == other.unix_secs and _.subsec_micros == other.subsec_micros;
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.TIMESTAMPTZ);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !DateTimeUtc {
        if (!DateTimeUtc.accepts(ty)) return error.WrongType;
        const pg_micros = try timestampFromSql(raw);
        return DateTimeUtc.fromPgMicros(pg_micros);
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!DateTimeUtc.accepts(ty)) return error.WrongType;
        try timestampToSql(_.toPgMicros(), out);
        return IsNull.No;
    }
}

/// UTC-offset-aware timestamp mirroring `time::OffsetDateTime`.
pub struct OffsetDateTime {
    pub utc: DateTimeUtc,
    pub offset_secs: i32,

    pub static fn fromUtc(utc: DateTimeUtc, offset_secs: i32): OffsetDateTime {
        return OffsetDateTime { utc: utc, offset_secs: offset_secs };
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.TIMESTAMPTZ);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !OffsetDateTime {
        const utc = try DateTimeUtc.fromSql(ty, raw);
        return OffsetDateTime { utc: utc, offset_secs: 0 };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        return _.utc.toSql(ty, out);
    }
}
